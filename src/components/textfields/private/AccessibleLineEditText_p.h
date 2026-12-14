#pragma once

#include <QAccessible>
#include <QFontMetrics>
#include <QLineEdit>
#include <QPointer>

#include <limits>

#if QT_CONFIG(accessibility)
namespace fluent::textfields::detail {

// Share the single-line text interfaces only. Roles, actions and value semantics
// remain on each widget's accessible adapter.
// zh_CN: 仅共享单行文本操作，各控件保留自己的角色、动作和值语义。
class AccessibleLineEditText : public QAccessibleTextInterface, public QAccessibleEditableTextInterface {
public:
    void selection(int selectionIndex, int* startOffset, int* endOffset) const override
    {
        if (startOffset)
            *startOffset = -1;
        if (endOffset)
            *endOffset = -1;
        if (!view() || selectionIndex != 0 || !view()->hasSelectedText())
            return;
        const int start = view()->selectionStart();
        if (startOffset)
            *startOffset = start;
        if (endOffset)
            *endOffset = start + view()->selectedText().size();
    }

    int selectionCount() const override { return view() && view()->hasSelectedText() ? 1 : 0; }

    void addSelection(int startOffset, int endOffset) override { applySelection(startOffset, endOffset); }

    void removeSelection(int selectionIndex) override
    {
        if (view() && selectionIndex == 0)
            view()->deselect();
    }

    void setSelection(int selectionIndex, int startOffset, int endOffset) override
    {
        if (selectionIndex == 0)
            applySelection(startOffset, endOffset);
    }

    int cursorPosition() const override { return view() ? view()->cursorPosition() : 0; }

    void setCursorPosition(int position) override
    {
        if (view())
            view()->setCursorPosition(qBound(0, position, characterCount()));
    }

    QString text(int startOffset, int endOffset) const override
    {
        if (!view())
            return {};
        const QString content = view()->text();
        const int start = qBound(0, startOffset, content.size());
        const int end = endOffset < 0 ? content.size() : qBound(start, endOffset, content.size());
        return content.mid(start, end - start);
    }

    int characterCount() const override { return view() ? view()->text().size() : 0; }

    QRect characterRect(int offset) const override
    {
        QLineEdit* box = view();
        if (!box || offset < 0 || offset > characterCount())
            return {};
        const QFontMetrics metrics(box->font());
        const int y = qMax(0, box->height() - 16);
        int first = -1;
        int last = -1;
        int nearestX = 0;
        int nearestDistance = std::numeric_limits<int>::max();
        for (int x = 0; x < box->width(); ++x) {
            const int candidate = box->cursorPositionAt(QPoint(x, y));
            const int distance = qAbs(candidate - offset);
            if (distance < nearestDistance) {
                nearestDistance = distance;
                nearestX = x;
            }
            if (candidate == offset) {
                if (first < 0)
                    first = x;
                last = x;
            }
        }
        if (first < 0)
            first = last = nearestX;
        const int textHeight = qMax(1, metrics.height());
        const QRect local(first, qMax(0, y - textHeight / 2), qMax(1, last - first + 1), textHeight);
        return QRect(box->mapToGlobal(local.topLeft()), local.size());
    }

    int offsetAtPoint(const QPoint& point) const override
    {
        return view() ? view()->cursorPositionAt(view()->mapFromGlobal(point)) : -1;
    }

    void scrollToSubstring(int, int endIndex) override { setCursorPosition(endIndex); }

    QString attributes(int, int* startOffset, int* endOffset) const override
    {
        if (startOffset)
            *startOffset = 0;
        if (endOffset)
            *endOffset = characterCount();
        return {};
    }

    void deleteText(int startOffset, int endOffset) override { replaceText(startOffset, endOffset, {}); }

    void insertText(int offset, const QString& value) override { replaceText(offset, offset, value); }

    void replaceText(int startOffset, int endOffset, const QString& replacement) override
    {
        if (!canEditText())
            return;
        QString content = view()->text();
        const int start = qBound(0, startOffset, content.size());
        const int end = qBound(start, endOffset, content.size());
        content.replace(start, end - start, replacement);
        QPointer<QLineEdit> editor(view());
        editor->setText(content);
        if (editor)
            editor->setCursorPosition(start + replacement.size());
    }

protected:
    virtual QLineEdit* view() const = 0;
    bool canEditText() const { return view() && view()->isEnabled() && !view()->isReadOnly(); }

private:
    void applySelection(int startOffset, int endOffset)
    {
        if (!view())
            return;
        const int start = qBound(0, startOffset, characterCount());
        const int end = qBound(start, endOffset, characterCount());
        view()->setSelection(start, end - start);
    }
};

} // namespace fluent::textfields::detail
#endif
