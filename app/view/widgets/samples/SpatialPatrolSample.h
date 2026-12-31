#pragma once

#include "SpatialInstrument.h"
#include <QAction>
#include <QKeySequence>
#include <QPainter>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

// Six five-second legs. Both projected and flat views paint the same sampled route.
// zh_CN: 六段路线，每段五秒。平面模式和透视模式使用同一份采样。
class PatrolMap final : public SpatialInstrument {
public:
    using SpatialInstrument::SpatialInstrument;

    void seek(int ms)
    {
        m_time = ms;
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        SpatialInstrument::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto& colors = themeColorsRef();
        const auto area = QRectF(rect()).adjusted(30, 28, -30, -36);
        const auto point = [&area](qreal x, qreal y) {
            return QPointF(area.left() + x * area.width(), area.top() + y * area.height());
        };
        const QPointF route[] = {point(0, 1), point(0, 0), point(.33, 0), point(.33, 1), point(.67, 1), point(.67, 0),
            point(1, 0)};
        const auto position = [&route](int ms) {
            const int leg = qMin(ms / 5000, 5);
            return route[leg] + (route[leg + 1] - route[leg]) * (ms / 5000.0 - leg);
        };
        painter.setPen(QPen(colors.strokeStrong, 2, Qt::DashLine));
        painter.drawPolyline(route, 7);
        painter.setPen(QPen(colors.accentDefault, 4, Qt::SolidLine, Qt::RoundCap));
        int tail = qMax(0, m_time - 10000);
        while (tail < m_time) {
            const int next = qMin(m_time, (tail / 5000 + 1) * 5000);
            painter.drawLine(position(tail), position(next));
            tail = next;
        }
        for (int index : {0, 2, 4, 6}) {
            const auto center = route[index];
            painter.setPen(Qt::NoPen);
            painter.setBrush(index == 4 ? colors.systemCritical : colors.textSecondary);
            painter.drawEllipse(center, 5, 5);
            painter.setPen(colors.textPrimary);
            painter.drawText(QRectF(center.x() - 26, center.y() + (index % 4 ? -24 : 7), 52, 20), Qt::AlignCenter,
                QString(QChar('A' + index / 2)));
        }
        painter.setPen(QPen(colors.bgLayer, 2));
        painter.setBrush(colors.accentDefault);
        painter.drawEllipse(position(m_time), 8, 8);
    }

private:
    int m_time = 0;
};

inline void populateSpatialPatrol(QWidget* panel, spatial::SpatialView* view)
{
    using collections::Timeline;
    auto* column = new QVBoxLayout(panel);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8);
    auto* board = new PatrolMap(view);
    board->setAccessibleName(QStringLiteral("Patrol route from A to D"));
    auto* item = view->addWidget(board, WidgetOwnership::Owned);
    item->setRotation(QVector3D(18, -12, 0));
    auto* overview = new layout::FlexLayout;
    overview->setWrap(layout::FlexLayout::Wrap::Wrap);
    overview->setAlignItems(layout::FlexLayout::AlignItems::Center);
    overview->setColumnGap(12);
    auto* events = new Timeline(panel);
    events->setSelectionMode(collections::SelectionMode::Single);
    events->setObjectName(QStringLiteral("patrolEvents"));
    events->setAccessibleName(QStringLiteral("Patrol checkpoints"));
    events->setBorderVisible(false);
    events->setBackgroundVisible(false);
    events->setMinimumHeight(244);
    overview->addWidget(view, {2, 1, 380});
    overview->addWidget(events, {1, 1, 180});
    column->addLayout(overview);
    auto* reading = new textfields::Label(panel);
    reading->setObjectName(QStringLiteral("patrolReading"));
    reading->setAlignment(Qt::AlignCenter);
    column->addWidget(reading);
    auto* chart = new charts::Sparkline(panel);
    chart->setObjectName(QStringLiteral("patrolTrend"));
    chart->setAccessibleName(QStringLiteral("Temperature by second"));
    chart->setValueSuffix(QStringLiteral(" °C"));
    chart->setFixedHeight(68);
    column->addWidget(chart);
    auto* model = new charts::ChartModel(chart);
    const QVector<int> samples{38, 40, 42, 39, 38, 40, 45, 42, 47, 50, 55, 51, 49, 47, 52, 58, 60, 64, 75, 82, 89, 83,
        77, 71, 65, 61, 58, 52, 47, 44, 40};
    QVector<QPointF> points;
    for (int i = 0; i < samples.size(); ++i)
        points.append(QPointF(i, samples.at(i)));
    model->setPoints(points);
    chart->setModel(model);
    auto* replay = new collections::TimeScrubber(panel);
    replay->setObjectName(QStringLiteral("patrolReplay"));
    replay->setDuration(30000);
    replay->setFrameStep(1000);
    column->addWidget(replay);
    auto* stops = new QStandardItemModel(events);
    const QStringList names{"A · Depart", "B · Inspect", "C · Heat alert", "D · Recovered"};
    for (int i = 0; i < names.size(); ++i) {
        auto* entry = new QStandardItem(names[i]);
        entry->setEditable(false);
        entry->setData(QString::number(i), Qt::UserRole);
        entry->setData(QStringLiteral("%1 s").arg(i * 10), Timeline::TimestampRole);
        stops->appendRow(entry);
        replay->setEventTime(QString::number(i), i * 10000);
    }
    events->setModel(stops);
    const auto locate = [replay](const QModelIndex& index) {
        if (!index.isValid())
            return;
        const auto id = index.data(Qt::UserRole).toString();
        if (!replay->seekToEvent(id)) {
            replay->setSelection(0, replay->duration());
            replay->seekToEvent(id);
        }
    };
    QObject::connect(events, &Timeline::clicked, replay, locate);
    auto* jump = new QAction(events);
    jump->setShortcuts({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter), QKeySequence(Qt::Key_Space)});
    jump->setShortcutContext(Qt::WidgetShortcut);
    events->addAction(jump);
    QObject::connect(jump, &QAction::triggered, replay, [events, locate] { locate(events->currentIndex()); });
    QObject::connect(chart, &charts::ChartView::rangeActivated, replay, [replay](int, int row, int) {
        replay->setPlaying(false);
        const int target = row * 1000;
        if (target < replay->selectionStart() || target > replay->selectionEnd())
            replay->setSelection(0, replay->duration());
        replay->setPosition(target);
    });
    QObject::connect(replay, &collections::TimeScrubber::positionChanged, board,
        [board, stops, events, reading, chart, names, samples, previous = -1](int ms) mutable {
            board->seek(ms);
            const int second = ms / 1000;
            if (second == previous)
                return;
            const int row = second / 10;
            if (previous < 0 || previous / 10 != row) {
                if (previous >= 0)
                    stops->setData(stops->index(previous / 10, 0), Timeline::Neutral, Timeline::StatusRole);
                const auto index = stops->index(row, 0);
                stops->setData(index, row == 2 ? Timeline::Warning : Timeline::Active, Timeline::StatusRole);
                events->setCurrentIndex(index);
            }
            previous = second;
            reading->setText(QStringLiteral("%1   ·   %2 °C").arg(names[row]).arg(samples[second]));
            chart->setCurrentPoint(0, second);
        });
    replay->seekToEvent(QStringLiteral("2"));
}

} // namespace fluent::gallery
