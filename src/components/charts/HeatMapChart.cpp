#include "HeatMapChart.h"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QBuffer>
#include <QFocusEvent>
#include <QHideEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QShowEvent>
#include <QThread>
#include <QTimer>
#include <QWheelEvent>
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <limits>

#include "ChartOptions_p.h"
#include "ChartReadout_p.h"
#include "compatibility/InputEventCompat.h"
#include "compatibility/private/ClipboardCompat_p.h"
#include "compatibility/private/PointerEventCompat_p.h"
#include "design/ChartTokens_p.h"
#include "design/Typography.h"

namespace fluent::charts {
namespace {
constexpr int kLutSize = 1024;
constexpr int kMinCellCap = 512;
constexpr int kSizeHintCap = 16384;
constexpr qint64 kPaddedTileLimit = 4096;
constexpr qint64 kCellTextLimit = 2500;

double mixValue(double a, double b, double t)
{
    return a * (1.0 - t) + b * t;
}

double normalizeValue(double value, double lo, double hi)
{
    if (value <= lo)
        return 0.0;
    if (value >= hi)
        return 1.0;
    const double span = hi - lo;
    if (std::isfinite(span))
        return (value - lo) / span;
    // Halving both endpoints keeps a range spanning opposite double limits representable.
    return (value * 0.5 - lo * 0.5) / (hi * 0.5 - lo * 0.5);
}

class ColorIndexRange {
public:
    ColorIndexRange(double low, double high) : minimum(low), maximum(high)
    {
        const double span = maximum - minimum;
        if (span > 0.0 && std::isfinite(span)) {
            const double factor = (kLutSize - 1) / span;
            if (std::isfinite(factor))
                indicesPerUnit = factor;
        }
    }

    int index(double value) const
    {
        if (value <= minimum)
            return 0;
        if (value >= maximum)
            return kLutSize - 1;
        // Values are now inside the range. Use division if the span or its reciprocal overflowed.
        const double scaled = indicesPerUnit > 0.0
            ? (value - minimum) * indicesPerUnit
            : normalizeValue(value, minimum, maximum) * (kLutSize - 1);
        return int(scaled + 0.5);
    }

private:
    double minimum;
    double maximum;
    double indicesPerUnit = 0.0;
};

void expandRange(double& lo, double& hi)
{
    if (lo != hi)
        return;
    const double delta = std::max(std::abs(lo) * 0.05, 1.0);
    const double a = lo - delta;
    const double b = hi + delta;
    if (std::isfinite(a))
        lo = a;
    if (std::isfinite(b))
        hi = b;
}

double linearLuminance(const QColor& color)
{
    const auto linear = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF()) + 0.0722 * linear(color.blueF());
}

QColor mixColor(const QColor& a, const QColor& b, double t)
{
    t = std::clamp(t, 0.0, 1.0);
    return QColor::fromRgbF(mixValue(a.redF(), b.redF(), t), mixValue(a.greenF(), b.greenF(), t),
        mixValue(a.blueF(), b.blueF(), t), mixValue(a.alphaF(), b.alphaF(), t));
}

QColor cellTextColor(QRgb premultiplied, const QColor& surface)
{
    const QColor fill = QColor::fromRgba(qUnpremultiply(premultiplied));
    const QColor background = fill.alpha() == 255 ? fill : mixColor(surface, fill, fill.alphaF());
    const double luminance = linearLuminance(background) + 0.05;
    static const QColor dark(20, 20, 20);
    static const QColor light(250, 250, 250);
    static const double darkLuminance = linearLuminance(dark) + 0.05;
    static const double lightLuminance = linearLuminance(light) + 0.05;
    const double darkContrast = luminance / darkLuminance;
    const double lightContrast = lightLuminance / luminance;
    if (std::max(darkContrast, lightContrast) >= 4.5)
        return darkContrast >= lightContrast ? dark : light;
    return luminance / 0.05 >= 1.05 / luminance ? QColor(Qt::black) : QColor(Qt::white);
}

QString formatNumber(const QWidget* widget, double value)
{
    if (!std::isfinite(value))
        return {};
    const double clean = value == 0.0 ? 0.0 : value;
    return widget->locale().toString(clean, 'g', 5);
}

QGradientStops
presetStops(HeatMapChart::ColorScale scale, FluentElement::Theme theme, const FluentElement::Colors& colors)
{
    switch (scale) {
    case HeatMapChart::Viridis:
        return {
            {0.0, QColor("#440154")},
            {0.25, QColor("#3B528B")},
            {0.5, QColor("#21918C")},
            {0.75, QColor("#5EC962")},
            {1.0, QColor("#FDE725")},
        };
    case HeatMapChart::Accent: {
        const QColor accent = colors.accentDefault.isValid() ? colors.accentDefault : QColor("#0078D4");
        if (theme == FluentElement::HighContrast) {
            return {
                {0.0, colors.bgLayerAlt},
                {0.55, accent},
                {1.0, colors.textPrimary},
            };
        }
        if (theme == FluentElement::Dark) {
            return {
                {0.0, mixColor(colors.bgLayer, accent, 0.14)},
                {0.38, mixColor(colors.bgLayer, accent, 0.48)},
                {0.72, accent},
                {1.0, mixColor(accent, QColor("#FFFFFF"), 0.65)},
            };
        }
        return {
            {0.0, mixColor(colors.bgLayerAlt, accent, 0.10)},
            {0.35, mixColor(colors.bgLayerAlt, accent, 0.38)},
            {0.70, accent},
            {1.0, mixColor(accent, QColor("#051933"), 0.52)},
        };
    }
    case HeatMapChart::CoolWarm: {
        const QColor neutral = theme == FluentElement::Dark ? QColor("#363D46") : QColor("#ECEFF2");
        return {
            {0.0, QColor("#2166AC")},
            {0.25, QColor("#67A9CF")},
            {0.5, neutral},
            {0.75, QColor("#EF8A62")},
            {1.0, QColor("#B2182B")},
        };
    }
    case HeatMapChart::Thermal:
    case HeatMapChart::Custom:
    default:
        return {
            {0.0, QColor("#160C33")},
            {0.2, QColor("#4E126E")},
            {0.42, QColor("#9E2A63")},
            {0.64, QColor("#DE5438")},
            {0.84, QColor("#F9A41A")},
            {1.0, QColor("#FCF3B0")},
        };
    }
}

QColor sampleStopsColor(const QGradientStops& stops, double t)
{
    if (stops.isEmpty())
        return QColor(Qt::black);
    t = std::clamp(t, 0.0, 1.0);
    if (t <= stops.first().first)
        return stops.first().second;
    if (t >= stops.last().first)
        return stops.last().second;
    for (int i = 1; i < stops.size(); ++i) {
        if (t <= stops[i].first) {
            const double span = stops[i].first - stops[i - 1].first;
            const double local = span > 0.0 ? (t - stops[i - 1].first) / span : 0.0;
            return mixColor(stops[i - 1].second, stops[i].second, local);
        }
    }
    return stops.last().second;
}

double niceTickStep(double span, int targetIntervals)
{
    if (!std::isfinite(span) || span <= 0.0 || targetIntervals <= 0)
        return 1.0;
    const double raw = span / double(targetIntervals);
    const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
    if (!std::isfinite(magnitude) || magnitude <= 0.0)
        return 1.0;
    const double normalizedStep = raw / magnitude;
    double mult = 1.0;
    if (normalizedStep <= 1.0)
        mult = 1.0;
    else if (normalizedStep <= 2.0)
        mult = 2.0;
    else if (normalizedStep <= 5.0)
        mult = 5.0;
    else
        mult = 10.0;
    return mult * magnitude;
}

QVector<double> generateTicks(double lo, double hi, int targetIntervals)
{
    QVector<double> ticks;
    const double span = hi - lo;
    if (!std::isfinite(span) || span <= 0.0) {
        ticks.append(lo);
        return ticks;
    }
    const double step = niceTickStep(span, targetIntervals);
    const double eps = span * 1.0e-9;
    const double start = std::ceil((lo - eps) / step) * step;
    for (int i = 0; i < 64; ++i) {
        double value = start + i * step;
        if (value > hi + eps)
            break;
        if (value < lo - eps)
            continue;
        value = std::clamp(value, lo, hi);
        if (std::abs(value) < eps)
            value = 0.0;
        if (ticks.isEmpty() || std::abs(value - ticks.last()) > eps)
            ticks.append(value);
    }
    if (ticks.isEmpty()) {
        ticks.append(lo);
        ticks.append(hi);
    }
    return ticks;
}

struct HeatMapCsv {
    HeatMapData data;
    QString name;
    int firstRow = 0;
    int rows = 0;
    int firstColumn = 0;
    int columns = 0;

    QByteArray encode() const
    {
        QByteArray bytes;
        bytes.reserve(rows * columns * 2);
        const auto appendLabel = [&bytes](QString label) {
            bytes += '"';
            bytes += label.replace(QLatin1Char('"'), QStringLiteral("\"\"")).toUtf8();
            bytes += '"';
        };
        appendLabel(name.isEmpty() ? QStringLiteral("row") : name);
        for (int column = firstColumn; column < firstColumn + columns; ++column) {
            bytes += ',';
            const QString label = data.columnLabelAt(column);
            appendLabel(label.isEmpty() ? QString::number(column) : label);
        }
        bytes += "\r\n";
        for (int row = firstRow; row < firstRow + rows; ++row) {
            const QString label = data.rowLabelAt(row);
            appendLabel(label.isEmpty() ? QString::number(row) : label);
            const double* values = data.rawValues() + row * data.columnCount() + firstColumn;
            for (int column = 0; column < columns; ++column) {
                bytes += ',';
                const double value = values[column];
                if (!std::isfinite(value))
                    continue;
                // g17 uses ordinary decimal digits for every exactly representable integer in this range.
                if (std::abs(value) <= 9007199254740991.0 && std::trunc(value) == value) {
                    char digits[24];
                    const auto result = std::to_chars(digits, digits + sizeof(digits), static_cast<qint64>(value));
                    bytes.append(digits, int(result.ptr - digits));
                } else {
                    bytes += QByteArray::number(value, 'g', 17);
                }
            }
            bytes += "\r\n";
        }
        return bytes;
    }
};

class HeatMapAccessible final : public QAccessibleWidget {
public:
    explicit HeatMapAccessible(HeatMapChart* chart) : QAccessibleWidget(chart, QAccessible::Chart) {}

    QAccessible::State state() const override
    {
        auto result = QAccessibleWidget::state();
        const auto* chart = static_cast<HeatMapChart*>(widget());
        result.busy = chart && chart->isLoading();
        return result;
    }

    QString text(QAccessible::Text type) const override
    {
        const auto* chart = static_cast<HeatMapChart*>(widget());
        if (!chart)
            return {};
        if (type == QAccessible::Name && chart->accessibleName().isEmpty())
            return chart->title();
        if (type == QAccessible::Value)
            return chart->currentCellText();
        if (type == QAccessible::Description && chart->isLoading())
            return HeatMapChart::tr("Preparing heat map");
        if (type == QAccessible::Description && chart->accessibleDescription().isEmpty()) {
            const auto* m = chart->model();
            const int rows = m ? m->rowCount() : 0;
            const int cols = m ? m->columnCount() : 0;
            return HeatMapChart::tr(
                "%1 by %2 matrix. Arrow keys move across cells; Enter or Space activates; "
                "Escape resets zoom.")
                .arg(rows)
                .arg(cols);
        }
        return QAccessibleWidget::text(type);
    }

    QStringList actionNames() const override
    {
        auto result = QAccessibleWidget::actionNames();
        const auto* chart = static_cast<HeatMapChart*>(widget());
        if (chart && chart->isEnabled() && !chart->isLoading() && chart->model() && chart->model()->rowCount())
            result << nextPageAction() << previousPageAction();
        return result;
    }

    void doAction(const QString& action) override
    {
        auto* chart = static_cast<HeatMapChart*>(widget());
        if (!chart || !chart->isEnabled())
            return;
        if (action != nextPageAction() && action != previousPageAction()) {
            QAccessibleWidget::doAction(action);
            return;
        }
        const auto* m = chart->model();
        if (chart->isLoading() || !m || m->rowCount() <= 0 || m->columnCount() <= 0)
            return;
        const int r0 = chart->firstVisibleRow();
        const int rc = chart->visibleRowCount();
        const int c0 = chart->firstVisibleColumn();
        const int cc = chart->visibleColumnCount();
        int row = chart->currentRow();
        int col = chart->currentColumn();
        if (row < r0 || row >= r0 + rc || col < c0 || col >= c0 + cc) {
            row = r0;
            col = c0;
        } else if (action == nextPageAction()) {
            ++col;
            if (col >= c0 + cc) {
                col = c0;
                if (row + 1 < r0 + rc)
                    ++row;
            }
        } else {
            --col;
            if (col < c0) {
                col = c0 + cc - 1;
                if (row - 1 >= r0)
                    --row;
            }
        }
        chart->setCurrentCell(row, col);
    }
};

QAccessibleInterface* heatMapAccessibleFactory(const QString&, QObject* object)
{
    if (auto* chart = qobject_cast<HeatMapChart*>(object))
        return new HeatMapAccessible(chart);
    return nullptr;
}
} // namespace

class HeatMapChartPrivate {
public:
    explicit HeatMapChartPrivate(HeatMapChart* owner) : q(owner)
    {
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, q, qOverload<>(&QWidget::update));
    }

    ~HeatMapChartPrivate() { delete readout.data(); }

    HeatMapChart* q;
    QPointer<HeatMapModel> model;
    QVector<QMetaObject::Connection> connections;
    QPointer<detail::ChartReadout> readout;
    QTimer timer;

    HeatMapOption options;
    quint64 optionRevision = 0;
    bool loading = false;

    bool autoXBounds = true;
    double requestedXMin = 0.0;
    double requestedXMax = 1.0;

    bool autoYBounds = true;
    double requestedYMin = 0.0;
    double requestedYMax = 1.0;

    QPair<int, int> modelDimensions{0, 0};
    bool hasCustomRegion = false;
    int regionFirstRow = 0;
    int regionRowCount = 0;
    int regionFirstCol = 0;
    int regionColCount = 0;

    QSize minimumCellSize;
    QSizeF cellPadding;
    int maximumFrameRate = 30;

    bool rasterDirty = true;
    bool fullRasterDirty = true;
    int pendingDroppedRows = 0;
    int pendingAppendedRows = 0;
    QSize layoutSize;
    bool keyboardFocusVisible = false;
    bool currentReadoutVisible = false;
    bool readoutSyncPending = false;

    int currentRow = -1;
    int currentColumn = -1;
    int hoverRow = -1;
    int hoverColumn = -1;
    QPointF hoverPosition;

    QRectF plot;
    QRectF colorBarBox;
    qreal headerBottom = 20.0;
    qreal dpr = 0.0;

    double cachedValMin = 0.0;
    double cachedValMax = 1.0;
    std::array<QRgb, kLutSize> lut{};
    QImage raster;
    QImage colorBarImage;
    quint64 rasterBuilds = 0;
    quint64 labelRasterBuild = 0;
    QRect labelRegion;
    QVector<double> labelValues;

    bool hasData() const
    {
        const auto dims = modelDimensions;
        return dims.first > 0 && dims.second > 0;
    }

    void resolveVisibleRegion(int& firstRow, int& visRows, int& firstCol, int& visCols) const
    {
        const auto dims = modelDimensions;
        const int rows = dims.first;
        const int cols = dims.second;
        if (rows <= 0 || cols <= 0) {
            firstRow = visRows = firstCol = visCols = 0;
            return;
        }
        if (!hasCustomRegion) {
            firstRow = 0;
            visRows = rows;
            firstCol = 0;
            visCols = cols;
            return;
        }
        firstRow = std::clamp(regionFirstRow, 0, rows - 1);
        visRows = std::clamp(regionRowCount, 1, rows - firstRow);
        firstCol = std::clamp(regionFirstCol, 0, cols - 1);
        visCols = std::clamp(regionColCount, 1, cols - firstCol);
    }

    bool resolvedZoomed() const
    {
        if (!hasCustomRegion || !hasData())
            return false;
        int r0 = 0, rc = 0, c0 = 0, cc = 0;
        resolveVisibleRegion(r0, rc, c0, cc);
        const auto dims = modelDimensions;
        return r0 > 0 || c0 > 0 || rc < dims.first || cc < dims.second;
    }

    QGradientStops activeStops() const
    {
        if (options.colorScale == HeatMapChart::Custom && options.customStops.size() >= 2)
            return options.customStops;
        return presetStops(options.colorScale, q->effectiveTheme(), q->themeColorsRef());
    }

    QPair<double, double> resolvedValueRange() const
    {
        if (!options.autoValueRange)
            return {options.minimumValue, options.maximumValue};
        if (model && modelDimensions.first > 0 && modelDimensions.second > 0 && model->hasFiniteValues()) {
            double lo = model->minimumValue();
            double hi = model->maximumValue();
            expandRange(lo, hi);
            return {lo, hi};
        }
        return {0.0, 1.0};
    }

    QPair<double, double> resolvedXBounds() const
    {
        if (!autoXBounds)
            return {requestedXMin, requestedXMax};
        const int cols = model ? modelDimensions.second : 0;
        return {0.0, cols > 0 ? double(cols) : 1.0};
    }

    QPair<double, double> resolvedYBounds() const
    {
        if (!autoYBounds)
            return {requestedYMin, requestedYMax};
        const int rows = model ? modelDimensions.first : 0;
        return {0.0, rows > 0 ? double(rows) : 1.0};
    }

    QPair<double, double> visibleXBounds() const
    {
        const auto full = resolvedXBounds();
        const int cols = model ? modelDimensions.second : 0;
        if (cols <= 0)
            return full;
        int r0 = 0, rc = 0, c0 = 0, cc = 0;
        resolveVisibleRegion(r0, rc, c0, cc);
        return {mixValue(full.first, full.second, double(c0) / cols),
            mixValue(full.first, full.second, double(c0 + cc) / cols)};
    }

    QPair<double, double> visibleYBounds() const
    {
        const auto full = resolvedYBounds();
        const int rows = model ? modelDimensions.first : 0;
        if (rows <= 0)
            return full;
        int r0 = 0, rc = 0, c0 = 0, cc = 0;
        resolveVisibleRegion(r0, rc, c0, cc);
        return {mixValue(full.first, full.second, double(r0) / rows),
            mixValue(full.first, full.second, double(r0 + rc) / rows)};
    }

    void clearHover()
    {
        hoverRow = -1;
        hoverColumn = -1;
    }

    void dismissReadout()
    {
        clearHover();
        currentReadoutVisible = false;
        if (readout)
            readout->close();
    }

    void queueReadoutSync()
    {
        if (readoutSyncPending)
            return;
        readoutSyncPending = true;
        // Defer overlay widget manipulation outside paintEvent.
        QTimer::singleShot(0, q, [this] {
            readoutSyncPending = false;
            syncReadout();
        });
    }

    void invalidateLayoutOnly()
    {
        layoutSize = {};
        dismissReadout();
        q->updateGeometry();
        q->update();
    }

    void invalidateRaster(bool immediate)
    {
        fullRasterDirty = true;
        pendingDroppedRows = 0;
        pendingAppendedRows = 0;
        invalidateRasterIncremental(immediate);
    }

    void invalidateRasterIncremental(bool immediate)
    {
        const bool firstChange = !rasterDirty;
        rasterDirty = true;
        layoutSize = {};
        dismissReadout();
        q->updateGeometry();
        if (immediate || !q->isVisible()) {
            timer.stop();
            q->update();
        } else if (firstChange && !timer.isActive()) {
            timer.start(std::max(1, 1000 / maximumFrameRate));
        }
    }

    bool dimensionMismatch() const
    {
        return hasData()
            ? (raster.width() != modelDimensions.second || raster.height() != modelDimensions.first)
            : !raster.isNull();
    }

    void resetModelState(bool modelReplaced)
    {
        const QPointer<HeatMapChart> chart(q);
        const QPointer<HeatMapModel> attached(model);
        QPair<int, int> dimensions{0, 0};
        if (model) {
            const auto snapshot = model->dataSnapshot();
            dimensions = {snapshot.rowCount(), snapshot.columnCount()};
        }
        const bool regionChanged = hasCustomRegion || dimensions != modelDimensions;
        modelDimensions = dimensions;
        hasCustomRegion = false;
        regionFirstRow = regionRowCount = regionFirstCol = regionColCount = 0;
        invalidateRaster(true);
        if (!chart || model != attached)
            return;
        chart->setCurrentCell(-1, -1);
        if (!chart || model != attached)
            return;
        if (regionChanged && !hasCustomRegion)
            emit chart->visibleRegionChanged();
        if (chart && model == attached && modelReplaced)
            emit chart->modelChanged();
    }

    HeatMapCsv csvSnapshot(bool visibleOnly) const
    {
        HeatMapCsv result;
        if (model) {
            result.data = model->dataSnapshot();
            result.name = model->name();
            result.rows = result.data.rowCount();
            result.columns = result.data.columnCount();
            if (visibleOnly)
                resolveVisibleRegion(result.firstRow, result.rows, result.firstColumn, result.columns);
        }
        return result;
    }

    struct CellGeometry {
        int r0 = 0;
        int rc = 0;
        int c0 = 0;
        int cc = 0;
        double cellW = 0.0;
        double cellH = 0.0;
        double effPadX = 0.0;
        double effPadY = 0.0;
        double actualW = 0.0;
        double actualH = 0.0;
        bool valid() const { return rc > 0 && cc > 0 && cellW > 0.0 && cellH > 0.0; }
    };

    CellGeometry computeCellGeometry(const QRectF& targetPlot) const
    {
        CellGeometry geom;
        if (loading || !hasData() || targetPlot.isEmpty())
            return geom;
        resolveVisibleRegion(geom.r0, geom.rc, geom.c0, geom.cc);
        if (geom.rc <= 0 || geom.cc <= 0)
            return geom;
        geom.cellW = targetPlot.width() / geom.cc;
        geom.cellH = targetPlot.height() / geom.rc;
        geom.effPadX = (cellPadding.width() > 0.0 && geom.cellW - cellPadding.width() >= 1.5)
            ? std::min(cellPadding.width(), geom.cellW * 0.45)
            : 0.0;
        geom.effPadY = (cellPadding.height() > 0.0 && geom.cellH - cellPadding.height() >= 1.5)
            ? std::min(cellPadding.height(), geom.cellH * 0.45)
            : 0.0;
        geom.actualW = (targetPlot.width() - std::max(0, geom.cc - 1) * geom.effPadX) / geom.cc;
        geom.actualH = (targetPlot.height() - std::max(0, geom.rc - 1) * geom.effPadY) / geom.rc;
        return geom;
    }

    QRectF cellRectFor(const CellGeometry& geom, const QRectF& targetPlot, int row, int column) const
    {
        if (!geom.valid() || row < geom.r0 || row >= geom.r0 + geom.rc || column < geom.c0
            || column >= geom.c0 + geom.cc)
            return {};
        const int vc = column - geom.c0;
        const int vrFromTop =
            options.coordinateMode == HeatMapChart::Cartesian ? (geom.r0 + geom.rc - 1 - row) : (row - geom.r0);
        const double x = targetPlot.left() + vc * (geom.actualW + geom.effPadX);
        const double y = targetPlot.top() + vrFromTop * (geom.actualH + geom.effPadY);
        return QRectF(x, y, geom.actualW, geom.actualH);
    }

    struct ChromeMetrics {
        qreal top = 20.0;
        qreal left = 54.0;
        qreal right = 24.0;
        qreal bottom = 32.0;
        qreal colorBarTitleSpace = 0.0;
    };

    ChromeMetrics measureChrome() const
    {
        ChromeMetrics metrics;
        const QFontMetrics captionMetrics(q->themeFont(Typography::FontRole::Caption).toQFont());

        qreal hdr = 20.0;
        if (!options.title.isEmpty() || !options.subtitle.isEmpty()) {
            hdr = 24.0;
            if (!options.title.isEmpty())
                hdr += 28.0;
            if (!options.subtitle.isEmpty())
                hdr += (options.title.isEmpty() ? 0.0 : 4.0) + 16.0;
            hdr += 12.0;
        }
        metrics.top = hdr;
        metrics.bottom = 32.0 + (options.xAxisTitle.isEmpty() ? 0.0 : 20.0);

        int maxLeftLabelW = 24;
        if (hasData()) {
            if (options.coordinateMode == HeatMapChart::Cartesian) {
                const auto yb = visibleYBounds();
                const auto yTicks = generateTicks(yb.first, yb.second, 6);
                for (const double v : yTicks)
                    maxLeftLabelW = std::max(maxLeftLabelW, captionMetrics.horizontalAdvance(formatNumber(q, v)));
            } else {
                int r0 = 0, rc = 0, c0 = 0, cc = 0;
                resolveVisibleRegion(r0, rc, c0, cc);
                const int step = std::max(1, rc / 16);
                for (int r = r0; r < r0 + rc; r += step) {
                    const QString lbl = model->rowLabelAt(r);
                    const QString txt = lbl.isEmpty() ? QString::number(r) : lbl;
                    maxLeftLabelW = std::max(maxLeftLabelW, captionMetrics.horizontalAdvance(txt));
                }
                if (rc > 0) {
                    const QString lbl = model->rowLabelAt(r0 + rc - 1);
                    const QString txt = lbl.isEmpty() ? QString::number(r0 + rc - 1) : lbl;
                    maxLeftLabelW = std::max(maxLeftLabelW, captionMetrics.horizontalAdvance(txt));
                }
            }
        }
        const int yTitleSpace = options.yAxisTitle.isEmpty() ? 0 : 20;
        metrics.left = std::clamp(16 + yTitleSpace + std::min(maxLeftLabelW, 80) + 10, 48, 124);

        if (!options.colorBarVisible) {
            metrics.right = 24.0;
        } else {
            const auto vr = resolvedValueRange();
            int maxTickW = 28;
            for (int i = 0; i <= 4; ++i) {
                const double t = i / 4.0;
                const QString text = formatNumber(q, mixValue(vr.first, vr.second, t)) + options.valueSuffix;
                maxTickW = std::max(maxTickW, captionMetrics.horizontalAdvance(text));
            }
            const int barTitleW =
                options.colorBarTitle.isEmpty() ? 0 : captionMetrics.horizontalAdvance(options.colorBarTitle);
            const int labelNeed = std::max(std::min(maxTickW, 76) + 36, std::min(barTitleW, 112));
            metrics.right = std::clamp(labelNeed + 20, 84, 144);
            metrics.colorBarTitleSpace = options.colorBarTitle.isEmpty() ? 0.0 : 28.0;
        }
        return metrics;
    }

    bool needsLayout() const
    {
        // Qt may defer resizeEvent until show. Hidden exports and hit testing still use the current size.
        return layoutSize != q->size() || dpr != q->devicePixelRatioF();
    }

    void layout()
    {
        const ChromeMetrics chrome = measureChrome();
        headerBottom = chrome.top;
        const qreal width = q->width();
        const qreal height = q->height();
        const qreal px = std::floor(chrome.left);
        const qreal py = std::floor(chrome.top);
        const qreal pw = std::max<qreal>(24.0, std::floor(width - chrome.right - px));
        const qreal ph = std::max<qreal>(24.0, std::floor(height - chrome.bottom - py));
        plot = QRectF(px, py, pw, ph).intersected(QRectF(q->rect()).adjusted(4, 4, -4, -4));

        if (options.colorBarVisible && !plot.isEmpty()) {
            const qreal barTop = plot.top() + chrome.colorBarTitleSpace;
            const qreal barHeight = std::max<qreal>(24.0, plot.bottom() - barTop);
            const qreal barLeft = plot.right() + 16.0;
            if (barLeft + 14.0 <= width - 8.0)
                colorBarBox = QRectF(barLeft, barTop, 14.0, barHeight);
            else
                colorBarBox = {};
        } else {
            colorBarBox = {};
        }
        layoutSize = q->size();
        dpr = q->devicePixelRatioF();
    }

    void rebuildRaster()
    {
        const auto vr = resolvedValueRange();
        if (!fullRasterDirty && hasData() && !raster.isNull() && pendingDroppedRows > 0
            && pendingAppendedRows == pendingDroppedRows && vr.first == cachedValMin && vr.second == cachedValMax
            && model) {
            const HeatMapData snapshot = model->dataSnapshot();
            const int rows = snapshot.rowCount();
            const int cols = snapshot.columnCount();
            const double* raw = snapshot.rawValues();
            const int k = pendingAppendedRows;
            if (raw && rows == modelDimensions.first && cols == modelDimensions.second && raster.width() == cols
                && raster.height() == rows && k < rows) {
                uchar* base = raster.bits();
                const int stride = raster.bytesPerLine();
                if (base && stride > 0) {
                    const bool cartesian = options.coordinateMode == HeatMapChart::Cartesian;
                    const size_t rowBytes = size_t(cols) * sizeof(QRgb);
                    if (!cartesian) {
                        for (int y = 0; y < rows - k; ++y)
                            std::memcpy(base + qint64(y) * stride, base + qint64(y + k) * stride, rowBytes);
                    } else {
                        for (int y = rows - 1; y >= k; --y)
                            std::memcpy(base + qint64(y) * stride, base + qint64(y - k) * stride, rowBytes);
                    }
                    const ColorIndexRange range(cachedValMin, cachedValMax);
                    for (int r = rows - k; r < rows; ++r) {
                        const int imgY = cartesian ? (rows - 1 - r) : r;
                        auto* dst = reinterpret_cast<QRgb*>(base + qint64(imgY) * stride);
                        const double* src = raw + qint64(r) * cols;
                        for (int c = 0; c < cols; ++c) {
                            const double v = src[c];
                            dst[c] = std::isfinite(v) ? lut[size_t(range.index(v))] : 0u;
                        }
                    }
                    rasterDirty = false;
                    fullRasterDirty = false;
                    pendingDroppedRows = 0;
                    pendingAppendedRows = 0;
                    ++rasterBuilds;
                    return;
                }
            }
        }

        const QGradientStops stops = activeStops();
        for (int i = 0; i < kLutSize; ++i) {
            const QColor c = sampleStopsColor(stops, double(i) / double(kLutSize - 1));
            lut[size_t(i)] = qPremultiply(c.rgba());
        }

        colorBarImage = QImage(1, 256, QImage::Format_ARGB32_Premultiplied);
        if (!colorBarImage.isNull()) {
            for (int y = 0; y < 256; ++y) {
                const int lutIdx = ((255 - y) * (kLutSize - 1) + 127) / 255;
                *reinterpret_cast<QRgb*>(colorBarImage.scanLine(y)) = lut[size_t(lutIdx)];
            }
        }

        cachedValMin = vr.first;
        cachedValMax = vr.second;

        if (!hasData()) {
            raster = {};
            rasterDirty = false;
            fullRasterDirty = false;
            pendingDroppedRows = 0;
            pendingAppendedRows = 0;
            ++rasterBuilds;
            return;
        }

        const HeatMapData snapshot = model->dataSnapshot();
        const int rows = snapshot.rowCount();
        const int cols = snapshot.columnCount();
        const double* raw = snapshot.rawValues();

        raster = QImage(cols, rows, QImage::Format_ARGB32_Premultiplied);
        if (!raster.isNull() && raw) {
            const ColorIndexRange range(cachedValMin, cachedValMax);
            const bool cartesian = options.coordinateMode == HeatMapChart::Cartesian;

            for (int r = 0; r < rows; ++r) {
                const int imgY = cartesian ? (rows - 1 - r) : r;
                auto* dst = reinterpret_cast<QRgb*>(raster.scanLine(imgY));
                const double* src = raw + qint64(r) * cols;
                for (int c = 0; c < cols; ++c) {
                    const double v = src[c];
                    if (!std::isfinite(v)) {
                        dst[c] = 0u;
                        continue;
                    }
                    const int idx = range.index(v);
                    dst[c] = lut[size_t(idx)];
                }
            }
        }
        rasterDirty = false;
        fullRasterDirty = false;
        pendingDroppedRows = 0;
        pendingAppendedRows = 0;
        ++rasterBuilds;
    }

    void prepareRenderState(bool requireCurrentRaster = false)
    {
        if (rasterDirty && (requireCurrentRaster || !timer.isActive() || dimensionMismatch())) {
            timer.stop();
            rebuildRaster();
        }
        if (needsLayout())
            layout();
        if (currentReadoutVisible || hoverRow >= 0)
            queueReadoutSync();
    }

    QString axisLabelFor(bool isRow, int index) const
    {
        if (!model || index < 0)
            return {};
        const QString custom = isRow ? model->rowLabelAt(index) : model->columnLabelAt(index);
        if (!custom.isEmpty())
            return custom;
        if (options.coordinateMode == HeatMapChart::Cartesian) {
            const int total = isRow ? modelDimensions.first : modelDimensions.second;
            const auto bounds = isRow ? resolvedYBounds() : resolvedXBounds();
            if (total > 0) {
                const double center = mixValue(bounds.first, bounds.second, (double(index) + 0.5) / double(total));
                return formatNumber(q, center);
            }
        }
        return QString::number(index);
    }

    QString formatCellHeading(int row, int column) const
    {
        if (!model || row < 0 || row >= modelDimensions.first || column < 0 || column >= modelDimensions.second)
            return {};
        const QString colLabel = model->columnLabelAt(column);
        const QString rowLabel = model->rowLabelAt(row);
        if (!colLabel.isEmpty() || !rowLabel.isEmpty()) {
            const QString xText = colLabel.isEmpty() ? axisLabelFor(false, column) : colLabel;
            const QString yText = rowLabel.isEmpty() ? axisLabelFor(true, row) : rowLabel;
            return QStringLiteral("%1 · %2").arg(xText, yText);
        }
        if (options.coordinateMode == HeatMapChart::Cartesian) {
            return QStringLiteral("(%1, %2)  [%3, %4]")
                .arg(axisLabelFor(false, column), axisLabelFor(true, row))
                .arg(column)
                .arg(row);
        }
        return HeatMapChart::tr("Row %1 · Col %2").arg(row).arg(column);
    }

    QString formatCellValue(double value) const
    {
        if (!std::isfinite(value))
            return HeatMapChart::tr("No data");
        return formatNumber(q, value) + options.valueSuffix;
    }

    void syncReadout()
    {
        if (!options.readoutEnabled) {
            if (readout)
                readout->close();
            return;
        }
        const bool surfaceActive = q->isVisible()
            || (q->window() && q->window()->testAttribute(Qt::WA_DontShowOnScreen) && !q->isHidden());
        if ((rasterDirty || needsLayout()) && !timer.isActive() && surfaceActive && q->width() > 0 && q->height() > 0)
            prepareRenderState();

        const int r = hoverRow >= 0 ? hoverRow : (currentReadoutVisible ? currentRow : -1);
        const int c = hoverColumn >= 0 ? hoverColumn : (currentReadoutVisible ? currentColumn : -1);
        if (!surfaceActive || loading || !q->isEnabled() || !model || r < 0 || c < 0 || r >= modelDimensions.first
            || c >= modelDimensions.second) {
            if (readout)
                readout->close();
            return;
        }
        const auto geom = computeCellGeometry(plot);
        const QRectF rect = cellRectFor(geom, plot, r, c);
        if (rect.isEmpty()) {
            if (readout)
                readout->close();
            return;
        }
        const double value = model->valueAt(r, c);
        const QColor swatch = std::isfinite(value) ? q->colorForValue(value) : q->themeColorsRef().bgLayerAlt;
        const QString rowName = model->name().isEmpty() ? HeatMapChart::tr("Value") : model->name();
        const QVector<detail::ReadoutRow> rows{{rowName, formatCellValue(value), swatch, true}};
        const QPointF anchor = hoverRow >= 0 ? hoverPosition : rect.center();

        if (!readout) {
            readout = new detail::ChartReadout(q);
            QObject::connect(readout, &dialogs_flyouts::Popup::closed, q, [this] {
                clearHover();
                currentReadoutVisible = false;
                q->update();
            });
        }
        readout->present(formatCellHeading(r, c), rows, anchor);
    }

    void paintAxesAndColorBar(QPainter& p, const CellGeometry& geom) const
    {
        if (plot.isEmpty())
            return;
        const auto& colors = q->themeColorsRef();
        const bool dark = q->effectiveTheme() == FluentElement::Dark;
        const bool high = q->effectiveTheme() == FluentElement::HighContrast;
        const QColor tickPenColor = high ? colors.strokeDivider : tokens::baseline(dark);

        p.setFont(q->themeFont(Typography::FontRole::Caption).toQFont());

        if (geom.valid()) {
            if (options.coordinateMode == HeatMapChart::Cartesian) {
                const auto xb = visibleXBounds();
                const auto yb = visibleYBounds();
                const int maxXTicks = std::clamp(int(plot.width() / 64.0), 2, 9);
                const int maxYTicks = std::clamp(int(plot.height() / 36.0), 2, 7);
                const auto xTicks = generateTicks(xb.first, xb.second, maxXTicks);
                const auto yTicks = generateTicks(yb.first, yb.second, maxYTicks);

                for (const double xv : xTicks) {
                    const double t = normalizeValue(xv, xb.first, xb.second);
                    const qreal x = plot.left() + t * plot.width();
                    p.setPen(QPen(tickPenColor, 1));
                    p.drawLine(QPointF(x, plot.bottom()), QPointF(x, plot.bottom() + 4.0));
                    p.setPen(colors.textSecondary);
                    const QString txt = formatNumber(q, xv);
                    p.drawText(QRectF(x - 32.0, plot.bottom() + 6.0, 64.0, 18.0), Qt::AlignHCenter | Qt::AlignTop,
                        p.fontMetrics().elidedText(txt, Qt::ElideRight, 64));
                }

                for (const double yv : yTicks) {
                    const double t = normalizeValue(yv, yb.first, yb.second);
                    const qreal y = plot.bottom() - t * plot.height();
                    p.setPen(QPen(tickPenColor, 1));
                    p.drawLine(QPointF(plot.left() - 4.0, y), QPointF(plot.left(), y));
                    p.setPen(colors.textSecondary);
                    const QString txt = formatNumber(q, yv);
                    const qreal labelW = std::max<qreal>(24.0,
                        plot.left() - (options.yAxisTitle.isEmpty() ? 16.0 : 36.0));
                    p.drawText(QRectF(plot.left() - 6.0 - labelW, y - 9.0, labelW, 18.0),
                        Qt::AlignRight | Qt::AlignVCenter,
                        p.fontMetrics().elidedText(txt, Qt::ElideRight, int(labelW)));
                }
            } else {
                int maxColW = 36;
                const int colSampleStep = std::max(1, geom.cc / 16);
                for (int vc = 0; vc < geom.cc; vc += colSampleStep) {
                    const QString lbl = model->columnLabelAt(geom.c0 + vc);
                    const QString txt = lbl.isEmpty() ? QString::number(geom.c0 + vc) : lbl;
                    maxColW = std::max(maxColW, p.fontMetrics().horizontalAdvance(txt) + 10);
                }
                const int colSlotW = std::clamp(maxColW, 40, 88);
                // A dense matrix can fit several cells in a logical pixel. Use the
                // same fractional pitch as the raster and pointer hit testing.
                const double colStepPx = geom.actualW + geom.effPadX;
                const int colStride = std::max(1, int(std::ceil(double(colSlotW) / colStepPx)));
                for (int vc = 0; vc < geom.cc; vc += colStride) {
                    const int c = geom.c0 + vc;
                    const qreal cx = plot.left() + vc * colStepPx + geom.actualW * 0.5;
                    p.setPen(QPen(tickPenColor, 1));
                    p.drawLine(QPointF(cx, plot.bottom()), QPointF(cx, plot.bottom() + 4.0));
                    p.setPen(colors.textSecondary);
                    const QString lbl = model->columnLabelAt(c);
                    const QString txt = lbl.isEmpty() ? QString::number(c) : lbl;
                    const qreal drawW = std::max(colStepPx * colStride - 4.0, qreal(colSlotW));
                    p.drawText(QRectF(cx - drawW * 0.5, plot.bottom() + 6.0, drawW, 18.0),
                        Qt::AlignHCenter | Qt::AlignTop, p.fontMetrics().elidedText(txt, Qt::ElideRight, int(drawW)));
                }

                const double rowStepPx = geom.actualH + geom.effPadY;
                const int rowStride = std::max(1, int(std::ceil(22.0 / rowStepPx)));
                const qreal labelW = std::max<qreal>(24.0, plot.left() - (options.yAxisTitle.isEmpty() ? 16.0 : 36.0));
                for (int vr = 0; vr < geom.rc; vr += rowStride) {
                    const int r = geom.r0 + vr;
                    const qreal cy = plot.top() + vr * rowStepPx + geom.actualH * 0.5;
                    p.setPen(QPen(tickPenColor, 1));
                    p.drawLine(QPointF(plot.left() - 4.0, cy), QPointF(plot.left(), cy));
                    p.setPen(colors.textSecondary);
                    const QString lbl = model->rowLabelAt(r);
                    const QString txt = lbl.isEmpty() ? QString::number(r) : lbl;
                    p.drawText(QRectF(plot.left() - 6.0 - labelW, cy - 9.0, labelW, 18.0),
                        Qt::AlignRight | Qt::AlignVCenter,
                        p.fontMetrics().elidedText(txt, Qt::ElideRight, int(labelW)));
                }
            }
        }

        if (!options.xAxisTitle.isEmpty()) {
            p.setPen(colors.textSecondary);
            p.drawText(QRectF(plot.left(), plot.bottom() + 26.0, plot.width(), 18.0),
                Qt::AlignHCenter | Qt::AlignVCenter,
                p.fontMetrics().elidedText(options.xAxisTitle, Qt::ElideRight, std::max(0, int(plot.width()))));
        }

        if (!options.yAxisTitle.isEmpty()) {
            p.save();
            p.setPen(colors.textSecondary);
            p.translate(22.0, plot.center().y());
            p.rotate(-90.0);
            p.drawText(QRectF(-plot.height() * 0.5, -10.0, plot.height(), 20.0), Qt::AlignCenter,
                p.fontMetrics().elidedText(options.yAxisTitle, Qt::ElideRight, std::max(0, int(plot.height()))));
            p.restore();
        }

        if (options.colorBarVisible && !colorBarBox.isEmpty() && !colorBarImage.isNull()) {
            p.save();
            if (!options.colorBarTitle.isEmpty()) {
                p.setPen(colors.textSecondary);
                const qreal titleLeft = colorBarBox.left() - 4.0;
                const qreal titleW = std::max<qreal>(32.0, q->width() - titleLeft - 12.0);
                p.drawText(QRectF(titleLeft, plot.top(), titleW, 16.0), Qt::AlignLeading | Qt::AlignVCenter,
                    p.fontMetrics().elidedText(options.colorBarTitle, Qt::ElideRight, int(titleW)));
            }

            QPainterPath barPath;
            barPath.addRoundedRect(colorBarBox, 2.0, 2.0);
            p.setClipPath(barPath);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.drawImage(colorBarBox, colorBarImage);
            p.setClipping(false);

            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(tickPenColor, 1));
            p.drawRoundedRect(colorBarBox.adjusted(0.5, 0.5, -0.5, -0.5), 2.0, 2.0);

            const int barTicks = colorBarBox.height() >= 180.0 ? 4 : 2;
            const qreal tickTextX = colorBarBox.right() + 7.0;
            const qreal tickTextW = std::max<qreal>(24.0, q->width() - tickTextX - 10.0);
            for (int i = 0; i <= barTicks; ++i) {
                const double t = double(i) / double(barTicks);
                const qreal y = colorBarBox.bottom() - t * colorBarBox.height();
                const qreal notchY = std::clamp(y, colorBarBox.top() + 2.0, colorBarBox.bottom() - 2.0);
                p.setPen(QPen(tickPenColor, 1));
                p.drawLine(QPointF(colorBarBox.right(), notchY), QPointF(colorBarBox.right() + 3.0, notchY));
                p.setPen(colors.textSecondary);
                const QString text = formatNumber(q, mixValue(cachedValMin, cachedValMax, t)) + options.valueSuffix;
                p.drawText(QRectF(tickTextX, y - 9.0, tickTextW, 18.0), Qt::AlignLeading | Qt::AlignVCenter,
                    p.fontMetrics().elidedText(text, Qt::ElideRight, int(tickTextW)));
            }
            p.restore();
        }
    }

    void paintCursor(QPainter& p, const CellGeometry& geom) const
    {
        if (!geom.valid() || !q->isEnabled())
            return;
        const int r = hoverRow >= 0 ? hoverRow : currentRow;
        const int c = hoverColumn >= 0 ? hoverColumn : currentColumn;
        const QRectF rect = cellRectFor(geom, plot, r, c);
        if (rect.isEmpty())
            return;

        const auto& colors = q->themeColorsRef();
        const bool dark = q->effectiveTheme() == FluentElement::Dark;
        p.save();
        p.setClipRect(plot);
        if (geom.actualW >= 4.0 && geom.actualH >= 4.0) {
            const qreal radius = std::min(2.0, std::min(geom.actualW, geom.actualH) * 0.15);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(dark ? QColor(12, 12, 12, 210) : QColor(255, 255, 255, 220), 2.5));
            p.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
            p.setPen(QPen(colors.textPrimary, 1.5));
            p.drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
        } else {
            const QPointF center = rect.center();
            p.setPen(QPen(dark ? QColor(255, 255, 255, 190) : QColor(20, 20, 20, 190), 1, Qt::DashLine));
            p.drawLine(QPointF(center.x(), plot.top()), QPointF(center.x(), plot.bottom()));
            p.drawLine(QPointF(plot.left(), center.y()), QPointF(plot.right(), center.y()));
        }
        p.restore();
    }
};

HeatMapChart::HeatMapChart(QWidget* parent) : QWidget(parent), d(new HeatMapChartPrivate(this))
{
    static const bool installed = [] {
        QAccessible::installFactory(heatMapAccessibleFactory);
        return true;
    }();
    Q_UNUSED(installed)
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

HeatMapChart::~HeatMapChart()
{
    for (const auto& connection : d->connections)
        disconnect(connection);
    d->connections.clear();
}

void HeatMapChart::setModel(HeatMapModel* model)
{
    if (QThread::currentThread() != thread() || (model && model->thread() != thread()))
        return;
    if (d->model.data() == model)
        return;
    for (const auto& connection : d->connections)
        disconnect(connection);
    d->connections.clear();
    d->model = model;
    if (model) {
        d->connections
            << connect(model, &QAbstractItemModel::modelReset, this, [this] { d->resetModelState(false); })
            << connect(model, &QAbstractItemModel::dataChanged, this, [this] { d->invalidateRaster(false); })
            << connect(model, &QAbstractItemModel::headerDataChanged, this, [this] { d->invalidateLayoutOnly(); })
            << connect(model, &QAbstractItemModel::rowsRemoved, this,
                   [this, model](const QModelIndex&, int first, int last) {
                       const QPointer<HeatMapChart> chart(this);
                       const QPointer<HeatMapModel> attached(model);
                       const auto prevDims = d->modelDimensions;
                       int prevR0 = 0, prevRC = 0, prevC0 = 0, prevCC = 0;
                       d->resolveVisibleRegion(prevR0, prevRC, prevC0, prevCC);

                       const int removed = last >= first ? (last - first + 1) : 0;
                       d->modelDimensions = {model->rowCount(), model->columnCount()};
                       if (!d->fullRasterDirty && removed > 0 && first == 0)
                           d->pendingDroppedRows += removed;
                       else
                           d->fullRasterDirty = true;

                       if (!d->hasData()) {
                           d->hasCustomRegion = false;
                           d->regionFirstRow = d->regionRowCount = d->regionFirstCol = d->regionColCount = 0;
                       } else if (d->hasCustomRegion && removed > 0) {
                           const int regStart = d->regionFirstRow;
                           const int regEnd = d->regionFirstRow + d->regionRowCount;
                           const int remEnd = last + 1;
                           const int removedBefore = std::max(0, std::min(regStart, remEnd) - first);
                           const int overlapStart = std::max(regStart, first);
                           const int overlapEnd = std::min(regEnd, remEnd);
                           const int removedInside = std::max(0, overlapEnd - overlapStart);
                           d->regionFirstRow = std::clamp(regStart - removedBefore, 0, d->modelDimensions.first - 1);
                           d->regionRowCount -= removedInside;
                           if (d->regionRowCount <= 0) {
                               d->hasCustomRegion = false;
                               d->regionFirstRow = d->regionRowCount = d->regionFirstCol = d->regionColCount = 0;
                           } else {
                               d->regionRowCount = std::clamp(d->regionRowCount, 1,
                                   d->modelDimensions.first - d->regionFirstRow);
                               if (d->regionFirstRow == 0 && d->regionRowCount == d->modelDimensions.first
                                   && d->regionFirstCol == 0 && d->regionColCount == d->modelDimensions.second) {
                                   d->hasCustomRegion = false;
                               }
                           }
                       }

                       d->invalidateRasterIncremental(false);
                       if (!chart || d->model != attached)
                           return;

                       if (removed > 0 && d->currentRow >= 0) {
                           if (d->currentRow >= first && d->currentRow <= last) {
                               setCurrentCell(-1, -1);
                           } else if (d->currentRow > last) {
                               d->currentRow -= removed;
                               QAccessibleValueChangeEvent event(this, currentCellText());
                               QAccessible::updateAccessibility(&event);
                               if (chart && d->model == attached)
                                   emit currentCellChanged(d->currentRow, d->currentColumn);
                           }
                       }
                       if (!chart || d->model != attached)
                           return;

                       int r0 = 0, rc = 0, c0 = 0, cc = 0;
                       d->resolveVisibleRegion(r0, rc, c0, cc);
                       if (d->modelDimensions != prevDims || r0 != prevR0 || rc != prevRC || c0 != prevC0
                           || cc != prevCC)
                           emit visibleRegionChanged();
                   })
            << connect(model, &QAbstractItemModel::rowsInserted, this,
                   [this, model](const QModelIndex&, int first, int last) {
                       const QPointer<HeatMapChart> chart(this);
                       const QPointer<HeatMapModel> attached(model);
                       const auto prevDims = d->modelDimensions;
                       int prevR0 = 0, prevRC = 0, prevC0 = 0, prevCC = 0;
                       d->resolveVisibleRegion(prevR0, prevRC, prevC0, prevCC);

                       const int inserted = last >= first ? (last - first + 1) : 0;
                       d->modelDimensions = {model->rowCount(), model->columnCount()};
                       if (!d->fullRasterDirty && inserted > 0 && first == prevDims.first)
                           d->pendingAppendedRows += inserted;
                       else
                           d->fullRasterDirty = true;

                       if (d->hasCustomRegion && inserted > 0 && first <= d->regionFirstRow)
                           d->regionFirstRow += inserted;

                       d->invalidateRasterIncremental(false);
                       if (!chart || d->model != attached)
                           return;

                       if (inserted > 0 && d->currentRow >= first) {
                           d->currentRow += inserted;
                           QAccessibleValueChangeEvent event(this, currentCellText());
                           QAccessible::updateAccessibility(&event);
                           if (chart && d->model == attached)
                               emit currentCellChanged(d->currentRow, d->currentColumn);
                       }
                       if (!chart || d->model != attached)
                           return;

                       int r0 = 0, rc = 0, c0 = 0, cc = 0;
                       d->resolveVisibleRegion(r0, rc, c0, cc);
                       if (d->modelDimensions != prevDims || r0 != prevR0 || rc != prevRC || c0 != prevC0
                           || cc != prevCC)
                           emit visibleRegionChanged();
                   })
            << connect(model, &QObject::destroyed, this, [this] {
                   d->connections.clear();
                   d->model.clear();
                   d->resetModelState(true);
               });
    }

    d->resetModelState(true);
}

HeatMapModel* HeatMapChart::model() const
{
    return d->model.data();
}

HeatMapOption HeatMapChart::option() const
{
    return d->options;
}

QString HeatMapChart::optionError(const HeatMapOption& option) const
{
    const auto result = validateOption(option);
    return result.success ? QString() : result.path.mid(1) + QStringLiteral(": ") + result.message;
}

bool HeatMapChart::setOption(const HeatMapOption& option)
{
    return applyOption(option).success;
}

ChartValidationResult HeatMapChart::validateOption(const HeatMapOption& next) const
{
    using Result = ChartValidationResult;
    if (next.coordinateMode < Matrix || next.coordinateMode > Cartesian)
        return {false, Result::InvalidType, QStringLiteral("/coordinateMode"), tr("Unknown orientation.")};
    if (next.colorScale < Thermal || next.colorScale > Custom)
        return {false, Result::InvalidColor, QStringLiteral("/colorScale"), tr("Unknown palette.")};
    if (!next.autoValueRange && !detail::validOptionRange(next.minimumValue, next.maximumValue))
        return {false, Result::InvalidRange,
            !std::isfinite(next.maximumValue) ? QStringLiteral("/maximumValue") : QStringLiteral("/minimumValue"),
            tr("Expected finite, increasing bounds.")};
    if (next.customStops == d->options.customStops)
        return {};
    if (next.customStops.size() == 1)
        return {false, Result::InvalidStops, QStringLiteral("/customStops"),
            tr("Provide at least two stops or leave the list empty.")};
    double previous = 0;
    for (int i = 0; i < next.customStops.size(); ++i) {
        const auto& stop = next.customStops.at(i);
        if (!std::isfinite(stop.first) || stop.first < previous || stop.first > 1 || !stop.second.isValid())
            return {false, Result::InvalidStops, QStringLiteral("/customStops/%1").arg(i),
                tr("Expected valid colors and nondecreasing positions from 0 to 1.")};
        previous = stop.first;
    }
    return {};
}

ChartValidationResult HeatMapChart::applyOption(const HeatMapOption& option)
{
    const auto result = validateOption(option);
    if (!result.success)
        return result;
    const auto previous = d->options;
    auto next = option;
    if (next.autoValueRange) {
        next.minimumValue = 0;
        next.maximumValue = 1;
    }
    const bool rangeChanged = previous.autoValueRange != next.autoValueRange
        || previous.minimumValue != next.minimumValue || previous.maximumValue != next.maximumValue;
    const bool stopsChanged = previous.customStops != next.customStops;
    const bool scaleChanged = previous.colorScale != next.colorScale;
    const bool rasterChanged = rangeChanged || scaleChanged || previous.coordinateMode != next.coordinateMode
        || (next.colorScale == Custom && stopsChanged);
    const bool layoutChanged = previous.title != next.title || previous.subtitle != next.subtitle
        || previous.xAxisTitle != next.xAxisTitle || previous.yAxisTitle != next.yAxisTitle
        || previous.colorBarTitle != next.colorBarTitle || previous.colorBarVisible != next.colorBarVisible;
    const bool suffixChanged = previous.valueSuffix != next.valueSuffix;
    const bool readoutChanged = suffixChanged || previous.readoutEnabled != next.readoutEnabled;
    if (!rasterChanged && !layoutChanged && !readoutChanged && !stopsChanged
        && previous.gridLinesVisible == next.gridLinesVisible && previous.cellValuesVisible == next.cellValuesVisible)
        return {};

    detail::ChartNotifications notify(this, d->optionRevision);
    d->options = next;
    if (rasterChanged)
        d->invalidateRaster(true);
    else if (layoutChanged)
        d->invalidateLayoutOnly();
    else {
        if (suffixChanged && next.colorBarVisible) {
            d->layoutSize = {};
            updateGeometry();
        }
        update();
        if (readoutChanged && (d->hoverRow >= 0 || d->currentReadoutVisible || d->readout))
            d->syncReadout();
    }

    notify.send(previous.title != next.title, &HeatMapChart::titleChanged, next.title);
    notify.send(previous.subtitle != next.subtitle, &HeatMapChart::subtitleChanged, next.subtitle);
    notify.send(suffixChanged, &HeatMapChart::valueSuffixChanged, next.valueSuffix);
    notify.send(previous.xAxisTitle != next.xAxisTitle, &HeatMapChart::xAxisTitleChanged, next.xAxisTitle);
    notify.send(previous.yAxisTitle != next.yAxisTitle, &HeatMapChart::yAxisTitleChanged, next.yAxisTitle);
    notify.send(previous.colorBarTitle != next.colorBarTitle, &HeatMapChart::colorBarTitleChanged, next.colorBarTitle);
    notify.send(previous.coordinateMode != next.coordinateMode, &HeatMapChart::coordinateModeChanged,
        next.coordinateMode);
    notify.send(scaleChanged, &HeatMapChart::colorScaleChanged, next.colorScale);
    notify.send(stopsChanged || (scaleChanged && next.colorScale == Custom && !next.customStops.isEmpty()),
        &HeatMapChart::colorStopsChanged);
    notify.send(previous.colorBarVisible != next.colorBarVisible, &HeatMapChart::colorBarVisibleChanged,
        next.colorBarVisible);
    notify.send(previous.gridLinesVisible != next.gridLinesVisible, &HeatMapChart::gridLinesVisibleChanged,
        next.gridLinesVisible);
    notify.send(previous.cellValuesVisible != next.cellValuesVisible, &HeatMapChart::cellValuesVisibleChanged,
        next.cellValuesVisible);
    notify.send(rangeChanged, &HeatMapChart::valueRangeChanged);
    notify.send(true, &HeatMapChart::optionChanged);
    return {};
}

QString HeatMapChart::title() const
{
    return d->options.title;
}

void HeatMapChart::setTitle(const QString& title)
{
    auto next = option();
    next.title = title;
    setOption(next);
}

QString HeatMapChart::subtitle() const
{
    return d->options.subtitle;
}

void HeatMapChart::setSubtitle(const QString& subtitle)
{
    auto next = option();
    next.subtitle = subtitle;
    setOption(next);
}

QString HeatMapChart::valueSuffix() const
{
    return d->options.valueSuffix;
}

void HeatMapChart::setValueSuffix(const QString& suffix)
{
    auto next = option();
    next.valueSuffix = suffix;
    setOption(next);
}

QString HeatMapChart::xAxisTitle() const
{
    return d->options.xAxisTitle;
}

void HeatMapChart::setXAxisTitle(const QString& title)
{
    auto next = option();
    next.xAxisTitle = title;
    setOption(next);
}

QString HeatMapChart::yAxisTitle() const
{
    return d->options.yAxisTitle;
}

void HeatMapChart::setYAxisTitle(const QString& title)
{
    auto next = option();
    next.yAxisTitle = title;
    setOption(next);
}

QString HeatMapChart::colorBarTitle() const
{
    return d->options.colorBarTitle;
}

void HeatMapChart::setColorBarTitle(const QString& title)
{
    auto next = option();
    next.colorBarTitle = title;
    setOption(next);
}

bool HeatMapChart::isLoading() const
{
    return d->loading;
}

void HeatMapChart::setLoading(bool loading)
{
    if (loading == d->loading)
        return;
    const QPointer<HeatMapChart> guard(this);
    d->loading = loading;
    d->invalidateLayoutOnly();
    if (!guard)
        return;
    emit loadingChanged(loading);
    if (!guard || d->loading != loading)
        return;
    QAccessible::State changed;
    changed.busy = true;
    QAccessibleStateChangeEvent event(this, changed);
    QAccessible::updateAccessibility(&event);
}

HeatMapChart::CoordinateMode HeatMapChart::coordinateMode() const
{
    return d->options.coordinateMode;
}

void HeatMapChart::setCoordinateMode(CoordinateMode mode)
{
    auto next = option();
    next.coordinateMode = mode;
    setOption(next);
}

HeatMapChart::ColorScale HeatMapChart::colorScale() const
{
    return d->options.colorScale;
}

void HeatMapChart::setColorScale(ColorScale scale)
{
    auto next = option();
    next.colorScale = scale;
    setOption(next);
}

QGradientStops HeatMapChart::colorStops() const
{
    return d->activeStops();
}

void HeatMapChart::setColorStops(const QGradientStops& stops)
{
    QGradientStops cleaned;
    cleaned.reserve(stops.size());
    for (const auto& stop : stops) {
        if (!std::isfinite(stop.first) || !stop.second.isValid())
            continue;
        cleaned.append({std::clamp(double(stop.first), 0.0, 1.0), stop.second});
    }
    if (cleaned.size() < 2)
        return;
    std::stable_sort(cleaned.begin(), cleaned.end(), [](const QGradientStop& a, const QGradientStop& b) {
        return a.first < b.first;
    });

    auto next = option();
    next.customStops = cleaned;
    next.colorScale = Custom;
    setOption(next);
}

QColor HeatMapChart::colorForValue(double value) const
{
    if (!std::isfinite(value))
        return {};
    const auto vr = d->resolvedValueRange();
    const double t = double(ColorIndexRange(vr.first, vr.second).index(value)) / (kLutSize - 1);
    return sampleStopsColor(d->activeStops(), t);
}

bool HeatMapChart::isColorBarVisible() const
{
    return d->options.colorBarVisible;
}

void HeatMapChart::setColorBarVisible(bool visible)
{
    auto next = option();
    next.colorBarVisible = visible;
    setOption(next);
}

bool HeatMapChart::isGridLinesVisible() const
{
    return d->options.gridLinesVisible;
}

void HeatMapChart::setGridLinesVisible(bool visible)
{
    auto next = option();
    next.gridLinesVisible = visible;
    setOption(next);
}

bool HeatMapChart::isCellValuesVisible() const
{
    return d->options.cellValuesVisible;
}

void HeatMapChart::setCellValuesVisible(bool visible)
{
    auto next = option();
    next.cellValuesVisible = visible;
    setOption(next);
}

QSize HeatMapChart::minimumCellSize() const
{
    return d->minimumCellSize;
}

void HeatMapChart::setMinimumCellSize(const QSize& size)
{
    const QSize clamped(std::clamp(size.width(), 0, kMinCellCap), std::clamp(size.height(), 0, kMinCellCap));
    if (clamped == d->minimumCellSize)
        return;
    d->minimumCellSize = clamped;
    d->invalidateLayoutOnly();
    emit minimumCellSizeChanged(clamped);
}

QSizeF HeatMapChart::cellPadding() const
{
    return d->cellPadding;
}

void HeatMapChart::setCellPadding(const QSizeF& padding)
{
    const double w = std::isfinite(padding.width()) ? std::max(0.0, padding.width()) : 0.0;
    const double h = std::isfinite(padding.height()) ? std::max(0.0, padding.height()) : 0.0;
    const QSizeF normalized(w, h);
    if (normalized == d->cellPadding)
        return;
    d->cellPadding = normalized;
    d->dismissReadout();
    updateGeometry();
    update();
    emit cellPaddingChanged(normalized);
}

int HeatMapChart::maximumFrameRate() const
{
    return d->maximumFrameRate;
}

void HeatMapChart::setMaximumFrameRate(int rate)
{
    const int clamped = std::clamp(rate, 1, 60);
    if (clamped == d->maximumFrameRate)
        return;
    d->maximumFrameRate = clamped;
    if (d->timer.isActive())
        d->timer.start(std::max(1, 1000 / clamped));
    emit maximumFrameRateChanged(clamped);
}

bool HeatMapChart::isAutoValueRange() const
{
    return d->options.autoValueRange;
}

double HeatMapChart::minimumValue() const
{
    return d->resolvedValueRange().first;
}

double HeatMapChart::maximumValue() const
{
    return d->resolvedValueRange().second;
}

void HeatMapChart::setValueRange(double minimum, double maximum)
{
    auto next = option();
    next.autoValueRange = false;
    next.minimumValue = minimum;
    next.maximumValue = maximum;
    setOption(next);
}

void HeatMapChart::resetValueRange()
{
    auto next = option();
    next.autoValueRange = true;
    setOption(next);
}

bool HeatMapChart::isAutoXBounds() const
{
    return d->autoXBounds;
}

double HeatMapChart::minimumX() const
{
    return d->resolvedXBounds().first;
}

double HeatMapChart::maximumX() const
{
    return d->resolvedXBounds().second;
}

void HeatMapChart::setXBounds(double minimum, double maximum)
{
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum >= maximum
        || (!d->autoXBounds && d->requestedXMin == minimum && d->requestedXMax == maximum))
        return;
    d->autoXBounds = false;
    d->requestedXMin = minimum;
    d->requestedXMax = maximum;
    d->invalidateLayoutOnly();
    emit xBoundsChanged();
}

void HeatMapChart::resetXBounds()
{
    if (d->autoXBounds)
        return;
    d->autoXBounds = true;
    d->invalidateLayoutOnly();
    emit xBoundsChanged();
}

bool HeatMapChart::isAutoYBounds() const
{
    return d->autoYBounds;
}

double HeatMapChart::minimumY() const
{
    return d->resolvedYBounds().first;
}

double HeatMapChart::maximumY() const
{
    return d->resolvedYBounds().second;
}

void HeatMapChart::setYBounds(double minimum, double maximum)
{
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum >= maximum
        || (!d->autoYBounds && d->requestedYMin == minimum && d->requestedYMax == maximum))
        return;
    d->autoYBounds = false;
    d->requestedYMin = minimum;
    d->requestedYMax = maximum;
    d->invalidateLayoutOnly();
    emit yBoundsChanged();
}

void HeatMapChart::resetYBounds()
{
    if (d->autoYBounds)
        return;
    d->autoYBounds = true;
    d->invalidateLayoutOnly();
    emit yBoundsChanged();
}

bool HeatMapChart::isZoomed() const
{
    return d->resolvedZoomed();
}

int HeatMapChart::firstVisibleRow() const
{
    int r0 = 0, rc = 0, c0 = 0, cc = 0;
    d->resolveVisibleRegion(r0, rc, c0, cc);
    return r0;
}

int HeatMapChart::visibleRowCount() const
{
    int r0 = 0, rc = 0, c0 = 0, cc = 0;
    d->resolveVisibleRegion(r0, rc, c0, cc);
    return rc;
}

int HeatMapChart::firstVisibleColumn() const
{
    int r0 = 0, rc = 0, c0 = 0, cc = 0;
    d->resolveVisibleRegion(r0, rc, c0, cc);
    return c0;
}

int HeatMapChart::visibleColumnCount() const
{
    int r0 = 0, rc = 0, c0 = 0, cc = 0;
    d->resolveVisibleRegion(r0, rc, c0, cc);
    return cc;
}

void HeatMapChart::setVisibleRegion(int firstRow, int rowCount, int firstColumn, int columnCount)
{
    if (!d->hasData() || rowCount <= 0 || columnCount <= 0)
        return;
    const auto dims = d->modelDimensions;
    const int r0 = std::clamp(firstRow, 0, dims.first - 1);
    const int rc = std::clamp(rowCount, 1, dims.first - r0);
    const int c0 = std::clamp(firstColumn, 0, dims.second - 1);
    const int cc = std::clamp(columnCount, 1, dims.second - c0);
    const bool coversAll = (r0 == 0 && c0 == 0 && rc == dims.first && cc == dims.second);

    int prevR0 = 0, prevRC = 0, prevC0 = 0, prevCC = 0;
    d->resolveVisibleRegion(prevR0, prevRC, prevC0, prevCC);
    const bool prevZoomed = d->resolvedZoomed();

    d->hasCustomRegion = !coversAll;
    d->regionFirstRow = r0;
    d->regionRowCount = rc;
    d->regionFirstCol = c0;
    d->regionColCount = cc;

    if (prevR0 == r0 && prevRC == rc && prevC0 == c0 && prevCC == cc && prevZoomed == d->resolvedZoomed())
        return;
    d->invalidateLayoutOnly();
    emit visibleRegionChanged();
}

void HeatMapChart::resetVisibleRegion()
{
    if (!d->hasCustomRegion)
        return;
    d->hasCustomRegion = false;
    d->regionFirstRow = d->regionRowCount = d->regionFirstCol = d->regionColCount = 0;
    d->invalidateLayoutOnly();
    emit visibleRegionChanged();
}

int HeatMapChart::currentRow() const
{
    return d->currentRow;
}

int HeatMapChart::currentColumn() const
{
    return d->currentColumn;
}

void HeatMapChart::setCurrentCell(int row, int column)
{
    if (!d->model || row < 0 || row >= d->modelDimensions.first || column < 0 || column >= d->modelDimensions.second) {
        row = -1;
        column = -1;
    }
    d->currentReadoutVisible = (row >= 0 && column >= 0);
    if (row == d->currentRow && column == d->currentColumn) {
        d->syncReadout();
        return;
    }
    d->currentRow = row;
    d->currentColumn = column;
    d->syncReadout();
    update();
    QPointer<HeatMapChart> guard(this);
    QAccessibleValueChangeEvent event(this, currentCellText());
    QAccessible::updateAccessibility(&event);
    if (guard)
        emit currentCellChanged(row, column);
}

QString HeatMapChart::currentCellText() const
{
    if (d->loading)
        return {};
    if (!d->model || d->currentRow < 0 || d->currentRow >= d->modelDimensions.first || d->currentColumn < 0
        || d->currentColumn >= d->modelDimensions.second)
        return {};
    const double value = d->model->valueAt(d->currentRow, d->currentColumn);
    return d->formatCellHeading(d->currentRow, d->currentColumn) + QStringLiteral(": ") + d->formatCellValue(value);
}

QRectF HeatMapChart::plotRect() const
{
    if (d->needsLayout())
        d->layout();
    return d->plot;
}

QRectF HeatMapChart::colorBarRect() const
{
    if (d->needsLayout())
        d->layout();
    return d->colorBarBox;
}

QRectF HeatMapChart::cellRect(int row, int column) const
{
    if (d->needsLayout())
        d->layout();
    const auto geom = d->computeCellGeometry(d->plot);
    return d->cellRectFor(geom, d->plot, row, column);
}

bool HeatMapChart::cellAt(const QPointF& position, int& row, int& column) const
{
    if (d->needsLayout())
        d->layout();
    if (!d->plot.contains(position))
        return false;
    const auto geom = d->computeCellGeometry(d->plot);
    if (!geom.valid())
        return false;
    const double stepX = std::max(1.0e-6, geom.actualW + geom.effPadX);
    const double stepY = std::max(1.0e-6, geom.actualH + geom.effPadY);
    const int vc = std::clamp(int(std::floor((position.x() - d->plot.left()) / stepX)), 0, geom.cc - 1);
    const int vrFromTop = std::clamp(int(std::floor((position.y() - d->plot.top()) / stepY)), 0, geom.rc - 1);
    const int hitColumn = geom.c0 + vc;
    const int hitRow =
        d->options.coordinateMode == Cartesian ? (geom.r0 + geom.rc - 1 - vrFromTop) : (geom.r0 + vrFromTop);
    if ((geom.effPadX > 0.0 || geom.effPadY > 0.0)
        && !d->cellRectFor(geom, d->plot, hitRow, hitColumn).contains(position))
        return false;
    column = hitColumn;
    row = hitRow;
    return true;
}

quint64 HeatMapChart::rasterBuildCount() const
{
    return d->rasterBuilds;
}

QImage HeatMapChart::exportImage(double scale)
{
    if (QThread::currentThread() != thread() || !std::isfinite(scale) || scale <= 0.0 || width() <= 0 || height() <= 0)
        return {};
    const double w = std::ceil(width() * scale);
    const double h = std::ceil(height() * scale);
    if (!std::isfinite(w * h) || w < 1.0 || h < 1.0 || w * h > 16000000.0)
        return {};
    ensurePolished();
    d->prepareRenderState(true);
    QImage image(int(w), int(h), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return {};
    image.fill(themeColorsRef().bgCanvas);
    QPainter painter(&image);
    painter.scale(scale, scale);
    paintChart(painter, false);
    return image;
}

QByteArray HeatMapChart::exportPng(double scale)
{
    const QImage image = exportImage(scale);
    if (image.isNull())
        return {};
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG"))
        return {};
    return bytes;
}

QByteArray HeatMapChart::exportCsv(bool visibleRegionOnly) const
{
    if (QThread::currentThread() != thread())
        return {};
    return d->csvSnapshot(visibleRegionOnly).encode();
}

void HeatMapChart::copyImage(double scale)
{
    ::compatibility::detail::copyImage(this, exportImage(scale), [this](bool success) { emit imageCopied(success); });
}

void HeatMapChart::copyData(bool visibleRegionOnly)
{
    if (QThread::currentThread() != thread()) {
        emit dataCopied(false);
        return;
    }
    const HeatMapCsv snapshot = d->csvSnapshot(visibleRegionOnly);
    auto format = [snapshot] { return QString::fromUtf8(snapshot.encode()); };
    auto completed = [this](bool success) { emit dataCopied(success); };
    if (snapshot.rows * snapshot.columns >= 65536)
        ::compatibility::detail::copyGeneratedText(this, std::move(format), std::move(completed));
    else
        ::compatibility::detail::copyText(this, format(), std::move(completed));
}

QSize HeatMapChart::sizeHint() const
{
    const QSize minHint = minimumSizeHint();
    return QSize(std::clamp(std::max(676, minHint.width()), 260, kSizeHintCap),
        std::clamp(std::max(440, minHint.height()), 220, kSizeHintCap));
}

QSize HeatMapChart::minimumSizeHint() const
{
    if (d->loading || !d->hasData() || (d->minimumCellSize.width() <= 0 && d->minimumCellSize.height() <= 0))
        return QSize(260, 220);

    const auto chrome = d->measureChrome();
    int r0 = 0, rc = 0, c0 = 0, cc = 0;
    d->resolveVisibleRegion(r0, rc, c0, cc);

    const double padX = d->minimumCellSize.width() > 0 && (d->minimumCellSize.width() - d->cellPadding.width() >= 1.5)
        ? std::min(d->cellPadding.width(), d->minimumCellSize.width() * 0.45)
        : 0.0;
    const double padY =
        d->minimumCellSize.height() > 0 && (d->minimumCellSize.height() - d->cellPadding.height() >= 1.5)
        ? std::min(d->cellPadding.height(), d->minimumCellSize.height() * 0.45)
        : 0.0;

    const qint64 reqPlotW = d->minimumCellSize.width() > 0
        ? qint64(cc) * d->minimumCellSize.width() + qint64(std::ceil(std::max(0, cc - 1) * padX))
        : 0;
    const qint64 reqPlotH = d->minimumCellSize.height() > 0
        ? qint64(rc) * d->minimumCellSize.height() + qint64(std::ceil(std::max(0, rc - 1) * padY))
        : 0;

    const int minW = int(
        std::clamp<qint64>(qint64(std::ceil(chrome.left + chrome.right)) + reqPlotW, 260, kSizeHintCap));
    const int minH = int(
        std::clamp<qint64>(qint64(std::ceil(chrome.top + chrome.bottom)) + reqPlotH, 220, kSizeHintCap));
    return QSize(minW, minH);
}

void HeatMapChart::onThemeUpdated()
{
    if (d)
        d->invalidateRaster(true);
}

void HeatMapChart::paintEvent(QPaintEvent*)
{
    if ((d->rasterDirty && (!d->timer.isActive() || d->dimensionMismatch())) || d->needsLayout())
        d->prepareRenderState();
    QPainter painter(this);
    paintChart(painter, true);
}

void HeatMapChart::paintChart(QPainter& painter, bool interactive)
{
    painter.setRenderHint(QPainter::Antialiasing, true);
    const auto& colors = themeColorsRef();
    const bool dark = effectiveTheme() == Dark;
    const bool high = effectiveTheme() == HighContrast;

    painter.setBrush(colors.bgLayer);
    painter.setPen(QPen(high ? colors.strokeCard : tokens::border(dark), 1));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), themeRadius().overlay,
        themeRadius().overlay);

    if (!isEnabled())
        painter.setOpacity(0.45);

    qreal y = 24.0;
    if (!d->options.title.isEmpty()) {
        painter.setFont(themeFont(Typography::FontRole::Subtitle).toQFont());
        painter.setPen(colors.textPrimary);
        painter.drawText(QRectF(24.0, y, std::max(0, width() - 48), 28.0), Qt::AlignLeading | Qt::AlignVCenter,
            painter.fontMetrics().elidedText(d->options.title, Qt::ElideRight, std::max(0, width() - 48)));
        y += 32.0;
    }
    if (!d->options.subtitle.isEmpty()) {
        painter.setFont(themeFont(Typography::FontRole::Caption).toQFont());
        painter.setPen(colors.textSecondary);
        painter.drawText(QRectF(24.0, y, std::max(0, width() - 48), 16.0), Qt::AlignLeading | Qt::AlignVCenter,
            painter.fontMetrics().elidedText(d->options.subtitle, Qt::ElideRight, std::max(0, width() - 48)));
    }

    const auto geom = d->computeCellGeometry(d->plot);

    if (!d->plot.isEmpty()) {
        painter.save();
        painter.setBrush(colors.bgLayerAlt);
        painter.setPen(Qt::NoPen);
        painter.drawRect(d->plot);
        painter.restore();
    }

    if (geom.valid() && !d->raster.isNull()) {
        const qint64 visibleCells = qint64(geom.rc) * qint64(geom.cc);
        const int rows = d->raster.height();
        const int imgTop = d->options.coordinateMode == Cartesian ? (rows - (geom.r0 + geom.rc)) : geom.r0;

        painter.save();
        painter.setClipRect(d->plot);

        if ((geom.effPadX > 0.0 || geom.effPadY > 0.0) && visibleCells <= kPaddedTileLimit) {
            const qreal radius =
                (std::min(geom.effPadX, geom.effPadY) >= 2.0 && std::min(geom.actualW, geom.actualH) >= 12.0)
                ? std::min(2.0, std::min(geom.actualW, geom.actualH) * 0.12)
                : 0.0;
            painter.setPen(Qt::NoPen);
            painter.setRenderHint(QPainter::Antialiasing, radius > 0.0);
            for (int vr = 0; vr < geom.rc; ++vr) {
                const int imgY = imgTop + vr;
                const auto* scan = reinterpret_cast<const QRgb*>(d->raster.constScanLine(imgY));
                const qreal yPos = d->plot.top() + vr * (geom.actualH + geom.effPadY);
                for (int vc = 0; vc < geom.cc; ++vc) {
                    const QRgb px = scan[geom.c0 + vc];
                    const QColor fill = qAlpha(px) == 0 ? colors.bgLayerAlt : QColor::fromRgba(qUnpremultiply(px));
                    painter.setBrush(fill);
                    const QRectF tile(d->plot.left() + vc * (geom.actualW + geom.effPadX), yPos, geom.actualW,
                        geom.actualH);
                    if (radius > 0.0)
                        painter.drawRoundedRect(tile, radius, radius);
                    else
                        painter.drawRect(tile);
                }
            }
        } else {
            const QRectF srcRect(geom.c0, imgTop, geom.cc, geom.rc);
            painter.setRenderHint(QPainter::Antialiasing, false);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
            painter.drawImage(d->plot, d->raster, srcRect);

            if (geom.effPadX > 0.0) {
                QPen gapPen(colors.bgLayerAlt, geom.effPadX, Qt::SolidLine, Qt::FlatCap);
                painter.setPen(gapPen);
                for (int vc = 1; vc < geom.cc; ++vc) {
                    const qreal gx = d->plot.left() + vc * (geom.actualW + geom.effPadX) - geom.effPadX * 0.5;
                    painter.drawLine(QPointF(gx, d->plot.top()), QPointF(gx, d->plot.bottom()));
                }
            }
            if (geom.effPadY > 0.0) {
                QPen gapPen(colors.bgLayerAlt, geom.effPadY, Qt::SolidLine, Qt::FlatCap);
                painter.setPen(gapPen);
                for (int vr = 1; vr < geom.rc; ++vr) {
                    const qreal gy = d->plot.top() + vr * (geom.actualH + geom.effPadY) - geom.effPadY * 0.5;
                    painter.drawLine(QPointF(d->plot.left(), gy), QPointF(d->plot.right(), gy));
                }
            }
        }

        if (d->options.gridLinesVisible && geom.cellW >= 4.0 && geom.cellH >= 4.0 && geom.effPadX == 0.0
            && geom.effPadY == 0.0) {
            const QColor gridColor =
                high ? colors.strokeDivider : (dark ? QColor(145, 150, 160, 110) : QColor(120, 128, 138, 120));
            painter.setRenderHint(QPainter::Antialiasing, false);
            painter.setPen(QPen(gridColor, 1));
            for (int vc = 1; vc < geom.cc; ++vc) {
                const qreal x = d->plot.left() + vc * geom.cellW;
                painter.drawLine(QPointF(x, d->plot.top()), QPointF(x, d->plot.bottom()));
            }
            for (int vr = 1; vr < geom.rc; ++vr) {
                const qreal yLine = d->plot.top() + vr * geom.cellH;
                painter.drawLine(QPointF(d->plot.left(), yLine), QPointF(d->plot.right(), yLine));
            }
        }

        if (d->options.cellValuesVisible && geom.actualW >= 36.0 && geom.actualH >= 18.0
            && visibleCells <= kCellTextLimit) {
            const QRect cells(geom.c0, geom.r0, geom.cc, geom.rc);
            // Keep the numbers paired with the painted raster while cell edits await the frame timer.
            if (!d->rasterDirty && (d->labelRasterBuild != d->rasterBuilds || d->labelRegion != cells)) {
                const auto data = d->model->dataSnapshot();
                d->labelRegion = cells;
                d->labelValues.resize(int(visibleCells));
                for (int r = 0; r < geom.rc; ++r) {
                    const auto* row = data.rawValues() + qint64(geom.r0 + r) * data.columnCount() + geom.c0;
                    std::copy_n(row, geom.cc, d->labelValues.begin() + r * geom.cc);
                }
                d->labelRasterBuild = d->rasterBuilds;
            }
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setFont(themeFont(Typography::FontRole::Caption).toQFont());
            for (int vr = 0; vr < geom.rc; ++vr) {
                const int r = d->options.coordinateMode == Cartesian ? (geom.r0 + geom.rc - 1 - vr) : (geom.r0 + vr);
                const int imgY = imgTop + vr;
                const auto* scan = reinterpret_cast<const QRgb*>(d->raster.constScanLine(imgY));
                for (int vc = 0; vc < geom.cc; ++vc) {
                    const int c = geom.c0 + vc;
                    if (!d->labelRegion.contains(c, r))
                        continue;
                    const int labelIndex = (r - d->labelRegion.y()) * d->labelRegion.width() + c - d->labelRegion.x();
                    const double val = d->labelValues.at(labelIndex);
                    if (!std::isfinite(val))
                        continue;
                    painter.setPen(cellTextColor(scan[c], colors.bgLayerAlt));
                    const QRectF tile(d->plot.left() + vc * (geom.actualW + geom.effPadX),
                        d->plot.top() + vr * (geom.actualH + geom.effPadY), geom.actualW, geom.actualH);
                    painter.drawText(tile.adjusted(2.0, 0.0, -2.0, 0.0), Qt::AlignCenter,
                        painter.fontMetrics().elidedText(formatNumber(this, val), Qt::ElideRight,
                            std::max(0, int(geom.actualW - 4.0))));
                }
            }
        }

        painter.restore();
    }

    if (!d->plot.isEmpty()) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, false);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(high ? colors.strokeCard : tokens::baseline(dark), 1));
        painter.drawRect(d->plot.adjusted(0.5, 0.5, -0.5, -0.5));
        painter.restore();
    }

    d->paintAxesAndColorBar(painter, geom);

    if (d->loading || !d->hasData()) {
        painter.setFont(themeFont(Typography::FontRole::BodyStrong).toQFont());
        painter.setPen(colors.textPrimary);
        painter.drawText(d->plot.adjusted(0, -14, 0, -14), Qt::AlignCenter,
            d->loading ? tr("Preparing heat map") : tr("No matrix data"));
        painter.setFont(themeFont(Typography::FontRole::Caption).toQFont());
        painter.setPen(colors.textSecondary);
        painter.drawText(d->plot.adjusted(0, 14, 0, 14), Qt::AlignCenter,
            d->loading ? tr("The heat map will appear when ready.") : tr("Attach a HeatMapModel to display values."));
    }

    if (interactive)
        d->paintCursor(painter, geom);

    if (interactive && hasFocus() && isEnabled() && d->keyboardFocusVisible) {
        painter.setOpacity(1.0);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(colors.accentDefault, 2));
        painter.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), themeRadius().overlay, themeRadius().overlay);
    }
}

void HeatMapChart::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    d->invalidateLayoutOnly();
}

void HeatMapChart::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    d->invalidateLayoutOnly();
}

void HeatMapChart::hideEvent(QHideEvent* event)
{
    d->timer.stop();
    d->dismissReadout();
    QWidget::hideEvent(event);
}

void HeatMapChart::focusInEvent(QFocusEvent* event)
{
    QWidget::focusInEvent(event);
    if (event->reason() == Qt::MouseFocusReason)
        d->keyboardFocusVisible = false;
    else if (event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason
        || event->reason() == Qt::ShortcutFocusReason)
        d->keyboardFocusVisible = true;
    update();
}

void HeatMapChart::focusOutEvent(QFocusEvent* event)
{
    QWidget::focusOutEvent(event);
    d->dismissReadout();
    update();
}

void HeatMapChart::mouseMoveEvent(QMouseEvent* event)
{
    d->currentReadoutVisible = false;
    const bool surfaceActive = isVisible()
        || (window() && window()->testAttribute(Qt::WA_DontShowOnScreen) && !isHidden());
    if ((d->rasterDirty || d->needsLayout()) && !d->timer.isActive() && surfaceActive && width() > 0 && height() > 0)
        d->prepareRenderState();

    int r = -1;
    int c = -1;
    const QPointF pos = compatibility::detail::mouseLocalPosition(event);
    if (isEnabled() && cellAt(pos, r, c)) {
        d->hoverRow = r;
        d->hoverColumn = c;
        d->hoverPosition = pos;
    } else {
        d->clearHover();
    }
    d->syncReadout();
    update();
    QWidget::mouseMoveEvent(event);
}

void HeatMapChart::mousePressEvent(QMouseEvent* event)
{
    d->keyboardFocusVisible = false;
    update();
    if (event->button() == Qt::LeftButton && isEnabled()) {
        if (d->needsLayout())
            d->prepareRenderState();
        int r = -1;
        int c = -1;
        const QPointF pos = compatibility::detail::mouseLocalPosition(event);
        if (cellAt(pos, r, c)) {
            d->hoverRow = r;
            d->hoverColumn = c;
            d->hoverPosition = pos;
            QPointer<HeatMapChart> guard(this);
            setCurrentCell(r, c);
            if (guard)
                emit cellActivated(r, c);
            return;
        }
    }
    d->dismissReadout();
    QWidget::mousePressEvent(event);
}

void HeatMapChart::leaveEvent(QEvent* event)
{
    d->dismissReadout();
    update();
    QWidget::leaveEvent(event);
}

void HeatMapChart::keyPressEvent(QKeyEvent* event)
{
    d->keyboardFocusVisible = true;
    update();

    if (event->key() == Qt::Key_Escape) {
        d->dismissReadout();
        if (isZoomed()) {
            event->accept();
            resetVisibleRegion();
        } else {
            QWidget::keyPressEvent(event);
        }
        return;
    }

    if (d->loading || !d->hasData()) {
        QWidget::keyPressEvent(event);
        return;
    }

    int r0 = 0, rc = 0, c0 = 0, cc = 0;
    d->resolveVisibleRegion(r0, rc, c0, cc);
    const int rMax = r0 + rc - 1;
    const int cMax = c0 + cc - 1;
    const bool cartesian = d->options.coordinateMode == Cartesian;

    int row = d->currentRow;
    int col = d->currentColumn;
    const bool hasCurrent = (row >= r0 && row <= rMax && col >= c0 && col <= cMax);
    if (!hasCurrent) {
        row = cartesian ? rMax : r0;
        col = c0;
    }

    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space) {
        d->clearHover();
        if (hasCurrent) {
            d->currentReadoutVisible = true;
            d->syncReadout();
            emit cellActivated(row, col);
        }
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Left) {
        if (hasCurrent)
            col = std::max(c0, col - 1);
    } else if (event->key() == Qt::Key_Right) {
        if (hasCurrent)
            col = std::min(cMax, col + 1);
    } else if (event->key() == Qt::Key_Up) {
        if (hasCurrent)
            row = cartesian ? std::min(rMax, row + 1) : std::max(r0, row - 1);
    } else if (event->key() == Qt::Key_Down) {
        if (hasCurrent)
            row = cartesian ? std::max(r0, row - 1) : std::min(rMax, row + 1);
    } else if (event->key() == Qt::Key_Home) {
        col = c0;
        if (event->modifiers() & Qt::ControlModifier)
            row = cartesian ? rMax : r0;
    } else if (event->key() == Qt::Key_End) {
        col = cMax;
        if (event->modifiers() & Qt::ControlModifier)
            row = cartesian ? r0 : rMax;
    } else {
        QWidget::keyPressEvent(event);
        return;
    }

    d->clearHover();
    setCurrentCell(row, col);
    event->accept();
}

void HeatMapChart::wheelEvent(QWheelEvent* event)
{
    if (!(event->modifiers() & Qt::ControlModifier) || !d->hasData() || d->loading) {
        event->ignore();
        return;
    }
    const qreal delta = fluentWheelDeltaY(event);
    if (qFuzzyIsNull(delta)) {
        event->ignore();
        return;
    }

    const auto dims = d->modelDimensions;
    int r0 = 0, rc = 0, c0 = 0, cc = 0;
    d->resolveVisibleRegion(r0, rc, c0, cc);

    int anchorRow = r0 + rc / 2;
    int anchorCol = c0 + cc / 2;
    cellAt(fluentWheelPosition(event), anchorRow, anchorCol);

    const bool zoomIn = delta > 0.0;
    int newRows = zoomIn
        ? std::max(1, std::min(rc - 1, qRound(rc * 0.75)))
        : std::min(dims.first, std::max(rc + 1, qRound(rc * 1.333)));
    int newCols = zoomIn
        ? std::max(1, std::min(cc - 1, qRound(cc * 0.75)))
        : std::min(dims.second, std::max(cc + 1, qRound(cc * 1.333)));

    if (newRows >= dims.first && newCols >= dims.second) {
        resetVisibleRegion();
        event->accept();
        return;
    }

    const double rowFrac = rc > 1 ? double(anchorRow - r0) / double(rc - 1) : 0.5;
    const double colFrac = cc > 1 ? double(anchorCol - c0) / double(cc - 1) : 0.5;
    const int newR0 = std::clamp(anchorRow - qRound(rowFrac * (newRows - 1)), 0, dims.first - newRows);
    const int newC0 = std::clamp(anchorCol - qRound(colFrac * (newCols - 1)), 0, dims.second - newCols);
    setVisibleRegion(newR0, newRows, newC0, newCols);
    event->accept();
}

void HeatMapChart::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::EnabledChange && !isEnabled())
        d->dismissReadout();
    if (event->type() == QEvent::LocaleChange || event->type() == QEvent::FontChange
        || event->type() == QEvent::LayoutDirectionChange)
        d->invalidateLayoutOnly();
}

} // namespace fluent::charts
