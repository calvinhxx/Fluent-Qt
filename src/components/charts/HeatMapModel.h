#ifndef FLUENTQT_HEATMAPMODEL_H
#define FLUENTQT_HEATMAPMODEL_H

#include <QAbstractTableModel>
#include <QSharedDataPointer>
#include <QStringList>
#include <QVector>
#include <vector>

namespace fluent::charts {

class HeatMapChartPrivate;
class HeatMapDataPrivate;

/**
 * @brief Implicitly shared 2D matrix snapshot for HeatMapChart that can be built off the GUI thread.
 * Stores values in row-major order; NaN marks an empty/missing cell while infinities are rejected.
 * zh_CN: 可在工作线程构建的共享二维矩阵数据快照。按行优先顺序存储；NaN 表示空单元格，不接受无穷大值。
 */
class HeatMapData {
public:
    HeatMapData();
    HeatMapData(const HeatMapData& other);
    HeatMapData& operator=(const HeatMapData& other);
    ~HeatMapData();

    /**
     * @brief Builds a snapshot from a flat row-major value buffer of size rows * columns.
     * zh_CN: 从大小为 rows * columns 的行优先一维数组构建热力图数据快照。
     */
    static HeatMapData fromValues(int rows,
        int columns,
        const QVector<double>& values,
        const QStringList& rowLabels = QStringList(),
        const QStringList& columnLabels = QStringList());

    /**
     * @brief Builds a snapshot from a 2D rectangular Qt vector matrix.
     * zh_CN: 从矩形二维 QVector 矩阵构建热力图数据快照。
     */
    static HeatMapData fromMatrix(const QVector<QVector<double>>& matrix,
        const QStringList& rowLabels = QStringList(),
        const QStringList& columnLabels = QStringList());

    /**
     * @brief Builds a snapshot from a 2D rectangular C++ standard vector matrix.
     * zh_CN: 从矩形二维 std::vector 矩阵构建热力图数据快照。
     */
    static HeatMapData fromStdMatrix(const std::vector<std::vector<double>>& matrix,
        const QStringList& rowLabels = QStringList(),
        const QStringList& columnLabels = QStringList());

    bool isValid() const;
    QString errorString() const;
    bool isEmpty() const;
    int rowCount() const;
    int columnCount() const;
    qint64 cellCount() const;
    qint64 finiteCellCount() const;
    bool hasFiniteValues() const;

    /**
     * @brief Returns the cell value at (row, column), or NaN if out of bounds or missing.
     * zh_CN: 返回指定行列的值；越界或缺失单元格返回 NaN。
     */
    double valueAt(int row, int column) const;

    /**
     * @brief Contiguous row-major buffer of size rowCount() * columnCount(), or nullptr when empty.
     * zh_CN: 长度为 rowCount() * columnCount() 的连续行优先数组指针；为空时返回 nullptr。
     */
    const double* rawValues() const;

    QString rowLabelAt(int row) const;
    QString columnLabelAt(int column) const;
    double minimumValue() const;
    double maximumValue() const;

private:
    friend class HeatMapModel;
    friend class HeatMapChartPrivate;
    QSharedDataPointer<HeatMapDataPrivate> d;
};

/**
 * @brief Caller-owned 2D table model backing HeatMapChart.
 * Exposes finite cell values through QAbstractTableModel and optional axis labels through headers; build large
 * HeatMapData snapshots off-thread and publish via setDataSnapshot() on the model's thread.
 * zh_CN: 由调用方持有生命周期的二维热力图表格模型。通过 QAbstractTableModel 暴露有限数值与行列标签；大数据量请在后台构建
 * HeatMapData 快照后回到模型线程调用 setDataSnapshot()。
 */
class HeatMapModel : public QAbstractTableModel {
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
public:
    explicit HeatMapModel(QObject* parent = nullptr);
    ~HeatMapModel() override;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    QString name() const;
    void setName(const QString& name);

    /**
     * @brief Replaces the model contents with a pre-validated HeatMapData snapshot.
     * zh_CN: 使用预先校验过的 HeatMapData 快照替换模型数据。
     */
    bool setDataSnapshot(const HeatMapData& snapshot);
    HeatMapData dataSnapshot() const;

    /**
     * @brief Synchronous helper to replace the matrix from a flat row-major buffer.
     * zh_CN: 使用行优先一维数组同步替换矩阵数据。
     */
    bool setValues(int rows,
        int columns,
        const QVector<double>& values,
        const QStringList& rowLabels = QStringList(),
        const QStringList& columnLabels = QStringList());

    /**
     * @brief Synchronous helper to replace the matrix from a 2D QVector.
     * zh_CN: 使用二维 QVector 同步替换矩阵数据。
     */
    bool setMatrix(const QVector<QVector<double>>& matrix,
        const QStringList& rowLabels = QStringList(),
        const QStringList& columnLabels = QStringList());

    /**
     * @brief Synchronous helper to replace the matrix from a 2D std::vector.
     * zh_CN: 使用二维 std::vector 同步替换矩阵数据。
     */
    bool setStdMatrix(const std::vector<std::vector<double>>& matrix,
        const QStringList& rowLabels = QStringList(),
        const QStringList& columnLabels = QStringList());

    /**
     * @brief Updates a single cell on the model's thread and emits dataChanged; rejects infinities.
     * zh_CN: 在模型线程更新单个单元格并触发 dataChanged；拒绝无穷大值。
     */
    bool setValue(int row, int column, double value);

    void clear();

    /**
     * @brief Reads the same snapshot used by the chart, readout and CSV export.
     * zh_CN: 从绘图、读数和 CSV 导出共用的快照读取单元格数值。
     */
    double valueAt(int row, int column) const;
    QString rowLabelAt(int row) const;
    QString columnLabelAt(int column) const;
    double minimumValue() const;
    double maximumValue() const;
    bool hasFiniteValues() const;
    qint64 finiteCellCount() const;

signals:
    void nameChanged(const QString& name);

private:
    HeatMapData m_data;
    QString m_name;
    bool m_mutating = false;
};

} // namespace fluent::charts

Q_DECLARE_METATYPE(fluent::charts::HeatMapData)

#endif
