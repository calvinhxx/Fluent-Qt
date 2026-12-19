#pragma once

#include <FluentQt/FluentQt.h>
#include <FluentQt/ChartTools.h>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

class ChartOvenSample final : public QWidget {
public:
    explicit ChartOvenSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(10);
        auto* bar = new layout::FlexLayout;
        bar->setWrap(layout::FlexLayout::Wrap::Wrap);
        bar->setAlignItems(layout::FlexLayout::AlignItems::Center);
        bar->setColumnGap(16);
        bar->setRowGap(8);
        auto* enabled = new basicinput::ToggleSwitch(this);
        enabled->setObjectName("chartToolsOven");
        enabled->setAccessibleName("ChartTools for oven readings");
        enabled->setOnContent("ChartTools on");
        enabled->setOffContent("ChartTools off");
        auto* peak = new basicinput::Button("Zoom to peak", this);
        peak->setObjectName("zoomToPeak");
        auto* reset = new basicinput::Button("Reset range", this);
        reset->setObjectName("resetLinkedRange");
        bar->addWidget(enabled);
        bar->addWidget(peak);
        bar->addWidget(reset);
        body->addLayout(bar);

        auto* rows = new QStandardItemModel(this);
        rows->setHorizontalHeaderLabels({"Minute", "Temp (°C)", "Power (%)"});
        const QList<int> degrees{42, 49, 48, 56, 64, 61, 72, 76, 65, 57, 54, 48, 44};
        const QList<int> watts{36, 45, 48, 59, 65, 70, 85, 71, 58, 52, 46, 42, 38};
        for (int i = 0; i < degrees.size(); ++i)
            rows->appendRow({new QStandardItem(QString::number(i)), new QStandardItem(QString::number(degrees.at(i))),
                new QStandardItem(QString::number(watts.at(i)))});

        auto* temperature = new charts::ScatterChart(this);
        temperature->setObjectName("temperaturePlot");
        auto* power = new charts::LineChart(this);
        power->setObjectName("powerPlot");
        const auto bind = [&](charts::ChartView* view, int column, const QString& title) {
            charttools::ChartEncode fields;
            fields.yColumn = column;
            fields.idColumn = 0;
            auto* model = new charts::ChartModel(view);
            const auto data = charttools::ChartDataset::fromModel(rows, fields).sortByX();
            data.publish(model, model->revision(), charts::ChartData::SortedX);
            view->setModel(model);
            view->setTitle(title);
            view->setLegendVisible(false);
            view->setYRange(20, 100);
            view->setFixedHeight(210);
            body->addWidget(view);
        };
        bind(temperature, 1, "Temperature (°C)");
        bind(power, 2, "Heater power (%)");
        auto* grid = new collections::DataGrid(this);
        grid->setAccessibleName("Oven readings by minute");
        grid->setObjectName("ovenReadings");
        grid->setModel(rows);
        grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
        grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        grid->setFixedHeight(146);
        body->addWidget(grid);

        auto* tools = new charttools::ChartToolsSession(this);
        connect(peak, &basicinput::Button::clicked, tools, [=] { tools->brushX(temperature, 4, 10); });
        connect(reset, &basicinput::Button::clicked, this, [=] {
            temperature->resetXRange();
            power->resetXRange();
        });
        connect(enabled, &basicinput::ToggleSwitch::toggled, tools, [=](bool on) {
            peak->setEnabled(on);
            if (!on) {
                tools->deactivate();
                temperature->setAccessibleDescription({});
                return;
            }
            if (!tools->activate()) {
                enabled->setIsOn(false);
                return;
            }
            temperature->setAccessibleDescription("Limit 68 °C. Peak 76 °C at minute 7.");
            tools->linkXAxis({temperature, power});
            tools->linkSelection(temperature, grid, 0);
            tools->enableBrush(temperature);
            tools->enableBrush(power);
            tools->setVisualMap(temperature, 40, 76, QColor("#0078d4"), QColor("#d34c23"));
            tools->addThreshold(temperature, 68, "Limit · 68 °C");
            tools->addAnnotation(temperature, {7, 76}, "Peak · 76 °C");
            tools->addTrendLine(power);
        });
        enabled->setIsOn(true);
    }
};
} // namespace fluent::gallery
