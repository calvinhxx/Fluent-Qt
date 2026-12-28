#pragma once

#include <FluentQt/ChartTools.h>
#include <FluentQt/FluentQt.h>
#include <QVBoxLayout>

namespace fluent::gallery {

class ChartBookmarksSample final : public QWidget {
public:
    explicit ChartBookmarksSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(10);
        auto* bar = new layout::FlexLayout;
        bar->setWrap(layout::FlexLayout::Wrap::Wrap);
        bar->setColumnGap(8);
        bar->setRowGap(8);
        body->addLayout(bar);
        const auto action = [&](const QString& text, const QString& id) {
            auto* button = new basicinput::Button(text, this);
            button->setObjectName(id);
            bar->addWidget(button);
            return button;
        };
        auto* full = action("Overview", "bookmarkOverview");
        auto* peak = action("Peak", "bookmarkPeak");
        auto* refresh = action("Refresh data", "bookmarkRefresh");
        auto* save = action("Save my view", "bookmarkSave");
        auto* mine = action("My view", "bookmarkMine");
        mine->setEnabled(false);

        auto* chart = new charts::LineChart(this);
        chart->setObjectName("bookmarkChart");
        chart->setTitle("Chamber temperature (°C)");
        chart->setYRange(20, 100);
        chart->setFixedHeight(242);
        body->addWidget(chart);
        auto* note = new textfields::LineEdit(this);
        note->setObjectName("bookmarkNote");
        note->setAccessibleName("Bookmark note");
        note->setPlaceholderText("Add a note before saving");
        body->addWidget(note);
        auto* status = new textfields::Label(this);
        status->setObjectName("bookmarkStatus");
        status->setWordWrap(true);
        body->addWidget(status);

        auto* sensor = new charts::ChartModel(chart);
        auto* reference = new charts::ChartModel(chart);
        sensor->setName("Sensor");
        reference->setName("Reference");
        reference->setSamples({{0, 42}, {4, 52}, {7, 56}, {10, 48}}, charts::ChartData::SortedX,
            {"R0", "R4", "R7", "R10"});
        const auto publish = [sensor](bool extra) {
            const QList<int> values{42, 47, 43, 56, 49, 59, 66, 86, 69, 54, 48};
            QVector<QPointF> points;
            QStringList ids;
            for (int i = extra ? -1 : 0; i < values.size(); ++i) {
                points.append(QPointF(i, i < 0 ? 38 : values.at(i)));
                ids.append(QString("T%1").arg(i));
            }
            sensor->setSamples(points, charts::ChartData::SortedX, ids);
        };
        publish(false);
        chart->setModel(sensor);
        chart->setSeriesId(0, "sensor");
        const auto showReference = [chart, reference](bool show) {
            if (show && chart->seriesIndex("reference") < 0) {
                chart->addSeries(reference);
                chart->setSeriesId(1, "reference");
            } else if (!show) {
                chart->removeSeries(reference);
            }
        };
        auto* tools = new charttools::ChartToolsSession(this);
        if (!tools->activate()) {
            setEnabled(false);
            return;
        }
        tools->enableBrush(chart);
        showReference(true);
        tools->saveBookmark(chart, "Overview", "Compare both series");
        showReference(false);
        chart->setXRange(5, 9);
        chart->setCurrentPointById("sensor", "T7");
        tools->addThreshold(chart, 75, "Limit 75");
        tools->addAnnotation(chart, {7, 86}, "Peak 86");
        tools->saveBookmark(chart, "Peak", "Check cooling at minute 7");
        const auto describe = [=] {
            status->setText(chart->currentRow() < 0
                    ? QString("No point selected")
                    : QString("%1 · row %2").arg(chart->currentDataId()).arg(chart->currentRow() + 1));
        };
        const auto restore = [=](const QString& name) {
            // The application retains and reattaches the visible series.
            showReference(tools->bookmarkSeriesIds(chart, name).contains("reference"));
            if (!tools->restoreBookmark(chart, name)) {
                status->setText("This reading is no longer available.");
                return;
            }
            note->setText(tools->bookmarkNote(chart, name));
            describe();
        };
        connect(chart, &charts::ChartView::currentPointChanged, this, describe);
        connect(full, &basicinput::Button::clicked, this, [=] { restore("Overview"); });
        connect(peak, &basicinput::Button::clicked, this, [=] { restore("Peak"); });
        connect(mine, &basicinput::Button::clicked, this, [=] { restore("My view"); });
        connect(refresh, &basicinput::Button::clicked, this, [=] {
            publish(sensor->rowCount() == 11);
            describe();
        });
        connect(save, &basicinput::Button::clicked, this, [=] {
            const bool ok = tools->saveBookmark(chart, "My view", note->text());
            mine->setEnabled(mine->isEnabled() || ok);
            status_info::Toast::showOrUpdateToast(this, "gallery.action-feedback",
                ok ? "View saved" : "Select a sensor point with an ID",
                ok ? status_info::Toast::Success : status_info::Toast::Warning, ok ? 2200 : 4500,
                status_info::Toast::Top, QMargins(16, 50, 16, 16));
        });
        restore("Peak");
    }
};

} // namespace fluent::gallery
