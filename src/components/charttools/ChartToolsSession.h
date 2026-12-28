#pragma once

#include "../../compatibility/LibraryExport.h"
#include "../charts/ChartView.h"
#include <QAbstractItemView>
#include <memory>

namespace fluent::charttools {

/**
 * @brief Optional tools for existing line, area and scatter views. Use on the GUI thread.
 * Views, models and grid selections remain caller-owned. Deactivation drops all attachments.
 * zh_CN: 为现有折线图、面积图和散点图增加可选交互。在 GUI 线程使用，视图、模型与选择仍由调用方持有，停用即解除所有关联。
 */
class FLUENT_QT_CHART_TOOLS_EXPORT ChartToolsSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
public:
    explicit ChartToolsSession(QObject* parent = nullptr);
    ~ChartToolsSession() override;
    static QString pluginId();
    bool isActive() const;
    /** @brief Activate the in-process extension. zh_CN: 激活进程内扩展。 */
    bool activate();
    /** @brief Disconnect links and remove overlays. zh_CN: 断开联动并移除叠加层。 */
    bool deactivate();
    /**
     * @brief Share X zoom, reset and cursor across a group. The first chart supplies the initial range.
     * zh_CN: 在一组图表间同步 X 轴缩放、复位和游标，初始范围取自首图。
     */
    bool linkXAxis(const QList<charts::ChartView*>& charts);
    /** @brief Remove one chart from its X group, preserving its current range. zh_CN: 解除单个图表的 X 轴联动，保留当前范围。 */
    bool unlinkXAxis(charts::ChartView* chart);
    /**
     * @brief Link to a DataGrid or Qt item view. Use a unique ID column or -1 for a shared model and its proxies.
     * zh_CN: 与 DataGrid 或 Qt 项视图双向联动。指定唯一标识列，或用 -1 联动同源模型及其代理。
     */
    bool linkSelection(charts::ChartView* chart,
        QAbstractItemView* grid,
        int idColumn = -1,
        int idRole = Qt::DisplayRole,
        int series = 0);
    /** @brief Disconnect one grid without changing the current selection. zh_CN: 解除单个表格联动，保留选中状态。 */
    bool unlinkSelection(QAbstractItemView* grid);
    /** @brief Enable Shift + drag on the horizontal axis. Escape cancels a drag. zh_CN: 按住 Shift 拖动框选 X 区间，Esc 取消拖动。 */
    bool enableBrush(charts::ChartView* chart, bool enabled = true);
    /** @brief Apply a finite interval from keyboard controls or code. zh_CN: 通过键盘控件或代码应用有限的框选范围。 */
    bool brushX(charts::ChartView* chart, double minimum, double maximum);
    /**
     * @brief Color scatter points by Y. Setting the default (-1) preserves per-series overrides.
     * High contrast keeps the system palette. Call clearVisualMap(chart) first to replace all mappings.
     * zh_CN: 按 Y 值给散点着色。更新默认色阶（-1）时保留单序列设置。高对比度使用系统配色。若需全部替换，请先调用 clearVisualMap(chart)。
     */
    bool setVisualMap(charts::ChartView* chart,
        double minimum,
        double maximum,
        const QColor& low,
        const QColor& high,
        int series = -1);
    /** @brief Clear a series color override or all mappings with -1. zh_CN: 清除指定序列的颜色映射，-1 清除全部。 */
    void clearVisualMap(charts::ChartView* chart, int series = -1);
    /** @brief Add a horizontal reference line. zh_CN: 添加水平参考线。 */
    bool addThreshold(charts::ChartView* chart, double y, const QString& label);
    /** @brief Fit a line to visible projected points. zh_CN: 对当前可见的投影采样点做最小二乘直线拟合。 */
    bool addTrendLine(charts::ChartView* chart, int series = 0);
    /** @brief Label a point in data coordinates. zh_CN: 在数据坐标处添加标注。 */
    bool addAnnotation(charts::ChartView* chart, const QPointF& point, const QString& text);
    /** @brief Clear visual mappings and marks while keeping interaction links. zh_CN: 清除颜色映射与标记，保留交互联动。 */
    void clearMarks(charts::ChartView* chart);

    /** @brief Save or replace an in-memory bookmark for this view and activation. Assign series IDs and give any selected point a data ID.
     * zh_CN: 为当前视图和激活周期保存或替换内存书签。需要序列 ID 和已选点的数据 ID。 */
    bool saveBookmark(charts::ChartView* chart, const QString& name, const QString& note = QString());
    /** @brief Restore the X range, selection and marks. Missing series or point IDs fail without replacing caller-owned data.
     * zh_CN: 恢复 X 范围、选中点与标记。序列或数据 ID 缺失时失败，不替换调用方的数据。 */
    bool restoreBookmark(charts::ChartView* chart, const QString& name);
    /** @brief Return bookmark names in lexical order. zh_CN: 按名称顺序返回当前视图的书签。 */
    QStringList bookmarkNames(charts::ChartView* chart) const;
    /** @brief Read the caller's note. zh_CN: 读取书签备注。 */
    QString bookmarkNote(charts::ChartView* chart, const QString& name) const;
    /** @brief Series IDs saved in display order. Applications can reattach missing series before restoring.
     * zh_CN: 按显示顺序返回保存的序列 ID，应用可在恢复前重新挂接缺失的序列。 */
    QStringList bookmarkSeriesIds(charts::ChartView* chart, const QString& name) const;
    /** @brief Forget a bookmark without changing the view. zh_CN: 删除书签，不改变当前视图。 */
    bool removeBookmark(charts::ChartView* chart, const QString& name);

signals:
    void activeChanged(bool active);
    void rangeBrushed(charts::ChartView* chart, double minimum, double maximum);

private:
    struct Private;
    std::shared_ptr<Private> d;
};

} // namespace fluent::charttools
