#pragma once
#include "ChartToolsSession.h"
#include "../charts/ChartExtension.h"
#include <QHash>
#include <QPointer>
#include <optional>

namespace fluent::charttools::detail {

bool supported(const charts::ChartView* view);
class ChartLayer;

struct AxisGroup {
    QVector<QPointer<ChartLayer>> members;
    bool syncing = false;
    void syncRange(charts::ChartView* source);
    void syncCursor(std::optional<double> x);
    void remove(ChartLayer* layer);
};

class ChartLayer final : public charts::ChartExtension {
public:
    ChartLayer(charts::ChartView* view, ChartToolsSession* owner, QObject* scope);
    void detach();
    void clearMarks();
    void unlink();
    void update() const;
    struct Mapping {
        double minimum, maximum;
        QColor low, high;
        mutable QVector<QColor> colors;
    };
    struct Mark {
        QPointF point;
        QString label;
        bool threshold;
    };
    QPointer<charts::ChartView> chart;
    std::shared_ptr<AxisGroup> group;
    QHash<charts::ChartModel*, Mapping> mappings;
    QVector<Mark> marks;
    QVector<QPointer<charts::ChartModel>> trends;
    std::optional<double> cursorX;
    bool brush = false;
    void cancelDrag();
    Input input(QEvent* event, const charts::ChartViewport& frame) override;
    bool hasGuide() const override { return cursorX.has_value() && supported(chart); }
    void resetColors() override;
    QColor scatterColor(int series, const QPointF& value, const QColor& fallback) const override;
    void paintSeries(QPainter& painter,
        const charts::ChartViewport& frame,
        int series,
        const QVector<charts::ChartPoint>& points,
        bool interactive) const override;
    void paintOverlay(QPainter& painter, const charts::ChartViewport& frame, bool interactive) const override;

private:
    QPointer<ChartToolsSession> session;
    std::optional<double> origin;
    double end = 0;
    charts::ChartViewport startFrame{};
};
} // namespace fluent::charttools::detail
