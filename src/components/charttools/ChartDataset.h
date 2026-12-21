#pragma once

#include "../../compatibility/LibraryExport.h"
#include "../charts/ChartModel.h"

namespace fluent::charttools {

/**
 * @brief Column mapping for a flat Qt model. Use -1 to omit IDs or labels.
 * zh_CN: 平面 Qt 模型的字段映射。ID 和标签列可用 -1 省略。
 */
struct ChartEncode {
    int xColumn = 0;
    int yColumn = 1;
    int idColumn = -1;
    int labelColumn = -1;
    int role = Qt::DisplayRole;
};

/**
 * @brief A detached series. Each transform returns a value without editing the source or the chart.
 * zh_CN: 与输入分离的序列。每次变换都返回新值，不改动源模型或图表。
 */
class FLUENT_QT_CHART_TOOLS_EXPORT ChartDataset {
public:
    enum Reduction { Mean, Sum, Minimum, Maximum, Count };

    /**
     * @brief Read numeric or QDateTime X and numeric Y on the model thread. NaN Y marks gaps. IDs must be unique and nonempty.
     * zh_CN: 在模型线程读取数值或 QDateTime 横坐标和数值纵坐标。NaN 表示断点，指定的 ID 必须唯一且非空。
     */
    static ChartDataset fromModel(const QAbstractItemModel* source, const ChartEncode& columns);
    bool isValid() const { return m_error.isEmpty(); }
    QString errorString() const { return m_error; }
    int size() const { return int(m_points.size()); }
    /** @brief Keep gaps and points in an inclusive Y interval. zh_CN: 保留断点和 Y 值位于闭区间内的数据。 */
    ChartDataset filterY(double minimum, double maximum) const;
    /** @brief Stable ascending X sort. zh_CN: 对 X 稳定升序排序。 */
    ChartDataset sortByX() const;
    /**
     * @brief Reduce finite values in zero-aligned X bins. Keep all-gap bins as gaps and discard IDs and labels.
     * zh_CN: 按以零为基准的等宽 X 区间聚合有限值。全为断点的区间保留断点，聚合后不沿用标识和标签。
     */
    ChartDataset aggregateX(double width, Reduction reduction) const;
    /**
     * @brief Sample each run with LTTB. Reject limits that cannot retain gaps and both endpoints of each run.
     * zh_CN: 逐段用最大三角形三桶算法降采样。若上限不足以保留断点和各段端点则报错。
     */
    ChartDataset downsample(int limit) const;
    /**
     * @brief Build an indexed snapshot on a worker thread for later publication with replaceIfCurrent().
     * zh_CN: 可在工作线程构建带索引的快照，随后用 replaceIfCurrent() 发布。
     */
    charts::ChartData toChartData(charts::ChartData::Order order = charts::ChartData::InputOrder) const;
    /**
     * @brief Publish on the destination's thread only if its revision still matches.
     * zh_CN: 在目标模型线程发布，仅在版本仍匹配时生效。
     */
    charts::ChartValidationResult publish(charts::ChartModel* target,
        quint64 expectedRevision,
        charts::ChartData::Order order = charts::ChartData::InputOrder) const;

private:
    static ChartDataset invalid(const QString& message);
    ChartDataset reservedRows(int count) const;
    void appendRow(const ChartDataset& source, int row);
    void sampleRun(ChartDataset& out, int first, int length, int budget) const;
    QVector<QPointF> m_points;
    QStringList m_ids;
    QStringList m_labels;
    QString m_error;
    bool m_sorted = true;
};

} // namespace fluent::charttools
