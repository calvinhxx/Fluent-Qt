#pragma once

#include <FluentQt/FluentQt.h>
#include <FluentQt/ChartTools.h>
#include <QDateTime>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <cmath>
#include <limits>

namespace fluent::gallery {

class ChartDatasetSample final : public QWidget {
public:
    explicit ChartDatasetSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        using charttools::ChartDataset;
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(12);
        auto* bar = new layout::FlexLayout;
        bar->setWrap(layout::FlexLayout::Wrap::Wrap);
        bar->setAlignItems(layout::FlexLayout::AlignItems::Center);
        bar->setColumnGap(16);
        bar->setRowGap(8);
        body->addLayout(bar);
        auto* transform = new basicinput::ToggleSwitch(this);
        transform->setObjectName("toolsTransform");
        transform->setAccessibleName("Process incoming readings");
        transform->setOnContent("Processed");
        transform->setOffContent("Raw data");
        auto* operation = new basicinput::ComboBox(this);
        operation->setObjectName("toolsOperation");
        operation->setAccessibleName("Data transformation");
        operation->addItems({"Downsample to 16", "Sort by time", "Filter 40–60", "Mean per 5 min", "Sum per 5 min",
            "Min per 5 min", "Max per 5 min", "Count per 5 min"});
        operation->setCurrentIndex(0);
        bar->addWidget(transform);
        bar->addWidget(operation);

        QStandardItemModel table(60, 3);
        for (int row = 0; row < 60; ++row) {
            const int minute = row + (row % 6 == 2 ? 1 : row % 6 == 3 ? -1 : 0);
            double value = 48 + 14 * std::sin(minute * .33) + 4 * std::cos(minute * 1.4);
            if (minute == 26)
                value = std::numeric_limits<double>::quiet_NaN();
            if (minute == 42)
                value = 92;
            table.setData(table.index(row, 0), QDateTime::fromMSecsSinceEpoch(1704067200000LL + minute * 60000));
            table.setData(table.index(row, 1), value);
            table.setData(table.index(row, 2), QString::number(minute));
        }
        charttools::ChartEncode fields;
        fields.idColumn = 2;
        const auto input = ChartDataset::fromModel(&table, fields);
        const auto sorted = input.sortByX();
        auto* model = new charts::ChartModel(this);
        auto* chart = new charts::LineChart(this);
        chart->setObjectName("toolsSeries");
        chart->setModel(model);
        chart->setFixedHeight(292);
        auto options = chart->option();
        options.xAxisFormat = charts::ChartView::UtcMilliseconds;
        options.title = "Sensor readings (UTC)";
        options.legendVisible = false;
        chart->setOption(options);
        body->addWidget(chart);
        auto* summary = new textfields::Label(this);
        summary->setWordWrap(true);
        summary->setObjectName("toolsSummary");
        body->addWidget(summary);
        const auto updateSeries = [=] {
            const auto revision = model->revision();
            const bool active = transform->isOn();
            operation->setEnabled(active);
            auto output = active ? sorted : input;
            const int choice = operation->currentIndex();
            if (active && choice == 0)
                output = sorted.downsample(16);
            else if (active && choice == 2)
                output = sorted.filterY(40, 60);
            else if (active && choice >= 3) {
                const QVector<ChartDataset::Reduction> reductions{ChartDataset::Mean, ChartDataset::Sum,
                    ChartDataset::Minimum, ChartDataset::Maximum, ChartDataset::Count};
                output = sorted.aggregateX(300000, reductions.at(choice - 3));
            }
            const auto snapshot = output.toChartData(
                active ? charts::ChartData::SortedX : charts::ChartData::InputOrder);
            const auto result = model->replaceIfCurrent(snapshot, revision);
            const auto status = result.success
                ? QString("%1 input rows · %2 plotted rows · %3")
                      .arg(input.size())
                      .arg(output.size())
                      .arg(active ? operation->currentText() : QStringLiteral("Arrival order"))
                : result.message;
            summary->setText(status);
            chart->setAccessibleDescription(status);
        };
        connect(operation, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), this, updateSeries);
        connect(transform, &basicinput::ToggleSwitch::toggled, this, updateSeries);
        transform->setIsOn(true);
    }
};

} // namespace fluent::gallery
