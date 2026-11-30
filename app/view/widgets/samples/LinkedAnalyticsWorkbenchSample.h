#ifndef FLUENTQT_LINKEDANALYTICSWORKBENCHSAMPLE_H
#define FLUENTQT_LINKEDANALYTICSWORKBENCHSAMPLE_H

#include <FluentQt/FluentQt.h>
#include <QAbstractItemView>
#include <QBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QPointF>
#include <QResizeEvent>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QStringList>
#include <QVector>

namespace fluent::gallery {

class LinkedAnalyticsWorkbenchSample final : public layout::Card {
public:
    explicit LinkedAnalyticsWorkbenchSample(QWidget* parent = nullptr) : Card(parent)
    {
        setObjectName(QStringLiteral("linkedAnalyticsWorkbench"));
        setBorderVisible(false);
        setMaximumWidth(1080);

        m_dataset = {
            {QStringLiteral("Auth Gateway"), QStringLiteral("Americas"), 24.0, 420.0},
            {QStringLiteral("Billing API"), QStringLiteral("Americas"), 38.0, 310.0},
            {QStringLiteral("Search Edge"), QStringLiteral("Europe"), 19.0, 560.0},
            {QStringLiteral("Sync Worker"), QStringLiteral("Europe"), 44.0, 240.0},
            {QStringLiteral("Media CDN"), QStringLiteral("APAC"), 29.0, 490.0},
            {QStringLiteral("Realtime Bus"), QStringLiteral("APAC"), 15.0, 630.0},
        };

        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(16, 16, 16, 16);
        body->setSpacing(14);

        auto* toolbar = new QHBoxLayout;
        toolbar->setSpacing(10);
        m_filterCombo = new basicinput::ComboBox(this);
        m_filterCombo->setObjectName(QStringLiteral("linkedFilterCombo"));
        m_filterCombo->setAccessibleName(QStringLiteral("Region filter"));
        m_filterCombo->setFixedWidth(180);
        m_filterCombo->addItems({QStringLiteral("All regions"), QStringLiteral("Americas"), QStringLiteral("Europe"),
            QStringLiteral("APAC")});
        toolbar->addWidget(m_filterCombo);

        m_resetButton = new basicinput::Button(QStringLiteral("Reset filter"), this);
        m_resetButton->setObjectName(QStringLiteral("linkedResetFilterButton"));
        m_resetButton->setFluentStyle(basicinput::Button::Subtle);
        m_resetButton->setEnabled(false);
        toolbar->addWidget(m_resetButton);

        m_summaryLabel = new textfields::Label(this);
        m_summaryLabel->setObjectName(QStringLiteral("linkedSummaryLabel"));
        m_summaryLabel->setFluentTypography(Typography::FontRole::Caption);
        m_summaryLabel->setTextColorRole(textfields::Label::TextColorRole::Secondary);
        m_summaryLabel->setWordWrap(true);
        toolbar->addWidget(m_summaryLabel, 1);
        body->addLayout(toolbar);

        m_chartsRow = new QBoxLayout(QBoxLayout::LeftToRight);
        m_chartsRow->setSpacing(16);

        m_latencyModel = new charts::ChartModel(this);
        m_latencyModel->setName(QStringLiteral("P95 Latency"));
        m_latencyChart = new charts::ChartView(this);
        m_latencyChart->setObjectName(QStringLiteral("linkedLatencyChart"));
        m_latencyChart->setAccessibleName(QStringLiteral("P95 Latency chart"));
        m_latencyChart->setChartType(charts::ChartView::Line);
        m_latencyChart->setTitle(QStringLiteral("P95 Latency"));
        m_latencyChart->setSubtitle(QStringLiteral("Milliseconds by service"));
        m_latencyChart->setValueSuffix(QStringLiteral(" ms"));
        m_latencyChart->setFixedHeight(260);
        m_latencyChart->setModel(m_latencyModel);
        m_chartsRow->addWidget(m_latencyChart, 1);

        m_throughputModel = new charts::ChartModel(this);
        m_throughputModel->setName(QStringLiteral("Throughput"));
        m_throughputChart = new charts::ChartView(this);
        m_throughputChart->setObjectName(QStringLiteral("linkedThroughputChart"));
        m_throughputChart->setAccessibleName(QStringLiteral("Throughput chart"));
        m_throughputChart->setChartType(charts::ChartView::Bar);
        m_throughputChart->setTitle(QStringLiteral("Throughput"));
        m_throughputChart->setSubtitle(QStringLiteral("Requests per second"));
        m_throughputChart->setValueSuffix(QStringLiteral(" req/s"));
        m_throughputChart->setFixedHeight(260);
        m_throughputChart->setModel(m_throughputModel);
        m_chartsRow->addWidget(m_throughputChart, 1);
        body->addLayout(m_chartsRow);

        m_gridModel = new QStandardItemModel(this);
        m_grid = new collections::DataGrid(this);
        m_grid->setObjectName(QStringLiteral("linkedMetricsGrid"));
        m_grid->setAccessibleName(QStringLiteral("Service telemetry metrics"));
        m_grid->setModel(m_gridModel);
        m_grid->setBorderVisible(false);
        m_grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_grid->setSelectionMode(collections::SelectionMode::Single);
        m_grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_grid->setMinimumHeight(200);
        body->addWidget(m_grid, 1);

        connect(m_filterCombo, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), this, [this](int index) {
            applyFilter(index);
        });
        connect(m_resetButton, &QAbstractButton::clicked, this, [this] {
            if (m_filterCombo->currentIndex() != 0)
                m_filterCombo->setCurrentIndex(0);
            else
                syncSelectedRow(-1);
        });
        connect(m_grid->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            [this](const QModelIndex& current, const QModelIndex&) {
                syncSelectedRow(current.isValid() ? current.row() : -1);
            });
        connect(m_grid, &QAbstractItemView::clicked, this, [this](const QModelIndex& index) {
            syncSelectedRow(index.isValid() ? index.row() : -1);
        });

        auto wireChart = [this](charts::ChartView* chart) {
            connect(chart, &charts::ChartView::currentPointChanged, this, [this](int, int row) {
                syncSelectedRow(row);
            });
            connect(chart, &charts::ChartView::rangeActivated, this, [this](int, int first, int) {
                syncSelectedRow(first);
            });
        };
        wireChart(m_latencyChart);
        wireChart(m_throughputChart);

        applyFilter(0);
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        Card::resizeEvent(event);
        const bool narrow = width() < 760;
        m_chartsRow->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    }

private:
    struct ServiceMetric {
        QString service;
        QString region;
        double latencyMs = 0.0;
        double throughputRps = 0.0;
    };

    void applyFilter(int regionIndex)
    {
        m_syncing = true;
        const QString region = m_filterCombo->itemText(regionIndex);
        m_visibleIndices.clear();
        QVector<QPointF> latencyPoints;
        QVector<QPointF> throughputPoints;
        QStringList labels;

        m_gridModel->clear();
        m_gridModel->setHorizontalHeaderLabels({QStringLiteral("Service"), QStringLiteral("Region"),
            QStringLiteral("P95 Latency"), QStringLiteral("Throughput")});

        for (int i = 0; i < m_dataset.size(); ++i) {
            const auto& row = m_dataset.at(i);
            if (regionIndex > 0 && row.region != region)
                continue;
            const int x = m_visibleIndices.size();
            m_visibleIndices.append(i);
            labels.append(row.service);
            latencyPoints.append(QPointF(x, row.latencyMs));
            throughputPoints.append(QPointF(x, row.throughputRps));
            m_gridModel->appendRow({
                new QStandardItem(row.service),
                new QStandardItem(row.region),
                new QStandardItem(QStringLiteral("%1 ms").arg(qRound(row.latencyMs))),
                new QStandardItem(QStringLiteral("%1 req/s").arg(qRound(row.throughputRps))),
            });
        }
        m_grid->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_latencyModel->setPoints(latencyPoints, labels);
        m_throughputModel->setPoints(throughputPoints, labels);
        m_grid->clearSelection();
        m_grid->setCurrentIndex(QModelIndex());
        m_latencyChart->setCurrentPoint(0, -1);
        m_throughputChart->setCurrentPoint(0, -1);
        m_syncing = false;
        updateSummary(-1);
    }

    void syncSelectedRow(int row)
    {
        if (m_syncing)
            return;
        m_syncing = true;
        const int clamped = (row >= 0 && row < m_visibleIndices.size()) ? row : -1;
        if (clamped >= 0) {
            m_grid->setCurrentIndex(m_gridModel->index(clamped, 0));
            m_grid->selectRow(clamped);
        } else {
            m_grid->clearSelection();
            m_grid->setCurrentIndex(QModelIndex());
        }
        m_latencyChart->setCurrentPoint(0, clamped);
        m_throughputChart->setCurrentPoint(0, clamped);
        m_syncing = false;
        updateSummary(clamped);
    }

    void updateSummary(int row)
    {
        const bool dirty = m_filterCombo->currentIndex() != 0 || row >= 0;
        m_resetButton->setEnabled(dirty);
        if (row >= 0 && row < m_visibleIndices.size()) {
            const auto& item = m_dataset.at(m_visibleIndices.at(row));
            m_summaryLabel->setText(QStringLiteral("%1 (%2) · %3 ms · %4 req/s")
                    .arg(item.service, item.region)
                    .arg(qRound(item.latencyMs))
                    .arg(qRound(item.throughputRps)));
            return;
        }
        m_summaryLabel->setText(
            QStringLiteral("Showing %1 services · click a grid row or chart point").arg(m_visibleIndices.size()));
    }

    QVector<ServiceMetric> m_dataset;
    QVector<int> m_visibleIndices;
    bool m_syncing = false;
    basicinput::ComboBox* m_filterCombo = nullptr;
    basicinput::Button* m_resetButton = nullptr;
    textfields::Label* m_summaryLabel = nullptr;
    QBoxLayout* m_chartsRow = nullptr;
    charts::ChartModel* m_latencyModel = nullptr;
    charts::ChartModel* m_throughputModel = nullptr;
    charts::ChartView* m_latencyChart = nullptr;
    charts::ChartView* m_throughputChart = nullptr;
    QStandardItemModel* m_gridModel = nullptr;
    collections::DataGrid* m_grid = nullptr;
};

} // namespace fluent::gallery

#endif
