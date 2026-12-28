#pragma once

#include <FluentQt/FluentQt.h>
#include <FluentQt/Spatial.h>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMatrix4x4>
#include <QVBoxLayout>

namespace fluent::gallery {

class TelemetryFit final : public QObject {
public:
    explicit TelemetryFit(spatial::SpatialView* view) : QObject(view) { view->installEventFilter(this); }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Resize) {
            auto* view = static_cast<spatial::SpatialView*>(watched);
            view->setZoom(qMin(1.0, view->width() / 460.0));
        }
        return false;
    }
};

inline void populateSpatialTelemetry(QWidget* panel, spatial::SpatialView* view)
{
    auto* column = new QVBoxLayout(panel);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(12);
    view->setObjectName(QStringLiteral("spatialPreviewView"));
    view->setFixedHeight(340);
    view->setCameraDistance(1000);
    view->setPointerTrackingEnabled(false);
    new TelemetryFit(view);
    column->addWidget(view);

    auto* board = new layout::Card;
    // The physical sensor coordinates stay fixed when the surrounding controls mirror.
    board->setLayoutDirection(Qt::LeftToRight);
    board->setFixedSize(420, 230);
    auto* grid = new QGridLayout(board);
    grid->setContentsMargins(4, 4, 4, 4);
    grid->setSpacing(8);
    auto* item = view->addWidget(board, WidgetOwnership::Owned);
    auto* sensor = new basicinput::ComboBox(panel);
    sensor->setObjectName(QStringLiteral("spatialTelemetrySensor"));
    sensor->setAccessibleName(QStringLiteral("Sensor and temperature"));
    const QVector<int> temperatures{48, 82, 51, 39, 45, 52, 89, 40, 50, 85, 47, 43};
    QVector<basicinput::Button*> tiles;
    for (int i = 0; i < temperatures.size(); ++i) {
        const QString text = QStringLiteral("T%1 · %2 °C").arg(i + 1, 2, 10, QLatin1Char('0')).arg(temperatures[i]);
        sensor->addItem(text);
        auto* tile = new basicinput::Button(board);
        tile->setAccessibleName(text);
        tile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        tiles.append(tile);
        item->addAnnotation({(i % 4 + 0.5) / 4, (i / 4 + 0.5) / 3}, text, temperatures[i] >= 80 ? 1 : 0);
        QObject::connect(tile, &basicinput::Button::clicked, item, [item, i] { item->setCurrentAnnotation(i); });
    }

    auto* orientation = new QHBoxLayout;
    auto* angle = new textfields::Label(panel);
    auto* yaw = new basicinput::Slider(panel);
    yaw->setObjectName(QStringLiteral("spatialTelemetryYaw"));
    yaw->setAccessibleName(QStringLiteral("Board rotation in degrees"));
    yaw->setRange(-55, 55);
    orientation->addWidget(angle);
    orientation->addWidget(yaw, 1);
    column->addLayout(orientation);
    auto* actions = new QHBoxLayout;
    auto* ray = new basicinput::Button(QStringLiteral("Ray to next sensor"), panel);
    ray->setObjectName(QStringLiteral("spatialTelemetryRay"));
    actions->addWidget(sensor, 1);
    actions->addWidget(ray);
    column->addLayout(actions);
    auto* review = new QHBoxLayout;
    auto* reviewed = new basicinput::CheckBox(QStringLiteral("Reviewed"), panel);
    reviewed->setObjectName(QStringLiteral("spatialAlertReviewed"));
    auto* next = new basicinput::Button(panel);
    next->setObjectName(QStringLiteral("spatialNextAlert"));
    review->addWidget(reviewed);
    review->addStretch();
    review->addWidget(next);
    column->addLayout(review);

    QObject::connect(yaw, &basicinput::Slider::valueChanged, item, [item, angle](int degrees) {
        angle->setText(QStringLiteral("Yaw %1°").arg(degrees));
        item->setRotation(QVector3D(10, degrees, 0));
    });
    yaw->setValue(55);
    QObject::connect(sensor, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), item,
        &spatial::SpatialItem::setCurrentAnnotation);
    QObject::connect(item, &spatial::SpatialItem::currentAnnotationChanged, sensor, [tiles, sensor](int index) {
        sensor->setCurrentIndex(index);
        for (int i = 0; i < tiles.size(); ++i)
            tiles[i]->setFluentStyle(i == index ? basicinput::Button::Accent : basicinput::Button::Standard);
    });
    // Keep review state on each sensor, independent of the projected or native presentation.
    // zh_CN: 复核状态保留在对应传感器上，切换投影与原生布局时保持不变。
    const auto refreshReview = [sensor, reviewed, next, temperatures] {
        const int index = sensor->currentIndex();
        reviewed->setEnabled(temperatures.value(index) >= 80);
        reviewed->setChecked(sensor->itemData(index).toBool());
        int open = 0;
        for (int i = 0; i < temperatures.size(); ++i) {
            if (temperatures[i] >= 80 && !sensor->itemData(i).toBool())
                ++open;
        }
        next->setText(QStringLiteral("Next alert (%1)").arg(open));
        next->setEnabled(open > 0);
    };
    QObject::connect(item, &spatial::SpatialItem::currentAnnotationChanged, reviewed, refreshReview);
    QObject::connect(reviewed, &QAbstractButton::clicked, sensor, [sensor, refreshReview](bool checked) {
        sensor->setItemData(sensor->currentIndex(), checked);
        refreshReview();
    });
    QObject::connect(next, &QAbstractButton::clicked, sensor, [sensor, temperatures] {
        for (int step = 1; step <= sensor->count(); ++step) {
            const int i = (sensor->currentIndex() + step) % sensor->count();
            if (temperatures[i] >= 80 && !sensor->itemData(i).toBool()) {
                sensor->setCurrentIndex(i);
                break;
            }
        }
    });
    item->setCurrentAnnotation(6);
    const auto setMode = [board, grid, tiles, sensor, ray, yaw, angle](bool projected) {
        ray->setEnabled(projected);
        yaw->setEnabled(projected);
        angle->setEnabled(projected);
        const int columns = projected ? 4 : 2;
        board->setFixedSize(projected ? QSize(420, 230) : QSize(248, 268));
        for (int i = 0; i < tiles.size(); ++i) {
            grid->removeWidget(tiles[i]);
            tiles[i]->setText(projected ? QString() : sensor->itemText(i));
            grid->addWidget(tiles[i], i / columns, i % columns);
        }
    };
    QObject::connect(view, &spatial::SpatialView::spatialEnabledChanged, panel, setMode);
    setMode(view->isSpatialEnabled());

    // A controller supplies origin and direction in view space. Simulate one aimed at the next tile.
    QObject::connect(ray, &basicinput::Button::clicked, item, [item, view, board] {
        const int i = (item->currentAnnotation() + 1) % item->annotationCount();
        QMatrix4x4 rotation;
        rotation.rotate(item->rotation().y(), 0, 1, 0);
        rotation.rotate(item->rotation().x(), 1, 0, 0);
        const QVector3D target(((i % 4 + 0.5) / 4 - 0.5) * board->width(), ((i / 4 + 0.5) / 3 - 0.5) * board->height(),
            0);
        const QVector3D origin(0, 0, view->cameraDistance());
        view->activateRay(origin, rotation.map(target) - origin);
    });
    QObject::connect(item, &spatial::SpatialItem::rayActivated, item, [item, board](const QPointF& p) {
        const int row = int(p.y() * 3 / board->height());
        const int col = int(p.x() * 4 / board->width());
        item->setCurrentAnnotation(4 * row + col);
    });
}

} // namespace fluent::gallery
