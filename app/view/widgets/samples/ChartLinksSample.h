#pragma once

#include <FluentQt/FluentQt.h>
#include <FluentQt/ChartTools.h>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

class ChartLinksSample final : public QWidget {
public:
    explicit ChartLinksSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(10);
        auto* bar = new layout::FlexLayout;
        bar->setWrap(layout::FlexLayout::Wrap::Wrap);
        bar->setAlignItems(layout::FlexLayout::AlignItems::Center);
        bar->setColumnGap(16);
        bar->setRowGap(8);
        body->addLayout(bar);
        auto* enabled = new basicinput::ToggleSwitch(this);
        enabled->setObjectName("chartToolsLinked");
        enabled->setAccessibleName("ChartTools for traffic and latency");
        enabled->setOnContent("ChartTools on");
        enabled->setOffContent("ChartTools off");
        bar->addWidget(enabled);
        auto* axis = new basicinput::CheckBox("Link X axes", this);
        auto* table = new basicinput::CheckBox("Link table", this);
        auto* brush = new basicinput::CheckBox("Brush zoom", this);
        const QList<basicinput::CheckBox*> choices{axis, table, brush};
        for (auto* choice : choices) {
            choice->setChecked(true);
            bar->addWidget(choice);
        }
        auto* rows = new QStandardItemModel(this);
        rows->setHorizontalHeaderLabels({"Minute", "Requests", "Latency (ms)"});
        const QVector<int> requests{32, 39, 35, 54, 48, 62, 79, 93, 66, 58, 55, 45, 38};
        const QVector<int> delays{18, 24, 19, 26, 39, 35, 48, 68, 74, 43, 39, 29, 22};
        for (int i = requests.size() - 1; i >= 0; --i)
            rows->appendRow({new QStandardItem(QString::number(i)), new QStandardItem(QString::number(requests.at(i))),
                new QStandardItem(QString::number(delays.at(i)))});

        auto* traffic = new charts::AreaChart(this);
        auto* latency = new charts::LineChart(this);
        traffic->setObjectName("toolsTraffic");
        latency->setObjectName("toolsLatency");
        const auto bind = [&](charts::ChartView* view, int column, const QString& title) {
            charttools::ChartEncode fields;
            fields.yColumn = column;
            fields.idColumn = 0;
            auto* model = new charts::ChartModel(view);
            charttools::ChartDataset::fromModel(rows, fields)
                .sortByX()
                .publish(model, model->revision(), charts::ChartData::SortedX);
            view->setModel(model);
            view->setTitle(title);
            view->setLegendVisible(false);
            view->setFixedHeight(220);
            body->addWidget(view);
        };
        bind(traffic, 1, "Requests per minute");
        bind(latency, 2, "Latency (ms)");
        auto* grid = new collections::DataGrid(this);
        grid->setObjectName("toolsReadings");
        grid->setAccessibleName("Server readings, newest first");
        grid->setModel(rows);
        grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
        grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        grid->setFixedHeight(146);
        body->addWidget(grid);
        auto* zoom = new basicinput::Button("Zoom to peak", this);
        zoom->setObjectName("toolsZoom");
        auto* reset = new basicinput::Button("Reset range", this);
        reset->setObjectName("toolsReset");
        bar->addWidget(zoom);
        bar->addWidget(reset);
        auto* tools = new charttools::ChartToolsSession(this);
        const auto syncAxis = [=](bool on) {
            if (on)
                tools->linkXAxis({traffic, latency});
            else
                tools->unlinkXAxis(latency);
        };
        const auto syncTable = [=](bool on) {
            if (on)
                tools->linkSelection(traffic, grid, 0);
            else
                tools->unlinkSelection(grid);
        };
        const auto syncBrush = [=](bool on) {
            tools->enableBrush(traffic, on);
            tools->enableBrush(latency, on);
            zoom->setEnabled(on);
        };
        connect(axis, &basicinput::CheckBox::toggled, tools, syncAxis);
        connect(table, &basicinput::CheckBox::toggled, tools, syncTable);
        connect(brush, &basicinput::CheckBox::toggled, tools, syncBrush);
        connect(zoom, &basicinput::Button::clicked, tools, [=] { tools->brushX(traffic, 4, 10); });
        connect(reset, &basicinput::Button::clicked, this, [=] {
            traffic->resetXRange();
            latency->resetXRange();
        });
        connect(enabled, &basicinput::ToggleSwitch::toggled, tools, [=](bool on) {
            if (on && !tools->activate()) {
                enabled->setIsOn(false);
                return;
            }
            for (auto* choice : choices)
                choice->setEnabled(on);
            if (on) {
                syncAxis(axis->isChecked());
                syncTable(table->isChecked());
                syncBrush(brush->isChecked());
            } else {
                tools->deactivate();
                zoom->setEnabled(false);
            }
        });
        enabled->setIsOn(true);
    }
};

} // namespace fluent::gallery
