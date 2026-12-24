#pragma once

#include <QAbstractItemView>
#include <QApplication>
#include <QMouseEvent>
#include <QStyledItemDelegate>

#include "compatibility/InputEventCompat.h"
#include "components/foundation/private/SelectionCheckIndicator_p.h"
#include "design/Spacing.h"

namespace fluent::collections::detail {

// Both views supply the final cell bounds. Extend Qt's checkbox hit test only
// into the extra pixels occupied by the Fluent indicator.
// zh_CN: 视图先确定单元格内容区域。只补足 Fluent 复选框超出原生命中区域的部分。
class CollectionCellDelegate : public QStyledItemDelegate {
protected:
    explicit CollectionCellDelegate(QAbstractItemView* host) : QStyledItemDelegate(host), m_host(host) {}

    bool cellEditorEvent(QEvent* event,
        QAbstractItemModel* model,
        const QStyleOptionViewItem& option,
        const QModelIndex& index)
    {
        if (event && model
            && (event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonDblClick)
            && (option.state & QStyle::State_Enabled) && (index.flags() & Qt::ItemIsUserCheckable)
            && (index.flags() & Qt::ItemIsEnabled)) {
            const auto* mouse = static_cast<const QMouseEvent*>(event);
            const QPoint pos = fluentMousePos(mouse);
            auto content = option;
            initStyleOption(&content, index);
            QRect raw, box;
            if (mouse->button() == Qt::LeftButton && content.features.testFlag(QStyleOptionViewItem::HasCheckIndicator)
                && checkIndicatorMetrics(content, &raw, &box) && box.contains(pos) && !raw.contains(pos)) {
                if (event->type() == QEvent::MouseButtonDblClick)
                    return true;
                const Qt::CheckState next = index.flags().testFlag(Qt::ItemIsUserTristate)
                    ? static_cast<Qt::CheckState>((content.checkState + 1) % 3)
                    : (content.checkState == Qt::Checked ? Qt::Unchecked : Qt::Checked);
                return model->setData(index, static_cast<int>(next), Qt::CheckStateRole);
            }
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

    void paintCellContent(QPainter* painter,
        QStyleOptionViewItem& content,
        const FluentElement& theme,
        const FluentElement::Colors& colors,
        bool hovered) const
    {
        const bool enabled = content.state & QStyle::State_Enabled;
        if (content.features.testFlag(QStyleOptionViewItem::HasCheckIndicator)) {
            QRect rawCheck, checkRect;
            if (checkIndicatorMetrics(content, &rawCheck, &checkRect)) {
                QColor idleStroke = colors.strokeStrong;
                if (idleStroke.alpha() < 255)
                    idleStroke.setAlphaF(idleStroke.alphaF() * 0.65);
                ::fluent::detail::paintSelectionCheckIndicator(*painter, checkRect, colors, theme.themeRadius().control,
                    content.checkState, hovered, enabled, idleStroke);
                const QRect occupied = checkRect.united(rawCheck);
                const int nativeTextMargin =
                    m_host->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, &content, m_host) + 1;
                const int checkTextGap = qMax(0, ::Spacing::Gap::Normal - nativeTextMargin);
                if (content.direction == Qt::RightToLeft)
                    content.rect.setRight(qMax(content.rect.left(), occupied.left() - checkTextGap));
                else
                    content.rect.setLeft(qMin(content.rect.right(), occupied.right() + checkTextGap));
            }
            content.features &= ~QStyleOptionViewItem::HasCheckIndicator;
            content.checkState = Qt::Unchecked;
        }
        const QWidget* widget = content.widget;
        QStyle* style = (widget && widget->style()) ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &content, painter, widget);
    }

private:
    bool checkIndicatorMetrics(const QStyleOptionViewItem& content, QRect* rawOut, QRect* boxOut) const
    {
        const auto* view = qobject_cast<const QAbstractItemView*>(content.widget);
        const QStyle* style = (view && view->style()) ? view->style() : m_host->style();
        const QRect raw = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &content, view ? view : m_host);
        if (!raw.isValid() || raw.isEmpty())
            return false;
        const int boxSize = qBound(14, qMin(18, content.rect.height() - 8), 18);
        QRect box(0, 0, boxSize, boxSize);
        box.moveCenter(raw.center());
        if (box.top() < content.rect.top())
            box.moveTop(content.rect.top());
        if (box.bottom() > content.rect.bottom())
            box.moveBottom(content.rect.bottom());
        if (box.left() < content.rect.left())
            box.moveLeft(content.rect.left());
        if (box.right() > content.rect.right())
            box.moveRight(content.rect.right());
        if (rawOut)
            *rawOut = raw;
        if (boxOut)
            *boxOut = box;
        return true;
    }

    QAbstractItemView* m_host;
};

} // namespace fluent::collections::detail
