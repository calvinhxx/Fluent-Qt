#include "ChartDataset.h"

#include <QDateTime>
#include <QPointer>
#include <QSet>
#include <QThread>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace fluent::charttools {

ChartDataset ChartDataset::invalid(const QString& message)
{
    ChartDataset result;
    result.m_error = message;
    return result;
}

ChartDataset ChartDataset::fromModel(const QAbstractItemModel* source, const ChartEncode& columns)
{
    if (!source || source->thread() != QThread::currentThread())
        return invalid(QStringLiteral("Read the source on its model thread."));
    const int count = source->columnCount();
    const int rows = source->rowCount();
    if (columns.xColumn < 0 || columns.yColumn < 0 || columns.idColumn < -1 || columns.labelColumn < -1
        || std::max({columns.xColumn, columns.yColumn, columns.idColumn, columns.labelColumn}) >= count)
        return invalid(QStringLiteral("Column index outside the input model."));
    ChartDataset result;
    result.m_points.reserve(rows);
    if (columns.idColumn >= 0)
        result.m_ids.reserve(rows);
    if (columns.labelColumn >= 0)
        result.m_labels.reserve(rows);
    QSet<QString> ids;
    if (columns.idColumn >= 0)
        ids.reserve(rows);
    QPointer<const QAbstractItemModel> guard(source);
    for (int row = 0; row < rows; ++row) {
        const auto read = [&](int column) {
            if (!guard || column < 0)
                return QVariant();
            return source->index(row, column).data(columns.role);
        };
        bool okX = false, okY = false;
        const auto rawX = read(columns.xColumn);
        double x;
        if (rawX.userType() == QMetaType::QDateTime) {
            const auto date = rawX.toDateTime();
            okX = date.isValid();
            x = double(date.toMSecsSinceEpoch());
        } else {
            x = rawX.toDouble(&okX);
        }
        const double y = read(columns.yColumn).toDouble(&okY);
        if (!okX || !okY || !std::isfinite(x) || std::isinf(y))
            return invalid(QStringLiteral("Invalid X or Y at row %1.").arg(row));
        if (columns.idColumn >= 0) {
            const QString id = read(columns.idColumn).toString();
            if (id.isEmpty() || ids.contains(id))
                return invalid(QStringLiteral("Missing or duplicate ID at row %1.").arg(row));
            ids.insert(id);
            result.m_ids.append(id);
        }
        if (columns.labelColumn >= 0)
            result.m_labels.append(read(columns.labelColumn).toString());
        if (row && x < result.m_points.constLast().x())
            result.m_sorted = false;
        result.m_points.append(QPointF(x, y));
    }
    if (!guard || guard->rowCount() != rows)
        return invalid(QStringLiteral("The source changed while reading."));
    return result;
}

ChartDataset ChartDataset::reservedRows(int count) const
{
    ChartDataset result;
    result.m_points.reserve(count);
    if (!m_ids.isEmpty())
        result.m_ids.reserve(count);
    if (!m_labels.isEmpty())
        result.m_labels.reserve(count);
    return result;
}

void ChartDataset::appendRow(const ChartDataset& source, int row)
{
    const auto& point = source.m_points.at(row);
    if (!m_points.isEmpty() && point.x() < m_points.constLast().x())
        m_sorted = false;
    m_points.append(point);
    if (!source.m_ids.isEmpty())
        m_ids.append(source.m_ids.at(row));
    if (!source.m_labels.isEmpty())
        m_labels.append(source.m_labels.at(row));
}

ChartDataset ChartDataset::filterY(double minimum, double maximum) const
{
    if (!isValid())
        return *this;
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum > maximum)
        return invalid(QStringLiteral("Expected a finite Y interval."));
    ChartDataset result;
    for (int i = 0; i < size(); ++i) {
        const auto y = m_points.at(i).y();
        if (std::isnan(y) || (minimum <= y && y <= maximum))
            result.appendRow(*this, i);
    }
    return result;
}

ChartDataset ChartDataset::sortByX() const
{
    if (m_sorted)
        return *this;
    QVector<int> order(size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [this](int a, int b) {
        return m_points.at(a).x() < m_points.at(b).x();
    });
    auto result = reservedRows(size());
    for (const auto row : order)
        result.appendRow(*this, row);
    return result;
}

ChartDataset ChartDataset::aggregateX(double width, Reduction reduction) const
{
    if (!isValid())
        return *this;
    if (!std::isfinite(width) || width <= 0 || reduction < Mean || reduction > Count)
        return invalid(QStringLiteral("Expected a positive bin width and a valid reduction."));
    const auto sorted = sortByX();
    ChartDataset result;
    const auto bin = [&](int i) { return std::floor(sorted.m_points.at(i).x() / width); };
    for (int i = 0; i < size();) {
        const double key = bin(i);
        const double start = key * width;
        if (!std::isfinite(start))
            return invalid(QStringLiteral("X interval exceeds numeric range."));
        int n = 0;
        double value = std::numeric_limits<double>::quiet_NaN();
        do {
            const double y = sorted.m_points.at(i++).y();
            if (std::isnan(y))
                continue;
            if (++n == 1) {
                value = reduction == Count ? 1 : y;
                continue;
            }
            switch (reduction) {
            case Mean: {
                const double difference = y - value;
                value = std::isfinite(difference) ? value + difference / n : value * (double(n - 1) / n) + y / n;
                break;
            }
            case Sum:
                value += y;
                break;
            case Minimum:
                value = std::min(value, y);
                break;
            case Maximum:
                value = std::max(value, y);
                break;
            case Count:
                value = n;
                break;
            }
        } while (i < size() && bin(i) == key);
        if (n && !std::isfinite(value))
            return invalid(QStringLiteral("Aggregate exceeds numeric range."));
        result.m_points.append(QPointF(start, value));
    }
    return result;
}

void ChartDataset::sampleRun(ChartDataset& out, int first, int length, int budget) const
{
    if (length <= budget) {
        for (int i = first; i < first + length; ++i)
            out.appendRow(*this, i);
        return;
    }
    out.appendRow(*this, first);
    const int lastRow = first + length - 1;
    if (budget == 2) {
        out.appendRow(*this, lastRow);
        return;
    }
    // Shift large timestamps before scaling. Halve both operands if the full span overflows.
    double x0 = m_points.at(first).x(), x1 = x0, y0 = m_points.at(first).y(), y1 = y0;
    for (int i = first + 1; i <= lastRow; ++i) {
        const auto& point = m_points.at(i);
        x0 = std::min(x0, point.x());
        x1 = std::max(x1, point.x());
        y0 = std::min(y0, point.y());
        y1 = std::max(y1, point.y());
    }
    const auto normalize = [](double low, double high) {
        const double factor = std::isfinite(high - low) ? 1. : .5;
        const double origin = low * factor;
        const double span = low == high ? 1. : high * factor - origin;
        return [=](double value) { return (value * factor - origin) / span; };
    };
    const auto x = normalize(x0, x1), y = normalize(y0, y1);
    const auto scaled = [&](const QPointF& point) { return QPointF(x(point.x()), y(point.y())); };
    const auto boundary = [&](int i) {
        return i >= budget - 1 ? lastRow + 1 : first + 1 + int(qint64(i) * (length - 2) / (budget - 2));
    };
    for (int i = 0; i < budget - 2; ++i) {
        const int begin = boundary(i), last = boundary(i + 1), end = boundary(i + 2);
        QPointF next;
        for (int j = last; j < end; ++j)
            next += scaled(m_points.at(j));
        next /= end - last;
        const auto origin = scaled(out.m_points.constLast());
        const auto base = next - origin;
        double largest = -1;
        int chosen = begin;
        for (int j = begin; j < last; ++j) {
            const auto delta = scaled(m_points.at(j)) - origin;
            const double area = std::abs(base.x() * delta.y() - base.y() * delta.x());
            if (area > largest) {
                largest = area;
                chosen = j;
            }
        }
        out.appendRow(*this, chosen);
    }
    out.appendRow(*this, lastRow);
}

ChartDataset ChartDataset::downsample(int limit) const
{
    if (!isValid())
        return *this;
    if (limit < 3)
        return invalid(QStringLiteral("Triangle sampling needs at least three points."));
    if (size() <= limit)
        return *this;
    // Reserve each separator and both endpoints before sharing the remaining budget.
    int interior = 0;
    for (int i = 1; i < size() - 1; ++i)
        if (std::isfinite(m_points.at(i - 1).y()) && std::isfinite(m_points.at(i).y())
            && std::isfinite(m_points.at(i + 1).y()))
            ++interior;
    int extra = limit - (size() - interior);
    if (extra < 0)
        return invalid(QStringLiteral("The limit cannot preserve all gaps and endpoints."));
    auto out = reservedRows(limit);
    for (int i = 0; i < size();) {
        if (std::isnan(m_points.at(i).y())) {
            out.appendRow(*this, i++);
            continue;
        }
        const int first = i;
        while (i < size() && std::isfinite(m_points.at(i).y()))
            ++i;
        const int length = i - first;
        const int available = std::max(0, length - 2);
        const int share = interior ? int(qint64(extra) * available / interior) : 0;
        sampleRun(out, first, length, length - available + share);
        interior -= available;
        extra -= share;
    }
    return out;
}

charts::ChartData ChartDataset::toChartData(charts::ChartData::Order order) const
{
    return isValid()
        ? charts::ChartData::fromSamples(m_points, order, m_ids, m_labels)
        : charts::ChartData::invalid(m_error);
}

charts::ChartValidationResult
ChartDataset::publish(charts::ChartModel* target, quint64 expectedRevision, charts::ChartData::Order order) const
{
    using Result = charts::ChartValidationResult;
    if (!target)
        return {false, Result::InvalidData, QStringLiteral("/model"), QStringLiteral("Missing target model.")};
    if (!isValid())
        return {false, Result::InvalidData, QStringLiteral("/dataset"), m_error};
    if (target->thread() != QThread::currentThread())
        return {false, Result::WrongThread, QStringLiteral("/model"), QStringLiteral("Publish on the model thread.")};
    if (target->revision() != expectedRevision)
        return {false, Result::RevisionConflict, QStringLiteral("/revision"),
            QStringLiteral("A newer snapshot has been published.")};
    return target->replaceIfCurrent(toChartData(order), expectedRevision);
}

} // namespace fluent::charttools
