#pragma once

#include <FluentQt/FluentQt.h>
#include <compatibility/EventConstructionCompat.h>
#include <QPainter>
#include <QSignalBlocker>
#include <QStackedLayout>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <limits>

namespace fluent::gallery {

// The brush indexes source cells. Block averages are for drawing only.
class HeatMapInspectorSample final : public QWidget {
    static constexpr int Tiles = 40;
    static constexpr int DetailSize = 17;

    class SensorMap final : public charts::HeatMapChart {
    public:
        using HeatMapChart::HeatMapChart;
        QVector<QPoint> matches;

    protected:
        void paintEvent(QPaintEvent* event) override
        {
            HeatMapChart::paintEvent(event);
            QPainter painter(this);
            painter.setClipRect(plotRect());
            painter.setRenderHint(QPainter::Antialiasing);
            for (const QPoint& cell : matches) {
                const QRectF bounds = cellRect(cell.y(), cell.x());
                if (bounds.isEmpty())
                    continue;
                const auto outline = [&] {
                    if (useRing(bounds))
                        painter.drawEllipse(bounds.center(), 4, 4);
                    else
                        painter.drawRect(bounds.adjusted(2, 2, -2, -2));
                };
                painter.setPen(QPen(Qt::black, 3));
                outline();
                painter.setPen(QPen(Qt::white, 1));
                outline();
            }
        }

        void mouseMoveEvent(QMouseEvent* event) override
        {
            if (!redirectToRing(event))
                HeatMapChart::mouseMoveEvent(event);
        }

        void mousePressEvent(QMouseEvent* event) override
        {
            if (event->button() != Qt::LeftButton || !redirectToRing(event))
                HeatMapChart::mousePressEvent(event);
        }

    private:
        static bool useRing(const QRectF& bounds) { return std::min(bounds.width(), bounds.height()) < 14; }

        // Let the chart own hover, focus, selection and activation even when a
        // ring represents a source cell smaller than one logical pixel.
        bool redirectToRing(QMouseEvent* event)
        {
            const QPoint pos = fluentMousePos(event);
            if (!plotRect().contains(pos))
                return false;
            qreal nearest = 6;
            QPointF center;
            for (const QPoint& cell : matches) {
                const QRectF bounds = cellRect(cell.y(), cell.x());
                if (bounds.isEmpty() || !useRing(bounds))
                    continue;
                const qreal distance = QLineF(pos, bounds.center()).length();
                if (distance <= nearest) {
                    center = bounds.center();
                    nearest = distance;
                }
            }
            if (center.isNull())
                return false;
            FluentTranslatedMouseEvent snapped(event, center, mapTo(window(), QPoint()) + center,
                mapToGlobal(QPoint()) + center);
            if (event->type() == QEvent::MouseMove)
                HeatMapChart::mouseMoveEvent(&snapped);
            else
                HeatMapChart::mousePressEvent(&snapped);
            event->setAccepted(snapped.isAccepted());
            return true;
        }
    };

    class Terrain final : public QWidget {
    public:
        Terrain(SensorMap* source, QWidget* parent) : QWidget(parent), chart(source)
        {
            setAccessibleName(QStringLiteral("Block averages and 10 C contours"));
        }

        QVector<double> means;
        int tilt = 45;

    protected:
        void paintEvent(QPaintEvent*) override
        {
            if (means.isEmpty())
                return;
            QPainter painter(this);
            const double depth = tilt / 90.0;
            const auto project = [&](double x, double y, double value) {
                return QPointF(10 + (width() - 20) * (x + depth * 0.45 * (1 - y - x)),
                    10 + (height() - 20) * (y * (1 - depth) + depth * (0.32 * x + 0.68 * (1 - value / 100))));
            };
            const auto point = [&](int row, int column, double value) {
                return project(double(column) / Tiles, double(row) / Tiles, value);
            };
            QVector<QLineF> contours;
            // Back to front. Only exposed positive-height edges need side walls.
            for (int row = 0; row < Tiles; ++row) {
                for (int column = 0; column < Tiles; ++column) {
                    const int index = row * Tiles + column;
                    const double value = means.at(index);
                    if (!std::isfinite(value))
                        continue;
                    const QColor color = chart->colorForValue(value);
                    const QPointF a = point(row, column, value);
                    const QPointF b = point(row, column + 1, value);
                    const QPointF c = point(row + 1, column + 1, value);
                    const QPointF d = point(row + 1, column, value);
                    painter.setBrush(color);
                    painter.setPen(QPen(color, 1));
                    painter.drawPolygon(QPolygonF() << a << b << c << d);
                    const auto edge = [&](QPointF start, QPointF end, double neighbor, int shade) {
                        if (!std::isfinite(neighbor))
                            return;
                        if (value > neighbor && tilt > 0) {
                            const QPointF offset = point(row, column, neighbor) - a;
                            painter.setPen(Qt::NoPen);
                            painter.setBrush(color.darker(shade));
                            painter.drawPolygon(QPolygonF() << start << end << end + offset << start + offset);
                        }
                        if (int(value / 10) != int(neighbor / 10))
                            contours.append(QLineF(start, end));
                    };
                    edge(b, c, column + 1 < Tiles ? means.at(index + 1) : 0, 135);
                    edge(d, c, row + 1 < Tiles ? means.at(index + Tiles) : 0, 165);
                }
            }
            painter.setPen(QPen(QColor(255, 255, 255, 165), 1));
            painter.drawLines(contours);
            const int size = chart->model()->rowCount();
            const auto mark = [&](int row, int col, int radius) {
                const double x = (col + 0.5) / size;
                const double y = (row + 0.5) / size;
                const double mean = means.at(int(y * Tiles) * Tiles + int(x * Tiles));
                if (!std::isfinite(mean))
                    return;
                const auto pos = project(x, y, mean);
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(Qt::black, 3));
                painter.drawEllipse(pos, radius, radius);
                painter.setPen(QPen(Qt::white, 1));
                painter.drawEllipse(pos, radius, radius);
            };
            painter.setRenderHint(QPainter::Antialiasing);
            for (const QPoint& cell : chart->matches)
                mark(cell.y(), cell.x(), 3);
            if (chart->currentRow() >= 0)
                mark(chart->currentRow(), chart->currentColumn(), 8);
        }

    private:
        SensorMap* chart;
    };

public:
    explicit HeatMapInspectorSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 0, 0, 0);
        root->setSpacing(10);
        const auto row = [root] {
            auto* line = new layout::FlexLayout();
            line->setWrap(layout::FlexLayout::Wrap::Wrap);
            line->setAlignItems(layout::FlexLayout::AlignItems::Center);
            line->setColumnGap(10);
            line->setRowGap(8);
            root->addLayout(line);
            return line;
        };
        const auto combo = [this](const char* id, const char* name, const QStringList& labels) {
            auto* control = new basicinput::ComboBox(this);
            control->setObjectName(QString::fromLatin1(id));
            control->setAccessibleName(QString::fromLatin1(name));
            control->addItems(labels);
            return control;
        };
        auto* sizes = combo("heatInspectorSize", "Matrix size", {"120 x 120", "1000 x 1000"});
        m_range = new basicinput::RangeSlider(Qt::Horizontal, this);
        m_range->setObjectName("heatInspectorRange");
        m_range->setAccessibleName("Temperature interval in degrees Celsius");
        m_range->setRange(70, 100);
        m_range->setValues(80, 90);
        m_range->setMinimumWidth(160);
        m_summary = new textfields::Label(this);
        m_summary->setObjectName("heatInspectorSummary");
        auto* filters = row();
        filters->addWidget(sizes);
        filters->addWidget(m_range);
        filters->addWidget(m_summary);

        m_hits = combo("heatInspectorHits", "Matching cells", {});
        m_hits->setMinimumWidth(180);
        m_view = combo("heatInspectorView", "Surface", {"Heat map", "10 C contours", "Mean relief"});
        auto* reset = new basicinput::Button("Full matrix", this);
        reset->setObjectName("heatInspectorReset");
        auto* controls = row();
        controls->addWidget(m_hits);
        controls->addWidget(reset);
        controls->addWidget(m_view);
        auto* tilt = new basicinput::Slider(Qt::Horizontal, this);
        tilt->setObjectName("heatInspectorTilt");
        tilt->setAccessibleName("Relief tilt");
        tilt->setRange(10, 65);
        tilt->setValue(45);
        tilt->setTracking(false);
        tilt->setMinimumWidth(110);
        tilt->hide();
        controls->addWidget(tilt);

        m_chart = new SensorMap(this);
        m_model = new charts::HeatMapModel(m_chart);
        m_chart->setObjectName("heatInspectorChart");
        m_chart->setAccessibleName("Sensor temperature");
        m_chart->setColorScale(charts::HeatMapChart::Viridis);
        m_chart->setValueRange(0, 100);
        m_chart->setValueSuffix(" C");
        m_chart->setGridLinesVisible(false);
        m_chart->setMinimumHeight(310);
        m_chart->setModel(m_model);
        m_terrain = new Terrain(m_chart, this);
        m_terrain->setObjectName("heatInspectorTerrain");
        auto* views = new QStackedLayout();
        views->addWidget(m_chart);
        views->addWidget(m_terrain);
        root->addLayout(views);

        m_axis = combo("heatInspectorAxis", "Profile direction", {"Row profile", "Column profile"});
        m_reading = new textfields::Label(this);
        m_reading->setObjectName("heatInspectorReading");
        auto* details = row();
        details->addWidget(m_axis);
        details->addWidget(m_reading);
        m_line = new charts::LineChart(this);
        m_line->setObjectName("heatInspectorProfile");
        m_line->setAccessibleName("Temperature profile");
        m_line->setValueSuffix(" C");
        m_line->setYRange(0, 100);
        m_line->setLegendVisible(false);
        m_line->setMinimumHeight(210);
        m_series = new charts::ChartModel(this);
        m_line->setModel(m_series);
        root->addWidget(m_line);

        const auto changed = qOverload<int>(&basicinput::ComboBox::currentIndexChanged);
        connect(sizes, changed, this, [this](int index) { load(index == 1 ? 1000 : 120); });
        connect(m_view, changed, this, [this, tilt, views](int index) {
            tilt->setVisible(index == 2);
            if (index != 0)
                m_hits->setCurrentIndex(-1);
            m_terrain->tilt = index == 2 ? tilt->value() : 0;
            views->setCurrentIndex(index == 0 ? 0 : 1);
            m_terrain->update();
        });
        connect(tilt, &QSlider::valueChanged, this, [this](int angle) {
            m_terrain->tilt = angle;
            m_terrain->update();
        });
        connect(reset, &basicinput::Button::clicked, this, [this] {
            m_chart->resetVisibleRegion();
            m_hits->setCurrentIndex(-1);
            m_view->setCurrentIndex(0);
        });
        connect(m_range, &basicinput::RangeSlider::valuesChanged, this, [this] { filter(); });
        connect(m_chart, &charts::HeatMapChart::visibleRegionChanged, this, [this] {
            if (m_chart->visibleRowCount() != DetailSize || m_chart->visibleColumnCount() != DetailSize)
                m_hits->setCurrentIndex(-1);
        });
        connect(m_hits, changed, this, [this](int index) {
            if (index < 0 || index >= m_chart->matches.size())
                return;
            const QPoint cell = m_chart->matches.at(index);
            m_view->setCurrentIndex(0);
            const int last = m_model->rowCount() - DetailSize;
            m_chart->setVisibleRegion(std::clamp(cell.y() - DetailSize / 2, 0, last), DetailSize,
                std::clamp(cell.x() - DetailSize / 2, 0, last), DetailSize);
            m_chart->setCurrentCell(cell.y(), cell.x());
        });
        connect(m_chart, &charts::HeatMapChart::currentCellChanged, this, [this] { profile(); });
        connect(m_axis, changed, this, [this] { profile(); });
        load(120);
    }

private:
    void load(int size)
    {
        // Keep only the sparse 70–100 C candidates for subsequent slider changes.
        QVector<double> values(size * size);
        m_candidates.clear();
        // Both square presets consist of 40 x 40 equal blocks, with one entire block missing.
        m_terrain->means = QVector<double>(Tiles * Tiles);
        const int area = (size / Tiles) * (size / Tiles);
        for (int r = 0; r < size; ++r) {
            for (int c = 0; c < size; ++c) {
                const double x = double(c) / size;
                const double y = double(r) / size;
                const double dx = x - 0.32;
                const double dy = y - 0.55;
                double value = 26 + 34 * std::exp(-12 * (dx * dx + dy * dy)) + 6 * std::sin(8 * x + 4 * y);
                const int tile = (r * Tiles / size) * Tiles + c * Tiles / size;
                if (tile == 17 * Tiles + 23)
                    value = std::numeric_limits<double>::quiet_NaN();
                else if (r % (size / 10) == size / 20 && c % (size / 10) == size / 20)
                    value = 80 + (r * 10 / size + 3 * (c * 10 / size)) % 11;
                else if (r == 1 && c == 1)
                    value = 97;
                values[r * size + c] = value;
                if (value >= 70)
                    m_candidates.append(QPoint(c, r));
                m_terrain->means[tile] += value / area;
            }
        }
        m_model->setValues(size, size, values);
        m_chart->resetVisibleRegion();
        filter();
        m_chart->setCurrentCell(-1, -1);
        m_chart->setCurrentCell(size / 20, size / 20);
    }

    void filter()
    {
        const QSignalBlocker blocker(m_hits);
        m_hits->clear();
        m_chart->matches.clear();
        for (const QPoint& cell : m_candidates) {
            const double value = m_model->valueAt(cell.y(), cell.x());
            if (value < m_range->lowerValue() || value > m_range->upperValue())
                continue;
            m_chart->matches.append(cell);
            m_hits->addItem(QStringLiteral("R%1 · C%2 · %3 C").arg(cell.y()).arg(cell.x()).arg(value));
        }
        m_hits->setCurrentIndex(-1);
        m_hits->setPlaceholderText(m_chart->matches.isEmpty() ? "No matches" : "Locate a cell");
        m_hits->setEnabled(!m_chart->matches.isEmpty());
        m_summary->setText(QStringLiteral("%1–%2 C · %3 matches")
                .arg(m_range->lowerValue())
                .arg(m_range->upperValue())
                .arg(m_chart->matches.size()));
        m_chart->update();
        m_terrain->update();
    }

    void profile()
    {
        const int r = m_chart->currentRow();
        const int c = m_chart->currentColumn();
        if (r < 0 || c < 0)
            return;
        if (m_hits->currentIndex() >= 0 && m_chart->matches.value(m_hits->currentIndex()) != QPoint(c, r))
            m_hits->setCurrentIndex(-1);
        const bool row = m_axis->currentIndex() == 0;
        QVector<QPointF> points(m_model->rowCount());
        for (int i = 0; i < m_model->rowCount(); ++i)
            points[i] = QPointF(i, row ? m_model->valueAt(r, i) : m_model->valueAt(i, c));
        m_series->setPoints(points);
        m_line->setCurrentPoint(0, row ? c : r);
        const double value = m_model->valueAt(r, c);
        m_reading->setText(QStringLiteral("Row %1 · Column %2 · %3")
                .arg(r)
                .arg(c)
                .arg(std::isfinite(value) ? QString::number(value, 'f', 1) + " C" : QStringLiteral("Missing")));
        m_terrain->update();
    }

    charts::HeatMapModel* m_model;
    SensorMap* m_chart;
    Terrain* m_terrain;
    charts::LineChart* m_line;
    charts::ChartModel* m_series;
    basicinput::ComboBox* m_view;
    basicinput::ComboBox* m_axis;
    basicinput::ComboBox* m_hits;
    basicinput::RangeSlider* m_range;
    textfields::Label* m_summary;
    textfields::Label* m_reading;
    QVector<QPoint> m_candidates;
};

} // namespace fluent::gallery
