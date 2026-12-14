#ifndef FLUENTQT_COMPONENTS_DATE_TIME_PRIVATE_PICKERFLYOUTGEOMETRY_P_H
#define FLUENTQT_COMPONENTS_DATE_TIME_PRIVATE_PICKERFLYOUTGEOMETRY_P_H

#include <QColor>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QVarLengthArray>
#include <QVector>
#include <QWidget>
#include <QtMath>

#include "components/basicinput/Button.h"
#include "components/date_time/private/PickerWheel_p.h"
#include "components/foundation/overlay/OverlayPresentation_p.h"

namespace fluent::date_time::detail {

inline constexpr int kPickerFieldPadding = 12;
inline constexpr int kPickerDividerWidth = 1;

struct PickerFieldColors {
    QColor background;
    QColor border = Qt::transparent;
    QColor divider;
    QColor text;
};

// Resolve field background, border, segment divider, and text colors for DatePicker and TimePicker.
// zh_CN: 为 DatePicker 和 TimePicker 解析字段背景、边框、分隔线与文字颜色。
inline PickerFieldColors resolvePickerFieldColors(fluent::basicinput::Button::ButtonStyle style,
    const fluent::FluentElement::Colors& colors,
    bool enabled,
    bool hovered,
    bool pressed)
{
    PickerFieldColors resolved;
    if (style == fluent::basicinput::Button::Accent) {
        if (!enabled) {
            resolved.background = colors.controlDisabled;
            resolved.border = colors.strokeDivider;
            resolved.divider = colors.strokeDivider;
            resolved.text = colors.textDisabled;
        } else {
            resolved.background = pressed ? colors.accentTertiary
                : hovered
                ? colors.accentSecondary
                : colors.accentDefault;
            resolved.border = pressed ? Qt::transparent : colors.strokeStrong;
            resolved.divider = colors.textOnAccent;
            resolved.divider.setAlpha(64);
            resolved.text = colors.textOnAccent;
        }
        return resolved;
    }

    if (style == fluent::basicinput::Button::Subtle) {
        resolved.divider = colors.strokeDivider;
        if (!enabled) {
            resolved.background = Qt::transparent;
            resolved.text = colors.textDisabled;
        } else {
            resolved.background = pressed ? colors.subtleTertiary : hovered ? colors.subtleSecondary : Qt::transparent;
            resolved.text = (hovered || pressed) ? colors.textPrimary : colors.textSecondary;
        }
        return resolved;
    }

    resolved.divider = colors.strokeDivider;
    if (!enabled) {
        resolved.background = colors.controlDisabled;
        resolved.text = colors.textDisabled;
    } else {
        resolved.background = pressed ? colors.subtleTertiary
            : hovered
            ? colors.subtleSecondary
            : colors.controlDefault;
        resolved.text = (hovered || pressed) ? colors.textPrimary : colors.textSecondary;
    }
    return resolved;
}

// Closed fields use the full surface as the weight basis. The last field absorbs rounding;
// the open wheel instead reserves divider space and distributes the remaining width.
// zh_CN: 收起态以整行宽度分配字段，末段补足舍入差额；展开态滚轮先为分隔线预留空间。
template <typename Picker, typename Field, typename Measure>
void paintPickerFields(Picker& picker, const QVector<Field>& fields, Measure measure)
{
    const QRect surface(0, 0, picker.width(), qMin(picker.height(), pickerEntryHeight(picker.font())));
    if (surface.isEmpty())
        return;

    QPainter painter(&picker);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto colors = resolvePickerFieldColors(picker.fluentStyle(), picker.themeColorsRef(), picker.isEnabled(),
        picker.underMouse(), picker.isDown());
    const auto radius = picker.themeRadius().control;
    painter.setPen(Qt::NoPen);
    painter.setBrush(colors.background);
    painter.drawRoundedRect(QRectF(surface), radius, radius);
    if (colors.border != Qt::transparent) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(colors.border, 1.0));
        painter.drawRoundedRect(QRectF(surface).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    }

    QVarLengthArray<int, 3> weights;
    int totalWeight = 0;
    for (const auto field : fields) {
        const int weight = measure(field);
        weights.append(weight);
        totalWeight += weight;
    }

    int x = surface.left();
    int remaining = surface.width();
    painter.setFont(picker.font());
    for (int i = 0; i < fields.size(); ++i) {
        const int width = i == fields.size() - 1
            ? remaining
            : qMin(remaining, qMax(32, qRound(double(surface.width()) * weights.at(i) / totalWeight)));
        if (i > 0) {
            painter.setPen(colors.divider);
            painter.drawLine(x, surface.top() + 1, x, surface.bottom() - 1);
        }

        const auto field = fields.at(i);
        const QRect segment(x, surface.top(), width, surface.height());
        const QRect textRect = segment.adjusted(kPickerFieldPadding, 0, -kPickerFieldPadding, 0);
        const QString text = picker.fieldDisplayText(field);
        painter.setPen(colors.text);
        painter.drawText(textRect, Qt::AlignVCenter | picker.fieldTextAlignment(field),
            painter.fontMetrics().elidedText(text, Qt::ElideRight, textRect.width()));
        x += width;
        remaining -= width;
    }
}

// Keep the active wheel row on the closed field's visual axis. When the card
// cannot fit at that position, containment takes precedence over alignment.
// zh_CN: 让滚轮当前行与收起字段保持同轴；空间不足时优先保证卡片完整可见。
inline QPoint alignedWheelFlyoutPosition(const QWidget* owner,
    const QSize& outerSize,
    int shadowMargin,
    int selectedRowCenterY,
    bool clampToWindow,
    int windowMargin = 4)
{
    QWidget* top = overlay::presentedTopLevel(owner);
    if (!top)
        return QPoint();

    const QRect anchorRect = overlay::presentedRectInTopLevel(owner);
    const QSize cardSize = overlay::visibleCardSize(outerSize, shadowMargin);
    QPoint cardTopLeft(anchorRect.left(), anchorRect.center().y() - selectedRowCenterY);
    if (clampToWindow) {
        cardTopLeft = overlay::clampCardTopLeft(cardTopLeft, cardSize, overlay::overlaySurfaceRect(top), windowMargin);
    }
    return overlay::outerTopLeftForVisibleCard(cardTopLeft, shadowMargin);
}

} // namespace fluent::date_time::detail

#endif // FLUENTQT_COMPONENTS_DATE_TIME_PRIVATE_PICKERFLYOUTGEOMETRY_P_H
