#ifndef IMAGEVIEWER_H
#define IMAGEVIEWER_H

#include "../../compatibility/LibraryExport.h"
#include <memory>

#include <QElapsedTimer>
#include <QPixmap>
#include <QPointF>
#include <QSizeF>
#include <QWidget>

#include "../../compatibility/InputEventCompat.h"
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

class QImage;
class QMovie;
class QVariantAnimation;

namespace compatibility::detail {
class ScopedWidgetCursor;
}

namespace fluent::scrolling {

class ImageViewerZoomBar;
class ImageViewerZoomIndicator;

namespace detail {
class ImageViewerPixmapCache;
}

/**
 * @brief Pan-and-zoom viewer for a single image.
 * Supports wheel/pinch zoom, drag panning, and keyboard shortcuts; passes wheel input to an enclosing container when no pan range remains.
 * zh_CN: 单张图片查看器，支持鼠标滚轮/双指捏合缩放、拖拽平移以及快捷键放大缩小；边缘无余量时把滚动交给外层容器。
 */
class FLUENT_QT_EXPORT ImageViewer : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT

    /**
     * @brief Image shown by the viewer; setting a new one resets the view.
     * zh_CN: 查看器显示的图片；设置新图片会复位视图。
     */
    Q_PROPERTY(QPixmap pixmap READ pixmap WRITE setPixmap NOTIFY pixmapChanged)
    /**
     * @brief Current zoom factor; 1.0 is the image's device-independent size.
     * zh_CN: 当前缩放因子；1.0 为图片的设备无关尺寸。
     */
    Q_PROPERTY(qreal zoomFactor READ zoomFactor WRITE setZoomFactor NOTIFY zoomFactorChanged)
    /**
     * @brief Smallest zoom factor; the fit factor stays reachable below it.
     * zh_CN: 最小缩放因子；低于它的适应比例仍然可以到达。
     */
    Q_PROPERTY(qreal minZoomFactor READ minZoomFactor WRITE setMinZoomFactor NOTIFY minZoomFactorChanged)
    /**
     * @brief Largest zoom factor; the fit factor stays reachable above it.
     * zh_CN: 最大缩放因子；高于它的适应比例仍然可以到达。
     */
    Q_PROPERTY(qreal maxZoomFactor READ maxZoomFactor WRITE setMaxZoomFactor NOTIFY maxZoomFactorChanged)
    /**
     * @brief Image point, in device-independent image pixels, shown at the viewport center.
     * zh_CN: 显示在视口中心的图片坐标点，单位为设备无关的图片像素。
     */
    Q_PROPERTY(QPointF viewCenter READ viewCenter WRITE setViewCenter NOTIFY viewCenterChanged)
    /**
     * @brief Whether the view follows a fit rule when the viewport resizes.
     * zh_CN: 视口尺寸变化时视图是否跟随适应规则。
     */
    Q_PROPERTY(FitMode fitMode READ fitMode WRITE setFitMode NOTIFY fitModeChanged)
    /**
     * @brief What an unmodified mouse wheel does.
     * zh_CN: 不按修饰键的鼠标滚轮执行的操作。
     */
    Q_PROPERTY(WheelAction wheelAction READ wheelAction WRITE setWheelAction NOTIFY wheelActionChanged)
    /**
     * @brief Visibility policy of the built-in zoom controls.
     * zh_CN: 内置缩放工具条的可见性策略。
     */
    Q_PROPERTY(ControlsVisibility controlsVisibility
        READ controlsVisibility
        WRITE setControlsVisibility
        NOTIFY controlsVisibilityChanged)
    /**
     * @brief Whether direct zoom input briefly shows the zoom percentage when the controls are hidden.
     * zh_CN: 工具条隐藏时，直接缩放输入是否短暂显示缩放比例。
     */
    Q_PROPERTY(bool zoomIndicatorEnabled
        READ isZoomIndicatorEnabled
        WRITE setZoomIndicatorEnabled
        NOTIFY zoomIndicatorEnabledChanged)
    /**
     * @brief Whether the viewer paints its rounded background and border.
     * zh_CN: 查看器是否绘制圆角背景和边框。
     */
    Q_PROPERTY(bool frameVisible READ isFrameVisible WRITE setFrameVisible NOTIFY frameVisibleChanged)
    /**
     * @brief Sampling used to scale the image; Fast keeps individual pixels sharp.
     * zh_CN: 缩放图片时的采样方式；Fast 可保持单个像素清晰。
     */
    Q_PROPERTY(Qt::TransformationMode transformationMode
        READ transformationMode
        WRITE setTransformationMode
        NOTIFY transformationModeChanged)
    /**
     * @brief Enables the local pointer magnifier loupe over the image.
     * zh_CN: 是否启用随指针移动的局部放大镜。
     */
    Q_PROPERTY(bool magnifierEnabled READ isMagnifierEnabled WRITE setMagnifierEnabled NOTIFY magnifierEnabledChanged)
    /**
     * @brief Extra zoom multiplier applied inside the magnifier loupe [1.25, 16.0]; default 2.5.
     * zh_CN: 局部放大镜的额外放大倍率 [1.25, 16.0]，默认 2.5。
     */
    Q_PROPERTY(qreal magnifierZoom READ magnifierZoom WRITE setMagnifierZoom NOTIFY magnifierZoomChanged)
    /**
     * @brief Radius of the circular magnifier lens in logical pixels [32, 240]; default 84.
     * zh_CN: 放大镜圆形视口的半径（逻辑像素 [32, 240]，默认 84）。
     */
    Q_PROPERTY(int magnifierRadius READ magnifierRadius WRITE setMagnifierRadius NOTIFY magnifierRadiusChanged)
    /**
     * @brief Whether the magnifier loupe is currently visible at the pointer position.
     * zh_CN: 放大镜当前是否在指针位置处于显示状态。
     */
    Q_PROPERTY(bool magnifierActive READ isMagnifierActive NOTIFY magnifierActiveChanged)
    /**
     * @brief Whether an animated image source (GIF/APNG/WebP) is loaded.
     * zh_CN: 当前是否加载了动图资源（GIF/APNG/WebP）。
     */
    Q_PROPERTY(bool animated READ isAnimated NOTIFY animationSourceChanged)
    /**
     * @brief Playback request state for the active animated image.
     * zh_CN: 当前动图的播放状态。
     */
    Q_PROPERTY(bool animationPlaying READ isAnimationPlaying WRITE setAnimationPlaying NOTIFY animationPlayingChanged)
    /**
     * @brief Whether animated playback loops continuously; default true.
     * zh_CN: 动图是否循环播放，默认 true。
     */
    Q_PROPERTY(bool animationLooping READ isAnimationLooping WRITE setAnimationLooping NOTIFY animationLoopingChanged)
    /**
     * @brief Frame count of the loaded animated image, or 0 if unknown/static.
     * zh_CN: 当前动图的总帧数；静态图或未知帧数时为 0。
     */
    Q_PROPERTY(int animationFrameCount READ animationFrameCount NOTIFY animationSourceChanged)
    /**
     * @brief Current frame index of the active animated image, or -1 for static images.
     * zh_CN: 当前动图帧索引；静态图时为 -1。
     */
    Q_PROPERTY(int currentAnimationFrame READ currentAnimationFrame NOTIFY currentAnimationFrameChanged)

public:
    /**
     * @brief Fit rule followed by the view.
     * zh_CN: 视图遵循的适应规则。
     */
    enum class FitMode {
        Manual,   ///< Keeps the zoom factor and view center. zh_CN: 保持缩放因子和视图中心。
        Contain,  ///< Fits the whole image, enlarging small images. zh_CN: 完整适应视口，小图也会放大。
        ScaleDown ///< Fits large images and keeps small ones at 100%. zh_CN: 大图缩小适应，小图保持 100%。
    };
    Q_ENUM(FitMode)

    /**
     * @brief Action of an unmodified mouse wheel.
     * zh_CN: 不按修饰键的鼠标滚轮动作。
     */
    enum class WheelAction {
        Zoom, ///< Zooms around the pointer. zh_CN: 围绕指针缩放。
        Pan   ///< Pans, or passes the wheel to the parent without range. zh_CN: 平移；没有范围时交给父控件。
    };
    Q_ENUM(WheelAction)

    /**
     * @brief Visibility policy of the zoom controls.
     * zh_CN: 缩放工具条的可见性策略。
     */
    enum class ControlsVisibility {
        Hidden, ///< Never shown. zh_CN: 始终隐藏。
        Auto,   ///< Shown while hovered, focused or dragged. zh_CN: 悬停、聚焦或拖动时显示。
        Visible ///< Always shown while an image is set. zh_CN: 设置图片后始终显示。
    };
    Q_ENUM(ControlsVisibility)

    explicit ImageViewer(QWidget* parent = nullptr);
    ~ImageViewer() override;

    QPixmap pixmap() const { return m_pixmap; }
    void setPixmap(const QPixmap& pixmap);

    /**
     * @brief Converts an image to a pixmap and shows it (resets view and clears active animation).
     * zh_CN: 将图片转换为 pixmap 并显示（会复位视图并清除当前动图）。
     */
    void setImage(const QImage& image);

    /**
     * @brief Replaces the displayed frame without resetting pan, zoom, or fit mode when an image is already shown.
     * zh_CN: 更新当前显示帧，在已有图片时保留当前的缩放、平移与适应模式。
     */
    Q_INVOKABLE void updatePixmapFrame(const QPixmap& pixmap);
    /**
     * @brief Converts an image to a pixmap and updates the frame while preserving the active viewport.
     * zh_CN: 将图像转换为 pixmap 并保留当前视口缩放与平移进行帧更新。
     */
    Q_INVOKABLE void updateImageFrame(const QImage& image);

    /**
     * @brief Loads and starts playing an animated image file (such as GIF, APNG, or WebP) while preserving zoom/pan across frames.
     * zh_CN: 加载并播放动图文件（如 GIF、APNG 或 WebP），帧切换时保留当前缩放与平移状态。
     */
    bool setAnimatedFile(const QString& filePath);
    /**
     * @brief Loads and starts playing encoded animated image bytes while preserving zoom/pan across frames.
     * zh_CN: 从字节数据加载并播放动图，帧切换时保留当前缩放与平移状态。
     */
    bool setAnimatedData(const QByteArray& data, const QByteArray& format = QByteArray());
    /**
     * @brief Stops and releases any loaded animation source, leaving the current frame if present or clearing via setPixmap().
     * zh_CN: 停止并释放当前动图资源，保留当前显示的静态帧。
     */
    void clearAnimation();

    bool isAnimated() const;
    bool isAnimationPlaying() const { return m_animationPlaying; }
    void setAnimationPlaying(bool playing);
    bool isAnimationLooping() const { return m_animationLooping; }
    void setAnimationLooping(bool looping);
    int animationFrameCount() const;
    int currentAnimationFrame() const;

    Q_INVOKABLE void playAnimation();
    Q_INVOKABLE void pauseAnimation();
    Q_INVOKABLE bool jumpToAnimationFrame(int frame);

    bool isMagnifierEnabled() const { return m_magnifierEnabled; }
    void setMagnifierEnabled(bool enabled);
    qreal magnifierZoom() const { return m_magnifierZoom; }
    void setMagnifierZoom(qreal zoom);
    int magnifierRadius() const { return m_magnifierRadius; }
    void setMagnifierRadius(int radius);
    bool isMagnifierActive() const { return m_magnifierActive; }

    /**
     * @brief Returns the image's device-independent size, or an empty size without an image.
     * zh_CN: 返回图片的设备无关尺寸；没有图片时返回空尺寸。
     */
    QSizeF imageSize() const { return m_imageSize; }

    /**
     * @brief Returns the factor that fits the whole image into the current viewport.
     * zh_CN: 返回在当前视口中完整显示图片所需的缩放因子。
     */
    qreal fitZoomFactor() const;

    qreal zoomFactor() const { return m_zoomFactor; }
    void setZoomFactor(qreal factor);

    qreal minZoomFactor() const { return m_minZoomFactor; }
    void setMinZoomFactor(qreal factor);

    qreal maxZoomFactor() const { return m_maxZoomFactor; }
    void setMaxZoomFactor(qreal factor);

    QPointF viewCenter() const { return m_viewCenter; }
    void setViewCenter(const QPointF& center);

    FitMode fitMode() const { return m_fitMode; }
    void setFitMode(FitMode mode);

    WheelAction wheelAction() const { return m_wheelAction; }
    void setWheelAction(WheelAction action);

    ControlsVisibility controlsVisibility() const { return m_controlsVisibility; }
    void setControlsVisibility(ControlsVisibility visibility);

    bool isZoomIndicatorEnabled() const { return m_zoomIndicatorEnabled; }
    void setZoomIndicatorEnabled(bool enabled);

    bool isFrameVisible() const { return m_frameVisible; }
    void setFrameVisible(bool visible);

    Qt::TransformationMode transformationMode() const { return m_transformationMode; }
    void setTransformationMode(Qt::TransformationMode mode);

    /**
     * @brief Zooms in to the next preset step around the viewport center.
     * zh_CN: 以视口中心为锚点放大到下一个预设档位。
     */
    Q_INVOKABLE void zoomIn(bool animated = false);
    /**
     * @brief Zooms out to the previous preset step around the viewport center.
     * zh_CN: 以视口中心为锚点缩小到上一个预设档位。
     */
    Q_INVOKABLE void zoomOut(bool animated = false);
    /**
     * @brief Zooms to a factor around the viewport center.
     * zh_CN: 以视口中心为锚点缩放到指定因子。
     */
    Q_INVOKABLE void zoomTo(qreal factor, bool animated = false);
    /**
     * @brief Zooms to a factor while keeping the image point under a viewport position fixed.
     * zh_CN: 缩放到指定因子，并保持视口位置下的图片点不动。
     */
    Q_INVOKABLE void zoomTo(qreal factor, const QPointF& viewportAnchor, bool animated = false);
    /**
     * @brief Shows the image at 100% around the viewport center.
     * zh_CN: 以视口中心为锚点按 100% 显示图片。
     */
    Q_INVOKABLE void zoomToActualSize(bool animated = false);
    /**
     * @brief Fits the whole image into the viewport and keeps fitting on resize.
     * zh_CN: 让整张图片适应视口，并在尺寸变化时保持适应。
     */
    Q_INVOKABLE void fitToView(bool animated = false);
    /**
     * @brief Returns to the initial view: large images fit, small images stay at 100%.
     * zh_CN: 回到初始视图：大图缩小适应，小图保持 100%。
     */
    Q_INVOKABLE void resetView(bool animated = false);
    /**
     * @brief Moves the visible region by viewport pixels; positive values reveal the right and bottom.
     * zh_CN: 按视口像素移动可见区域；正值显示更右侧和更下方的内容。
     */
    Q_INVOKABLE void panBy(qreal dx, qreal dy);

    /**
     * @brief Maps a viewport position to device-independent image coordinates.
     * zh_CN: 将视口坐标映射为设备无关的图片坐标。
     */
    QPointF mapToImage(const QPointF& viewportPoint) const;
    /**
     * @brief Maps device-independent image coordinates to a viewport position.
     * zh_CN: 将设备无关的图片坐标映射为视口坐标。
     */
    QPointF mapFromImage(const QPointF& imagePoint) const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void pixmapChanged();
    void zoomFactorChanged(qreal factor);
    void minZoomFactorChanged(qreal factor);
    void maxZoomFactorChanged(qreal factor);
    void viewCenterChanged(const QPointF& center);
    void fitModeChanged(fluent::scrolling::ImageViewer::FitMode mode);
    void wheelActionChanged(fluent::scrolling::ImageViewer::WheelAction action);
    void controlsVisibilityChanged(fluent::scrolling::ImageViewer::ControlsVisibility visibility);
    void zoomIndicatorEnabledChanged(bool enabled);
    void frameVisibleChanged(bool visible);
    void transformationModeChanged(Qt::TransformationMode mode);
    void magnifierEnabledChanged(bool enabled);
    void magnifierZoomChanged(qreal zoom);
    void magnifierRadiusChanged(int radius);
    void magnifierActiveChanged(bool active);
    void animationSourceChanged();
    void animationPlayingChanged(bool playing);
    void animationLoopingChanged(bool looping);
    void currentAnimationFrameChanged(int frame);

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void enterEvent(FluentEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void onThemeUpdated() override;

private:
    std::unique_ptr<::compatibility::detail::ScopedWidgetCursor> m_pointerCursor;
    enum class ChangeSource { Program, Input };

    struct ViewState {
        qreal zoom = 1.0;
        QPointF center;
    };

    bool hasImage() const;
    QPointF viewportCenter() const;
    QPointF imageCenter() const;
    qreal effectiveMinZoom() const;
    qreal effectiveMaxZoom() const;
    qreal clampedZoom(qreal factor) const;
    QPointF clampedCenter(qreal zoom, const QPointF& center) const;
    qreal fitTargetZoom(FitMode mode) const;
    bool canPanHorizontally() const;
    bool canPanVertically() const;
    qreal presetStep(bool zoomIn) const;

    void applyView(qreal zoom, const QPointF& center, FitMode mode, ChangeSource source);
    void setPixmapInternal(const QPixmap& pixmap, bool resetView, bool keepAnimation);
    bool installMovie(std::unique_ptr<QMovie> movie);
    void discardMovie();
    void syncMoviePlaybackState();
    void updateMagnifierAt(const QPointF& viewportPos);
    void deactivateMagnifier();
    QRect magnifierLensRect() const;
    void paintMagnifier(QPainter& painter);
    void zoomAround(qreal factor, const QPointF& viewportAnchor, bool animated, ChangeSource source);
    void fitWithMode(FitMode mode, bool animated, ChangeSource source);
    void stepZoom(bool zoomIn, bool animated, ChangeSource source);
    void toggleZoomAt(const QPointF& viewportPos);
    void panByInternal(const QPointF& delta, ChangeSource source);
    void animateTo(const ViewState& target, FitMode mode, const QPointF& anchor, bool anchored, ChangeSource source);
    void updateAnimationFrame(qreal progress);
    void stopViewAnimation();
    void finishViewAnimation();
    void reapplyConstraints();

    void updateCursorShape();
    void updateChrome();
    void layoutChrome();
    bool areControlsShown() const;
    void showZoomIndicator();
    QString percentText() const;

    bool handleNativeGesture(QEvent* event);
    bool handlePinchGesture(QEvent* event);
    bool shouldSuppressWheel() const;

    QPixmap m_pixmap;
    QSizeF m_imageSize;
    qreal m_zoomFactor = 1.0;
    qreal m_minZoomFactor = 0.1;
    qreal m_maxZoomFactor = 10.0;
    QPointF m_viewCenter;
    FitMode m_fitMode = FitMode::ScaleDown;
    WheelAction m_wheelAction = WheelAction::Zoom;
    ControlsVisibility m_controlsVisibility = ControlsVisibility::Auto;
    bool m_zoomIndicatorEnabled = true;
    bool m_frameVisible = true;
    Qt::TransformationMode m_transformationMode = Qt::SmoothTransformation;

    bool m_hovered = false;
    bool m_dragging = false;
    bool m_keyboardFocusVisible = false;
    QPointF m_lastDragPos;

    QVariantAnimation* m_viewAnimation = nullptr;
    ViewState m_animationFrom;
    ViewState m_animationTo;
    FitMode m_animationMode = FitMode::Manual;
    QPointF m_animationAnchor;
    QPointF m_animationImageAnchor;
    bool m_animationAnchored = false;
    ChangeSource m_animationSource = ChangeSource::Program;

    QElapsedTimer m_lastNativeZoomGestureTime;
    bool m_nativeZoomGestureActive = false;
    bool m_nativeZoomGestureHasZoomed = false;

    ImageViewerZoomBar* m_zoomBar = nullptr;
    ImageViewerZoomIndicator* m_zoomIndicator = nullptr;

    bool m_magnifierEnabled = false;
    bool m_magnifierActive = false;
    qreal m_magnifierZoom = 2.5;
    int m_magnifierRadius = 84;
    QPointF m_magnifierPos;

    QMovie* m_movie = nullptr;
    bool m_animationPlaying = false;
    bool m_animationLooping = true;

    std::unique_ptr<detail::ImageViewerPixmapCache> m_pixmapCache;
};

} // namespace fluent::scrolling

#endif // IMAGEVIEWER_H
