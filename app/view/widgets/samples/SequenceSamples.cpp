#include "SequenceSamples.h"
#include <algorithm>
#include <iterator>
#include <QAction>
#include <QKeySequence>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include "components/basicinput/Button.h"
#include "components/collections/Timeline.h"
#include "components/collections/TimeScrubber.h"
#include "components/layout/FlexLayout.h"
#include "components/navigation/Stepper.h"
#include "components/textfields/Label.h"
#include "CollectionsSampleSupport.h"
#include "SampleBuilders.h"

namespace fluent::gallery {
namespace {
using collections::Timeline;
using layout::FlexLayout;
using navigation::Stepper;
using navigation::StepperItem;
using basicinput::Button;
using detail::flatPreviewSurface;
using samples::makeSample;
using samples::verticalGroup;

QWidget* timelineExample(QWidget* parent, Timeline::NodeAlignment alignment)
{
    auto* group = verticalGroup(parent, 12);
    group->layout()->setAlignment(Qt::AlignTop);
    auto* timeline = flatPreviewSurface(new Timeline(group));
    timeline->setObjectName(QStringLiteral("timelineExample"));
    timeline->setAccessibleName(QStringLiteral("Timeline example"));
    timeline->setNodeAlignment(alignment);
    timeline->setMinimumWidth(240);
    timeline->setMinimumHeight(320);
    timeline->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* model = new QStandardItemModel(3, 1, group);
    for (int i = 0; i < 3; ++i) {
        const auto index = model->index(i, 0);
        model->setData(index, QStringLiteral("Node %1").arg(i + 1));
        model->setData(index, QStringLiteral("Optional supporting content supplied by the application."),
            Timeline::DescriptionRole);
        model->setData(index, QStringLiteral("Time label %1").arg(i + 1), Timeline::TimestampRole);
    }
    model->setData(model->index(1, 0), Timeline::Active, Timeline::StatusRole);
    timeline->setModel(model);
    auto* change = new Button(QStringLiteral("Change node state"), group);
    change->setObjectName(QStringLiteral("timelineChangeState"));
    QObject::connect(change, &Button::clicked, model, [model] {
        const auto index = model->index(1, 0);
        const int status = model->data(index, Timeline::StatusRole).toInt();
        model->setData(index, status == Timeline::Active ? Timeline::Success : Timeline::Active, Timeline::StatusRole);
    });
    group->layout()->addWidget(timeline);
    group->layout()->addWidget(change);
    return group;
}
QWidget* stepperExample(QWidget* parent, Qt::Orientation axis)
{
    auto* group = verticalGroup(parent, 12);
    group->layout()->setAlignment(Qt::AlignTop);
    auto* stepper = new Stepper(group);
    stepper->setObjectName(QStringLiteral("stepperExample"));
    stepper->setAccessibleName(QStringLiteral("Stepper example"));
    stepper->setOrientation(axis);
    const QVector<QPair<QString, QString>> stepSpecs{
        {QStringLiteral("Account"), QStringLiteral("Basic info")},
        {QStringLiteral("Workspace"), QStringLiteral("Select tier")},
        {QStringLiteral("Billing"), QStringLiteral("Payment method")},
        {QStringLiteral("Review"), QStringLiteral("Confirm setup")},
    };
    for (int i = 0; i < stepSpecs.size(); ++i) {
        StepperItem item(stepSpecs.at(i).first, stepSpecs.at(i).second);
        if (i == 0)
            item.state = Stepper::Completed;
        if (i == 3)
            item.enabled = false;
        stepper->addItem(item);
    }
    stepper->setCurrentIndex(1);
    stepper->setMinimumWidth(240);
    stepper->setMinimumHeight(axis == Qt::Horizontal ? 120 : 280);
    // The sample accepts requests; a real application can validate first.
    // zh_CN: 示例直接接受请求；实际应用可先执行校验。
    QObject::connect(stepper, &Stepper::stepRequested, stepper, &Stepper::setCurrentIndex);
    auto* status = new textfields::Label(QStringLiteral("Current step: 2"), group);
    status->setTextColorRole(textfields::Label::TextColorRole::Primary);
    QObject::connect(stepper, &Stepper::currentIndexChanged, status, [status](int index) {
        status->setText(QStringLiteral("Current step: %1").arg(index + 1));
    });
    auto* toggle = new Button(QStringLiteral("Toggle step 2 error"), group);
    toggle->setObjectName(QStringLiteral("stepperToggleError"));
    QObject::connect(toggle, &Button::clicked, stepper, [stepper] {
        stepper->setItemState(1, stepper->itemAt(1).state == Stepper::Error ? Stepper::Pending : Stepper::Error);
    });
    group->layout()->addWidget(stepper);
    group->layout()->addWidget(status);
    group->layout()->addWidget(toggle);
    return group;
}
} // namespace

QVector<GallerySample> timelineSamples()
{
    return {
        makeSample(
            QStringLiteral("timeline-basic"), QStringLiteral("Model-backed timeline"),
            QStringLiteral("The application supplies text, time labels and node states. Click "
                           "the button to see a state transition."),
            QStringLiteral(
                "auto* timeline = new Timeline(this);\n"
                "timeline->setProperty(\"fluentPreserveParentSurface\", true);\n"
                "timeline->viewport()->setProperty(\"fluentPreserveParentSurface\", true);\n"
                "auto* model = new QStandardItemModel(3, 1, this);\n"
                "for (int i = 0; i < 3; ++i) {\n"
                "    model->setData(model->index(i, 0), QString(\"Node %1\").arg(i + 1));\n"
                "    model->setData(model->index(i, 0), \"Optional supporting content supplied "
                "by the application.\", Timeline::DescriptionRole);\n"
                "    model->setData(model->index(i, 0), QString(\"Time label %1\").arg(i + 1), "
                "Timeline::TimestampRole);\n"
                "}\n"
                "model->setData(model->index(1, 0), Timeline::Active, Timeline::StatusRole);\n"
                "timeline->setModel(model);\n"
                "connect(changeState, &Button::clicked, model, [model] {\n"
                "    const auto index = model->index(1, 0);\n"
                "    model->setData(index, model->data(index, Timeline::StatusRole).toInt() == "
                "Timeline::Active\n"
                "        ? Timeline::Success : Timeline::Active, Timeline::StatusRole);\n"
                "});\n"),
            [](QWidget* parent) { return timelineExample(parent, Timeline::Leading); }, true),
        makeSample(
            QStringLiteral("timeline-alternate"), QStringLiteral("Alternating content"),
            QStringLiteral("The same model can place content on alternating sides of the rail; "
                           "RTL mirrors its logical layout."),
            QStringLiteral(
                "auto* timeline = new Timeline(this);\n"
                "timeline->setProperty(\"fluentPreserveParentSurface\", true);\n"
                "timeline->viewport()->setProperty(\"fluentPreserveParentSurface\", true);\n"
                "auto* model = new QStandardItemModel(3, 1, this);\n"
                "for (int i = 0; i < 3; ++i) {\n"
                "    model->setData(model->index(i, 0), QString(\"Node %1\").arg(i + 1));\n"
                "    model->setData(model->index(i, 0), \"Optional supporting content supplied "
                "by the application.\", Timeline::DescriptionRole);\n"
                "    model->setData(model->index(i, 0), QString(\"Time label %1\").arg(i + 1), "
                "Timeline::TimestampRole);\n"
                "}\n"
                "model->setData(model->index(1, 0), Timeline::Active, Timeline::StatusRole);\n"
                "timeline->setModel(model);\n"
                "connect(changeState, &Button::clicked, model, [model] {\n"
                "    const auto index = model->index(1, 0);\n"
                "    model->setData(index, model->data(index, Timeline::StatusRole).toInt() == "
                "Timeline::Active\n"
                "        ? Timeline::Success : Timeline::Active, Timeline::StatusRole);\n"
                "});\n")
                + QStringLiteral("timeline->setNodeAlignment(Timeline::Alternate);\n"),
            [](QWidget* parent) { return timelineExample(parent, Timeline::Alternate); }, true),
        makeSample(
            QStringLiteral("timeline-replay"), QStringLiteral("Replay a sensor log"),
            QStringLiteral(
                "Click an event or press Enter to jump to it. Drag the lower handles to set the playback range."),
            QStringLiteral(
                "auto* panel = new QWidget(this);\n"
                "auto* columns = new FlexLayout(panel);\n"
                "columns->setContentsMargins(0, 0, 0, 0);\n"
                "columns->setWrap(FlexLayout::Wrap::Wrap);\n"
                "columns->setJustifyContent(FlexLayout::JustifyContent::Center);\n"
                "columns->setAlignItems(FlexLayout::AlignItems::Center);\n"
                "columns->setColumnGap(32);\n"
                "columns->setRowGap(8);\n"
                "auto* timeline = new Timeline(panel);\n"
                "timeline->setAccessibleName(\"Sensor events\");\n"
                "timeline->setProperty(\"fluentPreserveParentSurface\", true);\n"
                "timeline->viewport()->setProperty(\"fluentPreserveParentSurface\", true);\n"
                "timeline->setMinimumHeight(190);\n"
                "timeline->setMaximumWidth(248);\n"
                "auto* replay = new TimeScrubber(panel);\n"
                "replay->setMaximumWidth(448);\n"
                "replay->setDuration(30000);\n"
                "replay->setFrameStep(100);\n"
                "columns->addWidget(timeline, {1, 1, 224});\n"
                "columns->addWidget(replay, {3, 1, 304});\n"
                "auto* model = new QStandardItemModel(timeline);\n"
                "struct Event { QString id, name; int ms; };\n"
                "const Event events[] = {\n"
                "    {\"capture-1/fan\", \"Fan slowdown\", 8500},\n"
                "    {\"capture-1/hot\", \"Temperature warning\", 18000},\n"
                "    {\"capture-1/ok\", \"Cooling restored\", 26000}\n"
                "};\n"
                "QVector<int> times;\n"
                "for (const auto& event : events) {\n"
                "    times.append(event.ms);\n"
                "    auto* item = new QStandardItem(event.name);\n"
                "    item->setData(event.id, Qt::UserRole);\n"
                "    item->setData(Timeline::Neutral, Timeline::StatusRole);\n"
                "    item->setData(QString(\"%1 s\").arg(event.ms / 1000.0), Timeline::TimestampRole);\n"
                "    model->appendRow(item);\n"
                "    replay->setEventTime(event.id, event.ms);\n"
                "}\n"
                "timeline->setModel(model);\n"
                "auto locate = [replay](const QModelIndex& index) {\n"
                "    if (!index.isValid()) return;\n"
                "    const auto id = index.data(Qt::UserRole).toString();\n"
                "    if (!replay->seekToEvent(id)) {\n"
                "        replay->setSelection(0, replay->duration());\n"
                "        replay->seekToEvent(id);\n"
                "    }\n"
                "};\n"
                "connect(timeline, &Timeline::clicked, replay, locate);\n"
                "auto bind = [timeline](const QList<QKeySequence>& keys, auto callback) {\n"
                "    auto* action = new QAction(timeline);\n"
                "    action->setShortcuts(keys);\n"
                "    action->setShortcutContext(Qt::WidgetShortcut);\n"
                "    timeline->addAction(action);\n"
                "    connect(action, &QAction::triggered, timeline, callback);\n"
                "};\n"
                "for (int step : {-1, 1}) {\n"
                "    bind({QKeySequence(step < 0 ? Qt::Key_Up : Qt::Key_Down)}, [timeline, model, step] {\n"
                "        const int row = timeline->currentIndex().row() + step;\n"
                "        timeline->setCurrentIndex(model->index(std::clamp(row, 0, model->rowCount() - 1), 0));\n"
                "    });\n"
                "}\n"
                "bind({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter), QKeySequence(Qt::Key_Space)},\n"
                "    [timeline, locate] { locate(timeline->currentIndex()); });\n"
                "connect(replay, &TimeScrubber::positionChanged, timeline,\n"
                "    [timeline, model, times, active = -1](int ms) mutable {\n"
                "        const int row = int(std::upper_bound(std::cbegin(times), std::cend(times), ms) - std::cbegin(times)) - 1;\n"
                "        if (row == active) return;\n"
                "        if (active >= 0) model->setData(model->index(active, 0), Timeline::Neutral, Timeline::StatusRole);\n"
                "        active = row;\n"
                "        if (row >= 0) model->setData(model->index(row, 0), Timeline::Active, Timeline::StatusRole);\n"
                "        timeline->setCurrentIndex(model->index(row, 0));\n"
                "    });\n"
                "replay->seekToEvent(\"capture-1/hot\");"),
            [](QWidget* parent) {
                auto* group = new QWidget(parent);
                auto* columns = new FlexLayout(group);
                columns->setContentsMargins(0, 0, 0, 0);
                columns->setWrap(FlexLayout::Wrap::Wrap);
                columns->setJustifyContent(FlexLayout::JustifyContent::Center);
                columns->setAlignItems(FlexLayout::AlignItems::Center);
                columns->setColumnGap(32);
                columns->setRowGap(8);
                auto* timeline = flatPreviewSurface(new Timeline(group));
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
                const Event events[] = {{"capture-1/fan", "Fan slowdown", 8500},
                    {"capture-1/hot", "Temperature warning", 18000}, {"capture-1/ok", "Cooling restored", 26000}};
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
                auto bind = [timeline](const QList<QKeySequence>& keys, auto callback) {
                    auto* action = new QAction(timeline);
                    action->setShortcuts(keys);
                    action->setShortcutContext(Qt::WidgetShortcut);
                    timeline->addAction(action);
                    QObject::connect(action, &QAction::triggered, timeline, callback);
                };
                for (int step : {-1, 1}) {
                    bind({QKeySequence(step < 0 ? Qt::Key_Up : Qt::Key_Down)}, [timeline, model, step] {
                        const int row = timeline->currentIndex().row() + step;
                        timeline->setCurrentIndex(model->index(std::clamp(row, 0, model->rowCount() - 1), 0));
                    });
                }
                bind({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter), QKeySequence(Qt::Key_Space)},
                    [timeline, locate] { locate(timeline->currentIndex()); });
                QObject::connect(replay, &collections::TimeScrubber::positionChanged, timeline,
                    [timeline, model, times, active = -1](int ms) mutable {
                        const int row =
                            int(std::upper_bound(std::cbegin(times), std::cend(times), ms) - std::cbegin(times)) - 1;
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
            },
            true)};
}
QVector<GallerySample> stepperSamples()
{
    return {
        makeSample(
            QStringLiteral("stepper-horizontal"), QStringLiteral("Application-controlled steps"),
            QStringLiteral("Click a step to request navigation. Completion, errors and "
                           "availability stay independent of the current step."),
            QStringLiteral(
                "auto* stepper = new Stepper(this);\n"
                "const QVector<QPair<QString, QString>> steps{\n"
                "    {\"Account\", \"Basic info\"}, {\"Workspace\", \"Select tier\"},\n"
                "    {\"Billing\", \"Payment method\"}, {\"Review\", \"Confirm setup\"}\n"
                "};\n"
                "for (int i = 0; i < steps.size(); ++i) {\n"
                "    StepperItem item(steps[i].first, steps[i].second);\n"
                "    if (i == 0) item.state = Stepper::Completed;\n"
                "    if (i == 3) item.enabled = false;\n"
                "    stepper->addItem(item);\n"
                "}\n"
                "stepper->setCurrentIndex(1);\n"
                "connect(stepper, &Stepper::stepRequested, stepper, &Stepper::setCurrentIndex);\n"
                "connect(stepper, &Stepper::currentIndexChanged, statusLabel, [statusLabel](int i) "
                "{\n"
                "    statusLabel->setText(QString(\"Current step: %1\").arg(i + 1));\n"
                "});\n"
                "connect(toggleError, &Button::clicked, stepper, [stepper] {\n"
                "    stepper->setItemState(1, stepper->itemAt(1).state == Stepper::Error ? "
                "Stepper::Pending : Stepper::Error);\n"
                "});\n"),
            [](QWidget* parent) { return stepperExample(parent, Qt::Horizontal); }, true),
        makeSample(
            QStringLiteral("stepper-vertical"), QStringLiteral("Vertical steps"),
            QStringLiteral("The same steps use a vertical rail. Arrow keys move focus; Enter or "
                           "Space requests navigation."),
            QStringLiteral(
                "auto* stepper = new Stepper(this);\n"
                "const QVector<QPair<QString, QString>> steps{\n"
                "    {\"Account\", \"Basic info\"}, {\"Workspace\", \"Select tier\"},\n"
                "    {\"Billing\", \"Payment method\"}, {\"Review\", \"Confirm setup\"}\n"
                "};\n"
                "for (int i = 0; i < steps.size(); ++i) {\n"
                "    StepperItem item(steps[i].first, steps[i].second);\n"
                "    if (i == 0) item.state = Stepper::Completed;\n"
                "    if (i == 3) item.enabled = false;\n"
                "    stepper->addItem(item);\n"
                "}\n"
                "stepper->setCurrentIndex(1);\n"
                "connect(stepper, &Stepper::stepRequested, stepper, &Stepper::setCurrentIndex);\n"
                "connect(stepper, &Stepper::currentIndexChanged, statusLabel, [statusLabel](int i) "
                "{\n"
                "    statusLabel->setText(QString(\"Current step: %1\").arg(i + 1));\n"
                "});\n"
                "connect(toggleError, &Button::clicked, stepper, [stepper] {\n"
                "    stepper->setItemState(1, stepper->itemAt(1).state == Stepper::Error ? "
                "Stepper::Pending : Stepper::Error);\n"
                "});\n")
                + QStringLiteral("stepper->setOrientation(Qt::Vertical);\n"),
            [](QWidget* parent) { return stepperExample(parent, Qt::Vertical); }, true)};
}
} // namespace fluent::gallery
