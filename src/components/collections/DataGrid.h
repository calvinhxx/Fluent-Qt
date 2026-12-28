#ifndef FLUENTQT_COMPONENTS_COLLECTIONS_DATAGRID_H
#define FLUENTQT_COMPONENTS_COLLECTIONS_DATAGRID_H

#include "../../compatibility/LibraryExport.h"
#include <QMetaObject>
#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QPersistentModelIndex>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QTableView>
#include <QVector>

#include "SelectionMode.h"
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

class QAbstractButton;
class QAbstractItemModel;
class QEvent;
class QFocusEvent;
class QItemSelectionModel;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;
class QShowEvent;
class QWheelEvent;
class QVariantAnimation;

namespace fluent::scrolling {
class ScrollBar;
}

namespace fluent::collections {

namespace detail {
class DataGridCellDelegate;
class DataGridPinnedView;
} // namespace detail

/**
 * @brief Table view backed by a Qt item model with selection, sorting, optional alternating rows, interior grid lines, checkable cells, and on-demand editing.
 * zh_CN: 基于 Qt 数据模型的表格视图，支持行/单元格选择、排序、可选隔行底色、内部网格线、可勾选单元格与按需编辑。
 */
class FLUENT_QT_EXPORT DataGrid : public QTableView, public FluentElement, public QMLPlus {
    Q_OBJECT
    Q_PROPERTY(SelectionMode selectionMode READ selectionMode WRITE setSelectionMode NOTIFY selectionModeChanged)
    Q_PROPERTY(QString placeholderText READ placeholderText WRITE setPlaceholderText NOTIFY placeholderTextChanged)
    Q_PROPERTY(bool borderVisible READ isBorderVisible WRITE setBorderVisible NOTIFY borderVisibleChanged)
    Q_PROPERTY(bool backgroundVisible
        READ isBackgroundVisible
        WRITE setBackgroundVisible
        NOTIFY backgroundVisibleChanged)
    Q_PROPERTY(GridLinesVisibility gridLinesVisibility
        READ gridLinesVisibility
        WRITE setGridLinesVisibility
        NOTIFY gridLinesVisibilityChanged)
    Q_PROPERTY(QColor headerBackground
        READ headerBackground
        WRITE setHeaderBackground
        RESET resetHeaderBackground
        NOTIFY headerBackgroundChanged)
    Q_PROPERTY(bool scrollChainingEnabled
        READ isScrollChainingEnabled
        WRITE setScrollChainingEnabled
        NOTIFY scrollChainingEnabledChanged)
    Q_PROPERTY(bool animationEnabled READ isAnimationEnabled WRITE setAnimationEnabled NOTIFY animationEnabledChanged)
    /**
     * @brief Enables the built-in copy menu under Qt's default context menu policy. Off by default.
     * zh_CN: 在 Qt 默认上下文菜单策略下启用内置复制菜单，默认关闭。
     */
    Q_PROPERTY(bool copyMenuEnabled READ isCopyMenuEnabled WRITE setCopyMenuEnabled NOTIFY copyMenuEnabledChanged)
    /**
     * @brief Enables Ctrl/Cmd+V rectangular spreadsheet/TSV/CSV paste into editable cells starting at the current cell.
     * zh_CN: 是否允许通过 Ctrl/Cmd+V 从当前单元格起按矩形区域粘贴 TSV/CSV 表格文本。
     */
    Q_PROPERTY(bool clipboardPasteEnabled
        READ isClipboardPasteEnabled
        WRITE setClipboardPasteEnabled
        NOTIFY clipboardPasteEnabledChanged)

public:
    using SelectionMode = ::fluent::collections::SelectionMode;

    /**
     * @brief Controls which interior hairline grid dividers DataGrid paints between cells.
     * zh_CN: 控制 DataGrid 在单元格之间绘制哪些细网格分隔线。
     */
    enum class GridLinesVisibility {
        None,
        Horizontal,
        Vertical,
        Both,
    };
    Q_ENUM(GridLinesVisibility)

    using QTableView::edit;
    explicit DataGrid(QWidget* parent = nullptr);
    ~DataGrid() override;

    /**
     * @brief Sets the table item model (still managed by the caller) and refreshes table state.
     * zh_CN: 设置数据模型（仍由应用管理，不会随视图销毁）并刷新表格状态。
     */
    void setModel(QAbstractItemModel* model) override;

    /**
     * @brief Sets the selection model (still managed by the caller).
     * zh_CN: 设置选择模型（仍由应用管理，不会随视图销毁）。
     */
    void setSelectionModel(QItemSelectionModel* selectionModel) override;

    SelectionMode selectionMode() const { return m_selectionMode; }
    void setSelectionMode(SelectionMode mode);

    QString placeholderText() const { return m_placeholderText; }
    void setPlaceholderText(const QString& text);
    bool isShowingPlaceholder() const;

    bool isBorderVisible() const { return m_borderVisible; }
    void setBorderVisible(bool visible);

    bool isBackgroundVisible() const { return m_backgroundVisible; }
    void setBackgroundVisible(bool visible);

    /**
     * @brief Returns which interior hairline grid dividers DataGrid paints between cells.
     * zh_CN: 返回 DataGrid 在单元格之间绘制的细网格分隔线模式。
     */
    GridLinesVisibility gridLinesVisibility() const { return m_gridLinesVisibility; }
    /**
     * @brief Sets interior dividers for default and custom delegates in both scrolling and pinned columns.
     * zh_CN: 设置滚动列和固定列的内部分隔线，默认委托和自定义委托均生效。
     */
    void setGridLinesVisibility(GridLinesVisibility visibility);

    /** @brief Header color override. An invalid color follows the theme's layer surface.
     * zh_CN: 表头底色覆盖值。无效颜色表示跟随主题的层背景色。
     */
    QColor headerBackground() const { return m_headerBackground; }
    /** @brief Sets the solid background of row, column and pinned headers. Alpha is ignored.
     * zh_CN: 设置行、列和固定列表头的实色背景；忽略透明度。
     */
    void setHeaderBackground(const QColor& color);
    /** @brief Restores the theme header background. zh_CN: 恢复跟随主题的表头底色。 */
    void resetHeaderBackground() { setHeaderBackground(QColor()); }

    bool isScrollChainingEnabled() const { return m_scrollChainingEnabled; }
    void setScrollChainingEnabled(bool enabled);

    bool isAnimationEnabled() const { return m_animationEnabled; }
    void setAnimationEnabled(bool enabled);

    /**
     * @brief Pins or unpins a logical column at the leading edge of the table.
     * zh_CN: 将指定逻辑列固定到表格起始侧或取消固定。
     */
    void setColumnPinned(int column, bool pinned);
    bool isColumnPinned(int column) const;
    QList<int> pinnedColumns() const;

    /**
     * @brief Shows or hides a logical column and emits columnLayoutChanged() when visibility changes.
     * zh_CN: 设置逻辑列是否可见，仅在可见性实际变化时发出 columnLayoutChanged()。
     */
    void setColumnVisible(int column, bool visible);
    bool isColumnVisible(int column) const;

    /**
     * @brief Sets the minimum width (in px) for a logical column; pass <= 0 to clear the explicit minimum.
     * zh_CN: 设置逻辑列的最小宽度（像素）；传入 <= 0 时清除最小宽度限制。
     */
    void setColumnMinimumWidth(int column, int width);
    int columnMinimumWidth(int column) const;
    /**
     * @brief Sets the maximum width (in px) for a logical column; pass <= 0 to clear the explicit maximum.
     * zh_CN: 设置逻辑列的最大宽度（像素）；传入 <= 0 时清除最大宽度限制。
     */
    void setColumnMaximumWidth(int column, int width);
    int columnMaximumWidth(int column) const;
    /**
     * @brief Atomically sets both minimum and maximum width constraints for a logical column.
     * zh_CN: 同时设置逻辑列的最小和最大宽度约束。
     */
    void setColumnWidthBounds(int column, int minimumWidth, int maximumWidth);
    /**
     * @brief Clears explicit width bounds for @p column, or all columns when @p column < 0.
     * zh_CN: 清除指定列的宽度约束；当 @p column < 0 时清除全部列的宽度约束。
     */
    void clearColumnWidthBounds(int column = -1);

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

    bool isClipboardPasteEnabled() const { return m_clipboardPasteEnabled; }
    void setClipboardPasteEnabled(bool enabled);
    /**
     * @brief Pastes TSV/CSV text from the system clipboard starting at the current cell; returns count of updated cells.
     * zh_CN: 从系统剪贴板读取 TSV/CSV 文本并从当前单元格开始填充，返回成功写入的单元格数量。
     */
    Q_INVOKABLE int pasteFromClipboard();
    /**
     * @brief Pastes TSV/CSV at @p anchor or the current cell in displayed row and column order, skipping hidden sections. Returns the number of updated cells.
     * zh_CN: 从 @p anchor 或当前单元格按显示顺序粘贴 TSV/CSV，跳过隐藏的行和列，返回成功写入的单元格数。
     */
    Q_INVOKABLE int pasteText(const QString& text, const QModelIndex& anchor = QModelIndex());

    /**
     * @brief Serializes column order, widths, visibility, pinned flags, and sort indicator.
     * zh_CN: 序列化列顺序、列宽、可见性、固定状态及排序指示器。
     */
    QByteArray saveColumnState() const;
    /**
     * @brief Restores a previously saved column layout for the same model schema; ignores invalid data.
     * zh_CN: 为相同表结构的模型恢复列布局；无效数据会被忽略并返回 false。
     */
    bool restoreColumnState(const QByteArray& state);

    void scrollTo(const QModelIndex& index, ScrollHint hint = EnsureVisible) override;
    QRect visualRect(const QModelIndex& index) const override;
    QModelIndex indexAt(const QPoint& point) const override;
    void setRootIndex(const QModelIndex& index) override;
    void setItemDelegate(QAbstractItemDelegate* delegate);

    /**
     * @brief Returns the Fluent vertical overlay scrollbar.
     * zh_CN: 返回 Fluent 垂直覆盖式滚动条。
     */
    fluent::scrolling::ScrollBar* verticalFluentScrollBar() const { return m_verticalFluentScrollBar; }

    /**
     * @brief Returns the Fluent horizontal overlay scrollbar.
     * zh_CN: 返回 Fluent 水平覆盖式滚动条。
     */
    fluent::scrolling::ScrollBar* horizontalFluentScrollBar() const { return m_horizontalFluentScrollBar; }

    void onThemeUpdated() override;

signals:
    void selectionModeChanged();
    void placeholderTextChanged();
    void borderVisibleChanged();
    void backgroundVisibleChanged();
    void gridLinesVisibilityChanged();
    void headerBackgroundChanged();
    void scrollChainingEnabledChanged();
    void animationEnabledChanged();
    void columnLayoutChanged();
    void columnWidthBoundsChanged(int column);
    void copyMenuEnabledChanged(bool enabled);
    /**
     * @brief Reports the result of a copy request. Web clipboard writes may complete asynchronously.
     * zh_CN: 报告复制请求是否成功。浏览器剪贴板写入可能异步完成。
     */
    void copyCompleted(bool success);
    void clipboardPasteEnabledChanged(bool enabled);
    /**
     * @brief Requests enough rows to finish a paste, including into a zero-row model. The caller may append them synchronously.
     * zh_CN: 粘贴所需行数不足时发出，零行模型也会收到此信号。调用方可同步追加所需行。
     */
    void pasteRowsAppendRequested(int requiredRows, int currentRowCount);
    /**
     * @brief Emitted after pasteText() or pasteFromClipboard() finishes with applied, skipped (unavailable or read-only), and rejected counts.
     * zh_CN: 批量粘贴完成后发出，报告成功写入、不可用或只读而跳过，以及写入被拒绝的单元格数量。
     */
    void pasteCompleted(int appliedCells, int skippedCells, int rejectedCells);
    void modelChanged(QAbstractItemModel* model);
    /**
     * @brief Starts a nonempty paste before rows are requested or cells are written.
     * Use pasteCompleted() to finish a single undo step. Nested pastes are ignored while writing.
     * zh_CN: 非空粘贴开始时，在请求追加行及写入单元格前发出。可配合 pasteCompleted() 合并为一步撤销。
     * 写入期间忽略嵌套粘贴。
     */
    void pasteStarted();

protected:
    bool event(QEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;
    void selectionChanged(const QItemSelection& selected, const QItemSelection& deselected) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    bool edit(const QModelIndex& index, EditTrigger trigger, QEvent* event) override;

private:
    friend class detail::DataGridCellDelegate;
    friend class detail::DataGridPinnedView;

    void applyThemePalette();
    void updateHeaderSurfaces();
    QColor effectiveHeaderBackground() const;
    void connectModelSignals(QAbstractItemModel* model);
    void refreshModelPresentation();
    void syncFluentScrollBars();
    void updateSurfaceMask();
    void setHoveredRow(int row);
    void updateFocusPresentation();
    void updateAutomaticAccessibleDescription();
    void syncPinnedColumns();
    void ensurePinnedView();
    int clampedColumnWidth(int column, int width) const;
    void applyColumnWidthBounds(int column);
    qreal selectionOpacity(const QModelIndex& index, bool selected) const;

    SelectionMode m_selectionMode = SelectionMode::Single;
    GridLinesVisibility m_gridLinesVisibility = GridLinesVisibility::None;
    QString m_placeholderText;
    QColor m_headerBackground;
    QPointer<QAbstractButton> m_headerCorner;
    QString m_automaticAccessibleDescription;
    bool m_borderVisible = true;
    bool m_backgroundVisible = true;
    bool m_scrollChainingEnabled = false;
    int m_hoveredRow = -1;
    int m_previousHoveredRow = -1;
    qreal m_hoverProgress = 1.0;
    qreal m_previousHoverOpacity = 1.0;
    bool m_animationEnabled = true;
    bool m_keyboardFocusVisible = false;
    bool m_pasting = false;
    QVariantAnimation* m_hoverAnimation = nullptr;
    QVariantAnimation* m_selectionAnimation = nullptr;
    qreal m_selectionProgress = 1.0;
    QHash<QPersistentModelIndex, QPair<qreal, qreal>> m_selectionTransitions;
    QSet<int> m_pinnedColumns;
    QHash<int, int> m_columnWidths;
    QHash<int, int> m_columnWidthsBeforeChange;
    QHash<int, int> m_columnMinWidths;
    QHash<int, int> m_columnMaxWidths;
    QHash<int, int> m_columnMinWidthsBeforeChange;
    QHash<int, int> m_columnMaxWidthsBeforeChange;
    bool m_changingColumns = false;
    bool m_clampingColumnWidth = false;
    bool m_copyMenuEnabled = false;
    bool m_clipboardPasteEnabled = false;
    QTableView* m_pinnedView = nullptr;
    QAbstractItemDelegate* m_pinnedDefaultDelegate = nullptr;
    bool m_syncingColumns = false;
    bool m_pinnedStructureDirty = true;
    int m_pinnedWidth = 0;
    int m_pinnedHiddenCount = -1;
    QVector<QMetaObject::Connection> m_modelConnections;
    QWidget* m_borderOverlay = nullptr;
    fluent::scrolling::ScrollBar* m_verticalFluentScrollBar = nullptr;
    fluent::scrolling::ScrollBar* m_horizontalFluentScrollBar = nullptr;
};

} // namespace fluent::collections

#endif // FLUENTQT_COMPONENTS_COLLECTIONS_DATAGRID_H
