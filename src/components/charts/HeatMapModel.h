#ifndef FLUENTQT_HEATMAPMODEL_H
#define FLUENTQT_HEATMAPMODEL_H

#include "../../compatibility/LibraryExport.h"
#include "ChartValidation.h"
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
class FLUENT_QT_EXPORT HeatMapData {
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

    /** @brief Publishing model's revision, or zero before publication. zh_CN: 模型发布时的版本号，发布前为零。 */
    quint64 revision() const { return m_revision; }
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
    quint64 m_revision = 0;
};

/**
 * @brief Caller-owned 2D table model backing HeatMapChart.
 * Exposes finite cell values through QAbstractTableModel and optional axis labels through headers; build large
 * HeatMapData snapshots off-thread and publish via setDataSnapshot() on the model's thread.
 * zh_CN: 由调用方持有生命周期的二维热力图表格模型。通过 QAbstractTableModel 暴露有限数值与行列标签；大数据量请在后台构建
 * HeatMapData 快照后回到模型线程调用 setDataSnapshot()。
 */
class FLUENT_QT_EXPORT HeatMapModel : public QAbstractTableModel {
    Q_OBJECT
    Q_PROPERTY(quint64 revision READ revision NOTIFY revisionChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    /**
     * @brief Maximum number of rows retained in the model; 0 means unbounded.
     * zh_CN: 模型保留的最大行数；0 表示不限制历史行数。
     */
    Q_PROPERTY(int maximumRows READ maximumRows WRITE setMaximumRows NOTIFY maximumRowsChanged)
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
     * @brief Returns the rolling row capacity, or 0 when unbounded.
     * zh_CN: 返回滚动行上限；0 表示不限制。
     */
    int maximumRows() const;
    /**
     * @brief Sets the rolling row capacity; values <= 0 disable eviction and excess leading rows are dropped immediately.
     * zh_CN: 设置滚动行上限；<= 0 表示不限制，收窄上限时会立即移除最早的多余行。
     */
    void setMaximumRows(int maximumRows);

    /**
     * @brief Replaces the model contents with a pre-validated HeatMapData snapshot.
     * zh_CN: 使用预先校验过的 HeatMapData 快照替换模型数据。
     */
    bool setDataSnapshot(const HeatMapData& snapshot);
    HeatMapData dataSnapshot() const;
    /** @brief Current data revision, local to this model. zh_CN: 当前模型的数据版本号。 */
    quint64 revision() const { return m_data.revision(); }
    /**
     * @brief Publish only if the model still has the revision captured before starting the work.
     * zh_CN: 仅当模型仍处于任务启动前记录的版本时才发布快照。
     */
    ChartValidationResult replaceIfCurrent(const HeatMapData& snapshot, quint64 expectedRevision);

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
     * @brief Appends a single row for rolling spectrogram or waterfall updates; resets when initializing an empty model and trims oldest rows first when maximumRows() > 0.
     * zh_CN: 追加单行用于滚动频谱/瀑布图；空模型首次追加触发重置初始化，开启 maximumRows() 时会先淘汰最早的行。
     */
    bool appendRow(const QVector<double>& row,
        const QString& rowLabel = QString(),
        const QStringList& columnLabels = QStringList());

    /**
     * @brief Appends a batch of rectangular rows, evicting oldest rows first when maximumRows() > 0.
     * zh_CN: 批量追加二维行数据；开启 maximumRows() 时先淘汰最早的多余行。
     */
    bool appendRows(const QVector<QVector<double>>& rows,
        const QStringList& rowLabels = QStringList(),
        const QStringList& columnLabels = QStringList());

    /**
     * @brief Appends row-major values matching the active column count (or defining columns on an empty model).
     * zh_CN: 按当前列数批量追加行优先一维数值（空模型按传入列数初始化）。
     */
    bool appendValues(int rowCount,
        int columns,
        const QVector<double>& values,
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
    void revisionChanged(quint64 revision);
    void nameChanged(const QString& name);
    void maximumRowsChanged(int maximumRows);

private:
    void finishPublication();
    HeatMapData m_data;
    QString m_name;
    int m_maximumRows = 0;
    bool m_mutating = false;
};

} // namespace fluent::charts

Q_DECLARE_METATYPE(fluent::charts::HeatMapData)

#endif
