#pragma once

#include <QApplication>
#include <QCursor>
#include <QHeaderView>
#include <QPaintEvent>
#include <QPainter>

#include "components/foundation/FluentElement.h"
#include "design/Spacing.h"
#include "design/Typography.h"

namespace fluent::collections::detail {

inline constexpr int collectionHeaderHeight = ::Spacing::ControlHeight::Standard + ::Spacing::XSmall;
inline constexpr int collectionCellInset = ::Spacing::Medium;

inline QFont collectionHeaderFont(const FluentElement& owner)
{
    QFont font = owner.themeFont(Typography::FontRole::Caption).toQFont();
    font.setStyleName(QString());
    font.setWeight(QFont::DemiBold);
    return font;
}

// Keep section layout, resizing and sorting in QHeaderView. Both views share
// the surface, typography and divider treatment of their built-in headers.
// zh_CN: 布局、调整列宽和排序交给 Qt，两种视图的内置表头共用绘制逻辑。
class CollectionHeaderView : public QHeaderView {
public:
    CollectionHeaderView(Qt::Orientation orientation, QWidget* parent, const FluentElement& owner)
        : QHeaderView(orientation, parent), m_owner(owner)
    {
        setMouseTracking(true);
        viewport()->setMouseTracking(true);
        viewport()->setAutoFillBackground(false);
        setHighlightSections(false);
        setDefaultAlignment(orientation == Qt::Horizontal ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QHeaderView::paintEvent(event);
        // Native styles can paint their own color beyond the last section.
        const bool horizontal = orientation() == Qt::Horizontal;
        const QRect bounds = viewport()->rect();
        const int used = qMax(0, length() - offset());
        if (used >= (horizontal ? bounds.width() : bounds.height()))
            return;
        QRect empty = bounds;
        if (horizontal) {
            empty.setLeft(used);
            empty = QStyle::visualRect(layoutDirection(), bounds, empty);
        } else {
            empty.setTop(used);
        }
        empty = empty.intersected(event->rect());
        if (!empty.isEmpty()) {
            QPainter painter(viewport());
            painter.fillRect(empty, palette().brush(QPalette::Button));
        }
    }

    void paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const override
    {
        if (!painter || !rect.isValid() || !model())
            return;

        const auto& colors = m_owner.themeColorsRef();
        const QPoint pointer = viewport()->mapFromGlobal(QCursor::pos());
        const bool hovered = isEnabled() && underMouse() && rect.contains(pointer);
        const bool pressed = hovered && QApplication::mouseButtons().testFlag(Qt::LeftButton);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->fillRect(rect, palette().brush(QPalette::Button));
        if (pressed)
            painter->fillRect(rect, colors.subtleTertiary);
        else if (hovered)
            painter->fillRect(rect, colors.subtleSecondary);

        const bool horizontal = orientation() == Qt::Horizontal;
        painter->setPen(QPen(colors.strokeDivider, 1.0));
        if (horizontal) {
            painter->drawLine(rect.bottomLeft(), rect.bottomRight());
            const bool rtl = layoutDirection() == Qt::RightToLeft;
            const int edge = sectionViewportPosition(logicalIndex) + (rtl ? 0 : sectionSize(logicalIndex) - 1);
            const int adjacent = logicalIndexAt(edge + (rtl ? -1 : 1));
            if (adjacent >= 0 && adjacent != logicalIndex) {
                const qreal x = rtl ? rect.left() + 0.5 : rect.right() - 0.5;
                painter->drawLine(QPointF(x, rect.top() + ::Spacing::Small),
                    QPointF(x, rect.bottom() - ::Spacing::Small));
            }
        } else {
            painter->drawLine(rect.topRight(), rect.bottomRight());
            painter->drawLine(rect.bottomLeft(), rect.bottomRight());
        }

        QColor foreground = isEnabled() ? colors.textSecondary : colors.textDisabled;
        const QVariant foregroundRole = model()->headerData(logicalIndex, orientation(), Qt::ForegroundRole);
        if (foregroundRole.canConvert<QBrush>()) {
            const QBrush brush = qvariant_cast<QBrush>(foregroundRole);
            if (brush.style() != Qt::NoBrush)
                foreground = brush.color();
        }
        painter->setPen(foreground);

        QFont headerFont = font();
        const QVariant fontRole = model()->headerData(logicalIndex, orientation(), Qt::FontRole);
        if (fontRole.canConvert<QFont>())
            headerFont = qvariant_cast<QFont>(fontRole);
        painter->setFont(headerFont);

        Qt::Alignment alignment = defaultAlignment();
        const QVariant alignmentRole = model()->headerData(logicalIndex, orientation(), Qt::TextAlignmentRole);
        if (alignmentRole.isValid())
            alignment = static_cast<Qt::Alignment>(alignmentRole.toInt());

        const bool sorted = horizontal && isSortIndicatorShown() && sortIndicatorSection() == logicalIndex;
        if (sorted && isEnabled())
            painter->setPen(colors.textPrimary);
        const QRect contentRect = horizontal ? contentBounds(rect) : rect;
        QRect textRect = contentRect.adjusted(horizontal ? collectionCellInset : ::Spacing::XSmall, 0,
            horizontal ? -(sorted ? ::Spacing::XLarge : collectionCellInset) : -::Spacing::XSmall, 0);
        if (horizontal) {
            textRect = QStyle::visualRect(layoutDirection(), contentRect, textRect);
            const auto decoration = model()->headerData(logicalIndex, orientation(), Qt::DecorationRole);
            if (decoration.isValid()) {
                QIcon icon = qvariant_cast<QIcon>(decoration);
                if (icon.isNull())
                    icon = QIcon(qvariant_cast<QPixmap>(decoration));
                if (!icon.isNull()) {
                    const int side = qBound(0, iconSize().width(), qMax(0, qMin(textRect.height(), textRect.width())));
                    const bool rtl = isRightToLeft();
                    const int x = rtl ? textRect.right() - side + 1 : textRect.left();
                    icon.paint(painter, QRect(x, textRect.y(), side, textRect.height()));
                    const int inset = side + ::Spacing::XSmall;
                    textRect.adjust(rtl ? 0 : inset, 0, rtl ? -inset : 0, 0);
                }
            }
        }
        const QString text = model()->headerData(logicalIndex, orientation(), Qt::DisplayRole).toString();
        const QFontMetrics metrics(headerFont);
        painter->drawText(textRect, alignment, metrics.elidedText(text, Qt::ElideRight, textRect.width()));

        if (sorted) {
            const bool rtl = layoutDirection() == Qt::RightToLeft;
            const int textWidth = qBound(0, metrics.horizontalAdvance(text), qMax(0, textRect.width()));
            const auto visual = QStyle::visualAlignment(layoutDirection(), alignment);
            const int left = visual.testFlag(Qt::AlignHCenter) ? textRect.center().x() - textWidth / 2
                : visual.testFlag(Qt::AlignRight)
                ? textRect.right() - textWidth
                : textRect.left();
            const qreal centerX = rtl ? left - ::Spacing::Standard : left + textWidth + ::Spacing::Standard;
            const qreal centerY = rect.center().y() + 0.5;
            painter->translate(centerX, centerY);
            painter->rotate(sortAngle());
            Typography::Icons::paintGlyph(*painter, QRectF(-8, -8, 16, 16),
                QStringLiteral("ic_fluent_arrow_up_16_regular"), 16);
        }
        painter->restore();
    }

    virtual QRect contentBounds(const QRect& rect) const { return rect; }
    virtual qreal sortAngle() const { return sortIndicatorOrder() == Qt::AscendingOrder ? 0.0 : 180.0; }

private:
    const FluentElement& m_owner;
};

} // namespace fluent::collections::detail
