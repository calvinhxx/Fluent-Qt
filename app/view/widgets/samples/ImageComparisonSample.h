#pragma once

#include <FluentQt/FluentQt.h>
#include <compatibility/InputEventCompat.h>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

namespace fluent::gallery {

// Keep both images at the same size. Clipping the second layer changes only what is visible.
// zh_CN: 两幅图片使用相同的视口，分隔线只裁剪上层的可见区域。
class ImageComparisonSample final : public QWidget {
public:
    explicit ImageComparisonSample(const QPixmap& source, QWidget* parent = nullptr) : QWidget(parent)
    {
        setMaximumWidth(460);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(10);
        m_canvas = new QWidget(this);
        m_canvas->setFixedHeight(288);
        layout->addWidget(m_canvas);

        m_original = new scrolling::ImageViewer(m_canvas);
        m_marked = new scrolling::ImageViewer(m_canvas);
        m_original->setObjectName(QStringLiteral("compareOriginal"));
        m_original->setAccessibleName(QStringLiteral("Original landscape"));
        m_marked->setObjectName(QStringLiteral("compareMarked"));
        m_marked->setAccessibleName(QStringLiteral("Landscape with sun and horizon marked"));
        m_marked->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_marked->setFocusPolicy(Qt::NoFocus);
        for (auto* viewer : {m_original, m_marked}) {
            viewer->setFrameVisible(false);
            viewer->setZoomIndicatorEnabled(false);
            viewer->setControlsVisibility(scrolling::ImageViewer::ControlsVisibility::Hidden);
        }
        m_original->setPixmap(source);
        m_marked->setPixmap(withGuides(source));
        connect(m_original, &scrolling::ImageViewer::zoomFactorChanged, this, [this] { syncView(); });
        connect(m_original, &scrolling::ImageViewer::viewCenterChanged, this, [this] { syncView(); });

        auto* controls = new QHBoxLayout;
        controls->setSpacing(10);
        m_split = new basicinput::Slider(Qt::Horizontal, this);
        m_split->setObjectName(QStringLiteral("compareSplit"));
        m_split->setAccessibleName(QStringLiteral("Original image percentage"));
        m_split->setRange(0, 100);
        m_split->setValue(50);
        m_horizontal = new basicinput::CheckBox(QStringLiteral("Horizontal"), this);
        m_horizontal->setObjectName(QStringLiteral("compareHorizontal"));
        auto* fit = new basicinput::Button(QStringLiteral("Fit"), this);
        fit->setObjectName(QStringLiteral("compareFit"));
        controls->addWidget(m_split, 1);
        controls->addWidget(m_horizontal);
        controls->addWidget(fit);
        layout->addLayout(controls);

        m_handle = new Handle(m_canvas);
        m_handle->setObjectName(QStringLiteral("compareHandle"));
        m_handle->setFocusProxy(m_split);
        m_handle->installEventFilter(this);
        m_canvas->installEventFilter(this);
        connect(m_split, &QSlider::valueChanged, this, [this] { updateSplit(); });
        connect(m_horizontal, &QCheckBox::toggled, this, [this] { updateSplit(); });
        connect(fit, &QPushButton::clicked, this, [this] { m_original->fitToView(); });
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == m_canvas && event->type() == QEvent::Resize) {
            m_original->setGeometry(m_canvas->rect());
            m_marked->setGeometry(m_canvas->rect());
            syncView();
            updateSplit();
        } else if (watched == m_handle && event->type() == QEvent::MouseMove) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->buttons() & Qt::LeftButton) {
                const QPoint pos = m_handle->mapTo(m_canvas, fluentMousePos(mouse));
                const bool horizontal = m_horizontal->isChecked();
                const int extent = horizontal ? m_canvas->height() : m_canvas->width();
                m_split->setValue(qRound(100.0 * (horizontal ? pos.y() : pos.x()) / qMax(1, extent)));
                return true;
            }
        }
        return QWidget::eventFilter(watched, event);
    }

private:
    class Handle final : public QWidget {
    public:
        using QWidget::QWidget;
        bool horizontal = false;

    protected:
        void mousePressEvent(QMouseEvent* event) override
        {
            if (event->button() == Qt::LeftButton)
                event->accept();
            else
                QWidget::mousePressEvent(event);
        }
        void paintEvent(QPaintEvent*) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing);
            p.translate(rect().center());
            if (horizontal)
                p.rotate(90);
            const int span = qMax(width(), height());
            p.setPen(QPen(QColor(0, 0, 0, 90), 4));
            p.drawLine(0, -span, 0, span);
            p.setPen(QPen(Qt::white, 2));
            p.drawLine(0, -span, 0, span);
            p.setBrush(Qt::white);
            p.setPen(QPen(QColor(0, 0, 0, 90), 1));
            p.drawEllipse(QPoint(), 12, 12);
            p.setPen(QPen(Qt::black, 1.5));
            for (const int direction : {-1, 1}) {
                p.drawLine(3 * direction, -3, 6 * direction, 0);
                p.drawLine(3 * direction, 3, 6 * direction, 0);
            }
        }
    };

    static QPixmap withGuides(QPixmap image)
    {
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(image.width() / (1600.0 * image.devicePixelRatio()),
            image.height() / (1000.0 * image.devicePixelRatio()));
        for (int stroke : {12, 6}) {
            const QColor ink = stroke == 12 ? QColor(0, 0, 0, 110) : QColor(255, 244, 191);
            p.setPen(QPen(ink, stroke));
            p.drawEllipse(QPoint(1136, 560), 125, 125);
            QPen dash(ink, stroke);
            dash.setDashPattern({48.0 / stroke, 24.0 / stroke});
            p.setPen(dash);
            p.drawLine(0, 690, 1600, 690);
        }
        p.end();
        return image;
    }

    void syncView()
    {
        m_marked->setZoomFactor(m_original->zoomFactor());
        m_marked->setViewCenter(m_original->viewCenter());
    }

    void updateSplit()
    {
        const bool horizontal = m_horizontal->isChecked();
        const int extent = horizontal ? m_canvas->height() : m_canvas->width();
        const int cut = qRound(extent * m_split->value() / 100.0);
        const QRect visible = m_canvas->rect().adjusted(horizontal ? 0 : cut, horizontal ? cut : 0, 0, 0);
        m_marked->setVisible(!visible.isEmpty());
        m_marked->setMask(visible);
        m_handle->horizontal = horizontal;
        m_handle->setCursor(horizontal ? Qt::SplitVCursor : Qt::SplitHCursor);
        m_handle->setGeometry(
            horizontal ? QRect(0, cut - 14, m_canvas->width(), 28) : QRect(cut - 14, 0, 28, m_canvas->height()));
        m_handle->update();
    }

    QWidget* m_canvas = nullptr;
    scrolling::ImageViewer* m_original = nullptr;
    scrolling::ImageViewer* m_marked = nullptr;
    Handle* m_handle = nullptr;
    basicinput::Slider* m_split = nullptr;
    basicinput::CheckBox* m_horizontal = nullptr;
};

} // namespace fluent::gallery
