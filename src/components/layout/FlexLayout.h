#ifndef FLEXLAYOUT_H
#define FLEXLAYOUT_H

#include "../../compatibility/LibraryExport.h"
#include <QLayout>
#include <QList>

namespace fluent::layout {

/**
 * @brief Per-item flex sizing, ordering, and cross-axis override options for FlexLayout.
 * zh_CN: FlexLayout 单个子项的弹性系数、基准尺寸、排序优先级与单独交叉轴对齐配置。
 */
struct FlexItemOptions {
    qreal flexGrow = 0.0;
    qreal flexShrink = 1.0;
    int flexBasis = -1;
    int order = 0;
    int alignSelf = -1;

    bool operator==(const FlexItemOptions& other) const noexcept
    {
        return qFuzzyCompare(1.0 + flexGrow, 1.0 + other.flexGrow)
            && qFuzzyCompare(1.0 + flexShrink, 1.0 + other.flexShrink) && flexBasis == other.flexBasis
            && order == other.order && alignSelf == other.alignSelf;
    }
    bool operator!=(const FlexItemOptions& other) const noexcept { return !(*this == other); }
};

/**
 * @brief CSS Flexbox-inspired layout manager arranging child widgets across main and cross axes with optional wrapping.
 * zh_CN: 受 CSS Flexbox 启发的布局管理器，沿主轴与交叉轴排布子控件并支持自动换行与弹性伸缩。
 */
class FLUENT_QT_EXPORT FlexLayout : public QLayout {
    Q_OBJECT

    /**
     * @brief Primary axis and ordering direction along which items are placed.
     * zh_CN: 排布子项的主轴方向与顺序。
     */
    Q_PROPERTY(Direction direction READ direction WRITE setDirection NOTIFY directionChanged)
    /**
     * @brief Line-wrapping mode when items exceed available main-axis space.
     * zh_CN: 主轴空间不足时的换行模式。
     */
    Q_PROPERTY(Wrap wrap READ wrap WRITE setWrap NOTIFY wrapChanged)
    /**
     * @brief Distribution of items and free space along the main axis.
     * zh_CN: 子项与剩余空间沿主轴的对齐分布方式。
     */
    Q_PROPERTY(JustifyContent justifyContent READ justifyContent WRITE setJustifyContent NOTIFY justifyContentChanged)
    /**
     * @brief Alignment of items along the cross axis within each flex line.
     * zh_CN: 单行内子项沿交叉轴的对齐方式。
     */
    Q_PROPERTY(AlignItems alignItems READ alignItems WRITE setAlignItems NOTIFY alignItemsChanged)
    /**
     * @brief Distribution of wrapped lines along the cross axis when extra space is available.
     * zh_CN: 多行布局时各行沿交叉轴的分布方式。
     */
    Q_PROPERTY(AlignContent alignContent READ alignContent WRITE setAlignContent NOTIFY alignContentChanged)
    /**
     * @brief Vertical gap in logical pixels between consecutive rows.
     * zh_CN: 相邻行之间的垂直间距（逻辑像素）。
     */
    Q_PROPERTY(int rowGap READ rowGap WRITE setRowGap NOTIFY rowGapChanged)
    /**
     * @brief Horizontal gap in logical pixels between consecutive columns.
     * zh_CN: 相邻列之间的水平间距（逻辑像素）。
     */
    Q_PROPERTY(int columnGap READ columnGap WRITE setColumnGap NOTIFY columnGapChanged)

public:
    /**
     * @brief Main-axis flow direction. Rows follow the parent widget's reading direction.
     * zh_CN: 主轴流动方向。行按父控件的阅读方向排列。
     */
    enum class Direction { Row = 0, RowReverse = 1, Column = 2, ColumnReverse = 3 };
    Q_ENUM(Direction)

    /**
     * @brief Wrapping behavior across lines.
     * zh_CN: 换行行为模式。
     */
    enum class Wrap { NoWrap = 0, Wrap = 1, WrapReverse = 2 };
    Q_ENUM(Wrap)

    /**
     * @brief Main-axis justification mode.
     * zh_CN: 主轴内容对齐与空白分配模式。
     */
    enum class JustifyContent {
        FlexStart = 0,
        FlexEnd = 1,
        Center = 2,
        SpaceBetween = 3,
        SpaceAround = 4,
        SpaceEvenly = 5
    };
    Q_ENUM(JustifyContent)

    /**
     * @brief Cross-axis item alignment inside one flex line.
     * zh_CN: 行内元素沿交叉轴的对齐方式。
     */
    enum class AlignItems { Stretch = 0, FlexStart = 1, FlexEnd = 2, Center = 3 };
    Q_ENUM(AlignItems)

    /**
     * @brief Multi-line cross-axis distribution mode.
     * zh_CN: 多行内容沿交叉轴的整体分布方式。
     */
    enum class AlignContent { Stretch = 0, FlexStart = 1, FlexEnd = 2, Center = 3, SpaceBetween = 4, SpaceAround = 5 };
    Q_ENUM(AlignContent)

    /**
     * @brief Backwards-compatible alias of FlexItemOptions for C++ callers.
     * zh_CN: 为 C++ 调用方保留的 FlexItemOptions 类型别名。
     */
    using ItemOptions = FlexItemOptions;

    explicit FlexLayout(QWidget* parent = nullptr);
    ~FlexLayout() override;

    Direction direction() const { return m_direction; }
    void setDirection(Direction direction);

    Wrap wrap() const { return m_wrap; }
    void setWrap(Wrap wrap);

    JustifyContent justifyContent() const { return m_justifyContent; }
    void setJustifyContent(JustifyContent justify);

    AlignItems alignItems() const { return m_alignItems; }
    void setAlignItems(AlignItems align);

    AlignContent alignContent() const { return m_alignContent; }
    void setAlignContent(AlignContent align);

    int rowGap() const { return m_rowGap; }
    void setRowGap(int gap);

    int columnGap() const { return m_columnGap; }
    void setColumnGap(int gap);

    /**
     * @brief Sets both rowGap and columnGap uniformly.
     * zh_CN: 同时设置相同的行间距与列间距。
     */
    void setGap(int gap);

    using QLayout::addWidget;

    /**
     * @brief Appends a widget together with per-item flex options.
     * zh_CN: 添加子控件并应用对应的弹性布局参数。
     */
    void addWidget(QWidget* widget, const FlexItemOptions& options);

    /**
     * @brief Updates the flex options for a managed child widget.
     * zh_CN: 更新指定子控件的弹性布局参数。
     */
    void setItemOptions(QWidget* widget, const FlexItemOptions& options);

    /**
     * @brief Returns the flex options associated with @p widget, or defaults if untracked.
     * zh_CN: 返回指定子控件对应的弹性参数；若未配置则返回默认值。
     */
    FlexItemOptions itemOptions(const QWidget* widget) const;

    void setItemOptionsAt(int index, const FlexItemOptions& options);
    FlexItemOptions itemOptionsAt(int index) const;

    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;

    void addItem(QLayoutItem* item) override;
    int count() const override;
    QLayoutItem* itemAt(int index) const override;
    QLayoutItem* takeAt(int index) override;
    Qt::Orientations expandingDirections() const override;
    QSize sizeHint() const override;
    QSize minimumSize() const override;
    void setGeometry(const QRect& rect) override;

signals:
    void directionChanged(Direction direction);
    void wrapChanged(Wrap wrap);
    void justifyContentChanged(JustifyContent justifyContent);
    void alignItemsChanged(AlignItems alignItems);
    void alignContentChanged(AlignContent alignContent);
    void rowGapChanged(int rowGap);
    void columnGapChanged(int columnGap);

private:
    struct Entry {
        QLayoutItem* item = nullptr;
        FlexItemOptions options;
    };

    bool isHorizontal() const noexcept { return m_direction == Direction::Row || m_direction == Direction::RowReverse; }
    bool isMainReversed() const noexcept
    {
        return m_direction == Direction::RowReverse || m_direction == Direction::ColumnReverse;
    }
    int computeLayout(const QRect& rect, bool applyGeometry) const;
    int findIndex(const QWidget* widget) const;

    QList<Entry> m_entries;
    Direction m_direction = Direction::Row;
    Wrap m_wrap = Wrap::NoWrap;
    JustifyContent m_justifyContent = JustifyContent::FlexStart;
    AlignItems m_alignItems = AlignItems::Stretch;
    AlignContent m_alignContent = AlignContent::Stretch;
    int m_rowGap = 8;
    int m_columnGap = 8;
};

} // namespace fluent::layout

Q_DECLARE_METATYPE(fluent::layout::FlexItemOptions)

#endif // FLEXLAYOUT_H
