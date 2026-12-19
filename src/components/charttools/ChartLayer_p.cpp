#include "ChartLayer_p.h"
#include <QSet>
#include <QPainter>
#include "design/Typography.h"
#include "compatibility/InputEventCompat.h"
#include <QApplication>
#include <QScopedValueRollback>
#include <algorithm>
#include <cmath>

namespace fluent::charttools::detail {
using charts::ChartView;
using charts::ChartViewport;

bool supported(const ChartView* view)
{
    return view
        && (view->chartType() == ChartView::Line || view->chartType() == ChartView::Area
            || view->chartType() == ChartView::Scatter);
}

void AxisGroup::syncRange(ChartView* source)
{
    if (syncing || !supported(source))
        return;
    QScopedValueRollback<bool> lock(syncing, true);
    const bool automatic = source->isAutoRange();
    const double lo = source->minimumX(), hi = source->maximumX();
    const auto targets = members;
    for (const auto& layer : targets) {
        if (!layer || layer->group.get() != this || !supported(layer->chart) || layer->chart == source)
            continue;
        if (automatic)
            layer->chart->resetXRange();
        else
            layer->chart->setXRange(lo, hi);
    }
}

void AxisGroup::syncCursor(std::optional<double> x)
{
    for (const auto& layer : members) {
        if (layer && layer->cursorX != x) {
            layer->cursorX = x;
            layer->update();
        }
    }
}

void AxisGroup::remove(ChartLayer* member)
{
    members.erase(
        std::remove_if(members.begin(), members.end(), [&](const auto& layer) { return !layer || layer == member; }),
        members.end());
    syncCursor({});
    if (members.size() == 1 && members.first())
        members.first()->group.reset();
}

ChartLayer::ChartLayer(ChartView* view, ChartToolsSession* owner, QObject* scope)
    : ChartExtension(scope), chart(view), session(owner)
{
    connect(view, &ChartView::xRangeChanged, this, [this] {
        cancelDrag();
        if (auto link = group)
            link->syncRange(chart);
    });
    connect(view, &ChartView::currentPointChanged, this, [this](int index, int row) {
        if (!group || !supported(chart))
            return;
        const auto* model = chart->seriesModel(index);
        if (model && row >= 0)
            group->syncCursor(model->pointAt(row).x());
        else
            group->syncCursor({});
    });
    connect(view, &ChartView::modelChanged, this, [this] {
        if (!chart)
            return;
        QSet<charts::ChartModel*> retained;
        for (int i = 0; i < chart->seriesCount(); ++i)
            retained.insert(chart->seriesModel(i));
        for (auto it = mappings.begin(); it != mappings.end();)
            if (it.key() && !retained.contains(it.key()))
                it = mappings.erase(it);
            else
                ++it;
        trends.erase(std::remove_if(trends.begin(), trends.end(),
                         [&](const auto& model) { return !model || !retained.contains(model); }),
            trends.end());
        cancelDrag();
        if (group)
            group->syncCursor({});
    });
    connect(view, &ChartView::chartTypeChanged, this, [this] {
        cancelDrag();
        if (group)
            group->syncCursor({});
        update();
    });
}

void ChartLayer::unlink()
{
    if (auto link = std::move(group))
        link->remove(this);
    cursorX.reset();
    update();
}

void ChartLayer::detach()
{
    if (chart) {
        chart->detachExtension(this);
        disconnect(chart, nullptr, this, nullptr);
    }
    chart.clear();
    session.clear();
    unlink();
}

void ChartLayer::update() const
{
    if (chart)
        chart->update();
}

void ChartLayer::clearMarks()
{
    mappings.clear();
    marks.clear();
    trends.clear();
    update();
}

void ChartLayer::cancelDrag()
{
    if (origin) {
        origin.reset();
        update();
    }
}

ChartLayer::Input ChartLayer::input(QEvent* event, const ChartViewport& frame)
{
    if (!chart || !session || (!brush && !group))
        return Ignored;
    const auto type = event->type();
    if (type == QEvent::Resize || type == QEvent::Hide || type == QEvent::WindowDeactivate
        || type == QEvent::EnabledChange || type == QEvent::FocusOut || type == QEvent::UngrabMouse || !supported(chart)
        || !chart->isEnabled() || chart->isLoading()) {
        cancelDrag();
        if (group)
            group->syncCursor({});
        return Ignored;
    }
    if (type == QEvent::KeyPress && origin && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
        cancelDrag();
        return Handled;
    }
    if (type == QEvent::Leave && group)
        group->syncCursor({});
    if (type != QEvent::MouseButtonPress && type != QEvent::MouseMove && type != QEvent::MouseButtonRelease)
        return Ignored;
    auto* mouse = static_cast<QMouseEvent*>(event);
    const QPointF pos = fluentMousePos(mouse);
    const auto& plot = frame.plot;
    if (plot.width() < 2 || plot.height() < 2 || !chart->model())
        return Ignored;
    const double x = std::clamp(pos.x(), plot.left(), plot.right());
    if (type == QEvent::MouseButtonPress && brush && mouse->button() == Qt::LeftButton
        && mouse->modifiers().testFlag(Qt::ShiftModifier) && plot.contains(pos)) {
        origin = end = x;
        if (group)
            group->syncCursor({});
        update();
        startFrame = frame;
        return BeginDrag;
    }
    if (type == QEvent::MouseMove) {
        if (origin) {
            end = x;
            update();
            return Handled;
        }
        if (group)
            group->syncCursor(plot.contains(pos) ? std::optional<double>(frame.xAt(x)) : std::nullopt);
    }
    if (type == QEvent::MouseButtonRelease && mouse->button() == Qt::LeftButton && origin) {
        const double start = *origin;
        cancelDrag();
        if (std::abs(x - start) >= QApplication::startDragDistance())
            session->brushX(chart, startFrame.xAt(std::min(start, x)), startFrame.xAt(std::max(start, x)));
        return Handled;
    }
    return Ignored;
}

void ChartLayer::resetColors()
{
    for (auto& mapping : mappings)
        mapping.colors.clear();
}

QColor ChartLayer::scatterColor(int series, const QPointF& value, const QColor& fallback) const
{
    if (!chart || mappings.isEmpty() || !std::isfinite(value.y()))
        return fallback;
    auto it = mappings.constFind(chart->seriesModel(series));
    if (it == mappings.cend())
        it = mappings.constFind(nullptr);
    if (it == mappings.cend())
        return fallback;
    const auto& map = it.value();
    const double scale = std::max({std::abs(map.minimum), std::abs(map.maximum), 1.});
    const double span = map.maximum / scale - map.minimum / scale;
    const double y = std::clamp(value.y(), map.minimum, map.maximum);
    const int key = span > 0 ? std::clamp(qRound(255 * ((y / scale - map.minimum / scale) / span)), 0, 255) : 0;
    if (map.colors.isEmpty())
        map.colors.resize(256);
    auto& color = map.colors[key];
    if (!color.isValid()) {
        const auto channel = [key](int a, int b) { return a + qRound((b - a) * (key / 255.)); };
        color = readableColor(*chart,
            QColor(channel(map.low.red(), map.high.red()), channel(map.low.green(), map.high.green()),
                channel(map.low.blue(), map.high.blue())));
    }
    return color;
}

namespace {
// Fit only the current projection. Cost is bounded by the chart's render budget.
void paintTrend(QPainter& painter, const QVector<charts::ChartPoint>& points, const QRectF& plot)
{
    double meanX = 0, meanY = 0, xx = 0, xy = 0;
    int count = 0;
    for (const auto& vertex : points) {
        if (!plot.contains(vertex.position))
            continue;
        ++count;
        const double dx = vertex.position.x() - meanX;
        meanX += dx / count;
        meanY += (vertex.position.y() - meanY) / count;
        xx += dx * (vertex.position.x() - meanX);
        xy += dx * (vertex.position.y() - meanY);
    }
    if (xx <= 0)
        return;
    // Clip before dashing. Choose the better-conditioned axis for steep lines.
    if (std::abs(xy) > xx) {
        const auto x = [&](double y) { return meanX + (y - meanY) * (xx / xy); };
        painter.drawLine(QPointF(x(plot.top()), plot.top()), QPointF(x(plot.bottom()), plot.bottom()));
    } else {
        const auto y = [&](double x) { return meanY + (x - meanX) * (xy / xx); };
        painter.drawLine(QPointF(plot.left(), y(plot.left())), QPointF(plot.right(), y(plot.right())));
    }
}
} // namespace

void ChartLayer::paintSeries(QPainter& p,
    const ChartViewport& frame,
    int i,
    const QVector<charts::ChartPoint>& points,
    bool interactive) const
{
    if (!supported(chart) || points.isEmpty())
        return;
    const auto& colors = chart->themeColorsRef();
    const auto ink = chart->effectiveTheme() == FluentElement::HighContrast ? colors.textPrimary : colors.accentDefault;
    if (!trends.isEmpty() && chart->seriesModel(i) && trends.contains(chart->seriesModel(i))) {
        p.setPen(QPen(ink, 1.5, Qt::DashLine));
        paintTrend(p, points, frame.plot);
    }
    // Multiple series share X only, without implying that one Y applies to all.
    if (interactive && cursorX && chart->seriesCount() == 1 && *cursorX >= frame.xMin && *cursorX <= frame.xMax) {
        const auto& plot = frame.plot;
        const double x = frame.toPixel({*cursorX, frame.yMin}).x();
        double closest = plot.width() + 1;
        std::optional<qreal> cursorY;
        for (const auto& v : points) {
            if (!v.selectable || !plot.contains(v.position))
                continue;
            const auto distance = std::abs(v.position.x() - x);
            if (distance < closest) {
                cursorY = v.position.y();
                closest = distance;
            }
        }
        if (cursorY) {
            p.setPen(QPen(ink, 1, Qt::DotLine));
            p.drawLine(QPointF(plot.left(), *cursorY), QPointF(plot.right(), *cursorY));
        }
    }
}

void ChartLayer::paintOverlay(QPainter& p, const ChartViewport& frame, bool interactive) const
{
    if (!supported(chart))
        return;
    const auto& plot = frame.plot;
    const auto& colors = chart->themeColorsRef();
    const bool high = chart->effectiveTheme() == FluentElement::HighContrast;
    const auto ink = high ? colors.textPrimary : colors.accentDefault;
    if (!marks.isEmpty())
        p.setFont(chart->themeFont(Typography::FontRole::Caption).toQFont());
    const auto label = [&](const QPointF& point, const QString& text) {
        const auto fm = p.fontMetrics();
        const auto caption = fm.elidedText(text, Qt::ElideRight, std::max(0, int(plot.width()) - 16));
        if (caption.isEmpty())
            return;
        QRectF box(0, 0, fm.horizontalAdvance(caption) + 12, fm.height() + 4);
        box.moveLeft(std::clamp(point.x() + 6, plot.left(), std::max(plot.left(), plot.right() - box.width())));
        box.moveTop(
            std::clamp(point.y() - box.height() - 4, plot.top(), std::max(plot.top(), plot.bottom() - box.height())));
        p.setBrush(colors.bgSolid);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(box, 4, 4);
        p.setPen(colors.textPrimary);
        p.drawText(box, Qt::AlignCenter, caption);
    };
    for (const auto& mark : marks) {
        if (mark.point.y() < frame.yMin || mark.point.y() > frame.yMax)
            continue;
        const double y = frame.toPixel({frame.xMin, mark.point.y()}).y();
        if (mark.threshold) {
            p.setPen(QPen(colors.textSecondary, 1, Qt::DashLine));
            p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
            label(QPointF(plot.left(), y), mark.label);
        } else if (mark.point.x() >= frame.xMin && mark.point.x() <= frame.xMax) {
            const QPointF position = frame.toPixel(mark.point);
            p.setPen(QPen(ink, 1.5));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(position, 6, 6);
            label(position, mark.label);
        }
    }
    if (!interactive)
        return;
    if (cursorX && *cursorX >= frame.xMin && *cursorX <= frame.xMax) {
        const double x = frame.toPixel({*cursorX, frame.yMin}).x();
        p.setPen(QPen(ink, 1, Qt::DotLine));
        p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    }
    if (origin) {
        QColor fill = ink;
        fill.setAlpha(high ? 0 : 40);
        p.setPen(QPen(ink, 1.5));
        p.setBrush(fill);
        p.drawRect(QRectF(QPointF(*origin, plot.top()), QPointF(end, plot.bottom())).normalized());
    }
}

} // namespace fluent::charttools::detail
