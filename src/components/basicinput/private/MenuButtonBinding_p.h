#pragma once

#include "MenuButtonAccessibility_p.h"

#include <QMenu>
#include <QPointer>
#include <QTimer>

namespace fluent::basicinput::detail {

// The menu remains borrowed. Button types decide which pointer and keyboard actions open it.
// zh_CN: 菜单由调用方持有；各按钮独立决定打开菜单的鼠标与键盘行为。
template <typename ButtonType, typename SetOpen>
void bindButtonMenu(ButtonType* button, QPointer<QMenu>& current, QMenu* next, SetOpen setOpen)
{
    if (current == next)
        return;

    QPointer<ButtonType> guard(button);
    const bool hadMenu = !current.isNull();
    const QPointer<QMenu> menu(next);
    if (current)
        QObject::disconnect(current.data(), nullptr, button, nullptr);
    setOpen(false);
    if (!guard)
        return;
    current = menu;
    if (menu) {
        QObject::connect(menu.data(), &QMenu::aboutToShow, button, [button, menu, setOpen] {
            // Empty QMenu can emit aboutToShow without aboutToHide.
            QTimer::singleShot(0, button, [button, menu, setOpen] {
                if (menu && menu == button->menu() && menu->isEmpty() && !menu->isVisible())
                    setOpen(false);
            });
            setOpen(true);
        });
        QObject::connect(menu.data(), &QMenu::aboutToHide, button, [setOpen] { setOpen(false); });
        QObject::connect(menu.data(), &QObject::destroyed, button, [guard, setOpen] {
            setOpen(false);
            if (guard)
                notifyMenuButtonMenuAccessibility(guard.data(), true);
            if (guard)
                emit guard->menuChanged();
        });
        setOpen(menu->isVisible());
    }
    if (guard)
        notifyMenuButtonMenuAccessibility(button, hadMenu != !current.isNull());
    if (guard)
        emit button->menuChanged();
}

} // namespace fluent::basicinput::detail
