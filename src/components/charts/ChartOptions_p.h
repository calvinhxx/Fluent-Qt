#pragma once

#include <QPointer>
#include <cmath>

namespace fluent::charts::detail {

inline bool validOptionRange(double minimum, double maximum)
{
    return std::isfinite(minimum) && std::isfinite(maximum) && minimum < maximum;
}

// A synchronous property observer can change the state or destroy the chart.
// Only the latest commit may continue sending notifications.
template <class Chart> class ChartNotifications {
public:
    ChartNotifications(Chart* chart, quint64& revision) : owner(chart), current(revision), committed(++revision) {}

    template <class Signal, class... Args> void send(bool changed, Signal signal, const Args&... args) const
    {
        if (changed && owner && current == committed)
            (owner.data()->*signal)(args...);
    }

private:
    QPointer<Chart> owner;
    const quint64& current;
    const quint64 committed;
};
} // namespace fluent::charts::detail
