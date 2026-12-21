#pragma once
#include "../../compatibility/LibraryExport.h"
#include "ChartView.h"

namespace fluent::charts {
/**
 * @brief Scatter chart widget backed by a ChartModel.
 * zh_CN: 散点图控件，通过 ChartModel 提供数据。
 */
class FLUENT_QT_EXPORT ScatterChart : public ChartView {
    Q_OBJECT
public:
    explicit ScatterChart(QWidget* parent = nullptr);
};
} // namespace fluent::charts
