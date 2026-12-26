#include "compatibility/InputEventCompat.h"
#include "compatibility/private/WidgetPlatformCompat_p.h"
#include "compatibility/PaintCompat.h"
#include "compatibility/WidgetCompat.h"
#include "TreeView.h"
#include "private/CollectionClipboard_p.h"
#include "components/basicinput/Button.h"
#include <QAbstractItemModel>
#include <QApplication>
#include <QItemSelectionModel>
#include <QLabel>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPropertyAnimation>
#include <QProxyStyle>
#include <QResizeEvent>
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QVarLengthArray>
#include <QScrollBar>
#include <QShowEvent>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVariantAnimation>
#include <QWheelEvent>

#include <QtMath>
#include <QHeaderView>

#include "components/collections/CollectionViewBackdrop_p.h"
#include "components/collections/private/CollectionHeaderView_p.h"
#include "components/collections/private/CollectionCellDelegate_p.h"
#include "components/collections/private/CollectionItemState_p.h"
#include "components/foundation/private/DpiPaintMetrics_p.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "components/scrolling/OverlayScrollChrome.h"
#include "components/scrolling/OverscrollController.h"
#include "components/scrolling/ScrollBar.h"
#include "design/Animation.h"
#include "design/CornerRadius.h"
#include "design/Spacing.h"
#include "design/Typography.h"

namespace fluent::collections {

namespace {

bool usesRowSurface(const TreeView* view)
{
    return view->header()->count() > 1 && view->selectionBehavior() == QAbstractItemView::SelectRows;
}

void paintRowSurface(QPainter* painter, const QRect& rect, const QColor& background)
{
    if (background.alpha() == 0)
        return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(background);
    painter->drawRoundedRect(QRectF(rect).adjusted(2, 1, -2, -1), CornerRadius::Control, CornerRadius::Control);
    painter->restore();
}

// Fallback delegate so plain text models get Fluent hover, selection, and chevron feedback.
class DefaultTreeItemDelegate final : public detail::CollectionCellDelegate {
public:
    explicit DefaultTreeItemDelegate(TreeView* view) : CollectionCellDelegate(view), m_view(view) {}

    QRect arrowRect(const QStyleOptionViewItem& option) const
    {
        const bool rtl = option.direction == Qt::RightToLeft;
        return QRect(rtl ? option.rect.right() - 31 : option.rect.left() + 12, option.rect.center().y() - 10, 20, 20);
    }

    int hoverY = -1;

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto& colors = m_view->themeColorsRef();
        const auto visual = detail::collectionItemVisualStyle(option.state, colors);
        if (!usesRowSurface(m_view))
            paintRowSurface(painter, option.rect, visual.background);
        if (isTreeColumn(index) && m_view->itemsExpandable() && index.model()->hasChildren(index.siblingAtColumn(0))) {
            painter->save();
            painter->setPen(visual.foreground);
            painter->setFont(Typography::Icons::font(Typography::IconSize::Compact));
            painter->drawText(arrowRect(option), Qt::AlignCenter,
                m_view->isExpanded(index.siblingAtColumn(0))
                    ? Typography::Icons::ChevronDown
                    : (option.direction == Qt::RightToLeft
                              ? Typography::Icons::ChevronLeft
                              : Typography::Icons::ChevronRight));
            painter->restore();
        }
        // Only the viewport has overlaid editors. Keep the value in sticky rows and drag previews.
        // zh_CN: 仅视口有编辑器覆盖，吸顶行和拖拽预览仍需绘制原值。
        const auto* editor = painter->device() == m_view->viewport() ? m_view->indexWidget(index) : nullptr;
        const bool editing = editor && editor->isVisible();
        auto content = contentOption(option, index);
        content.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_HasFocus);
        content.features &= ~QStyleOptionViewItem::Alternate;
        if (!editing && m_view->header()->count() <= 1) {
            QStyledItemDelegate::paint(painter, content, index);
            return;
        }
        initStyleOption(&content, index);
        if (editing)
            content.text.clear();
        if (option.state & (QStyle::State_Selected | QStyle::State_MouseOver))
            content.backgroundBrush = Qt::NoBrush;
        painter->save();
        paintCellContent(painter, content, *m_view, colors, option.state & QStyle::State_MouseOver);
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto size = QStyledItemDelegate::sizeHint(option, index);
        const int padding = isTreeColumn(index) ? 40 : 2 * cellInset(option);
        return QSize(size.width() + padding, qMax(size.height(), m_view->defaultRowHeight()));
    }

    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index)
        const override
    {
        QStyledItemDelegate::updateEditorGeometry(editor, contentOption(option, index), index);
    }

    bool editorEvent(QEvent* event,
        QAbstractItemModel* model,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) override
    {
        if (event->type() == QEvent::MouseButtonRelease && (option.state & QStyle::State_Enabled)
            && (model->flags(index) & Qt::ItemIsEnabled) && m_view->itemsExpandable() && isTreeColumn(index)
            && model->hasChildren(index.siblingAtColumn(0))) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton && arrowRect(option).contains(mouse->pos())) {
                const auto parent = index.siblingAtColumn(0);
                m_view->setExpanded(parent, !m_view->isExpanded(parent));
                return true;
            }
        }
        const auto content = contentOption(option, index);
        return m_view->header()->count() > 1
            ? cellEditorEvent(event, model, content, index)
            : QStyledItemDelegate::editorEvent(event, model, content, index);
    }

private:
    bool isTreeColumn(const QModelIndex& index) const
    {
        const int column = m_view->treePosition();
        return index.column() == (column < 0 ? m_view->header()->logicalIndex(0) : column);
    }

    int cellInset(const QStyleOptionViewItem& option) const
    {
        const int margin = m_view->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, &option, m_view) + 1;
        return qMax(0, detail::collectionCellInset - margin);
    }

    // The checkbox hit area and editor must follow the painted content after indentation.
    // zh_CN: 复选框命中区域、编辑器和内容绘制使用相同的缩进。
    QStyleOptionViewItem contentOption(QStyleOptionViewItem option, const QModelIndex& index) const
    {
        if (isTreeColumn(index)) {
            const bool rtl = option.direction == Qt::RightToLeft;
            option.rect.adjust(rtl ? 4 : 36, 0, rtl ? -36 : -4, 0);
        } else {
            const int inset = cellInset(option);
            option.rect.adjust(inset, 0, -inset, 0);
        }
        return option;
    }

    TreeView* m_view;
};

// Namespace-scope constant has no FluentElement instance; read the raw token directly.
constexpr int kExpandRevealDuration = ::Animation::Duration::Fast;

// Pixels scrolled per 120-delta wheel notch, matching ListView.
constexpr qreal kDiscreteWheelStepPx = ::Spacing::ControlHeight::Large;

bool qrealFuzzyEquals(qreal lhs, qreal rhs)
{
    return qFuzzyCompare(lhs + 1.0, rhs + 1.0);
}

TreeView::SelectionIndicatorStyle normalizedIndicatorStyle(TreeView::SelectionIndicatorStyle style)
{
    style.inset = qMax<qreal>(0.0, style.inset);
    style.width = qMax<qreal>(0.0, style.width);
    style.height = qMax<qreal>(0.0, style.height);
    if (style.insetRole < 0)
        style.insetRole = -1;
    return style;
}

bool indicatorStylesEqual(const TreeView::SelectionIndicatorStyle& lhs, const TreeView::SelectionIndicatorStyle& rhs)
{
    return qrealFuzzyEquals(lhs.inset, rhs.inset) && qrealFuzzyEquals(lhs.width, rhs.width)
        && qrealFuzzyEquals(lhs.height, rhs.height) && lhs.insetRole == rhs.insetRole;
}

qreal indicatorInsetForIndex(const QModelIndex& index, const TreeView::SelectionIndicatorStyle& style)
{
    if (style.insetRole >= 0) {
        bool ok = false;
        const qreal roleInset = index.data(style.insetRole).toDouble(&ok);
        if (ok)
            return qMax<qreal>(0.0, roleInset);
    }
    return style.inset;
}

qreal lerp(qreal from, qreal to, qreal progress)
{
    return from + (to - from) * progress;
}

// Leading edge runs ahead and trailing edge lags to give the selection indicator a stretch-then-settle motion.
qreal indicatorLeadingProgress(qreal progress)
{
    return qBound(0.0, progress * 1.35, 1.0);
}

qreal indicatorTrailingProgress(qreal progress)
{
    return qBound(0.0, (progress - 0.18) / 0.82, 1.0);
}

} // namespace

// Keep a single full row across folder changes, using the original delegate.
// zh_CN: 切换目录时复用同一个完整行，沿用树的行委托。
class TreeView::StickyParentButton final : public basicinput::Button {
public:
    explicit StickyParentButton(TreeView* tree) : basicinput::Button(tree), motion(this), view(tree)
    {
        setObjectName(QStringLiteral("fluentTreeStickyParent"));
        setFocusPolicy(Qt::TabFocus);
        hide();
        motion.setObjectName(QStringLiteral("fluentTreeStickyReturn"));
        motion.setPropertyName("value");
        const auto refreshColumns = [this] {
            if (anchor.isValid() && view->header()->count() > 1)
                update();
        };
        connect(tree->horizontalScrollBar(), &QScrollBar::valueChanged, this, refreshColumns);
        connect(tree->header(), &QHeaderView::sectionMoved, this, refreshColumns);
        connect(tree->header(), &QHeaderView::sectionResized, this, refreshColumns);
        connect(this, &basicinput::Button::clicked, this, [this] {
            if (!anchor.isValid())
                return;
            motion.stop();
            view->m_overscroll->cancel();
            const auto row = view->visualRect(anchor);
            if (view->verticalScrollMode() != QAbstractItemView::ScrollPerPixel || row.isEmpty()) {
                view->scrollTo(anchor, QAbstractItemView::PositionAtTop);
                return;
            }
            animateBy(row.top(), false);
        });
    }

    void watchModel(QAbstractItemModel* model)
    {
        disconnect(modelChange);
        if (!model)
            return;
        modelChange = connect(model, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex& first, const QModelIndex& last) {
                if (!anchor.isValid() || first.parent() != anchor.parent() || first.row() > anchor.row()
                    || anchor.row() > last.row())
                    return;
                if (first.column() == 0)
                    refreshTitle();
                else
                    update();
            });
    }

    void refreshTitle()
    {
        const auto title = anchor.data(Qt::DisplayRole).toString();
        setText(title);
        setAccessibleName(tr("Scroll to parent %1").arg(title));
        update();
    }

    bool animateBy(int delta, bool wheel)
    {
        auto* bar = view->verticalScrollBar();
        const int from = bar->value();
        int base = from;
        if (wheel && wheelMotion && motion.state() == QAbstractAnimation::Running) {
            const int pending = motion.endValue().toInt();
            if ((delta > 0 && pending > from) || (delta < 0 && pending < from))
                base = pending;
        }
        const int target = int(qBound(qint64(bar->minimum()), qint64(base) + delta, qint64(bar->maximum())));
        if (base == target && base != from)
            return true;
        // Accumulate notches arriving before the first tick without restarting the clock.
        if (base != from && motion.currentTime() == 0) {
            motion.setEndValue(target);
            return true;
        }
        motion.stop();
        if (target == from)
            return false;
        wheelMotion = wheel;
        const auto timing = view->themeAnimation();
        motion.setTargetObject(bar);
        motion.setEasingCurve(wheel ? timing.decelerate : timing.standard);
        motion.setStartValue(from);
        motion.setEndValue(target);
        fluent::detail::startMotionTransition(&motion, wheel ? timing.fast : timing.normal);
        return true;
    }

    QPersistentModelIndex anchor;
    QStyleOptionViewItem rowOption;
    QPropertyAnimation motion;
    bool wheelMotion = false;
    bool discreteWheel = false;

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = view->themeColorsRef();
        QPainter painter(this);
        if (testAttribute(Qt::WA_TransparentForMouseEvents)) {
            // The actual row is exactly aligned. Leave its hover and chevron to the view.
            painter.fillRect(0, height() - 1, width(), 1, colors.strokeDivider);
            return;
        }
        painter.fillRect(rect(), view->backgroundVisible() ? colors.bgLayer : colors.bgLayerAlt);
        if (!anchor.isValid())
            return;
        // drawRow() uses the current paint traversal's indentation, which can
        // belong to a child. Use the actual parent's cell at the pinned y.
        auto* rowDelegate = view->itemDelegateForRow(anchor.row());
        const auto paintCell = [&](const QModelIndex& cell, QRect bounds) {
            if (!cell.isValid())
                return;
            auto option = rowOption;
            bounds.moveTop(0);
            option.rect = bounds;
            detail::applyCollectionItemState(option.state, view->isEnabled() && (cell.flags() & Qt::ItemIsEnabled),
                view->selectionModel() && view->selectionModel()->isSelected(cell), underMouse(), isDown(), hasFocus());
            option.state.setFlag(QStyle::State_Open, true);
            auto* delegate = rowDelegate ? rowDelegate : view->itemDelegateForColumn(cell.column());
            if (!delegate)
                delegate = view->itemDelegate();
            if (delegate)
                delegate->paint(&painter, option, cell);
        };
        if (usesRowSurface(view) && !rowDelegate && dynamic_cast<DefaultTreeItemDelegate*>(view->itemDelegate())) {
            QStyle::State state;
            detail::applyCollectionItemState(state, view->isEnabled() && (anchor.flags() & Qt::ItemIsEnabled),
                view->selectionModel() && view->selectionModel()->isSelected(anchor), underMouse(), isDown(),
                hasFocus());
            paintRowSurface(&painter, rect(), detail::collectionItemVisualStyle(state, colors).background);
        }
        if (view->header()->count() <= 1 || view->isFirstColumnSpanned(anchor.row(), anchor.parent())) {
            paintCell(anchor, rowOption.rect);
        } else {
            // Walk only visible sections, including reordered and right-to-left columns.
            // zh_CN: 只遍历可见列，同时支持列重排和从右到左的布局。
            const bool rtl = view->isRightToLeft();
            int edge = rtl ? width() - 1 : 0;
            while (edge >= 0 && edge < width()) {
                const int column = view->columnAt(edge);
                if (column < 0)
                    break;
                const auto cell = QModelIndex(anchor).siblingAtColumn(column);
                paintCell(cell, view->visualRect(cell));
                const int start = view->columnViewportPosition(column);
                edge = rtl ? start - 1 : start + view->columnWidth(column);
            }
        }
        painter.fillRect(0, height() - 1, width(), 1, colors.strokeDivider);
        if (hasVisibleFocus()) {
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(colors.textPrimary, 2));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), CornerRadius::Control, CornerRadius::Control);
        }
    }

    void wheelEvent(QWheelEvent* event) override { view->wheelEvent(event); }

    void hideEvent(QHideEvent* event) override
    {
        if (!wheelMotion || !view->isVisible())
            motion.stop();
        basicinput::Button::hideEvent(event);
    }

private:
    QMetaObject::Connection modelChange;
    TreeView* view;
};

// Geometry is valid for one viewport paint, including non-contiguous damage and nested paints.
struct TreeView::PaintContext {
    QRect pendingRow;
    QColor highlight;
    QColor stripe;
    int left = 0;
    int right = -1;
    QVarLengthArray<int, 16> dividers;

    void prepareGrid(const QHeaderView& header, int width, bool vertical)
    {
        const bool rtl = header.isRightToLeft();
        const int remaining = header.length() - header.offset();
        const int span = qMin(width, remaining);
        left = rtl ? width - span : 0;
        right = left + span - 1;
        if (!vertical)
            return;

        // Jump from one visible section to the next, skipping hidden and scrolled-out sections.
        for (int offset = 0; offset < span;) {
            const int column = header.logicalIndexAt(rtl ? width - 1 - offset : offset);
            if (column < 0)
                break;
            const int next = header.sectionPosition(column) + header.sectionSize(column) - header.offset();
            if (next <= offset || next > span || next == remaining)
                break;
            dividers.append(rtl ? width - next : next - 1);
            offset = next;
        }
    }
};

class TreeView::RowStyle final : public QProxyStyle {
public:
    explicit RowStyle(TreeView* tree) : m_tree(tree) { setParent(tree); }

    // Cocoa requests a raster context even for NoFrame, breaking GPU composition.
    void drawControl(ControlElement element,
        const QStyleOption* option,
        QPainter* painter,
        const QWidget* widget = nullptr) const override
    {
        const auto* frame = qobject_cast<const QFrame*>(widget);
        if (element == CE_ShapedFrame && frame && frame->frameShape() == QFrame::NoFrame)
            return;
        QProxyStyle::drawControl(element, option, painter, widget);
    }

    void drawPrimitive(PrimitiveElement element,
        const QStyleOption* option,
        QPainter* painter,
        const QWidget* widget = nullptr) const override
    {
        if (element == PE_PanelItemViewRow) {
            // Qt determines visible-row parity after entering drawRow. The first panel
            // (possibly the indent) owns the full stripe, then the selection, before any cells.
            // zh_CN: Qt 进入 drawRow 后才确定交替行。首个面板负责整行底色和选中层，避免重复叠色。
            auto* pass = m_tree->m_paintContext;
            if (pass && pass->pendingRow.isValid()) {
                const QRect row = pass->pendingRow;
                pass->pendingRow = {};
                const auto* item = qstyleoption_cast<const QStyleOptionViewItem*>(option);
                if (item && item->features.testFlag(QStyleOptionViewItem::Alternate))
                    painter->fillRect(row, pass->stripe);
                paintRowSurface(painter, row, pass->highlight);
            }
            return;
        }
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }

private:
    const TreeView* m_tree;
};

TreeView::TreeView(QWidget* parent) : QTreeView(parent), m_defaultRowHeight(::Spacing::ControlHeight::Standard)
{
    ::compatibility::detail::disableNativeFocusRing(this);

    setStyle(new RowStyle(this));

    m_fontRole = Typography::FontRole::Body;

    setFrameStyle(QFrame::NoFrame);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setMouseTracking(true);
    setIndentation(16); // WinUI 3: 16px per level
    setItemsExpandable(true);
    setRootIsDecorated(false); // Delegate paints the chevron.
    setAnimated(false);        // Custom height reveal in drawRow() avoids delayed child exposure.
    setExpandsOnDoubleClick(false);
    auto* columns = new detail::CollectionHeaderView(Qt::Horizontal, this, *this);
    columns->setSectionsMovable(true);
    columns->setFirstSectionMovable(false);
    columns->setStretchLastSection(true);
    columns->setMinimumHeight(detail::collectionHeaderHeight);
    setHeader(columns);
    setHeaderHidden(true);

    QTreeView::setSelectionMode(QAbstractItemView::SingleSelection);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setItemDelegate(new DefaultTreeItemDelegate(this));
    // Match ListView's fixed pixel step per wheel notch instead of ScrollPerItem's whole-row jumps.
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);

    // itemPressed enables press-time navigation while itemClicked preserves release activation.
    connect(this, &QAbstractItemView::pressed, this, [this](const QModelIndex& idx) { emit itemPressed(idx); });
    connect(this, &QAbstractItemView::clicked, this, [this](const QModelIndex& idx) { emit itemClicked(idx); });

    m_headerLabel = new QLabel(this);
    m_headerLabel->setObjectName(QStringLiteral("fluentTreeViewHeader"));
    m_headerLabel->setIndent(::Spacing::Padding::ListItemHorizontal);
    m_headerLabel->hide();

    m_vScrollBar = ::fluent::scrolling::createOverlayScrollBar(Qt::Vertical, this, verticalScrollBar(),
        QStringLiteral("fluentTreeViewVScrollBar"));
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, &TreeView::syncFluentScrollBar);

    m_hScrollBar = ::fluent::scrolling::createOverlayScrollBar(Qt::Horizontal, this, horizontalScrollBar(),
        QStringLiteral("fluentTreeViewHScrollBar"));
    connect(horizontalScrollBar(), &QScrollBar::rangeChanged, this, &TreeView::syncFluentHScrollBar);

    fluent::scrolling::OverscrollController::Hooks hooks;
    hooks.horizontalScrollBar = [this] { return horizontalScrollBar(); };
    hooks.scrollBar = [this] { return verticalScrollBar(); };
    hooks.normalScroll = [this](qreal scrollPx) {
        if (m_stickyParentEnabled && m_stickyButton->discreteWheel)
            return m_stickyButton->animateBy(-qRound(scrollPx), true);
        QScrollBar* sb = verticalScrollBar();
        const int before = sb->value();
        sb->setValue(before - qRound(scrollPx));
        return sb->value() != before;
    };
    hooks.onOverscrollChanged = [this] { viewport()->update(); };
    hooks.fallbackWheel = [this](QWheelEvent* e) { QTreeView::wheelEvent(e); };
    m_overscroll = new fluent::scrolling::OverscrollController(viewport(), kDiscreteWheelStepPx, std::move(hooks),
        this);

    m_indicatorMotionAnim = new QVariantAnimation(this);
    m_indicatorMotionAnim->setDuration(themeAnimation().normal);
    m_indicatorMotionAnim->setEasingCurve(themeAnimation().decelerate);
    m_indicatorMotionAnim->setStartValue(0.0);
    m_indicatorMotionAnim->setEndValue(1.0);
    connect(m_indicatorMotionAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        setIndicatorMotionProgress(value.toReal());
        if (viewport())
            viewport()->update(indicatorMotionDirtyRect());
    });
    connect(m_indicatorMotionAnim, &QVariantAnimation::finished, this, [this]() {
        setIndicatorMotionProgress(1.0);
        if (viewport())
            viewport()->update(indicatorMotionDirtyRect());
    });

    // Reversible height reveal (0 = collapsed, 1 = expanded); collapse stays laid out until finished.
    m_expandRevealAnim = new QVariantAnimation(this);
    m_expandRevealAnim->setDuration(kExpandRevealDuration);
    m_expandRevealAnim->setEasingCurve(themeAnimation().standard);
    connect(m_expandRevealAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant&) {
        // Full repaint: rows below the subtree translate in drawRow(), so partial updates would tear.
        if (viewport())
            viewport()->update();
    });
    connect(m_expandRevealAnim, &QVariantAnimation::finished, this, [this]() {
        if (m_pendingCollapseFinalize) {
            finalizeDeferredCollapse();
            return;
        }
        clearExpandRevealState();
    });
    connect(this, &QTreeView::expanded, this, [this](const QModelIndex& idx) {
        if (!m_animEnabled)
            return;
        startExpandReveal(idx);
    });
    connect(this, &QTreeView::collapsed, this, [this](const QModelIndex& idx) {
        // Instant collapse cleanup; deferred animated collapse finishes in toggleExpanded()/finalizeDeferredCollapse().
        if (m_animParent.isValid() && (m_animParent == idx || isDescendantOf(QModelIndex(m_animParent), idx))
            && !m_pendingCollapseFinalize) {
            clearExpandRevealState();
        }
        if ((m_currentIndicatorIndex.isValid() && isDescendantOf(m_currentIndicatorIndex, idx))
            || (m_activeIndicatorIndex.isValid() && isDescendantOf(m_activeIndicatorIndex, idx))) {
            clearIndicatorMotionState();
        } else if (m_previousIndicatorIndex.isValid() && isDescendantOf(m_previousIndicatorIndex, idx)) {
            if (m_indicatorMotionAnim)
                m_indicatorMotionAnim->stop();
            m_previousIndicatorIndex = QPersistentModelIndex();
            setIndicatorMotionDirection(IndicatorVerticalDirection::None);
            setIndicatorHierarchyTransition(IndicatorHierarchyTransition::None);
            setIndicatorMotionProgress(1.0);
            if (viewport())
                viewport()->update();
        }
    });

    syncFluentScrollBar();
    syncFluentHScrollBar();
    onThemeUpdated();
}

TreeView::~TreeView()
{
    // Suppress signals from animation/model reset and detach external model/delegate before ~QTreeView
    // so PySide6/Shiboken teardown doesn't race Qt's internal disconnect order.
    blockSignals(true);
    if (m_stickyButton)
        m_stickyButton->motion.stop();
    if (m_indicatorMotionAnim)
        m_indicatorMotionAnim->stop();
    if (m_expandRevealAnim)
        m_expandRevealAnim->stop();
    disconnectIndicatorMotionModel();

    QTreeView::setItemDelegate(nullptr);
    QTreeView::setModel(nullptr);
}

// QTreeView lays out rows from the scrollbar. Map that layout to the same frame
// for delegate painting, selection overlays and pointer input.
// zh_CN: 行绘制、选中条和命中测试共用同一帧的回弹与展开位移。
struct TreeView::RowMotion {
    int bounce = 0;
    int subtreeTop = 0;
    int subtreeEnd = 0;
    qreal slide = 0.0;

    qreal offset(int top) const { return top >= subtreeEnd ? bounce - slide : bounce; }
    bool inSubtree(int top) const { return top >= subtreeTop && top < subtreeEnd; }
    qreal boundary() const { return subtreeEnd - slide; }
};

TreeView::RowMotion TreeView::rowMotion() const
{
    RowMotion motion;
    motion.bounce = m_overscroll ? qRound(m_overscroll->value()) : 0;
    if (m_animParent.isValid() && m_expandRevealAnim && m_expandRevealAnim->state() == QAbstractAnimation::Running) {
        const auto parent = QTreeView::visualRect(m_animParent);
        if (!parent.isEmpty()) {
            motion.subtreeTop = parent.bottom() + 1;
            motion.subtreeEnd = motion.subtreeTop + qRound(m_animSubtreeHeight);
            const qreal progress = qBound(0.0, m_expandRevealAnim->currentValue().toReal(), 1.0);
            motion.slide = m_animSubtreeHeight * (1.0 - progress);
        }
    }
    return motion;
}

QRect TreeView::visualRect(const QModelIndex& index) const
{
    auto row = QTreeView::visualRect(index);
    if (!row.isEmpty())
        row.translate(0, qRound(rowMotion().offset(row.top())));
    return row;
}

QModelIndex TreeView::indexAt(const QPoint& point) const
{
    const auto motion = rowMotion();
    const int y = point.y() - motion.bounce;
    if (motion.bounce != 0 && (y < 0 || y >= viewport()->height()))
        return {};
    return QTreeView::indexAt(QPoint(point.x(), y >= motion.boundary() ? y + qRound(motion.slide) : y));
}

void TreeView::setModel(QAbstractItemModel* model)
{
    if (m_stickyButton)
        m_stickyButton->motion.stop();
    disconnectIndicatorMotionModel();
    clearIndicatorMotionState();
    clearExpandRevealState();
    QTreeView::setModel(model);
    connectIndicatorMotionModel(model);
    if (m_stickyParentEnabled) {
        m_stickyButton->watchModel(model);
        updateStickyParent();
    }
}

void TreeView::setSelectionModel(QItemSelectionModel* selectionModel)
{
    clearIndicatorMotionState();
    QTreeView::setSelectionModel(selectionModel);
}

// ── Selection mode ────────────────────────────────────────────────────────────

void TreeView::setSelectionMode(SelectionMode mode)
{
    if (m_selectionMode == mode)
        return;
    m_selectionMode = mode;

    switch (mode) {
    case SelectionMode::None:
        QTreeView::setSelectionMode(QAbstractItemView::NoSelection);
        break;
    case SelectionMode::Single:
        QTreeView::setSelectionMode(QAbstractItemView::SingleSelection);
        break;
    case SelectionMode::Multiple:
        QTreeView::setSelectionMode(QAbstractItemView::MultiSelection);
        break;
    case SelectionMode::Extended:
        QTreeView::setSelectionMode(QAbstractItemView::ExtendedSelection);
        break;
    }
    emit selectionModeChanged();
}

// ── Drag reorder ──────────────────────────────────────────────────────────────

void TreeView::setCanReorderItems(bool enabled)
{
    if (m_canReorderItems == enabled)
        return;
    m_canReorderItems = enabled;
    emit canReorderItemsChanged();
}

bool TreeView::isScrollChainingEnabled() const
{
    return m_overscroll->isScrollChainingEnabled();
}

void TreeView::setScrollChainingEnabled(bool enabled)
{
    if (m_overscroll->isScrollChainingEnabled() == enabled)
        return;
    m_overscroll->setScrollChainingEnabled(enabled);
    emit scrollChainingEnabledChanged();
}

bool TreeView::isOverscrollEnabled() const
{
    return m_overscroll->isOverscrollEnabled();
}

void TreeView::setOverscrollEnabled(bool enabled)
{
    if (m_overscroll->isOverscrollEnabled() == enabled)
        return;
    m_overscroll->setOverscrollEnabled(enabled);
    emit overscrollEnabledChanged();
}

// ── Appearance properties ────────────────────────────────────────────────────

void TreeView::setFontRole(Typography::FontRole role)
{
    if (m_fontRole == role)
        return;
    m_fontRole = role;
    applyThemeStyle();
    emit fontRoleChanged();
}

void TreeView::setBorderVisible(bool visible)
{
    if (m_borderVisible == visible)
        return;
    m_borderVisible = visible;
    update();
    emit borderVisibleChanged();
}

void TreeView::setBackgroundVisible(bool visible)
{
    if (m_backgroundVisible == visible)
        return;
    m_backgroundVisible = visible;
    if (viewport())
        viewport()->update();
    emit backgroundVisibleChanged();
}

void TreeView::setDefaultRowHeight(int height)
{
    height = qBound(int(::Spacing::ControlHeight::Small), height, int(QWIDGETSIZE_MAX));
    if (m_defaultRowHeight == height)
        return;
    const int previous = m_defaultRowHeight;
    const QPointer<TreeView> guard(this);
    completeActiveExpandReveal();
    if (!guard || m_defaultRowHeight != previous)
        return;
    m_defaultRowHeight = height;
    doItemsLayout();
    if (guard && m_defaultRowHeight == height)
        updateStickyParent();
    if (guard && m_defaultRowHeight == height)
        emit defaultRowHeightChanged();
}

void TreeView::setStickyParentEnabled(bool enabled)
{
    if (enabled == m_stickyParentEnabled)
        return;
    m_stickyParentEnabled = enabled;
    if (enabled && !m_stickyButton) {
        m_stickyButton = new StickyParentButton(this);
        connect(verticalScrollBar(), &QScrollBar::valueChanged, m_stickyButton, [this](int value) {
            if (!m_stickyParentEnabled)
                return;
            auto& motion = m_stickyButton->motion;
            if (motion.state() == QAbstractAnimation::Running && value != motion.currentValue().toInt())
                motion.stop();
            updateStickyParent();
        });
    }
    if (!enabled)
        m_stickyButton->motion.stop();
    m_stickyButton->watchModel(enabled ? model() : nullptr);
    updateStickyParent();
    emit stickyParentEnabledChanged();
}

void TreeView::updateStickyParent()
{
    auto* pin = m_stickyButton;
    if (!pin)
        return;

    const auto bounds = viewport()->geometry();
    QModelIndex parent;
    QRect row;
    if (m_stickyParentEnabled && model() && verticalScrollBar()->value() > 0) {
        // expandAll() can mark leaves as expanded. Pin only branches with visible children.
        const auto branch = [this](const QModelIndex& index) {
            return index.isValid() && isExpanded(index) && indexBelow(index).parent() == index;
        };
        const int edge = isRightToLeft() ? bounds.width() - 1 : 0;
        const auto first = indexAt(QPoint(edge, 0)).siblingAtColumn(0);
        parent = branch(first) ? first : first.parent();
        if (parent.isValid() && parent != rootIndex())
            row = visualRect(parent);
    }
    if (row.height() <= 0 || row.top() > 0 || bounds.height() < 3 * row.height()) {
        pin->anchor = QPersistentModelIndex();
        pin->hide();
        return;
    }

    FLUENT_INIT_VIEW_ITEM_OPTION(&pin->rowOption);
    pin->rowOption.rect = row;
    // Keep geometry and stacking stable even when a wheel step lands exactly on a folder.
    // zh_CN: 整行滚动恰好停在目录顶端时，保持吸顶区域不变，交互交还原行。
    const bool aligned = row.top() == 0;
    if (pin->testAttribute(Qt::WA_TransparentForMouseEvents) != aligned) {
        if (aligned && pin->hasFocus())
            setFocus(Qt::OtherFocusReason);
        pin->setAttribute(Qt::WA_TransparentForMouseEvents, aligned);
        pin->setEnabled(!aligned);
    }
    if (pin->anchor != parent) {
        if (!pin->wheelMotion)
            pin->motion.stop();
        pin->anchor = parent;
        pin->refreshTitle();
    }
    const QRect geometry(bounds.topLeft(), QSize(bounds.width(), row.height()));
    if (pin->geometry() != geometry)
        pin->setGeometry(geometry);
    if (pin->isHidden()) {
        pin->show();
        m_vScrollBar->raise();
    }
}

void TreeView::setHeaderText(const QString& text)
{
    if (m_headerText == text)
        return;
    m_headerText = text;

    m_headerLabel->setText(text);
    m_headerLabel->setVisible(!text.isEmpty());
    applyThemeStyle();
    emit headerTextChanged();
}

void TreeView::setPlaceholderText(const QString& text)
{
    if (m_placeholderText == text)
        return;
    m_placeholderText = text;
    if (viewport())
        viewport()->update();
    emit placeholderTextChanged();
}

void TreeView::setHeaderlessTopInset(int inset)
{
    inset = qBound(0, inset, int(QWIDGETSIZE_MAX));
    if (m_headerlessTopInset == inset)
        return;
    m_headerlessTopInset = inset;
    updateViewportMargins();
    syncFluentScrollBar();
    emit headerlessTopInsetChanged();
}

// ── Tree API ──────────────────────────────────────────────────────────────────

void TreeView::expandAll()
{
    m_animEnabled = false;
    clearExpandRevealState();
    QTreeView::expandAll();
    m_animEnabled = true;
}

void TreeView::collapseAll()
{
    m_animEnabled = false;
    clearExpandRevealState();
    QTreeView::collapseAll();
    m_animEnabled = true;
}

void TreeView::toggleExpanded(const QModelIndex& index)
{
    if (!index.isValid())
        return;

    // Reverse an active reveal on the same subtree so rapid clicks stay continuous.
    if (m_animParent.isValid() && QModelIndex(m_animParent) == index && m_expandRevealAnim
        && m_expandRevealAnim->state() == QAbstractAnimation::Running) {
        if (m_animExpanding) {
            startCollapseReveal(index);
        } else {
            m_pendingCollapseFinalize = false;
            startExpandReveal(index);
        }
        return;
    }
    if (m_animParent.isValid() && m_expandRevealAnim && m_expandRevealAnim->state() == QAbstractAnimation::Running) {
        completeActiveExpandReveal();
    }

    if (isExpanded(index)) {
        if (m_animEnabled && isVisible() && computeSubtreeHeight(index) > 0.0) {
            startCollapseReveal(index);
        } else {
            setExpanded(index, false);
        }
    } else {
        setExpanded(index, true);
    }
}

// ── Selection API ─────────────────────────────────────────────────────────────

QModelIndex TreeView::selectedItem() const
{
    auto idxList = selectionModel() ? selectionModel()->selectedIndexes() : QModelIndexList();
    return idxList.isEmpty() ? QModelIndex() : idxList.first();
}

QModelIndexList TreeView::selectedItems() const
{
    return selectionModel() ? selectionModel()->selectedIndexes() : QModelIndexList();
}

void TreeView::setSelectedItem(const QModelIndex& index)
{
    if (!index.isValid()) {
        clearSelection();
        setCurrentIndex(QModelIndex());
        clearIndicatorMotionState();
        return;
    }
    if (isVisible()) {
        setCurrentIndex(index);
    } else {
        selectionModel()->setCurrentIndex(index,
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Current | QItemSelectionModel::Rows);
    }
}

void TreeView::setIndicatorMotionAnimationEnabled(bool enabled)
{
    if (m_indicatorMotionAnimationEnabled == enabled)
        return;
    m_indicatorMotionAnimationEnabled = enabled;
    if (!enabled) {
        if (m_indicatorMotionAnim)
            m_indicatorMotionAnim->stop();
        setIndicatorMotionProgress(1.0);
        if (viewport())
            viewport()->update();
    }
    emit indicatorMotionAnimationEnabledChanged();
}

qreal TreeView::selectedIndicatorProgress(const QModelIndex& index) const
{
    if (index.isValid() && m_activeIndicatorIndex.isValid() && index == m_activeIndicatorIndex)
        return m_indicatorMotionProgress;
    return 1.0;
}

bool TreeView::selectionIndicatorVisible() const
{
    return m_selectionIndicatorVisible;
}

void TreeView::setSelectionIndicatorVisible(bool visible)
{
    if (m_selectionIndicatorVisible == visible)
        return;
    m_selectionIndicatorVisible = visible;
    if (viewport())
        viewport()->update();
}

void TreeView::setSelectionIndicatorStyle(const SelectionIndicatorStyle& style)
{
    const SelectionIndicatorStyle normalized = normalizedIndicatorStyle(style);
    if (indicatorStylesEqual(m_selectionIndicatorStyle, normalized))
        return;
    m_selectionIndicatorStyle = normalized;
    if (viewport())
        viewport()->update();
    emit selectionIndicatorStyleChanged();
}

void TreeView::setSelectionIndicatorInset(qreal inset)
{
    SelectionIndicatorStyle style = m_selectionIndicatorStyle;
    style.inset = inset;
    setSelectionIndicatorStyle(style);
}

void TreeView::setSelectionIndicatorHeight(qreal height)
{
    SelectionIndicatorStyle style = m_selectionIndicatorStyle;
    style.height = height;
    setSelectionIndicatorStyle(style);
}

bool TreeView::isIndicatorMotionActiveForIndex(const QModelIndex& index) const
{
    return index.isValid() && m_activeIndicatorIndex.isValid() && index == m_activeIndicatorIndex;
}

QModelIndex TreeView::indicatorMotionPreviousIndex() const
{
    return QModelIndex(m_previousIndicatorIndex);
}

QModelIndex TreeView::indicatorMotionCurrentIndex() const
{
    return QModelIndex(m_currentIndicatorIndex);
}

QRectF TreeView::selectedIndicatorRect() const
{
    return selectedIndicatorRect(m_indicatorMotionProgress);
}

QRectF TreeView::selectedIndicatorRect(qreal progress) const
{
    if (!m_currentIndicatorIndex.isValid())
        return {};

    const QRectF target = selectedIndicatorBaseRect(QModelIndex(m_currentIndicatorIndex));
    if (target.isEmpty())
        return {};

    const qreal clampedProgress = qBound(0.0, progress, 1.0);
    if (!m_previousIndicatorIndex.isValid() || m_indicatorMotionDirection == IndicatorVerticalDirection::None
        || qFuzzyCompare(clampedProgress + 1.0, 2.0)) {
        return target;
    }

    const QRectF previous = selectedIndicatorBaseRect(QModelIndex(m_previousIndicatorIndex));
    if (previous.isEmpty())
        return target;
    if (qFuzzyCompare(clampedProgress + 1.0, 1.0))
        return previous;

    const bool hierarchyTransition = m_indicatorHierarchyTransition == IndicatorHierarchyTransition::Inward
        || m_indicatorHierarchyTransition == IndicatorHierarchyTransition::Outward;
    if (hierarchyTransition) {
        const qreal horizontalProgress = qBound(0.0, clampedProgress / 0.18, 1.0);
        const qreal x = lerp(previous.left(), target.left(), horizontalProgress);
        const qreal width = lerp(previous.width(), target.width(), horizontalProgress);
        const qreal height = lerp(previous.height(), target.height(), horizontalProgress);
        const qreal centerY = lerp(previous.center().y(), target.center().y(), clampedProgress);
        return QRectF(x, centerY - height / 2.0, width, height);
    }

    const qreal leading = indicatorLeadingProgress(clampedProgress);
    const qreal trailing = indicatorTrailingProgress(clampedProgress);
    qreal top = previous.top();
    qreal bottom = previous.bottom();
    if (m_indicatorMotionDirection == IndicatorVerticalDirection::Down) {
        top = lerp(previous.top(), target.top(), trailing);
        bottom = lerp(previous.bottom(), target.bottom(), leading);
    } else {
        top = lerp(previous.top(), target.top(), leading);
        bottom = lerp(previous.bottom(), target.bottom(), trailing);
    }

    qreal x = lerp(previous.left(), target.left(), clampedProgress);
    const qreal width = lerp(previous.width(), target.width(), clampedProgress);

    return QRectF(x, qMin(top, bottom), width, qAbs(bottom - top));
}

::fluent::scrolling::ScrollBar* TreeView::verticalFluentScrollBar() const
{
    return m_vScrollBar;
}

::fluent::scrolling::ScrollBar* TreeView::horizontalFluentScrollBar() const
{
    return m_hScrollBar;
}

void TreeView::setHorizontalFluentScrollBarEnabled(bool enabled)
{
    if (m_horizontalFluentScrollBarEnabled == enabled)
        return;

    m_horizontalFluentScrollBarEnabled = enabled;
    if (!m_horizontalFluentScrollBarEnabled && m_hScrollBar)
        m_hScrollBar->hide();
    syncFluentHScrollBar();
}

// ── Paint ─────────────────────────────────────────────────────────────────────

void TreeView::paintEvent(QPaintEvent* event)
{
    const auto& c = themeColorsRef();
    const int r = CornerRadius::Control;
    detail::paintCollectionBackdrop(*this, c, m_placeholderText);

    if (usesRowSurface(this)) {
        if (auto* delegate = dynamic_cast<DefaultTreeItemDelegate*>(itemDelegate()))
            delegate->hoverY = viewport()->underMouse() ? viewport()->mapFromGlobal(QCursor::pos()).y() : -1;
    }
    {
        PaintContext pass;
        if (alternatingRowColors())
            pass.stripe = detail::alternateRowStripe(c, backgroundVisible());
        if (m_gridLinesVisibility != GridLinesVisibility::None)
            pass.prepareGrid(*header(), viewport()->width(), m_gridLinesVisibility != GridLinesVisibility::Horizontal);
        QScopedValueRollback<PaintContext*> active(m_paintContext, &pass);
        QTreeView::paintEvent(event);
    }
    // Model edits and expansion can change the top row without moving the scrollbar.
    if (m_stickyParentEnabled && event->rect().top() < qMax(1, m_stickyButton->height()))
        updateStickyParent();

    // --- 3.5 Drop indicator: OnItem highlight ---
    if (m_isDragging && m_dropMode == DropMode::OnItem && m_dropOnIndex.isValid()) {
        QRect targetRect = visualRect(m_dropOnIndex);
        if (!targetRect.isEmpty()) {
            QPainter hp(viewport());
            hp.setRenderHint(QPainter::Antialiasing);
            QColor fill = c.accentDefault;
            fill.setAlphaF(0.12f);
            const int rr = CornerRadius::Control;
            hp.setPen(QPen(c.accentDefault, 2.0));
            hp.setBrush(fill);
            hp.drawRoundedRect(QRectF(targetRect).adjusted(1, 0, -1, 0), rr, rr);
            hp.end();
        }
    }

    // --- 3.6 Drop indicator: Between line ---
    if (m_isDragging && m_dropMode == DropMode::Between && m_dropTargetRow >= 0 && model()) {
        QPainter dp(viewport());
        dp.setRenderHint(QPainter::Antialiasing);

        int siblingCount = model()->rowCount(m_dropTargetParent);
        int y;
        if (m_dropTargetRow < siblingCount) {
            QModelIndex targetIdx = model()->index(m_dropTargetRow, 0, m_dropTargetParent);
            QRect targetRect = visualRect(targetIdx);
            y = targetRect.top();
        } else {
            // After last sibling
            QModelIndex lastIdx = model()->index(siblingCount - 1, 0, m_dropTargetParent);
            QRect lastRect = visualRect(lastIdx);
            y = lastRect.bottom() + 1;
        }

        dp.setPen(QPen(c.accentDefault, 2.0));
        dp.drawLine(::Spacing::Padding::ListItemHorizontal, y,
            viewport()->width() - ::Spacing::Padding::ListItemHorizontal, y);
        const int circleR = 3;
        dp.setBrush(c.accentDefault);
        dp.setPen(Qt::NoPen);
        dp.drawEllipse(QPoint(::Spacing::Padding::ListItemHorizontal, y), circleR, circleR);
        dp.drawEllipse(QPoint(viewport()->width() - ::Spacing::Padding::ListItemHorizontal, y), circleR, circleR);
        dp.end();
    }

    // --- 3.7 Drag floating pixmap (offset from cursor, like file manager) ---
    if (m_isDragging && !m_dragPixmap.isNull()) {
        QPainter fp(viewport());
        fp.setRenderHint(QPainter::Antialiasing);
        fp.setOpacity(0.85);
        const int pixH = qRound(m_dragPixmap.height() / m_dragPixmap.devicePixelRatio());
        // Place pixmap slightly right and below the cursor
        constexpr int kOffsetX = 8;
        constexpr int kOffsetY = 4;
        QPoint pixPos(m_dragCurrentPos.x() + kOffsetX, m_dragCurrentPos.y() - pixH / 2 + kOffsetY);
        fluentDrawPixmapAt(fp, pixPos, m_dragPixmap);
        fp.end();
    }

    // --- 3.8 Selected indicator pill overlay (moving / direction-aware) ---
    if (m_selectionIndicatorVisible && !m_isDragging) {
        QPainter ip(viewport());
        ip.setRenderHint(QPainter::Antialiasing);
        paintSelectedIndicator(ip);
        ip.end();
    }

    // --- 4. Corner masking: fill corners with parent bg (anti-alias) ---
    if (m_borderVisible || m_backgroundVisible) {
        QPainter cp(viewport());
        cp.setRenderHint(QPainter::Antialiasing);

        QPainterPath fullRect;
        fullRect.addRect(QRectF(viewport()->rect()));
        QPainterPath roundedArea;
        roundedArea.addRoundedRect(QRectF(viewport()->rect()), r, r);
        QPainterPath corners = fullRect - roundedArea;

        QColor parentBg = c.bgCanvas;
        if (parentWidget()) {
            const QPalette& pp = parentWidget()->palette();
            if (pp.color(QPalette::Window).alpha() > 0)
                parentBg = pp.color(QPalette::Window);
        }
        cp.fillPath(corners, parentBg);
        cp.end();
    }

    // --- 5. Container border ---
    if (m_borderVisible) {
        QPainter bp(viewport());
        bp.setRenderHint(QPainter::Antialiasing);

        const auto stroke = fluent::painting::DpiPaintMetrics(bp).alignedStroke(QRectF(viewport()->rect()), 1.0);
        QPainterPath borderPath;
        borderPath.addRoundedRect(stroke.rect, r, r);
        bp.setPen(QPen(c.strokeDefault, stroke.width));
        bp.setBrush(Qt::NoBrush);
        bp.drawPath(borderPath);
        bp.end();
    }
}

// ── Layout ────────────────────────────────────────────────────────────────────

void TreeView::resizeEvent(QResizeEvent* event)
{
    QTreeView::resizeEvent(event);
    updateViewportMargins();
    syncFluentScrollBar();
    syncFluentHScrollBar();
    layoutHeader();
}

void TreeView::showEvent(QShowEvent* event)
{
    QTreeView::showEvent(event);
    updateViewportMargins();
    layoutHeader();
    // Defer initial scroll/sync until layout stabilizes to avoid a first-frame flash.
    QTimer::singleShot(0, this, [this]() {
        if (currentIndex().isValid()) {
            scrollTo(currentIndex(), QAbstractItemView::EnsureVisible);
        }
        syncFluentScrollBar();
        syncFluentHScrollBar();
    });
}

void TreeView::changeEvent(QEvent* event)
{
    QTreeView::changeEvent(event);
    if (event->type() == QEvent::EnabledChange) {
        applyThemeStyle(false);
        if (viewport())
            viewport()->update();
    }
}

void TreeView::enterEvent(FluentEnterEvent* event)
{
    setViewportHovered(true);
    QTreeView::enterEvent(event);
}

void TreeView::leaveEvent(QEvent* event)
{
    setViewportHovered(false);
    QTreeView::leaveEvent(event);
}

// ── Overscroll bounce ─────────────────────────────────────────────────────────

void TreeView::wheelEvent(QWheelEvent* event)
{
    if (m_stickyParentEnabled) {
        // Preserve native tracking and momentum. Only interpolate discrete wheel notches.
        // zh_CN: 触控板及惯性滚动保持原始位移，仅平滑鼠标滚轮的离散步进。
        auto* pin = m_stickyButton;
        pin->discreteWheel = event->pixelDelta().isNull() && event->phase() == Qt::NoScrollPhase
            && verticalScrollMode() == ScrollPerPixel;
        if (!pin->discreteWheel || !pin->wheelMotion
            || (event->angleDelta().y() > 0 && verticalScrollBar()->value() == verticalScrollBar()->minimum())
            || (event->angleDelta().y() < 0 && verticalScrollBar()->value() == verticalScrollBar()->maximum()))
            pin->motion.stop();
    }
    m_overscroll->handleWheel(event);
}

int TreeView::verticalOffset() const
{
    // m_overscroll may be null while QTreeView queries offsets during construction.
    const qreal overscroll = m_overscroll ? m_overscroll->value() : 0.0;
    return QTreeView::verticalOffset() - qRound(overscroll);
}

void TreeView::currentChanged(const QModelIndex& current, const QModelIndex& previous)
{
    QTreeView::currentChanged(current, previous);
    if (m_stickyParentEnabled && current.isValid() && verticalScrollMode() == ScrollPerPixel) {
        m_stickyButton->motion.stop();
        if (!m_stickyButton->isHidden()) {
            const int top = visualRect(current).top();
            if (top >= 0 && top < m_stickyButton->height()) {
                const int inset = current.parent() == m_stickyButton->anchor ? m_stickyButton->height() : 0;
                verticalScrollBar()->setValue(verticalScrollBar()->value() + top - inset);
            }
        }
    }
    updateIndicatorMotionForIndex(current, previous);
}

void TreeView::selectionChanged(const QItemSelection& selected, const QItemSelection& deselected)
{
    QTreeView::selectionChanged(selected, deselected);
    syncCheckStatesWithSelection(selected, deselected);
    if (selected.indexes().isEmpty() && (!selectionModel() || selectionModel()->selectedIndexes().isEmpty()))
        clearIndicatorMotionState();
    // Re-selecting the current row emits no currentChanged(), so restore the indicator here.
    else if (!m_currentIndicatorIndex.isValid() && selectionModel() && selectionModel()->isSelected(currentIndex()))
        updateIndicatorMotionForIndex(currentIndex(), QModelIndex());
}

void TreeView::drawBranches(QPainter* /*painter*/, const QRect& /*rect*/, const QModelIndex& /*index*/) const
{
    // Native branches suppressed; the delegate paints Fluent chevrons.
}

void TreeView::drawRow(QPainter* painter, const QStyleOptionViewItem& options, const QModelIndex& index) const
{
    const auto motion = rowMotion();
    const int top = options.rect.top();
    const qreal dy = motion.offset(top);
    if (dy != 0)
        painter->translate(0, dy);
    const auto restoreMotion = qScopeGuard([painter, dy] {
        if (dy != 0)
            painter->translate(0, -dy);
    });

    const bool clipSubtree = motion.inSubtree(top);
    if (clipSubtree && top >= motion.boundary())
        return;
    const bool dim = m_isDragging && index == m_dragSourceIndex;
    if (clipSubtree || dim)
        painter->save();
    if (clipSubtree) {
        QRect clip = options.rect;
        clip.setBottom(qMin(clip.bottom(), qFloor(motion.boundary())));
        painter->setClipRect(clip, Qt::IntersectClip);
    }
    if (dim)
        painter->setOpacity(0.3);

    const QRect rowRect(0, top, viewport()->width(), options.rect.height());
    QColor highlight(Qt::transparent);
    // One continuous background, including the child indentation. Keep the
    // per-cell delegate path for item selection and caller-provided delegates.
    // zh_CN: 整行背景覆盖子级缩进。单元格选择和自定义委托仍由各自负责绘制。
    if (usesRowSurface(this) && !itemDelegateForRow(index.row())) {
        if (auto* delegate = dynamic_cast<DefaultTreeItemDelegate*>(itemDelegate())) {
            const int y = delegate->hoverY;
            const bool hovered = y >= 0 && rowRect.contains(0, y - qRound(dy));
            const bool selected = selectionModel() && selectionModel()->isSelected(index);
            if (hovered || selected) {
                QStyle::State state;
                detail::applyCollectionItemState(state, isEnabled() && (index.flags() & Qt::ItemIsEnabled), selected,
                    hovered, false, hasFocus());
                highlight = detail::collectionItemVisualStyle(state, themeColorsRef()).background;
            }
        }
    }
    auto* pass = m_paintContext;
    // Applications that replace the row style retain the original full-width highlight.
    if (pass && pass->stripe.isValid() && (highlight.alpha() == 0 || dynamic_cast<RowStyle*>(style()))) {
        pass->pendingRow = rowRect;
        pass->highlight = highlight;
    } else {
        paintRowSurface(painter, rowRect, highlight);
    }
    QTreeView::drawRow(painter, options, index);
    if (pass)
        pass->pendingRow = {};

    if (pass && m_gridLinesVisibility != GridLinesVisibility::None && pass->left <= pass->right) {
        painter->save();
        painter->setPen(QPen(themeColorsRef().strokeDivider, 1));
        const int bottom = rowRect.bottom();
        if (m_gridLinesVisibility != GridLinesVisibility::Vertical && indexBelow(index).isValid())
            painter->drawLine(pass->left, bottom, pass->right, bottom);
        if (!pass->dividers.isEmpty() && !isFirstColumnSpanned(index.row(), index.parent())) {
            for (int x : pass->dividers)
                painter->drawLine(x, top, x, bottom);
        }
        painter->restore();
    }

    if (clipSubtree || dim)
        painter->restore();
}

void TreeView::setGridLinesVisibility(GridLinesVisibility visibility)
{
    if (m_gridLinesVisibility == visibility)
        return;
    m_gridLinesVisibility = visibility;
    if (viewport())
        viewport()->update();
    emit gridLinesVisibilityChanged();
}

qreal TreeView::chevronRotation(const QModelIndex& index) const
{
    // Keep the animating parent's chevron synced with the height reveal progress.
    if (m_animParent.isValid() && QModelIndex(m_animParent) == index && m_expandRevealAnim
        && m_expandRevealAnim->state() == QAbstractAnimation::Running) {
        return qBound(0.0, m_expandRevealAnim->currentValue().toReal(), 1.0);
    }
    return isExpanded(index) ? 1.0 : 0.0;
}

void TreeView::setCopyMenuEnabled(bool enabled)
{
    if (m_copyMenuEnabled == enabled)
        return;
    m_copyMenuEnabled = enabled;
    emit copyMenuEnabledChanged(enabled);
}

void TreeView::copyCell(const QModelIndex& index)
{
    detail::CollectionClipboard(this).copy(detail::CollectionClipboard::Cell, index);
}

void TreeView::copyRow(const QModelIndex& index, bool includeHeaders)
{
    detail::CollectionClipboard(this).copy(detail::CollectionClipboard::Row, index, includeHeaders);
}

void TreeView::copySelection(bool includeHeaders)
{
    detail::CollectionClipboard(this).copy(detail::CollectionClipboard::Selection, {}, includeHeaders);
}

void TreeView::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_copyMenuEnabled
        && detail::CollectionClipboard(this).showMenu(event->pos(), event->reason() == QContextMenuEvent::Keyboard)) {
        event->accept();
        return;
    }
    QTreeView::contextMenuEvent(event);
}

void TreeView::keyPressEvent(QKeyEvent* event)
{
    if (QTreeView::state() != QAbstractItemView::EditingState
        && detail::CollectionClipboard::handleKey(this, event, header()->count() > 1))
        return;
    QTreeView::keyPressEvent(event);
}

// ── Drag reorder: mouse events ───────────────────────────────────────────────

void TreeView::mousePressEvent(QMouseEvent* event)
{
    if (m_canReorderItems && event->button() == Qt::LeftButton) {
        QModelIndex idx = indexAt(event->pos());
        if (idx.isValid()) {
            m_dragStartPos = event->pos();
            m_dragSourceIndex = QPersistentModelIndex(idx);
        }
    }
    QTreeView::mousePressEvent(event);
}

void TreeView::mouseMoveEvent(QMouseEvent* event)
{
    if (m_canReorderItems && m_dragSourceIndex.isValid() && (event->buttons() & Qt::LeftButton)) {
        if (!m_isDragging) {
            if ((event->pos() - m_dragStartPos).manhattanLength() >= QApplication::startDragDistance()) {
                m_dragPixmap = renderRowPixmap(m_dragSourceIndex);
                m_dragCurrentPos = event->pos();
                m_isDragging = true;
            }
        }

        if (m_isDragging) {
            m_dragCurrentPos = event->pos();
            computeDropTarget(event->pos());
            viewport()->update();
            event->accept();
            return;
        }
    }
    QTreeView::mouseMoveEvent(event);
}

void TreeView::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_isDragging && event->button() == Qt::LeftButton) {
        if (m_dropMode != DropMode::None && model()) {
            auto* sim = qobject_cast<QStandardItemModel*>(model());
            if (sim && m_dragSourceIndex.isValid()) {
                QModelIndex srcParentIdx = m_dragSourceIndex.parent();
                int srcRow = m_dragSourceIndex.row();

                QStandardItem* srcParentItem =
                    srcParentIdx.isValid() ? sim->itemFromIndex(srcParentIdx) : sim->invisibleRootItem();

                if (m_dropMode == DropMode::OnItem && m_dropOnIndex.isValid()) {
                    QStandardItem* targetItem = sim->itemFromIndex(QModelIndex(m_dropOnIndex));
                    if (srcParentItem && targetItem) {
                        auto row = srcParentItem->takeRow(srcRow);
                        targetItem->appendRow(row);
                        QModelIndex dropParent(m_dropOnIndex);
                        expand(dropParent);
                        QModelIndex newIdx = sim->indexFromItem(row.first());
                        setCurrentIndex(newIdx);
                        QPointer<TreeView> guard(this);
                        emit itemReordered(srcParentIdx, srcRow, dropParent, targetItem->rowCount() - 1);
                        if (!guard)
                            return;
                    }
                } else if (m_dropMode == DropMode::Between) {
                    QStandardItem* dstParentItem = m_dropTargetParent.isValid()
                        ? sim->itemFromIndex(QModelIndex(m_dropTargetParent))
                        : sim->invisibleRootItem();
                    if (srcParentItem && dstParentItem) {
                        bool sameParent = (srcParentItem == dstParentItem);
                        int dstRow = m_dropTargetRow;

                        auto row = srcParentItem->takeRow(srcRow);
                        if (sameParent && srcRow < dstRow)
                            dstRow--;
                        dstParentItem->insertRow(dstRow, row);
                        QModelIndex newIdx = sim->indexFromItem(row.first());
                        setCurrentIndex(newIdx);
                        QPointer<TreeView> guard(this);
                        emit itemReordered(srcParentIdx, srcRow, QModelIndex(m_dropTargetParent), dstRow);
                        if (!guard)
                            return;
                    }
                }
            }
        }

        m_isDragging = false;
        m_dragSourceIndex = QPersistentModelIndex();
        m_dropMode = DropMode::None;
        m_dropTargetParent = QPersistentModelIndex();
        m_dropTargetRow = -1;
        m_dropOnIndex = QPersistentModelIndex();
        m_dragPixmap = QPixmap();
        viewport()->update();
        event->accept();
        return;
    }

    if (m_canReorderItems) {
        m_dragSourceIndex = QPersistentModelIndex();
    }
    QTreeView::mouseReleaseEvent(event);
}

// ── Drag reorder: helpers ────────────────────────────────────────────────────

QPixmap TreeView::renderRowPixmap(const QModelIndex& index) const
{
    if (!index.isValid() || !model())
        return {};

    QRect rect = QTreeView::visualRect(index);
    if (rect.isEmpty())
        return {};

    // Render the row content area (respecting indentation)
    const int contentW = rect.width(); // width after indent
    const int h = rect.height();
    const qreal dpr = devicePixelRatioF();

    QPixmap pix(QSize(contentW, h) * dpr);
    pix.setDevicePixelRatio(dpr);
    pix.fill(Qt::transparent);

    FluentRasterCachePainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    QStyleOptionViewItem opt;
    FLUENT_INIT_VIEW_ITEM_OPTION(&opt);
    opt.rect = QRect(0, 0, contentW, h);
    opt.state |= QStyle::State_Selected | QStyle::State_Enabled;
    opt.state &= ~QStyle::State_MouseOver;
    if (itemDelegate())
        itemDelegate()->paint(&p, opt, index);
    p.end();

    // Scale to 75% for a compact floating thumbnail
    constexpr qreal kScale = 0.75;
    const int sw = qRound(contentW * kScale);
    const int sh = qRound(h * kScale);
    QPixmap scaled = pix.scaled(QSize(sw, sh) * dpr, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);
    return scaled;
}

void TreeView::computeDropTarget(const QPoint& pos)
{
    m_dropMode = DropMode::None;
    m_dropTargetParent = QPersistentModelIndex();
    m_dropTargetRow = -1;
    m_dropOnIndex = QPersistentModelIndex();

    if (!model())
        return;

    QModelIndex idx = indexAt(pos);

    if (!idx.isValid()) {
        if (pos.y() < rowMotion().bounce)
            return;
        // Below all items → insert at end of root
        m_dropMode = DropMode::Between;
        m_dropTargetRow = model()->rowCount();
        return;
    }

    // Can't drop on self or on a descendant of the source (cycle)
    if (idx == m_dragSourceIndex)
        return;
    if (isDescendantOf(idx, m_dragSourceIndex))
        return;

    QRect rect = visualRect(idx);
    int rowH = rect.height();
    if (rowH <= 0)
        return;
    int relY = pos.y() - rect.top();

    // Leaves and branches share the same insertion zones. The center accepts nesting.
    if (relY < rowH / 4 || relY > rowH * 3 / 4) {
        m_dropMode = DropMode::Between;
        m_dropTargetParent = QPersistentModelIndex(idx.parent());
        m_dropTargetRow = idx.row() + (relY > rowH * 3 / 4 ? 1 : 0);
    } else {
        m_dropMode = DropMode::OnItem;
        m_dropOnIndex = QPersistentModelIndex(idx);
    }
}

bool TreeView::isDescendantOf(const QModelIndex& candidate, const QModelIndex& ancestor) const
{
    QModelIndex walk = candidate.parent();
    while (walk.isValid()) {
        if (walk == ancestor)
            return true;
        walk = walk.parent();
    }
    return false;
}

void TreeView::connectIndicatorMotionModel(QAbstractItemModel* model)
{
    if (!model)
        return;

    m_indicatorModelAboutToResetConnection = connect(model, &QAbstractItemModel::modelAboutToBeReset, this,
        &TreeView::clearIndicatorMotionState);
    m_indicatorModelResetConnection = connect(model, &QAbstractItemModel::modelReset, this,
        &TreeView::clearIndicatorMotionState);
    m_indicatorRowsAboutToBeRemovedConnection = connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, this,
        [this](const QModelIndex&, int, int) { clearIndicatorMotionState(); });
}

void TreeView::disconnectIndicatorMotionModel()
{
    QObject::disconnect(m_indicatorModelAboutToResetConnection);
    QObject::disconnect(m_indicatorModelResetConnection);
    QObject::disconnect(m_indicatorRowsAboutToBeRemovedConnection);
    m_indicatorModelAboutToResetConnection = QMetaObject::Connection();
    m_indicatorModelResetConnection = QMetaObject::Connection();
    m_indicatorRowsAboutToBeRemovedConnection = QMetaObject::Connection();
}

void TreeView::clearIndicatorMotionState()
{
    if (m_indicatorMotionAnim)
        m_indicatorMotionAnim->stop();
    m_previousIndicatorIndex = QPersistentModelIndex();
    m_currentIndicatorIndex = QPersistentModelIndex();
    m_activeIndicatorIndex = QPersistentModelIndex();
    setIndicatorMotionDirection(IndicatorVerticalDirection::None);
    setIndicatorHierarchyTransition(IndicatorHierarchyTransition::None);
    setIndicatorMotionProgress(1.0);
    if (viewport())
        viewport()->update();
}

void TreeView::updateIndicatorMotionForIndex(const QModelIndex& current, const QModelIndex& previous)
{
    if (!current.isValid() || !isIndicatorEndpointUsable(current)) {
        clearIndicatorMotionState();
        return;
    }

    if (m_currentIndicatorIndex.isValid() && current == m_currentIndicatorIndex)
        return;

    QPersistentModelIndex previousIndex = m_currentIndicatorIndex;
    if (!previousIndex.isValid() && previous.isValid())
        previousIndex = QPersistentModelIndex(previous);

    const bool hasUsablePrevious = previousIndex.isValid() && isIndicatorEndpointUsable(previousIndex);
    const auto direction = hasUsablePrevious
        ? classifyIndicatorVerticalDirection(previousIndex, current)
        : IndicatorVerticalDirection::None;
    const auto hierarchyTransition = hasUsablePrevious
        ? classifyIndicatorHierarchyTransition(previousIndex, current)
        : IndicatorHierarchyTransition::None;

    m_previousIndicatorIndex = hasUsablePrevious ? previousIndex : QPersistentModelIndex();
    m_currentIndicatorIndex = QPersistentModelIndex(current);
    m_activeIndicatorIndex = QPersistentModelIndex(current);
    setIndicatorMotionDirection(direction);
    setIndicatorHierarchyTransition(hierarchyTransition);
    startIndicatorMotionAnimation(hasUsablePrevious && m_indicatorMotionAnimationEnabled);
}

void TreeView::startIndicatorMotionAnimation(bool animated)
{
    if (!m_indicatorMotionAnim)
        return;

    m_indicatorMotionAnim->stop();
    if (!animated) {
        setIndicatorMotionProgress(1.0);
        if (viewport())
            viewport()->update();
        return;
    }

    setIndicatorMotionProgress(0.0);
    m_indicatorMotionAnim->setStartValue(0.0);
    m_indicatorMotionAnim->setEndValue(1.0);
    ::fluent::detail::startMotionTransition(m_indicatorMotionAnim, themeAnimation().normal,
        m_indicatorMotionAnimationEnabled);
}

bool TreeView::isIndicatorEndpointUsable(const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != model())
        return false;

    QModelIndex walk = index;
    while (walk.isValid()) {
        if (isRowHidden(walk.row(), walk.parent()))
            return false;
        const QModelIndex parent = walk.parent();
        if (parent.isValid() && !isExpanded(parent))
            return false;
        walk = parent;
    }
    return true;
}

int TreeView::indicatorHierarchyDepth(const QModelIndex& index) const
{
    int depth = 0;
    QModelIndex walk = index.parent();
    while (walk.isValid()) {
        ++depth;
        walk = walk.parent();
    }
    return depth;
}

TreeView::IndicatorVerticalDirection TreeView::classifyIndicatorVerticalDirection(const QModelIndex& previous,
    const QModelIndex& current) const
{
    if (!previous.isValid() || !current.isValid() || previous == current)
        return IndicatorVerticalDirection::None;

    const QRect previousRect = visualRect(previous);
    const QRect currentRect = visualRect(current);
    if (!previousRect.isEmpty() && !currentRect.isEmpty() && previousRect.center().y() != currentRect.center().y())
        return currentRect.center().y() > previousRect.center().y()
            ? IndicatorVerticalDirection::Down
            : IndicatorVerticalDirection::Up;

    constexpr int kMaxVisibleWalk = 10000;
    QModelIndex walk = indexBelow(previous);
    for (int i = 0; i < kMaxVisibleWalk && walk.isValid(); ++i) {
        if (walk == current)
            return IndicatorVerticalDirection::Down;
        walk = indexBelow(walk);
    }

    walk = indexAbove(previous);
    for (int i = 0; i < kMaxVisibleWalk && walk.isValid(); ++i) {
        if (walk == current)
            return IndicatorVerticalDirection::Up;
        walk = indexAbove(walk);
    }

    return IndicatorVerticalDirection::None;
}

TreeView::IndicatorHierarchyTransition TreeView::classifyIndicatorHierarchyTransition(const QModelIndex& previous,
    const QModelIndex& current) const
{
    if (!previous.isValid() || !current.isValid() || previous == current)
        return IndicatorHierarchyTransition::None;

    const int previousDepth = indicatorHierarchyDepth(previous);
    const int currentDepth = indicatorHierarchyDepth(current);
    if (currentDepth > previousDepth)
        return IndicatorHierarchyTransition::Inward;
    if (currentDepth < previousDepth)
        return IndicatorHierarchyTransition::Outward;
    return IndicatorHierarchyTransition::SameLevel;
}

void TreeView::setIndicatorMotionProgress(qreal progress)
{
    const qreal clamped = qBound(0.0, progress, 1.0);
    if (qFuzzyCompare(m_indicatorMotionProgress + 1.0, clamped + 1.0))
        return;
    m_indicatorMotionProgress = clamped;
    emit indicatorMotionProgressChanged();
}

void TreeView::setIndicatorMotionDirection(IndicatorVerticalDirection direction)
{
    if (m_indicatorMotionDirection == direction)
        return;
    m_indicatorMotionDirection = direction;
    emit indicatorMotionDirectionChanged();
}

void TreeView::setIndicatorHierarchyTransition(IndicatorHierarchyTransition transition)
{
    if (m_indicatorHierarchyTransition == transition)
        return;
    m_indicatorHierarchyTransition = transition;
    emit indicatorHierarchyTransitionChanged();
}

void TreeView::syncCheckStatesWithSelection(const QItemSelection& selected, const QItemSelection& deselected)
{
    if (m_syncingCheckStateWithSelection)
        return;
    if (m_selectionMode != SelectionMode::Multiple && m_selectionMode != SelectionMode::Extended)
        return;
    if (!model() || !selectionModel())
        return;

    m_syncingCheckStateWithSelection = true;
    for (const QModelIndex& index : deselected.indexes()) {
        if (!shouldSyncCheckStateWithSelection(index))
            continue;
        applyCheckStateToSubtree(index, Qt::Unchecked);
        updateAncestorCheckStates(index);
    }
    for (const QModelIndex& index : selected.indexes()) {
        if (!shouldSyncCheckStateWithSelection(index))
            continue;
        applyCheckStateToSubtree(index, Qt::Checked);
        updateAncestorCheckStates(index);
    }
    m_syncingCheckStateWithSelection = false;

    if (viewport())
        viewport()->update();
}

bool TreeView::shouldSyncCheckStateWithSelection(const QModelIndex& index) const
{
    if (m_selectionMode != SelectionMode::Multiple && m_selectionMode != SelectionMode::Extended)
        return false;
    if (!index.isValid() || !model() || index.model() != model() || index.column() != 0)
        return false;
    if (!(model()->flags(index) & Qt::ItemIsUserCheckable))
        return false;
    return index.data(Qt::CheckStateRole).isValid();
}

void TreeView::applyCheckStateToSubtree(const QModelIndex& index, Qt::CheckState state)
{
    if (!shouldSyncCheckStateWithSelection(index))
        return;

    setCheckStateAndSelection(index, state);
    const int rows = model()->rowCount(index);
    for (int row = 0; row < rows; ++row)
        applyCheckStateToSubtree(model()->index(row, 0, index), state);
}

void TreeView::updateAncestorCheckStates(const QModelIndex& index)
{
    QModelIndex parent = index.parent();
    while (parent.isValid()) {
        if (shouldSyncCheckStateWithSelection(parent))
            setCheckStateAndSelection(parent, aggregateChildCheckState(parent));
        parent = parent.parent();
    }
}

Qt::CheckState TreeView::aggregateChildCheckState(const QModelIndex& parent) const
{
    int checkableChildren = 0;
    int checkedChildren = 0;
    int uncheckedChildren = 0;

    const int rows = model() ? model()->rowCount(parent) : 0;
    for (int row = 0; row < rows; ++row) {
        const QModelIndex child = model()->index(row, 0, parent);
        if (!shouldSyncCheckStateWithSelection(child))
            continue;

        ++checkableChildren;
        const auto state = static_cast<Qt::CheckState>(child.data(Qt::CheckStateRole).toInt());
        if (state == Qt::Checked)
            ++checkedChildren;
        else if (state == Qt::Unchecked)
            ++uncheckedChildren;
    }

    if (checkableChildren > 0 && checkedChildren == checkableChildren)
        return Qt::Checked;
    if (checkableChildren > 0 && uncheckedChildren == checkableChildren)
        return Qt::Unchecked;
    return Qt::PartiallyChecked;
}

void TreeView::setCheckStateAndSelection(const QModelIndex& index, Qt::CheckState state)
{
    if (!shouldSyncCheckStateWithSelection(index))
        return;

    if (static_cast<Qt::CheckState>(index.data(Qt::CheckStateRole).toInt()) != state)
        model()->setData(index, state, Qt::CheckStateRole);

    const QItemSelectionModel::SelectionFlags flags = (state == Qt::Checked)
        ? (QItemSelectionModel::Select | QItemSelectionModel::Rows)
        : (QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
    selectionModel()->select(index, flags);
    if (state == Qt::Checked)
        selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
}

qreal TreeView::computeSubtreeHeight(const QModelIndex& parent) const
{
    if (!parent.isValid() || !isExpanded(parent))
        return 0.0;
    qreal height = 0.0;
    QModelIndex walk = indexBelow(parent);
    while (walk.isValid() && isDescendantOf(walk, parent)) {
        const QRect rowRect = visualRect(walk);
        height += fluentItemViewRowHeight(this, walk, rowRect);
        walk = indexBelow(walk);
    }
    return height;
}

void TreeView::startExpandReveal(const QModelIndex& parent)
{
    if (!m_expandRevealAnim || !parent.isValid())
        return;
    if (!isVisible()) {
        clearExpandRevealState(); // not on screen → no reveal animation
        return;
    }

    const qreal resume =
        (m_animParent.isValid() && QModelIndex(m_animParent) == parent
            && m_expandRevealAnim->state() == QAbstractAnimation::Running)
        ? qBound(0.0, m_expandRevealAnim->currentValue().toReal(), 1.0)
        : 0.0;

    m_expandRevealAnim->stop();
    m_animExpanding = true;
    m_pendingCollapseFinalize = false;
    m_animParent = QPersistentModelIndex(parent);
    m_animSubtreeHeight = computeSubtreeHeight(parent);
    if (m_animSubtreeHeight <= 0.0) {
        clearExpandRevealState();
        return;
    }
    const int duration = qMax(1, qRound(kExpandRevealDuration * (1.0 - resume)));
    m_expandRevealAnim->setStartValue(resume);
    m_expandRevealAnim->setEndValue(1.0);
    ::fluent::detail::startMotionTransition(m_expandRevealAnim, duration, m_animEnabled);
    if (viewport())
        viewport()->update();
}

void TreeView::startCollapseReveal(const QModelIndex& parent)
{
    if (!m_expandRevealAnim || !parent.isValid()) {
        if (parent.isValid())
            setExpanded(parent, false);
        return;
    }

    const bool resuming = m_animParent.isValid() && QModelIndex(m_animParent) == parent
        && m_expandRevealAnim->state() == QAbstractAnimation::Running;
    const qreal resume = resuming ? qBound(0.0, m_expandRevealAnim->currentValue().toReal(), 1.0) : 1.0;

    m_expandRevealAnim->stop();
    m_animExpanding = false;
    m_pendingCollapseFinalize = true;
    m_animParent = QPersistentModelIndex(parent);
    if (!resuming)
        m_animSubtreeHeight = computeSubtreeHeight(parent);
    if (m_animSubtreeHeight <= 0.0) {
        m_pendingCollapseFinalize = false;
        clearExpandRevealState();
        setExpanded(parent, false);
        return;
    }
    const int duration = qMax(1, qRound(kExpandRevealDuration * resume));
    m_expandRevealAnim->setStartValue(resume);
    m_expandRevealAnim->setEndValue(0.0);
    ::fluent::detail::startMotionTransition(m_expandRevealAnim, duration, m_animEnabled);
    if (viewport())
        viewport()->update();
}

void TreeView::finalizeDeferredCollapse()
{
    const QModelIndex parent = QModelIndex(m_animParent);
    m_pendingCollapseFinalize = false;
    m_animParent = QPersistentModelIndex();
    m_animExpanding = true;
    m_animSubtreeHeight = 0.0;
    const QPointer<TreeView> guard(this);
    if (parent.isValid())
        setExpanded(parent, false); // real collapse → fires collapsed()
    if (guard && viewport())
        viewport()->update();
}

void TreeView::clearExpandRevealState()
{
    if (m_expandRevealAnim)
        m_expandRevealAnim->stop();
    m_animParent = QPersistentModelIndex();
    m_animExpanding = true;
    m_animSubtreeHeight = 0.0;
    m_pendingCollapseFinalize = false;
    if (viewport())
        viewport()->update();
}

void TreeView::completeActiveExpandReveal()
{
    if (!m_expandRevealAnim || m_expandRevealAnim->state() != QAbstractAnimation::Running || !m_animParent.isValid())
        return;

    const QModelIndex parent = QModelIndex(m_animParent);
    const bool shouldCollapse = !m_animExpanding || m_pendingCollapseFinalize;
    m_expandRevealAnim->stop();
    if (shouldCollapse) {
        finalizeDeferredCollapse();
        return;
    }
    clearExpandRevealState();
    if (parent.isValid() && viewport())
        viewport()->update(visualRect(parent));
}

// ── Selected indicator pill ────────────────────────────────────────────────────

QRectF TreeView::selectedIndicatorBaseRect(const QModelIndex& index) const
{
    if (!index.isValid() || index.model() != model() || !viewport())
        return {};

    auto row = QTreeView::visualRect(index);
    const bool fullRow = usesRowSurface(this) && dynamic_cast<DefaultTreeItemDelegate*>(itemDelegate());
    if (fullRow && row.height() > 0) {
        row.setLeft(0);
        row.setRight(viewport()->width() - 1);
    }
    if (row.isEmpty())
        return {};

    const auto motion = rowMotion();
    const auto painted = QRectF(row).translated(0, motion.offset(row.top()));
    if (!painted.intersects(viewport()->rect()))
        return {};

    const qreal inset = indicatorInsetForIndex(index, m_selectionIndicatorStyle);
    const qreal x =
        fullRow && isRightToLeft() ? painted.right() - inset - m_selectionIndicatorStyle.width : painted.left() + inset;
    const qreal y = painted.center().y() - m_selectionIndicatorStyle.height / 2.0;
    QRectF pill(x, y, m_selectionIndicatorStyle.width, m_selectionIndicatorStyle.height);
    if (motion.inSubtree(row.top()))
        pill.setBottom(qMin(pill.bottom(), motion.boundary() + motion.bounce));
    return pill.isEmpty() ? QRectF() : pill;
}

QRectF TreeView::currentSelectedIndicatorRect() const
{
    return selectedIndicatorRect();
}

void TreeView::paintSelectedIndicator(QPainter& painter) const
{

    if (!selectionModel() || !themeColorsRef().accentDefault.isValid())
        return;

    const QRectF rect = currentSelectedIndicatorRect();
    if (rect.isEmpty())
        return;

    const qreal radius = rect.width() / 2.0;
    painter.setPen(Qt::NoPen);
    painter.setBrush(themeColorsRef().accentDefault);
    painter.drawRoundedRect(rect, radius, radius);
}

QRect TreeView::indicatorMotionDirtyRect() const
{
    if (!viewport())
        return {};

    // Transparent views recompose the full viewport so parent surfaces don't retain accent trails;
    // opaque views only need the vertical band spanning the previous and current rows.
    if (!m_backgroundVisible)
        return viewport()->rect();

    QRect band;
    if (m_currentIndicatorIndex.isValid())
        band = visualRect(QModelIndex(m_currentIndicatorIndex));
    if (m_previousIndicatorIndex.isValid())
        band = band.united(visualRect(QModelIndex(m_previousIndicatorIndex)));
    if (band.isNull())
        return viewport()->rect();

    band.setLeft(0);
    band.setRight(viewport()->width());
    return band.adjusted(0, -2, 0, 2);
}

void TreeView::setViewportHovered(bool hovered)
{
    if (m_viewportHovered == hovered)
        return;
    m_viewportHovered = hovered;
    emit viewportHoveredChanged();
}

// ── Theme ─────────────────────────────────────────────────────────────────────

void TreeView::onThemeUpdated()
{
    applyThemeStyle();
}

void TreeView::applyThemeStyle(bool refreshFonts)
{
    const auto& c = themeColorsRef();
    detail::applyCollectionPalette(*this, c, refreshFonts);
    if (auto* columns = dynamic_cast<detail::CollectionHeaderView*>(header())) {
        auto colors = palette();
        QColor background = c.bgLayer;
        background.setAlpha(255);
        colors.setColor(QPalette::Button, background);
        colors.setColor(QPalette::ButtonText, c.textSecondary);
        columns->setPalette(colors);
        if (refreshFonts)
            columns->setFont(detail::collectionHeaderFont(*this));
        columns->viewport()->update();
    }
    detail::styleCollectionLabel(m_headerLabel, *this, isEnabled() ? c.textPrimary : c.textDisabled,
        Typography::FontRole::Subtitle, refreshFonts);

    updateViewportMargins();
    layoutHeader();
    update();
}

// ── Internal layout helpers ───────────────────────────────────────────────────

void TreeView::layoutHeader()
{
    if (!m_headerLabel || m_headerLabel->isHidden())
        return;

    const int headerH = m_headerLabel->sizeHint().height() + ::Spacing::Gap::Normal;
    m_headerLabel->setGeometry(0, 0, width(), headerH);
    m_headerLabel->raise();
}

void TreeView::updateViewportMargins()
{
    auto* columnHeader = header();
    const bool hasColumns = columnHeader && !columnHeader->isHidden();
    const int columnHeight = hasColumns
        ? qBound(columnHeader->minimumHeight(), columnHeader->sizeHint().height(), columnHeader->maximumHeight())
        : 0;
    const int titleHeight =
        m_headerLabel && !m_headerLabel->isHidden() ? m_headerLabel->sizeHint().height() + ::Spacing::Gap::Normal : 0;
    // Retain Qt's column-header space. The caption precedes it; a headerless tree
    // keeps the established first-row inset without introducing a gap below columns.
    // zh_CN: 保留 Qt 列头的高度，标题位于列头之前；无列头时保留原有首行间距。
    auto margins = viewportMargins();
    const int headerHeight = titleHeight + columnHeight;
    const int base = (hasColumns || titleHeight > 0) ? headerHeight : m_headerlessTopInset;
    margins.setTop(base);
    setViewportMargins(margins);
    if (hasColumns) {
        const QRect viewRect = viewport()->geometry();
        columnHeader->setGeometry(viewRect.x(), viewRect.y() - columnHeight, viewRect.width(), columnHeight);
    }
}

void TreeView::syncFluentScrollBar()
{
    ::fluent::scrolling::suppressNativeScrollBars(verticalScrollBar(), horizontalScrollBar());
    if (!m_vScrollBar)
        return;
    if (!::fluent::scrolling::mirrorNativeScrollBar(m_vScrollBar, verticalScrollBar()))
        return;

    constexpr int kScrollBarRightInset = ::Spacing::XSmall / 2;
    constexpr int kScrollBarVerticalInset = ::Spacing::XSmall / 2;
    const QRect r = rect();
    const bool hasHeader = (header() && !header()->isHidden()) || (m_headerLabel && !m_headerLabel->isHidden());
    const int top = viewport()->geometry().top() + (hasHeader ? kScrollBarVerticalInset : 0);
    ::fluent::scrolling::placeVerticalScrollBar(m_vScrollBar, r, top, kScrollBarRightInset,
        kScrollBarVerticalInset - 1);
}

void TreeView::syncFluentHScrollBar()
{
    ::fluent::scrolling::suppressNativeScrollBars(verticalScrollBar(), horizontalScrollBar());
    if (!m_hScrollBar)
        return;

    if (!m_horizontalFluentScrollBarEnabled) {
        m_hScrollBar->hide();
        return;
    }

    if (!::fluent::scrolling::mirrorNativeScrollBar(m_hScrollBar, horizontalScrollBar()))
        return;

    constexpr int kScrollBarHorizontalInset = 4;
    constexpr int kScrollBarBottomInset = 4;
    ::fluent::scrolling::placeHorizontalScrollBar(m_hScrollBar, rect(), kScrollBarHorizontalInset,
        kScrollBarHorizontalInset, kScrollBarBottomInset);
}

void TreeView::refreshFluentScrollChrome()
{
    syncFluentScrollBar();
    syncFluentHScrollBar();
}

} // namespace fluent::collections
