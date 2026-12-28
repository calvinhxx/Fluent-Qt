#pragma once

#include <FluentQt/Diagnostics.h>
#include <FluentQt/FluentQt.h>
#include <QEvent>
#include <QJsonArray>
#include <QPainter>
#include <QVBoxLayout>

namespace fluent::gallery {

// Paint in the button's coordinate system. This layer must never take input.
class HitRegionOverlay final : public QWidget {
public:
    HitRegionOverlay(QWidget* button, QWidget* blocker) : QWidget(button), m_blocker(blocker)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setGeometry(button->rect());
        button->installEventFilter(this);
    }

    void setObstructed(bool visible)
    {
        const auto label = diagnostics::Inspector::hitRegions(parentWidget()).value("label").toArray();
        if (!label.isEmpty()) {
            const auto r = label.first().toObject();
            const int width = qMin(28, r["width"].toInt());
            const int x = r["x"].toInt() + (isRightToLeft() ? 0 : r["width"].toInt() - width);
            m_blocker->setGeometry(x, 0, width, height());
        }
        m_blocker->setVisible(visible && !label.isEmpty());
        update();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == parentWidget()
            && (event->type() == QEvent::Resize || event->type() == QEvent::LayoutDirectionChange
                || event->type() == QEvent::FontChange)) {
            setGeometry(parentWidget()->rect());
            if (!m_blocker->isHidden())
                setObstructed(true);
        }
        return false;
    }

    void paintEvent(QPaintEvent*) override
    {
        const auto regions = diagnostics::Inspector::hitRegions(parentWidget());
        QPainter painter(this);
        const auto paint = [&](const char* name, const QBrush& fill, const QPen& pen) {
            painter.setBrush(fill);
            painter.setPen(pen);
            for (const auto& part : regions.value(name).toArray()) {
                const auto r = part.toObject();
                painter.drawRect(QRect(r["x"].toInt(), r["y"].toInt(), r["width"].toInt(), r["height"].toInt())
                        .adjusted(0, 0, -1, -1));
            }
        };
        const auto ink = palette().color(QPalette::WindowText);
        auto tint = palette().color(QPalette::Highlight);
        tint.setAlpha(42);
        paint("hit", tint, QPen(palette().color(QPalette::Highlight)));
        paint("inactive", QBrush(ink, Qt::Dense7Pattern), Qt::NoPen);
        paint("label", Qt::NoBrush, QPen(ink, 1, Qt::DashLine));
        paint("blocked", QBrush(ink, Qt::BDiagPattern), Qt::NoPen);
    }

private:
    QWidget* m_blocker;
};

inline QWidget* createHitRegionsSample(QWidget* parent)
{
    auto* panel = new QWidget(parent);
    panel->setMaximumWidth(460);
    auto* column = new QVBoxLayout(panel);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(12);
    auto* check = new basicinput::CheckBox("Enable selected items", panel);
    auto* radio = new basicinput::RadioButton("Use project settings", panel);
    auto* show = new basicinput::CheckBox("Show pointer regions", panel);
    auto* cover = new basicinput::CheckBox("Cover the last letters", panel);
    show->setChecked(true);
    show->setObjectName("regionToggle");
    cover->setObjectName("regionCover");
    check->setObjectName("regionTarget");
    for (auto* button : {static_cast<QAbstractButton*>(check), static_cast<QAbstractButton*>(radio)}) {
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        column->addWidget(button);
        auto* blocker = new QWidget(button);
        blocker->setObjectName("regionObstruction");
        blocker->setAttribute(Qt::WA_NoMousePropagation);
        blocker->hide();
        auto* overlay = new HitRegionOverlay(button, blocker);
        QObject::connect(show, &QAbstractButton::toggled, overlay, &QWidget::setVisible);
        QObject::connect(cover, &QAbstractButton::toggled, overlay, &HitRegionOverlay::setObstructed);
    }
    QObject::connect(show, &QAbstractButton::toggled, cover, [cover](bool on) {
        if (!on)
            cover->setChecked(false);
        cover->setEnabled(on);
    });
    column->addWidget(new layout::Divider(panel));
    column->addWidget(show);
    column->addWidget(cover);
    return panel;
}

} // namespace fluent::gallery
