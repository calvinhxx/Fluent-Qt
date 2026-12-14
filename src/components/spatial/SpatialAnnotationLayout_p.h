#pragma once

#include "SpatialItem.h"
#include "../foundation/FluentElement.h"
#include <QHash>
#include <QPainter>
#include <QPointer>
#include <algorithm>
#include <array>

namespace fluent::spatial::detail {

struct Annotation {
    QPointF anchor;
    QString text;
    int priority = 0;
    int preferred = 0;
    QPointF point{-1, -1};
    QRectF box;
};

// Snapshots keep paint and hit testing independent of the lifetime of each item's array.
struct ProjectedAnnotation {
    QPointer<SpatialItem> item;
    int index;
    QPointF point;
    QRectF box;
    QString text;
    bool selected;
    int order;
};

class AnnotationLayout {
public:
    void add(SpatialItem* item, int index, Annotation& label)
    {
        m_pending.append({item, index, &label, item->currentAnnotation() == index, int(m_pending.size())});
        auto& pins = m_cells[{bin(label.point.x()), bin(label.point.y())}].pins;
        if (pins.isEmpty() || !samePoint(pins.constLast(), label.point))
            pins.append(label.point);
    }

    QVector<ProjectedAnnotation> place(const QRectF& bounds, const QFont& font)
    {
        if (m_pending.isEmpty())
            return {};
        // Coalesce non-adjacent duplicates once and keep the hot collision scans contiguous.
        for (auto& cell : m_cells) {
            auto& pins = cell.pins;
            if (pins.size() < 3)
                continue;
            std::sort(pins.begin(), pins.end(), [](const QPointF& a, const QPointF& b) {
                return a.x() == b.x() ? a.y() < b.y() : a.x() < b.x();
            });
            pins.erase(std::unique(pins.begin(), pins.end(), samePoint), pins.end());
        }
        std::stable_sort(m_pending.begin(), m_pending.end(), [](const Entry& a, const Entry& b) {
            if (a.selected != b.selected)
                return a.selected;
            return a.label->priority > b.label->priority;
        });
        const QFontMetricsF metrics(font);
        const qreal height = std::max(30., metrics.height() + 10.);
        const qreal dy = height / 2 + 9;
        QVector<ProjectedAnnotation> result;
        result.reserve(m_pending.size());
        for (const auto& entry : m_pending) {
            auto& label = *entry.label;
            const QSizeF size(metrics.horizontalAdvance(label.text) + 20, height);
            const qreal dx = size.width() / 2 + 9;
            const std::array<QPointF, 8> offsets{
                {{0, -dy}, {0, dy}, {-dx, 0}, {dx, 0}, {-dx, -dy}, {dx, -dy}, {-dx, dy}, {dx, dy}}};
            // Retry the previous side before probing alternatives, even on the return path.
            for (int attempt = -1; attempt < int(offsets.size()); ++attempt) {
                if (attempt == label.preferred)
                    continue;
                const int side = attempt < 0 ? label.preferred : attempt;
                QRectF rect(QPointF(), size);
                rect.moveCenter(label.point + offsets[size_t(side)]);
                if (!bounds.contains(rect) || blocked(rect))
                    continue;
                label.box = rect;
                label.preferred = side;
                for (int y = bin(rect.top()); y <= bin(rect.bottom()); ++y)
                    for (int x = bin(rect.left()); x <= bin(rect.right()); ++x)
                        m_cells[{x, y}].boxes.append(rect);
                break;
            }
            result.append({entry.item, entry.index, label.point, label.box, label.text, entry.selected, entry.order});
        }
        return result;
    }

private:
    // QPointF equality is fuzzy. Only truly coincident pins can share a collision check.
    // zh_CN: 仅碰撞检测复用完全重合的坐标，避免模糊比较吞掉亚像素间距。
    static bool samePoint(const QPointF& a, const QPointF& b) { return a.x() == b.x() && a.y() == b.y(); }

    struct Entry {
        SpatialItem* item;
        int index;
        Annotation* label;
        bool selected;
        int order;
    };
    struct Cell {
        QVector<QPointF> pins;
        QVector<QRectF> boxes;
    };
    // Limit broad-phase queries to nearby logical pixels. Exact pin and box tests
    // still use the original fractional coordinates, including at cell boundaries.
    static int bin(qreal coordinate) { return int(coordinate / 64); }

    bool blocked(const QRectF& box) const
    {
        const auto padded = box.adjusted(-2, -2, 2, 2);
        const auto protectedArea = padded.adjusted(-5, -5, 5, 5);
        for (int y = bin(protectedArea.top()); y <= bin(protectedArea.bottom()); ++y) {
            for (int x = bin(protectedArea.left()); x <= bin(protectedArea.right()); ++x) {
                const auto cell = m_cells.constFind({x, y});
                if (cell == m_cells.cend())
                    continue;
                for (const auto& other : cell->boxes)
                    if (padded.intersects(other))
                        return true;
                for (const auto& pin : cell->pins)
                    if (protectedArea.contains(pin))
                        return true;
            }
        }
        return false;
    }
    QHash<QPair<int, int>, Cell> m_cells;
    QVector<Entry> m_pending;
};

inline void
drawAnnotations(QPainter& painter, const QVector<ProjectedAnnotation>& labels, const FluentElement::Colors& colors)
{
    painter.setRenderHint(QPainter::Antialiasing);
    for (const auto& label : labels) {
        if (!label.item || label.box.isEmpty())
            continue;
        painter.setPen(QPen(label.selected ? colors.accentDefault : colors.textSecondary, 1.5));
        painter.drawLine(label.point, label.box.center());
    }
    for (auto it = labels.crbegin(); it != labels.crend(); ++it) {
        if (!it->item)
            continue;
        painter.setPen(QPen(colors.bgCanvas, 1.5));
        painter.setBrush(it->selected ? colors.accentDefault : colors.textPrimary);
        painter.drawEllipse(it->point, it->selected ? 5. : 4., it->selected ? 5. : 4.);
        if (it->box.isEmpty())
            continue;
        painter.setPen(QPen(it->selected ? colors.accentDefault : colors.strokeCard, 1));
        painter.setBrush(it->selected ? colors.accentDefault : colors.bgCanvas);
        painter.drawRoundedRect(it->box, 5, 5);
        painter.setPen(it->selected ? colors.textOnAccent : colors.textPrimary);
        painter.drawText(it->box, Qt::AlignCenter, it->text);
    }
}
} // namespace fluent::spatial::detail
