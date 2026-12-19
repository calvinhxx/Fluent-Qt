#pragma once

#include <FluentQt/FluentQt.h>
#include <FluentQt/ChartTools.h>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace fluent::gallery {

class ChartMarksSample final : public QWidget {
public:
    explicit ChartMarksSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(12);
        auto* bar = new layout::FlexLayout;
        bar->setWrap(layout::FlexLayout::Wrap::Wrap);
        bar->setAlignItems(layout::FlexLayout::AlignItems::Center);
        bar->setColumnGap(16);
        bar->setRowGap(8);
        body->addLayout(bar);
        auto* enabled = new basicinput::ToggleSwitch(this);
        enabled->setObjectName("chartToolsEnabled");
        enabled->setAccessibleName("ChartTools for scatter points");
        enabled->setOnContent("ChartTools on");
        enabled->setOffContent("ChartTools off");
        bar->addWidget(enabled);
        auto* color = new basicinput::CheckBox("Color by Y", this);
        auto* limit = new basicinput::CheckBox("Threshold", this);
        auto* peak = new basicinput::CheckBox("Peak", this);
        auto* trend = new basicinput::CheckBox("Trend", this);
        const QList<basicinput::CheckBox*> choices{color, limit, peak, trend};
        for (auto* choice : choices) {
            choice->setChecked(true);
            bar->addWidget(choice);
        }

        auto* chart = new charts::ScatterChart(this);
        chart->setObjectName("chartToolsScatter");
        chart->setTitle("Cycle time (ms)");
        chart->setFixedHeight(330);
        chart->setYRange(20, 110);
        const auto add = [chart](const QString& name, const QVector<int>& values) {
            auto* model = new charts::ChartModel(chart);
            model->setName(name);
            QVector<QPointF> points;
            for (int i = 0; i < values.size(); ++i)
                points.append(QPointF(i, values.at(i)));
            model->setPoints(points);
            chart->addSeries(model);
        };
        add("Line A", {46, 52, 49, 60, 56, 67, 70, 88, 68, 72, 65, 78, 73});
        add("Line B", {35, 38, 40, 36, 43, 39, 44, 46, 41, 48, 45, 52, 49});
        body->addWidget(chart);
        auto* tools = new charttools::ChartToolsSession(this);
        const auto refresh = [=] {
            if (!tools->isActive())
                return;
            tools->clearMarks(chart);
            if (color->isChecked())
                tools->setVisualMap(chart, 40, 90, QColor("#0078d4"), QColor("#cc421a"), 0);
            if (limit->isChecked())
                tools->addThreshold(chart, 75, "Limit 75");
            if (peak->isChecked())
                tools->addAnnotation(chart, {7, 88}, "Peak 88");
            if (trend->isChecked())
                tools->addTrendLine(chart, 0);
            chart->setAccessibleDescription(QString("Line A. %1 %2")
                    .arg(limit->isChecked() ? "Limit 75 ms." : "", peak->isChecked() ? "Peak 88 ms at 7." : ""));
        };
        for (auto* choice : choices)
            connect(choice, &basicinput::CheckBox::toggled, tools, refresh);
        connect(enabled, &basicinput::ToggleSwitch::toggled, tools, [=](bool on) {
            if (on && !tools->activate()) {
                enabled->setIsOn(false);
                return;
            }
            if (!on) {
                tools->deactivate();
                chart->setAccessibleDescription({});
            }
            for (auto* choice : choices)
                choice->setEnabled(on);
            refresh();
        });
        enabled->setIsOn(true);

        auto* actions = new QHBoxLayout;
        auto* image = new basicinput::Button("Copy image", this);
        auto* data = new basicinput::Button("Copy CSV", this);
        actions->addWidget(image);
        actions->addWidget(data);
        actions->addStretch();
        body->addLayout(actions);
        const auto feedback = [this](const QString& message, bool ok) {
            using status_info::Toast;
            Toast::showOrUpdateToast(this, "gallery.action-feedback", message, ok ? Toast::Success : Toast::Warning,
                ok ? 2200 : 4500, Toast::Top, QMargins(16, 50, 16, 16));
        };
        connect(image, &basicinput::Button::clicked, chart, [chart] { chart->copyImage(2); });
        connect(data, &basicinput::Button::clicked, chart, [chart] { chart->copyData(); });
        connect(chart, &charts::ChartView::imageCopied, this, [feedback](bool ok) {
            feedback(ok ? "Image copied" : "Could not copy image. Try again.", ok);
        });
        connect(chart, &charts::ChartView::dataCopied, this, [feedback](bool ok) {
            feedback(ok ? "Data copied" : "Could not copy data. Try again.", ok);
        });
    }
};

} // namespace fluent::gallery
