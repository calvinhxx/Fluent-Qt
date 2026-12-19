#include "ChartModel.h"
#include "ChartPublication_p.h"
#include "ChartRows_p.h"

#include <QHash>
#include <QSharedData>
#include <QPointer>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <limits>

namespace fluent::charts {
namespace {
constexpr int BlockSize = 64;
double missing()
{
    return std::numeric_limits<double>::quiet_NaN();
}

struct ValueStats {
    int minimum = -1;
    int maximum = -1;
    int count = 0;
    bool gap = false;
    double scale = 0;
    double sum = 0;
    double positive = 0;
};

struct XExtrema {
    int left = -1;
    int right = -1;
};

struct Summary : ValueStats, XExtrema {};

// The ordered path can read X bounds from the first and last samples.
struct IndexLevel {
    QVector<ValueStats> values;
    QVector<XExtrema> x;

    int size() const { return int(values.size()); }
    void resize(int count, ChartData::Order order)
    {
        values.resize(count);
        if (order == ChartData::InputOrder)
            x.resize(count);
    }
    void set(int i, const Summary& summary)
    {
        values[i] = summary;
        if (!x.isEmpty())
            x[i] = summary;
    }
    Summary at(int i) const { return {values.at(i), x.isEmpty() ? XExtrema{} : x.at(i)}; }
};

QString validate(const QVector<QPointF>& points,
    const QStringList& labels,
    ChartData::Order order,
    double previous = -std::numeric_limits<double>::infinity())
{
    if (order != ChartData::SortedX && order != ChartData::InputOrder)
        return QStringLiteral("Unknown point order.");
    if (points.size() > std::numeric_limits<int>::max())
        return QStringLiteral("Point count exceeds the Qt model row limit.");
    if (!labels.isEmpty() && labels.size() != points.size())
        return QStringLiteral("Labels must be empty or match the point count.");
    for (const auto& point : points) {
        if (!std::isfinite(point.x()) || std::isinf(point.y()) || (order == ChartData::SortedX && point.x() < previous))
            return order == ChartData::SortedX
                ? QStringLiteral("X must be finite and sorted; Y must be finite or NaN.")
                : QStringLiteral("X must be finite and Y must be finite or NaN.");
        previous = point.x();
    }
    return {};
}

QString indexIds(const QStringList& ids, int count, QHash<QString, int>& index)
{
    if (ids.isEmpty())
        return {};
    if (ids.size() != count)
        return QStringLiteral("IDs must match the point count.");
    index.reserve(count);
    for (int i = 0; i < count; ++i) {
        if (ids[i].isEmpty() || index.contains(ids[i]))
            return QStringLiteral("Each data ID must be nonempty and unique.");
        index.insert(ids[i], i);
    }
    return {};
}

} // namespace

class ChartDataPrivate : public QSharedData {
public:
    int head = 0;
    QVector<QPointF> points;
    QStringList labels;
    ChartData::Order order = ChartData::SortedX;
    QStringList ids;
    QHash<QString, int> idRows;
    QVector<IndexLevel> levels;
    QString error;

    int liveSize() const { return int(points.size()) - head; }

    void compact()
    {
        if (head <= 0)
            return;
        const int removeCount = std::min(head, int(points.size()));
        points.erase(points.begin(), points.begin() + removeCount);
        if (!labels.isEmpty()) {
            const int labelRemove = std::min(removeCount, int(labels.size()));
            labels.erase(labels.begin(), labels.begin() + labelRemove);
        }
        if (!ids.isEmpty()) {
            ids.erase(ids.begin(), ids.begin() + removeCount);
            for (auto it = idRows.begin(); it != idRows.end(); ++it)
                it.value() -= removeCount;
        }
        head = 0;
        rebuildTail(0);
    }

    void trimFront(int count)
    {
        count = std::clamp(count, 0, liveSize());
        if (count <= 0)
            return;
        if (!ids.isEmpty()) {
            for (int row = head; row < head + count; ++row)
                idRows.remove(ids.at(row));
        }
        head += count;
        if (head >= int(points.size())) {
            points.clear();
            labels.clear();
            ids.clear();
            idRows.clear();
            levels.clear();
            head = 0;
        } else if (head >= 4096 && head >= int(points.size()) - head) {
            compact();
        }
    }

    Summary merge(const Summary& a, const Summary& b) const
    {
        Summary out;
        if (order == ChartData::InputOrder) {
            out.left = a.left;
            out.right = a.right;
            if (b.left >= 0 && (out.left < 0 || points[b.left].x() < points[out.left].x()))
                out.left = b.left;
            if (b.right >= 0 && (out.right < 0 || points[b.right].x() > points[out.right].x()))
                out.right = b.right;
        }
        out.count = a.count + b.count;
        out.gap = a.gap || b.gap;
        out.minimum = a.minimum;
        out.maximum = a.maximum;
        if (b.minimum >= 0 && (out.minimum < 0 || points[b.minimum].y() < points[out.minimum].y()))
            out.minimum = b.minimum;
        if (b.maximum >= 0 && (out.maximum < 0 || points[b.maximum].y() > points[out.maximum].y()))
            out.maximum = b.maximum;
        out.scale = std::max(a.scale, b.scale);
        if (out.scale > 0) {
            out.sum = a.sum * (a.scale / out.scale) + b.sum * (b.scale / out.scale);
            out.positive = a.positive * (a.scale / out.scale) + b.positive * (b.scale / out.scale);
        }
        return out;
    }

    Summary scan(int first, int last) const
    {
        Summary out;
        for (int row = first; row < last; ++row) {
            Summary next;
            if (order == ChartData::InputOrder)
                next.left = next.right = row;
            const double y = points[row].y();
            next.gap = std::isnan(y);
            if (!next.gap) {
                next.minimum = next.maximum = row;
                next.count = 1;
                next.scale = std::abs(y);
                next.sum = y > 0 ? 1 : (y < 0 ? -1 : 0);
                next.positive = y > 0 ? 1 : 0;
            }
            out = merge(out, next);
        }
        return out;
    }

    void rebuildTail(int first)
    {
        const int blocks = int((qint64(points.size()) + BlockSize - 1) / BlockSize);
        if (!blocks) {
            levels.clear();
            return;
        }
        if (levels.isEmpty())
            levels.append(IndexLevel{});
        levels[0].resize(blocks, order);
        int start = first / BlockSize;
        for (int block = start; block < blocks; ++block)
            levels[0].set(block,
                scan(block * BlockSize, int(std::min<qint64>(qint64(block + 1) * BlockSize, points.size()))));
        int level = 1;
        while (levels[level - 1].size() > 1) {
            if (levels.size() <= level)
                levels.append(IndexLevel{});
            const int count = (levels[level - 1].size() + 1) / 2;
            const int oldCount = levels[level].size();
            levels[level].resize(count, order);
            start = std::min(start / 2, oldCount);
            for (int i = start; i < count; ++i) {
                const auto& children = levels.at(level - 1);
                levels[level].set(i,
                    merge(children.at(i * 2), i * 2 + 1 < children.size() ? children.at(i * 2 + 1) : Summary()));
            }
            ++level;
        }
        levels.resize(level);
    }

    Summary range(int first, int last) const
    {
        first = std::clamp(first, 0, int(points.size()));
        last = std::clamp(last, first, int(points.size()));
        Summary out;
        const int aligned = int(std::min<qint64>(last, ((qint64(first) + BlockSize - 1) / BlockSize) * BlockSize));
        out = scan(first, aligned);
        first = aligned;
        while (last - first >= BlockSize) {
            int level = 0;
            qint64 span = BlockSize;
            while (level + 1 < levels.size() && first % (span * 2) == 0 && span * 2 <= last - first) {
                ++level;
                span *= 2;
            }
            out = merge(out, levels.at(level).at(int(first / span)));
            first += int(span);
        }
        return merge(out, scan(first, last));
    }

    Summary all() const
    {
        if (liveSize() <= 0)
            return Summary();
        if (head == 0)
            return levels.isEmpty() ? Summary() : levels.last().at(0);
        return range(head, int(points.size()));
    }
};

ChartData::ChartData() : d(new ChartDataPrivate) {}
ChartData::ChartData(const ChartData&) = default;
ChartData& ChartData::operator=(const ChartData&) = default;
ChartData::~ChartData() = default;

ChartData ChartData::fromPoints(const QVector<QPointF>& points, const QStringList& labels)
{
    return fromSamples(points, SortedX, {}, labels);
}

ChartData ChartData::fromSamples(const QVector<QPointF>& points,
    Order order,
    const QStringList& dataIds,
    const QStringList& labels)
{
    ChartData result;
    result.d->error = validate(points, labels, order);
    if (result.d->error.isEmpty())
        result.d->error = indexIds(dataIds, int(points.size()), result.d->idRows);
    if (result.d->error.isEmpty()) {
        result.d->order = order;
        result.d->ids = dataIds;
        result.d->points = points;
        result.d->labels = labels;
        result.d->rebuildTail(0);
    }
    return result;
}
ChartData ChartData::invalid(const QString& error)
{
    ChartData result;
    result.d->error = error.isEmpty() ? QStringLiteral("Invalid chart snapshot.") : error;
    return result;
}
ChartData::Order ChartData::order() const
{
    return d->order;
}
QString ChartData::dataId(int row) const
{
    return row >= 0 && row < size() && !d->ids.isEmpty() ? d->ids.at(d->head + row) : QString();
}
int ChartData::rowForId(const QString& id) const
{
    const int physical = d->idRows.value(id, -1);
    return physical >= d->head && physical < d->points.size() ? physical - d->head : -1;
}
bool ChartData::isValid() const
{
    return d->error.isEmpty();
}
QString ChartData::errorString() const
{
    return d->error;
}
int ChartData::size() const
{
    return d->liveSize();
}
QPointF ChartData::pointAt(int row) const
{
    return row >= 0 && row < size() ? d->points[d->head + row] : QPointF(missing(), missing());
}
QString ChartData::labelAt(int row) const
{
    if (row < 0 || row >= size())
        return QString();
    const int idx = d->head + row;
    return idx < d->labels.size() ? d->labels[idx] : QString();
}
double ChartData::minimumX() const
{
    return size() ? d->points[order() == SortedX ? d->head : d->all().left].x() : 0;
}
double ChartData::maximumX() const
{
    return size() ? d->points[order() == SortedX ? int(d->points.size()) - 1 : d->all().right].x() : 0;
}
double ChartData::minimumY() const
{
    const int row = d->all().minimum;
    return row >= 0 ? d->points[row].y() : 0;
}
double ChartData::maximumY() const
{
    const int row = d->all().maximum;
    return row >= 0 ? d->points[row].y() : 0;
}
int ChartData::lowerBound(double x) const
{
    if (order() != SortedX)
        return -1;
    const auto begin = d->points.cbegin() + d->head;
    return int(std::lower_bound(begin, d->points.cend(), x, [](const QPointF& p, double value) {
        return p.x() < value;
    }) - begin);
}
int ChartData::upperBound(double x) const
{
    if (order() != SortedX)
        return -1;
    const auto begin = d->points.cbegin() + d->head;
    return int(std::upper_bound(begin, d->points.cend(), x, [](double value, const QPointF& p) {
        return value < p.x();
    }) - begin);
}

QVector<int> ChartData::sampledRows(int first, int last, int budget) const
{
    QVector<int> rows;
    first = std::clamp(first, 0, size());
    last = std::clamp(last, first, size());
    if (budget < 16 || first == last)
        return rows;
    if (last - first <= budget) {
        rows.reserve(last - first);
        for (int i = first; i < last; ++i)
            rows.append(std::isfinite(d->points[d->head + i].y()) ? i : -1);
        return rows;
    }
    const int pFirst = d->head + first;
    const int pLast = d->head + last;
    // Input-order series also retain X extrema. Reserve separators around representatives.
    const int perBucket = order() == SortedX ? 10 : 14;
    const int buckets = std::max(1, budget / perBucket);
    qint64 span = BlockSize;
    while ((pLast - 1) / span - pFirst / span + 1 > buckets)
        span *= 2;
    rows.reserve(buckets * perBucket);
    for (qint64 begin = (pFirst / span) * span; begin < pLast; begin += span) {
        const int lo = int(std::max<qint64>(begin, pFirst));
        const int hi = int(std::min<qint64>(begin + span, pLast));
        const Summary summary = d->range(lo, hi);
        QVector<int> candidates{lo, summary.minimum, summary.maximum, hi - 1};
        if (order() == InputOrder)
            candidates << summary.left << summary.right;
        std::sort(candidates.begin(), candidates.end());
        candidates.erase(std::unique(candidates.begin(), candidates.end()), candidates.end());
        for (int row : candidates) {
            if (row < 0 || !std::isfinite(d->points[row].y()))
                continue;
            if (summary.gap)
                rows.append(-1);
            rows.append(row - d->head);
        }
        if (summary.gap && (rows.isEmpty() || rows.last() != -1))
            rows.append(-1);
    }
    return rows;
}
QVector<int> ChartRows::inWindow(const ChartData& data, double lo, double hi, int budget, bool connected)
{
    if (budget <= 0 || !data.size())
        return {};
    const auto& source = *data.d.constData();
    const bool full = lo <= data.minimumX() && hi >= data.maximumX();
    if (full) {
        // A narrow bar chart may have fewer slots than the minimum sampling budget.
        auto indices = data.sampledRows(0, data.size(), std::max(16, budget));
        if (budget < 16) {
            indices.erase(std::remove(indices.begin(), indices.end(), -1), indices.end());
            if (indices.size() > budget) {
                for (int i = 0; i < budget; ++i)
                    indices[i] = indices.at(i * (indices.size() - 1) / std::max(1, budget - 1));
                indices.resize(budget);
            }
        }
        return indices;
    }

    // Enumerate only the clipped segments. A crossing endpoint contributes to
    // the line, but is never a selectable point outside the viewport.
    const auto visit = [&](const auto& accept) {
        int previous = -1, segment = 0;
        const int end = int(source.points.size());
        const auto crosses = [lo, hi](const QPointF& a, const QPointF& b) {
            return std::isfinite(b.y()) && std::min(a.x(), b.x()) <= hi && std::max(a.x(), b.x()) >= lo;
        };
        for (int begin = source.head; begin < end;) {
            const int block = begin / BlockSize;
            const int last = int(std::min<qint64>(end, qint64(block + 1) * BlockSize));
            const auto bounds = source.levels.first().x.at(block);
            const bool outside = source.points.at(bounds.right).x() < lo || source.points.at(bounds.left).x() > hi;
            if (!outside || connected) {
                for (int i = begin; i < last; ++i) {
                    if (outside && i > begin)
                        i = last - 1;
                    const auto& p = source.points.at(i);
                    if (!std::isfinite(p.y()))
                        continue;
                    const bool inside = p.x() >= lo && p.x() <= hi;
                    const bool joined = connected && i > source.head && crosses(p, source.points.at(i - 1));
                    if (!inside && !joined && !(connected && i + 1 < end && crosses(p, source.points.at(i + 1))))
                        continue;
                    if (connected && previous >= 0 && (i != previous + 1 || !joined))
                        ++segment;
                    previous = i;
                    accept(i - source.head, segment);
                }
            }
            begin = last;
        }
    };
    QVector<int> rows;
    rows.reserve(std::min(budget, data.size()));
    int count = 0, gaps = 0;
    visit([&](int row, int segment) {
        if (count + qint64(segment) < budget) {
            if (segment != gaps)
                rows.append(-1);
            rows.append(row);
        }
        ++count;
        gaps = segment;
    });
    if (count + qint64(gaps) <= budget)
        return rows;

    // A second pass is needed only for dense windows. Spend the budget on
    // in-window samples, keeping first/min/max/last in acquisition order.
    rows.clear();
    const int buckets = std::max(1, (budget - std::min(gaps, budget / 2)) / 4);
    struct Sample {
        int row = -1;
        int segment = 0;
    };
    Sample first, low, high, last;
    int seen = 0, emittedSegment = -1;
    visit([&](int row, int segment) {
        if (!connected || budget < 8) {
            // Evenly spaced representatives, also valid for very narrow bar views.
            if (qint64(seen) * budget / count != qint64(seen + 1) * budget / count)
                rows.append(row);
            ++seen;
            return;
        }
        const Sample current{row, segment};
        if (first.row < 0)
            first = low = high = current;
        last = current;
        const auto value = [&](Sample s) { return source.points.at(s.row + source.head).y(); };
        if (value(current) < value(low))
            low = current;
        if (value(current) > value(high))
            high = current;
        const auto group = qint64(seen++) * buckets / count;
        if (qint64(seen) * buckets / count == group)
            return;
        if (low.row > high.row)
            std::swap(low, high);
        for (const Sample s : {first, low, high, last}) {
            if (!rows.isEmpty() && rows.last() == s.row)
                continue;
            if (emittedSegment >= 0 && emittedSegment != s.segment)
                rows.append(-1);
            rows.append(s.row);
            emittedSegment = s.segment;
        }
        first.row = -1;
    });
    return rows;
}

double ChartData::mean(int first, int last) const
{
    first = std::clamp(first, 0, size());
    last = std::clamp(last, first, size());
    const Summary s = d->range(d->head + first, d->head + last);
    return s.count ? (s.sum / s.count) * s.scale : missing();
}
double ChartData::positiveFraction(int first, int last) const
{
    const Summary total = d->all();
    if (total.positive <= 0)
        return 0;
    first = std::clamp(first, 0, size());
    last = std::clamp(last, first, size());
    const Summary part = d->range(d->head + first, d->head + last);
    return (part.scale / total.scale) * (part.positive / total.positive);
}

ChartModel::ChartModel(QObject* parent) : QAbstractTableModel(parent) {}
ChartModel::~ChartModel() = default;
int ChartModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_data.size();
}
int ChartModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : 2;
}
QVariant ChartModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.model() != this || index.row() >= rowCount() || index.column() >= 2
        || (role != Qt::DisplayRole && role != Qt::EditRole))
        return {};
    const auto point = pointAt(index.row());
    return index.column() == 0 ? point.x() : point.y();
}
QVariant ChartModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole)
        return {};
    if (orientation == Qt::Horizontal)
        return section == 0 ? QStringLiteral("X") : (section == 1 ? m_name : QString());
    return labelAt(section);
}
QString ChartModel::name() const
{
    return m_name;
}
void ChartModel::setName(const QString& name)
{
    if (QThread::currentThread() != thread() || name == m_name)
        return;
    m_name = name;
    QPointer<ChartModel> guard(this);
    emit headerDataChanged(Qt::Horizontal, 1, 1);
    if (!guard)
        return;
    emit nameChanged(name);
}
int ChartModel::maximumPoints() const
{
    return m_maximumPoints;
}
void ChartModel::setMaximumPoints(int maximumPoints)
{
    const int normalized = maximumPoints > 0 ? maximumPoints : 0;
    if (QThread::currentThread() != thread() || m_mutating || normalized == m_maximumPoints)
        return;
    m_maximumPoints = normalized;
    QPointer<ChartModel> guard(this);
    if (m_maximumPoints > 0 && rowCount() > m_maximumPoints) {
        const int excess = rowCount() - m_maximumPoints;
        m_mutating = true;
        beginRemoveRows(QModelIndex(), 0, excess - 1);
        if (!guard)
            return;
        m_data.d.data()->trimFront(excess);
        ++m_data.m_revision;
        endRemoveRows();
        if (!guard)
            return;
        finishPublication();
        if (!guard)
            return;
    }
    emit maximumPointsChanged(m_maximumPoints);
}
void ChartModel::finishPublication()
{
    QPointer<ChartModel> guard(this);
    emit revisionChanged(revision());
    if (guard)
        m_mutating = false;
}

ChartValidationResult ChartModel::replaceIfCurrent(const ChartData& snapshot, quint64 expectedRevision)
{
    return detail::publishIfCurrent(this, snapshot, expectedRevision, m_mutating);
}

bool ChartModel::setDataSnapshot(const ChartData& snapshot)
{
    if (QThread::currentThread() != thread() || m_mutating || !snapshot.isValid())
        return false;
    if (m_data.d.constData() == snapshot.d.constData() && (m_maximumPoints == 0 || snapshot.size() <= m_maximumPoints))
        return true;
    ChartData effective = snapshot;
    if (m_maximumPoints > 0 && snapshot.size() > m_maximumPoints) {
        const auto* source = snapshot.d.constData();
        const int first = int(source->points.size()) - m_maximumPoints;
        effective = ChartData::fromSamples(source->points.mid(first), source->order, source->ids.mid(first),
            source->labels.mid(first));
        if (!effective.isValid())
            return false;
    }
    m_mutating = true;
    QPointer<ChartModel> guard(this);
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
ChartData ChartModel::dataSnapshot() const
{
    return m_data;
}
bool ChartModel::setPoints(const QVector<QPointF>& points, const QStringList& labels)
{
    if (QThread::currentThread() != thread())
        return false;
    return setDataSnapshot(ChartData::fromPoints(points, labels));
}
bool ChartModel::setSamples(const QVector<QPointF>& points,
    ChartData::Order order,
    const QStringList& dataIds,
    const QStringList& labels)
{
    if (QThread::currentThread() != thread() || m_mutating)
        return false;
    return setDataSnapshot(ChartData::fromSamples(points, order, dataIds, labels));
}

bool ChartModel::appendPoints(const QVector<QPointF>& points, const QStringList& labels)
{
    return appendSamples(points, {}, labels);
}

bool ChartModel::appendSamples(const QVector<QPointF>& points, const QStringList& dataIds, const QStringList& labels)
{
    if (QThread::currentThread() != thread() || m_mutating)
        return false;
    if (points.isEmpty())
        return labels.isEmpty() && dataIds.isEmpty();
    const auto* current = m_data.d.constData();
    if (rowCount() && current->ids.isEmpty() != dataIds.isEmpty())
        return false;
    const double previous =
        rowCount() && order() == ChartData::SortedX ? maximumX() : -std::numeric_limits<double>::infinity();
    if (!validate(points, labels, order(), previous).isEmpty())
        return false;
    if (m_maximumPoints == 0 && qint64(rowCount()) + points.size() > std::numeric_limits<int>::max())
        return false;
    const qint64 drop =
        m_maximumPoints > 0 ? std::max<qint64>(0, qint64(rowCount()) + points.size() - m_maximumPoints) : 0;
    if (dataIds.size() == 1) {
        if (points.size() != 1 || dataIds.first().isEmpty() || rowForId(dataIds.first()) >= drop)
            return false;
    } else if (!dataIds.isEmpty()) {
        QHash<QString, int> incoming;
        if (!indexIds(dataIds, int(points.size()), incoming).isEmpty())
            return false;
        for (const auto& id : dataIds)
            if (rowForId(id) >= drop)
                return false;
    }

    if (m_maximumPoints > 0 && points.size() >= m_maximumPoints) {
        const int skip = int(points.size()) - m_maximumPoints;
        const auto next = ChartData::fromSamples(points.mid(skip), order(), dataIds.mid(skip), labels.mid(skip));
        if (rowCount() > 0)
            return setDataSnapshot(next);
        m_mutating = true;
        QPointer<ChartModel> guard(this);
        beginInsertRows(QModelIndex(), 0, m_maximumPoints - 1);
        if (!guard)
            return false;
        const auto version = revision() + 1;
        m_data = next;
        m_data.m_revision = version;
        endInsertRows();
        if (guard)
            finishPublication();
        return true;
    }

    m_mutating = true;
    QPointer<ChartModel> guard(this);
    if (drop > 0) {
        beginRemoveRows(QModelIndex(), 0, int(drop) - 1);
        if (!guard)
            return false;
        m_data.d.data()->trimFront(int(drop));
        endRemoveRows();
        if (!guard)
            return false;
    }

    const int first = rowCount();
    beginInsertRows(QModelIndex(), first, first + int(points.size()) - 1);
    if (!guard)
        return false;
    auto* storage = m_data.d.data();
    if (storage->head > 0
        && (qint64(storage->points.size()) + points.size() > std::numeric_limits<int>::max()
            || (!labels.isEmpty() && storage->labels.isEmpty()))) {
        storage->compact();
    }
    const int physicalFirst = int(storage->points.size());
    storage->points += points;
    if (!dataIds.isEmpty()) {
        storage->ids += dataIds;
        for (int i = 0; i < dataIds.size(); ++i)
            storage->idRows.insert(dataIds.at(i), physicalFirst + i);
    }
    if (!storage->labels.isEmpty() || !labels.isEmpty()) {
        while (storage->labels.size() < physicalFirst)
            storage->labels.append(QString());
        if (labels.isEmpty()) {
            for (int i = 0; i < int(points.size()); ++i)
                storage->labels.append(QString());
        } else {
            storage->labels += labels;
        }
    }
    storage->rebuildTail(physicalFirst);
    ++m_data.m_revision;
    endInsertRows();
    if (guard)
        finishPublication();
    return true;
}
void ChartModel::clear()
{
    if (QThread::currentThread() == thread() && rowCount())
        setDataSnapshot(ChartData::fromSamples({}, order()));
}
QPointF ChartModel::pointAt(int row) const
{
    return m_data.pointAt(row);
}
QString ChartModel::labelAt(int row) const
{
    return m_data.labelAt(row);
}
QVector<int> ChartModel::sampledRows(int first, int last, int budget) const
{
    return m_data.sampledRows(first, last, budget);
}
int ChartModel::lowerBound(double x) const
{
    return m_data.lowerBound(x);
}
int ChartModel::upperBound(double x) const
{
    return m_data.upperBound(x);
}
double ChartModel::minimumX() const
{
    return m_data.minimumX();
}
double ChartModel::maximumX() const
{
    return m_data.maximumX();
}
double ChartModel::minimumY() const
{
    return m_data.minimumY();
}
double ChartModel::maximumY() const
{
    return m_data.maximumY();
}
double ChartModel::mean(int first, int last) const
{
    return m_data.mean(first, last);
}
double ChartModel::positiveFraction(int first, int last) const
{
    return m_data.positiveFraction(first, last);
}

} // namespace fluent::charts
