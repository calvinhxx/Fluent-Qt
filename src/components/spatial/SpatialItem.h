#ifndef FLUENTQT_COMPONENTS_SPATIAL_SPATIALITEM_H
#define FLUENTQT_COMPONENTS_SPATIAL_SPATIALITEM_H

#include "../../compatibility/LibraryExport.h"
#include <QObject>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QVector3D>
#include <memory>

class QWidget;
namespace fluent::spatial {
class SpatialView;

/**
 * @brief Controls the 3D position, rotation (degrees), and scale (0.05-8) of a widget in SpatialView, with +Z toward the viewer.
 * Removing or destroying the item handles its widget according to the chosen WidgetOwnership mode.
 * zh_CN: 控制 SpatialView 中单个子控件的 3D 位移、旋转（角度制）与缩放（0.05–8），Z 正方向朝向屏幕外。
 * 移除或销毁条目时会按创建时指定的销毁策略处理该控件。
 */
class FLUENT_QT_SPATIAL_EXPORT SpatialItem final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVector3D position READ position WRITE setPosition NOTIFY positionChanged)
    Q_PROPERTY(QVector3D rotation READ rotation WRITE setRotation NOTIFY rotationChanged)
    Q_PROPERTY(qreal scale READ scale WRITE setScale NOTIFY scaleChanged)
    Q_PROPERTY(QPointF pivot READ pivot WRITE setPivot NOTIFY pivotChanged)
    Q_PROPERTY(bool visible READ isVisible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(qreal surfaceIntensity READ surfaceIntensity WRITE setSurfaceIntensity NOTIFY surfaceIntensityChanged)
    Q_PROPERTY(qreal hoverLift READ hoverLift WRITE setHoverLift NOTIFY hoverLiftChanged)

public:
    ~SpatialItem() override;
    QWidget* widget() const;
    /** @brief Pivot offset from the view center in logical pixels (+Z toward viewer); default (0, 0, 0). zh_CN: 相对视图中心的位移（逻辑像素，+Z 朝向屏幕外），默认 (0, 0, 0)。 */
    QVector3D position() const;
    void setPosition(const QVector3D& position);
    /** @brief X/Y/Z rotation around the pivot in degrees; default (0, 0, 0). zh_CN: 绕轴心的 X/Y/Z 旋转角度（角度制），默认 (0, 0, 0)。 */
    QVector3D rotation() const;
    void setRotation(const QVector3D& rotation);
    /** @brief Uniform scale factor clamped to [0.05, 8]; default 1. zh_CN: 整体缩放倍数 [0.05, 8]，默认 1。 */
    qreal scale() const;
    void setScale(qreal scale);
    /** @brief Normalized transform origin in [0, 1]; default center (0.5, 0.5). zh_CN: 归一化变换中心 [0, 1]，默认中心 (0.5, 0.5)。 */
    QPointF pivot() const;
    void setPivot(const QPointF& pivot);
    /** @brief Item visibility in both 3D and 2D layouts; default true. Use this instead of hiding the widget directly. zh_CN: 条目在 3D 与 2D 布局中的可见性，默认 true；请通过此属性而非直接隐藏子控件来控制。 */
    bool isVisible() const;
    void setVisible(bool visible);

    /** @brief Shadow and rim highlight strength [0, 1] for cards in 3D mode; default 0. zh_CN: 3D 模式下卡片阴影与边缘高光强度 [0, 1]，默认 0。 */
    qreal surfaceIntensity() const;
    void setSurfaceIntensity(qreal intensity);
    /** @brief Upward hover offset in logical pixels [0, 16] in 3D mode; default 0. zh_CN: 3D 模式下鼠标悬停抬升高度（逻辑像素 [0, 16]），默认 0。 */
    qreal hoverLift() const;
    void setHoverLift(qreal pixels);

    /** @brief Projected corners in SpatialView coordinates, or empty if unavailable. zh_CN: 投影到 SpatialView 坐标系中的四个顶点，无法投影时返回空。 */
    QPolygonF projectedPolygon() const;

    /**
     * @brief Adds a label at a normalized widget point in [0, 1]². Higher priorities place first. Returns its index or -1.
     * zh_CN: 在控件 [0, 1]² 归一化坐标添加标注，优先放置高优先级标签。返回索引，失败返回 -1。
     */
    int addAnnotation(const QPointF& anchor, const QString& text, int priority = 0);
    /** @brief Removes all labels and clears the selection. zh_CN: 移除所有标注并清空选择。 */
    void clearAnnotations();
    /** @brief Number of labels, including collapsed ones. zh_CN: 标注总数，包含折叠项。 */
    int annotationCount() const;
    /**
     * @brief Label bounds in view coordinates, empty for collapsed, missing or unprojected labels.
     * zh_CN: 返回视图坐标系中的标签矩形，折叠、无效或未投影时为空。
     */
    QRectF annotationRect(int index) const;
    /**
     * @brief Projected pin in view coordinates, or (-1, -1) for a missing or unprojected pin.
     * zh_CN: 返回视图坐标系中的标注锚点，无效或未投影时返回 (-1, -1)。
     */
    QPointF annotationPosition(int index) const;
    /** @brief Selected label index or -1. zh_CN: 当前选中标注索引，无选择时为 -1。 */
    int currentAnnotation() const;
    /**
     * @brief Prioritizes a label across the view. Pass -1 to clear. Other invalid indices are ignored.
     * zh_CN: 优先展示选中的标注。传入 -1 清空选择，忽略其他无效索引。
     */
    void setCurrentAnnotation(int index);
    /**
     * @brief Intersects a forward view-space ray with this sheet. Returns widget-local pixels or (-1, -1) on a miss.
     * zh_CN: 求视图空间的正向射线与该平面的交点，返回控件局部逻辑像素，未命中时返回 (-1, -1)。
     */
    QPointF rayIntersection(const QVector3D& origin, const QVector3D& direction) const;

signals:
    void positionChanged(const QVector3D& position);
    void rotationChanged(const QVector3D& rotation);
    void scaleChanged(qreal scale);
    void pivotChanged(const QPointF& pivot);
    void visibleChanged(bool visible);
    void surfaceIntensityChanged(qreal intensity);
    void hoverLiftChanged(qreal pixels);
    /** @brief Emitted when labels are added or cleared. zh_CN: 添加或清空标注时发出。 */
    void annotationCountChanged(int count);
    /** @brief Emitted on a selection change, with -1 for no label. zh_CN: 选中标注改变时发出，无选择时传入 -1。 */
    void currentAnnotationChanged(int index);
    /** @brief Local hit from SpatialView::activateRay(). zh_CN: SpatialView::activateRay() 命中时的控件局部坐标。 */
    void rayActivated(const QPointF& position);

private:
    friend class SpatialView;
    explicit SpatialItem(SpatialView* view);
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace fluent::spatial
#endif // FLUENTQT_COMPONENTS_SPATIAL_SPATIALITEM_H
