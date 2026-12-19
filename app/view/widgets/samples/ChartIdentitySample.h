#pragma once

#include <FluentQt/FluentQt.h>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace fluent::gallery {

class ChartIdentitySample final : public QWidget {
public:
    explicit ChartIdentitySample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(12);
        m_chart = new charts::ScatterChart(this);
        m_model = new charts::ChartModel(m_chart);
        m_model->setName("Deviation");
        const QStringList ids{"PCB-041", "PCB-042", "PCB-043", "PCB-044", "PCB-045", "PCB-046"};
        m_model->setSamples({{8, 12}, {3, 24}, {6, 19}, {1, 9}, {7, 28}, {4, 16}}, charts::ChartData::InputOrder, ids,
            ids);
        m_chart->setObjectName("inspectionChart");
        m_chart->setMinimumHeight(300);
        m_chart->setModel(m_model);
        m_chart->setSeriesId(0, "inspection");
        m_chart->setXRange(0, 9);
        auto options = m_chart->option();
        options.title = "Board inspection";
        options.subtitle = "Position (mm) and deviation (µm)";
        options.legendVisible = false;
        options.autoYRange = false;
        options.maximumY = 32;
        options.valueSuffix = " µm";
        m_chart->setOption(options);
        m_chart->setCurrentPointById("inspection", "PCB-042");
        body->addWidget(m_chart);
        m_status = new textfields::Label(this);
        m_status->setObjectName("inspectionStatus");
        m_status->setWordWrap(true);
        m_status->setMinimumHeight(2 * m_status->fontMetrics().lineSpacing() + 4);
        body->addWidget(m_status);
        auto* actions = new QHBoxLayout;
        auto* refresh = new basicinput::Button("Reorder rows", this);
        refresh->setObjectName("reorderSamples");
        auto* late = new basicinput::Button("Try stale update", this);
        late->setObjectName("applyStaleSamples");
        late->setEnabled(false);
        actions->addWidget(refresh);
        actions->addWidget(late);
        actions->addStretch();
        body->addLayout(actions);
        connect(m_chart, &charts::ChartView::currentPointChanged, this, [this] { showSelection(); });
        connect(refresh, &basicinput::Button::clicked, this, [this, late] {
            m_previous = m_model->dataSnapshot();
            QVector<QPointF> points;
            QStringList ids;
            for (int i = 0; i < m_previous.size(); ++i) {
                const int row = (i + 1) % m_previous.size();
                points.append(m_previous.pointAt(row));
                ids.append(m_previous.dataId(row));
            }
            const auto next = charts::ChartData::fromSamples(points, charts::ChartData::InputOrder, ids, ids);
            const auto result = m_model->replaceIfCurrent(next, m_previous.revision());
            if (result.success) {
                late->setEnabled(true);
                showSelection();
            } else {
                m_status->setText(result.message);
            }
        });
        connect(late, &basicinput::Button::clicked, this, [this] {
            const auto result = m_model->replaceIfCurrent(m_previous, m_previous.revision());
            showSelection(result.error == charts::ChartValidationResult::RevisionConflict);
        });
        showSelection();
    }

private:
    void showSelection(bool rejected = false)
    {
        const auto selection =
            QStringLiteral("%1 · Row %2 · Revision %3")
                .arg(m_chart->currentDataId())
                .arg(m_chart->currentRow() + 1)
                .arg(m_model->revision());
        m_status->setText(rejected ? selection + QStringLiteral("\nStale update rejected") : selection);
    }

    charts::ChartModel* m_model;
    charts::ScatterChart* m_chart;
    textfields::Label* m_status;
    charts::ChartData m_previous;
};
} // namespace fluent::gallery
