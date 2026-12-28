#include "compatibility/private/WidgetCursorCompat_p.h"
#include "compatibility/InputEventCompat.h"
#include "FlipView.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "components/foundation/private/PaintedSurface_p.h"
#include "design/Typography.h"
#include "private/FlipViewAccessibility_p.h"
#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QtMath>
#include <QWheelEvent>

namespace fluent::collections {

// WinUI 3 FlipView metrics
namespace {
constexpr int kNavBtnW_H = 16;
constexpr int kNavBtnH_H = 28;
constexpr int kNavBtnW_V = 28;
constexpr int kNavBtnH_V = 16;
constexpr int kNavBtnMargin = 2;
constexpr int kNavBtnRadius = 3;
constexpr int kIndicatorDotSize = 6;
constexpr int kIndicatorSpacing = 8;
constexpr int kIndicatorMargin = 12;
constexpr int kIndicatorPitch = kIndicatorDotSize + kIndicatorSpacing;
constexpr int kMaxVisibleDots = 7;
constexpr int kArrowFontSize = 10;
constexpr int kGestureThreshold = 50; // Accumulated trackpad pixel/angle threshold
// Gaps > 120 ms start a new NoScrollPhase gesture cluster; covers ~20-100 ms RDP wheel jitter.
constexpr int kClusterGapMs = 120;
constexpr qreal kTurnFraction = 0.30;
constexpr qreal kFlickSpeed = 0.65; // Logical pixels per millisecond.
constexpr int kFlickWindowMs = 90;
} // namespace

struct FlipView::DragState {
    QPoint origin;
    QElapsedTimer timer;
    qreal startOffset = 0;
    int lastDistance = 0;
    qint64 lastTime = 0;
    qreal velocity = 0;
    bool tracking = false;
    bool dragging = false;
};

// Overlay painting nav buttons and page indicators above child pages
class FlipViewOverlay : public QWidget {
public:
    explicit FlipViewOverlay(FlipView* parent) : QWidget(parent), m_fv(parent)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        auto radius = m_fv->themeRadius();
        const auto& c = m_fv->themeColorsRef();
        qreal r = radius.control;

        QPainterPath outer;
        outer.addRect(QRectF(rect()));
        QPainterPath inner;
        inner.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), r, r);
        const auto surface = painting::surroundingSurface(m_fv, c.bgCanvas);
        p.save();
        p.setCompositionMode(surface.composition);
        p.fillPath(outer - inner, surface.color);
        p.restore();

        p.setPen(QPen(m_fv->isEnabled() ? c.strokeDefault : c.strokeDivider, 1.0));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), r, r);

        if (m_fv->isEnabled() && m_fv->m_showNavButtons && m_fv->m_isHovered && m_fv->m_pages.size() > 1) {
            if (m_fv->m_currentIndex > 0)
                m_fv->drawNavButton(p, m_fv->prevButtonRect(), false, m_fv->m_prevBtnHovered, m_fv->m_prevBtnPressed);
            if (m_fv->m_currentIndex < m_fv->m_pages.size() - 1)
                m_fv->drawNavButton(p, m_fv->nextButtonRect(), true, m_fv->m_nextBtnHovered, m_fv->m_nextBtnPressed);
        }

        if (m_fv->m_showPageIndicator && m_fv->m_pages.size() > 1)
            m_fv->drawPageIndicator(p);
    }

private:
    FlipView* m_fv;
};

FlipView::FlipView(QWidget* parent) : QWidget(parent)
{
    detail::ensureFlipViewAccessibilityFactory();
    setAttribute(Qt::WA_Hover);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);

    m_slideAnimation = new QPropertyAnimation(this, "slideOffset", this);
    m_slideAnimation->setDuration(themeAnimation().normal);
    m_slideAnimation->setEasingCurve(themeAnimation().decelerate);
    connect(m_slideAnimation, &QPropertyAnimation::finished, this, [this]() {
        if (m_pendingFlipDir != 0) {
            int dir = m_pendingFlipDir;
            m_pendingFlipDir = 0;
            if (dir < 0)
                goPrevious();
            else
                goNext();
            m_wheelCooldown.start();
        }
    });

    m_overlay = new FlipViewOverlay(this);
}

FlipView::~FlipView()
{
    m_destroying = true;
    if (m_slideAnimation)
        m_slideAnimation->stop();

    for (PageRecord& record : m_pages) {
        QObject::disconnect(record.destroyedConnection);
        QWidget* page = record.page.data();
        if (!page)
            continue;
        if (record.ownership == WidgetOwnership::Borrowed) {
            page->setParent(nullptr);
        } else if (record.ownership == WidgetOwnership::Reparented) {
            page->setParent(record.originalParent.data());
        }
    }
    m_pages.clear();
}

void FlipView::onThemeUpdated()
{
    if (m_slideAnimation) {
        m_slideAnimation->setDuration(themeAnimation().normal);
        m_slideAnimation->setEasingCurve(themeAnimation().decelerate);
    }
    updateVisuals();
}

// ── Page management. zh_CN: 页面管理 ─────────────────────────────────────────

void FlipView::addPage(QWidget* page)
{
    addPage(page, WidgetOwnership::Owned);
}

bool FlipView::addPage(QWidget* page, WidgetOwnership ownership)
{
    return insertPage(m_pages.size(), page, ownership);
}

void FlipView::insertPage(int index, QWidget* page)
{
    insertPage(index, page, WidgetOwnership::Owned);
}

bool FlipView::insertPage(int index, QWidget* page, WidgetOwnership ownership)
{
    if (!page || page == this || page->isAncestorOf(this) || indexOfPage(page) >= 0) {
        return false;
    }

    const int oldCount = m_pages.size();
    const int oldIndex = m_currentIndex;
    cancelDrag(false);
    index = qBound(0, index, m_pages.size());
    if (index <= m_animatingFromIndex)
        ++m_animatingFromIndex;
    PageRecord record;
    record.identity = page;
    record.page = page;
    record.originalParent = page->parentWidget();
    record.ownership = ownership;
    record.destroyedConnection = connect(page, &QObject::destroyed, this, [this, page]() {
        handlePageDestroyed(page);
    });

    page->setParent(this);
    m_pages.insert(index, record);

    if (m_currentIndex < 0) {
        m_currentIndex = 0;
    } else if (index <= m_currentIndex) {
        m_currentIndex++;
    }

    layoutPages();
    raiseOverlay();
    updateVisuals();
    detail::notifyFlipViewAccessibilityStructureChanged(this, oldCount, oldIndex);
    return true;
}

void FlipView::removePage(int index)
{
    takePage(index);
}

bool FlipView::releasePage(int index)
{
    if (!isValidPageIndex(index))
        return false;

    PageRecord record = extractPageRecord(index);
    QWidget* page = record.page.data();
    if (!page)
        return true;

    page->hide();
    if (record.ownership == WidgetOwnership::Owned) {
        delete page;
    } else if (record.ownership == WidgetOwnership::Reparented) {
        page->setParent(record.originalParent.data());
    } else {
        page->setParent(nullptr);
    }
    return true;
}

QWidget* FlipView::takePage(int index)
{
    if (!isValidPageIndex(index))
        return nullptr;

    PageRecord record = extractPageRecord(index);
    QWidget* page = record.page.data();
    if (page) {
        page->hide();
        page->setParent(nullptr);
    }
    return page;
}

FlipView::PageRecord FlipView::extractPageRecord(int index)
{
    const int oldCount = m_pages.size();
    const int oldIndex = m_currentIndex;
    PageRecord record = m_pages.takeAt(index);
    QObject::disconnect(record.destroyedConnection);
    updateAfterPageRemoval(index);
    detail::notifyFlipViewAccessibilityStructureChanged(this, oldCount, oldIndex);
    return record;
}

void FlipView::updateAfterPageRemoval(int index)
{
    if (m_drag)
        *m_drag = {};
    if (m_slideAnimation)
        m_slideAnimation->stop();
    m_slideOffset = 0.0;
    m_animatingFromIndex = -1;
    m_pendingFlipDir = 0;

    if (m_pages.isEmpty()) {
        m_currentIndex = -1;
    } else if (index < m_currentIndex) {
        m_currentIndex--;
    } else if (index == m_currentIndex) {
        m_currentIndex = qMin(m_currentIndex, m_pages.size() - 1);
    }

    layoutPages();
    raiseOverlay();
    updateVisuals();
    emit currentIndexChanged(m_currentIndex);
}

void FlipView::handlePageDestroyed(QWidget* page)
{
    if (m_destroying)
        return;
    const int index = indexOfPage(page);
    if (!isValidPageIndex(index))
        return;
    extractPageRecord(index);
}

QWidget* FlipView::pageAt(int index) const
{
    if (!isValidPageIndex(index))
        return nullptr;
    return m_pages.at(index).page.data();
}

int FlipView::pageCount() const
{
    return m_pages.size();
}

WidgetOwnership FlipView::pageOwnershipAt(int index) const
{
    if (!isValidPageIndex(index))
        return WidgetOwnership::Borrowed;
    return m_pages.at(index).ownership;
}

int FlipView::indexOfPage(const QWidget* page) const
{
    if (!page)
        return -1;
    for (int index = 0; index < m_pages.size(); ++index) {
        if (m_pages.at(index).identity == page)
            return index;
    }
    return -1;
}

bool FlipView::isValidPageIndex(int index) const
{
    return index >= 0 && index < m_pages.size();
}

// ── Properties. zh_CN: 属性 ──────────────────────────────────────────────────

void FlipView::setCurrentIndex(int index)
{
    if (m_pages.isEmpty())
        return;
    index = qBound(0, index, m_pages.size() - 1);
    if (m_currentIndex == index) {
        cancelDrag(true);
        return;
    }

    // Commit the already visible part of the next page without restarting from its edge.
    // zh_CN: 换页时保留相邻页面已露出的部分，避免松手后从边缘重新播放。
    const int oldIndex = m_currentIndex;
    const qreal remaining = m_drag && index == m_animatingFromIndex ? m_slideOffset : 0.0;
    if (m_drag)
        *m_drag = {};
    m_currentIndex = index;
    setSlideNeighbor(oldIndex);
    animateSlide((index > oldIndex ? 1.0 : -1.0) + remaining);
    updateVisuals();
    const QPointer<FlipView> guard(this);
    emit currentIndexChanged(m_currentIndex);
    if (guard && m_currentIndex == index)
        detail::notifyFlipViewAccessibilityCurrentChanged(this, oldIndex);
}

void FlipView::setOrientation(Qt::Orientation orientation)
{
    if (m_orientation == orientation)
        return;
    cancelDrag(false);
    m_orientation = orientation;
    layoutPages();
    updateVisuals();
    emit orientationChanged();
    detail::notifyFlipViewAccessibilityOrientationChanged(this);
}

void FlipView::setDragToFlipEnabled(bool enabled)
{
    if (enabled == isDragToFlipEnabled())
        return;
    if (enabled) {
        m_drag = std::make_unique<DragState>();
    } else {
        cancelDrag(false);
        m_drag.reset();
    }
    emit dragToFlipEnabledChanged();
}

void FlipView::setShowNavigationButtons(bool show)
{
    if (m_showNavButtons == show)
        return;
    m_showNavButtons = show;
    updateVisuals();
    emit showNavigationButtonsChanged();
}

void FlipView::setShowPageIndicator(bool show)
{
    if (m_showPageIndicator == show)
        return;
    m_showPageIndicator = show;
    updateVisuals();
    emit showPageIndicatorChanged();
}

void FlipView::setSlideOffset(qreal offset)
{
    if (qFuzzyCompare(m_slideOffset, offset))
        return;
    m_slideOffset = offset;
    positionVisiblePages();
    updateVisuals();
}

void FlipView::goNext()
{
    if (m_currentIndex < m_pages.size() - 1) {
        setCurrentIndex(m_currentIndex + 1);
    }
}

void FlipView::goPrevious()
{
    if (m_currentIndex > 0) {
        setCurrentIndex(m_currentIndex - 1);
    }
}

QSize FlipView::sizeHint() const
{
    return QSize(400, 270);
}

QSize FlipView::minimumSizeHint() const
{
    return QSize(100, 60);
}

// ── Geometry helpers. zh_CN: 几何辅助 ────────────────────────────────────────

QRect FlipView::contentRect() const
{
    return rect();
}

QRect FlipView::prevButtonRect() const
{
    QRect cr = contentRect();
    if (m_orientation == Qt::Horizontal) {
        int y = cr.center().y() - kNavBtnH_H / 2;
        return QRect(cr.left() + kNavBtnMargin, y, kNavBtnW_H, kNavBtnH_H);
    } else {
        int x = cr.center().x() - kNavBtnW_V / 2;
        return QRect(x, cr.top() + kNavBtnMargin, kNavBtnW_V, kNavBtnH_V);
    }
}

QRect FlipView::nextButtonRect() const
{
    QRect cr = contentRect();
    if (m_orientation == Qt::Horizontal) {
        int y = cr.center().y() - kNavBtnH_H / 2;
        return QRect(cr.right() - kNavBtnW_H - kNavBtnMargin, y, kNavBtnW_H, kNavBtnH_H);
    } else {
        int x = cr.center().x() - kNavBtnW_V / 2;
        return QRect(x, cr.bottom() - kNavBtnH_V - kNavBtnMargin, kNavBtnW_V, kNavBtnH_V);
    }
}

QRect FlipView::pageIndicatorRect() const
{
    const QRect cr = contentRect();
    if (cr.width() < kIndicatorDotSize || cr.height() < kIndicatorDotSize || m_pages.isEmpty())
        return {};
    const bool horizontal = m_orientation == Qt::Horizontal;
    const int extent = horizontal ? cr.width() : cr.height();
    const int capacity = qMax(1, (extent - 2 * kIndicatorMargin + kIndicatorSpacing) / kIndicatorPitch);
    const int count = qMin(pageCount(), qMin(kMaxVisibleDots, capacity));
    const int length = count * kIndicatorPitch - kIndicatorSpacing;
    if (horizontal)
        return QRect(qMax(cr.left(), cr.center().x() - length / 2),
            qMax(cr.top(), cr.bottom() - kIndicatorMargin - kIndicatorDotSize), length, kIndicatorDotSize);
    return QRect(qMax(cr.left(), cr.right() - kIndicatorMargin - kIndicatorDotSize),
        qMax(cr.top(), cr.center().y() - length / 2), kIndicatorDotSize, length);
}

// ── Layout. zh_CN: 布局 ──────────────────────────────────────────────────────

void FlipView::layoutPages()
{
    for (int i = 0; i < m_pages.size(); ++i) {
        if (i != m_currentIndex && i != m_animatingFromIndex && m_pages.at(i).page)
            m_pages.at(i).page->hide();
    }
    positionVisiblePages();
}

void FlipView::setSlideNeighbor(int index)
{
    if (m_animatingFromIndex == index)
        return;
    if (m_animatingFromIndex != m_currentIndex) {
        if (auto* previous = pageAt(m_animatingFromIndex))
            previous->hide();
    }
    m_animatingFromIndex = index;
}

void FlipView::positionVisiblePages()
{
    // Both edges use the same rounded offset. No seam or full page scan on pointer moves.
    // zh_CN: 两页共用取整后的偏移量，拖动时无缝拼接且无需遍历其他页面。
    const QRect area = contentRect();
    const bool horizontal = m_orientation == Qt::Horizontal;
    const int extent = horizontal ? area.width() : area.height();
    const int offset = qRound(m_slideOffset * extent);
    const auto at = [&](int pos) { return area.translated(horizontal ? pos : 0, horizontal ? 0 : pos); };
    if (auto* current = pageAt(m_currentIndex)) {
        current->setGeometry(at(offset));
        current->show();
    }
    if (auto* neighbor = pageAt(m_animatingFromIndex)) {
        if (offset)
            neighbor->setGeometry(at(offset + (m_animatingFromIndex < m_currentIndex ? -extent : extent)));
        neighbor->setVisible(offset != 0);
    }
}

// ── Animation. zh_CN: 动画 ───────────────────────────────────────────────────

void FlipView::animateSlide(qreal startOffset)
{
    m_slideAnimation->stop();
    if (qFuzzyIsNull(startOffset)) {
        setSlideOffset(0);
        positionVisiblePages();
        return;
    }
    m_slideOffset = startOffset;
    positionVisiblePages();
    m_slideAnimation->setStartValue(startOffset);
    m_slideAnimation->setEndValue(0.0);
    const int duration = qRound(themeAnimation().normal * qSqrt(qAbs(startOffset)));
    ::fluent::detail::startMotionTransition(m_slideAnimation, duration);
}

// ── Painting. zh_CN: 绘制 ────────────────────────────────────────────────────

void FlipView::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const auto& c = themeColorsRef();
    auto radius = themeRadius();

    QPainterPath bgPath;
    bgPath.addRoundedRect(QRectF(rect()), radius.control, radius.control);
    p.setClipPath(bgPath);
    p.fillRect(rect(), c.bgSolid);

    // Nav buttons and the indicator are painted by FlipViewOverlay above child pages.
}

void FlipView::drawNavButton(QPainter& p, const QRect& btnRect, bool isNext, bool hovered, bool pressed)
{
    const auto& c = themeColorsRef();

    // Base acrylic fill on opaque surface tokens (bgLayer/bgSolid) rather than control* tokens,
    // whose baked-in white alpha in dark theme would turn buttons bright white at alpha 230.
    QColor bgColor;
    if (pressed) {
        bgColor = c.bgSolid;
    } else if (hovered) {
        bgColor = c.bgLayerAlt;
    } else {
        bgColor = c.bgLayer;
    }
    bgColor.setAlpha(230);

    QPainterPath btnPath;
    btnPath.addRoundedRect(QRectF(btnRect), kNavBtnRadius, kNavBtnRadius);
    p.setPen(Qt::NoPen);
    p.setBrush(bgColor);
    p.drawPath(btnPath);

    // WinUI FlipViewButtonBorderThemeThickness=0 (no outline) and ScalePressed=0.875.
    QColor arrowColor = (pressed || hovered) ? c.textSecondary : c.strokeStrong;
    const int arrowSize = pressed ? static_cast<int>(kArrowFontSize * 0.875) : kArrowFontSize;
    p.setPen(arrowColor);

    const QString glyph = (m_orientation == Qt::Horizontal)
        ? (isNext ? Typography::Icons::ChevronRight : Typography::Icons::ChevronLeft)
        : (isNext ? Typography::Icons::ChevronDown : Typography::Icons::ChevronUp);
    Typography::Icons::paintGlyph(p, QRectF(btnRect), glyph, arrowSize, Qt::AlignCenter);
}

void FlipView::drawPageIndicator(QPainter& p)
{
    const auto& c = themeColorsRef();
    QRect indRect = pageIndicatorRect();
    if (indRect.isNull())
        return;

    const QColor selectedColor = isEnabled() ? c.textPrimary : c.textDisabled;
    const QColor unselectedColor = isEnabled() ? c.textTertiary : c.strokeDivider;
    const bool horizontal = m_orientation == Qt::Horizontal;
    const int length = horizontal ? indRect.width() : indRect.height();
    const int count = (length + kIndicatorSpacing) / kIndicatorPitch;
    const int first = qBound(0, m_currentIndex - count / 2, pageCount() - count);
    const QPoint step = horizontal ? QPoint(kIndicatorPitch, 0) : QPoint(0, kIndicatorPitch);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < count; ++i) {
        const int page = first + i;
        QRect dotRect(indRect.topLeft() + i * step, QSize(kIndicatorDotSize, kIndicatorDotSize));
        // A smaller end dot signals additional pages beyond this window.
        // zh_CN: 缩小首尾的非当前圆点，表示该方向还有更多页。
        if (page != m_currentIndex && ((i == 0 && first > 0) || (i == count - 1 && page + 1 < pageCount())))
            dotRect.adjust(1, 1, -1, -1);
        p.setBrush(page == m_currentIndex ? selectedColor : unselectedColor);
        p.drawEllipse(dotRect);
    }
}

void FlipView::updateMask()
{
    // Rounded clipping uses paintEvent + FlipViewOverlay instead of jagged QRegion setMask().
    clearMask();
}

void FlipView::refreshNavigationHover()
{
    const bool available = isEnabled() && m_showNavButtons && m_isHovered && m_pages.size() > 1;
    const bool prev = available && m_currentIndex > 0 && prevButtonRect().contains(m_hoverPosition);
    const bool next = available && m_currentIndex + 1 < m_pages.size() && nextButtonRect().contains(m_hoverPosition);
    if (prev == m_prevBtnHovered && next == m_nextBtnHovered)
        return;
    m_prevBtnHovered = prev;
    m_nextBtnHovered = next;
    if (prev || next)
        updateWidgetCursor(m_pointerCursor, this, Qt::PointingHandCursor);
    else
        updateWidgetCursor(m_pointerCursor, this);
    update();
    if (m_overlay)
        m_overlay->update();
}

void FlipView::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::EnabledChange)
        refreshNavigationHover();
}

bool FlipView::event(QEvent* event)
{
    if (m_drag && m_drag->tracking) {
        switch (event->type()) {
        case QEvent::WindowDeactivate:
        case QEvent::UngrabMouse:
        case QEvent::TouchCancel:
        case QEvent::Hide:
        case QEvent::EnabledChange:
            cancelDrag(false);
            break;
        default:
            break;
        }
    }
    return QWidget::event(event);
}

void FlipView::cancelDrag(bool animate)
{
    if (!m_drag || !m_drag->tracking)
        return;
    const bool moved = m_drag->dragging;
    *m_drag = {};
    if (!moved)
        return;
    if (animate)
        animateSlide(m_slideOffset);
    else
        setSlideOffset(0.0);
}

void FlipView::updateDrag(const QPoint& position)
{
    auto& drag = *m_drag;
    const QPoint delta = position - drag.origin;
    const bool horizontal = m_orientation == Qt::Horizontal;
    const int distance = horizontal ? delta.x() : delta.y();
    const int extent = horizontal ? width() : height();
    if (!drag.dragging) {
        if (delta.manhattanLength() < QApplication::startDragDistance())
            return;
        if (qAbs(distance) <= qAbs(horizontal ? delta.y() : delta.x())) {
            cancelDrag(false);
            return;
        }
        m_slideAnimation->stop();
        m_pendingFlipDir = 0;
        drag.dragging = true;
        drag.startOffset = m_slideOffset;
    }

    const qint64 now = drag.timer.elapsed();
    const auto elapsed = now - drag.lastTime;
    if (elapsed > kFlickWindowMs)
        drag.velocity = 0;
    if (distance != drag.lastDistance && elapsed > 0) {
        if (elapsed <= kFlickWindowMs)
            drag.velocity = qreal(distance - drag.lastDistance) / elapsed;
        drag.lastDistance = distance;
        drag.lastTime = now;
    }
    const qreal offset = qBound(-1.0, drag.startOffset + qreal(distance) / qMax(1, extent), 1.0);
    const int neighbor = m_currentIndex + (offset < 0 ? 1 : -1);
    if (!isValidPageIndex(neighbor)) {
        setSlideOffset(0.0);
        return;
    }
    setSlideNeighbor(neighbor);
    setSlideOffset(offset);
}

void FlipView::finishDrag(const QPoint& position)
{
    updateDrag(position);
    if (!m_drag || !m_drag->dragging) {
        cancelDrag(false);
        return;
    }
    const bool flick = qAbs(m_drag->velocity) >= kFlickSpeed && m_drag->velocity * m_slideOffset > 0;
    if ((qAbs(m_slideOffset) >= kTurnFraction || flick) && isValidPageIndex(m_animatingFromIndex)) {
        // Hiding a focused page would let Qt advance with TabFocusReason after a pointer gesture.
        // zh_CN: 避免隐藏有焦点的页面时，Qt 将鼠标翻页误判为 Tab 导航并显示键盘焦点框。
        auto* current = pageAt(m_currentIndex);
        auto* next = pageAt(m_animatingFromIndex);
        if (current && current->hasFocus() && next && (next->focusPolicy() & Qt::ClickFocus)) {
            const QPointer<FlipView> guard(this);
            next->setFocus(Qt::MouseFocusReason);
            if (!guard || !m_drag || !m_drag->dragging)
                return;
        }
        setCurrentIndex(m_animatingFromIndex);
    } else {
        cancelDrag(true);
    }
}

void FlipView::updateVisuals()
{
    refreshNavigationHover();
    update();
    // Update the overlay separately because opaque child pages can suppress parent repaints.
    if (m_overlay)
        m_overlay->update();
}

void FlipView::raiseOverlay()
{
    if (m_overlay) {
        m_overlay->raise();
    }
}

void FlipView::resizeEvent(QResizeEvent* event)
{
    cancelDrag(false);
    QWidget::resizeEvent(event);
    if (m_overlay) {
        m_overlay->setGeometry(rect());
    }
    updateMask();
    layoutPages();
    refreshNavigationHover();
}

void FlipView::enterEvent(FluentEnterEvent* event)
{
    m_hoverPosition = fluentEnterPos(event);
    m_isHovered = true;
    updateVisuals();
    QWidget::enterEvent(event);
}

void FlipView::leaveEvent(QEvent* event)
{
    m_isHovered = false;
    m_prevBtnPressed = false;
    m_nextBtnPressed = false;
    updateVisuals();
    QWidget::leaveEvent(event);
}

void FlipView::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        QPoint pos = event->pos();
        if (m_showNavButtons && m_isHovered && m_pages.size() > 1) {
            if (m_currentIndex > 0 && prevButtonRect().contains(pos)) {
                m_prevBtnPressed = true;
                updateVisuals();
                return;
            }
            if (m_currentIndex < m_pages.size() - 1 && nextButtonRect().contains(pos)) {
                m_nextBtnPressed = true;
                updateVisuals();
                return;
            }
        }
        // Only unhandled child presses reach us, including Qt's synthesized single-touch mouse stream.
        // zh_CN: 仅接收子控件未处理的鼠标事件，含 Qt 合成的单指操作。
        if (m_drag && isEnabled() && m_pages.size() > 1) {
            m_drag->origin = fluentMousePos(event);
            m_drag->tracking = true;
            m_drag->timer.start();
            event->accept();
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

void FlipView::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        QPoint pos = event->pos();
        if (m_drag && m_drag->tracking) {
            event->accept();
            finishDrag(pos);
            return;
        }
        if (m_prevBtnPressed) {
            m_prevBtnPressed = false;
            if (prevButtonRect().contains(pos)) {
                goPrevious();
            }
            updateVisuals();
            return;
        }
        if (m_nextBtnPressed) {
            m_nextBtnPressed = false;
            if (nextButtonRect().contains(pos)) {
                goNext();
            }
            updateVisuals();
            return;
        }
    }
    QWidget::mouseReleaseEvent(event);
}

void FlipView::mouseMoveEvent(QMouseEvent* event)
{
    m_hoverPosition = event->pos();
    refreshNavigationHover();
    if (m_drag && m_drag->tracking) {
        if (event->buttons().testFlag(Qt::LeftButton)) {
            event->accept();
            updateDrag(m_hoverPosition);
            return;
        }
        cancelDrag(true);
    }
    QWidget::mouseMoveEvent(event);
}

void FlipView::wheelEvent(QWheelEvent* event)
{
    if (m_drag && m_drag->tracking) {
        event->accept();
        return;
    }
    if (m_pages.size() <= 1) {
        QWidget::wheelEvent(event);
        return;
    }

    const auto phase = event->phase();

    // Phase-based trackpad gestures (native macOS / Windows WM_POINTER)
    if (phase == Qt::ScrollBegin) {
        m_gestureAccum = 0;
        m_gestureConsumed = false;
        m_pendingFlipDir = 0;
        m_npAccum = 0;
        m_npConsumed = false;
        event->accept();
        return;
    }
    if (phase == Qt::ScrollMomentum || phase == Qt::ScrollEnd) {
        // Start cooldown so trailing NoScrollPhase WM_MOUSEWHEEL inertia on Windows is ignored.
        m_wheelCooldown.start();
        event->accept();
        return;
    }
    if (phase == Qt::ScrollUpdate) {
        if (m_gestureConsumed) {
            event->accept();
            return;
        }
        // Accumulate even mid-animation and queue at most one pending flip for fast consecutive swipes.
        int delta = !event->pixelDelta().isNull()
            ? (m_orientation == Qt::Horizontal ? event->pixelDelta().x() : event->pixelDelta().y())
            : (m_orientation == Qt::Horizontal
                      ? event->angleDelta().x() + event->angleDelta().y()
                      : event->angleDelta().y());
        m_gestureAccum += delta;
        if (qAbs(m_gestureAccum) >= kGestureThreshold) {
            m_gestureConsumed = true;
            m_npConsumed = true; // Suppress post-gesture NoScrollPhase inertia.
            m_wheelCooldown.start();
            if (m_slideAnimation->state() == QAbstractAnimation::Running) {
                m_pendingFlipDir = (m_gestureAccum > 0) ? -1 : 1;
            } else {
                (m_gestureAccum > 0) ? goPrevious() : goNext();
            }
        }
        event->accept();
        return;
    }

    // NoScrollPhase (mouse wheel, WM_MOUSEWHEEL precision touchpad, RDP): group into time-gap clusters
    // so one gesture flips once and high-rate streams don't chain-flip.
    const bool animating = m_slideAnimation->state() == QAbstractAnimation::Running;

    int delta =
        (m_orientation == Qt::Horizontal) ? event->angleDelta().x() + event->angleDelta().y() : event->angleDelta().y();

    const qint64 sinceLast = m_wheelCooldown.isValid() ? m_wheelCooldown.elapsed() : 10000;
    m_wheelCooldown.start();

    if (sinceLast > kClusterGapMs) {
        m_npConsumed = false;
        m_npAccum = 0;
    }

    // Never queue m_pendingFlipDir here: RDP jitter > kClusterGapMs looks like a new cluster and would chain-flip.
    if (animating) {
        if (!m_npConsumed) {
            m_npAccum += delta;
            if (qAbs(m_npAccum) >= kGestureThreshold) {
                m_npConsumed = true;
            }
        }
        event->accept();
        return;
    }

    if (m_npConsumed) {
        event->accept();
        return;
    }

    m_npAccum += delta;

    if (qAbs(m_npAccum) < kGestureThreshold) {
        event->accept();
        return;
    }

    m_npConsumed = true;
    int dir = (m_npAccum > 0) ? -1 : 1;
    if (dir < 0)
        goPrevious();
    else
        goNext();
    event->accept();
}

void FlipView::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && m_drag && m_drag->tracking) {
        event->accept();
        cancelDrag(true);
        return;
    }
    if (m_orientation == Qt::Horizontal) {
        if (event->key() == Qt::Key_Left) {
            goPrevious();
            return;
        }
        if (event->key() == Qt::Key_Right) {
            goNext();
            return;
        }
    } else {
        if (event->key() == Qt::Key_Up) {
            goPrevious();
            return;
        }
        if (event->key() == Qt::Key_Down) {
            goNext();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

} // namespace fluent::collections
