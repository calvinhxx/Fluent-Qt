#include "HeatMapModel.h"

#include <QPointer>
#include <QSharedData>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace fluent::charts {
namespace {
constexpr qint64 kMaxCellCount = 16777216; // 4096 * 4096 safety ceiling

double missingValue()
{
    return std::numeric_limits<double>::quiet_NaN();
}

QString validateShapeAndLabels(int rows, int columns, const QStringList& rowLabels, const QStringList& columnLabels)
{
    if (rows < 0 || columns < 0)
        return QStringLiteral("Heat map dimensions must be non-negative.");
    if ((rows == 0) != (columns == 0))
        return QStringLiteral("Heat map rows and columns must both be zero or both be positive.");
    if (qint64(rows) * qint64(columns) > kMaxCellCount)
        return QStringLiteral("Heat map cell count exceeds the 16,777,216 limit.");
    if (!rowLabels.isEmpty() && rowLabels.size() != rows)
        return QStringLiteral("Row labels must be empty or match the row count.");
    if (!columnLabels.isEmpty() && columnLabels.size() != columns)
        return QStringLiteral("Column labels must be empty or match the column count.");
    return {};
}
struct FiniteRange {
    qint64 count = 0;
    qint64 minimumCount = 0;
    qint64 maximumCount = 0;
    double minimum = 0.0;
    double maximum = 0.0;

    void include(double value)
    {
        if (count == 0 || value < minimum) {
            minimum = value;
            minimumCount = 0;
        }
        if (count == 0 || value > maximum) {
            maximum = value;
            maximumCount = 0;
        }
        minimumCount += value == minimum;
        maximumCount += value == maximum;
        ++count;
    }

    void replace(double previous, double next, const QVector<double>& values)
    {
        if (std::isfinite(previous)) {
            --count;
            minimumCount -= previous == minimum;
            maximumCount -= previous == maximum;
        }
        if (std::isfinite(next))
            include(next);
        if (count == 0) {
            *this = {};
        } else if (minimumCount == 0 || maximumCount == 0) {
            *this = {};
            for (double value : values) {
                if (std::isfinite(value))
                    include(value);
            }
        }
    }
};
} // namespace

class HeatMapDataPrivate : public QSharedData {
public:
    int rows = 0;
    int columns = 0;
    QVector<double> values;
    QStringList rowLabels;
    QStringList columnLabels;
    FiniteRange range;
    QString error;

    QString populateAndValidate(int rowCount,
        int colCount,
        QVector<double> buffer,
        const QStringList& rLabels,
        const QStringList& cLabels)
    {
        const QString shapeError = validateShapeAndLabels(rowCount, colCount, rLabels, cLabels);
        if (!shapeError.isEmpty())
            return shapeError;
        const qint64 expected = qint64(rowCount) * qint64(colCount);
        if (qint64(buffer.size()) != expected)
            return QStringLiteral("Value count does not match rows * columns.");
        FiniteRange validated;
        for (double value : std::as_const(buffer)) {
            if (std::isinf(value))
                return QStringLiteral("Cell values must be finite or NaN; infinities are not allowed.");
            if (std::isfinite(value))
                validated.include(value);
        }
        rows = rowCount;
        columns = colCount;
        values = std::move(buffer);
        rowLabels = rLabels;
        columnLabels = cLabels;
        range = validated;
        return {};
    }
};

HeatMapData::HeatMapData() : d(new HeatMapDataPrivate) {}
HeatMapData::HeatMapData(const HeatMapData&) = default;
HeatMapData& HeatMapData::operator=(const HeatMapData&) = default;
HeatMapData::~HeatMapData() = default;

HeatMapData HeatMapData::fromValues(int rows,
    int columns,
    const QVector<double>& values,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    HeatMapData result;
    result.d->error = result.d->populateAndValidate(rows, columns, values, rowLabels, columnLabels);
    return result;
}

HeatMapData HeatMapData::fromMatrix(const QVector<QVector<double>>& matrix,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    HeatMapData result;
    if (matrix.isEmpty()) {
        result.d->error = result.d->populateAndValidate(0, 0, QVector<double>(), rowLabels, columnLabels);
        return result;
    }
    const int rows = matrix.size();
    const int cols = matrix.first().size();
    if (cols <= 0) {
        result.d->error = QStringLiteral("Matrix rows must be non-empty.");
        return result;
    }
    const QString shapeError = validateShapeAndLabels(rows, cols, rowLabels, columnLabels);
    if (!shapeError.isEmpty()) {
        result.d->error = shapeError;
        return result;
    }
    for (int r = 1; r < rows; ++r) {
        if (matrix[r].size() != cols) {
            result.d->error = QStringLiteral("Matrix rows must all have equal length.");
            return result;
        }
    }
    QVector<double> flat;
    flat.reserve(rows * cols);
    for (const auto& row : matrix)
        flat += row;
    result.d->error = result.d->populateAndValidate(rows, cols, std::move(flat), rowLabels, columnLabels);
    return result;
}

HeatMapData HeatMapData::fromStdMatrix(const std::vector<std::vector<double>>& matrix,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    HeatMapData result;
    if (matrix.empty()) {
        result.d->error = result.d->populateAndValidate(0, 0, QVector<double>(), rowLabels, columnLabels);
        return result;
    }
    if (matrix.size() > size_t(std::numeric_limits<int>::max())) {
        result.d->error = QStringLiteral("Heat map row count exceeds supported range.");
        return result;
    }
    const int rows = static_cast<int>(matrix.size());
    if (matrix.front().empty()) {
        result.d->error = QStringLiteral("Matrix rows must be non-empty.");
        return result;
    }
    if (matrix.front().size() > size_t(std::numeric_limits<int>::max())) {
        result.d->error = QStringLiteral("Heat map column count exceeds supported range.");
        return result;
    }
    const int cols = static_cast<int>(matrix.front().size());
    const QString shapeError = validateShapeAndLabels(rows, cols, rowLabels, columnLabels);
    if (!shapeError.isEmpty()) {
        result.d->error = shapeError;
        return result;
    }
    for (size_t r = 1; r < matrix.size(); ++r) {
        if (matrix[r].size() != size_t(cols)) {
            result.d->error = QStringLiteral("Matrix rows must all have equal length.");
            return result;
        }
    }
    QVector<double> flat;
    flat.resize(rows * cols);
    double* dst = flat.data();
    for (const auto& row : matrix) {
        std::copy(row.begin(), row.end(), dst);
        dst += cols;
    }
    result.d->error = result.d->populateAndValidate(rows, cols, std::move(flat), rowLabels, columnLabels);
    return result;
}

bool HeatMapData::isValid() const
{
    return d->error.isEmpty();
}

QString HeatMapData::errorString() const
{
    return d->error;
}

bool HeatMapData::isEmpty() const
{
    return d->rows == 0 || d->columns == 0;
}

int HeatMapData::rowCount() const
{
    return d->rows;
}

int HeatMapData::columnCount() const
{
    return d->columns;
}

qint64 HeatMapData::cellCount() const
{
    return qint64(d->rows) * qint64(d->columns);
}

qint64 HeatMapData::finiteCellCount() const
{
    return d->range.count;
}

bool HeatMapData::hasFiniteValues() const
{
    return d->range.count > 0;
}

double HeatMapData::valueAt(int row, int column) const
{
    if (row < 0 || row >= d->rows || column < 0 || column >= d->columns)
        return missingValue();
    return d->values[static_cast<int>(qint64(row) * d->columns + column)];
}

const double* HeatMapData::rawValues() const
{
    return isEmpty() ? nullptr : d->values.constData();
}

QString HeatMapData::rowLabelAt(int row) const
{
    return row >= 0 && row < d->rowLabels.size() ? d->rowLabels[row] : QString();
}

QString HeatMapData::columnLabelAt(int column) const
{
    return column >= 0 && column < d->columnLabels.size() ? d->columnLabels[column] : QString();
}

double HeatMapData::minimumValue() const
{
    return d->range.minimum;
}

double HeatMapData::maximumValue() const
{
    return d->range.maximum;
}

HeatMapModel::HeatMapModel(QObject* parent) : QAbstractTableModel(parent) {}

HeatMapModel::~HeatMapModel() = default;

int HeatMapModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_data.rowCount();
}

int HeatMapModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_data.columnCount();
}

QVariant HeatMapModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.model() != this || index.row() >= rowCount() || index.column() >= columnCount()
        || (role != Qt::DisplayRole && role != Qt::EditRole))
        return {};
    const double value = valueAt(index.row(), index.column());
    return std::isfinite(value) ? QVariant(value) : QVariant();
}

QVariant HeatMapModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    if (orientation == Qt::Horizontal)
        return section >= 0 && section < columnCount() ? columnLabelAt(section) : QVariant();
    return section >= 0 && section < rowCount() ? rowLabelAt(section) : QVariant();
}

QString HeatMapModel::name() const
{
    return m_name;
}

void HeatMapModel::setName(const QString& name)
{
    if (QThread::currentThread() != thread() || name == m_name)
        return;
    m_name = name;
    emit nameChanged(name);
}

bool HeatMapModel::setDataSnapshot(const HeatMapData& snapshot)
{
    if (QThread::currentThread() != thread() || m_mutating || !snapshot.isValid())
        return false;
    if (m_data.d.constData() == snapshot.d.constData())
        return true;
    m_mutating = true;
    QPointer<HeatMapModel> guard(this);
    beginResetModel();
    if (!guard)
        return false;
    m_data = snapshot;
    endResetModel();
    if (guard)
        m_mutating = false;
    return true;
}

HeatMapData HeatMapModel::dataSnapshot() const
{
    return m_data;
}

bool HeatMapModel::setValues(int rows,
    int columns,
    const QVector<double>& values,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    if (QThread::currentThread() != thread())
        return false;
    return setDataSnapshot(HeatMapData::fromValues(rows, columns, values, rowLabels, columnLabels));
}

bool HeatMapModel::setMatrix(const QVector<QVector<double>>& matrix,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    if (QThread::currentThread() != thread())
        return false;
    return setDataSnapshot(HeatMapData::fromMatrix(matrix, rowLabels, columnLabels));
}

bool HeatMapModel::setStdMatrix(const std::vector<std::vector<double>>& matrix,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    if (QThread::currentThread() != thread())
        return false;
    return setDataSnapshot(HeatMapData::fromStdMatrix(matrix, rowLabels, columnLabels));
}

bool HeatMapModel::setValue(int row, int column, double value)
{
    if (QThread::currentThread() != thread() || m_mutating || std::isinf(value))
        return false;
    if (row < 0 || row >= m_data.rowCount() || column < 0 || column >= m_data.columnCount())
        return false;
    const double current = m_data.valueAt(row, column);
    const bool oldNan = std::isnan(current);
    const bool newNan = std::isnan(value);
    if ((oldNan && newNan) || (!oldNan && !newNan && current == value))
        return true;

    m_mutating = true;
    auto* storage = m_data.d.data();
    const qint64 offset = qint64(row) * storage->columns + column;
    storage->values[static_cast<int>(offset)] = value;
    storage->range.replace(current, value, storage->values);

    QPointer<HeatMapModel> guard(this);
    const QModelIndex cellIndex = index(row, column);
    emit dataChanged(cellIndex, cellIndex);
    if (guard)
        m_mutating = false;
    return true;
}

void HeatMapModel::clear()
{
    if (rowCount() || columnCount())
        setDataSnapshot(HeatMapData());
}

double HeatMapModel::valueAt(int row, int column) const
{
    return m_data.valueAt(row, column);
}

QString HeatMapModel::rowLabelAt(int row) const
{
    return m_data.rowLabelAt(row);
}

QString HeatMapModel::columnLabelAt(int column) const
{
    return m_data.columnLabelAt(column);
}

double HeatMapModel::minimumValue() const
{
    return m_data.minimumValue();
}

double HeatMapModel::maximumValue() const
{
    return m_data.maximumValue();
}

bool HeatMapModel::hasFiniteValues() const
{
    return m_data.hasFiniteValues();
}

qint64 HeatMapModel::finiteCellCount() const
{
    return m_data.finiteCellCount();
}

} // namespace fluent::charts
