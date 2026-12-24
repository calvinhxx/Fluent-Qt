#pragma once

#include <QAbstractItemView>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <functional>

namespace fluent::collections::detail {

// One request at a time. The view owns focus, editor routing and menu policy.
// zh_CN: 按次处理复制。焦点、编辑器和菜单策略仍由视图管理。
class CollectionClipboard {
public:
    enum Scope { Cell, Row, Selection };

    template <typename View>
    explicit CollectionClipboard(View* view)
        : m_view(view), m_completed([view](bool success) { emit view->copyCompleted(success); })
    {}

    void copy(Scope scope, const QModelIndex& index = {}, bool includeHeaders = false) const;
    bool showMenu(const QPoint& point, bool keyboard) const;

    template <typename View> static bool handleKey(View* view, QKeyEvent* event, bool copySelection)
    {
        if (copySelection && event->matches(QKeySequence::Copy)) {
            event->accept();
            view->copySelection();
            return true;
        }
        if (view->isCopyMenuEnabled()
            && (event->key() == Qt::Key_Menu
                || (event->key() == Qt::Key_F10 && event->modifiers() == Qt::ShiftModifier))
            && CollectionClipboard(view).showMenu({}, true)) {
            event->accept();
            return true;
        }
        return false;
    }

private:
    QAbstractItemView* m_view;
    std::function<void(bool)> m_completed;
};

} // namespace fluent::collections::detail
