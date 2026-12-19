#pragma once

#include "ChartModel.h"

namespace fluent::charts {

// Source rows stay in acquisition order, even for a non-contiguous X window.
struct ChartRows {
    static QVector<int> inWindow(const ChartData& data, double lo, double hi, int budget, bool connected);
    static bool isPublishing(const ChartModel& model) { return model.m_mutating; }
};

} // namespace fluent::charts
