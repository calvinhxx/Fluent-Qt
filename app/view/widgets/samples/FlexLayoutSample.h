#pragma once

#include <FluentQt/FluentQt.h>
#include <QBoxLayout>
#include <algorithm>

namespace fluent::gallery {

class FlexLayoutSample final : public QWidget {
public:
    explicit FlexLayoutSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* vbox = new QVBoxLayout(this);
        vbox->setContentsMargins(0, 0, 0, 0);
        vbox->setSpacing(10);

        auto* controls = new QWidget(this);
        auto* ctrlRow = new QHBoxLayout(controls);
        ctrlRow->setContentsMargins(0, 0, 0, 0);
        ctrlRow->setSpacing(10);
        auto* justify = new basicinput::ComboBox(controls);
        justify->setAccessibleName(QStringLiteral("Justify content"));
        justify->addItems({QStringLiteral("FlexStart"), QStringLiteral("Center"), QStringLiteral("FlexEnd"),
            QStringLiteral("SpaceBetween"), QStringLiteral("SpaceAround")});
        auto* wrapCheck = new basicinput::CheckBox(QStringLiteral("Wrap lines"), controls);
        wrapCheck->setChecked(true);
        auto* growCheck = new basicinput::CheckBox(QStringLiteral("Grow primary (flexGrow)"), controls);
        growCheck->setChecked(false);
        ctrlRow->addWidget(justify);
        ctrlRow->addWidget(wrapCheck);
        ctrlRow->addWidget(growCheck);
        ctrlRow->addStretch();
        vbox->addWidget(controls);

        auto* widthBar = new QWidget(this);
        auto* widthRow = new QHBoxLayout(widthBar);
        widthRow->setContentsMargins(0, 0, 0, 0);
        widthRow->setSpacing(10);
        auto* widthLabel = new textfields::Label(QStringLiteral("Container width: 340 px"), widthBar);
        auto* widthSlider = new basicinput::Slider(Qt::Horizontal, widthBar);
        widthSlider->setAccessibleName(QStringLiteral("Container width"));
        widthSlider->setRange(220, 560);
        widthSlider->setValue(340);
        widthSlider->setFixedWidth(220);
        widthRow->addWidget(widthLabel);
        widthRow->addWidget(widthSlider);
        widthRow->addStretch();
        vbox->addWidget(widthBar);

        auto* surface = new layout::Card(this);
        auto* flex = new layout::FlexLayout(surface);
        flex->setContentsMargins(12, 12, 12, 12);
        flex->setGap(8);
        flex->setWrap(layout::FlexLayout::Wrap::Wrap);
        auto* primary = new basicinput::Button(QStringLiteral("Primary"), surface);
        primary->setFluentStyle(basicinput::Button::Accent);
        flex->addWidget(primary);
        flex->addWidget(new basicinput::Button(QStringLiteral("Filters"), surface));
        flex->addWidget(new basicinput::Button(QStringLiteral("Metrics"), surface));
        flex->addWidget(new basicinput::Button(QStringLiteral("Alerts"), surface));
        flex->addWidget(new basicinput::Button(QStringLiteral("Export"), surface));
        flex->addWidget(new basicinput::Button(QStringLiteral("Settings"), surface));
        vbox->addWidget(surface);

        const auto applyWidth = [surface, flex](int w) {
            surface->setFixedWidth(w);
            surface->setFixedHeight(std::max(56, flex->heightForWidth(w)));
        };
        applyWidth(340);

        QObject::connect(justify, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), flex, [flex](int idx) {
            const layout::FlexLayout::JustifyContent modes[] = {layout::FlexLayout::JustifyContent::FlexStart,
                layout::FlexLayout::JustifyContent::Center, layout::FlexLayout::JustifyContent::FlexEnd,
                layout::FlexLayout::JustifyContent::SpaceBetween, layout::FlexLayout::JustifyContent::SpaceAround};
            if (idx >= 0 && idx < 5)
                flex->setJustifyContent(modes[idx]);
        });
        QObject::connect(wrapCheck, &basicinput::CheckBox::toggled, flex, [flex, widthSlider, applyWidth](bool on) {
            flex->setWrap(on ? layout::FlexLayout::Wrap::Wrap : layout::FlexLayout::Wrap::NoWrap);
            applyWidth(widthSlider->value());
        });
        QObject::connect(growCheck, &basicinput::CheckBox::toggled, flex,
            [flex, primary, widthSlider, applyWidth](bool on) {
                layout::FlexItemOptions opts;
                opts.flexGrow = on ? 1.0 : 0.0;
                flex->setItemOptions(primary, opts);
                applyWidth(widthSlider->value());
            });
        QObject::connect(widthSlider, &basicinput::Slider::valueChanged, widthLabel, [widthLabel, applyWidth](int w) {
            widthLabel->setText(QStringLiteral("Container width: %1 px").arg(w));
            applyWidth(w);
        });
    }
};

} // namespace fluent::gallery
