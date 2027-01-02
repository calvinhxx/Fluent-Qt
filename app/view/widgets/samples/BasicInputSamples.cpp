#include "view/support/GalleryToast.h"
#include "BasicInputSamples.h"
#include "InputSampleColumns.h"
#include "PreviewLinksSample.h"
#include "HitRegionsSample.h"
#include "TeamSelectionSample.h"
#include <QFile>
#include <cmath>
#include "FilesSamples.h"

#include <QBoxLayout>
#include <QLayout>
#include <QLineEdit>
#include <QPoint>
#include <QSignalBlocker>
#include <QStringList>
#include <QStringListModel>
#include <QUrl>

#include "SampleBuilders.h"
#include "compatibility/QtCompat.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/CheckBox.h"
#include "components/basicinput/ColorPicker.h"
#include "components/basicinput/ComboBox.h"
#include "components/basicinput/CompoundButton.h"
#include "components/basicinput/DropDownButton.h"
#include "components/basicinput/HyperlinkButton.h"
#include "components/basicinput/MultiSelectComboBox.h"
#include "components/basicinput/RadioButton.h"
#include "components/basicinput/RangeSlider.h"
#include "components/basicinput/RatingControl.h"
#include "components/basicinput/RepeatButton.h"
#include "components/basicinput/Slider.h"
#include "components/basicinput/SplitButton.h"
#include "components/basicinput/ToggleButton.h"
#include "components/basicinput/ToggleSplitButton.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/menus_toolbars/Menu.h"
#include "components/textfields/Label.h"
#include "components/textfields/NumberBox.h"
#include "design/Typography.h"

namespace fluent::gallery {
namespace {

using fluent::basicinput::Button;
using fluent::basicinput::CheckBox;
using fluent::basicinput::ColorPicker;
using fluent::basicinput::ComboBox;
using fluent::basicinput::CompoundButton;
using fluent::basicinput::DropDownButton;
using fluent::basicinput::HyperlinkButton;
using fluent::basicinput::MultiSelectComboBox;
using fluent::basicinput::RadioButton;
using fluent::basicinput::RangeSlider;
using fluent::basicinput::RatingControl;
using fluent::basicinput::RepeatButton;
using fluent::basicinput::Slider;
using fluent::basicinput::SplitButton;
using fluent::basicinput::ToggleButton;
using fluent::basicinput::ToggleSplitButton;
using fluent::basicinput::ToggleSwitch;
using fluent::menus_toolbars::FluentMenu;
using fluent::textfields::Label;
using fluent::textfields::NumberBox;
using samples::horizontalGroup;
using samples::makeSample;
using samples::verticalGroup;

Button* makeButton(QWidget* parent, const QString& text, Button::ButtonStyle style)
{
    auto* button = new Button(text, parent);
    button->setFluentStyle(style);
    button->setFluentSize(Button::StandardSize);
    return button;
}

Label* makeValueLabel(QWidget* parent, const QString& text)
{
    auto* label = new Label(text, parent);
    label->setFluentTypography(Typography::FontRole::Body);
    // Explicit text color role applies via the label's own stylesheet so ancestor QSS cannot override palette colors.
    // zh_CN: 指定颜色角色让标签通过自身样式表上色，避免被预览区外层样式表覆盖 palette 颜色。
    label->setTextColorRole(Label::TextColorRole::Primary);
    return label;
}

QString checkStateText(Qt::CheckState state)
{
    if (state == Qt::Checked)
        return QStringLiteral("Checked");
    if (state == Qt::PartiallyChecked)
        return QStringLiteral("Mixed");
    return QStringLiteral("Unchecked");
}

template <typename Func> void connectCheckBoxState(CheckBox* checkBox, QObject* context, Func callback)
{
    fluentConnectCheckStateChanged(checkBox, context, callback);
}

QString ratingText(double value)
{
    return value < 0.0 ? QStringLiteral("Unset") : QStringLiteral("%1 stars").arg(value, 0, 'f', 1);
}

ComboBox* makeComboBox(QWidget* parent, const QStringList& items, int currentIndex, int width = 200)
{
    auto* comboBox = new ComboBox(parent);
    comboBox->addItems(items);
    comboBox->setCurrentIndex(currentIndex);
    comboBox->setFixedWidth(width);
    return comboBox;
}

FluentMenu* makeMenu(QWidget* owner, const QString& title, const QStringList& actions)
{
    auto* menu = new FluentMenu(title, owner);
    for (const QString& action : actions)
        menu->addAction(action);
    return menu;
}

void setSwatchColor(QWidget* swatch, const QColor& color)
{
    swatch->setStyleSheet(QStringLiteral(
        "background-color: %1; border: 1px solid rgba(0, 0, 0, 48); "
        "border-radius: 6px;")
            .arg(color.name(QColor::HexArgb)));
}

QWidget* makeColorSwatch(QWidget* parent, const QColor& color)
{
    auto* swatch = new QWidget(parent);
    swatch->setFixedSize(64, 40);
    setSwatchColor(swatch, color);
    return swatch;
}

void setStableStatusWidth(Label* label, const QString& widestText)
{
    label->setMinimumWidth(label->fontMetrics().horizontalAdvance(widestText));
}

QVector<GallerySample> buttonSamples()
{
    return {
        makeSample(QStringLiteral("button-styles"), QStringLiteral("Button styles"),
            QStringLiteral("Standard, accent, and subtle styles cover neutral, primary, and "
                           "lightweight commands."),
            QStringLiteral(
                "auto* standard = new Button(\"Standard\", this);\n"
                "standard->setFluentStyle(Button::Standard);\n\n"
                "auto* accent = new Button(\"Accent\", this);\n"
                "accent->setFluentStyle(Button::Accent);\n\n"
                "auto* subtle = new Button(\"Subtle\", this);\n"
                "subtle->setFluentStyle(Button::Subtle);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                group->layout()->addWidget(makeButton(group, QStringLiteral("Standard"), Button::Standard));
                group->layout()->addWidget(makeButton(group, QStringLiteral("Accent"), Button::Accent));
                group->layout()->addWidget(makeButton(group, QStringLiteral("Subtle"), Button::Subtle));
                return group;
            }),
        makeSample(QStringLiteral("button-sizes"), QStringLiteral("Button sizes"),
            QStringLiteral("Size presets change button height and padding without changing "
                           "the command semantics."),
            QStringLiteral(
                "auto* small = new Button(\"Small\", this);\n"
                "small->setFluentSize(Button::Small);\n\n"
                "auto* standard = new Button(\"Standard\", this);\n"
                "standard->setFluentSize(Button::StandardSize);\n\n"
                "auto* large = new Button(\"Large\", this);\n"
                "large->setFluentSize(Button::Large);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* small = makeButton(group, QStringLiteral("Small"), Button::Standard);
                small->setFluentSize(Button::Small);
                auto* standard = makeButton(group, QStringLiteral("Standard"), Button::Standard);
                standard->setFluentSize(Button::StandardSize);
                auto* large = makeButton(group, QStringLiteral("Large"), Button::Standard);
                large->setFluentSize(Button::Large);
                group->layout()->addWidget(small);
                group->layout()->addWidget(standard);
                group->layout()->addWidget(large);
                return group;
            }),
        makeSample(QStringLiteral("button-icon-layouts"), QStringLiteral("Icon layouts"),
            QStringLiteral("Icon glyphs can sit before text, after text, or become the whole button content."),
            QStringLiteral(
                "auto* before = new Button(\"Icon before\", this);\n"
                "before->setFluentLayout(Button::IconBefore);\n"
                "before->setIconGlyph(Typography::Icons::Add);\n\n"
                "auto* iconOnly = new Button(QString(), this);\n"
                "iconOnly->setFluentLayout(Button::IconOnly);\n"
                "iconOnly->setIconGlyph(Typography::Icons::More);\n\n"
                "auto* after = new Button(\"Next\", this);\n"
                "after->setFluentLayout(Button::IconAfter);\n"
                "after->setIconGlyph(Typography::Icons::ChevronRight);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* before = makeButton(group, QStringLiteral("Icon before"), Button::Standard);
                before->setFluentLayout(Button::IconBefore);
                before->setIconGlyph(Typography::Icons::Add, Typography::IconSize::Standard);

                auto* iconOnly = makeButton(group, QString(), Button::Standard);
                iconOnly->setFluentLayout(Button::IconOnly);
                iconOnly->setIconGlyph(Typography::Icons::More, Typography::IconSize::Standard);
                iconOnly->setFixedSize(40, 40);

                auto* after = makeButton(group, QStringLiteral("Next"), Button::Standard);
                after->setFluentLayout(Button::IconAfter);
                after->setIconGlyph(Typography::Icons::ChevronRight, Typography::IconSize::Standard);

                group->layout()->addWidget(before);
                group->layout()->addWidget(iconOnly);
                group->layout()->addWidget(after);
                return group;
            }),
        makeSample(QStringLiteral("button-icon-above"), QStringLiteral("Icon above text"),
            QStringLiteral("Center an icon above its label. The preferred height includes both rows and their gap."),
            QStringLiteral(
                "auto* undo = new Button(\"Undo\", this);\n"
                "undo->setFluentLayout(Button::IconAbove);\n"
                "undo->setIconGlyph(Typography::Icons::Undo, Typography::IconSize::XLarge);\n\n"
                "auto* redo = new Button(\"Redo\", this);\n"
                "redo->setFluentLayout(Button::IconAbove);\n"
                "redo->setIconGlyph(Typography::Icons::Redo, Typography::IconSize::XLarge);\n"
                "redo->setEnabled(false);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* undo = new Button(QStringLiteral("Undo"), group);
                undo->setObjectName(QStringLiteral("buttonIconAboveUndo"));
                undo->setFluentLayout(Button::IconAbove);
                undo->setIconGlyph(Typography::Icons::Undo, Typography::IconSize::XLarge);
                auto* redo = new Button(QStringLiteral("Redo"), group);
                redo->setObjectName(QStringLiteral("buttonIconAboveRedo"));
                redo->setFluentLayout(Button::IconAbove);
                redo->setIconGlyph(Typography::Icons::Redo, Typography::IconSize::XLarge);
                redo->setEnabled(false);
                group->layout()->addWidget(undo);
                group->layout()->addWidget(redo);
                return group;
            }),
        makeSample(QStringLiteral("button-icon-below"), QStringLiteral("Icon below text"),
            QStringLiteral("Center an icon below its label. The preferred height includes both rows and their gap."),
            QStringLiteral(
                "auto* undo = new Button(\"Undo\", this);\n"
                "undo->setFluentLayout(Button::IconBelow);\n"
                "undo->setIconGlyph(Typography::Icons::Undo, Typography::IconSize::XLarge);\n\n"
                "auto* redo = new Button(\"Redo\", this);\n"
                "redo->setFluentLayout(Button::IconBelow);\n"
                "redo->setIconGlyph(Typography::Icons::Redo, Typography::IconSize::XLarge);\n"
                "redo->setEnabled(false);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* undo = new Button(QStringLiteral("Undo"), group);
                undo->setObjectName(QStringLiteral("buttonIconBelowUndo"));
                undo->setFluentLayout(Button::IconBelow);
                undo->setIconGlyph(Typography::Icons::Undo, Typography::IconSize::XLarge);
                auto* redo = new Button(QStringLiteral("Redo"), group);
                redo->setObjectName(QStringLiteral("buttonIconBelowRedo"));
                redo->setFluentLayout(Button::IconBelow);
                redo->setIconGlyph(Typography::Icons::Redo, Typography::IconSize::XLarge);
                redo->setEnabled(false);
                group->layout()->addWidget(undo);
                group->layout()->addWidget(redo);
                return group;
            }),
        makeSample(QStringLiteral("button-interaction-state"), QStringLiteral("Interaction state preview"),
            QStringLiteral("Hover, pressed, and disabled states are forced for review. "
                           "Use Tab to move to the Focus button and see its focus cue."),
            QStringLiteral(
                "auto* rest = new Button(\"Rest\", this);\n\n"
                "auto* hover = new Button(\"Hover\", this);\n"
                "hover->setInteractionState(Button::Hover);\n\n"
                "auto* pressed = new Button(\"Pressed\", this);\n"
                "pressed->setInteractionState(Button::Pressed);\n\n"
                "auto* focused = new Button(\"Focus\", this);\n"
                "focused->setFocusVisual(true);\n\n"
                "auto* disabled = new Button(\"Disabled\", this);\n"
                "disabled->setInteractionState(Button::Disabled);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* rest = makeButton(group, QStringLiteral("Rest"), Button::Standard);
                auto* hover = makeButton(group, QStringLiteral("Hover"), Button::Standard);
                hover->setInteractionState(Button::Hover);
                auto* pressed = makeButton(group, QStringLiteral("Pressed"), Button::Standard);
                pressed->setInteractionState(Button::Pressed);
                auto* focused = makeButton(group, QStringLiteral("Focus"), Button::Standard);
                focused->setObjectName(QStringLiteral("buttonStateFocus"));
                focused->setFocusVisual(true);
                auto* disabled = makeButton(group, QStringLiteral("Disabled"), Button::Standard);
                disabled->setInteractionState(Button::Disabled);
                group->layout()->addWidget(rest);
                group->layout()->addWidget(hover);
                group->layout()->addWidget(pressed);
                group->layout()->addWidget(focused);
                group->layout()->addWidget(disabled);
                return group;
            }),
        makeSample(QStringLiteral("button-critical-hover"), QStringLiteral("Critical hover action"),
            QStringLiteral("Critical hover uses the danger color for destructive commands "
                           "while keeping the button neutral at rest."),
            QStringLiteral(
                "auto* deleteButton = new Button(\"Delete\", this);\n"
                "deleteButton->setFluentLayout(Button::IconBefore);\n"
                "deleteButton->setIconGlyph(Typography::Icons::Delete);\n"
                "deleteButton->setCriticalOnHover(true);\n"
                "deleteButton->setInteractionState(Button::Hover);"),
            [](QWidget* parent) {
                auto* button = makeButton(parent, QStringLiteral("Delete"), Button::Standard);
                button->setFluentLayout(Button::IconBefore);
                button->setIconGlyph(Typography::Icons::Delete, Typography::IconSize::Standard);
                button->setCriticalOnHover(true);
                button->setInteractionState(Button::Hover);
                return button;
            })};
}

QVector<GallerySample> compoundButtonSamples()
{
    return {
        makeSample(QStringLiteral("compound-button-content"), QStringLiteral("Primary and secondary content"),
            QStringLiteral("A secondary line adds context without creating another interactive target."),
            QStringLiteral(
                "auto* standard = new CompoundButton(\n"
                "    \"Install update\",\n"
                "    \"Download and restart the app\",\n"
                "    this);\n"
                "standard->setFixedWidth(220);\n"
                "\n"
                "auto* accent = new CompoundButton(\n"
                "    \"Start trial\",\n"
                "    \"No payment method required\",\n"
                "    this);\n"
                "accent->setFluentStyle(Button::Accent);\n"
                "accent->setFixedWidth(220);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* standard = new CompoundButton(QStringLiteral("Install update"),
                    QStringLiteral("Download and restart the app"), group);
                standard->setFixedWidth(220);
                auto* accent = new CompoundButton(QStringLiteral("Start trial"),
                    QStringLiteral("No payment method required"), group);
                accent->setFluentStyle(Button::Accent);
                accent->setFixedWidth(220);
                group->layout()->addWidget(standard);
                group->layout()->addWidget(accent);
                return group;
            }),
        makeSample(QStringLiteral("compound-button-icon"), QStringLiteral("Icon and interaction state"),
            QStringLiteral("CompoundButton inherits Button icon layout, focus, disabled, and "
                           "pointer-state behavior."),
            QStringLiteral(
                "auto* share = new CompoundButton(\n"
                "    \"Share project\",\n"
                "    \"Invite people with a link\",\n"
                "    this);\n"
                "share->setFluentLayout(Button::IconBefore);\n"
                "share->setIconGlyph(\n"
                "    Typography::Icons::Share,\n"
                "    Typography::IconSize::Standard);\n"
                "share->setFocusVisual(true);\n"
                "share->setFixedWidth(240);\n"
                "\n"
                "auto* disabled = new CompoundButton(\n"
                "    \"Publish\",\n"
                "    \"Resolve validation errors first\",\n"
                "    this);\n"
                "disabled->setEnabled(false);\n"
                "disabled->setFixedWidth(240);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* share = new CompoundButton(QStringLiteral("Share project"),
                    QStringLiteral("Invite people with a link"), group);
                share->setFluentLayout(Button::IconBefore);
                share->setIconGlyph(Typography::Icons::Share, Typography::IconSize::Standard);
                share->setFocusVisual(true);
                share->setFixedWidth(240);

                auto* disabled = new CompoundButton(QStringLiteral("Publish"),
                    QStringLiteral("Resolve validation errors first"), group);
                disabled->setEnabled(false);
                disabled->setFixedWidth(240);
                group->layout()->addWidget(share);
                group->layout()->addWidget(disabled);
                return group;
            })};
}

QVector<GallerySample> checkBoxSamples()
{
    return {
        makeSample(QStringLiteral("checkbox-two-state"), QStringLiteral("Two-state CheckBox"),
            QStringLiteral("A two-state checkbox represents a simple on/off choice and "
                           "reports the current state."),
            QStringLiteral(
                "auto* checkBox = new CheckBox(\"Accept terms\", this);\n"
                "auto* status = new Label(\"State: Unchecked\", this);\n"
                "connect(checkBox, &CheckBox::stateChanged, status, [status](int state) {\n"
                "    status->setText(state == Qt::Checked ? \"State: Checked\" : \"State: Unchecked\");\n"
                "});\n\n"
                "auto* disabledOff = new CheckBox(\"Disabled off\", this);\n"
                "disabledOff->setEnabled(false);\n"
                "auto* disabledOn = new CheckBox(\"Disabled on\", this);\n"
                "disabledOn->setChecked(true);\n"
                "disabledOn->setEnabled(false);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* checkBox = new CheckBox(QStringLiteral("Accept terms"), group);
                checkBox->setObjectName(QStringLiteral("checkboxOption"));
                auto* status = makeValueLabel(group, QStringLiteral("State: Unchecked"));
                setStableStatusWidth(status, QStringLiteral("State: Unchecked"));
                connectCheckBoxState(checkBox, status, [status](Qt::CheckState state) {
                    status->setText(
                        state == Qt::Checked ? QStringLiteral("State: Checked") : QStringLiteral("State: Unchecked"));
                });
                group->layout()->addWidget(checkBox);
                group->layout()->addWidget(status);
                auto* disabledOff = new CheckBox(QStringLiteral("Disabled off"), group);
                disabledOff->setEnabled(false);
                auto* disabledOn = new CheckBox(QStringLiteral("Disabled on"), group);
                disabledOn->setChecked(true);
                disabledOn->setEnabled(false);
                group->layout()->addWidget(disabledOff);
                group->layout()->addWidget(disabledOn);
                return group;
            }),
        makeSample(QStringLiteral("checkbox-three-state"), QStringLiteral("Three-state CheckBox"),
            QStringLiteral("Tri-state adds a mixed state for partially selected sets."),
            QStringLiteral(
                "auto* checkBox = new CheckBox(\"Enable selected items\", this);\n"
                "checkBox->setTristate(true);\n"
                "checkBox->setCheckState(Qt::PartiallyChecked);\n"
                "auto* status = new Label(\"State: Mixed\", this);\n"
                "connect(checkBox, &CheckBox::stateChanged, status, [status](int state) {\n"
                "    status->setText(state == Qt::Checked ? \"State: Checked\"\n"
                "            : state == Qt::PartiallyChecked\n"
                "            ? \"State: Mixed\"\n"
                "            : \"State: Unchecked\");\n"
                "});"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* checkBox = new CheckBox(QStringLiteral("Enable selected items"), group);
                checkBox->setObjectName(QStringLiteral("checkboxOption"));
                checkBox->setTristate(true);
                checkBox->setCheckState(Qt::PartiallyChecked);
                auto* status = makeValueLabel(group, QStringLiteral("State: Mixed"));
                setStableStatusWidth(status, QStringLiteral("State: Unchecked"));
                connectCheckBoxState(checkBox, status, [status](Qt::CheckState state) {
                    status->setText(QStringLiteral("State: %1").arg(checkStateText(state)));
                });
                group->layout()->addWidget(checkBox);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("checkbox-select-all"), QStringLiteral("Select all pattern"),
            QStringLiteral("A parent three-state checkbox can summarize and control child selections."),
            QStringLiteral(
                "auto* selectAll = new CheckBox(\"Select all\", this);\n"
                "selectAll->setTristate(true);\n"
                "auto* mail = new CheckBox(\"Mail\", this);\n"
                "auto* calendar = new CheckBox(\"Calendar\", this);\n"
                "auto* people = new CheckBox(\"People\", this);\n"
                "\n"
                "auto updateSelectAll = [=]() {\n"
                "    const int checked = int(mail->isChecked()) + int(calendar->isChecked()) + int(people->isChecked());\n"
                "    selectAll->setCheckState(checked == 0 ? Qt::Unchecked : checked == 3 ? Qt::Checked : Qt::PartiallyChecked);\n"
                "};\n"
                "connect(selectAll, &CheckBox::clicked, this, [=]() {\n"
                "    const bool checked = selectAll->checkState() == Qt::Checked;\n"
                "    mail->setChecked(checked);\n"
                "    calendar->setChecked(checked);\n"
                "    people->setChecked(checked);\n"
                "});\n"
                "connect(mail, &CheckBox::clicked, this, updateSelectAll);\n"
                "connect(calendar, &CheckBox::clicked, this, updateSelectAll);\n"
                "connect(people, &CheckBox::clicked, this, updateSelectAll);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* selectAll = new CheckBox(QStringLiteral("Select all"), group);
                selectAll->setTristate(true);

                QWidget* children = verticalGroup(group, 4);
                children->layout()->setContentsMargins(28, 0, 0, 0);
                auto* mail = new CheckBox(QStringLiteral("Mail"), children);
                auto* calendar = new CheckBox(QStringLiteral("Calendar"), children);
                auto* people = new CheckBox(QStringLiteral("People"), children);
                mail->setChecked(true);
                calendar->setChecked(true);
                children->layout()->addWidget(mail);
                children->layout()->addWidget(calendar);
                children->layout()->addWidget(people);

                auto updateSelectAll = [selectAll, mail, calendar, people]() {
                    const int checked = int(mail->isChecked()) + int(calendar->isChecked()) + int(people->isChecked());
                    const QSignalBlocker blocker(selectAll);
                    selectAll->setCheckState(checked == 0 ? Qt::Unchecked
                            : checked == 3
                            ? Qt::Checked
                            : Qt::PartiallyChecked);
                };
                updateSelectAll();

                QObject::connect(selectAll, &CheckBox::clicked, group, [selectAll, mail, calendar, people]() {
                    const bool checked = selectAll->checkState() == Qt::Checked;
                    mail->setChecked(checked);
                    calendar->setChecked(checked);
                    people->setChecked(checked);
                });
                QObject::connect(mail, &CheckBox::clicked, group, updateSelectAll);
                QObject::connect(calendar, &CheckBox::clicked, group, updateSelectAll);
                QObject::connect(people, &CheckBox::clicked, group, updateSelectAll);

                group->layout()->addWidget(selectAll);
                group->layout()->addWidget(children);
                return group;
            }),
        makeSample(QStringLiteral("checkbox-metrics"), QStringLiteral("CheckBox metrics"),
            QStringLiteral("Box size, leading margin, text gap, and hover background can be "
                           "tuned for dense layouts."),
            QStringLiteral(
                "auto* large = new CheckBox(\"Larger box\", this);\n"
                "large->setBoxSize(24);\n\n"
                "auto* compact = new CheckBox(\"Compact spacing\", this);\n"
                "compact->setBoxSize(16);\n"
                "compact->setBoxMargin(4);\n"
                "compact->setTextGap(6);\n\n"
                "auto* hoverRow = new CheckBox(\"Hover row background\", this);\n"
                "hoverRow->setHoverBackgroundEnabled(true);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* large = new CheckBox(QStringLiteral("Larger box"), group);
                large->setBoxSize(24);
                auto* compact = new CheckBox(QStringLiteral("Compact spacing"), group);
                compact->setBoxSize(16);
                compact->setBoxMargin(4);
                compact->setTextGap(6);
                auto* hoverRow = new CheckBox(QStringLiteral("Hover row background"), group);
                hoverRow->setHoverBackgroundEnabled(true);
                hoverRow->setCheckState(Qt::Checked);
                group->layout()->addWidget(large);
                group->layout()->addWidget(compact);
                group->layout()->addWidget(hoverRow);
                return group;
            }),
        [] {
            QFile source(QStringLiteral(":/app/samples/HitRegionsSample.h"));
            source.open(QIODevice::ReadOnly);
            auto sample = makeSample(QStringLiteral("checkbox-hit-regions"), QStringLiteral("Inspect pointer regions"),
                QStringLiteral(
                    "Tint shows the pointer target. Dashes trace the label, dots mark unused space, "
                    "and stripes show an obstruction. Try clicking the last letters."),
                QString::fromUtf8(source.readAll()), createHitRegionsSample, true);
            sample.usageSnippet = QStringLiteral(
                "#include <FluentQt/Diagnostics.h>\n#include <QJsonArray>\n\n"
                "auto* check = new fluent::basicinput::CheckBox(\"Enable selected items\", this);\n"
                "// After showing the window and settling the layout:\n"
                "const auto regions = fluent::diagnostics::Inspector::hitRegions(check);\n"
                "const auto hit = regions.value(\"hit\").toArray();\n"
                "const auto missed = regions.value(\"unreachable_label\").toArray();");
            sample.sourceFiles = {
                {QStringLiteral("HitRegionsSample.h"), QStringLiteral("cpp"), sample.codeSnippet, sample.usageSnippet}};
            return sample;
        }()};
}

QVector<GallerySample> colorPickerSamples()
{
    return {
        makeSample(QStringLiteral("color-picker-rgba"), QStringLiteral("RGBA color value"),
            QStringLiteral("The picker synchronizes spectrum, channel inputs, alpha, and the QColor value."),
            QStringLiteral(
                "auto* picker = new ColorPicker(this);\n"
                "picker->setColor(QColor(0, 120, 212, 180));\n"
                "connect(picker, &ColorPicker::colorChanged,\n"
                "        this, [](const QColor& color) { /* apply color */ });"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 12);
                const QColor initial(0, 120, 212, 180);
                auto* picker = new ColorPicker(group);
                picker->setColor(initial);
                picker->setMinimumSize(420, 480);

                QWidget* statusRow = horizontalGroup(group, 10);
                auto* swatch = makeColorSwatch(statusRow, initial);
                auto* status = makeValueLabel(statusRow,
                    QStringLiteral("Color: %1").arg(initial.name(QColor::HexArgb).toUpper()));
                QObject::connect(picker, &ColorPicker::colorChanged, statusRow, [swatch, status](const QColor& color) {
                    setSwatchColor(swatch, color);
                    status->setText(QStringLiteral("Color: %1").arg(color.name(QColor::HexArgb).toUpper()));
                });
                statusRow->layout()->addWidget(swatch);
                statusRow->layout()->addWidget(status);

                group->layout()->addWidget(picker);
                group->layout()->addWidget(statusRow);
                return group;
            }),
        makeSample(QStringLiteral("color-picker-opaque"), QStringLiteral("Opaque color picker"),
            QStringLiteral("Disabling alpha hides the transparency channel while keeping "
                           "RGB and hex editing."),
            QStringLiteral(
                "auto* picker = new ColorPicker(this);\n"
                "picker->setAlphaEnabled(false);\n"
                "picker->setColor(QColor(16, 124, 16));"),
            [](QWidget* parent) {
                auto* picker = new ColorPicker(parent);
                picker->setAlphaEnabled(false);
                picker->setColor(QColor(16, 124, 16));
                picker->setMinimumSize(420, 420);
                return picker;
            })};
}

QVector<GallerySample> comboBoxSamples()
{
    return {
        makeSample(QStringLiteral("combobox-selection"), QStringLiteral("ComboBox selection"),
            QStringLiteral("Selecting an item updates the current index and current text."),
            QStringLiteral(
                "auto* comboBox = new ComboBox(this);\n"
                "comboBox->addItems({\"Blue\", \"Green\", \"Red\", \"Yellow\"});\n"
                "comboBox->setCurrentIndex(0);\n"
                "connect(comboBox, qOverload<int>(&ComboBox::currentIndexChanged),\n"
                "        this, [=](int index) {\n"
                "            status->setText(comboBox->currentText());\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* comboBox = makeComboBox(group,
                    {QStringLiteral("Blue"), QStringLiteral("Green"), QStringLiteral("Red"), QStringLiteral("Yellow")},
                    0);
                auto* status = makeValueLabel(group, QStringLiteral("Selected: Blue"));
                setStableStatusWidth(status, QStringLiteral("Selected: Yellow"));
                QObject::connect(comboBox, qOverload<int>(&ComboBox::currentIndexChanged), status,
                    [comboBox, status](int) {
                        status->setText(QStringLiteral("Selected: %1").arg(comboBox->currentText()));
                    });
                group->layout()->addWidget(comboBox);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(
            QStringLiteral("combobox-editable"), QStringLiteral("Choose a size or type your own"),
            QStringLiteral("Start with a preset, then refine the value without losing the unit."),
            QStringLiteral(
                "auto* preset = new ComboBox(this);\n"
                "auto* custom = new ComboBox(this);\n"
                "for (auto* box : {preset, custom}) {\n"
                "    box->addItems({\"8\", \"9\", \"10\", \"11\", \"12\", \"14\", \"16\"});\n"
                "    box->setEditable(true);\n"
                "    box->setTrailingText(\"pt\");\n"
                "    box->setPopupOffset(Spacing::Gap::Tight);\n"
                "    box->setInsertPolicy(QComboBox::NoInsert);\n"
                "    box->setCurrentIndex(4);\n"
                "}\n"
                "preset->setAccessibleName(\"Editable size value\");\n"
                "preset->lineEdit()->setAccessibleName(\"Editable size value\");\n"
                "custom->setAccessibleName(\"Custom size value\");\n"
                "custom->lineEdit()->setAccessibleName(\"Custom size value\");\n"
                "custom->setEditText(\"13.5\");\n\n"
                "auto* status = new Label(this);\n"
                "status->setFluentTypography(Typography::FontRole::Caption);\n"
                "status->setTextColorRole(Label::TextColorRole::Secondary);\n"
                "auto updateStatus = [preset, status](const QString& text) {\n"
                "    const bool suggested = preset->findText(\n"
                "        text, Qt::MatchFixedString | Qt::MatchCaseSensitive) >= 0;\n"
                "    status->setText(QStringLiteral(\"%1 value: %2\").arg(\n"
                "        suggested ? QStringLiteral(\"Suggested\") : QStringLiteral(\"Custom\"),\n"
                "        text.isEmpty() ? QStringLiteral(\"(empty)\") : text));\n"
                "};\n"
                "connect(preset, &QComboBox::editTextChanged, status, updateStatus);\n"
                "updateStatus(preset->currentText());"),
            [](QWidget* parent) {
                auto* group = new InputSampleColumns(parent);
                for (bool custom : {false, true}) {
                    auto* column = group->addColumn();
                    auto* label = new Label(custom ? QStringLiteral("Custom value") : QStringLiteral("Preset sizes"),
                        column);
                    label->setMinimumHeight(Typography::LineHeight::Body);
                    column->layout()->addWidget(label);
                    auto* box = new ComboBox(column);
                    box->addItems({QStringLiteral("8"), QStringLiteral("9"), QStringLiteral("10"), QStringLiteral("11"),
                        QStringLiteral("12"), QStringLiteral("14"), QStringLiteral("16")});
                    box->setObjectName(
                        custom ? QStringLiteral("galleryCustomComboBox") : QStringLiteral("galleryEditableComboBox"));
                    const QString accessible =
                        custom ? QStringLiteral("Custom size value") : QStringLiteral("Editable size value");
                    box->setAccessibleName(accessible);
                    box->setEditable(true);
                    box->setTrailingText(QStringLiteral("pt"));
                    box->setPopupOffset(::Spacing::Gap::Tight);
                    box->lineEdit()->setAccessibleName(accessible);
                    box->setInsertPolicy(QComboBox::NoInsert);
                    box->setCurrentIndex(4);
                    box->setMaximumWidth(370);
                    box->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
                    label->setBuddy(box);
                    if (custom)
                        box->setEditText(QStringLiteral("13.5"));
                    column->layout()->addWidget(box);
                    auto* status = new Label(column);
                    status->setFluentTypography(Typography::FontRole::Caption);
                    status->setTextColorRole(Label::TextColorRole::Secondary);
                    status->setWordWrap(true);
                    if (custom) {
                        status->setText(QStringLiteral(
                            "Type a value such as 13.5. The “pt” label stays separate from your input."));
                    } else {
                        status->setObjectName(QStringLiteral("galleryEditableComboBoxStatus"));
                        auto updateStatus = [box, status](const QString& text) {
                            const bool suggested = box->findText(text, Qt::MatchFixedString | Qt::MatchCaseSensitive)
                                >= 0;
                            status->setText(QStringLiteral("%1 value: %2")
                                    .arg(suggested ? QStringLiteral("Suggested") : QStringLiteral("Custom"),
                                        text.isEmpty() ? QStringLiteral("(empty)") : text));
                        };
                        QObject::connect(box, &QComboBox::editTextChanged, status, updateStatus);
                        updateStatus(box->currentText());
                    }
                    column->layout()->addWidget(status);
                }
                return group;
            },
            true),
        makeSample(QStringLiteral("combobox-many-items"), QStringLiteral("Popup with many items"),
            QStringLiteral(
                "Align the selected row with the field, or clear the checkbox to open the list above or below."),
            QStringLiteral(
                "auto* layout = new QHBoxLayout(this);\n"
                "layout->setSpacing(16);\n"
                "auto* comboBox = new ComboBox(this);\n"
                "QStringList items;\n"
                "for (int i = 1; i <= 20; ++i)\n"
                "    items << QString(\"Item %1\").arg(i);\n"
                "comboBox->addItems(items);\n"
                "comboBox->setCurrentIndex(5);\n"
                "comboBox->setFixedWidth(160);\n"
                "auto* align = new CheckBox(\"Align selected row\", this);\n"
                "connect(align, &CheckBox::toggled, comboBox, &ComboBox::setPopupAlignedToSelection);\n"
                "align->setChecked(true);\n"
                "layout->addWidget(comboBox);\n"
                "layout->addWidget(align);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 16);
                QStringList items;
                for (int i = 1; i <= 20; ++i)
                    items << QStringLiteral("Item %1").arg(i);
                auto* comboBox = makeComboBox(group, items, 5, 160);
                auto* align = new CheckBox(QStringLiteral("Align selected row"), group);
                QObject::connect(align, &CheckBox::toggled, comboBox, &ComboBox::setPopupAlignedToSelection);
                align->setChecked(true);
                group->layout()->addWidget(comboBox);
                group->layout()->addWidget(align);
                return group;
            }),
        makeSample(QStringLiteral("combobox-appearance"), QStringLiteral("Typography and chevron"),
            QStringLiteral("Font role, padding, chevron glyph, and popup offset are exposed for "
                           "compact field layouts."),
            QStringLiteral(
                "auto* comboBox = new ComboBox(this);\n"
                "comboBox->addItems({\"Compact\", \"Comfortable\", \"Spacious\"});\n"
                "comboBox->setFontRole(Typography::FontRole::Caption);\n"
                "comboBox->setContentPaddingH(12);\n"
                "comboBox->setChevronGlyph(Typography::Icons::ChevronDown);\n"
                "comboBox->setPopupOffset(8);"),
            [](QWidget* parent) {
                auto* comboBox = makeComboBox(parent,
                    {QStringLiteral("Compact"), QStringLiteral("Comfortable"), QStringLiteral("Spacious")}, 1, 180);
                comboBox->setFontRole(Typography::FontRole::Caption);
                comboBox->setContentPaddingH(12);
                comboBox->setChevronGlyph(Typography::Icons::ChevronDown);
                comboBox->setPopupOffset(8);
                return comboBox;
            })};
}

QVector<GallerySample> multiSelectComboBoxSamples()
{
    return {
        makeSample(QStringLiteral("multi-select-combobox-selection"), QStringLiteral("Select several model rows"),
            QStringLiteral("The selected rows are the value; toggling an item "
                           "keeps the dropdown open."),
            QStringLiteral(
                "auto* model = new QStringListModel(\n"
                "    {\"Design\", \"Engineering\", \"Research\", \"Support\"}, "
                "this);\n"
                "auto* box = new MultiSelectComboBox(this);\n"
                "box->setModel(model);\n"
                "box->setPlaceholderText(\"Choose teams\");\n"
                "box->setAccessibleName(\"Teams\");\n"
                "box->setSelectedRows({0, 2});\n"
                "box->setFixedWidth(280);\n\n"
                "auto* status = new Label(this);\n"
                "status->setFixedWidth(280);\n"
                "status->setWordWrap(true);\n\n"
                "auto updateStatus = [box, status] {\n"
                "    QStringList labels;\n"
                "    for (const QModelIndex& index : box->selectedIndexes())\n"
                "        labels << index.data().toString();\n"
                "    status->setText(QStringLiteral(\"Selected: %1\")\n"
                "                        .arg(labels.join(\", \")));\n"
                "};\n"
                "connect(box, &MultiSelectComboBox::selectionChanged,\n"
                "        this, [=] { updateStatus(); });\n"
                "updateStatus();"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* model = new QStringListModel(
                    {QStringLiteral("Design"), QStringLiteral("Engineering"), QStringLiteral("Research"),
                        QStringLiteral("Support")},
                    group);
                auto* box = new MultiSelectComboBox(group);
                box->setModel(model);
                box->setPlaceholderText(QStringLiteral("Choose teams"));
                box->setAccessibleName(QStringLiteral("Teams"));
                box->setSelectedRows({0, 2});
                box->setFixedWidth(280);

                auto* status = makeValueLabel(group, QString());
                status->setFixedWidth(280);
                status->setWordWrap(true);
                auto updateStatus = [box, status] {
                    QStringList labels;
                    for (const QModelIndex& index : box->selectedIndexes())
                        labels << index.data().toString();
                    status->setText(QStringLiteral("Selected: %1").arg(labels.join(QStringLiteral(", "))));
                };
                QObject::connect(box, &MultiSelectComboBox::selectionChanged, status,
                    [updateStatus](const QItemSelection&, const QItemSelection&) { updateStatus(); });
                updateStatus();

                group->layout()->addWidget(box);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("multi-select-combobox-search"), QStringLiteral("Search and filtered select all"),
            QStringLiteral("Local search narrows the popup, and Select all "
                           "affects only the filtered selectable rows."),
            QStringLiteral(
                "auto* model = new QStringListModel(\n"
                "    {\"Amsterdam\", \"Athens\", \"Berlin\", \"Boston\",\n"
                "     \"Lisbon\", \"London\", \"Paris\", \"Prague\"}, this);\n"
                "auto* box = new MultiSelectComboBox(this);\n"
                "box->setModel(model);\n"
                "box->setSearchEnabled(true);\n"
                "box->setSearchPlaceholderText(\"Filter cities\");\n"
                "box->setAccessibleName(\"Cities\");\n"
                "box->setSelectedRows({0, 2});\n"
                "connect(box, &MultiSelectComboBox::selectedCountChanged,\n"
                "        this, [=](int count) {\n"
                "            status->setText(QString(\"%1 "
                "selected\").arg(count));\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* model = new QStringListModel(
                    {QStringLiteral("Amsterdam"), QStringLiteral("Athens"), QStringLiteral("Berlin"),
                        QStringLiteral("Boston"), QStringLiteral("Lisbon"), QStringLiteral("London"),
                        QStringLiteral("Paris"), QStringLiteral("Prague")},
                    group);
                auto* box = new MultiSelectComboBox(group);
                box->setModel(model);
                box->setSearchEnabled(true);
                box->setSearchPlaceholderText(QStringLiteral("Filter cities"));
                box->setAccessibleName(QStringLiteral("Cities"));
                box->setSelectedRows({0, 2});
                box->setFixedWidth(280);

                auto* status = makeValueLabel(group, QStringLiteral("2 selected"));
                QObject::connect(box, &MultiSelectComboBox::selectedCountChanged, status, [status](int count) {
                    status->setText(QStringLiteral("%1 selected").arg(count));
                });

                group->layout()->addWidget(box);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("multi-select-combobox-model"), QStringLiteral("Caller-owned model updates"),
            QStringLiteral("Applications keep ownership of the source model and "
                           "can update its rows while the control is in use."),
            QStringLiteral(
                "auto* model = new QStringListModel(\n"
                "    {\"New York\", \"Paris\", \"Tokyo\"}, this);\n"
                "auto* box = new MultiSelectComboBox(this);\n"
                "box->setModel(model);\n"
                "box->setAccessibleName(\"Locations\");\n"
                "box->setSelectedRows({1});\n\n"
                "auto* add = new Button(\"Add Berlin\", this);\n"
                "connect(add, &Button::clicked, this, [=] {\n"
                "    model->setStringList(model->stringList() << \"Berlin\");\n"
                "    box->setSelectedRows({1, model->rowCount() - 1});\n"
                "    add->setEnabled(false);\n"
                "});"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* model = new QStringListModel(
                    {QStringLiteral("New York"), QStringLiteral("Paris"), QStringLiteral("Tokyo")}, group);
                auto* box = new MultiSelectComboBox(group);
                box->setModel(model);
                box->setAccessibleName(QStringLiteral("Locations"));
                box->setSelectedRows({1});
                box->setFixedWidth(280);

                auto* add = new Button(QStringLiteral("Add Berlin"), group);
                QObject::connect(add, &Button::clicked, group, [model, box, add] {
                    QStringList values = model->stringList();
                    values << QStringLiteral("Berlin");
                    model->setStringList(values);
                    box->setSelectedRows({1, model->rowCount() - 1});
                    add->setEnabled(false);
                });

                group->layout()->addWidget(box);
                group->layout()->addWidget(add);
                return group;
            })};
}

QVector<GallerySample> dropDownButtonSamples()
{
    return {
        makeSample(QStringLiteral("dropdown-button-menu"), QStringLiteral("DropDownButton menu"),
            QStringLiteral("A drop-down button opens a menu of related commands without "
                           "invoking a primary action."),
            QStringLiteral(
                "auto* button = new DropDownButton(\"Options\", this);\n"
                "auto* menu = new FluentMenu(\"Options\", button);\n"
                "menu->addAction(\"Edit profile\");\n"
                "menu->addAction(\"Account settings\");\n"
                "menu->addAction(\"Sign out\");\n"
                "button->setMenu(menu);"),
            [](QWidget* parent) {
                auto* button = new DropDownButton(QStringLiteral("Options"), parent);
                button->setMinimumWidth(140);
                button->setMenu(makeMenu(button, QStringLiteral("Options"),
                    {QStringLiteral("Edit profile"), QStringLiteral("Account settings"), QStringLiteral("Sign out")}));
                return button;
            }),
        makeSample(QStringLiteral("dropdown-button-accent"), QStringLiteral("Accent DropDownButton"),
            QStringLiteral("Accent style marks the menu entry as the primary command group."),
            QStringLiteral(
                "auto* button = new DropDownButton(\"Primary action\", this);\n"
                "button->setFluentStyle(Button::Accent);\n"
                "auto* menu = new FluentMenu(\"Primary action\", button);\n"
                "menu->addAction(\"Confirm selection\");\n"
                "menu->addAction(\"Review changes\");\n"
                "button->setMenu(menu);"),
            [](QWidget* parent) {
                auto* button = new DropDownButton(QStringLiteral("Primary action"), parent);
                button->setFluentStyle(Button::Accent);
                button->setMinimumWidth(168);
                button->setMenu(makeMenu(button, QStringLiteral("Primary action"),
                    {QStringLiteral("Confirm selection"), QStringLiteral("Review changes")}));
                return button;
            }),
        makeSample(QStringLiteral("dropdown-button-chevron"), QStringLiteral("Chevron glyphs"),
            QStringLiteral("Chevron glyph, size, and offset can adapt the affordance to "
                           "different command shapes."),
            QStringLiteral(
                "auto* up = new DropDownButton(\"Chevron up\", this);\n"
                "up->setChevronGlyph(Typography::Icons::ChevronUp);\n"
                "up->setChevronSize(16);\n\n"
                "auto* more = new DropDownButton(\"More actions\", this);\n"
                "more->setChevronGlyph(Typography::Icons::More);\n"
                "more->setChevronOffset(QPoint(16, 3));"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* up = new DropDownButton(QStringLiteral("Chevron up"), group);
                up->setChevronGlyph(Typography::Icons::ChevronUp);
                up->setChevronSize(16);
                up->setMinimumWidth(150);
                auto* more = new DropDownButton(QStringLiteral("More actions"), group);
                more->setChevronGlyph(Typography::Icons::More);
                more->setChevronOffset(QPoint(16, 3));
                more->setMinimumWidth(160);
                group->layout()->addWidget(up);
                group->layout()->addWidget(more);
                return group;
            }),
        makeSample(QStringLiteral("dropdown-button-icon-layout"), QStringLiteral("Icon DropDownButton"),
            QStringLiteral("The inherited Button layout controls text/icon placement while the "
                           "chevron stays reserved on the right."),
            QStringLiteral(
                "auto* iconOnly = new DropDownButton(QString(), this);\n"
                "iconOnly->setFluentLayout(Button::IconOnly);\n"
                "iconOnly->setIconGlyph(Typography::Icons::Send);\n"
                "iconOnly->setChevronOffset(QPoint(10, 0));\n\n"
                "auto* iconText = new DropDownButton(\"More actions\", this);\n"
                "iconText->setFluentLayout(Button::IconBefore);\n"
                "iconText->setIconGlyph(Typography::Icons::More);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* iconOnly = new DropDownButton(QString(), group);
                iconOnly->setFluentLayout(Button::IconOnly);
                iconOnly->setIconGlyph(Typography::Icons::Send, Typography::IconSize::Standard);
                iconOnly->setChevronOffset(QPoint(10, 0));
                iconOnly->setFixedSize(58, 34);
                auto* iconText = new DropDownButton(QStringLiteral("More actions"), group);
                iconText->setFluentLayout(Button::IconBefore);
                iconText->setIconGlyph(Typography::Icons::More, Typography::IconSize::Standard);
                iconText->setMinimumWidth(170);
                group->layout()->addWidget(iconOnly);
                group->layout()->addWidget(iconText);
                return group;
            })};
}

QVector<GallerySample> hyperlinkButtonSamples()
{
    return {
        makeSample(QStringLiteral("hyperlink-button-url"), QStringLiteral("HyperlinkButton with URL"),
            QStringLiteral("A URL-backed hyperlink opens its target when invoked."),
            QStringLiteral("auto* link = new HyperlinkButton(\"calvinhxx/Fluent-Qt\", this);\n"
                           "link->setUrl(QUrl(\"https://github.com/calvinhxx/Fluent-Qt\"));"),
            [](QWidget* parent) {
                auto* link = new HyperlinkButton(QStringLiteral("calvinhxx/Fluent-Qt"), parent);
                link->setUrl(QUrl(QStringLiteral("https://github.com/calvinhxx/Fluent-Qt")));
                return link;
            }),
        makeSample(QStringLiteral("hyperlink-button-underline"), QStringLiteral("Underline feedback"),
            QStringLiteral("Underline can stay enabled for links that need stronger affordance."),
            QStringLiteral("auto* link = new HyperlinkButton(\"Show underline\", this);\n"
                           "link->setShowUnderline(true);"),
            [](QWidget* parent) {
                auto* link = new HyperlinkButton(QStringLiteral("Show underline"), parent);
                link->setShowUnderline(true);
                return link;
            }),
        [] {
            QFile source(QStringLiteral(":/app/samples/PreviewLinksSample.h"));
            source.open(QIODevice::ReadOnly);
            auto sample = makeSample(QStringLiteral("hyperlink-button-preview-links"),
                QStringLiteral("Open a configured preview"),
                QStringLiteral(
                    "Press the sample button to switch presets. Only the links open the website. "
                    "Check three widths in Page Studio with the built-in device monitor."),
                QString::fromUtf8(source.readAll()), createPreviewLinks, true);
            sample.usageSnippet = QStringLiteral(
                "#include \"PreviewLinksSample.h\"\n\nauto* panel = fluent::gallery::createPreviewLinks(this);");
            sample.sourceFiles = {{QStringLiteral("PreviewLinksSample.h"), QStringLiteral("cpp"), sample.codeSnippet,
                sample.usageSnippet}};
            return sample;
        }()};
}

QVector<GallerySample> radioButtonSamples()
{
    return {
        makeSample(QStringLiteral("radio-button-group"), QStringLiteral("RadioButton group"),
            QStringLiteral("Sibling radio buttons are mutually exclusive and update the selected option."),
            QStringLiteral(
                "#include <FluentQt/TextFields.h>\n\n"
                "auto* low = new RadioButton(\"Low\", this);\n"
                "auto* medium = new RadioButton(\"Medium\", this);\n"
                "auto* high = new RadioButton(\"High\", this);\n"
                "medium->setChecked(true);\n"
                "auto* status = new fluent::textfields::Label(\"Selected: Medium\", this);\n"
                "status->setFluentTypography(Typography::FontRole::Body);\n"
                "status->setTextColorRole(fluent::textfields::Label::TextColorRole::Primary);\n"
                "status->setMinimumWidth(status->sizeHint().width());\n"
                "for (auto* radio : {low, medium, high}) {\n"
                "    connect(radio, &RadioButton::toggled, status, [radio, status](bool checked) {\n"
                "        if (checked)\n"
                "            status->setText(QString(\"Selected: %1\").arg(radio->text()));\n"
                "    });\n"
                "}"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* low = new RadioButton(QStringLiteral("Low"), group);
                auto* medium = new RadioButton(QStringLiteral("Medium"), group);
                auto* high = new RadioButton(QStringLiteral("High"), group);
                medium->setChecked(true);
                auto* status = makeValueLabel(group, QStringLiteral("Selected: Medium"));
                // Reserve the longest value so this centered group does not move on selection.
                // zh_CN: 为最长状态文本预留宽度，避免居中的整组控件随选择变化而横移。
                status->setMinimumWidth(status->sizeHint().width());
                auto connectStatus = [status](RadioButton* radio) {
                    QObject::connect(radio, &RadioButton::toggled, status, [radio, status](bool checked) {
                        if (checked)
                            status->setText(QStringLiteral("Selected: %1").arg(radio->text()));
                    });
                };
                connectStatus(low);
                connectStatus(medium);
                connectStatus(high);
                group->layout()->addWidget(low);
                group->layout()->addWidget(medium);
                group->layout()->addWidget(high);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("radio-button-metrics"), QStringLiteral("RadioButton metrics"),
            QStringLiteral("Circle size, text gap, and font can be tuned for dense or emphasized choices."),
            QStringLiteral(
                "auto* compact = new RadioButton(\"Compact\", this);\n"
                "compact->setCircleSize(16);\n"
                "compact->setTextGap(6);\n\n"
                "auto* large = new RadioButton(\"Large\", this);\n"
                "large->setCircleSize(24);\n"
                "large->setTextGap(12);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* compact = new RadioButton(QStringLiteral("Compact"), group);
                compact->setCircleSize(16);
                compact->setTextGap(6);
                compact->setChecked(true);
                auto* large = new RadioButton(QStringLiteral("Large"), group);
                large->setCircleSize(24);
                large->setTextGap(12);
                group->layout()->addWidget(compact);
                group->layout()->addWidget(large);
                return group;
            }),
        makeSample(QStringLiteral("radio-button-disabled"), QStringLiteral("Disabled states"),
            QStringLiteral("Disabled radios preserve checked and unchecked state while blocking interaction."),
            QStringLiteral(
                "auto* disabledOff = new RadioButton(\"Disabled off\", this);\n"
                "disabledOff->setEnabled(false);\n\n"
                "auto* disabledOn = new RadioButton(\"Disabled on\", this);\n"
                "disabledOn->setChecked(true);\n"
                "disabledOn->setEnabled(false);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 16);
                auto* disabledOff = new RadioButton(QStringLiteral("Disabled off"), group);
                disabledOff->setEnabled(false);
                auto* disabledOn = new RadioButton(QStringLiteral("Disabled on"), group);
                disabledOn->setChecked(true);
                disabledOn->setEnabled(false);
                group->layout()->addWidget(disabledOff);
                group->layout()->addWidget(disabledOn);
                return group;
            })};
}

QVector<GallerySample> ratingControlSamples()
{
    return {
        makeSample(QStringLiteral("rating-control-value"), QStringLiteral("Rating value"),
            QStringLiteral("The value signal can update both a caption and an external status label."),
            QStringLiteral(
                "auto* rating = new RatingControl(this);\n"
                "rating->setCaption(\"312 ratings\");\n"
                "connect(rating, &RatingControl::valueChanged,\n"
                "        this, [=](double value) {\n"
                "            rating->setCaption(\"Your rating\");\n"
                "            status->setText(QString(\"Value: %1\").arg(value));\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* rating = new RatingControl(group);
                rating->setCaption(QStringLiteral("312 ratings"));
                auto* status = makeValueLabel(group, QStringLiteral("Value: Unset"));
                QObject::connect(rating, &RatingControl::valueChanged, status, [rating, status](double value) {
                    rating->setCaption(QStringLiteral("Your rating"));
                    status->setText(QStringLiteral("Value: %1").arg(ratingText(value)));
                });
                group->layout()->addWidget(rating);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("rating-control-placeholder"), QStringLiteral("Placeholder value"),
            QStringLiteral("A placeholder previews a suggested rating before the user commits a value."),
            QStringLiteral(
                "auto* rating = new RatingControl(this);\n"
                "rating->setPlaceholderValue(3.5);\n"
                "rating->setCaption(\"Suggested rating\");"),
            [](QWidget* parent) {
                auto* rating = new RatingControl(parent);
                rating->setPlaceholderValue(3.5);
                rating->setCaption(QStringLiteral("Suggested rating"));
                return rating;
            }),
        makeSample(QStringLiteral("rating-control-readonly"), QStringLiteral("Read-only and disabled"),
            QStringLiteral("Read-only keeps the value visible without allowing edits; "
                           "disabled also changes the visual state."),
            QStringLiteral(
                "auto* readOnly = new RatingControl(this);\n"
                "readOnly->setValue(4.0);\n"
                "readOnly->setIsReadOnly(true);\n\n"
                "auto* disabled = new RatingControl(this);\n"
                "disabled->setValue(2.5);\n"
                "disabled->setEnabled(false);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 10);
                auto* readOnly = new RatingControl(group);
                readOnly->setValue(4.0);
                readOnly->setIsReadOnly(true);
                readOnly->setCaption(QStringLiteral("Read-only"));
                auto* disabled = new RatingControl(group);
                disabled->setValue(2.5);
                disabled->setEnabled(false);
                disabled->setCaption(QStringLiteral("Disabled"));
                group->layout()->addWidget(readOnly);
                group->layout()->addWidget(disabled);
                return group;
            }),
        makeSample(QStringLiteral("rating-control-max-size"), QStringLiteral("Max rating and star size"),
            QStringLiteral("Max rating and star size change the visible scale while "
                           "preserving the same value API."),
            QStringLiteral(
                "auto* rating = new RatingControl(this);\n"
                "rating->setMaxRating(10);\n"
                "rating->setStarSize(20);\n"
                "rating->setPlaceholderValue(7.0);"),
            [](QWidget* parent) {
                auto* rating = new RatingControl(parent);
                rating->setMaxRating(10);
                rating->setStarSize(20);
                rating->setPlaceholderValue(7.0);
                rating->setCaption(QStringLiteral("10 point scale"));
                return rating;
            })};
}

QVector<GallerySample> repeatButtonSamples()
{
    return {
        makeSample(QStringLiteral("repeat-button-counter"), QStringLiteral("RepeatButton counter"),
            QStringLiteral("Press and hold: the click signal repeats after the initial delay."),
            QStringLiteral(
                "auto* button = new RepeatButton(\"Click and hold\", this);\n"
                "auto* counter = new Label(\"Clicks: 0\", this);\n"
                "connect(button, &RepeatButton::clicked,\n"
                "        counter, [counter]() { ++count; });"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* button = new RepeatButton(QStringLiteral("Click and hold"), group);
                auto* counter = makeValueLabel(group, QStringLiteral("Clicks: 0"));
                setStableStatusWidth(counter, QStringLiteral("Clicks: 8888"));
                QObject::connect(button, &RepeatButton::clicked, counter, [counter]() {
                    const int count = counter->property("clickCount").toInt() + 1;
                    counter->setProperty("clickCount", count);
                    counter->setText(QStringLiteral("Clicks: %1").arg(count));
                });
                group->layout()->addWidget(button);
                group->layout()->addWidget(counter);
                return group;
            }),
        makeSample(QStringLiteral("repeat-button-timing"), QStringLiteral("Repeat timing"),
            QStringLiteral("Delay and interval tune when repeated clicks start and how quickly they fire."),
            QStringLiteral(
                "auto* normal = new RepeatButton(\"Normal\", this);\n"
                "normal->setDelay(300);\n"
                "normal->setInterval(100);\n\n"
                "auto* fast = new RepeatButton(\"Fast\", this);\n"
                "fast->setDelay(150);\n"
                "fast->setInterval(30);\n"
                "fast->setFluentStyle(Button::Accent);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* normal = new RepeatButton(QStringLiteral("Normal"), group);
                normal->setDelay(300);
                normal->setInterval(100);
                auto* fast = new RepeatButton(QStringLiteral("Fast"), group);
                fast->setDelay(150);
                fast->setInterval(30);
                fast->setFluentStyle(Button::Accent);
                group->layout()->addWidget(normal);
                group->layout()->addWidget(fast);
                return group;
            })};
}

QVector<GallerySample> sliderSamples()
{
    return {
        makeSample(QStringLiteral("slider-live-value"), QStringLiteral("Slider live value"),
            QStringLiteral("Drag the handle to select a value and mirror it in external UI."),
            QStringLiteral(
                "auto* slider = new Slider(Qt::Horizontal, this);\n"
                "slider->setAccessibleName(\"Value\");\n"
                "slider->setRange(0, 100);\n"
                "slider->setValue(32);\n"
                "connect(slider, &Slider::valueChanged,\n"
                "        status, [status](int value) {\n"
                "            status->setText(QString(\"Value: %1\").arg(value));\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 16);
                auto* slider = new Slider(Qt::Horizontal, group);
                slider->setAccessibleName(QStringLiteral("Value"));
                slider->setRange(0, 100);
                slider->setValue(32);
                slider->setFixedWidth(260);
                auto* status = makeValueLabel(group, QStringLiteral("Value: 32"));
                setStableStatusWidth(status, QStringLiteral("Value: 100"));
                QObject::connect(slider, &Slider::valueChanged, status, [status](int value) {
                    status->setText(QStringLiteral("Value: %1").arg(value));
                });
                group->layout()->addWidget(slider);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("slider-range-steps"), QStringLiteral("Range and steps"),
            QStringLiteral("Minimum, maximum, single step, and page step define the "
                           "slider's numeric contract."),
            QStringLiteral(
                "auto* slider = new Slider(Qt::Horizontal, this);\n"
                "slider->setRange(500, 1000);\n"
                "slider->setSingleStep(10);\n"
                "slider->setPageStep(50);\n"
                "slider->setValue(800);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 16);
                auto* slider = new Slider(Qt::Horizontal, group);
                slider->setRange(500, 1000);
                slider->setSingleStep(10);
                slider->setPageStep(50);
                slider->setValue(800);
                slider->setFixedWidth(260);
                auto* status = makeValueLabel(group, QStringLiteral("Value: 800"));
                setStableStatusWidth(status, QStringLiteral("Value: 1000"));
                QObject::connect(slider, &Slider::valueChanged, status, [status](int value) {
                    status->setText(QStringLiteral("Value: %1").arg(value));
                });
                group->layout()->addWidget(slider);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("slider-tick-marks"), QStringLiteral("Tick marks"),
            QStringLiteral("Tick interval and tick position expose discrete stops along the track."),
            QStringLiteral(
                "auto* slider = new Slider(Qt::Horizontal, this);\n"
                "slider->setRange(0, 10);\n"
                "slider->setTickInterval(1);\n"
                "slider->setTickPosition(QSlider::TicksBelow);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 16);
                auto* slider = new Slider(Qt::Horizontal, group);
                slider->setRange(0, 10);
                slider->setTickInterval(1);
                slider->setTickPosition(QSlider::TicksBelow);
                slider->setValue(4);
                slider->setFixedWidth(260);
                auto* status = makeValueLabel(group, QStringLiteral("Value: 4"));
                QObject::connect(slider, &Slider::valueChanged, status, [status](int value) {
                    status->setText(QStringLiteral("Value: %1").arg(value));
                });
                group->layout()->addWidget(slider);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("slider-vertical"), QStringLiteral("Vertical Slider"),
            QStringLiteral("Vertical orientation uses the same range and value API with a vertical track."),
            QStringLiteral(
                "auto* slider = new Slider(Qt::Vertical, this);\n"
                "slider->setRange(0, 100);\n"
                "slider->setValue(25);\n"
                "slider->setFixedHeight(160);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 20);
                auto* slider = new Slider(Qt::Vertical, group);
                slider->setRange(0, 100);
                slider->setValue(25);
                slider->setFixedHeight(160);
                auto* status = makeValueLabel(group, QStringLiteral("Value: 25"));
                setStableStatusWidth(status, QStringLiteral("Value: 100"));
                QObject::connect(slider, &Slider::valueChanged, status, [status](int value) {
                    status->setText(QStringLiteral("Value: %1").arg(value));
                });
                group->layout()->addWidget(slider);
                group->layout()->addWidget(status);
                return group;
            })};
}

QVector<GallerySample> rangeSliderSamples()
{
    return {
        makeSample(QStringLiteral("range-slider-live-values"), QStringLiteral("Range slider live values"),
            QStringLiteral("Drag either thumb to select a range and mirror both values in external UI."),
            QStringLiteral(
                "auto* layout = new QVBoxLayout(this);\n"
                "layout->setContentsMargins(0, 0, 0, 0);\n"
                "layout->setSpacing(8);\n"
                "auto* slider = new RangeSlider(Qt::Horizontal, this);\n"
                "slider->setAccessibleName(\"Price range\");\n"
                "slider->setRange(0, 100);\n"
                "slider->setValues(20, 64);\n"
                "slider->setMaximumWidth(260);\n"
                "auto* status = new Label(\"Range: 20 to 64\", this);\n"
                "layout->addWidget(slider);\n"
                "layout->addWidget(status);\n"
                "connect(slider, &RangeSlider::valuesChanged,\n"
                "        status, [status](int lower, int upper) {\n"
                "            status->setText(QString(\"Range: %1 to %2\").arg(lower).arg(upper));\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* slider = new RangeSlider(Qt::Horizontal, group);
                slider->setAccessibleName(QStringLiteral("Price range"));
                slider->setRange(0, 100);
                slider->setValues(20, 64);
                slider->setMaximumWidth(260);
                auto* status = makeValueLabel(group, QStringLiteral("Range: 20 to 64"));
                setStableStatusWidth(status, QStringLiteral("Range: 100 to 100"));
                QObject::connect(slider, &RangeSlider::valuesChanged, status, [status](int lower, int upper) {
                    status->setText(QStringLiteral("Range: %1 to %2").arg(lower).arg(upper));
                });
                group->layout()->addWidget(slider);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("range-slider-steps-minimum-range"), QStringLiteral("Steps and minimum range"),
            QStringLiteral("Ticks mark the stops, keyboard steps move the focused thumb, and a minimum range "
                           "keeps the thumbs apart."),
            QStringLiteral(
                "auto* layout = new QVBoxLayout(this);\n"
                "layout->setContentsMargins(0, 0, 0, 0);\n"
                "layout->setSpacing(8);\n"
                "auto* slider = new RangeSlider(Qt::Horizontal, this);\n"
                "slider->setRange(0, 1000);\n"
                "slider->setSingleStep(50);\n"
                "slider->setPageStep(100);\n"
                "slider->setTickInterval(100);\n"
                "slider->setTickPosition(QSlider::TicksBelow);\n"
                "slider->setMinimumRange(100);\n"
                "slider->setValues(200, 600);\n"
                "slider->setMaximumWidth(260);\n"
                "auto* status = new Label(\"Range: 200 to 600\", this);\n"
                "layout->addWidget(slider);\n"
                "layout->addWidget(status);\n"
                "connect(slider, &RangeSlider::valuesChanged,\n"
                "        status, [status](int lower, int upper) {\n"
                "            status->setText(QString(\"Range: %1 to %2\").arg(lower).arg(upper));\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* slider = new RangeSlider(Qt::Horizontal, group);
                slider->setAccessibleName(QStringLiteral("Budget"));
                slider->setRange(0, 1000);
                slider->setSingleStep(50);
                slider->setPageStep(100);
                slider->setTickInterval(100);
                slider->setTickPosition(QSlider::TicksBelow);
                slider->setMinimumRange(100);
                slider->setValues(200, 600);
                slider->setMaximumWidth(260);
                auto* status = makeValueLabel(group, QStringLiteral("Range: 200 to 600"));
                setStableStatusWidth(status, QStringLiteral("Range: 1000 to 1000"));
                QObject::connect(slider, &RangeSlider::valuesChanged, status, [status](int lower, int upper) {
                    status->setText(QStringLiteral("Range: %1 to %2").arg(lower).arg(upper));
                });
                group->layout()->addWidget(slider);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("range-slider-number-boxes"), QStringLiteral("Paired number boxes"),
            QStringLiteral("NumberBox editors and the slider update each other; typed values are clamped "
                           "so the range stays valid."),
            QStringLiteral(
                "auto* layout = new QVBoxLayout(this);\n"
                "layout->setContentsMargins(0, 0, 0, 0);\n"
                "layout->setSpacing(12);\n"
                "auto* slider = new RangeSlider(Qt::Horizontal, this);\n"
                "slider->setRange(0, 1000);\n"
                "slider->setSingleStep(10);\n"
                "slider->setValues(120, 480);\n"
                "slider->setMaximumWidth(288);\n"
                "slider->setFixedHeight(32);\n\n"
                "auto* editors = new QWidget(this);\n"
                "auto* editorLayout = new QHBoxLayout(editors);\n"
                "editorLayout->setContentsMargins(0, 0, 0, 0);\n"
                "editorLayout->setSpacing(16);\n"
                "auto makeBox = [editors](const QString& header, int value) {\n"
                "    auto* box = new NumberBox(editors);\n"
                "    box->setHeader(header);\n"
                "    box->setRange(0, 1000);\n"
                "    box->setSmallChange(10);\n"
                "    box->setLargeChange(100);\n"
                "    box->setDisplayPrecision(0);\n"
                "    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);\n"
                "    box->setFixedWidth(136);\n"
                "    box->setValue(value);\n"
                "    return box;\n"
                "};\n"
                "auto* lowerBox = makeBox(\"Minimum\", slider->lowerValue());\n"
                "auto* upperBox = makeBox(\"Maximum\", slider->upperValue());\n"
                "editorLayout->addWidget(lowerBox);\n"
                "editorLayout->addWidget(upperBox);\n"
                "layout->addWidget(slider);\n"
                "layout->addWidget(editors);\n\n"
                "connect(slider, &RangeSlider::lowerValueChanged, lowerBox,\n"
                "        [lowerBox](int value) { lowerBox->setValue(value); });\n"
                "connect(slider, &RangeSlider::upperValueChanged, upperBox,\n"
                "        [upperBox](int value) { upperBox->setValue(value); });\n"
                "connect(lowerBox, &NumberBox::valueChanged, slider,\n"
                "        [slider, lowerBox](double value) {\n"
                "            if (std::isfinite(value))\n"
                "                slider->setLowerValue(qRound(value));\n"
                "            lowerBox->setValue(slider->lowerValue());\n"
                "        });\n"
                "connect(upperBox, &NumberBox::valueChanged, slider,\n"
                "        [slider, upperBox](double value) {\n"
                "            if (std::isfinite(value))\n"
                "                slider->setUpperValue(qRound(value));\n"
                "            upperBox->setValue(slider->upperValue());\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 12);
                auto* slider = new RangeSlider(Qt::Horizontal, group);
                slider->setAccessibleName(QStringLiteral("Price range"));
                slider->setRange(0, 1000);
                slider->setSingleStep(10);
                slider->setValues(120, 480);
                slider->setMaximumWidth(288);
                slider->setFixedHeight(32);

                QWidget* editors = horizontalGroup(group, 16);
                const auto makeBox = [editors](const QString& header, int value) {
                    auto* box = new NumberBox(editors);
                    box->setHeader(header);
                    box->setRange(0, 1000);
                    box->setSmallChange(10);
                    box->setLargeChange(100);
                    box->setDisplayPrecision(0);
                    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
                    box->setFixedWidth(136);
                    box->setValue(value);
                    return box;
                };
                auto* lowerBox = makeBox(QStringLiteral("Minimum"), slider->lowerValue());
                auto* upperBox = makeBox(QStringLiteral("Maximum"), slider->upperValue());

                QObject::connect(slider, &RangeSlider::lowerValueChanged, lowerBox, [lowerBox](int value) {
                    lowerBox->setValue(value);
                });
                QObject::connect(slider, &RangeSlider::upperValueChanged, upperBox, [upperBox](int value) {
                    upperBox->setValue(value);
                });
                QObject::connect(lowerBox, &NumberBox::valueChanged, slider, [slider, lowerBox](double value) {
                    if (std::isfinite(value))
                        slider->setLowerValue(qRound(value));
                    lowerBox->setValue(slider->lowerValue());
                });
                QObject::connect(upperBox, &NumberBox::valueChanged, slider, [slider, upperBox](double value) {
                    if (std::isfinite(value))
                        slider->setUpperValue(qRound(value));
                    upperBox->setValue(slider->upperValue());
                });

                group->layout()->addWidget(slider);
                editors->layout()->addWidget(lowerBox);
                editors->layout()->addWidget(upperBox);
                group->layout()->addWidget(editors);
                return group;
            })};
}

QVector<GallerySample> splitButtonSamples()
{
    return {
        makeSample(QStringLiteral("split-button-primary-menu"), QStringLiteral("Primary action and menu"),
            QStringLiteral("The primary region invokes the default action; the secondary "
                           "region opens the menu."),
            QStringLiteral(
                "auto* button = new SplitButton(\"Choose color\", this);\n"
                "auto* menu = new FluentMenu(\"Colors\", button);\n"
                "menu->addAction(\"Red\");\n"
                "menu->addAction(\"Green\");\n"
                "menu->addAction(\"Blue\");\n"
                "button->setMenu(menu);\n"
                "connect(button, &SplitButton::clicked, button, [button] {\n"
                "    Toast::showOrUpdateToast(button, \"gallery.action-feedback\",\n"
                "        \"Primary action selected\", Toast::Informational, 2200,\n"
                "        Toast::Top, QMargins(16, 50, 16, 16));\n"
                "});\n"
                "connect(menu, &QMenu::triggered, button, [button](QAction* action) {\n"
                "    Toast::showOrUpdateToast(button, \"gallery.action-feedback\",\n"
                "        action->text() + \" selected\", Toast::Informational, 2200,\n"
                "        Toast::Top, QMargins(16, 50, 16, 16));\n"
                "});"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* button = new SplitButton(QStringLiteral("Choose color"), group);
                button->setMenu(makeMenu(button, QStringLiteral("Colors"),
                    {QStringLiteral("Red"), QStringLiteral("Green"), QStringLiteral("Blue")}));
                QObject::connect(button, &SplitButton::clicked, button, [button]() {
                    showGalleryToast(button, QStringLiteral("Primary action selected"),
                        status_info::Toast::Informational);
                });
                QObject::connect(button->menu(), &QMenu::triggered, button, [button](QAction* action) {
                    showGalleryToast(button, QStringLiteral("%1 selected").arg(action->text()),
                        status_info::Toast::Informational);
                });
                group->layout()->addWidget(button);
                return group;
            }),
        makeSample(QStringLiteral("split-button-accent"), QStringLiteral("Accent SplitButton"),
            QStringLiteral("Accent style marks the primary split action as the recommended path."),
            QStringLiteral(
                "auto* button = new SplitButton(\"Submit\", this);\n"
                "button->setFluentStyle(Button::Accent);\n"
                "auto* menu = new FluentMenu(\"Actions\", button);\n"
                "menu->addAction(\"Submit and close\");\n"
                "menu->addAction(\"Submit and notify\");\n"
                "button->setMenu(menu);"),
            [](QWidget* parent) {
                auto* button = new SplitButton(QStringLiteral("Submit"), parent);
                button->setFluentStyle(Button::Accent);
                button->setMenu(makeMenu(button, QStringLiteral("Actions"),
                    {QStringLiteral("Submit and close"), QStringLiteral("Submit and notify")}));
                return button;
            }),
        makeSample(QStringLiteral("split-button-sizes"), QStringLiteral("SplitButton sizes"),
            QStringLiteral("Split buttons inherit Button size presets and keep the secondary region stable."),
            QStringLiteral(
                "auto* small = new SplitButton(\"Small\", this);\n"
                "small->setFluentSize(Button::Small);\n\n"
                "auto* standard = new SplitButton(\"Standard\", this);\n"
                "standard->setFluentSize(Button::StandardSize);\n\n"
                "auto* large = new SplitButton(\"Large\", this);\n"
                "large->setFluentSize(Button::Large);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* small = new SplitButton(QStringLiteral("Small"), group);
                small->setFluentSize(Button::Small);
                auto* standard = new SplitButton(QStringLiteral("Standard"), group);
                standard->setFluentSize(Button::StandardSize);
                auto* large = new SplitButton(QStringLiteral("Large"), group);
                large->setFluentSize(Button::Large);
                group->layout()->addWidget(small);
                group->layout()->addWidget(standard);
                group->layout()->addWidget(large);
                return group;
            })};
}

QVector<GallerySample> toggleButtonSamples()
{
    return {
        makeSample(QStringLiteral("toggle-button-state"), QStringLiteral("ToggleButton state"),
            QStringLiteral("A toggle button keeps its checked state visible after invocation."),
            QStringLiteral(
                "auto* toggle = new ToggleButton(\"Bold\", this);\n"
                "connect(toggle, &ToggleButton::toggled,\n"
                "        status, [status](bool checked) {\n"
                "            status->setText(checked ? \"Checked\" : \"Unchecked\");\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* toggle = new ToggleButton(QStringLiteral("Bold"), group);
                auto* status = makeValueLabel(group, QStringLiteral("State: Unchecked"));
                setStableStatusWidth(status, QStringLiteral("State: Unchecked"));
                QObject::connect(toggle, &ToggleButton::toggled, status, [status](bool checked) {
                    status->setText(checked ? QStringLiteral("State: Checked") : QStringLiteral("State: Unchecked"));
                });
                group->layout()->addWidget(toggle);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("toggle-button-three-state"), QStringLiteral("Three-state ToggleButton"),
            QStringLiteral("Three-state mode cycles unchecked, checked, and mixed states."),
            QStringLiteral(
                "auto* toggle = new ToggleButton(\"Three state\", this);\n"
                "toggle->setThreeState(true);\n"
                "connect(toggle, &ToggleButton::checkStateChanged,\n"
                "        status, [status](Qt::CheckState state) {\n"
                "            const QString text = state == Qt::Checked ? \"Checked\"\n"
                "                : state == Qt::PartiallyChecked ? \"Mixed\" : \"Unchecked\";\n"
                "            status->setText(text);\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* toggle = new ToggleButton(QStringLiteral("Three state"), group);
                toggle->setThreeState(true);
                auto* status = makeValueLabel(group, QStringLiteral("State: Unchecked"));
                setStableStatusWidth(status, QStringLiteral("State: Unchecked"));
                QObject::connect(toggle, &ToggleButton::checkStateChanged, status, [status](Qt::CheckState state) {
                    status->setText(QStringLiteral("State: %1").arg(checkStateText(state)));
                });
                group->layout()->addWidget(toggle);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("toggle-button-disabled"), QStringLiteral("Disabled ToggleButton"),
            QStringLiteral("Disabled toggle buttons preserve checked and unchecked visuals "
                           "without accepting input."),
            QStringLiteral(
                "auto* off = new ToggleButton(\"Disabled off\", this);\n"
                "off->setEnabled(false);\n\n"
                "auto* on = new ToggleButton(\"Disabled on\", this);\n"
                "on->setChecked(true);\n"
                "on->setEnabled(false);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 10);
                auto* off = new ToggleButton(QStringLiteral("Disabled off"), group);
                off->setEnabled(false);
                auto* on = new ToggleButton(QStringLiteral("Disabled on"), group);
                on->setChecked(true);
                on->setEnabled(false);
                group->layout()->addWidget(off);
                group->layout()->addWidget(on);
                return group;
            })};
}

QVector<GallerySample> toggleSplitButtonSamples()
{
    return {
        makeSample(QStringLiteral("toggle-split-button-menu"), QStringLiteral("ToggleSplitButton with menu"),
            QStringLiteral("The primary region toggles selection; the secondary region opens "
                           "related choices."),
            QStringLiteral(
                "auto* button = new ToggleSplitButton(\"List options\", this);\n"
                "button->setFluentLayout(Button::IconBefore);\n"
                "button->setIconGlyph(Typography::Icons::List);\n"
                "auto* menu = new FluentMenu(\"Styles\", button);\n"
                "menu->addAction(\"None\");\n"
                "menu->addAction(\"Bulleted\");\n"
                "menu->addAction(\"Numbered\");\n"
                "button->setMenu(menu);\n"
                "connect(button, &ToggleSplitButton::toggled,\n"
                "        status, [status](bool checked) { /* show state */ });"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 12);
                auto* button = new ToggleSplitButton(QStringLiteral("List options"), group);
                button->setFluentLayout(Button::IconBefore);
                button->setIconGlyph(Typography::Icons::List, Typography::IconSize::Standard);
                button->setMinimumWidth(160);
                button->setMenu(makeMenu(button, QStringLiteral("Styles"),
                    {QStringLiteral("None"), QStringLiteral("Bulleted"), QStringLiteral("Numbered")}));
                auto* status = makeValueLabel(group, QStringLiteral("State: Unchecked"));
                setStableStatusWidth(status, QStringLiteral("State: Unchecked"));
                QObject::connect(button, &ToggleSplitButton::toggled, status, [status](bool checked) {
                    status->setText(checked ? QStringLiteral("State: Checked") : QStringLiteral("State: Unchecked"));
                });
                group->layout()->addWidget(button);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("toggle-split-button-icon-only"), QStringLiteral("Icon-only ToggleSplitButton"),
            QStringLiteral("Icon-only layout keeps compact tool commands selectable "
                           "while preserving the split menu affordance."),
            QStringLiteral(
                "auto* button = new ToggleSplitButton(QString(), this);\n"
                "button->setFluentLayout(Button::IconOnly);\n"
                "button->setIconGlyph(Typography::Icons::Settings);\n"
                "button->setFixedSize(64, 34);"),
            [](QWidget* parent) {
                auto* button = new ToggleSplitButton(QString(), parent);
                button->setFluentLayout(Button::IconOnly);
                button->setIconGlyph(Typography::Icons::Settings, Typography::IconSize::Standard);
                button->setFixedSize(64, 34);
                return button;
            })};
}

QVector<GallerySample> toggleSwitchSamples()
{
    return {
        makeSample(QStringLiteral("toggle-switch-state"), QStringLiteral("ToggleSwitch state"),
            QStringLiteral("The toggled signal mirrors the on/off state into surrounding UI."),
            QStringLiteral(
                "auto* toggle = new ToggleSwitch(this);\n"
                "toggle->setOnContent(\"On\");\n"
                "toggle->setOffContent(\"Off\");\n"
                "toggle->setAccessibleName(\"Feature toggle\");\n"
                "auto* status = new Label(\"State: Off\", this);\n"
                "connect(toggle, &ToggleSwitch::toggled,\n"
                "        status, [status](bool on) {\n"
                "            status->setText(on ? \"State: On\" : \"State: Off\");\n"
                "        });"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 8);
                auto* toggle = new ToggleSwitch(group);
                toggle->setOnContent(QStringLiteral("On"));
                toggle->setOffContent(QStringLiteral("Off"));
                toggle->setAccessibleName(QStringLiteral("Feature toggle"));
                auto* status = makeValueLabel(group, QStringLiteral("State: Off"));
                setStableStatusWidth(status, QStringLiteral("State: Off"));
                QObject::connect(toggle, &ToggleSwitch::toggled, status, [status](bool on) {
                    status->setText(on ? QStringLiteral("State: On") : QStringLiteral("State: Off"));
                });
                group->layout()->addWidget(toggle);
                group->layout()->addWidget(status);
                return group;
            }),
        makeSample(QStringLiteral("toggle-switch-content"), QStringLiteral("External label and content"),
            QStringLiteral("Applications provide the field label while the switch owns on/off content text."),
            QStringLiteral(
                "auto* label = new Label(\"Wi-Fi\", this);\n"
                "auto* toggle = new ToggleSwitch(this);\n"
                "toggle->setOnContent(\"Connected\");\n"
                "toggle->setOffContent(\"Disconnected\");\n"
                "toggle->setIsOn(true);"),
            [](QWidget* parent) {
                QWidget* group = verticalGroup(parent, 6);
                auto* label = makeValueLabel(group, QStringLiteral("Wi-Fi"));
                auto* toggle = new ToggleSwitch(group);
                toggle->setOnContent(QStringLiteral("Connected"));
                toggle->setOffContent(QStringLiteral("Disconnected"));
                toggle->setIsOn(true);
                group->layout()->addWidget(label);
                group->layout()->addWidget(toggle);
                return group;
            }),
        makeSample(QStringLiteral("toggle-switch-scale"), QStringLiteral("Visual size"),
            QStringLiteral("visualScale enlarges the switch graphics and content gap. "
                           "setFixedSize controls the hit area; text keeps its font size."),
            QStringLiteral(
                "auto* toggle = new ToggleSwitch(this);\n"
                "toggle->setObjectName(\"scaledToggleSwitch\");\n"
                "toggle->setAccessibleName(\"Scaled switch\");\n"
                "toggle->setOnContent(\"On\");\n"
                "toggle->setOffContent(\"Off\");\n"
                "toggle->setIsOn(true);\n"
                "toggle->setVisualScale(2.0); // 80 x 40 track\n"
                "toggle->setFixedSize(300, 100);"),
            [](QWidget* parent) {
                auto* toggle = new ToggleSwitch(parent);
                toggle->setObjectName(QStringLiteral("scaledToggleSwitch"));
                toggle->setAccessibleName(QStringLiteral("Scaled switch"));
                toggle->setOnContent(QStringLiteral("On"));
                toggle->setOffContent(QStringLiteral("Off"));
                toggle->setIsOn(true);
                toggle->setVisualScale(2.0);
                toggle->setFixedSize(300, 100);
                return toggle;
            }),
        makeSample(QStringLiteral("toggle-switch-disabled"), QStringLiteral("Disabled ToggleSwitch"),
            QStringLiteral("Disabled switches preserve both off and on visuals while blocking interaction."),
            QStringLiteral(
                "auto* off = new ToggleSwitch(this);\n"
                "off->setOffContent(\"Off\");\n"
                "off->setEnabled(false);\n\n"
                "auto* on = new ToggleSwitch(this);\n"
                "on->setOnContent(\"On\");\n"
                "on->setIsOn(true);\n"
                "on->setEnabled(false);"),
            [](QWidget* parent) {
                QWidget* group = horizontalGroup(parent, 24);
                auto* off = new ToggleSwitch(group);
                off->setOffContent(QStringLiteral("Off"));
                off->setEnabled(false);
                auto* on = new ToggleSwitch(group);
                on->setOnContent(QStringLiteral("On"));
                on->setIsOn(true);
                on->setEnabled(false);
                group->layout()->addWidget(off);
                group->layout()->addWidget(on);
                return group;
            })};
}

} // namespace

QVector<GallerySample> treeSelectSamples()
{
    auto basic = makeSample(QStringLiteral("tree-select-basic"), QStringLiteral("Select from a hierarchy"),
        QStringLiteral("Search a small tree and choose one item. A group can remain browse-only."),
        QStringLiteral(
            "auto* select = new fluent::basicinput::TreeSelect(this);\n"
            "select->setAccessibleName(\"Team\");\n"
            "select->setPlaceholderText(\"Choose a team\");\n"
            "auto* model = new QStandardItemModel(select);\n"
            "auto* product = new QStandardItem(\"Product\");\n"
            "product->setSelectable(false);\n"
            "auto* client = new QStandardItem(\"Client\");\n"
            "client->setData(\"client\", Qt::UserRole);\n"
            "auto* platform = new QStandardItem(\"Platform\");\n"
            "platform->setData(\"platform\", Qt::UserRole);\n"
            "product->appendRow(client);\n"
            "product->appendRow(platform);\n"
            "model->appendRow(product);\n"
            "select->setModel(model);\n"
            "select->setSelectedKeys({\"client\"});\n"
            "select->setMaximumWidth(360);"),
        [](QWidget* parent) {
            auto* select = new fluent::basicinput::TreeSelect(parent);
            select->setAccessibleName(QStringLiteral("Team"));
            select->setObjectName(QStringLiteral("basicTreeSelect"));
            select->setPlaceholderText(QStringLiteral("Choose a team"));
            auto* model = new QStandardItemModel(select);
            auto* product = new QStandardItem(QStringLiteral("Product"));
            product->setSelectable(false);
            auto* client = new QStandardItem(QStringLiteral("Client"));
            client->setData(QStringLiteral("client"), Qt::UserRole);
            auto* platform = new QStandardItem(QStringLiteral("Platform"));
            platform->setData(QStringLiteral("platform"), Qt::UserRole);
            product->appendRow(client);
            product->appendRow(platform);
            model->appendRow(product);
            select->setModel(model);
            select->setSelectedKeys({QStringLiteral("client")});
            select->setMaximumWidth(360);
            return select;
        });
    QFile source(QStringLiteral(":/app/samples/TeamSelectionSample.h"));
    source.open(QIODevice::ReadOnly);
    auto sample = makeSample(
        QStringLiteral("tree-select-project-teams"), QStringLiteral("Select project teams"),
        QStringLiteral(
            "Search a team hierarchy and choose one owner or several collaborating teams. Chinese input and keyboard navigation use the native editor."),
        QString::fromUtf8(source.readAll()), [](QWidget* parent) { return new TeamSelectionSample(parent); }, true);
    sample.usageSnippet = QStringLiteral(
        "// The application owns the hierarchical team model.\n"
        "// Column zero: DisplayRole labels and unique UserRole keys.\n"
        "auto* owner = new fluent::basicinput::TreeSelect(this);\n"
        "owner->setModel(teamModel);\n"
        "owner->setPlaceholderText(\"Search teams…\");\n"
        "owner->setSelectedKeys({\"client\"});\n\n"
        "auto* collaborators = new fluent::basicinput::TreeSelect(this);\n"
        "collaborators->setModel(teamModel);\n"
        "collaborators->setSelectionMode(fluent::basicinput::TreeSelect::SelectionMode::Multiple);\n"
        "collaborators->setPlaceholderText(\"Add teams…\");\n"
        "collaborators->setSelectedKeys({\"brand-design\"});\n"
        "// Read selectedItems() for key, text and full path.\n"
        "// The runnable model and form are in Full example.");
    sample.sourceFiles = {
        {QStringLiteral("TeamSelectionSample.h"), QStringLiteral("cpp"), sample.codeSnippet, sample.usageSnippet}};
    return {basic, sample};
}

QVector<GallerySample> basicInputSamples(const QString& routeId)
{
    if (routeId == QStringLiteral("tree-select"))
        return treeSelectSamples();
    if (routeId == QStringLiteral("file-drop-zone"))
        return fileDropZoneSamples();
    if (routeId == QStringLiteral("button"))
        return buttonSamples();
    if (routeId == QStringLiteral("compound-button"))
        return compoundButtonSamples();
    if (routeId == QStringLiteral("checkbox"))
        return checkBoxSamples();
    if (routeId == QStringLiteral("color-picker"))
        return colorPickerSamples();
    if (routeId == QStringLiteral("combobox"))
        return comboBoxSamples();
    if (routeId == QStringLiteral("dropdown-button"))
        return dropDownButtonSamples();
    if (routeId == QStringLiteral("hyperlink-button"))
        return hyperlinkButtonSamples();
    if (routeId == QStringLiteral("multi-select-combobox"))
        return multiSelectComboBoxSamples();
    if (routeId == QStringLiteral("radio-button"))
        return radioButtonSamples();
    if (routeId == QStringLiteral("range-slider"))
        return rangeSliderSamples();
    if (routeId == QStringLiteral("rating-control"))
        return ratingControlSamples();
    if (routeId == QStringLiteral("repeat-button"))
        return repeatButtonSamples();
    if (routeId == QStringLiteral("slider"))
        return sliderSamples();
    if (routeId == QStringLiteral("split-button"))
        return splitButtonSamples();
    if (routeId == QStringLiteral("toggle-button"))
        return toggleButtonSamples();
    if (routeId == QStringLiteral("toggle-split-button"))
        return toggleSplitButtonSamples();
    if (routeId == QStringLiteral("toggle-switch"))
        return toggleSwitchSamples();
    return {};
}

} // namespace fluent::gallery
