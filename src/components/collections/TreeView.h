#ifndef TREEVIEW_H
#define TREEVIEW_H

#include "../../compatibility/LibraryExport.h"
#include "../../compatibility/InputEventCompat.h"
#include <QTreeView>
#include <QPersistentModelIndex>
#include <QHash>
#include <QRectF>
#include <QStandardItemModel>

#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"
#include "SelectionMode.h"

class QLabel;
class QPaintEvent;
class QResizeEvent;
class QShowEvent;
class QVariantAnimation;
class QWheelEvent;
class QTimer;

namespace fluent::scrolling {
class ScrollBar;
class OverscrollController;
} // namespace fluent::scrolling

namespace fluent::collections {

/**
 * @brief Tree view with hierarchical selection indicator motion and check-state sync.
 * Built on QTreeView with animated expand/collapse reveal, moving selection pill, header/placeholder text, and drag reordering.
 * zh_CN: 具备层级选中指示动效和复选状态同步的树形视图，支持展开/收起动画、标题/占位文本及拖拽重排。
 */
class FLUENT_QT_EXPORT TreeView : public QTreeView, public FluentElement, public QMLPlus {
    Q_OBJECT

public:
    using SelectionMode = ::fluent::collections::SelectionMode;

    enum class IndicatorVerticalDirection { None, Up, Down };
    Q_ENUM(IndicatorVerticalDirection)

    enum class IndicatorHierarchyTransition { None, SameLevel, Inward, Outward };
    Q_ENUM(IndicatorHierarchyTransition)

    /**
     * @brief Controls which interior hairline grid dividers TreeView paints between rows and columns.
     * zh_CN: 控制 TreeView 在行列之间绘制哪些细网格分隔线。
     */
    enum class GridLinesVisibility {
        None,
        Horizontal,
        Vertical,
        Both,
    };
    Q_ENUM(GridLinesVisibility)

    /**
     * @brief Style parameters used by the moving selection indicator overlay.
     * zh_CN: 移动选中指示器覆盖层使用的样式参数。
     */
    struct SelectionIndicatorStyle {
        qreal inset = 6.0;
        qreal width = 3.0;
        qreal height = 16.0;
        int insetRole = -1;
    };

    /**
     * @brief Selection mode used by the collection view.
     * zh_CN: 集合视图使用的选择模式。
     */
    Q_PROPERTY(SelectionMode selectionMode READ selectionMode WRITE setSelectionMode NOTIFY selectionModeChanged)
    /**
     * @brief Fluent typography role used for text rendering.
     * zh_CN: 文本绘制使用的 Fluent 字号样式。
     */
    Q_PROPERTY(Typography::FontRole fontRole READ fontRole WRITE setFontRole NOTIFY fontRoleChanged)
    /**
     * @brief Whether the viewport is currently hovered.
     * zh_CN: 视口当前是否处于悬停状态。
     */
    Q_PROPERTY(bool viewportHovered READ viewportHovered NOTIFY viewportHoveredChanged)
    /**
     * @brief Animated progress of the tree selection indicator.
     * zh_CN: 树选中指示器的动画进度。
     */
    Q_PROPERTY(qreal indicatorMotionProgress READ indicatorMotionProgress NOTIFY indicatorMotionProgressChanged)
    /**
     * @brief Vertical direction used by tree indicator motion.
     * zh_CN: 树指示器动效使用的垂直方向。
     */
    Q_PROPERTY(IndicatorVerticalDirection indicatorMotionDirection
        READ indicatorMotionDirection
        NOTIFY indicatorMotionDirectionChanged)
    /**
     * @brief Hierarchy transition mode used by tree indicator motion.
     * zh_CN: 树指示器动效使用的层级转场模式。
     */
    Q_PROPERTY(IndicatorHierarchyTransition indicatorHierarchyTransition
        READ indicatorHierarchyTransition
        NOTIFY indicatorHierarchyTransitionChanged)
    /**
     * @brief Whether tree indicator motion animation is enabled.
     * zh_CN: 是否启用树指示器动效动画。
     */
    Q_PROPERTY(bool indicatorMotionAnimationEnabled
        READ isIndicatorMotionAnimationEnabled
        WRITE setIndicatorMotionAnimationEnabled
        NOTIFY indicatorMotionAnimationEnabledChanged)
    /**
     * @brief Whether the Fluent horizontal scroll overlay is allowed to appear.
     * zh_CN: 控制 Fluent 水平滚动条覆盖层是否允许显示。
     */
    Q_PROPERTY(bool horizontalFluentScrollBarEnabled
        READ isHorizontalFluentScrollBarEnabled
        WRITE setHorizontalFluentScrollBarEnabled)

    /**
     * @brief Whether the control frame border is painted.
     * zh_CN: 是否绘制控件外框边线。
     */
    Q_PROPERTY(bool borderVisible READ borderVisible WRITE setBorderVisible NOTIFY borderVisibleChanged)
    /**
     * @brief Whether the control background is painted.
     * zh_CN: 是否绘制控件背景。
     */
    Q_PROPERTY(bool backgroundVisible READ backgroundVisible WRITE setBackgroundVisible NOTIFY backgroundVisibleChanged)
    /**
     * @brief Minimum height of built-in rows in logical pixels. Defaults to 32 and clamps to at least 24.
     * zh_CN: 内置行的最小高度，单位为逻辑像素。默认 32，最小 24。
     */
    Q_PROPERTY(int defaultRowHeight READ defaultRowHeight WRITE setDefaultRowHeight NOTIFY defaultRowHeightChanged)
    /**
     * @brief Controls which interior hairline grid dividers TreeView paints between rows and columns.
     * zh_CN: 控制 TreeView 在行列之间绘制哪些细网格分隔线。
     */
    Q_PROPERTY(GridLinesVisibility gridLinesVisibility
        READ gridLinesVisibility
        WRITE setGridLinesVisibility
        NOTIFY gridLinesVisibilityChanged)
    /**
     * @brief Optional caption above the column header and rows.
     * Column headers are hidden by default; use setHeaderHidden(false) to show model header data.
     * zh_CN: 列头与条目上方的可选标题。列头默认隐藏，可用 setHeaderHidden(false) 显示模型表头数据。
     */
    Q_PROPERTY(QString headerText READ headerText WRITE setHeaderText NOTIFY headerTextChanged)
    /**
     * @brief Space above the first row when both the caption and column headers are hidden.
     * Defaults to 2 logical pixels. Set to 0 to meet an external header edge.
     * zh_CN: 未显示标题和列头时首行上方的间距，默认 2 个逻辑像素。设为 0 可紧贴外置表头。
     */
    Q_PROPERTY(int headerlessTopInset
        READ headerlessTopInset
        WRITE setHeaderlessTopInset
        NOTIFY headerlessTopInsetChanged)
    /**
     * @brief Text shown when the model has no items.
     * zh_CN: 模型为空时显示的占位文本。
     */
    Q_PROPERTY(QString placeholderText READ placeholderText WRITE setPlaceholderText NOTIFY placeholderTextChanged)

    /**
     * @brief Whether drag reordering is enabled.
     * zh_CN: 是否启用拖拽重排。
     */
    Q_PROPERTY(bool canReorderItems READ canReorderItems WRITE setCanReorderItems NOTIFY canReorderItemsChanged)
    /**
     * @brief Whether boundary wheel input may continue to an enclosing scroller.
     * zh_CN: 边界滚轮输入是否允许继续传递给外层滚动容器。
     */
    Q_PROPERTY(bool scrollChainingEnabled
        READ isScrollChainingEnabled
        WRITE setScrollChainingEnabled
        NOTIFY scrollChainingEnabledChanged)
    /**
     * @brief Whether elastic overscroll bounce is enabled at scroll boundaries.
     * Enabled by default; disable when scrolling should stop cleanly at the edge.
     * zh_CN: 滚动到达边界时是否启用弹性回弹（默认开启，希望在边界直接停住时可关闭）。
     */
    Q_PROPERTY(bool overscrollEnabled
        READ isOverscrollEnabled
        WRITE setOverscrollEnabled
        NOTIFY overscrollEnabledChanged)

    /**
     * @brief Pins the offscreen parent of the first visible row. Activating it scrolls back without selecting.
     * zh_CN: 在顶部固定首个可见行已滚出视口的父节点，点击可回到父节点并保留选择。默认关闭。
     */
    Q_PROPERTY(bool stickyParentEnabled
        READ isStickyParentEnabled
        WRITE setStickyParentEnabled
        NOTIFY stickyParentEnabledChanged)
    bool isStickyParentEnabled() const { return m_stickyParentEnabled; }
    void setStickyParentEnabled(bool enabled);

    /**
     * @brief Enables the built-in copy menu under Qt's default context menu policy. Off by default.
     * zh_CN: 在 Qt 默认上下文菜单策略下启用内置复制菜单，默认关闭。
     */
    Q_PROPERTY(bool copyMenuEnabled READ isCopyMenuEnabled WRITE setCopyMenuEnabled NOTIFY copyMenuEnabledChanged)

    explicit TreeView(QWidget* parent = nullptr);
    ~TreeView() override;

    QRect visualRect(const QModelIndex& index) const override;
    QModelIndex indexAt(const QPoint& point) const override;
    void setModel(QAbstractItemModel* model) override;
    void setSelectionModel(QItemSelectionModel* selectionModel) override;

    SelectionMode selectionMode() const { return m_selectionMode; }
    void setSelectionMode(SelectionMode mode);

    Typography::FontRole fontRole() const { return m_fontRole; }
    void setFontRole(Typography::FontRole role);

    bool borderVisible() const { return m_borderVisible; }
    bool isBorderVisible() const { return borderVisible(); }
    void setBorderVisible(bool visible);

    bool backgroundVisible() const { return m_backgroundVisible; }
    bool isBackgroundVisible() const { return backgroundVisible(); }
    void setBackgroundVisible(bool visible);

    int defaultRowHeight() const { return m_defaultRowHeight; }
    /**
     * @brief Sets the built-in row height floor. Taller size hints and custom delegates retain their own sizing.
     * zh_CN: 设置内置行高下限，保留更高的尺寸提示和自定义委托的尺寸策略。
     */
    void setDefaultRowHeight(int height);

    /**
     * @brief Returns which interior hairline grid dividers TreeView paints between rows and columns.
     * zh_CN: 返回 TreeView 在行列之间绘制的细网格分隔线模式。
     */
    GridLinesVisibility gridLinesVisibility() const { return m_gridLinesVisibility; }
    /**
     * @brief Sets interior dividers for default and custom delegates across rows and visible columns.
     * zh_CN: 设置行与可见列之间的内部分隔线，默认委托和自定义委托均生效。
     */
    void setGridLinesVisibility(GridLinesVisibility visibility);

    QString headerText() const { return m_headerText; }
    void setHeaderText(const QString& text);
    int headerlessTopInset() const { return m_headerlessTopInset; }
    void setHeaderlessTopInset(int inset);

    QString placeholderText() const { return m_placeholderText; }
    void setPlaceholderText(const QString& text);

    bool viewportHovered() const { return m_viewportHovered; }
    bool isViewportHovered() const { return viewportHovered(); }

    bool canReorderItems() const { return m_canReorderItems; }
    void setCanReorderItems(bool enabled);

    bool isScrollChainingEnabled() const;
    void setScrollChainingEnabled(bool enabled);

    bool isOverscrollEnabled() const;
    void setOverscrollEnabled(bool enabled);

    void expandAll();
    void collapseAll();
    void toggleExpanded(const QModelIndex& index);

    QModelIndex selectedItem() const;
    QModelIndexList selectedItems() const;
    void setSelectedItem(const QModelIndex& index);

    bool isCopyMenuEnabled() const { return m_copyMenuEnabled; }
    void setCopyMenuEnabled(bool enabled);
    /**
     * @brief Copies the display text of one visible cell without changing the selection.
     * zh_CN: 复制一个可见单元格的显示文本，保持选区不变。
     */
    Q_INVOKABLE void copyCell(const QModelIndex& index);
    /**
     * @brief Copies the visible columns of one row in display order, optionally preceded by column names.
     * zh_CN: 按显示顺序复制一行的可见列，可在首行附上列名。
     */
    Q_INVOKABLE void copyRow(const QModelIndex& index, bool includeHeaders = false);
    /**
     * @brief Copies the selection in display order as tab-separated text, or the current cell if nothing is selected.
     * Hidden items are omitted. Unselected intersections stay blank. Optionally includes column names.
     * zh_CN: 按显示顺序复制制表符分隔的选区文本，无选区时复制当前单元格。跳过隐藏项，未选中的交叉单元格留空，可附带列名。
     */
    Q_INVOKABLE void copySelection(bool includeHeaders = false);

    qreal indicatorMotionProgress() const { return m_indicatorMotionProgress; }
    IndicatorVerticalDirection indicatorMotionDirection() const { return m_indicatorMotionDirection; }
    IndicatorHierarchyTransition indicatorHierarchyTransition() const { return m_indicatorHierarchyTransition; }
    bool isIndicatorMotionAnimationEnabled() const { return m_indicatorMotionAnimationEnabled; }
    void setIndicatorMotionAnimationEnabled(bool enabled);
    qreal selectedIndicatorProgress(const QModelIndex& index) const;
    bool isIndicatorMotionActiveForIndex(const QModelIndex& index) const;
    QModelIndex indicatorMotionPreviousIndex() const;
    QModelIndex indicatorMotionCurrentIndex() const;

    /**
     * @brief Returns the current selected indicator geometry in viewport coordinates.
     * zh_CN: 返回当前选中指示器在视口坐标系中的几何区域。
     */
    QRectF selectedIndicatorRect() const;
    /**
     * @brief Returns selected indicator geometry for a normalized transition progress.
     * zh_CN: 返回指定归一化过渡进度下的选中指示器几何区域。
     */
    QRectF selectedIndicatorRect(qreal progress) const;
    /**
     * @brief Returns the style used by the selected indicator overlay.
     * zh_CN: 返回选中指示器覆盖层使用的样式。
     */
    SelectionIndicatorStyle selectionIndicatorStyle() const { return m_selectionIndicatorStyle; }
    /**
     * @brief Sets the style used by the selected indicator overlay.
     * zh_CN: 设置选中指示器覆盖层使用的样式。
     */
    void setSelectionIndicatorStyle(const SelectionIndicatorStyle& style);
    /**
     * @brief Whether the Fluent accent selection-indicator overlay is visible.
     * zh_CN: Fluent accent 选中指示器覆盖层是否可见。
     */
    bool selectionIndicatorVisible() const;
    void setSelectionIndicatorVisible(bool visible);
    qreal selectionIndicatorInset() const { return m_selectionIndicatorStyle.inset; }
    void setSelectionIndicatorInset(qreal inset);
    /**
     * @brief Returns the height of the Fluent selection-indicator pill.
     * zh_CN: 返回 Fluent 选中指示器药丸的高度。
     */
    qreal selectionIndicatorHeight() const { return m_selectionIndicatorStyle.height; }
    /**
     * @brief Sets the height of the Fluent selection-indicator pill.
     * zh_CN: 设置 Fluent 选中指示器药丸的高度。
     */
    void setSelectionIndicatorHeight(qreal height);

    ::fluent::scrolling::ScrollBar* verticalFluentScrollBar() const;
    ::fluent::scrolling::ScrollBar* horizontalFluentScrollBar() const;
    /**
     * @brief Returns whether the Fluent horizontal scroll overlay may be shown.
     * zh_CN: 返回 Fluent 水平滚动条覆盖层是否允许显示。
     */
    bool isHorizontalFluentScrollBarEnabled() const { return m_horizontalFluentScrollBarEnabled; }
    /**
     * @brief Enables or disables the Fluent horizontal scroll overlay.
     * zh_CN: 启用或禁用 Fluent 水平滚动条覆盖层。
     */
    void setHorizontalFluentScrollBarEnabled(bool enabled);

    void refreshFluentScrollChrome();

signals:
    void copyMenuEnabledChanged(bool enabled);
    /**
     * @brief Reports the result of a copy request. Web clipboard writes may complete asynchronously.
     * zh_CN: 报告复制请求是否成功。浏览器剪贴板写入可能异步完成。
     */
    void copyCompleted(bool success);
    void selectionModeChanged();
    void fontRoleChanged();
    void viewportHoveredChanged();
    void borderVisibleChanged();
    void backgroundVisibleChanged();
    void gridLinesVisibilityChanged();
    void defaultRowHeightChanged();
    void headerTextChanged();
    void stickyParentEnabledChanged();
    void headerlessTopInsetChanged();
    void placeholderTextChanged();
    /**
     * @brief Convenience signal mirroring QAbstractItemView::pressed().
     * zh_CN: 与 QAbstractItemView::pressed() 同步发出的便捷信号。
     */
    void itemPressed(const QModelIndex& index);
    /**
     * @brief Convenience signal mirroring QAbstractItemView::clicked().
     * zh_CN: 与 QAbstractItemView::clicked() 同步发出的便捷信号。
     */
    void itemClicked(const QModelIndex& index);
    void canReorderItemsChanged();
    void scrollChainingEnabledChanged();
    void overscrollEnabledChanged();
    void itemReordered(const QModelIndex& srcParent, int srcRow, const QModelIndex& dstParent, int dstRow);
    void indicatorMotionProgressChanged();
    void indicatorMotionDirectionChanged();
    void indicatorHierarchyTransitionChanged();
    void indicatorMotionAnimationEnabledChanged();
    void selectionIndicatorStyleChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void changeEvent(QEvent* event) override;

    void enterEvent(FluentEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override;
    void selectionChanged(const QItemSelection& selected, const QItemSelection& deselected) override;
    int verticalOffset() const override;
    void drawRow(QPainter* painter, const QStyleOptionViewItem& options, const QModelIndex& index) const override;
    void drawBranches(QPainter* painter, const QRect& rect, const QModelIndex& index) const override;

    void onThemeUpdated() override;

private:
    void applyThemeStyle(bool refreshFonts = true);
    void syncFluentScrollBar();
    void syncFluentHScrollBar();
    void layoutHeader();
    void setViewportHovered(bool hovered);
    void updateViewportMargins();
    class StickyParentButton;
    void updateStickyParent();

    void connectIndicatorMotionModel(QAbstractItemModel* model);
    void disconnectIndicatorMotionModel();
    void clearIndicatorMotionState();
    void updateIndicatorMotionForIndex(const QModelIndex& current, const QModelIndex& previous);
    void startIndicatorMotionAnimation(bool animated);
    bool isIndicatorEndpointUsable(const QModelIndex& index) const;
    int indicatorHierarchyDepth(const QModelIndex& index) const;
    IndicatorVerticalDirection classifyIndicatorVerticalDirection(const QModelIndex& previous,
        const QModelIndex& current) const;
    IndicatorHierarchyTransition classifyIndicatorHierarchyTransition(const QModelIndex& previous,
        const QModelIndex& current) const;
    void setIndicatorMotionProgress(qreal progress);
    void setIndicatorMotionDirection(IndicatorVerticalDirection direction);
    void setIndicatorHierarchyTransition(IndicatorHierarchyTransition transition);

    // --- Selected indicator pill geometry / painting ---
    QRectF selectedIndicatorBaseRect(const QModelIndex& index) const;
    QRectF currentSelectedIndicatorRect() const;
    void paintSelectedIndicator(QPainter& painter) const;
    // Recompose full viewport when background is hidden so translucent parent surfaces don't retain trails;
    // otherwise repaint only the motion band.
    QRect indicatorMotionDirtyRect() const;
    void syncCheckStatesWithSelection(const QItemSelection& selected, const QItemSelection& deselected);
    bool shouldSyncCheckStateWithSelection(const QModelIndex& index) const;
    void applyCheckStateToSubtree(const QModelIndex& index, Qt::CheckState state);
    void updateAncestorCheckStates(const QModelIndex& index);
    Qt::CheckState aggregateChildCheckState(const QModelIndex& parent) const;
    void setCheckStateAndSelection(const QModelIndex& index, Qt::CheckState state);
    struct RowMotion;
    RowMotion rowMotion() const;
    void clearExpandRevealState();
    void completeActiveExpandReveal();
    qreal computeSubtreeHeight(const QModelIndex& parent) const;
    void startExpandReveal(const QModelIndex& parent);
    void startCollapseReveal(const QModelIndex& parent);
    void finalizeDeferredCollapse();

    // Drag helpers — file-manager style
    void computeDropTarget(const QPoint& pos);
    bool isDescendantOf(const QModelIndex& candidate, const QModelIndex& ancestor) const;
    QPixmap renderRowPixmap(const QModelIndex& index) const;

    SelectionMode m_selectionMode = SelectionMode::Single;
    Typography::FontRole m_fontRole = Typography::FontRole::Body;

    // --- Container visuals ---
    bool m_borderVisible = true;
    bool m_backgroundVisible = true;
    GridLinesVisibility m_gridLinesVisibility = GridLinesVisibility::None;
    int m_defaultRowHeight;
    class RowStyle;
    struct PaintContext;
    PaintContext* m_paintContext = nullptr;
    QString m_headerText;
    int m_headerlessTopInset = 2;
    QString m_placeholderText;
    QLabel* m_headerLabel = nullptr;
    StickyParentButton* m_stickyButton = nullptr;
    bool m_copyMenuEnabled = false;
    bool m_stickyParentEnabled = false;

    ::fluent::scrolling::ScrollBar* m_vScrollBar = nullptr;
    ::fluent::scrolling::ScrollBar* m_hScrollBar = nullptr;
    ::fluent::scrolling::OverscrollController* m_overscroll = nullptr;
    bool m_horizontalFluentScrollBarEnabled = true;
    bool m_viewportHovered = false;

    // --- Selected indicator motion ---
    QMetaObject::Connection m_indicatorModelAboutToResetConnection;
    QMetaObject::Connection m_indicatorModelResetConnection;
    QMetaObject::Connection m_indicatorRowsAboutToBeRemovedConnection;
    QPersistentModelIndex m_previousIndicatorIndex;
    QPersistentModelIndex m_currentIndicatorIndex;
    QPersistentModelIndex m_activeIndicatorIndex;
    QVariantAnimation* m_indicatorMotionAnim = nullptr;
    qreal m_indicatorMotionProgress = 1.0;
    IndicatorVerticalDirection m_indicatorMotionDirection = IndicatorVerticalDirection::None;
    IndicatorHierarchyTransition m_indicatorHierarchyTransition = IndicatorHierarchyTransition::None;
    bool m_indicatorMotionAnimationEnabled = true;
    bool m_syncingCheckStateWithSelection = false;

    // --- Selected indicator pill rendering ---
    bool m_selectionIndicatorVisible = false;
    SelectionIndicatorStyle m_selectionIndicatorStyle;

    // --- Drag reorder (file-manager style) ---
    enum class DropMode { None, Between, OnItem };
    bool m_canReorderItems = false;
    bool m_isDragging = false;
    QPersistentModelIndex m_dragSourceIndex;
    QPoint m_dragStartPos;
    QPoint m_dragCurrentPos;
    QPixmap m_dragPixmap;
    DropMode m_dropMode = DropMode::None;
    QPersistentModelIndex m_dropTargetParent; // parent for Between, unused for OnItem
    int m_dropTargetRow = -1;                 // row index for Between, -1 for OnItem
    QPersistentModelIndex m_dropOnIndex;      // target item for OnItem (re-parent)

    // --- Expand animation ---
    QVariantAnimation* m_expandRevealAnim = nullptr;
    QPersistentModelIndex m_animParent;
    bool m_animEnabled = true;
    bool m_animExpanding = true;            // true=expand, false=collapse
    qreal m_animSubtreeHeight = 0.0;        // pixel height of the animating subtree
    bool m_pendingCollapseFinalize = false; // deferred collapse: actually collapse on finish

public:
    /**
     * @brief Returns chevron rotation progress for delegate painting (0 = collapsed, 1 = expanded).
     * zh_CN: 返回供代理绘制的展开箭头旋转进度（0 为收起，1 为展开）。
     */
    qreal chevronRotation(const QModelIndex& index) const;
};

} // namespace fluent::collections

#endif // TREEVIEW_H
