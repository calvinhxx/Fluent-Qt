#ifndef FLUENTQT_CHARTMODEL_H
#define FLUENTQT_CHARTMODEL_H

#include "../../compatibility/LibraryExport.h"
#include "ChartValidation.h"
#include <QAbstractTableModel>
#include <QPointF>
#include <QSharedDataPointer>
#include <QStringList>
#include <QVector>

namespace fluent::charts {

class ChartDataPrivate;

/**
 * @brief Implicitly shared XY data snapshot that can be built off the GUI thread.
 * X is finite and nondecreasing by default. InputOrder preserves arbitrary finite X. NaN Y marks a gap.
 * zh_CN: 可在工作线程构建的共享 XY 数据快照。默认要求 X 有限非递减，InputOrder 保留任意有限 X 的输入顺序。Y 为 NaN 表示断点。
 */
class FLUENT_QT_EXPORT ChartData {
public:
    enum Order { SortedX, InputOrder };
    ChartData();
    ChartData(const ChartData& other);
    ChartData& operator=(const ChartData& other);
    ~ChartData();

    /**
     * @brief Build a snapshot in the specified order. IDs must be absent or unique and nonempty for every point.
     * zh_CN: 按指定顺序构建快照。可省略 ID，也可为每个点提供唯一的非空 ID。
     */
    static ChartData fromSamples(const QVector<QPointF>& points,
        Order order,
        const QStringList& dataIds = {},
        const QStringList& labels = {});
    /** @brief Carry an import error in a snapshot that cannot be published. zh_CN: 用不可发布的快照传递导入错误。 */
    static ChartData invalid(const QString& error);
    Order order() const;
    QString dataId(int row) const;
    int rowForId(const QString& dataId) const;
    static ChartData fromPoints(const QVector<QPointF>& points, const QStringList& labels = QStringList());
    /** @brief Publishing model's revision, or zero before publication. zh_CN: 模型发布时的版本号，发布前为零。 */
    quint64 revision() const { return m_revision; }
    bool isValid() const;
    QString errorString() const;
    int size() const;
    QPointF pointAt(int row) const;
    QString labelAt(int row) const;
    double minimumX() const;
    double maximumX() const;
    double minimumY() const;
    double maximumY() const;
    /** @brief First X at least x, or -1 for InputOrder. zh_CN: 首个 X 不小于 x 的位置，输入顺序模式返回 -1。 */
    int lowerBound(double x) const;
    /** @brief First X greater than x, or -1 for InputOrder. zh_CN: 首个 X 大于 x 的位置，输入顺序模式返回 -1。 */
    int upperBound(double x) const;

    /**
     * @brief Samples up to budget row indices in [first, last), keeping endpoints and extrema.
     * Returns empty for budgets under 16; -1 marks a gap.
     * zh_CN: 在区间 [first, last) 内按上限 budget 采样行号，保留端点与极值（-1 表示断点，budget 小于 16 时返回空）。
     */
    QVector<int> sampledRows(int first, int last, int budget) const;
    /** @brief Mean of finite Y values in [first, last). zh_CN: 区间 [first, last) 内有限 Y 值的均值。 */
    double mean(int first, int last) const;
    /**
     * @brief Share of positive Y values in [first, last) relative to the full series, in [0, 1].
     * zh_CN: 区间 [first, last) 内正值占全序列正值总量的比例，范围 [0, 1]。
     */
    double positiveFraction(int first, int last) const;

private:
    friend class ChartModel;
    friend struct ChartRows;
    QSharedDataPointer<ChartDataPrivate> d;
    quint64 m_revision = 0;
};

/**
 * @brief Indexed XY table model with range queries and batched appends.
 * Column 0 holds X, column 1 holds Y, and vertical headers hold labels; build ChartData off-thread and call setDataSnapshot() on the model's thread.
 * zh_CN: 支持索引查询和批量追加的 XY 表格模型。
 * 第 0 列为 X、第 1 列为 Y、垂直表头为点标签；大数据量可在工作线程构建 ChartData，再回模型线程调用 setDataSnapshot()。
 */
class FLUENT_QT_EXPORT ChartModel : public QAbstractTableModel {
    Q_OBJECT
    Q_PROPERTY(quint64 revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    /**
     * @brief Maximum number of points retained in the model; 0 means unbounded.
     * zh_CN: 模型保留的最大点数；0 表示不限制历史长度。
     */
    Q_PROPERTY(int maximumPoints READ maximumPoints WRITE setMaximumPoints NOTIFY maximumPointsChanged)
public:
    explicit ChartModel(QObject* parent = nullptr);
    ~ChartModel() override;
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    QString name() const;
    void setName(const QString& name);
    /**
     * @brief Returns the sliding-window capacity in points, or 0 when unbounded.
     * zh_CN: 返回滑动窗口点数上限；0 表示不限制。
     */
    int maximumPoints() const;
    /**
     * @brief Sets the sliding-window capacity; values <= 0 disable trimming and excess leading points are dropped immediately.
     * zh_CN: 设置滑动窗口点数上限；<= 0 表示不限制，收窄上限时会立即移除最早的多余数据点。
     */
    void setMaximumPoints(int maximumPoints);
    /** @brief Replaces the model with a pre-indexed snapshot without rescanning. zh_CN: 发布已索引的数据快照，无需重新扫描。 */
    bool setDataSnapshot(const ChartData& snapshot);
    ChartData dataSnapshot() const;
    /** @brief Current data revision, local to this model. zh_CN: 当前模型的数据版本号。 */
    quint64 revision() const { return m_data.revision(); }
    /**
     * @brief Publish only if the model still has the revision captured before starting the work.
     * zh_CN: 仅当模型仍处于任务启动前记录的版本时才发布快照。
     */
    ChartValidationResult replaceIfCurrent(const ChartData& snapshot, quint64 expectedRevision);
    /**
     * @brief Synchronous helper for small datasets; build a ChartData snapshot off-thread for large ones.
     * zh_CN: 适用于小数据量的同步便捷方法；大数据量请先在后台构建 ChartData 快照。
     */
    bool setPoints(const QVector<QPointF>& points, const QStringList& labels = QStringList());
    /** @brief Replace samples with explicit order and optional IDs. zh_CN: 指定顺序并替换采样点，可附带稳定 ID。 */
    bool setSamples(const QVector<QPointF>& points,
        ChartData::Order order,
        const QStringList& dataIds = {},
        const QStringList& labels = {});
    /** @brief Append in the current order and ID mode. zh_CN: 按当前顺序和 ID 模式批量追加数据。 */
    bool appendSamples(const QVector<QPointF>& points, const QStringList& dataIds, const QStringList& labels = {});
    ChartData::Order order() const { return m_data.order(); }
    QString dataId(int row) const { return m_data.dataId(row); }
    int rowForId(const QString& dataId) const { return m_data.rowForId(dataId); }
    /**
     * @brief Appends anonymous points in the current order, evicting oldest rows first when maximumPoints() > 0.
     * Avoid holding old ChartData snapshots while streaming so storage updates in place.
     * zh_CN: 按当前顺序批量追加无 ID 的数据点（开启 maximumPoints() 时先淘汰最早的数据点），流式场景避免长期保留旧快照。
     */
    bool appendPoints(const QVector<QPointF>& points, const QStringList& labels = QStringList());
    void clear();

    virtual QPointF pointAt(int row) const;
    QString labelAt(int row) const;
    virtual QVector<int> sampledRows(int first, int last, int budget) const;
    int lowerBound(double x) const;
    int upperBound(double x) const;
    double minimumX() const;
    double maximumX() const;
    double minimumY() const;
    double maximumY() const;
    double mean(int first, int last) const;
    double positiveFraction(int first, int last) const;

signals:
    void revisionChanged(quint64 revision);
    void nameChanged(const QString& name);
    void maximumPointsChanged(int maximumPoints);

private:
    friend struct ChartRows;
    void finishPublication();
    ChartData m_data;
    QString m_name;
    int m_maximumPoints = 0;
    bool m_mutating = false;
};

} // namespace fluent::charts

Q_DECLARE_METATYPE(fluent::charts::ChartData)

#endif
