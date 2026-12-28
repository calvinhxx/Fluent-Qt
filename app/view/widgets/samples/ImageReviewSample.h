#pragma once

#include <FluentQt/FluentQt.h>
#include <compatibility/InputEventCompat.h>
#include <QApplication>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QPainter>
#include <QRadialGradient>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

// The grid owns the review state. Each record carries its bounds in logical image pixels.
// zh_CN: 复核状态由表格保存，每条记录携带图片逻辑像素坐标下的区域。
class InspectionImage final : public scrolling::ImageViewer {
public:
    explicit InspectionImage(collections::DataGrid* grid, QWidget* parent) : ImageViewer(parent), m_grid(grid)
    {
        setObjectName("inspectionImage");
        setAccessibleName("Thermal image of the sensor board");
        setControlsVisibility(ControlsVisibility::Hidden);
        setFixedHeight(240);
        auto* alerts = new QStandardItemModel(grid);
        alerts->setHorizontalHeaderLabels({"Sensor", "Reading", "Status"});
        QPixmap image(960, 480);
        image.fill(QColor("#111B33"));
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        const QVector<int> readings{48, 82, 51, 39, 45, 52, 89, 40, 50, 85, 47, 43};
        for (int i = 0; i < readings.size(); ++i) {
            const QPointF center(120 + 240 * (i % 4), 80 + 160 * (i / 4));
            const bool hot = readings[i] >= 80;
            QRadialGradient heat(center, 110);
            heat.setColorAt(0, hot ? QColor("#FFF4AB") : QColor("#47C1CB"));
            heat.setColorAt(.35, hot ? QColor("#F26642") : QColor("#2D769A"));
            heat.setColorAt(.75, hot ? QColor("#823879") : QColor("#2B3764"));
            heat.setColorAt(1, QColor("#222D54"));
            painter.setBrush(heat);
            painter.setPen(QPen(QColor("#404F75"), 2));
            painter.drawRoundedRect(QRectF(center - QPointF(112, 72), QSizeF(224, 144)), 14, 14);
            if (hot) {
                auto* id = new QStandardItem(QStringLiteral("T%1").arg(i + 1, 2, 10, QLatin1Char('0')));
                id->setData(QRectF(center - QPointF(68, 42), QSizeF(136, 84)), Qt::UserRole);
                alerts->appendRow({id, new QStandardItem(QString::number(readings[i]) + QStringLiteral(" °C")),
                    new QStandardItem("Open")});
            }
        }
        painter.end();
        setPixmap(image);
        grid->setModel(alerts);
    }

    void locate(int row)
    {
        const auto index = m_grid->model()->index(row, 0);
        if (!index.isValid())
            return;
        setZoomFactor(fitZoomFactor() * 3);
        setViewCenter(index.data(Qt::UserRole).toRectF().center());
        update();
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        ImageViewer::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        for (int row = 0; row < m_grid->model()->rowCount(); ++row) {
            const auto index = m_grid->model()->index(row, 0);
            const auto source = index.data(Qt::UserRole).toRectF();
            const QRectF box(mapFromImage(source.topLeft()), mapFromImage(source.bottomRight()));
            const bool current = row == m_grid->currentIndex().row();
            const bool reviewed = index.sibling(row, 2).data(Qt::UserRole).toBool();
            const QColor ink = current ? QColor("#FFDC72") : QColor(Qt::white);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(Qt::black, current ? 4 : 3));
            painter.drawRect(box);
            painter.setPen(QPen(ink, current ? 2.5 : 1.5, reviewed ? Qt::DashLine : Qt::SolidLine));
            painter.drawRect(box);
            painter.setPen(QPen(Qt::black, 1.5));
            painter.setBrush(ink);
            painter.drawEllipse(box.center(), 4, 4);
            const auto label = tagRect(source);
            painter.drawRoundedRect(label, 4, 4);
            painter.drawText(label, Qt::AlignCenter, index.data().toString());
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        m_start = fluentMousePos(event);
        m_hit = event->button() == Qt::LeftButton ? hitAt(m_start) : -1;
        ImageViewer::mousePressEvent(event);
        if (m_hit >= 0)
            event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if ((fluentMousePos(event) - m_start).manhattanLength() >= QApplication::startDragDistance())
            m_hit = -1;
        ImageViewer::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        ImageViewer::mouseReleaseEvent(event);
        const int row = m_hit;
        m_hit = -1;
        const auto pos = fluentMousePos(event);
        if (row >= 0 && event->button() == Qt::LeftButton
            && (pos - m_start).manhattanLength() < QApplication::startDragDistance() && hitAt(pos) == row) {
            event->accept();
            if (m_grid->currentIndex().row() == row)
                locate(row);
            else
                m_grid->selectRow(row);
        }
    }

private:
    QRectF tagRect(const QRectF& source) const
    {
        const QPointF anchor = mapFromImage(QPointF(source.center().x(), source.top()));
        const QSizeF size(fontMetrics().horizontalAdvance("T00") + 14, fontMetrics().height() + 4);
        return QRectF(anchor - QPointF(size.width() / 2, size.height() / 2), size);
    }

    int hitAt(const QPointF& point) const
    {
        const auto imagePoint = mapToImage(point);
        for (int row = 0; row < m_grid->model()->rowCount(); ++row) {
            const auto source = m_grid->model()->index(row, 0).data(Qt::UserRole).toRectF();
            if (source.contains(imagePoint) || tagRect(source).contains(point))
                return row;
        }
        return -1;
    }

    collections::DataGrid* m_grid;
    QPoint m_start;
    int m_hit = -1;
};

class ImageReviewSample final : public QWidget {
public:
    explicit ImageReviewSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMaximumWidth(520);
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(10);
        auto* grid = new collections::DataGrid(this);
        grid->setObjectName("inspectionGrid");
        grid->setAccessibleName("Thermal alerts at or above 80 °C");
        grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
        grid->setFixedHeight(160);
        auto* image = new InspectionImage(grid, this);
        grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        grid->selectRow(1);
        body->addWidget(image);
        auto* controls = new QHBoxLayout;
        auto* reviewed = new basicinput::CheckBox("Reviewed", this);
        reviewed->setObjectName("inspectionReviewed");
        auto* locate = new basicinput::Button("Locate", this);
        locate->setObjectName("inspectionLocate");
        auto* fit = new basicinput::Button("Fit", this);
        fit->setObjectName("inspectionFit");
        controls->addWidget(reviewed);
        controls->addStretch();
        controls->addWidget(locate);
        controls->addWidget(fit);
        body->addLayout(controls);
        body->addWidget(grid);

        connect(grid->selectionModel(), &QItemSelectionModel::currentRowChanged, image,
            [image, reviewed](const QModelIndex& index) {
                reviewed->setChecked(index.sibling(index.row(), 2).data(Qt::UserRole).toBool());
                image->locate(index.row());
            });
        connect(grid, &QAbstractItemView::clicked, image, [image](const QModelIndex& index) {
            if (image->fitMode() != scrolling::ImageViewer::FitMode::Manual)
                image->locate(index.row());
        });
        connect(locate, &QAbstractButton::clicked, image, [grid, image] { image->locate(grid->currentIndex().row()); });
        connect(fit, &QAbstractButton::clicked, image, [image] { image->fitToView(); });
        connect(reviewed, &QAbstractButton::clicked, image, [grid, image](bool checked) {
            const auto index = grid->model()->index(grid->currentIndex().row(), 2);
            grid->model()->setData(index, checked, Qt::UserRole);
            grid->model()->setData(index, checked ? QStringLiteral("Reviewed") : QStringLiteral("Open"));
            image->update();
        });
    }
};

} // namespace fluent::gallery
