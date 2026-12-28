#include "Inspector.h"
#include "components/basicinput/CheckBox.h"
#include "components/basicinput/RadioButton.h"
#include "components/basicinput/private/SelectionButtonGeometry_p.h"

#include <QFontMetrics>
#include <QJsonArray>
#include <QRegion>

namespace fluent::diagnostics {
namespace {

QJsonArray rectangles(const QRegion& region)
{
    QJsonArray parts;
    for (const QRect& rect : region)
        parts.append(QJsonObject{{"x", rect.x()}, {"y", rect.y()}, {"width", rect.width()}, {"height", rect.height()}});
    return parts;
}

QRegion shape(const QWidget* widget)
{
    return widget->mask().isEmpty() ? QRegion(widget->rect()) : widget->mask() & widget->rect();
}

// Walk the stacking order once per ancestor. Transparent decoration must not block its owner.
// zh_CN: 按层级检查上方的同级控件，忽略鼠标穿透的装饰层。
QRegion reachableRegion(QWidget* widget)
{
    if (!widget->isVisible() || !widget->isEnabled())
        return {};
    QRegion available(widget->rect());
    QPoint offset;
    QWidget* previous = nullptr;
    for (auto* parent = widget; parent; parent = parent->parentWidget()) {
        if (parent->testAttribute(Qt::WA_TransparentForMouseEvents))
            return {};
        available &= shape(parent).translated(-offset);
        bool above = !previous;
        for (auto* child : parent->children()) {
            if (child == previous) {
                above = true;
                continue;
            }
            if (!above || !child->isWidgetType())
                continue;
            const auto* layer = static_cast<QWidget*>(child);
            if (layer->isWindow() || !layer->isVisible() || layer->testAttribute(Qt::WA_TransparentForMouseEvents))
                continue;
            if (available.intersects(layer->geometry().translated(-offset)))
                available -= shape(layer).translated(layer->pos() - offset);
        }
        if (available.isEmpty() || parent->isWindow())
            break;
        previous = parent;
        offset += parent->pos();
    }
    return available;
}

QRect labelRect(const QAbstractButton& button, const QFont& font, int inset, int size, int gap)
{
    if (button.text().isEmpty())
        return {};
    const auto area = basicinput::detail::selectionTextRect(button, inset, size, gap);
    if (area.isEmpty())
        return {};
    const auto align = QStyle::visualAlignment(button.layoutDirection(), Qt::AlignVCenter | Qt::AlignLeft);
    return QFontMetrics(font).boundingRect(area, align, button.text()).intersected(area);
}

} // namespace

QJsonObject Inspector::hitRegions(QWidget* widget)
{
    if (!widget)
        return {};
    QRect label;
    QRect target = widget->rect();
    const char* basis = "bounds";
    if (auto* check = qobject_cast<basicinput::CheckBox*>(widget)) {
        basis = "selection";
        target = basicinput::detail::selectionHitRect(*check);
        label = labelRect(*check, check->font(), check->boxMargin(), check->boxSize(), check->textGap());
    } else if (auto* radio = qobject_cast<basicinput::RadioButton*>(widget)) {
        basis = "selection";
        target = basicinput::detail::selectionHitRect(*radio);
        const int desired = radio->themeSpacing().gap.tight;
        const int inset = basicinput::detail::radioInset(radio->width(), radio->sizeHint().width() - 2 * desired,
            desired);
        label = labelRect(*radio, radio->textFont(), inset, radio->circleSize(), radio->textGap());
    }
    const QRegion hit = reachableRegion(widget) & target;
    return {{"basis", QString::fromLatin1(basis)}, {"hit", rectangles(hit)}, {"label", rectangles(label)},
        {"blocked", rectangles(QRegion(target) - hit)}, {"inactive", rectangles(QRegion(widget->rect()) - target)},
        {"unreachable_label", rectangles(QRegion(label) - hit)}};
}

} // namespace fluent::diagnostics
