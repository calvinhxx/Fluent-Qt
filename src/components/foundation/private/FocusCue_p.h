#pragma once

#include <QFocusEvent>
#include <QKeyEvent>

namespace fluent::detail {

inline bool keyboardFocusReason(Qt::FocusReason reason)
{
    return reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason || reason == Qt::ShortcutFocusReason;
}

// Restoring a popup or reactivating a window must preserve the previous cue.
// zh_CN: 弹层关闭或窗口重新激活时，保留原来的焦点提示状态。
inline bool focusCueOnEntry(Qt::FocusReason reason, bool previous)
{
    return reason == Qt::MouseFocusReason ? false : keyboardFocusReason(reason) || previous;
}

// A click on the focused button has no FocusIn. Composite controls can also
// handle activation keys before keyPressEvent reaches their button.
// zh_CN: 再次点击不会触发 FocusIn。复合控件也可能先于按钮处理按键。
inline bool focusCueForInput(const QEvent* event, bool previous)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::TouchBegin:
    case QEvent::TabletPress:
        return false;
    case QEvent::ShortcutOverride:
    case QEvent::KeyPress: {
        const auto key = static_cast<const QKeyEvent*>(event)->key();
        return previous
            || (key != Qt::Key_Control && key != Qt::Key_Shift && key != Qt::Key_Alt && key != Qt::Key_Meta);
    }
    default:
        return previous;
    }
}

} // namespace fluent::detail
