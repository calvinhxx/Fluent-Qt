#pragma once
#include "../../compatibility/LibraryExport.h"
#include "ChartView.h"

namespace fluent::charts {
/**
 * @brief Line chart widget backed by a ChartModel.
 * zh_CN: 折线图控件，通过 ChartModel 提供数据。
 */
class FLUENT_QT_EXPORT LineChart : public ChartView {
    Q_OBJECT
public:
    explicit LineChart(QWidget* parent = nullptr);
};
} // namespace fluent::charts
