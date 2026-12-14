#include "compatibility/InputEventCompat.h"
#include "compatibility/PaintCompat.h"
#include "compatibility/WidgetCompat.h"
#include "compatibility/private/ItemViewSelectionCompat_p.h"
#include "ListView.h"

#include <algorithm>

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QApplication>
#include <QDateTime>
#include <QFontMetricsF>
#include <QIcon>
#include <QItemSelectionModel>
#include <QLabel>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSet>
#include <QShowEvent>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVariantAnimation>
#include <QWheelEvent>

#include "compatibility/TextPaintCompat.h"
#include "components/collections/CollectionViewBackdrop_p.h"
#include "components/collections/private/CollectionItemState_p.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "components/foundation/private/PaintedSurface_p.h"
#include "components/scrolling/OverlayScrollChrome.h"
#include "components/scrolling/OverscrollController.h"
#include "components/scrolling/ScrollBar.h"
#include "design/CornerRadius.h"
#include "design/Spacing.h"
#include "design/Typography.h"

namespace fluent::collections {

namespace {
// Pixels per 120-delta wheel notch (overscroll state lives in OverscrollController).
constexpr qreal kDiscreteWheelStepPx = ::Spacing::ControlHeight::Large;
constexpr int kScrollBarEdgeInset = ::Spacing::XSmall / 2;

// Native list-mode rows are monotone along the flow axis. Keep a conservative
// fallback for custom layouts, hidden rows and partially laid-out batches.
// zh_CN: 按原始行位置二分定位，包装布局或几何信息缺失时保留完整搜索范围。
int firstCandidateRow(const QListView& view, int leadingEdge)
{
    if (view.isWrapping() || view.viewMode() != QListView::ListMode || view.movement() != QListView::Static)
        return 0;
    const bool horizontal = view.flow() == QListView::LeftToRight;
    int lo = 0, hi = view.model()->rowCount(view.rootIndex());
    while (lo < hi) {
        const int mid = lo + (hi - lo) / 2;
        const auto index = view.model()->index(mid, view.modelColumn(), view.rootIndex());
        const QRect rect = view.QListView::visualRect(index);
        if (rect.isEmpty())
            return lo;
        const int end = !horizontal ? rect.bottom() : view.isRightToLeft() ? -rect.left() : rect.right();
        if (end < leadingEdge)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

template <typename Visitor> void visitVisibleRows(const QListView& view, Visitor visit)
{
    if (!view.model() || !view.viewport())
        return;
    const QRect bounds = view.viewport()->rect();
    const bool horizontal = view.flow() == QListView::LeftToRight;
    const bool rtl = horizontal && view.isRightToLeft();
    const int first = firstCandidateRow(view, rtl ? -bounds.right() : 0);
    const int count = view.model()->rowCount(view.rootIndex());
    const bool ordered = !view.isWrapping() && view.viewMode() == QListView::ListMode
        && view.movement() == QListView::Static;
    for (int row = first; row < count; ++row) {
        const auto index = view.model()->index(row, view.modelColumn(), view.rootIndex());
        const QRect rect = view.QListView::visualRect(index);
        if (rect.isEmpty())
            continue;
        if (ordered
            && (horizontal ? (rtl ? rect.right() < 0 : rect.left() > bounds.right()) : rect.top() > bounds.bottom()))
            break;
        if (bounds.intersects(rect))
            visit(index);
    }
}

qreal lerp(qreal from, qreal to, qreal progress)
{
    return from + (to - from) * progress;
}

// Style child QLabels via their own stylesheet so ancestor QStyleSheetStyle rules won't override QPalette::WindowText.
QString cssRgba(const QColor& c)
{
    return QStringLiteral("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(c.alpha());
}

qreal indicatorLeadingProgress(qreal progress)
{
    return qBound(0.0, progress * 1.35, 1.0);
}

qreal indicatorTrailingProgress(qreal progress)
{
    return qBound(0.0, (progress - 0.18) / 0.82, 1.0);
}

} // namespace

// Fallback delegate for plain text/icon models when no custom delegate is set.
class DefaultListItemDelegate final : public QStyledItemDelegate {
public:
    explicit DefaultListItemDelegate(ListView* listView) : QStyledItemDelegate(listView), m_listView(listView) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (!painter || !index.isValid() || !m_listView)
            return;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setRenderHint(QPainter::SmoothPixmapTransform);

        const auto& colors = m_listView->themeColorsRef();
        const auto radius = m_listView->themeRadius();
        const bool selected = option.state & QStyle::State_Selected;
        const QRectF background = QRectF(option.rect).adjusted(2.0, 1.0, -2.0, -1.0);

        const auto visual = detail::collectionItemVisualStyle(option.state, colors);
        if (visual.background.isValid() && visual.background.alpha() > 0) {
            QPainterPath path;
            path.addRoundedRect(background, radius.control, radius.control);
            painter->setPen(Qt::NoPen);
            painter->setBrush(visual.background);
            painter->drawPath(path);
        }

        // 14 px left inset keeps text clear of the 3 px selection indicator at background.left() + 4 px.
        qreal cursorX = background.left() + 14.0;
        QSize iconExtent = option.decorationSize;
        if (!iconExtent.isValid() || iconExtent.isEmpty())
            iconExtent = m_listView->iconSize();
        if (!iconExtent.isValid() || iconExtent.isEmpty())
            iconExtent = QSize(24, 24);

        const QVariant decoration = index.data(Qt::DecorationRole);
        QPixmap iconPixmap;
        if (decoration.canConvert<QPixmap>()) {
            iconPixmap = decoration.value<QPixmap>();
        } else if (decoration.canConvert<QIcon>()) {
            const QIcon icon = decoration.value<QIcon>();
            if (!icon.isNull()) {
                const qreal dpr = painter->device() ? qMax<qreal>(1.0, painter->device()->devicePixelRatioF()) : 1.0;
                iconPixmap = fluentIconPixmapForLogicalExtent(icon, iconExtent, dpr,
                    m_listView->window() ? m_listView->window()->windowHandle() : nullptr);
            }
        }

        const bool compactIconOnly = m_listView->flow() == QListView::TopToBottom && background.width() <= 72.0
            && !iconPixmap.isNull();
        if (!iconPixmap.isNull()) {
            const int iconX =
                compactIconOnly ? qRound(background.center().x() - iconExtent.width() / 2.0) : qRound(cursorX);
            const QRect iconRect(iconX, qRound(background.center().y() - iconExtent.height() / 2.0), iconExtent.width(),
                iconExtent.height());
            painter->drawPixmap(iconRect, iconPixmap);
            cursorX = iconRect.right() + 12.0;
        }
        if (compactIconOnly) {
            painter->restore();
            return;
        }

        painter->setPen(visual.foreground);

        QFont font = option.font;
        if (selected) {
            // Clear any explicit Regular style name so DemiBold weight takes effect.
            font.setStyleName(QString());
            font.setWeight(QFont::DemiBold);
        }
        painter->setFont(font);

        const QString text = index.data(Qt::DisplayRole).toString();
        const QString trailing =
            m_listView->trailingTextRole() < 0 ? QString() : index.data(m_listView->trailingTextRole()).toString();
        const QFont caption = m_listView->themeFont(Typography::FontRole::Caption).toQFont();
        const QFontMetricsF captionMetrics(caption);
        const qreal availableWidth = qMax<qreal>(0.0, background.right() - cursorX - 8.0);
        const qreal trailingWidth = trailing.isEmpty()
            ? 0.0
            : qMin(qCeil(captionMetrics.horizontalAdvance(trailing)) + 2.0, availableWidth / 3.0);
        const qreal trailingSpace = trailingWidth > 0 ? trailingWidth + ::Spacing::Medium : 0.0;
        const QRectF textSlot(cursorX, background.top(), qMax<qreal>(0.0, availableWidth - trailingSpace),
            background.height());
        const QFontMetricsF metrics(font);
        const QString elided = metrics.elidedText(text, Qt::ElideRight, qRound(textSlot.width()));
        fluent::painting::drawVerticallyCenteredText(*painter, textSlot, elided);
        if (trailingWidth > 0) {
            const QRectF slot(background.right() - 8.0 - trailingWidth, background.top(), trailingWidth,
                background.height());
            painter->setFont(caption);
            painter->setPen(option.state & QStyle::State_Enabled ? colors.textSecondary : colors.textDisabled);
            fluent::painting::drawVerticallyCenteredText(*painter, slot,
                captionMetrics.elidedText(trailing, Qt::ElideRight, qRound(trailingWidth)), Qt::AlignRight);
        }
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize hint = QStyledItemDelegate::sizeHint(option, index);
        hint.setHeight(qMax(hint.height(), ::Spacing::ControlHeight::Standard + ::Spacing::Gap::Tight));
        hint.setWidth(hint.width() + 26);
        return hint;
    }

private:
    ListView* m_listView = nullptr;
};

// ── Section proxy delegate ────────────────────────────────────────────────────
// Wraps the user's delegate and adds extra space + section header painting
// for the first row of each section group.

class SectionProxyDelegate : public QStyledItemDelegate {
public:
    SectionProxyDelegate(ListView* listView, QObject* parent = nullptr)
        : QStyledItemDelegate(parent), m_listView(listView)
    {}

    void setInnerDelegate(QAbstractItemDelegate* d) { m_inner = d; }
    QAbstractItemDelegate* innerDelegate() const { return m_inner; }

    int sectionHeaderHeight() const
    {
        const QFont titleFont = m_listView->themeFont(Typography::FontRole::Title).toQFont();
        const QFontMetrics fm(titleFont);
        return fm.height() + 4; // text + separator(1px) + padding(3px)
    }

    bool isSectionStart(int row) const
    {
        if (!m_listView->sectionEnabled() || !m_listView->m_sectionKeyFunc)
            return false;
        if (row == 0)
            return true;
        auto* model = m_listView->model();
        if (!model || row >= model->rowCount())
            return false;
        return m_listView->m_sectionKeyFunc(row) != m_listView->m_sectionKeyFunc(row - 1);
    }

    QString sectionKey(int row) const
    {
        if (!m_listView->m_sectionKeyFunc)
            return {};
        return m_listView->m_sectionKeyFunc(row);
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize s = m_inner ? m_inner->sizeHint(option, index) : QStyledItemDelegate::sizeHint(option, index);
        if (isSectionStart(index.row())) {
            s.rheight() += sectionHeaderHeight();
        }
        return s;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const int row = index.row();
        const bool isStart = isSectionStart(row);
        const int headerH = isStart ? sectionHeaderHeight() : 0;

        if (isStart) {
            const auto& c = m_listView->themeColorsRef();
            const QFont titleFont = m_listView->themeFont(Typography::FontRole::Title).toQFont();
            const QFontMetrics titleFm(titleFont);
            const int hPad = ::Spacing::Padding::ListItemHorizontal;
            const int textH = titleFm.height();

            // Fill header background only when the list paints its own surface; when transparent,
            // the viewport backing store lacks alpha (CompositionMode_Clear would paint black),
            // so let the parent surface show through.
            QRect headerArea(option.rect.left(), option.rect.top(), option.rect.width(), headerH);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            if (m_listView->isBackgroundVisible()) {
                painter->fillRect(headerArea, c.bgLayer);
            }

            // Section title text
            QRect textRect(option.rect.left() + hPad, option.rect.top(), option.rect.width() - 2 * hPad, textH);
            painter->setFont(titleFont);
            painter->setPen(c.textPrimary);
            painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, sectionKey(row));

            // Separator line below text
            const int lineY = option.rect.top() + textH + 2;
            painter->setPen(QPen(c.strokeDefault, 1.0));
            painter->drawLine(option.rect.left() + hPad, lineY, option.rect.right() - hPad, lineY);

            painter->restore();
        }

        // Adjust rect for inner delegate (item content area only)
        QStyleOptionViewItem adjusted = option;
        adjusted.rect.setTop(option.rect.top() + headerH);

        // If mouse is actually in the section header zone, strip hover/press states
        // so the item below doesn't show false hover highlight
        if (isStart && (option.state & QStyle::State_MouseOver)) {
            QPoint mousePos = m_listView->viewport()->mapFromGlobal(QCursor::pos());
            if (mousePos.y() < option.rect.top() + headerH) {
                adjusted.state &= ~QStyle::State_MouseOver;
                adjusted.state &= ~QStyle::State_Sunken;
            }
        }

        if (m_inner) {
            m_inner->paint(painter, adjusted, index);
        } else {
            QStyledItemDelegate::paint(painter, adjusted, index);
        }
    }

private:
    ListView* m_listView = nullptr;
    QAbstractItemDelegate* m_inner = nullptr;
};

ListView::ListView(QWidget* parent) : QListView(parent)
{

    m_fontRole = Typography::FontRole::Body;

    setFrameStyle(QFrame::NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMouseTracking(true);
    setSpacing(2); // Outer spacing per item, keeping first/last rows clear of the border.

    QListView::setItemDelegate(new DefaultListItemDelegate(this));

    QListView::setSelectionMode(QAbstractItemView::SingleSelection);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    connect(this, &QAbstractItemView::clicked, this, [this](const QModelIndex& idx) { emit itemClicked(idx.row()); });

    m_vScrollBar = ::fluent::scrolling::createOverlayScrollBar(Qt::Vertical, this, verticalScrollBar(),
        QStringLiteral("fluentListViewScrollBar"));
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, &ListView::syncFluentScrollBar);

    m_hScrollBar = ::fluent::scrolling::createOverlayScrollBar(Qt::Horizontal, this, horizontalScrollBar(),
        QStringLiteral("fluentListViewHScrollBar"));
    connect(horizontalScrollBar(), &QScrollBar::rangeChanged, this, &ListView::syncFluentHScrollBar);

    // --- Overscroll bounce (shared controller) ---
    fluent::scrolling::OverscrollController::Hooks hooks;
    hooks.horizontalScrollBar = [this] { return horizontalScrollBar(); };
    hooks.isHorizontal = [this] { return flow() == LeftToRight; };
    hooks.scrollBar = [this] { return flow() == LeftToRight ? horizontalScrollBar() : verticalScrollBar(); };
    hooks.normalScroll = [this](qreal scrollPx) {
        QScrollBar* sb = flow() == LeftToRight ? horizontalScrollBar() : verticalScrollBar();
        const int before = sb->value();
        sb->setValue(before - qRound(scrollPx));
        return sb->value() != before;
    };
    hooks.onOverscrollChanged = [this] {
        if (viewport())
            viewport()->update();
        syncFluentScrollBar();
        syncFluentHScrollBar();
    };
    hooks.fallbackWheel = [this](QWheelEvent* e) { QListView::wheelEvent(e); };
    m_overscroll = new fluent::scrolling::OverscrollController(viewport(), kDiscreteWheelStepPx, std::move(hooks),
        this);

    // --- Selected indicator motion ---
    m_selectedIndicatorAnimation = new QVariantAnimation(this);
    m_selectedIndicatorAnimation->setDuration(themeAnimation().normal);
    m_selectedIndicatorAnimation->setEasingCurve(themeAnimation().decelerate);
    m_selectedIndicatorAnimation->setStartValue(0.0);
    m_selectedIndicatorAnimation->setEndValue(1.0);
    connect(m_selectedIndicatorAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        setSelectedIndicatorProgress(value.toReal());
        if (viewport())
            viewport()->update();
    });
    connect(m_selectedIndicatorAnimation, &QVariantAnimation::finished, this, [this]() {
        setSelectedIndicatorProgress(1.0);
        if (viewport())
            viewport()->update();
    });

    syncFluentScrollBar();
    syncFluentHScrollBar();
    onThemeUpdated();
}

ListView::~ListView()
{
    // Stop animations and detach external model/delegate before ~QListView so PySide6/Shiboken teardown doesn't race.
    if (m_selectedIndicatorAnimation)
        m_selectedIndicatorAnimation->stop();
    clearMultiSelectedIndicatorState();

    disconnectSelectedIndicatorModel();
    QListView::setItemDelegate(nullptr);
    QListView::setModel(nullptr);
}

void ListView::setModel(QAbstractItemModel* model)
{
    disconnectSelectedIndicatorModel();
    clearSelectedIndicatorState();
    QListView::setModel(model);
    connectSelectedIndicatorModel(model);
    if (usesMovingSelectedIndicator())
        updateSelectedIndicatorFromSelection();
}

void ListView::setSelectionModel(QItemSelectionModel* selectionModel)
{
    clearSelectedIndicatorState();
    QListView::setSelectionModel(selectionModel);
    if (usesMovingSelectedIndicator())
        updateSelectedIndicatorFromSelection();
}

// ── Selection mode ────────────────────────────────────────────────────────────

void ListView::setSelectionMode(SelectionMode mode)
{
    if (m_selectionMode == mode)
        return;
    m_selectionMode = mode;

    switch (mode) {
    case SelectionMode::None:
        QListView::setSelectionMode(QAbstractItemView::NoSelection);
        break;
    case SelectionMode::Single:
        QListView::setSelectionMode(QAbstractItemView::SingleSelection);
        break;
    case SelectionMode::Multiple:
        QListView::setSelectionMode(QAbstractItemView::MultiSelection);
        break;
    case SelectionMode::Extended:
        QListView::setSelectionMode(QAbstractItemView::ExtendedSelection);
        break;
    }
    clearSelectedIndicatorState();
    if (usesMovingSelectedIndicator())
        updateSelectedIndicatorFromSelection();
    else if (usesRevealSelectedIndicators() && selectionModel())
        syncMultiSelectedIndicators(QItemSelection(), QItemSelection());
    emit selectionModeChanged();
}

// ── Flow ──────────────────────────────────────────────────────────────────────

ListView::Flow ListView::flow() const
{
    return QListView::flow();
}

void ListView::setFlow(Flow f)
{
    if (QListView::flow() == f)
        return;
    // Drop any active overscroll before switching scroll axes.
    if (m_overscroll)
        m_overscroll->cancel();
    QListView::setFlow(f);
    // Horizontal flow needs ScrollPerPixel so wheel pixelDelta maps 1:1 instead of jumping whole items.
    if (f == LeftToRight) {
        setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    }
    if (usesMovingSelectedIndicator())
        refreshSelectedIndicatorGeometry(true);
    syncFluentScrollBar();
    syncFluentHScrollBar();
    emit flowChanged();
}

// ── Appearance properties ────────────────────────────────────────────────────

void ListView::setFontRole(Typography::FontRole role)
{
    if (m_fontRole == role)
        return;
    m_fontRole = role;
    applyThemeStyle();
    emit fontRoleChanged();
}

void ListView::setTrailingTextRole(int role)
{
    role = qMax(-1, role);
    if (m_trailingTextRole == role)
        return;
    m_trailingTextRole = role;
    viewport()->update();
    emit trailingTextRoleChanged();
}

void ListView::setBorderVisible(bool visible)
{
    if (m_borderVisible == visible)
        return;
    m_borderVisible = visible;
    update();
    emit borderVisibleChanged();
}

void ListView::setBackgroundVisible(bool visible)
{
    if (m_backgroundVisible == visible)
        return;
    m_backgroundVisible = visible;
    if (viewport())
        viewport()->update();
    emit backgroundVisibleChanged();
}

void ListView::setHeader(QWidget* widget)
{
    if (m_header == widget)
        return;

    if (m_header) {
        m_header->hide();
        if (m_ownsHeader) {
            m_header->deleteLater();
        }
    }
    m_header = widget;
    m_ownsHeader = false;

    if (m_header) {
        m_header->setParent(this);
        m_header->show();
    }
    updateViewportMargins();
    layoutHeader();
    layoutFooter();
    syncFluentScrollBar();
    emit headerChanged();
}

void ListView::setFooter(QWidget* widget)
{
    if (m_footer == widget)
        return;

    if (m_footer) {
        m_footer->hide();
        if (m_ownsFooter) {
            m_footer->deleteLater();
        }
    }
    m_footer = widget;
    m_ownsFooter = false;

    if (m_footer) {
        m_footer->setParent(this);
        m_footer->show();
    }
    updateViewportMargins();
    layoutHeader();
    layoutFooter();
    syncFluentScrollBar();
    emit footerChanged();
}

void ListView::setHeaderText(const QString& text)
{
    if (m_headerText == text)
        return;
    m_headerText = text;

    if (text.isEmpty()) {
        if (m_ownsHeader) {
            setHeader(nullptr);
        }
    } else {
        auto* lbl = m_ownsHeader ? qobject_cast<QLabel*>(m_header) : nullptr;
        if (!lbl) {
            lbl = new QLabel(this);
            lbl->setObjectName(QStringLiteral("fluentListViewHeader"));
            lbl->setIndent(::Spacing::Padding::ListItemHorizontal);
            setHeader(lbl);
            m_ownsHeader = true;
        }
        lbl->setText(text);
        applyThemeStyle(); // Ensure font is applied before computing sizeHint.
    }
    emit headerTextChanged();
}

void ListView::setFooterText(const QString& text)
{
    if (m_footerText == text)
        return;
    m_footerText = text;

    if (text.isEmpty()) {
        if (m_ownsFooter) {
            setFooter(nullptr);
        }
    } else {
        auto* lbl = m_ownsFooter ? qobject_cast<QLabel*>(m_footer) : nullptr;
        if (!lbl) {
            lbl = new QLabel(this);
            lbl->setObjectName(QStringLiteral("fluentListViewFooter"));
            lbl->setIndent(::Spacing::Padding::ListItemHorizontal);
            setFooter(lbl);
            m_ownsFooter = true;
        }
        lbl->setText(text);
        applyThemeStyle();
    }
    emit footerTextChanged();
}

void ListView::setPlaceholderText(const QString& text)
{
    if (m_placeholderText == text)
        return;
    m_placeholderText = text;
    if (viewport())
        viewport()->update();
    emit placeholderTextChanged();
}

// ── Drag reorder ──────────────────────────────────────────────────────────────

void ListView::setCanReorderItems(bool enabled)
{
    if (m_canReorderItems == enabled)
        return;
    m_canReorderItems = enabled;
    emit canReorderItemsChanged();
}

bool ListView::isScrollChainingEnabled() const
{
    return m_overscroll->isScrollChainingEnabled();
}

void ListView::setScrollChainingEnabled(bool enabled)
{
    if (m_overscroll->isScrollChainingEnabled() == enabled)
        return;
    m_overscroll->setScrollChainingEnabled(enabled);
    emit scrollChainingEnabledChanged();
}

// ── Section ───────────────────────────────────────────────────────────────────

void ListView::setSectionEnabled(bool enabled)
{
    if (m_sectionEnabled == enabled)
        return;
    m_sectionEnabled = enabled;
    installSectionProxy();
    if (viewport())
        viewport()->update();
    emit sectionEnabledChanged();
}

void ListView::setSectionKeyFunction(SectionKeyFunc func)
{
    m_sectionKeyFunc = std::move(func);
    installSectionProxy();
    if (m_sectionEnabled && viewport())
        viewport()->update();
}

void ListView::installSectionProxy()
{
    const bool need = m_sectionEnabled && m_sectionKeyFunc;

    if (need) {
        if (!m_sectionProxy) {
            // Capture the user's current delegate before wrapping
            m_userDelegate = itemDelegate();
            auto* proxy = new SectionProxyDelegate(this, this);
            proxy->setInnerDelegate(m_userDelegate);
            m_sectionProxy = proxy;
            QAbstractItemView::setItemDelegate(proxy);
        }
    } else if (m_sectionProxy) {
        // Restore the user's original delegate
        if (m_userDelegate) {
            QAbstractItemView::setItemDelegate(m_userDelegate);
        }
        m_sectionProxy->deleteLater();
        m_sectionProxy = nullptr;
        m_userDelegate = nullptr;
    }
}

// ── Selection API ─────────────────────────────────────────────────────────────

int ListView::selectedIndex() const
{
    if (!selectionModel())
        return -1;
    auto idxList = selectionModel()->selectedIndexes();
    return idxList.isEmpty() ? -1 : idxList.first().row();
}

QList<int> ListView::selectedRows() const
{
    QSet<int> seen;
    if (!selectionModel())
        return {};
    for (const auto& idx : selectionModel()->selectedIndexes())
        seen.insert(idx.row());
    QList<int> rows(seen.begin(), seen.end());
    std::sort(rows.begin(), rows.end());
    return rows;
}

void ListView::setSelectedIndex(int index)
{
    const QAbstractItemModel* m = model();
    if (!m || index < 0 || index >= m->rowCount()) {
        clearSelection();
        clearSelectedIndicatorState();
        return;
    }
    const QModelIndex idx = m->index(index, 0);
    if (isVisible()) {
        setCurrentIndex(idx);
    } else {
        // Skip scrollTo before showing; the viewport is not laid out yet.
        selectionModel()->setCurrentIndex(idx,
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Current | QItemSelectionModel::Rows);
    }
}

void ListView::applyPointerSelection(const QModelIndex& index, QMouseEvent* event)
{
    if (!selectionModel() || !index.isValid())
        return;
    const Qt::ItemFlags flags = index.flags();
    if (!flags.testFlag(Qt::ItemIsEnabled) || !flags.testFlag(Qt::ItemIsSelectable)) {
        return;
    }

    switch (m_selectionMode) {
    case SelectionMode::None:
        selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
        return;
    case SelectionMode::Single:
        selectionModel()->setCurrentIndex(index,
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Current | QItemSelectionModel::Rows);
        return;
    case SelectionMode::Multiple:
        selectionModel()->select(index, QItemSelectionModel::Toggle | QItemSelectionModel::Rows);
        selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
        return;
    case SelectionMode::Extended:
        break;
    }

    const Qt::KeyboardModifiers modifiers = event ? event->modifiers() : Qt::NoModifier;
    const bool toggle = modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::MetaModifier);
    const bool range = modifiers.testFlag(Qt::ShiftModifier);

    if (range && model()) {
        const QModelIndex anchor = currentIndex().isValid() ? currentIndex() : index;
        const int firstRow = qMin(anchor.row(), index.row());
        const int lastRow = qMax(anchor.row(), index.row());
        QItemSelection selection(model()->index(firstRow, index.column(), index.parent()),
            model()->index(lastRow, index.column(), index.parent()));
        selectionModel()->select(selection,
            (toggle ? QItemSelectionModel::Select : QItemSelectionModel::ClearAndSelect) | QItemSelectionModel::Rows);
        selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
        return;
    }

    if (toggle) {
        selectionModel()->select(index, QItemSelectionModel::Toggle | QItemSelectionModel::Rows);
        selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
        return;
    }

    selectionModel()->setCurrentIndex(index,
        QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Current | QItemSelectionModel::Rows);
}

void ListView::setSelectedIndicatorAnimationEnabled(bool enabled)
{
    if (m_selectedIndicatorAnimationEnabled == enabled)
        return;
    m_selectedIndicatorAnimationEnabled = enabled;
    if (!enabled) {
        if (m_selectedIndicatorAnimation)
            m_selectedIndicatorAnimation->stop();
        clearMultiSelectedIndicatorState();
        setSelectedIndicatorProgress(1.0);
        if (viewport())
            viewport()->update();
    }
    emit selectedIndicatorAnimationEnabledChanged();
}

void ListView::setSelectionIndicatorVisible(bool visible)
{
    if (m_selectionIndicatorVisible == visible)
        return;
    m_selectionIndicatorVisible = visible;
    if (visible && usesMovingSelectedIndicator())
        updateSelectedIndicatorFromSelection();
    if (viewport())
        viewport()->update();
    emit selectionIndicatorVisibleChanged();
}

QRectF ListView::selectedIndicatorRect() const
{
    return selectedIndicatorRect(m_selectedIndicatorProgress);
}

QRectF ListView::selectedIndicatorRect(qreal progress) const
{
    if (!m_selectionIndicatorVisible || !usesMovingSelectedIndicator())
        return {};
    if (!m_currentIndicatorIndex.isValid())
        return {};

    const QRectF target = selectedIndicatorBaseRect(QModelIndex(m_currentIndicatorIndex));
    if (target.isEmpty())
        return {};

    if (!m_previousIndicatorIndex.isValid() || m_selectedIndicatorMotionDirection == IndicatorMotionDirection::None) {
        return target;
    }

    const QRectF previous = selectedIndicatorBaseRect(QModelIndex(m_previousIndicatorIndex));
    if (previous.isEmpty())
        return target;

    const qreal clamped = qBound(0.0, progress, 1.0);
    if (qFuzzyCompare(clamped + 1.0, 2.0))
        return target;
    if (qFuzzyCompare(clamped + 1.0, 1.0))
        return previous;
    return interpolatedSelectedIndicatorRect(previous, target, clamped);
}

QRectF ListView::selectedIndicatorRectForRow(int row) const
{
    if (!m_selectionIndicatorVisible)
        return {};
    if (usesMovingSelectedIndicator())
        return row == selectedIndex() ? selectedIndicatorRect() : QRectF();

    if (!model() || row < 0 || row >= model()->rowCount())
        return {};
    const QModelIndex index = model()->index(row, 0);
    return selectedIndicatorRectForRow(row, multiSelectedIndicatorProgress(index));
}

QRectF ListView::selectedIndicatorRectForRow(int row, qreal progress) const
{
    if (!m_selectionIndicatorVisible || !model() || row < 0 || row >= model()->rowCount())
        return {};

    const QModelIndex index = model()->index(row, 0);
    if (!selectionModel() || !selectionModel()->isSelected(index))
        return {};

    const QRectF baseRect = selectedIndicatorBaseRect(index);
    if (baseRect.isEmpty())
        return {};

    if (usesMovingSelectedIndicator())
        return index == QModelIndex(m_currentIndicatorIndex) ? selectedIndicatorRect(progress) : QRectF();
    if (!usesRevealSelectedIndicators())
        return {};
    return revealedSelectedIndicatorRect(baseRect, progress);
}

::fluent::scrolling::ScrollBar* ListView::verticalFluentScrollBar() const
{
    return m_vScrollBar;
}

::fluent::scrolling::ScrollBar* ListView::horizontalFluentScrollBar() const
{
    return m_hScrollBar;
}

// ── Drag reorder events ───────────────────────────────────────────────────────

QPixmap ListView::renderItemPixmap(int row) const
{
    if (!model() || row < 0 || row >= model()->rowCount())
        return {};

    QModelIndex idx = model()->index(row, 0);
    QRect rect = QListView::visualRect(idx);
    if (rect.isEmpty())
        return {};

    // Use full viewport width for the snapshot so it looks like the real row.
    // If a SectionProxyDelegate is active, use the inner delegate directly
    // so the snapshot doesn't include section header area.
    QAbstractItemDelegate* del = itemDelegate();
    int h = rect.height();
    if (auto* proxy = dynamic_cast<SectionProxyDelegate*>(del)) {
        del = proxy->innerDelegate() ? proxy->innerDelegate() : del;
        // Subtract section header height for section-start rows
        if (proxy->isSectionStart(row))
            h -= proxy->sectionHeaderHeight();
    }
    const int w = viewport()->width();

    const qreal dpr = devicePixelRatioF();
    QPixmap pix(QSize(w, h) * dpr);
    pix.setDevicePixelRatio(dpr);
    pix.fill(painting::surroundingSurface(this, themeColorsRef().bgLayer).color);

    FluentRasterCachePainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    QStyleOptionViewItem opt;
    FLUENT_INIT_VIEW_ITEM_OPTION(&opt);
    opt.rect = QRect(0, 0, w, h);
    opt.state |= QStyle::State_Selected | QStyle::State_Enabled;
    opt.state &= ~QStyle::State_MouseOver;
    del->paint(&p, opt, idx);
    p.end();

    return pix;
}

int ListView::dropIndicatorRow(const QPoint& pos) const
{
    if (!model())
        return 0;
    const int count = model()->rowCount();
    if (count == 0)
        return 0;

    // During drag, use displaced visual positions for hit testing
    // so the indicator follows the actual visual layout.
    if (m_isDragging) {
        const int displacement = QListView::visualRect(model()->index(m_dragSourceRow, 0)).height();
        const int first = flow() == TopToBottom ? firstCandidateRow(*this, pos.y() - displacement) : 0;
        for (int i = first; i < count; ++i) {
            if (i == m_dragSourceRow)
                continue;
            QRect rect = QListView::visualRect(model()->index(i, 0));
            rect.translate(0, qRound(m_dragOffsets.value(i, 0.0)));
            if (pos.y() < rect.center().y())
                return i;
        }
        return count;
    }

    // Non-drag: standard hit test
    QModelIndex idx = indexAt(pos);
    if (!idx.isValid())
        return count;
    QRect rect = visualRect(idx);
    if (pos.y() > rect.center().y())
        return idx.row() + 1;
    return idx.row();
}

// ── Paint ─────────────────────────────────────────────────────────────────────

void ListView::paintEvent(QPaintEvent* event)
{
    const auto& c = themeColorsRef();
    const int r = CornerRadius::Control;
    // Clear stale pixels on real OS backdrops unless the caller preserves an opaque parent surface.
    if (m_backgroundVisible) {
        QPainter p(viewport());
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(viewport()->rect(), c.bgLayer);
        p.end();
    } else if (detail::shouldClearCompositedViewport(this)) {
        QPainter p(viewport());
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(viewport()->rect(), Qt::transparent);
        p.end();
    }

    const bool isEmpty = !model() || model()->rowCount() == 0;
    if (isEmpty && !m_placeholderText.isEmpty()) {
        QPainter ph(viewport());
        ph.setRenderHint(QPainter::Antialiasing);
        ph.setPen(c.textTertiary);
        ph.setFont(themeFont(m_fontRole).toQFont());
        ph.drawText(viewport()->rect(), Qt::AlignCenter, m_placeholderText);
        ph.end();
    }

    // During drag, visualRect() temporarily shifts displaced rows.
    m_paintingWithOffsets = !m_dragOffsets.isEmpty();
    QListView::paintEvent(event);
    m_paintingWithOffsets = false;

    if (m_pressedRow >= 0 && m_pressedHoverRow >= 0) {
        QPainter hp(viewport());
        hp.setRenderHint(QPainter::Antialiasing);
        paintPressedHoverFeedback(hp);
        hp.end();
    }

    if (!m_isDragging) {
        QPainter ip(viewport());
        ip.setRenderHint(QPainter::Antialiasing);
        paintSelectedIndicator(ip);
        ip.end();
    }

    if (m_isDragging && m_dropTargetRow >= 0 && model()) {
        m_paintingWithOffsets = !m_dragOffsets.isEmpty();
        QPainter dp(viewport());
        dp.setRenderHint(QPainter::Antialiasing);

        int y;
        if (m_dropTargetRow < model()->rowCount()) {
            y = visualRect(model()->index(m_dropTargetRow, 0)).top();
        } else {
            QRect lastRect = visualRect(model()->index(model()->rowCount() - 1, 0));
            y = lastRect.bottom() + 1;
        }

        const auto& clr = themeColorsRef();
        dp.setPen(QPen(clr.accentDefault, 2.0));
        dp.drawLine(::Spacing::Padding::ListItemHorizontal, y,
            viewport()->width() - ::Spacing::Padding::ListItemHorizontal, y);
        const int circleR = 3;
        dp.setBrush(clr.accentDefault);
        dp.setPen(Qt::NoPen);
        dp.drawEllipse(QPoint(::Spacing::Padding::ListItemHorizontal, y), circleR, circleR);
        dp.drawEllipse(QPoint(viewport()->width() - ::Spacing::Padding::ListItemHorizontal, y), circleR, circleR);
        m_paintingWithOffsets = false;
        dp.end();
    }

    // --- 3.8 Drag ghost layer. zh_CN: 拖拽浮动图层。---
    if (m_isDragging && !m_dragPixmap.isNull()) {
        QPainter fp(viewport());
        fp.setRenderHint(QPainter::Antialiasing);
        fp.setOpacity(0.85);
        const int pixH = qRound(m_dragPixmap.height() / m_dragPixmap.devicePixelRatio());
        QPoint pixPos(0, m_dragCurrentPos.y() - pixH / 2);
        fluentDrawPixmapAt(fp, pixPos, m_dragPixmap);
        fp.end();
    }

    // Cover outer rounded corners with surrounding background (antialiased replacement for setMask).
    if (m_borderVisible || m_backgroundVisible) {
        QPainter cp(viewport());
        cp.setRenderHint(QPainter::Antialiasing);

        QPainterPath fullRect;
        fullRect.addRect(QRectF(viewport()->rect()));
        QPainterPath roundedArea;
        roundedArea.addRoundedRect(QRectF(viewport()->rect()), r, r);
        QPainterPath corners = fullRect - roundedArea;

        const auto surface = painting::surroundingSurface(this, c.bgCanvas);
        cp.setCompositionMode(surface.composition);
        cp.fillPath(corners, surface.color);
        cp.end();
    }

    // --- 5. Container border. zh_CN: 容器边框。---
    if (m_borderVisible) {
        QPainter bp(viewport());
        bp.setRenderHint(QPainter::Antialiasing);

        QPainterPath borderPath;
        borderPath.addRoundedRect(QRectF(viewport()->rect()).adjusted(0.5, 0.5, -0.5, -0.5), r, r);
        bp.setPen(QPen(c.strokeDefault, 1.0));
        bp.setBrush(Qt::NoBrush);
        bp.drawPath(borderPath);
        bp.end();
    }
}

// ── Layout ────────────────────────────────────────────────────────────────────

void ListView::resizeEvent(QResizeEvent* event)
{
    QListView::resizeEvent(event);
    syncFluentScrollBar();
    syncFluentHScrollBar();
    layoutHeader();
    layoutFooter();
    if (usesMovingSelectedIndicator())
        refreshSelectedIndicatorGeometry(false);
    else if (viewport())
        viewport()->update();
}

void ListView::showEvent(QShowEvent* event)
{
    QListView::showEvent(event);
    updateViewportMargins();
    syncFluentScrollBar();
    syncFluentHScrollBar();
    layoutHeader();
    layoutFooter();
    // Re-anchor only on first show or if selection changed while hidden so normal re-shows preserve scroll position.
    if (m_revealSelectionOnShow && currentIndex().isValid()) {
        scrollTo(currentIndex(), QAbstractItemView::EnsureVisible);
    }
    m_revealSelectionOnShow = false;
    if (usesMovingSelectedIndicator()) {
        updateSelectedIndicatorFromSelection();
        refreshSelectedIndicatorGeometry(true);
    } else if (usesRevealSelectedIndicators()) {
        syncMultiSelectedIndicators(QItemSelection(), QItemSelection());
    }
    QTimer::singleShot(0, this, [this]() {
        syncFluentScrollBar();
        syncFluentHScrollBar();
        if (usesMovingSelectedIndicator())
            refreshSelectedIndicatorGeometry(true);
        else if (viewport())
            viewport()->update();
    });
}

void ListView::changeEvent(QEvent* event)
{
    QListView::changeEvent(event);
    if (event->type() == QEvent::EnabledChange) {
        applyThemeStyle(false);
        if (viewport())
            viewport()->update();
    }
}

bool ListView::isPointInSectionHeader(const QPoint& viewportPos) const
{
    if (!m_sectionEnabled || !m_sectionProxy)
        return false;

    auto* proxy = static_cast<SectionProxyDelegate*>(m_sectionProxy);
    if (!proxy)
        return false;

    QModelIndex idx = indexAt(viewportPos);
    if (!idx.isValid())
        return false;

    if (!proxy->isSectionStart(idx.row()))
        return false;

    // The section header occupies the top portion of the visual rect
    QRect vr = visualRect(idx);
    int headerH = proxy->sectionHeaderHeight();
    return viewportPos.y() < vr.top() + headerH;
}

void ListView::mousePressEvent(QMouseEvent* event)
{
    m_pressedRow = -1;
    updatePressedHoverRow(-1);
    m_dragSourceRow = -1;

    if (isPointInSectionHeader(event->pos())) {
        event->accept();
        return; // Swallow click on section header area
    }

    if (event->button() == Qt::LeftButton) {
        const QModelIndex idx = indexAt(event->pos());
        if (idx.isValid()) {
            m_pressedRow = idx.row();
            updatePressedHoverRow(idx.row());
            m_dragStartPos = event->pos();
            if (m_canReorderItems)
                m_dragSourceRow = idx.row();
            setFocus(Qt::MouseFocusReason);
            QPointer<ListView> guard(this);
            emit pressed(idx);
            if (!guard)
                return;
            event->accept();
            return;
        }
    }

    QListView::mousePressEvent(event);
}

void ListView::mouseMoveEvent(QMouseEvent* event)
{
    if (m_canReorderItems && m_dragSourceRow >= 0 && (event->buttons() & Qt::LeftButton)) {
        if (!m_isDragging) {
            if ((event->pos() - m_dragStartPos).manhattanLength() >= QApplication::startDragDistance()) {
                // Grab snapshot BEFORE setting m_isDragging to avoid capturing ghost overlay
                m_dragPixmap = renderItemPixmap(m_dragSourceRow);
                m_isDragging = true;
                updatePressedHoverRow(-1);
                if (usesMovingSelectedIndicator())
                    refreshSelectedIndicatorGeometry(true);
            }
        }

        if (m_isDragging) {
            m_dragCurrentPos = event->pos();
            int target = dropIndicatorRow(event->pos());
            if (target != m_dropTargetRow) {
                m_dropTargetRow = target;
                updateDragDisplacement();
            }
            viewport()->update();
            event->accept();
            return;
        }
    }

    if (m_pressedRow >= 0 && (event->buttons() & Qt::LeftButton)) {
        if (isPointInSectionHeader(event->pos())) {
            updatePressedHoverRow(-1);
        } else {
            const QModelIndex hover = indexAt(event->pos());
            updatePressedHoverRow(hover.isValid() ? hover.row() : -1);
        }
        event->accept();
        return;
    }

    QListView::mouseMoveEvent(event);
}

void ListView::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_isDragging && event->button() == Qt::LeftButton) {
        int src = m_dragSourceRow;
        int dst = m_dropTargetRow;

        if (dst >= 0 && src >= 0 && model()) {
            if (src < dst)
                dst--;
            if (src != dst && src < model()->rowCount()) {
                int destRow = (src < dst) ? dst + 1 : dst;
                bool moved = model()->moveRow(QModelIndex(), src, QModelIndex(), destRow);
                if (!moved) {
                    // QStandardItemModel doesn't implement moveRow — use takeRow/insertRow
                    if (auto* sim = qobject_cast<QStandardItemModel*>(model())) {
                        auto row = sim->takeRow(src);
                        sim->insertRow(dst, row);
                        moved = true;
                    }
                }
                if (moved) {
                    setCurrentIndex(model()->index(dst, 0));
                    QPointer<ListView> guard(this);
                    emit itemReordered(src, dst);
                    if (!guard)
                        return;
                }
            }
        }

        m_isDragging = false;
        m_pressedRow = -1;
        updatePressedHoverRow(-1);
        m_dragSourceRow = -1;
        m_dropTargetRow = -1;
        m_dragPixmap = QPixmap();
        clearDragAnimations();
        if (usesMovingSelectedIndicator())
            refreshSelectedIndicatorGeometry(true);
        else if (viewport())
            viewport()->update();
        viewport()->update();
        event->accept();
        return;
    }

    if (event->button() == Qt::LeftButton && m_pressedRow >= 0) {
        const QModelIndex released = indexAt(event->pos());
        const bool clickOnPressedItem = released.isValid() && released.row() == m_pressedRow;
        if (clickOnPressedItem) {
            applyPointerSelection(released, event);
            QPointer<ListView> guard(this);
            // Emit clicked() manually because mousePressEvent bypassed QListView::mousePressEvent.
            emit clicked(released);
            if (!guard)
                return;
        }
        m_pressedRow = -1;
        updatePressedHoverRow(-1);
        m_dragSourceRow = -1;
        event->accept();
        return;
    }

    if (m_canReorderItems) {
        m_pressedRow = -1;
        updatePressedHoverRow(-1);
        m_dragSourceRow = -1;
    }
    QListView::mouseReleaseEvent(event);
}

void ListView::enterEvent(FluentEnterEvent* event)
{
    setViewportHovered(true);
    QListView::enterEvent(event);
}

void ListView::leaveEvent(QEvent* event)
{
    setViewportHovered(false);
    if (m_pressedRow >= 0)
        updatePressedHoverRow(-1);
    QListView::leaveEvent(event);
}

// Wheel and bounce handling live in fluent::scrolling::OverscrollController
// (phase-based trackpad, NoScrollPhase pixel touchpad, and discrete wheel/RDP paths).

void ListView::wheelEvent(QWheelEvent* event)
{
    m_overscroll->handleWheel(event);
}

void ListView::currentChanged(const QModelIndex& current, const QModelIndex& previous)
{
    if (!isVisible() && current != previous)
        m_revealSelectionOnShow = true;
    QListView::currentChanged(current, previous);
    Q_UNUSED(current)
    if (usesMovingSelectedIndicator())
        updateSelectedIndicatorFromSelection(previous);
}

void ListView::selectionChanged(const QItemSelection& selected, const QItemSelection& deselected)
{
    const QPointer<ListView> guard(this);
    compatibility::detail::updateListViewSelection(
        this, selected, deselected,
        [this](const QItemSelection& added, const QItemSelection& removed) {
            QListView::selectionChanged(added, removed);
        },
        [this](const QItemSelection& added, const QItemSelection& removed) {
            QAbstractItemView::selectionChanged(added, removed);
        });
    if (!guard)
        return;
    if (usesMovingSelectedIndicator())
        updateSelectedIndicatorFromSelection();
    else
        syncMultiSelectedIndicators(selected, deselected);
}

void ListView::scrollContentsBy(int dx, int dy)
{
    QListView::scrollContentsBy(dx, dy);
    if (usesMovingSelectedIndicator())
        refreshSelectedIndicatorGeometry(false);
    else if (viewport())
        viewport()->update();
}

int ListView::verticalOffset() const
{
    // Apply active-axis overscroll; m_overscroll may be null while QListView queries offsets during construction.
    const qreal overscroll = (m_overscroll && flow() != LeftToRight) ? m_overscroll->value() : 0.0;
    return QListView::verticalOffset() - qRound(overscroll);
}

int ListView::horizontalOffset() const
{
    const qreal overscroll = (m_overscroll && flow() == LeftToRight) ? m_overscroll->value() : 0.0;
    return QListView::horizontalOffset() - qRound(overscroll);
}

QRect ListView::visualRect(const QModelIndex& index) const
{
    QRect r = QListView::visualRect(index);
    if (m_paintingWithOffsets && index.isValid()) {
        if (m_isDragging && index.row() == m_dragSourceRow) {
            // Hide source row: move off-screen so QListView won't paint it
            r.moveTop(-r.height() * 2);
            return r;
        }
        r.translate(0, qRound(m_dragOffsets.value(index.row(), 0.0)));
    }
    return r;
}

void ListView::connectSelectedIndicatorModel(QAbstractItemModel* model)
{
    if (!model)
        return;

    m_indicatorModelAboutToResetConnection = connect(model, &QAbstractItemModel::modelAboutToBeReset, this,
        &ListView::clearSelectedIndicatorState);
    m_indicatorModelResetConnection = connect(model, &QAbstractItemModel::modelReset, this,
        &ListView::clearSelectedIndicatorState);
    m_indicatorRowsAboutToBeRemovedConnection = connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, this,
        [this](const QModelIndex&, int, int) { clearSelectedIndicatorState(); });
    m_indicatorRowsMovedConnection = connect(model, &QAbstractItemModel::rowsMoved, this,
        [this](const QModelIndex&, int, int, const QModelIndex&, int) {
            if (usesMovingSelectedIndicator())
                refreshSelectedIndicatorGeometry(true);
            else if (viewport())
                viewport()->update();
        });
    m_indicatorLayoutChangedConnection = connect(model, &QAbstractItemModel::layoutChanged, this, [this]() {
        if (usesMovingSelectedIndicator())
            refreshSelectedIndicatorGeometry(true);
        else if (viewport())
            viewport()->update();
    });
}

void ListView::disconnectSelectedIndicatorModel()
{
    QObject::disconnect(m_indicatorModelAboutToResetConnection);
    QObject::disconnect(m_indicatorModelResetConnection);
    QObject::disconnect(m_indicatorRowsAboutToBeRemovedConnection);
    QObject::disconnect(m_indicatorRowsMovedConnection);
    QObject::disconnect(m_indicatorLayoutChangedConnection);
    m_indicatorModelAboutToResetConnection = QMetaObject::Connection();
    m_indicatorModelResetConnection = QMetaObject::Connection();
    m_indicatorRowsAboutToBeRemovedConnection = QMetaObject::Connection();
    m_indicatorRowsMovedConnection = QMetaObject::Connection();
    m_indicatorLayoutChangedConnection = QMetaObject::Connection();
}

void ListView::clearSelectedIndicatorState()
{
    if (m_selectedIndicatorAnimation)
        m_selectedIndicatorAnimation->stop();
    clearMultiSelectedIndicatorState();
    m_previousIndicatorIndex = QPersistentModelIndex();
    m_currentIndicatorIndex = QPersistentModelIndex();
    setSelectedIndicatorMotionDirection(IndicatorMotionDirection::None);
    setSelectedIndicatorProgress(1.0);
    if (viewport())
        viewport()->update();
}

void ListView::clearMultiSelectedIndicatorState()
{
    for (auto it = m_multiIndicatorAnimations.begin(); it != m_multiIndicatorAnimations.end(); ++it) {
        if (it.value()) {
            it.value()->stop();
            it.value()->deleteLater();
        }
    }
    m_multiIndicatorAnimations.clear();
}

void ListView::updateSelectedIndicatorFromSelection(const QModelIndex& previous)
{
    updateSelectedIndicatorForIndex(normalizedSelectedModelIndex(), previous);
}

void ListView::updateSelectedIndicatorForIndex(const QModelIndex& current, const QModelIndex& previous)
{
    if (!current.isValid() || !isSelectedIndicatorEndpointUsable(current)) {
        clearSelectedIndicatorState();
        return;
    }

    if (m_currentIndicatorIndex.isValid() && current == m_currentIndicatorIndex) {
        refreshSelectedIndicatorGeometry(false);
        return;
    }

    QPersistentModelIndex previousIndex = m_currentIndicatorIndex;
    if (!previousIndex.isValid() && previous.isValid())
        previousIndex = QPersistentModelIndex(previous);

    const QRectF targetRect = selectedIndicatorBaseRect(current);
    if (targetRect.isEmpty()) {
        clearSelectedIndicatorState();
        return;
    }

    const bool hasUsablePrevious = previousIndex.isValid() && isSelectedIndicatorEndpointUsable(previousIndex);

    const auto direction =
        hasUsablePrevious ? classifySelectedIndicatorDirection(previousIndex, current) : IndicatorMotionDirection::None;
    const bool canAnimate = hasUsablePrevious && direction != IndicatorMotionDirection::None && !m_isDragging;

    m_previousIndicatorIndex = canAnimate ? previousIndex : QPersistentModelIndex();
    m_currentIndicatorIndex = QPersistentModelIndex(current);
    setSelectedIndicatorMotionDirection(canAnimate ? direction : IndicatorMotionDirection::None);
    startSelectedIndicatorAnimation(canAnimate && m_selectedIndicatorAnimationEnabled);
}

QModelIndex ListView::normalizedSelectedModelIndex() const
{
    const QAbstractItemModel* m = model();
    const int row = selectedIndex();
    if (!m || row < 0 || row >= m->rowCount())
        return {};
    return m->index(row, 0);
}

bool ListView::isSelectedIndicatorEndpointUsable(const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != model())
        return false;
    if (isRowHidden(index.row()))
        return false;
    return !selectedIndicatorBaseRect(index).isEmpty();
}

bool ListView::usesMovingSelectedIndicator() const
{
    return m_selectionMode == SelectionMode::Single;
}

bool ListView::usesRevealSelectedIndicators() const
{
    return m_selectionMode == SelectionMode::Multiple || m_selectionMode == SelectionMode::Extended;
}

QRectF ListView::selectedIndicatorBaseRect(const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != model() || !viewport())
        return {};

    const QRect itemRect = QListView::visualRect(index);
    if (itemRect.isEmpty() || !viewport()->rect().intersects(itemRect))
        return {};

    const QRectF bgRect = QRectF(itemRect).adjusted(2.0, 1.0, -2.0, -1.0);
    if (bgRect.isEmpty())
        return {};

    if (flow() == LeftToRight) {
        const qreal indicatorH = 3.0;
        const qreal indicatorW = qBound(16.0, bgRect.width() * 0.45, 24.0);
        const qreal indicatorX = bgRect.center().x() - indicatorW / 2.0;
        const qreal indicatorY = bgRect.bottom() - indicatorH - 4.0;
        return QRectF(indicatorX, indicatorY, indicatorW, indicatorH);
    }

    const qreal indicatorW = 3.0;
    const qreal indicatorH = 16.0;
    const qreal indicatorX = bgRect.left() + 4.0;
    const qreal indicatorY = bgRect.center().y() - indicatorH / 2.0;
    return QRectF(indicatorX, indicatorY, indicatorW, indicatorH);
}

QRectF ListView::revealedSelectedIndicatorRect(const QRectF& baseRect, qreal progress) const
{
    if (baseRect.isEmpty())
        return {};

    const qreal clamped = qBound(0.0, progress, 1.0);
    const qreal scale = 0.35 + 0.65 * clamped;
    if (flow() == LeftToRight) {
        const qreal width = baseRect.width() * scale;
        return QRectF(baseRect.center().x() - width / 2.0, baseRect.top(), width, baseRect.height());
    }

    const qreal height = baseRect.height() * scale;
    return QRectF(baseRect.left(), baseRect.center().y() - height / 2.0, baseRect.width(), height);
}

QRectF ListView::interpolatedSelectedIndicatorRect(const QRectF& previous, const QRectF& target, qreal progress) const
{
    const qreal leading = indicatorLeadingProgress(progress);
    const qreal trailing = indicatorTrailingProgress(progress);

    qreal left = lerp(previous.left(), target.left(), progress);
    qreal right = lerp(previous.right(), target.right(), progress);
    qreal top = lerp(previous.top(), target.top(), progress);
    qreal bottom = lerp(previous.bottom(), target.bottom(), progress);

    switch (m_selectedIndicatorMotionDirection) {
    case IndicatorMotionDirection::Down:
        top = lerp(previous.top(), target.top(), trailing);
        bottom = lerp(previous.bottom(), target.bottom(), leading);
        left = target.left();
        right = target.right();
        break;
    case IndicatorMotionDirection::Up:
        top = lerp(previous.top(), target.top(), leading);
        bottom = lerp(previous.bottom(), target.bottom(), trailing);
        left = target.left();
        right = target.right();
        break;
    case IndicatorMotionDirection::Right:
        left = lerp(previous.left(), target.left(), trailing);
        right = lerp(previous.right(), target.right(), leading);
        top = target.top();
        bottom = target.bottom();
        break;
    case IndicatorMotionDirection::Left:
        left = lerp(previous.left(), target.left(), leading);
        right = lerp(previous.right(), target.right(), trailing);
        top = target.top();
        bottom = target.bottom();
        break;
    case IndicatorMotionDirection::None:
        return target;
    }

    const qreal normalizedLeft = qMin(left, right);
    const qreal normalizedTop = qMin(top, bottom);
    const qreal normalizedRight = qMax(left, right);
    const qreal normalizedBottom = qMax(top, bottom);
    return QRectF(QPointF(normalizedLeft, normalizedTop), QPointF(normalizedRight, normalizedBottom));
}

ListView::IndicatorMotionDirection ListView::classifySelectedIndicatorDirection(const QModelIndex& previous,
    const QModelIndex& current) const
{
    if (!previous.isValid() || !current.isValid() || previous == current)
        return IndicatorMotionDirection::None;

    const QRectF previousRect = selectedIndicatorBaseRect(previous);
    const QRectF currentRect = selectedIndicatorBaseRect(current);
    if (previousRect.isEmpty() || currentRect.isEmpty())
        return IndicatorMotionDirection::None;

    if (flow() == LeftToRight) {
        if (!qFuzzyCompare(previousRect.center().x() + 1.0, currentRect.center().x() + 1.0)) {
            return currentRect.center().x() > previousRect.center().x()
                ? IndicatorMotionDirection::Right
                : IndicatorMotionDirection::Left;
        }
        if (current.row() != previous.row()) {
            return current.row() > previous.row() ? IndicatorMotionDirection::Right : IndicatorMotionDirection::Left;
        }
        return IndicatorMotionDirection::None;
    }

    if (!qFuzzyCompare(previousRect.center().y() + 1.0, currentRect.center().y() + 1.0)) {
        return currentRect.center().y() > previousRect.center().y()
            ? IndicatorMotionDirection::Down
            : IndicatorMotionDirection::Up;
    }
    if (current.row() != previous.row()) {
        return current.row() > previous.row() ? IndicatorMotionDirection::Down : IndicatorMotionDirection::Up;
    }
    return IndicatorMotionDirection::None;
}

void ListView::startSelectedIndicatorAnimation(bool animated)
{
    if (!m_selectedIndicatorAnimation)
        return;

    m_selectedIndicatorAnimation->stop();
    if (!animated) {
        setSelectedIndicatorProgress(1.0);
        if (viewport())
            viewport()->update();
        return;
    }

    setSelectedIndicatorProgress(0.0);
    m_selectedIndicatorAnimation->setStartValue(0.0);
    m_selectedIndicatorAnimation->setEndValue(1.0);
    ::fluent::detail::startMotionTransition(m_selectedIndicatorAnimation, themeAnimation().normal,
        m_selectedIndicatorAnimationEnabled);
}

void ListView::syncMultiSelectedIndicators(const QItemSelection& selected, const QItemSelection&)
{
    if (!m_selectionIndicatorVisible || !m_selectedIndicatorAnimationEnabled || !usesRevealSelectedIndicators()
        || !selectionModel()) {
        clearMultiSelectedIndicatorState();
        return;
    }

    for (auto it = m_multiIndicatorAnimations.begin(); it != m_multiIndicatorAnimations.end();) {
        const QModelIndex index = it.key();
        if (!index.isValid() || index.model() != model() || !selectionModel()->isSelected(index)) {
            if (it.value()) {
                it.value()->stop();
                it.value()->deleteLater();
            }
            it = m_multiIndicatorAnimations.erase(it);
        } else {
            ++it;
        }
    }

    // The pass above already prunes removed selections. Never expand a large
    // QItemSelection range into one persistent index and animation per row.
    if (!selected.isEmpty()) {
        visitVisibleRows(*this, [&](const QModelIndex& index) {
            if (index.column() == 0 && selected.contains(index) && selectionModel()->isSelected(index))
                startMultiSelectedIndicatorReveal(index);
        });
    }

    if (!selectionModel()->hasSelection())
        clearMultiSelectedIndicatorState();

    if (viewport())
        viewport()->update();
}

void ListView::startMultiSelectedIndicatorReveal(const QModelIndex& index)
{
    if (!index.isValid() || index.column() != 0)
        return;

    const QPersistentModelIndex persistent(index);
    if (!m_selectedIndicatorAnimationEnabled || m_multiIndicatorAnimations.contains(persistent))
        return;

    auto* animation = new QVariantAnimation(this);
    animation->setDuration(themeAnimation().fast);
    animation->setEasingCurve(themeAnimation().decelerate);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    m_multiIndicatorAnimations.insert(persistent, animation);
    connect(animation, &QVariantAnimation::valueChanged, this, [this](const QVariant&) {
        if (viewport())
            viewport()->update();
    });
    connect(animation, &QVariantAnimation::finished, this, [this, persistent, animation]() {
        m_multiIndicatorAnimations.remove(persistent);
        animation->deleteLater();
        if (viewport())
            viewport()->update();
    });
    ::fluent::detail::startMotionTransition(animation, themeAnimation().fast, m_selectedIndicatorAnimationEnabled);
}

qreal ListView::multiSelectedIndicatorProgress(const QModelIndex& index) const
{
    if (m_multiIndicatorAnimations.isEmpty())
        return 1.0;
    const auto it = m_multiIndicatorAnimations.find(QPersistentModelIndex(index));
    return it == m_multiIndicatorAnimations.end() ? 1.0 : it.value()->currentValue().toReal();
}

void ListView::setSelectedIndicatorProgress(qreal progress)
{
    const qreal clamped = qBound(0.0, progress, 1.0);
    if (qFuzzyCompare(m_selectedIndicatorProgress + 1.0, clamped + 1.0))
        return;
    m_selectedIndicatorProgress = clamped;
    emit selectedIndicatorProgressChanged();
}

void ListView::setSelectedIndicatorMotionDirection(IndicatorMotionDirection direction)
{
    if (m_selectedIndicatorMotionDirection == direction)
        return;
    m_selectedIndicatorMotionDirection = direction;
    emit selectedIndicatorMotionDirectionChanged();
}

void ListView::refreshSelectedIndicatorGeometry(bool snapToTarget)
{
    if (!m_currentIndicatorIndex.isValid()) {
        const QModelIndex selected = normalizedSelectedModelIndex();
        if (selected.isValid())
            updateSelectedIndicatorForIndex(selected, QModelIndex());
        return;
    }

    const QModelIndex current(m_currentIndicatorIndex);
    const QRectF target = selectedIndicatorBaseRect(current);
    if (target.isEmpty()) {
        clearSelectedIndicatorState();
        return;
    }

    if (snapToTarget || !m_previousIndicatorIndex.isValid()) {
        m_previousIndicatorIndex = QPersistentModelIndex();
        setSelectedIndicatorMotionDirection(IndicatorMotionDirection::None);
        startSelectedIndicatorAnimation(false);
        return;
    }

    const QRectF previous = selectedIndicatorBaseRect(m_previousIndicatorIndex);
    if (previous.isEmpty()) {
        m_previousIndicatorIndex = QPersistentModelIndex();
        setSelectedIndicatorMotionDirection(IndicatorMotionDirection::None);
        startSelectedIndicatorAnimation(false);
        return;
    }

    if (viewport())
        viewport()->update();
}

void ListView::paintSelectedIndicator(QPainter& painter) const
{
    if (!m_selectionIndicatorVisible || !themeColorsRef().accentDefault.isValid() || !selectionModel())
        return;

    if (usesMovingSelectedIndicator()) {
        paintIndicatorRect(painter, selectedIndicatorRect());
        return;
    }

    if (!usesRevealSelectedIndicators())
        return;

    visitVisibleRows(*this, [&](const QModelIndex& index) {
        if (index.column() != 0 || !selectionModel()->isSelected(index))
            return;
        const qreal progress = multiSelectedIndicatorProgress(index);
        paintIndicatorRect(painter, revealedSelectedIndicatorRect(selectedIndicatorBaseRect(index), progress),
            progress);
    });
}

void ListView::paintIndicatorRect(QPainter& painter, const QRectF& indicatorRect, qreal opacity) const
{
    if (indicatorRect.isEmpty() || !themeColorsRef().accentDefault.isValid())
        return;

    const bool horizontalIndicator = flow() == LeftToRight;
    const qreal radius = horizontalIndicator ? indicatorRect.height() / 2.0 : indicatorRect.width() / 2.0;
    QPainterPath path;
    path.addRoundedRect(indicatorRect, radius, radius);
    QColor accent = themeColorsRef().accentDefault;
    accent.setAlphaF(accent.alphaF() * qBound(0.0, opacity, 1.0));
    painter.setPen(Qt::NoPen);
    painter.setBrush(accent);
    painter.drawPath(path);
}

void ListView::setViewportHovered(bool hovered)
{
    if (m_viewportHovered == hovered)
        return;
    m_viewportHovered = hovered;
    emit viewportHoveredChanged();
}

void ListView::updatePressedHoverRow(int row)
{
    if (m_pressedHoverRow == row)
        return;
    m_pressedHoverRow = row;
    if (viewport())
        viewport()->update();
}

void ListView::paintPressedHoverFeedback(QPainter& painter) const
{
    if (!model() || m_pressedHoverRow < 0 || m_pressedHoverRow >= model()->rowCount())
        return;

    const QModelIndex index = model()->index(m_pressedHoverRow, 0);
    if (!index.isValid())
        return;

    const QRect rect = visualRect(index);
    if (rect.isEmpty() || !rect.intersects(viewport()->rect()))
        return;

    QStyleOptionViewItem option;
    FLUENT_INIT_VIEW_ITEM_OPTION(&option);
    option.rect = rect;
    option.widget = viewport();
    option.font = font();
    detail::applyCollectionItemState(option.state, isEnabled(), selectionModel() && selectionModel()->isSelected(index),
        true, m_pressedHoverRow == m_pressedRow, hasFocus());

    itemDelegate()->paint(&painter, option, index);
}

// ── Theme ─────────────────────────────────────────────────────────────────────

void ListView::onThemeUpdated()
{
    applyThemeStyle();
}

void ListView::applyThemeStyle(bool refreshFonts)
{
    const auto& c = themeColorsRef();

    const QColor textColor = isEnabled() ? c.textPrimary : c.textDisabled;
    QPalette pal = palette();
    pal.setColor(QPalette::Base, Qt::transparent);
    pal.setColor(QPalette::Window, Qt::transparent);
    pal.setColor(QPalette::Active, QPalette::Text, c.textPrimary);
    pal.setColor(QPalette::Inactive, QPalette::Text, c.textPrimary);
    pal.setColor(QPalette::Disabled, QPalette::Text, c.textDisabled);
    pal.setColor(QPalette::Highlight, Qt::transparent);
    pal.setColor(QPalette::Active, QPalette::HighlightedText, c.textPrimary);
    pal.setColor(QPalette::Inactive, QPalette::HighlightedText, c.textPrimary);
    pal.setColor(QPalette::Disabled, QPalette::HighlightedText, c.textDisabled);
    setPalette(pal);

    if (refreshFonts)
        setFont(themeFont(m_fontRole).toQFont());

    if (viewport()) {
        viewport()->setAutoFillBackground(false);
        QPalette vpal = viewport()->palette();
        vpal.setColor(QPalette::Base, Qt::transparent);
        vpal.setColor(QPalette::Window, Qt::transparent);
        viewport()->setPalette(vpal);
    }

    // Style via the label's own stylesheet so ancestor QStyleSheetStyle rules won't override QPalette::WindowText.
    if (m_ownsHeader) {
        if (auto* lbl = qobject_cast<QLabel*>(m_header)) {
            if (refreshFonts)
                lbl->setFont(themeFont(Typography::FontRole::Subtitle).toQFont());
            lbl->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(cssRgba(textColor)));
        }
    }

    // Footer label theme (only for internally-created labels)
    if (m_ownsFooter) {
        if (auto* lbl = qobject_cast<QLabel*>(m_footer)) {
            const QColor footerColor = isEnabled() ? c.textSecondary : c.textDisabled;
            if (refreshFonts)
                lbl->setFont(themeFont(Typography::FontRole::Caption).toQFont());
            lbl->setStyleSheet(QStringLiteral("color: %1; background: transparent;").arg(cssRgba(footerColor)));
        }
    }

    updateViewportMargins();
    layoutHeader();
    layoutFooter();
    if (usesMovingSelectedIndicator())
        refreshSelectedIndicatorGeometry(false);
    update();
}

// ── Internal layout helpers ───────────────────────────────────────────────────

void ListView::layoutHeader()
{
    if (!m_header || m_header->isHidden())
        return;

    const int headerH = m_header->sizeHint().height() + ::Spacing::Gap::Normal;
    m_header->setGeometry(0, 0, width(), headerH);
    m_header->raise();
}

void ListView::layoutFooter()
{
    if (!m_footer || m_footer->isHidden())
        return;

    const int footerH = m_footer->sizeHint().height() + ::Spacing::Gap::Normal;
    m_footer->setGeometry(0, height() - footerH, width(), footerH);
    m_footer->raise();
}

void ListView::updateViewportMargins()
{
    int top = 0, bottom = 0;
    if (m_header && !m_header->isHidden()) {
        top = m_header->sizeHint().height() + ::Spacing::Gap::Normal;
    }
    if (m_footer && !m_footer->isHidden()) {
        bottom = m_footer->sizeHint().height() + ::Spacing::Gap::Normal;
    }
    setViewportMargins(0, top, 0, bottom);
}

// Re-suppress native bars after show/resize in case platform styles (e.g. QComboBox popups) restore them.
void ListView::syncFluentScrollBar()
{
    ::fluent::scrolling::suppressNativeScrollBars(verticalScrollBar(), horizontalScrollBar());
    if (!m_vScrollBar)
        return;
    if (!::fluent::scrolling::mirrorNativeScrollBar(m_vScrollBar, verticalScrollBar()))
        return;

    const QRect r = rect();
    const int top = (m_header && !m_header->isHidden()) ? m_header->geometry().bottom() + 2 : r.top() + 2;
    ::fluent::scrolling::placeVerticalScrollBar(m_vScrollBar, r, top, kScrollBarEdgeInset,
        /*bottomInset=*/2);
}

void ListView::syncFluentHScrollBar()
{
    ::fluent::scrolling::suppressNativeScrollBars(verticalScrollBar(), horizontalScrollBar());
    if (!m_hScrollBar)
        return;
    if (!::fluent::scrolling::mirrorNativeScrollBar(m_hScrollBar, horizontalScrollBar()))
        return;

    ::fluent::scrolling::placeHorizontalScrollBar(m_hScrollBar, rect(),
        /*leftInset=*/2, /*rightInset=*/2,
        /*bottomInset=*/0);
}

void ListView::refreshFluentScrollChrome()
{
    syncFluentScrollBar();
    syncFluentHScrollBar();
}

// ── Drag displacement animation ───────────────────────────────────────────────

void ListView::updateDragDisplacement()
{
    if (m_dragSourceRow < 0 || m_dropTargetRow < 0 || !model()) {
        clearDragAnimations();
        return;
    }

    const int itemCount = model()->rowCount();
    const int src = m_dragSourceRow;
    const int dst = m_dropTargetRow;

    // Use the actual source row height for displacement amount
    const int srcH = QListView::visualRect(model()->index(src, 0)).height();
    if (srcH <= 0)
        return;

    for (int i = 0; i < itemCount; ++i) {
        qreal target = 0.0;
        if (i == src) {
            // Source item: no displacement (follows cursor via drag pixmap)
            target = 0.0;
        } else if (src < dst && i > src && i < dst) {
            // Source moves down: items between (src, dst) shift up
            target = -srcH;
        } else if (src > dst && i >= dst && i < src) {
            // Source moves up: items between [dst, src) shift down
            target = srcH;
        }

        const qreal current = m_dragOffsets.value(i, 0.0);
        if (qFuzzyCompare(current, target) && !m_dragAnims.contains(i)) {
            continue;
        }

        if (auto* oldAnim = m_dragAnims.value(i)) {
            oldAnim->stop();
            oldAnim->deleteLater();
            m_dragAnims.remove(i);
        }

        if (qFuzzyCompare(current, target)) {
            continue;
        }

        auto* anim = new QVariantAnimation(this);
        anim->setStartValue(current);
        anim->setEndValue(target);
        anim->setDuration(themeAnimation().fast);
        anim->setEasingCurve(themeAnimation().decelerate);
        connect(anim, &QVariantAnimation::valueChanged, this, [this, i](const QVariant& v) {
            m_dragOffsets[i] = v.toReal();
            viewport()->update();
        });
        connect(anim, &QVariantAnimation::finished, this, [this, i, target]() {
            m_dragOffsets[i] = target;
            if (auto* a = m_dragAnims.value(i)) {
                a->deleteLater();
                m_dragAnims.remove(i);
            }
        });
        m_dragAnims[i] = anim;
        ::fluent::detail::startMotionTransition(anim, themeAnimation().fast, true,
            QAbstractAnimation::DeleteWhenStopped);
    }
}

void ListView::clearDragAnimations()
{
    for (auto it = m_dragAnims.begin(); it != m_dragAnims.end(); ++it) {
        if (it.value()) {
            it.value()->stop();
            it.value()->deleteLater();
        }
    }
    m_dragAnims.clear();
    m_dragOffsets.clear();
    viewport()->update();
}

} // namespace fluent::collections
