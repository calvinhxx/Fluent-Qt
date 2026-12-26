#pragma once

#include "SpatialInstrument.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace fluent::gallery {

// Draw the line and its endpoints on the same sheet, so projection and zoom
// move them together without a second overlay or a per-frame timer.
// zh_CN: 连线与端点在同一个面板内绘制，投影与缩放时同步变化，无需额外的浮层或定时器。
class SensorPairBoard final : public SpatialInstrument {
public:
    using SpatialInstrument::SpatialInstrument;
    QVector<basicinput::Button*> tiles;
    int first = 6, second = 7;
    bool pickFirst = true;

    void paintEvent(QPaintEvent* event) override
    {
        SpatialInstrument::paintEvent(event);
        if (tiles.isEmpty())
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto& colors = themeColorsRef();
        const auto anchor = [this](int i) {
            const auto rect = tiles.at(i)->geometry();
            return QPointF(rect.center().x(), rect.top() - 14);
        };
        painter.setPen(QPen(colors.accentDefault, 2));
        painter.drawLine(anchor(first), anchor(second));
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < tiles.size(); ++i) {
            if (i == first || i == second)
                continue;
            painter.setBrush(colors.strokeStrong);
            painter.drawEllipse(anchor(i), 3, 3);
        }
        for (const int index : {first, second}) {
            const auto center = anchor(index);
            painter.setPen(Qt::NoPen);
            painter.setBrush(colors.accentDefault);
            painter.drawEllipse(center, 11, 11);
            painter.setPen(colors.textOnAccent);
            painter.drawText(QRectF(center - QPointF(11, 11), QSizeF(22, 22)), Qt::AlignCenter,
                index == first ? QStringLiteral("A") : QStringLiteral("B"));
        }
    }
};

inline void populateSpatialCompare(QWidget* panel, spatial::SpatialView* view)
{
    auto* column = new QVBoxLayout(panel);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(12);
    column->addWidget(view);
    auto* board = new SensorPairBoard(view);
    auto* grid = new QGridLayout(board);
    grid->setContentsMargins(6, 31, 6, 8);
    grid->setHorizontalSpacing(4);
    grid->setVerticalSpacing(32);
    auto* first = new basicinput::ComboBox(panel);
    auto* second = new basicinput::ComboBox(panel);
    first->setObjectName(QStringLiteral("spatialCompareA"));
    second->setObjectName(QStringLiteral("spatialCompareB"));
    first->setAccessibleName(QStringLiteral("First sensor A"));
    second->setAccessibleName(QStringLiteral("Second sensor B"));
    auto* difference = new textfields::Label(panel);
    difference->setObjectName(QStringLiteral("spatialDifference"));
    difference->setAlignment(Qt::AlignCenter);
    const QVector<int> values{48, 82, 51, 39, 45, 52, 89, 40, 50, 85, 47, 43};
    for (int i = 0; i < values.size(); ++i) {
        const auto id = QStringLiteral("T%1").arg(i + 1, 2, 10, QLatin1Char('0'));
        const auto reading = QStringLiteral("%1 · %2 °C").arg(id).arg(values[i]);
        first->addItem(QStringLiteral("A · ") + reading);
        second->addItem(QStringLiteral("B · ") + reading);
        auto* tile = new basicinput::Button(id, board);
        tile->setAccessibleName(reading);
        tile->setFixedSize(48, 32);
        board->tiles.append(tile);
        grid->addWidget(tile, i / 4, i % 4, Qt::AlignCenter);
        QObject::connect(tile, &basicinput::Button::clicked, board, [board, first, second, i] {
            (board->pickFirst ? first : second)->setCurrentIndex(i);
            board->pickFirst = !board->pickFirst;
        });
    }
    auto* item = view->addWidget(board, WidgetOwnership::Owned);
    auto* choices = new layout::FlexLayout;
    choices->setWrap(layout::FlexLayout::Wrap::Wrap);
    choices->setRowGap(6);
    choices->setColumnGap(8);
    choices->addWidget(first, {1, 1, 160});
    choices->addWidget(second, {1, 1, 160});
    column->addLayout(choices);
    column->addWidget(difference);
    const auto update = [board, first, second, difference, values](bool changingFirst, int index) {
        if (index < 0 || index >= values.size())
            return;
        int& target = changingFirst ? board->first : board->second;
        int& other = changingFirst ? board->second : board->first;
        if (index == other)
            other = target;
        target = index;
        const QSignalBlocker blockA(first), blockB(second);
        first->setCurrentIndex(board->first);
        second->setCurrentIndex(board->second);
        difference->setText(
            QStringLiteral("Temperature difference · %1 °C").arg(qAbs(values[board->first] - values[board->second])));
        for (int i = 0; i < values.size(); ++i)
            board->tiles[i]->setFluentStyle(
                i == board->first || i == board->second ? basicinput::Button::Accent : basicinput::Button::Subtle);
        board->update();
    };
    QObject::connect(first, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), board, [update](int index) {
        update(true, index);
    });
    QObject::connect(second, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), board, [update](int index) {
        update(false, index);
    });
    update(true, board->first);
    auto* rotation = new QHBoxLayout;
    auto* yaw = new basicinput::Slider(panel);
    yaw->setObjectName(QStringLiteral("spatialCompareYaw"));
    yaw->setAccessibleName(QStringLiteral("Sensor board rotation in degrees"));
    yaw->setRange(-50, 50);
    rotation->addWidget(new textfields::Label(QStringLiteral("Yaw"), panel));
    rotation->addWidget(yaw, 1);
    column->addLayout(rotation);
    QObject::connect(yaw, &basicinput::Slider::valueChanged, item, [item](int degrees) {
        item->setRotation(QVector3D(6, degrees, 0));
    });
    yaw->setValue(-22);
    QObject::connect(view, &spatial::SpatialView::spatialEnabledChanged, yaw, &QWidget::setEnabled);
    yaw->setEnabled(view->isSpatialEnabled());
}

} // namespace fluent::gallery
