#ifndef FLUENTQT_HEATMAPCHART_H
#define FLUENTQT_HEATMAPCHART_H

#include "../../compatibility/LibraryExport.h"
#include <QGradient>
#include <QImage>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QWidget>
#include <memory>
#include "HeatMapModel.h"
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

namespace fluent::charts {

class HeatMapChartPrivate;
struct HeatMapOption;

/**
 * @brief Discrete 2D heat map widget backed by a caller-owned HeatMapModel.
 * Uses a color lookup table and cached raster surface to render up to 1,000 x 1,000 cells cleanly across Matrix
 * and Cartesian coordinate modes, with optional color bar, adaptive grid lines, cell padding, and sub-region zoom.
 * zh_CN: 基于调用方持有生命周期的 HeatMapModel 的二维离散热力图控件。
 * 通过颜色查找表和缓存位图渲染最高 1000 x 1000 单元格，支持矩阵与笛卡尔坐标系、可开关色阶条、自适应网格线、
 * 单元格间距以及动态局部缩放视图。
 */
class FLUENT_QT_EXPORT HeatMapChart : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged)
    Q_PROPERTY(QString valueSuffix READ valueSuffix WRITE setValueSuffix NOTIFY valueSuffixChanged)
    Q_PROPERTY(QString xAxisTitle READ xAxisTitle WRITE setXAxisTitle NOTIFY xAxisTitleChanged)
    Q_PROPERTY(QString yAxisTitle READ yAxisTitle WRITE setYAxisTitle NOTIFY yAxisTitleChanged)
    Q_PROPERTY(QString colorBarTitle READ colorBarTitle WRITE setColorBarTitle NOTIFY colorBarTitleChanged)
    Q_PROPERTY(bool loading READ isLoading WRITE setLoading NOTIFY loadingChanged)
    Q_PROPERTY(CoordinateMode coordinateMode READ coordinateMode WRITE setCoordinateMode NOTIFY coordinateModeChanged)
    Q_PROPERTY(ColorScale colorScale READ colorScale WRITE setColorScale NOTIFY colorScaleChanged)
    Q_PROPERTY(bool colorBarVisible READ isColorBarVisible WRITE setColorBarVisible NOTIFY colorBarVisibleChanged)
    Q_PROPERTY(bool gridLinesVisible READ isGridLinesVisible WRITE setGridLinesVisible NOTIFY gridLinesVisibleChanged)
    Q_PROPERTY(bool cellValuesVisible
        READ isCellValuesVisible
        WRITE setCellValuesVisible
        NOTIFY cellValuesVisibleChanged)
    Q_PROPERTY(bool autoValueRange READ isAutoValueRange NOTIFY valueRangeChanged)
    Q_PROPERTY(bool autoXBounds READ isAutoXBounds NOTIFY xBoundsChanged)
    Q_PROPERTY(bool autoYBounds READ isAutoYBounds NOTIFY yBoundsChanged)
    Q_PROPERTY(bool zoomed READ isZoomed NOTIFY visibleRegionChanged)
    Q_PROPERTY(QSize minimumCellSize READ minimumCellSize WRITE setMinimumCellSize NOTIFY minimumCellSizeChanged)
    Q_PROPERTY(QSizeF cellPadding READ cellPadding WRITE setCellPadding NOTIFY cellPaddingChanged)
    Q_PROPERTY(int maximumFrameRate READ maximumFrameRate WRITE setMaximumFrameRate NOTIFY maximumFrameRateChanged)
public:
    enum CoordinateMode { Matrix, Cartesian };
    Q_ENUM(CoordinateMode)

    enum ColorScale { Thermal, Viridis, Accent, CoolWarm, Custom };
    Q_ENUM(ColorScale)

    explicit HeatMapChart(QWidget* parent = nullptr);
    ~HeatMapChart() override;

    /**
     * @brief Returns a presentation snapshot excluding the model, selection and viewport.
     * zh_CN: 获取显示配置的副本，不包含模型、选中项和视口。
     */
    HeatMapOption option() const;
    /** @brief Check the configuration without changing the view. zh_CN: 校验配置并返回错误码和字段路径，不改变视图。 */
    ChartValidationResult validateOption(const HeatMapOption& option) const;
    /** @brief Apply a complete configuration and return structured diagnostics. zh_CN: 一次应用完整配置，返回结构化诊断结果。 */
    ChartValidationResult applyOption(const HeatMapOption& option);
    /**
     * @brief Returns the first invalid field and reason, or an empty string for a valid option.
     * zh_CN: 返回首个无效字段及原因，配置有效时返回空字符串。
     */
    QString optionError(const HeatMapOption& option) const;
    /**
     * @brief Replaces the presentation in one update. Returns false without changing anything on invalid input.
     * zh_CN: 一次应用整份显示配置。配置无效时返回 false 并保留原状态。
     */
    bool setOption(const HeatMapOption& option);

    /**
     * @brief Attaches a caller-owned HeatMapModel without taking ownership; pass nullptr to clear.
     * zh_CN: 绑定由调用方管理生命周期的 HeatMapModel；传入 nullptr 可清空。
     */
    void setModel(HeatMapModel* model);
    HeatMapModel* model() const;

    QString title() const;
    void setTitle(const QString& title);
    QString subtitle() const;
    void setSubtitle(const QString& subtitle);
    /**
     * @brief Unit suffix appended to readouts and color-bar labels (e.g. " C" or "%").
     * zh_CN: 附加在悬停提示和色阶刻度数值后的单位后缀，不改变原始数据。
     */
    QString valueSuffix() const;
    void setValueSuffix(const QString& suffix);
    QString xAxisTitle() const;
    void setXAxisTitle(const QString& title);
    QString yAxisTitle() const;
    void setYAxisTitle(const QString& title);
    QString colorBarTitle() const;
    void setColorBarTitle(const QString& title);

    /**
     * @brief Shows a placeholder loading state while the application prepares a snapshot.
     * zh_CN: 在应用准备数据期间显示加载占位状态。
     */
    bool isLoading() const;
    void setLoading(bool loading);

    CoordinateMode coordinateMode() const;
    void setCoordinateMode(CoordinateMode mode);

    ColorScale colorScale() const;
    void setColorScale(ColorScale scale);
    QGradientStops colorStops() const;
    /**
     * @brief Installs custom [0, 1] color stops (at least two stops) and switches colorScale to Custom.
     * zh_CN: 设置不少于两项的 [0, 1] 归一化自定义色阶端点，并将 colorScale 切换为 Custom。
     */
    void setColorStops(const QGradientStops& stops);
    /**
     * @brief Maps a data value through the active color scale and value range; returns invalid QColor for NaN.
     * zh_CN: 按当前色阶和数值范围映射单元格颜色；NaN 返回无效透明色。
     */
    QColor colorForValue(double value) const;

    bool isColorBarVisible() const;
    void setColorBarVisible(bool visible);
    bool isGridLinesVisible() const;
    void setGridLinesVisible(bool visible);
    bool isCellValuesVisible() const;
    void setCellValuesVisible(bool visible);

    /**
     * @brief Minimum logical cell dimensions (clamped to [0, 512]); expands size hints when nonzero.
     * zh_CN: 单元格最小逻辑尺寸（限制在 [0, 512]）；非零时会同步扩大控件期望与最小尺寸提示。
     */
    QSize minimumCellSize() const;
    void setMinimumCellSize(const QSize& size);
    /**
     * @brief Horizontal and vertical gap between adjacent discrete cells in logical pixels.
     * zh_CN: 相邻离散单元格之间的水平和垂直逻辑像素间距。
     */
    QSizeF cellPadding() const;
    void setCellPadding(const QSizeF& padding);

    /**
     * @brief Limits raster rebuilds from cell edits. Explicit image exports use current data immediately.
     * zh_CN: 限制单元格编辑触发的位图重建频率。显式导出图像时立即使用当前数据。
     */
    int maximumFrameRate() const;
    void setMaximumFrameRate(int rate);

    bool isAutoValueRange() const;
    double minimumValue() const;
    double maximumValue() const;
    /**
     * @brief Sets an explicit finite increasing [minimum, maximum] value mapping range; invalid ranges are ignored.
     * zh_CN: 设置显式递增的有限映射数值范围 [minimum, maximum]；无效范围会被忽略。
     */
    void setValueRange(double minimum, double maximum);
    void resetValueRange();

    bool isAutoXBounds() const;
    double minimumX() const;
    double maximumX() const;
    /**
     * @brief Sets explicit Cartesian X-axis extent covering all model columns; ignored when invalid.
     * zh_CN: 设置覆盖完整列范围的笛卡尔 X 轴物理区间；无效范围会被忽略。
     */
    void setXBounds(double minimum, double maximum);
    void resetXBounds();

    bool isAutoYBounds() const;
    double minimumY() const;
    double maximumY() const;
    /**
     * @brief Sets explicit Cartesian Y-axis extent covering all model rows; ignored when invalid.
     * zh_CN: 设置覆盖完整行范围的笛卡尔 Y 轴物理区间；无效范围会被忽略。
     */
    void setYBounds(double minimum, double maximum);
    void resetYBounds();

    bool isZoomed() const;
    int firstVisibleRow() const;
    int visibleRowCount() const;
    int firstVisibleColumn() const;
    int visibleColumnCount() const;
    /**
     * @brief Restricts the viewport to a contiguous sub-matrix starting at (firstRow, firstColumn).
     * zh_CN: 将视口限制在从 (firstRow, firstColumn) 开始的连续子矩阵区域。
     */
    void setVisibleRegion(int firstRow, int rowCount, int firstColumn, int columnCount);
    void resetVisibleRegion();

    int currentRow() const;
    int currentColumn() const;
    /**
     * @brief Moves the data cursor to (row, column); pass out-of-range coordinates such as (-1, -1) to clear.
     * zh_CN: 将数据游标移动到 (row, column)；传入越界索引（如 -1, -1）可清空选择。
     */
    void setCurrentCell(int row, int column);
    QString currentCellText() const;

    QRectF plotRect() const;
    QRectF colorBarRect() const;
    /**
     * @brief Returns the rendered widget-coordinate rectangle for (row, column), or empty if outside view.
     * zh_CN: 返回单元格 (row, column) 在控件坐标系中的矩形区域；不可见或越界时返回空矩形。
     */
    QRectF cellRect(int row, int column) const;
    /**
     * @brief Maps a visible cell to its row and column. Padding and the loading placeholder have no hit.
     * PySide6 returns (row, column) on a hit and None on a miss.
     * zh_CN: 将可见单元格位置映射到行列。间隙和加载占位区不命中。PySide6 命中时返回行列元组，否则返回 None。
     */
    bool cellAt(const QPointF& position, int& row, int& column) const;
    /**
     * @brief Number of raster LUT passes performed on data, theme, scale, or coordinate-mode changes.
     * zh_CN: 已执行的色阶查找表光栅构建次数（仅在数据、色阶、主题或坐标系变化时递增）。
     */
    quint64 rasterBuildCount() const;

    /**
     * @brief Exports the chart image at the requested pixel scale (without cursor, readout, or focus ring).
     * zh_CN: 按指定缩放倍率导出热力图图像（不含游标、提示气泡和焦点框），须在 GUI 线程调用。
     */
    QImage exportImage(double scale = 1.0);
    QByteArray exportPng(double scale = 1.0);
    /**
     * @brief Exports raw matrix values as wide UTF-8 CRLF CSV; optionally limits output to the zoomed region.
     * zh_CN: 将原始矩阵数据导出为宽表 UTF-8 CRLF CSV；可选仅导出当前可见子区域。
     */
    QByteArray exportCsv(bool visibleRegionOnly = false) const;
    /**
     * @brief Copies exportImage(scale) to the clipboard and emits imageCopied().
     * zh_CN: 将热力图图像复制到剪贴板，完成后发出 imageCopied()。
     */
    Q_SLOT void copyImage(double scale = 1.0);
    /**
     * @brief Copies exportCsv(visibleRegionOnly) to the clipboard and emits dataCopied().
     * zh_CN: 将导出的矩阵 CSV 复制到剪贴板，完成后发出 dataCopied()。
     */
    Q_SLOT void copyData(bool visibleRegionOnly = false);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void onThemeUpdated() override;

signals:
    void optionChanged();
    void modelChanged();
    void titleChanged(const QString& title);
    void subtitleChanged(const QString& subtitle);
    void valueSuffixChanged(const QString& suffix);
    void xAxisTitleChanged(const QString& title);
    void yAxisTitleChanged(const QString& title);
    void colorBarTitleChanged(const QString& title);
    void loadingChanged(bool loading);
    void coordinateModeChanged(CoordinateMode mode);
    void colorScaleChanged(ColorScale scale);
    void colorStopsChanged();
    void colorBarVisibleChanged(bool visible);
    void gridLinesVisibleChanged(bool visible);
    void cellValuesVisibleChanged(bool visible);
    void minimumCellSizeChanged(const QSize& size);
    void cellPaddingChanged(const QSizeF& padding);
    void maximumFrameRateChanged(int rate);
    void valueRangeChanged();
    void xBoundsChanged();
    void yBoundsChanged();
    void visibleRegionChanged();
    void currentCellChanged(int row, int column);
    void cellActivated(int row, int column);
    void imageCopied(bool success);
    void dataCopied(bool success);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void paintChart(QPainter& painter, bool interactive);
    std::unique_ptr<HeatMapChartPrivate> d;
};

/**
 * @brief Heat map presentation. A manual value range controls the color scale only.
 * zh_CN: 热力图显示配置。手动数值范围只影响颜色映射。
 */
struct HeatMapOption {
    HeatMapChart::CoordinateMode coordinateMode = HeatMapChart::Matrix;
    HeatMapChart::ColorScale colorScale = HeatMapChart::Thermal;
    QGradientStops customStops;
    QString title;
    QString subtitle;
    QString valueSuffix;
    QString xAxisTitle;
    QString yAxisTitle;
    QString colorBarTitle;
    bool colorBarVisible = true;
    bool gridLinesVisible = true;
    bool cellValuesVisible = false;
    bool readoutEnabled = true;
    bool autoValueRange = true;
    double minimumValue = 0;
    double maximumValue = 1;
};
} // namespace fluent::charts

#endif
