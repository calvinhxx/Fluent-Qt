#pragma once

#include <FluentQt/FluentQt.h>
#include <FluentQt/Spatial.h>
#include <QHBoxLayout>
#include <QLineF>
#include <QMatrix4x4>
#include <QVBoxLayout>
#include <QtMath>
#include <cmath>

namespace fluent::gallery {

inline void populateCabinetDoor(QWidget* panel, spatial::SpatialView* view)
{
    auto* column = new QVBoxLayout(panel);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(12);
    view->setObjectName(QStringLiteral("spatialPreviewView"));
    view->setFixedHeight(360);
    view->setCameraDistance(1300);
    view->setZoom(0.92);
    view->setPointerTrackingEnabled(false);
    column->addWidget(view);

    auto* frame = new layout::Card;
    frame->setObjectName(QStringLiteral("spatialCabinetFrame"));
    frame->setFixedSize(220, 260);
    auto* frameLayout = new QVBoxLayout(frame);
    frameLayout->setContentsMargins(18, 16, 18, 16);
    frameLayout->setSpacing(6);
    auto* frameTitle = new textfields::Label(QStringLiteral("Cabinet Frame"), frame);
    frameTitle->setFluentTypography(Typography::FontRole::Subtitle);
    frameLayout->addWidget(frameTitle);
    frameLayout->addWidget(new textfields::Label(QStringLiteral("Bay A1 · 48V Rail OK"), frame));
    frameLayout->addWidget(new textfields::Label(QStringLiteral("Bay A2 · 24 C Nominal"), frame));
    frameLayout->addStretch(1);
    auto* frameItem = view->addWidget(frame, WidgetOwnership::Owned);
    frameItem->setPosition(QVector3D(0, 0, -24));
    frameItem->setSurfaceIntensity(0.55);

    auto* door = new layout::Card;
    door->setObjectName(QStringLiteral("spatialCabinetDoor"));
    door->setFixedSize(220, 260);
    auto* doorLayout = new QVBoxLayout(door);
    doorLayout->setContentsMargins(18, 16, 18, 16);
    doorLayout->setSpacing(6);
    auto* doorTitle = new textfields::Label(QStringLiteral("Access Door"), door);
    doorTitle->setFluentTypography(Typography::FontRole::Subtitle);
    auto* hingeBadge = new textfields::Label(QStringLiteral("Left hinge"), door);
    hingeBadge->setObjectName(QStringLiteral("spatialDoorHingeBadge"));
    hingeBadge->setFluentTypography(Typography::FontRole::BodyStrong);
    auto* angleBadge = new textfields::Label(QStringLiteral("Yaw -32 deg · Pitch 0 deg"), door);
    angleBadge->setObjectName(QStringLiteral("spatialDoorAngleLabel"));
    angleBadge->setTextColorRole(textfields::Label::TextColorRole::Secondary);
    doorLayout->addWidget(doorTitle);
    doorLayout->addWidget(hingeBadge);
    doorLayout->addWidget(angleBadge);
    doorLayout->addStretch(1);
    auto* doorItem = view->addWidget(door, WidgetOwnership::Owned);
    doorItem->setPivot(QPointF(0.0, 0.5));
    doorItem->setPosition(QVector3D(-110, 0, 0));
    doorItem->setRotation(QVector3D(0, -32, 0));
    doorItem->setSurfaceIntensity(0.75);

    auto* controls = new layout::Card(panel);
    controls->setObjectName(QStringLiteral("spatialDoorControlsCard"));
    auto* controlsLayout = new QVBoxLayout(controls);
    controlsLayout->setContentsMargins(16, 14, 16, 14);
    controlsLayout->setSpacing(10);
    auto* hingeRow = new QHBoxLayout;
    hingeRow->setSpacing(6);
    auto* hingeLeft = new basicinput::Button(QStringLiteral("Left"), controls);
    hingeLeft->setObjectName(QStringLiteral("spatialHingeLeft"));
    auto* hingeRight = new basicinput::Button(QStringLiteral("Right"), controls);
    hingeRight->setObjectName(QStringLiteral("spatialHingeRight"));
    auto* hingeTop = new basicinput::Button(QStringLiteral("Top"), controls);
    hingeTop->setObjectName(QStringLiteral("spatialHingeTop"));
    auto* hingeBottom = new basicinput::Button(QStringLiteral("Bottom"), controls);
    hingeBottom->setObjectName(QStringLiteral("spatialHingeBottom"));
    auto* resetDoor = new basicinput::Button(QStringLiteral("Close & align"), controls);
    resetDoor->setObjectName(QStringLiteral("spatialDoorReset"));
    hingeRow->addWidget(hingeLeft);
    hingeRow->addWidget(hingeRight);
    hingeRow->addWidget(hingeTop);
    hingeRow->addWidget(hingeBottom);
    hingeRow->addStretch(1);
    hingeRow->addWidget(resetDoor);
    controlsLayout->addLayout(hingeRow);

    auto* slidersRow = new QHBoxLayout;
    slidersRow->setSpacing(16);
    const auto makeAngleSlider =
        [controls, slidersRow](const QString& name, const QString& label, int minimum, int maximum, int initial) {
            auto* group = new QVBoxLayout;
            group->setSpacing(4);
            auto* text = new textfields::Label(QStringLiteral("%1: %2 deg").arg(label).arg(initial), controls);
            text->setObjectName(name + QStringLiteral("Label"));
            auto* slider = new basicinput::Slider(controls);
            slider->setObjectName(name);
            slider->setAccessibleName(label);
            slider->setRange(minimum, maximum);
            slider->setValue(initial);
            QObject::connect(slider, &basicinput::Slider::valueChanged, text, [text, label](int v) {
                text->setText(QStringLiteral("%1: %2 deg").arg(label).arg(v));
            });
            group->addWidget(text);
            group->addWidget(slider);
            slidersRow->addLayout(group, 1);
            return slider;
        };
    auto* yawSlider = makeAngleSlider(QStringLiteral("spatialDoorYaw"), QStringLiteral("Yaw (Y)"), -65, 65, -32);
    auto* pitchSlider = makeAngleSlider(QStringLiteral("spatialDoorPitch"), QStringLiteral("Pitch (X)"), -55, 55, 0);
    controlsLayout->addLayout(slidersRow);

    auto* readout = new textfields::Label(controls);
    readout->setObjectName(QStringLiteral("spatialPivotReadout"));
    readout->setFluentTypography(Typography::FontRole::Caption);
    readout->setTextColorRole(textfields::Label::TextColorRole::Secondary);
    readout->setWordWrap(true);
    controlsLayout->addWidget(readout);
    column->addWidget(controls);

    const QVector<basicinput::Button*> hingeButtons = {hingeLeft, hingeRight, hingeTop, hingeBottom};
    const QVector<QPointF> hingePivots = {{0.0, 0.5}, {1.0, 0.5}, {0.5, 0.0}, {0.5, 1.0}};
    const QStringList hingeNames = {QStringLiteral("Left hinge"), QStringLiteral("Right hinge"),
        QStringLiteral("Top hinge"), QStringLiteral("Bottom hinge")};

    const auto updateReadout = [doorItem, angleBadge, readout, yawSlider, pitchSlider](double driftPx) {
        const QPointF piv = doorItem->pivot();
        const QVector3D pos = doorItem->position();
        angleBadge->setText(
            QStringLiteral("Yaw %1 deg · Pitch %2 deg").arg(yawSlider->value()).arg(pitchSlider->value()));
        readout->setText(QStringLiteral("Pivot (%1, %2) · Pos (%3, %4, %5) · Corner drift %6 px")
                .arg(piv.x(), 0, 'f', 2)
                .arg(piv.y(), 0, 'f', 2)
                .arg(pos.x(), 0, 'f', 1)
                .arg(pos.y(), 0, 'f', 1)
                .arg(pos.z(), 0, 'f', 1)
                .arg(driftPx, 0, 'f', 2));
    };

    const auto doorRotation = [doorItem] {
        const QVector3D angles = doorItem->rotation();
        QMatrix4x4 matrix;
        matrix.rotate(angles.z(), 0, 0, 1);
        matrix.rotate(angles.y(), 0, 1, 0);
        matrix.rotate(angles.x(), 1, 0, 0);
        return matrix;
    };
    const auto selectHinge =
        [doorItem, hingeBadge, hingeButtons, hingePivots, hingeNames, updateReadout, doorRotation](int index) {
            const QPolygonF before = doorItem->projectedPolygon();
            const QPointF nextPivot = hingePivots.at(index);
            const QPointF oldPivot = doorItem->pivot();
            if (oldPivot != nextPivot) {
                const QSizeF size = doorItem->widget()->size();
                const QVector3D delta(float((nextPivot.x() - oldPivot.x()) * size.width()),
                    float((nextPivot.y() - oldPivot.y()) * size.height()), 0.0f);
                QMatrix4x4 linear = doorRotation();
                linear.scale(float(doorItem->scale()));
                doorItem->setPosition(doorItem->position() + linear.map(delta));
                doorItem->setPivot(nextPivot);
            }
            const QPolygonF after = doorItem->projectedPolygon();
            double maxDrift = 0.0;
            if (before.size() >= 4 && after.size() >= 4) {
                for (int i = 0; i < 4; ++i)
                    maxDrift = qMax(maxDrift, double(QLineF(before.at(i), after.at(i)).length()));
            }
            hingeBadge->setText(hingeNames.at(index));
            for (int i = 0; i < hingeButtons.size(); ++i) {
                hingeButtons.at(i)->setFluentStyle(
                    i == index ? basicinput::Button::Accent : basicinput::Button::Standard);
            }
            updateReadout(maxDrift);
        };

    for (int i = 0; i < hingeButtons.size(); ++i) {
        QObject::connect(hingeButtons.at(i), &basicinput::Button::clicked, controls, [selectHinge, i] {
            selectHinge(i);
        });
    }
    const auto connectAngle = [&](basicinput::Slider* slider, const QVector3D& axis) {
        QObject::connect(slider, &basicinput::Slider::valueChanged, controls,
            [=, previous = slider->value()](int value) mutable {
                const bool verticalHinge = doorItem->pivot().y() == 0.5;
                const QVector3D hingeAxis = verticalHinge ? QVector3D(0, 1, 0) : QVector3D(1, 0, 0);
                QMatrix4x4 pose = doorRotation();
                // Apply tilt before the hinge swing so both sliders remain reversible in any order.
                const int swing = axis == hingeAxis ? 0 : (verticalHinge ? yawSlider : pitchSlider)->value();
                pose.rotate(-swing, hingeAxis);
                pose.rotate(value - previous, axis);
                pose.rotate(swing, hingeAxis);
                previous = value;
                // SpatialItem composes Euler angles in Z, Y, X order.
                const double horizontal = std::hypot(pose(0, 0), pose(1, 0));
                const bool pole = horizontal < 1e-6;
                const double x = pole ? std::atan2(-pose(1, 2), pose(1, 1)) : std::atan2(pose(2, 1), pose(2, 2));
                const double y = std::atan2(-pose(2, 0), horizontal);
                const double z = pole ? 0.0 : std::atan2(pose(1, 0), pose(0, 0));
                doorItem->setRotation(QVector3D(qRadiansToDegrees(x), qRadiansToDegrees(y), qRadiansToDegrees(z)));
                updateReadout(0.0);
            });
    };
    connectAngle(yawSlider, QVector3D(0, 1, 0));
    connectAngle(pitchSlider, QVector3D(1, 0, 0));
    QObject::connect(resetDoor, &basicinput::Button::clicked, controls,
        [doorItem, yawSlider, pitchSlider, updateReadout] {
            yawSlider->setValue(0);
            pitchSlider->setValue(0);
            const QPointF piv = doorItem->pivot();
            const QSizeF size = doorItem->widget()->size();
            doorItem->setRotation(QVector3D(0.0f, 0.0f, 0.0f));
            doorItem->setPosition(
                QVector3D(float((piv.x() - 0.5) * size.width()), float((piv.y() - 0.5) * size.height()), 0.0f));
            updateReadout(0.0);
        });
    selectHinge(0);
}

} // namespace fluent::gallery
