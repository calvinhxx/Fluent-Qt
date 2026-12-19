#include "HeatMapModel.h"
#include "ChartPublication_p.h"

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

    void remove(double value)
    {
        if (std::isfinite(value)) {
            --count;
            minimumCount -= value == minimum;
            maximumCount -= value == maximum;
        }
    }

    void merge(const FiniteRange& other)
    {
        if (!other.count)
            return;
        if (!count) {
            *this = other;
            return;
        }
        if (other.minimum < minimum) {
            minimum = other.minimum;
            minimumCount = other.minimumCount;
        } else if (other.minimum == minimum) {
            minimumCount += other.minimumCount;
        }
        if (other.maximum > maximum) {
            maximum = other.maximum;
            maximumCount = other.maximumCount;
        } else if (other.maximum == maximum) {
            maximumCount += other.maximumCount;
        }
        count += other.count;
    }

    static FiniteRange fromValues(const double* values, int size)
    {
        FiniteRange result;
        for (int i = 0; i < size; ++i)
            if (std::isfinite(values[i]))
                result.include(values[i]);
        return result;
    }
};

HeatMapData sliceTailRows(const HeatMapData& snapshot, int keepRows)
{
    const int totalRows = snapshot.rowCount();
    const int cols = snapshot.columnCount();
    keepRows = std::clamp(keepRows, 0, totalRows);
    if (keepRows == 0 || cols <= 0)
        return HeatMapData();
    const int skipRows = totalRows - keepRows;
    const double* src = snapshot.rawValues() + qint64(skipRows) * cols;
    QVector<double> tailValues(int(qint64(keepRows) * cols));
    std::copy_n(src, qint64(keepRows) * cols, tailValues.data());

    QStringList tailRowLabels;
    bool hasRowLabels = false;
    for (int r = skipRows; r < totalRows; ++r) {
        if (!snapshot.rowLabelAt(r).isEmpty()) {
            hasRowLabels = true;
            break;
        }
    }
    if (hasRowLabels) {
        tailRowLabels.reserve(keepRows);
        for (int r = skipRows; r < totalRows; ++r)
            tailRowLabels.append(snapshot.rowLabelAt(r));
    }

    QStringList colLabels;
    bool hasColLabels = false;
    for (int c = 0; c < cols; ++c) {
        if (!snapshot.columnLabelAt(c).isEmpty()) {
            hasColLabels = true;
            break;
        }
    }
    if (hasColLabels) {
        colLabels.reserve(cols);
        for (int c = 0; c < cols; ++c)
            colLabels.append(snapshot.columnLabelAt(c));
    }
    return HeatMapData::fromValues(keepRows, cols, tailValues, tailRowLabels, colLabels);
}
} // namespace

class HeatMapDataPrivate : public QSharedData {
public:
    int rows = 0;
    int columns = 0;
    int rowOffset = 0;
    QVector<double> values;
    QStringList rowLabels;
    QStringList columnLabels;
    FiniteRange range;
    // Allocate block summaries only after a large live range loses its last minimum or maximum.
    static constexpr int kRangeBlockSize = 512;
    QVector<FiniteRange> rangeBlocks;
    QString error;

    const double* liveValues() const
    {
        return (rows > 0 && columns > 0) ? (values.constData() + qint64(rowOffset) * columns) : nullptr;
    }

    FiniteRange blockRange(int offset) const
    {
        return FiniteRange::fromValues(values.constData() + offset,
            std::min(kRangeBlockSize, int(values.size()) - offset));
    }

    void refreshExtrema()
    {
        if (range.count == 0) {
            range = {};
            return;
        }
        if (range.minimumCount && range.maximumCount)
            return;
        const int first = rowOffset * columns;
        const int end = int(values.size());
        if (end - first < kRangeBlockSize) {
            range = FiniteRange::fromValues(liveValues(), end - first);
            return;
        }
        if (rangeBlocks.isEmpty()) {
            rangeBlocks.reserve((end + kRangeBlockSize - 1) / kRangeBlockSize);
            for (int offset = 0; offset < end; offset += kRangeBlockSize)
                rangeBlocks.append(blockRange(offset));
        }
        const int aligned = std::min(end, ((first + kRangeBlockSize - 1) / kRangeBlockSize) * kRangeBlockSize);
        range = FiniteRange::fromValues(liveValues(), aligned - first);
        for (int offset = aligned; offset < end; offset += kRangeBlockSize)
            range.merge(rangeBlocks.at(offset / kRangeBlockSize));
    }

    void appendCells(const QVector<double>& incoming)
    {
        const int first = int(values.size());
        values += incoming;
        FiniteRange* blocks = nullptr;
        if (!rangeBlocks.isEmpty()) {
            rangeBlocks.resize((int(values.size()) + kRangeBlockSize - 1) / kRangeBlockSize);
            blocks = rangeBlocks.data();
        }
        for (int i = 0; i < incoming.size(); ++i) {
            const double value = incoming.at(i);
            if (std::isfinite(value)) {
                range.include(value);
                if (blocks)
                    blocks[(first + i) / kRangeBlockSize].include(value);
            }
        }
    }

    void compact()
    {
        if (rowOffset <= 0)
            return;
        rangeBlocks.clear();
        if (rows <= 0 || columns <= 0) {
            values.clear();
            rowLabels.clear();
            rowOffset = 0;
            return;
        }
        const qint64 eraseValues = std::min<qint64>(qint64(rowOffset) * columns, qint64(values.size()));
        values.erase(values.begin(), values.begin() + int(eraseValues));
        if (!rowLabels.isEmpty()) {
            const int eraseLabels = std::min(rowOffset, int(rowLabels.size()));
            rowLabels.erase(rowLabels.begin(), rowLabels.begin() + eraseLabels);
        }
        rowOffset = 0;
    }

    void trimFrontRows(int count)
    {
        count = std::clamp(count, 0, rows);
        if (count <= 0)
            return;
        const double* removedBegin = liveValues();
        const qint64 removedCount = qint64(count) * columns;
        rowOffset += count;
        rows -= count;
        if (rows == 0) {
            values.clear();
            rowLabels.clear();
            columnLabels.clear();
            columns = 0;
            rowOffset = 0;
            range = {};
            rangeBlocks.clear();
            return;
        }
        for (qint64 i = 0; i < removedCount; ++i)
            range.remove(removedBegin[i]);
        refreshExtrema();
        if ((qint64(rowOffset) * columns >= 262144 && rowOffset >= rows / 2)
            || (rowOffset >= 64 && rowOffset >= rows)) {
            compact();
        }
    }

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
    return d->values[static_cast<int>(qint64(d->rowOffset + row) * d->columns + column)];
}

const double* HeatMapData::rawValues() const
{
    return d->liveValues();
}

QString HeatMapData::rowLabelAt(int row) const
{
    if (row < 0 || row >= d->rows)
        return QString();
    const int idx = d->rowOffset + row;
    return idx < d->rowLabels.size() ? d->rowLabels[idx] : QString();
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

int HeatMapModel::maximumRows() const
{
    return m_maximumRows;
}

void HeatMapModel::setMaximumRows(int maximumRows)
{
    const int normalized = maximumRows > 0 ? maximumRows : 0;
    if (QThread::currentThread() != thread() || m_mutating || normalized == m_maximumRows)
        return;
    m_maximumRows = normalized;
    QPointer<HeatMapModel> guard(this);
    if (m_maximumRows > 0 && rowCount() > m_maximumRows) {
        const int excess = rowCount() - m_maximumRows;
        m_mutating = true;
        beginRemoveRows(QModelIndex(), 0, excess - 1);
        if (!guard)
            return;
        m_data.d.data()->trimFrontRows(excess);
        ++m_data.m_revision;
        endRemoveRows();
        if (!guard)
            return;
        finishPublication();
        if (!guard)
            return;
    }
    emit maximumRowsChanged(m_maximumRows);
}

void HeatMapModel::finishPublication()
{
    QPointer<HeatMapModel> guard(this);
    emit revisionChanged(revision());
    if (guard)
        m_mutating = false;
}

ChartValidationResult HeatMapModel::replaceIfCurrent(const HeatMapData& snapshot, quint64 expectedRevision)
{
    return detail::publishIfCurrent(this, snapshot, expectedRevision, m_mutating);
}

bool HeatMapModel::setDataSnapshot(const HeatMapData& snapshot)
{
    if (QThread::currentThread() != thread() || m_mutating || !snapshot.isValid())
        return false;
    if (m_data.d.constData() == snapshot.d.constData() && (m_maximumRows == 0 || snapshot.rowCount() <= m_maximumRows))
        return true;
    HeatMapData effective = snapshot;
    if (m_maximumRows > 0 && snapshot.rowCount() > m_maximumRows) {
        effective = sliceTailRows(snapshot, m_maximumRows);
        if (!effective.isValid())
            return false;
    }
    m_mutating = true;
    QPointer<HeatMapModel> guard(this);
    beginResetModel();
    if (!guard)
        return false;
    effective.m_revision = revision() + 1;
    m_data = effective;
    endResetModel();
    if (guard)
        finishPublication();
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

bool HeatMapModel::appendRow(const QVector<double>& row, const QString& rowLabel, const QStringList& columnLabels)
{
    if (row.isEmpty())
        return false;
    return appendValues(1, int(row.size()), row, rowLabel.isEmpty() ? QStringList() : QStringList{rowLabel},
        columnLabels);
}

bool HeatMapModel::appendRows(const QVector<QVector<double>>& rows,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    if (QThread::currentThread() != thread() || m_mutating)
        return false;
    if (rows.isEmpty())
        return rowLabels.isEmpty() && columnLabels.isEmpty();
    const int cols = int(rows.first().size());
    if (cols <= 0)
        return false;
    if (!rowLabels.isEmpty() && rowLabels.size() != rows.size())
        return false;
    if (!columnLabels.isEmpty() && columnLabels.size() != cols)
        return false;
    for (int r = 1; r < rows.size(); ++r) {
        if (rows[r].size() != cols)
            return false;
    }
    QVector<double> flat;
    flat.reserve(rows.size() * cols);
    for (const auto& r : rows)
        flat += r;
    return appendValues(int(rows.size()), cols, flat, rowLabels, columnLabels);
}

bool HeatMapModel::appendValues(int incomingRows,
    int columns,
    const QVector<double>& values,
    const QStringList& rowLabels,
    const QStringList& columnLabels)
{
    if (QThread::currentThread() != thread() || m_mutating)
        return false;
    if (incomingRows < 0 || columns < 0)
        return false;
    if (incomingRows == 0)
        return values.isEmpty() && rowLabels.isEmpty() && columnLabels.isEmpty()
            && (columns == 0 || columns == columnCount());
    if (columns == 0)
        return false;
    if (qint64(values.size()) != qint64(incomingRows) * qint64(columns))
        return false;
    if (!rowLabels.isEmpty() && rowLabels.size() != incomingRows)
        return false;
    if (!columnLabels.isEmpty() && columnLabels.size() != columns)
        return false;

    const bool wasEmpty = (rowCount() == 0 && columnCount() == 0);
    if (!wasEmpty && columns != columnCount())
        return false;

    const qint64 finalRows = m_maximumRows > 0
        ? std::min<qint64>(qint64(rowCount()) + incomingRows, m_maximumRows)
        : qint64(rowCount()) + incomingRows;
    if (finalRows > std::numeric_limits<int>::max() || finalRows * columns > kMaxCellCount)
        return false;

    for (double value : values) {
        if (std::isinf(value))
            return false;
    }

    if (wasEmpty || (m_maximumRows > 0 && incomingRows >= m_maximumRows)) {
        const int keep = (m_maximumRows > 0 && incomingRows > m_maximumRows) ? m_maximumRows : incomingRows;
        const int startRow = incomingRows - keep;
        QVector<double> tailValues(int(qint64(keep) * columns));
        std::copy_n(values.constData() + qint64(startRow) * columns, qint64(keep) * columns, tailValues.data());

        QStringList tailRowLabels;
        if (!rowLabels.isEmpty()) {
            tailRowLabels.reserve(keep);
            for (int r = startRow; r < incomingRows; ++r)
                tailRowLabels.append(rowLabels[r]);
        }
        const QStringList effectiveColLabels =
            !columnLabels.isEmpty() ? columnLabels : (wasEmpty ? QStringList() : m_data.d->columnLabels);

        const HeatMapData next = HeatMapData::fromValues(keep, columns, tailValues, tailRowLabels, effectiveColLabels);
        if (!next.isValid())
            return false;

        m_mutating = true;
        QPointer<HeatMapModel> guard(this);
        beginResetModel();
        if (!guard)
            return false;
        const auto version = revision() + 1;
        m_data = next;
        m_data.m_revision = version;
        endResetModel();
        if (guard)
            finishPublication();
        return true;
    }

    const qint64 drop = m_maximumRows > 0 ? std::max<qint64>(0, qint64(rowCount()) + incomingRows - m_maximumRows) : 0;
    m_mutating = true;
    QPointer<HeatMapModel> guard(this);
    if (drop > 0) {
        beginRemoveRows(QModelIndex(), 0, int(drop) - 1);
        if (!guard)
            return false;
        m_data.d.data()->trimFrontRows(int(drop));
        endRemoveRows();
        if (!guard)
            return false;
    }

    const int first = rowCount();
    beginInsertRows(QModelIndex(), first, first + incomingRows - 1);
    if (!guard)
        return false;
    auto* storage = m_data.d.data();
    if (storage->rowOffset > 0
        && (qint64(storage->rowOffset + storage->rows + incomingRows) * columns > kMaxCellCount
            || (!rowLabels.isEmpty() && storage->rowLabels.isEmpty()))) {
        storage->compact();
    }
    storage->appendCells(values);
    if (!storage->rowLabels.isEmpty() || !rowLabels.isEmpty()) {
        const int alignedStart = storage->rowOffset + first;
        while (storage->rowLabels.size() < alignedStart)
            storage->rowLabels.append(QString());
        if (rowLabels.isEmpty()) {
            for (int r = 0; r < incomingRows; ++r)
                storage->rowLabels.append(QString());
        } else {
            storage->rowLabels += rowLabels;
        }
    }
    storage->rows += incomingRows;
    const bool headersChanged = !columnLabels.isEmpty() && columnLabels != storage->columnLabels;
    if (headersChanged)
        storage->columnLabels = columnLabels;
    ++m_data.m_revision;
    endInsertRows();
    if (!guard)
        return false;

    if (headersChanged) {
        emit headerDataChanged(Qt::Horizontal, 0, columns - 1);
        if (!guard)
            return false;
    }

    finishPublication();
    return true;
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
    const qint64 offset = qint64(storage->rowOffset + row) * storage->columns + column;
    storage->values[static_cast<int>(offset)] = value;
    if (!storage->rangeBlocks.isEmpty()) {
        const int block = int(offset) / HeatMapDataPrivate::kRangeBlockSize;
        storage->rangeBlocks[block] = storage->blockRange(block * HeatMapDataPrivate::kRangeBlockSize);
    }
    storage->range.remove(current);
    if (std::isfinite(value))
        storage->range.include(value);
    storage->refreshExtrema();

    QPointer<HeatMapModel> guard(this);
    const QModelIndex cellIndex = index(row, column);
    ++m_data.m_revision;
    emit dataChanged(cellIndex, cellIndex);
    if (guard)
        finishPublication();
    return true;
}

void HeatMapModel::clear()
{
    if (QThread::currentThread() == thread() && (rowCount() || columnCount()))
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
