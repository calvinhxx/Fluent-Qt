#include "StackContentHost.h"

#include <QParallelAnimationGroup>
#include <QPainter>
#include <QPaintEvent>
#include <QPainterPath>
#include <QPalette>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QStackedLayout>

#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/private/DpiPaintMetrics_p.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "components/windowing/WindowBackdrop.h"

namespace fluent::navigation {

namespace {

// Last theme generation applied to a page subtree so hidden pages re-theme once when next shown.
constexpr char kThemedGenerationProperty[] = "fluentThemedGeneration";

// Synchronously refresh a stale hidden page subtree right before showing it so update()s coalesce into its first paint.
void refreshFluentTree(QWidget* root)
{
    if (!root)
        return;
    if (auto* element = dynamic_cast<FluentElement*>(root))
        element->onThemeUpdated();
    const auto children = root->findChildren<QWidget*>();
    for (QWidget* child : children) {
        if (auto* element = dynamic_cast<FluentElement*>(child))
            element->onThemeUpdated();
    }
}

} // namespace

StackContentHost::StackContentHost(QWidget* parent) : QWidget(parent), m_layout(new QStackedLayout())
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setStackingMode(QStackedLayout::StackOne);
    setLayout(m_layout);
    onThemeUpdated();
}

StackContentHost::~StackContentHost()
{
    discardTransitionGroup();
    for (PageRecord& page : m_pages) {
        QObject::disconnect(page.destroyedConnection);
        QWidget* content = page.content.data();
        if (!content)
            continue;
        if (page.ownership == WidgetOwnership::Borrowed) {
            content->setParent(nullptr);
        } else if (page.ownership == WidgetOwnership::Reparented) {
            content->setParent(page.originalParent.data());
        }
    }
    m_pages.clear();
}

void StackContentHost::setContentSurface(const QColor& fill, qreal topLeftRadius, const QColor& border)
{
    // Advertise painted content surfaces (including translucent overlays like bgLayerOverlay) without
    // publishing semi-transparent fills to fluentSurfaceColor, which FlipView/ListView/Avatar expect opaque.
    const bool hasSurface = fill.isValid() && fill.alpha() > 0;
    if (property("fluentPreserveParentSurface").toBool() != hasSurface)
        setProperty("fluentPreserveParentSurface", hasSurface);

    if (m_surfaceFill == fill && m_surfaceBorder == border
        && qFuzzyCompare(m_surfaceTopLeftRadius + 1.0, topLeftRadius + 1.0))
        return;
    m_surfaceFill = fill;
    m_surfaceBorder = border;
    m_surfaceTopLeftRadius = qMax(0.0, topLeftRadius);
    setAutoFillBackground(false); // we paint the surface ourselves (or stay transparent)
    update();
}

void StackContentHost::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);

    // A nested host without its own fill must not clear the shared backing store (which erases parent paint);
    // top-level hosts and explicit overlays still clear outgoing page pixels under translucent backdrops.
    const bool transparentBackdrop = window() && window()->testAttribute(Qt::WA_TranslucentBackground)
        && windowing::windowBackdropRequiresTransparentClear(window());
    const bool hasSurface = m_surfaceFill.isValid() && m_surfaceFill.alpha() > 0;
    if (transparentBackdrop && (isWindow() || hasSurface)) {
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(event->rect(), Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

    if (!hasSurface) {
        // Material backdrops are painted by the parent window; regular windows fall back to bgLayer.
        if (transparentBackdrop || windowing::windowBackdropUsesPaintedMaterial(window()))
            return;
        painter.fillRect(rect(), themeColorsRef().bgLayer);
        return;
    }

    painter.setRenderHint(QPainter::Antialiasing);

    const bool hasBorder = m_surfaceBorder.isValid() && m_surfaceBorder.alpha() > 0;
    const fluent::painting::DpiPaintMetrics metrics(painter);
    fluent::painting::DeviceAlignedStroke stroke;
    if (hasBorder) {
        stroke = metrics.alignedStroke(QRectF(rect()), 1.0);
    } else {
        stroke.rect = metrics.alignedOuterRect(QRectF(rect()));
    }
    const QRectF panelRect = stroke.rect;
    const bool rounded = m_surfaceTopLeftRadius > 0.0;
    const QPainterPath panel = fluent::overlay::roundedCornerRectPath(panelRect, m_surfaceTopLeftRadius, /*TL*/ rounded,
        /*TR*/ false, /*BR*/ false, /*BL*/ false);

    painter.fillPath(panel, m_surfaceFill); // Explicit surface, including a translucent overlay.
    if (hasBorder) {
        painter.setPen(QPen(m_surfaceBorder, stroke.width));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(panel);
    }
}

QWidget* StackContentHost::pageWidget(int index) const
{
    if (index < 0 || index >= m_pages.size())
        return nullptr;
    return m_pages.at(index).content.data();
}

bool StackContentHost::insertPage(int index, QWidget* widget)
{
    return insertPage(index, widget, WidgetOwnership::Owned);
}

bool StackContentHost::insertPage(int index, QWidget* widget, WidgetOwnership ownership)
{
    if (index < 0 || index > m_pages.size() || !canHostPage(widget))
        return false;

    PageRecord page = makePage(widget, ownership);
    m_pages.insert(index, page);
    m_layout->insertWidget(index, page.stackWidget);
    page.stackWidget->hide();
    if (m_currentIndex >= index)
        ++m_currentIndex;
    return true;
}

QWidget* StackContentHost::replacePage(int index, QWidget* widget)
{
    QWidget* transferredPage = nullptr;
    if (!replacePageImpl(index, widget, WidgetOwnership::Owned, false, &transferredPage)) {
        return nullptr;
    }
    return transferredPage;
}

bool StackContentHost::replacePage(int index, QWidget* widget, WidgetOwnership ownership)
{
    return replacePageImpl(index, widget, ownership, true, nullptr);
}

bool StackContentHost::replacePageImpl(int index,
    QWidget* widget,
    WidgetOwnership ownership,
    bool applyPreviousOwnership,
    QWidget** transferredPage)
{
    if (index < 0 || index >= m_pages.size() || !canHostPage(widget))
        return false;

    if (m_transitionGroup) {
        discardTransitionGroup();
        setBusy(false);
    }

    PageRecord oldPage = m_pages.at(index);
    QObject::disconnect(oldPage.destroyedConnection);
    removeStackWidget(oldPage.stackWidget);

    PageRecord newPage = makePage(widget, ownership);
    m_pages[index] = newPage;
    m_layout->insertWidget(index, newPage.stackWidget);
    if (m_currentIndex == index) {
        m_layout->setCurrentWidget(newPage.stackWidget);
        newPage.stackWidget->setGeometry(rect());
        newPage.stackWidget->show();
    } else {
        newPage.stackWidget->hide();
    }

    if (applyPreviousOwnership) {
        releasePageRecord(oldPage);
    } else if (transferredPage) {
        *transferredPage = transferPage(oldPage);
    }
    return true;
}

QWidget* StackContentHost::takePage(int index)
{
    if (index < 0 || index >= m_pages.size())
        return nullptr;

    const PageRecord page = extractPage(index);
    return transferPage(page);
}

bool StackContentHost::releasePage(int index)
{
    if (index < 0 || index >= m_pages.size())
        return false;

    const PageRecord page = extractPage(index);
    releasePageRecord(page);
    return true;
}

void StackContentHost::clearPages()
{
    clearPagesImpl(false);
}

void StackContentHost::releaseAllPages()
{
    clearPagesImpl(true);
}

bool StackContentHost::movePage(int from, int to)
{
    if (from < 0 || from >= m_pages.size() || to < 0 || to >= m_pages.size() || from == to)
        return false;

    PageRecord page = m_pages.takeAt(from);
    m_layout->removeWidget(page.stackWidget);
    m_pages.insert(to, page);
    m_layout->insertWidget(to, page.stackWidget);

    const int oldCurrent = m_currentIndex;
    if (oldCurrent == from) {
        m_currentIndex = to;
    } else if (from < oldCurrent && oldCurrent <= to) {
        m_currentIndex = oldCurrent - 1;
    } else if (to <= oldCurrent && oldCurrent < from) {
        m_currentIndex = oldCurrent + 1;
    }
    if (m_currentIndex >= 0) {
        if (QWidget* current = stackWidgetAt(m_currentIndex))
            m_layout->setCurrentWidget(current);
    }
    return true;
}

int StackContentHost::indexOf(QWidget* widget) const
{
    if (!widget)
        return -1;
    for (int index = 0; index < m_pages.size(); ++index) {
        if (m_pages.at(index).identity == widget)
            return index;
    }
    return -1;
}

WidgetOwnership StackContentHost::pageOwnershipAt(int index) const
{
    return index >= 0 && index < m_pages.size() ? m_pages.at(index).ownership : WidgetOwnership::Borrowed;
}

void StackContentHost::setCurrentIndex(int index, int direction, bool animated)
{
    const int normalized = index >= 0 && index < m_pages.size() ? index : -1;
    if (m_currentIndex == normalized)
        return;

    if (m_transitionGroup) {
        discardTransitionGroup();
        setBusy(false);
        showOnlyStackWidget(stackWidgetAt(m_currentIndex));
    }

    QWidget* fromWidget = stackWidgetAt(m_currentIndex);
    QWidget* toWidget = stackWidgetAt(normalized);
    m_currentIndex = normalized;
    emit currentIndexChanged(m_currentIndex);

    if (!toWidget) {
        showOnlyStackWidget(nullptr);
        return;
    }

    if (!canAnimate(fromWidget, toWidget, animated)) {
        showOnlyStackWidget(toWidget);
        return;
    }

    const QRect endRect = rect();
    const QPoint startOffset = transitionStartOffset(endRect, direction);

    showOnlyStackWidget(toWidget);
    toWidget->setGeometry(QRect(endRect.topLeft() + startOffset, endRect.size()));
    toWidget->show();
    toWidget->raise();

    m_transitionGroup = new QParallelAnimationGroup(this);
    auto addPosAnimation = [this](QWidget* widget, const QPoint& start, const QPoint& end) {
        auto* animation = new QPropertyAnimation(widget, "pos", m_transitionGroup);
        animation->setStartValue(start);
        animation->setEndValue(end);
        animation->setDuration(themeAnimation().normal);
        animation->setEasingCurve(themeAnimation().decelerate);
        m_transitionGroup->addAnimation(animation);
    };

    addPosAnimation(toWidget, toWidget->pos(), endRect.topLeft());

    setBusy(true);
    QPointer<QWidget> toPointer = toWidget;
    connect(m_transitionGroup, &QParallelAnimationGroup::finished, this, [this, normalized, toPointer]() {
        finishTransition(normalized, toPointer.data());
    });
    ::fluent::detail::startMotionTransitionGroup(m_transitionGroup, m_transitionAnimationEnabled);
}

void StackContentHost::setTransitionAnimationEnabled(bool enabled)
{
    if (m_transitionAnimationEnabled == enabled)
        return;

    m_transitionAnimationEnabled = enabled;
    if (!m_transitionAnimationEnabled && m_transitionGroup)
        finishTransition(m_currentIndex, stackWidgetAt(m_currentIndex));
}

void StackContentHost::setTransitionEffect(TransitionEffect effect)
{
    if (m_transitionEffect == effect)
        return;
    m_transitionEffect = effect;
    emit transitionEffectChanged(m_transitionEffect);
}

void StackContentHost::onThemeUpdated()
{
    // Paint background directly in paintEvent(); QPalette::Window + autoFillBackground is ignored under ancestor QSS.
    setAutoFillBackground(false);
    update();
}

void StackContentHost::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_busy)
        return;
    if (QWidget* current = m_layout->currentWidget())
        current->setGeometry(rect());
}

bool StackContentHost::canHostPage(QWidget* widget) const
{
    return !widget || (widget != this && !widget->isAncestorOf(this) && indexOf(widget) < 0);
}

StackContentHost::PageRecord StackContentHost::makePage(QWidget* widget, WidgetOwnership ownership)
{
    PageRecord page;
    if (widget) {
        page.content = widget;
        page.stackWidget = widget;
        page.identity = widget;
        page.originalParent = widget->parentWidget();
        page.ownership = ownership;
        page.placeholder = false;
        page.destroyedConnection = connect(widget, &QObject::destroyed, this, [this, widget]() {
            handlePageDestroyed(widget);
        });
        widget->setParent(this);
    } else {
        auto* placeholder = new QWidget(this);
        placeholder->setObjectName(QStringLiteral("StackContentHostBlankPage"));
        page.stackWidget = placeholder;
        page.placeholder = true;
    }
    if (QWidget* stackWidget = page.stackWidget.data()) {
        stackWidget->setGeometry(rect());
        stackWidget->hide();
        // Stamp newly inserted pages with the current theme generation so on-show refresh only runs if theme changes while hidden.
        stackWidget->setProperty(kThemedGenerationProperty, FluentElement::themeGeneration());
    }
    return page;
}

StackContentHost::PageRecord StackContentHost::extractPage(int index)
{
    if (m_transitionGroup) {
        discardTransitionGroup();
        setBusy(false);
    }

    PageRecord page = m_pages.takeAt(index);
    QObject::disconnect(page.destroyedConnection);
    removeStackWidget(page.stackWidget);
    finishPageRemoval(index);
    return page;
}

void StackContentHost::removeStackWidget(QWidget* widget)
{
    if (!widget)
        return;
    m_layout->removeWidget(widget);
    widget->hide();
}

void StackContentHost::deletePlaceholder(const PageRecord& page)
{
    if (page.placeholder && page.stackWidget)
        page.stackWidget->deleteLater();
}

QWidget* StackContentHost::transferPage(const PageRecord& page)
{
    removeStackWidget(page.stackWidget);
    if (page.placeholder) {
        deletePlaceholder(page);
        return nullptr;
    }
    QWidget* content = page.content.data();
    if (content)
        content->setParent(nullptr);
    return content;
}

void StackContentHost::releasePageRecord(const PageRecord& page)
{
    removeStackWidget(page.stackWidget);
    if (page.placeholder) {
        deletePlaceholder(page);
        return;
    }

    QWidget* content = page.content.data();
    if (!content)
        return;
    if (page.ownership == WidgetOwnership::Owned) {
        delete content;
    } else if (page.ownership == WidgetOwnership::Reparented) {
        content->setParent(page.originalParent.data());
    } else {
        content->setParent(nullptr);
    }
}

void StackContentHost::clearPagesImpl(bool applyOwnership)
{
    if (m_transitionGroup) {
        discardTransitionGroup();
        setBusy(false);
    }

    const QVector<PageRecord> pages = m_pages;
    m_pages.clear();
    for (const PageRecord& page : pages) {
        QObject::disconnect(page.destroyedConnection);
        if (applyOwnership)
            releasePageRecord(page);
        else
            transferPage(page);
    }

    const bool changed = m_currentIndex != -1;
    m_currentIndex = -1;
    if (changed)
        emit currentIndexChanged(-1);
}

void StackContentHost::handlePageDestroyed(QWidget* widget)
{
    const int index = indexOf(widget);
    if (index < 0)
        return;

    if (m_transitionGroup) {
        discardTransitionGroup();
        setBusy(false);
    }
    m_pages.removeAt(index);
    finishPageRemoval(index);
}

void StackContentHost::finishPageRemoval(int removedIndex)
{
    normalizeCurrentIndexAfterRemoval(removedIndex);
    if (m_currentIndex >= 0 && m_currentIndex < m_pages.size()) {
        if (QWidget* current = stackWidgetAt(m_currentIndex)) {
            m_layout->setCurrentWidget(current);
            current->show();
        }
    } else {
        showOnlyStackWidget(nullptr);
    }
}

void StackContentHost::discardTransitionGroup()
{
    if (!m_transitionGroup)
        return;
    m_transitionGroup->stop();
    m_transitionGroup->deleteLater();
    m_transitionGroup = nullptr;
}

void StackContentHost::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged(m_busy);
}

void StackContentHost::finishTransition(int targetIndex, QWidget* toWidget)
{
    discardTransitionGroup();

    if (targetIndex >= 0 && targetIndex < m_pages.size() && toWidget)
        showOnlyStackWidget(toWidget);
    else
        showOnlyStackWidget(nullptr);
    setBusy(false);
}

bool StackContentHost::canAnimate(QWidget* fromWidget, QWidget* toWidget, bool requested) const
{
    return requested && m_transitionAnimationEnabled && isVisible() && rect().isValid() && rect().width() > 0
        && rect().height() > 0 && fromWidget && toWidget && fromWidget != toWidget;
}

QPoint StackContentHost::transitionStartOffset(const QRect& rect, int direction) const
{
    // direction < 0 (back navigation) mirrors the incoming slide to the opposite side.
    const int sign = direction < 0 ? -1 : 1;
    switch (m_transitionEffect) {
    case TransitionEffect::SlideFromLeft: {
        const int travel = qMax(1, qRound(rect.width() * 0.28));
        return QPoint(-travel * sign, 0);
    }
    case TransitionEffect::SlideFromBottom: {
        const int travel = qMax(1, qRound(rect.height() * 0.28));
        return QPoint(0, travel * sign);
    }
    }
    return QPoint();
}

void StackContentHost::showOnlyStackWidget(QWidget* currentWidget)
{
    QWidget* previousWidget = m_layout->currentWidget();
    if (!currentWidget && previousWidget)
        previousWidget->hide();

    if (currentWidget) {
        // Refresh stale hidden subtrees before showing so prewarmed pages never flash the old theme.
        const int generation = FluentElement::themeGeneration();
        if (currentWidget->property(kThemedGenerationProperty).toInt() != generation) {
            refreshFluentTree(currentWidget);
            currentWidget->setProperty(kThemedGenerationProperty, generation);
        }
        if (previousWidget != currentWidget)
            m_layout->setCurrentWidget(currentWidget);
        if (currentWidget->geometry() != rect())
            currentWidget->setGeometry(rect());
        if (!currentWidget->isVisible())
            currentWidget->show();
        currentWidget->raise();
    }
    // QStackedLayout::StackOne already hides the outgoing page; one coalesced update keeps switching O(1).
    update();
}

void StackContentHost::normalizeCurrentIndexAfterRemoval(int removedIndex)
{
    if (m_pages.isEmpty()) {
        const bool changed = m_currentIndex != -1;
        m_currentIndex = -1;
        if (changed)
            emit currentIndexChanged(-1);
        return;
    }

    int nextIndex = m_currentIndex;
    if (m_currentIndex == removedIndex)
        nextIndex = qMin(removedIndex, m_pages.size() - 1);
    else if (m_currentIndex > removedIndex)
        nextIndex = m_currentIndex - 1;

    if (nextIndex != m_currentIndex) {
        m_currentIndex = nextIndex;
        emit currentIndexChanged(m_currentIndex);
    }
}

QWidget* StackContentHost::stackWidgetAt(int index) const
{
    if (index < 0 || index >= m_pages.size())
        return nullptr;
    return m_pages.at(index).stackWidget.data();
}

} // namespace fluent::navigation
