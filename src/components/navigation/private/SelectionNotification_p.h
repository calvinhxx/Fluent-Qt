#pragma once

#include <QPointer>
#include <type_traits>

namespace fluent::navigation {
class SelectorBar;

namespace detail {

// A slot may delete the sender or replace the selection, even returning to the same index.
// zh_CN: 槽函数可能销毁发送者或再次选中同一索引。旧轮次不再发送后续信号。
template <class View> bool publishSelection(View* view, quint64& revision)
{
    const QPointer<View> guard(view);
    const auto change = ++revision;
    const int index = view->selectedIndex();
    emit view->selectedIndexChanged(index);
    if (guard && revision == change)
        emit view->currentChanged(index);
    if constexpr (std::is_same_v<View, SelectorBar>) {
        if (guard && revision == change)
            emit view->selectionChanged(index, view->selectedItem());
    }
    return !guard.isNull();
}

} // namespace detail
} // namespace fluent::navigation
