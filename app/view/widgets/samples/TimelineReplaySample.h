#pragma once

#include <FluentQt/FluentQt.h>
#include <QAction>
#include <QKeySequence>
#include <QStandardItemModel>
#include <algorithm>
#include <iterator>

namespace fluent::gallery {

inline QWidget* createTimelineReplay(QWidget* parent)
{
    using collections::Timeline;
    using layout::FlexLayout;
    auto* group = new QWidget(parent);
    auto* columns = new FlexLayout(group);
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setWrap(FlexLayout::Wrap::Wrap);
    columns->setJustifyContent(FlexLayout::JustifyContent::Center);
    columns->setAlignItems(FlexLayout::AlignItems::Center);
    columns->setColumnGap(32);
    columns->setRowGap(8);
    auto* timeline = new Timeline(group);
    timeline->setSelectionMode(collections::SelectionMode::Single);
    timeline->setBackgroundVisible(false);
    timeline->setBorderVisible(false);
    timeline->setProperty("fluentPreserveParentSurface", true);
    timeline->viewport()->setProperty("fluentPreserveParentSurface", true);
    timeline->setAccessibleName(QStringLiteral("Sensor events"));
    timeline->setMinimumHeight(190);
    timeline->setMaximumWidth(248);
    auto* replay = new collections::TimeScrubber(group);
    replay->setObjectName(QStringLiteral("timelineReplay"));
    replay->setMaximumWidth(448);
    replay->setDuration(30000);
    replay->setFrameStep(100);
    columns->addWidget(timeline, {1, 1, 224});
    columns->addWidget(replay, {3, 1, 304});
    auto* model = new QStandardItemModel(timeline);
    struct Event {
        QString id, name;
        int ms;
    };
    const Event events[] = {{"capture-1/fan", "Fan slowdown", 8500}, {"capture-1/hot", "Temperature warning", 18000},
        {"capture-1/ok", "Cooling restored", 26000}};
    QVector<int> times;
    for (const auto& event : events) {
        times.append(event.ms);
        auto* item = new QStandardItem(event.name);
        item->setData(event.id, Qt::UserRole);
        item->setData(Timeline::Neutral, Timeline::StatusRole);
        item->setData(QString("%1 s").arg(event.ms / 1000.0), Timeline::TimestampRole);
        model->appendRow(item);
        replay->setEventTime(event.id, event.ms);
    }
    timeline->setModel(model);
    auto locate = [replay](const QModelIndex& index) {
        if (!index.isValid())
            return;
        const auto id = index.data(Qt::UserRole).toString();
        if (!replay->seekToEvent(id)) {
            replay->setSelection(0, replay->duration());
            replay->seekToEvent(id);
        }
    };
    QObject::connect(timeline, &Timeline::clicked, replay, locate);
    auto* jump = new QAction(timeline);
    jump->setShortcuts({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter), QKeySequence(Qt::Key_Space)});
    jump->setShortcutContext(Qt::WidgetShortcut);
    timeline->addAction(jump);
    QObject::connect(jump, &QAction::triggered, replay, [timeline, locate] { locate(timeline->currentIndex()); });
    QObject::connect(replay, &collections::TimeScrubber::positionChanged, timeline,
        [timeline, model, times, active = -1](int ms) mutable {
            const int row = int(std::upper_bound(std::cbegin(times), std::cend(times), ms) - std::cbegin(times)) - 1;
            if (row == active)
                return;
            if (active >= 0)
                model->setData(model->index(active, 0), Timeline::Neutral, Timeline::StatusRole);
            active = row;
            if (row >= 0)
                model->setData(model->index(row, 0), Timeline::Active, Timeline::StatusRole);
            timeline->setCurrentIndex(model->index(row, 0));
        });
    replay->seekToEvent(QStringLiteral("capture-1/hot"));
    return group;
}

} // namespace fluent::gallery
