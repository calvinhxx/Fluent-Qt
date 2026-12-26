#include "SpatialView.h"
#include "compatibility/PaintCompat.h"
#include "compatibility/private/spatial/GraphicsViewPaintCompat_p.h"
#include "compatibility/InputEventCompat.h"
#include "SpatialRuntime.h"
#include "SpatialAnnotationLayout_p.h"
#include "SpatialSurface_p.h"

#include <QApplication>
#include <QDynamicPropertyChangeEvent>
#include <QElapsedTimer>
#include <QGraphicsProxyWidget>
#include <QGraphicsEffect>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHideEvent>
#include <QKeyEvent>
#include <QMatrix4x4>
#include <QMouseEvent>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLPaintDevice>
#include <QOpenGLWidget>
#include <QPainter>
#include <QPointer>
#include <QRegion>
#include <QShowEvent>
#include <QStackedLayout>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/overlay/OverlayCoordinator.h"
#include "components/layout/Card.h"
#include "components/scrolling/ScrollView.h"

namespace fluent::spatial {
namespace {
constexpr char kThemeOverride[] = "fluentThemeOverride";
void refreshContentTheme(QWidget* widget)
{
    if (auto* element = dynamic_cast<FluentElement*>(widget))
        element->onThemeUpdated();
    for (auto* child : widget->findChildren<QWidget*>())
        if (auto* element = dynamic_cast<FluentElement*>(child))
            element->onThemeUpdated();
}
bool finite(const QVector3D& v)
{
    return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
}
bool finite(const QPointF& p)
{
    return std::isfinite(p.x()) && std::isfinite(p.y());
}
class SpatialViewport final : public QOpenGLWidget {
public:
    explicit SpatialViewport(QGraphicsView* view) : m_view(view) {}
    bool paintAtDeviceScale()
    {
        return ::compatibility::detail::paintLowDprOpenGLViewport(this, [this] { paintGL(); });
    }

protected:
    bool event(QEvent* event) override
    {
        observeExposureEvent(event->type());
        return QOpenGLWidget::event(event);
    }
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == this && event->type() == QEvent::Paint && m_fullExposurePaint) {
            m_fullExposurePaint = false;
            return QOpenGLWidget::event(event);
        }
        observeExposureEvent(event->type());
        return QOpenGLWidget::eventFilter(watched, event);
    }
    void paintGL() override
    {
        // Qt may invoke paintGL() directly (e.g. widget capture) bypassing QGraphicsView::paintEvent(),
        // and ancestor scrolling changes clipping without a local move/resize; repaint the full FBO here.
        QOpenGLPaintDevice target(size() * devicePixelRatioF());
        fluentSetRenderTargetDevicePixelRatio(target, devicePixelRatioF());
        QPainter painter(&target);
        fluentApplyRenderTargetScale(painter, devicePixelRatioF());
        painter.setRenderHints(m_view->renderHints());
        painter.fillRect(rect(), m_view->backgroundBrush());
        // Device already scales by DPR; pass the logical viewport rect to render().
        m_view->render(&painter, QRectF(rect()), m_view->viewport()->rect());
    }

private:
    void observeExposureEvent(QEvent::Type type)
    {
        if (type == QEvent::ParentChange)
            m_rebuildAncestors = true;
        if (type == QEvent::Hide)
            m_exposed = {};
        if (type != QEvent::Move && type != QEvent::Resize && type != QEvent::Show && type != QEvent::Hide
            && type != QEvent::ParentChange)
            return;
        if (m_exposurePending)
            return;
        m_exposurePending = true;
        QTimer::singleShot(0, this, [this] {
            m_exposurePending = false;
            if (m_rebuildAncestors) {
                for (const auto& ancestor : m_ancestors)
                    if (ancestor)
                        ancestor->removeEventFilter(this);
                m_ancestors.clear();
                for (auto* ancestor = parentWidget(); ancestor; ancestor = ancestor->parentWidget()) {
                    m_ancestors.append(ancestor);
                    ancestor->installEventFilter(this);
                }
                m_rebuildAncestors = false;
            }
            QRect exposed = isVisible() ? rect() : QRect();
            for (const auto& ancestor : m_ancestors)
                if (ancestor)
                    exposed &= QRect(mapFrom(ancestor, QPoint()), ancestor->size());
            // Repaint when ancestor scrolling exposes previously clipped regions of the GL texture.
            const bool revealed = !QRegion(exposed).subtracted(m_exposed).isEmpty();
            m_exposed = exposed;
            if (revealed) {
                m_fullExposurePaint = true;
                update();
            }
        });
    }
    QGraphicsView* m_view;
    QList<QPointer<QWidget>> m_ancestors;
    QRect m_exposed;
    bool m_rebuildAncestors = true;
    bool m_exposurePending = false;
    bool m_fullExposurePaint = false;
};
// Controller rays bypass Qt's event dispatch. Respect the same menu and modal
// boundaries while leaving pure geometric intersection queries available.
// zh_CN: 射线不经过 Qt 事件分发，也应遵守菜单和模态输入边界。几何查询不受影响。
bool inputBlocked(QWidget* receiver)
{
    auto* host = receiver->window();
    if (auto* popup = QApplication::activePopupWidget(); popup && host != popup)
        return true;
    if (auto* modal = QApplication::activeModalWidget(); modal && modal != host && !modal->isAncestorOf(host)) {
        if (modal->windowModality() == Qt::ApplicationModal
            || (host->windowHandle() && modal->windowHandle()
                && host->windowHandle()->isAncestorOf(modal->windowHandle(), QWindow::IncludeTransients)))
            return true;
    }
    return overlay::OverlayCoordinator::blockingModal(host, receiver) != nullptr;
}

class SpatialCanvas final : public QGraphicsView {
public:
    explicit SpatialCanvas(QWidget* parent) : QGraphicsView(parent)
    {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setMouseTracking(true);
        setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    }
    std::function<void(QPointF)> pointer;
    std::function<void()> resized, nativeRequested;
    std::function<void()> prepareLabelHit;
    std::function<void(QPainter&)> paintLabels;
    QVector<detail::ProjectedAnnotation> labels;
    QPointer<SpatialItem> pressedItem;
    int pressedLabel = -1;
    QPointer<SpatialItem> lastPinItem;
    int lastPin = -1;

    void cancelLabelPress()
    {
        pressedItem.clear();
        pressedLabel = -1;
    }

    const detail::ProjectedAnnotation* labelAt(const QPointF& point)
    {
        if (prepareLabelHit)
            prepareLabelHit();
        const detail::ProjectedAnnotation* nearest = nullptr;
        const detail::ProjectedAnnotation* previous = nullptr;
        qreal distance = 10;
        for (const auto& label : std::as_const(labels)) {
            if (!label.item || !label.item->widget())
                continue;
            if (!label.box.isEmpty() && label.box.contains(point))
                return &label;
            if (label.item == lastPinItem && label.index == lastPin)
                previous = &label;
            const auto delta = QLineF(label.point, point).length();
            if (delta < distance) {
                nearest = &label;
                distance = delta;
            }
        }
        if (!nearest || !nearest->item->widget()->isEnabled() || !previous
            || previous->point.toPoint() != nearest->point.toPoint())
            return nearest;

        // A selection reshuffles the paint order. Cycle coincident pins in stable
        // authoring order instead, including labels collapsed by collision checks.
        const detail::ProjectedAnnotation* first = nullptr;
        const detail::ProjectedAnnotation* next = nullptr;
        for (const auto& label : std::as_const(labels)) {
            if (!label.item || !label.item->widget() || !label.item->widget()->isEnabled()
                || label.point.toPoint() != previous->point.toPoint())
                continue;
            if (!first || label.order < first->order)
                first = &label;
            if (label.order > previous->order && (!next || label.order < next->order))
                next = &label;
        }
        return next ? next : (first ? first : nearest);
    }

    bool beginLabelPress(QMouseEvent* event)
    {
        if (event->button() != Qt::LeftButton)
            return false;
        cancelLabelPress();
        if (inputBlocked(this)) {
            event->accept();
            return true;
        }
        const auto* label = labelAt(fluentMousePos(event));
        if (!label)
            return false;
        // A disabled label consumes the gesture too, without becoming an activation target.
        if (label->item->widget()->isEnabled())
            pressedItem = label->item;
        pressedLabel = label->index;
        event->accept();
        return true;
    }

protected:
    bool viewportEvent(QEvent* event) override
    {
        if (event->type() == QEvent::UngrabMouse || event->type() == QEvent::WindowDeactivate)
            cancelLabelPress();
        return QGraphicsView::viewportEvent(event);
    }
    void drawForeground(QPainter* painter, const QRectF& rect) override
    {
        QGraphicsView::drawForeground(painter, rect);
        if (paintLabels)
            paintLabels(*painter);
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        if (!beginLabelPress(event))
            QGraphicsView::mousePressEvent(event);
    }
    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        if (!beginLabelPress(event))
            QGraphicsView::mouseDoubleClickEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && pressedLabel >= 0) {
            event->accept();
            const auto* label = inputBlocked(this) ? nullptr : labelAt(fluentMousePos(event));
            const bool activate = label && label->item == pressedItem && label->index == pressedLabel
                && label->item->widget()->isEnabled();
            cancelLabelPress();
            if (activate) {
                lastPinItem = label->item;
                lastPin = label->index;
                label->item->setCurrentAnnotation(label->index);
            }
            return;
        }
        QGraphicsView::mouseReleaseEvent(event);
    }
    void paintEvent(QPaintEvent* event) override
    {
        auto* gl = dynamic_cast<SpatialViewport*>(viewport());
        if (gl && gl->paintAtDeviceScale())
            return;
        QGraphicsView::paintEvent(event);
    }

    void resizeEvent(QResizeEvent* e) override
    {
        QGraphicsView::resizeEvent(e);
        if (resized)
            resized();
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (e->buttons() == Qt::NoButton && pointer)
            pointer({2.0 * fluentMousePos(e).x() / std::max(1, viewport()->width()) - 1,
                2.0 * fluentMousePos(e).y() / std::max(1, viewport()->height()) - 1});
        QGraphicsView::mouseMoveEvent(e);
    }
    void leaveEvent(QEvent* e) override
    {
        if (pointer)
            pointer({});
        QGraphicsView::leaveEvent(e);
    }
    bool event(QEvent* e) override
    {
        if (e->type() == QEvent::KeyPress && nativeRequested) {
            const int key = static_cast<QKeyEvent*>(e)->key();
            if (key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Escape) {
                nativeRequested();
                return true;
            }
        }
        return QGraphicsView::event(e);
    }
};
bool supported(QWidget* widget)
{
    if (widget->testAttribute(Qt::WA_NativeWindow) || widget->testAttribute(Qt::WA_PaintOnScreen)
        || qobject_cast<QOpenGLWidget*>(widget))
        return false;
    for (auto* child : widget->findChildren<QWidget*>())
        if (child->testAttribute(Qt::WA_NativeWindow) || child->testAttribute(Qt::WA_PaintOnScreen)
            || qobject_cast<QOpenGLWidget*>(child))
            return false;
    return true;
}
} // namespace

struct SpatialItem::Private {
    SpatialView* owner = nullptr;
    QPointer<QWidget> widget, originalParent;
    QPointer<SpatialSurfaceProxy> proxy;
    QMetaObject::Connection destroyedConnection;
    WidgetOwnership ownership = WidgetOwnership::Borrowed;
    QVector3D position, rotation;
    QPointF pivot{.5, .5};
    qreal scale = 1;
    qreal surfaceIntensity = 0, hoverLift = 0;
    bool visible = true, inheritsHostTheme = true;
    QVector<detail::Annotation> labels;
    int current = -1;
    QMatrix4x4 sheet;

    // Invert the presented sheet, including the hover offset and pointer tilt.
    // All sheets share the same ray parameter, even at different scales.
    double intersect(const QVector3D& origin, const QVector3D& direction, QPointF& hit) const
    {
        if (!owner || !owner->isVisible() || !owner->isSpatialEnabled() || !widget || !proxy || !proxy->isVisible()
            || !finite(origin) || !finite(direction))
            return -1;
        bool invertible = false;
        const auto inverse = sheet.inverted(&invertible);
        const auto start = inverse.map(origin);
        const auto delta = inverse.mapVector(direction);
        if (!invertible || !finite(start) || !finite(delta) || delta.z() == 0)
            return -1;
        const double t = -double(start.z()) / delta.z();
        if (t <= 0 || !std::isfinite(t))
            return -1;
        const QPointF local(start.x() + t * delta.x(), start.y() + t * delta.y());
        if (!finite(local) || local.x() < 0 || local.x() >= widget->width() || local.y() < 0
            || local.y() >= widget->height() || !proxy->scene()
            || !proxy->scene()->sceneRect().contains(proxy->mapToScene(local)))
            return -1;
        hit = local;
        return t;
    }
};

struct SpatialView::Private {
    SpatialView* q;
    SpatialCanvas* canvas = nullptr;
    QGraphicsScene* scene = nullptr;
    scrolling::ScrollView* flat = nullptr;
    layout::Card* flatContent = nullptr;
    QVBoxLayout* flatLayout = nullptr;
    QStackedLayout* stack = nullptr;
    QList<SpatialItem*> items;
    QTimer* motion = nullptr;
    QTimer* modeChange = nullptr;
    QElapsedTimer clock;
    QPointF pointer, target, tilt{10, 16};
    qreal camera = 1000, zoom = 1;
    int response = 140, frameRate = 60;
    bool spatial = true, requestedSpatial = true, tracking = true, cache = true;
    bool destroying = false, projecting = false, geometryQueued = false, updatingTheme = false;
    bool countNotificationQueued = false;
    bool backendQueued = false, checkQueued = false, preflightChecked = false;
    RenderMode mode = RenderMode::Auto;
    Backend backend = Backend::Raster;
    QString renderer, reason, gpuFailure;
    QPointer<QOpenGLContext> checkedContext;
    QList<QPointer<QWidget>> ancestors;
    QList<QMetaObject::Connection> ancestorDestructionConnections;
    QList<const QObject*> destroyingAncestors;
    bool ancestorDestroying = false;
    bool ancestorsDirty = true, environmentRaster = true;
    bool labelsDirty = false;

    void invalidateAnnotations()
    {
        if (!labelsDirty && !destroying && !ancestorDestroying) {
            labelsDirty = true;
            canvas->viewport()->update();
        }
    }

    void ensureAnnotations(bool flushGeometry = true)
    {
        if (flushGeometry)
            flushPendingGeometry();
        if (labelsDirty && !projecting && !destroying && !ancestorDestroying) {
            labelsDirty = false;
            q->layoutAnnotations();
        }
    }

    void flushPendingGeometry()
    {
        if (!geometryQueued || projecting)
            return;
        geometryQueued = false;
        q->updateProjection();
    }

    void inspectEnvironment(QEvent::Type type)
    {
        if (destroying || ancestorDestroying)
            return;
        if (type == QEvent::ParentChange)
            ancestorsDirty = true;
        if (type != QEvent::Show && type != QEvent::Hide && type != QEvent::Move && type != QEvent::Resize
            && type != QEvent::ParentChange && type != QEvent::UpdateRequest && type != QEvent::LayoutRequest)
            return;
        if (ancestorsDirty) {
            for (const auto& connection : ancestorDestructionConnections)
                QObject::disconnect(connection);
            ancestorDestructionConnections.clear();
            for (const auto& ancestor : ancestors)
                if (ancestor)
                    ancestor->removeEventFilter(q);
            ancestors.clear();
            for (auto* ancestor = q->parentWidget(); ancestor; ancestor = ancestor->parentWidget()) {
                ancestors.append(ancestor);
                ancestor->installEventFilter(q);
                ancestorDestructionConnections.append(
                    QObject::connect(ancestor, &QObject::destroyed, q, [this](QObject* object) {
                        // Ancestor teardown has already broken the widget focus chain; never reparent cards back into it.
                        ancestorDestroying = true;
                        destroyingAncestors.append(object);
                        motion->stop();
                        modeChange->stop();
                    }));
            }
            ancestorsDirty = false;
        }
        QRect exposed = q->isVisible() ? q->rect() : QRect();
        bool composed = false;
        for (const auto& ancestor : ancestors) {
            if (!ancestor)
                continue;
            exposed &= QRect(q->mapFrom(ancestor, QPoint()), ancestor->size());
            composed |= ancestor->graphicsEffect() && ancestor->graphicsEffect()->isEnabled();
        }
        const bool raster = exposed.isEmpty() || composed;
        if (environmentRaster != raster) {
            environmentRaster = raster;
            queueBackend();
        }
    }

    bool parentIsTearingDown(const QObject* parent) const
    {
        for (auto* ancestor = parent; ancestor; ancestor = ancestor->parent())
            if (destroyingAncestors.contains(ancestor))
                return true;
        return false;
    }

    void syncContentTheme(SpatialItem* item)
    {
        auto* widget = item->widget();
        if (!widget)
            return;
        // Propagate host theme to proxy roots (which lack a QWidget parent) unless explicitly overridden.
        if (item->d->inheritsHostTheme) {
            updatingTheme = true;
            widget->setProperty(kThemeOverride, int(q->effectiveTheme()));
            updatingTheme = false;
        }
        refreshContentTheme(widget);
    }

    bool allowsSpatial() const
    {
        return q->effectiveTheme() != FluentElement::HighContrast
            && MotionPolicy::instance().shouldAnimate(true, MotionPolicy::Kind::Continuous);
    }
    void settle()
    {
        motion->stop();
        pointer = target = {};
        for (auto* item : items)
            if (item->d->proxy)
                item->d->proxy->resetInteraction();
        q->updateProjection();
    }
    void pointAt(QPointF point)
    {
        if (!spatial || !tracking || !allowsSpatial() || !q->isVisible() || !q->window()->isActiveWindow()
            || scene->mouseGrabberItem())
            return;
        target = {std::clamp(point.x(), -1.0, 1.0), std::clamp(point.y(), -1.0, 1.0)};
        if (!response) {
            pointer = target;
            motion->stop();
            q->updateProjection();
        } else if (!motion->isActive() && (target - pointer).manhattanLength() > .001) {
            clock.start();
            motion->start();
        }
    }
    void advance()
    {
        if (!spatial || !tracking || !q->isVisible() || !q->window()->isActiveWindow() || !allowsSpatial()) {
            settle();
            return;
        }
        if (scene->mouseGrabberItem() || canvas->pressedItem) {
            motion->stop();
            target = pointer;
            return;
        }
        const qreal dt = std::clamp<qreal>(clock.restart(), 1, 100);
        const QPointF delta = target - pointer;
        if (!response || delta.manhattanLength() < .001) {
            pointer = target;
            motion->stop();
        } else
            pointer += delta * (1 - std::exp(-dt / response));
        q->updateProjection();
    }
    void embed(SpatialItem* item)
    {
        auto* widget = item->d->widget.data();
        if (!widget)
            return;
        flatLayout->removeWidget(widget);
        widget->setParent(nullptr);
        item->d->proxy = new SpatialSurfaceProxy;
        scene->addItem(item->d->proxy);
        item->d->proxy->embedWidget(widget);
        item->d->proxy->moved = [this] { q->updateProjection(); };
        item->d->proxy->setPos(0, 0);
        item->d->proxy->setCacheMode(cache ? QGraphicsItem::ItemCoordinateCache : QGraphicsItem::NoCache);
        widget->setVisible(item->d->visible);
        syncContentTheme(item);
    }
    void unembed(SpatialItem* item)
    {
        if (!item->d->proxy)
            return;
        // Remove proxy from scene before detaching its widget to avoid Qt 6 accessing stale mouse state.
        scene->removeItem(item->d->proxy);
        item->d->proxy->setWidget(nullptr);
        delete item->d->proxy.data();
        item->d->proxy = nullptr;
    }
    void status(Backend active, const QString& why = {}, const QString& name = {})
    {
        if (active == backend && why == reason && name == renderer)
            return;
        backend = active;
        reason = why;
        renderer = name;
        emit q->rendererChanged();
    }
    void useRaster(const QString& why = {})
    {
        if (qobject_cast<QOpenGLWidget*>(canvas->viewport())) {
            auto* viewport = new QWidget;
            canvas->setViewport(viewport);
            viewport->setMouseTracking(true);
            q->updateProjection();
        }
        status(Backend::Raster, why);
    }
    void checkBackend()
    {
        if (destroying || ancestorDestroying)
            return;
        auto* gl = qobject_cast<QOpenGLWidget*>(canvas->viewport());
        auto* window = q->window()->windowHandle();
        if (!gl || !canvas->isVisible() || !window || !window->isExposed())
            return;
        if (!gl->isValid()) {
            gpuFailure = q->tr("OpenGL initialization failed.");
            useRaster(gpuFailure);
            return;
        }
        if (backend == Backend::OpenGL && checkedContext == gl->context())
            return;
        gl->makeCurrent();
        QString name;
        if (QOpenGLContext::currentContext() == gl->context()) {
            const auto* value = gl->context()->functions()->glGetString(GL_RENDERER);
            if (value)
                name = QString::fromLatin1(reinterpret_cast<const char*>(value));
        }
        gl->doneCurrent();
        if (!SpatialRuntime::isHardwareRenderer(name)) {
            gpuFailure = q->tr("A hardware OpenGL renderer is unavailable.");
            useRaster(gpuFailure);
            return;
        }
        checkedContext = gl->context();
        status(Backend::OpenGL, {}, name);
    }
    void queueCheck()
    {
        if (checkQueued)
            return;
        checkQueued = true;
        QTimer::singleShot(0, q, [this] {
            checkQueued = false;
            checkBackend();
        });
    }
    void queueBackend(int delay = 0)
    {
        if (backendQueued)
            return;
        backendQueued = true;
        QTimer::singleShot(delay, q, [this] {
            backendQueued = false;
            applyBackend();
        });
    }
    void applyBackend()
    {
        if (destroying || ancestorDestroying)
            return;
        if (scene->mouseGrabberItem() && q->isVisible()) {
            queueBackend(16);
            return;
        }
        inspectEnvironment(QEvent::LayoutRequest);
        if (!spatial || environmentRaster || mode == RenderMode::Raster
            || (mode == RenderMode::Auto
                && qEnvironmentVariable("FLUENT_QT_SPATIAL_RENDERER")
                        .compare(QStringLiteral("raster"), Qt::CaseInsensitive)
                    == 0)) {
            useRaster();
            return;
        }
        if (!SpatialRuntime::supportsOpenGLDisplay()) {
            useRaster(q->tr("This Qt platform uses software drawing."));
            return;
        }
        // Defer adding QOpenGLWidget while hidden so creating its surface doesn't disturb an active window.
        if (!q->isVisible())
            return;
        if (!gpuFailure.isEmpty()) {
            useRaster(gpuFailure);
            return;
        }
        if (!qobject_cast<QOpenGLWidget*>(canvas->viewport())) {
            // Run preflight probe before inserting QOpenGLWidget alters the host backing store; reuse across temporary raster fallbacks.
            if (!preflightChecked) {
                gpuFailure = SpatialRuntime::preflightFailure();
                preflightChecked = true;
                if (!gpuFailure.isEmpty()) {
                    useRaster(gpuFailure);
                    return;
                }
            }
            const bool focused = canvas->hasFocus() || canvas->viewport()->hasFocus();
            auto* gl = new SpatialViewport(canvas);
            gl->setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
            QObject::connect(gl, &QOpenGLWidget::frameSwapped, q, [this] { queueCheck(); });
            canvas->setViewport(gl);
            // Process the one-shot full-exposure flag before QGraphicsView's viewport filter.
            gl->installEventFilter(gl);
            gl->setMouseTracking(true);
            if (focused)
                canvas->setFocus(Qt::OtherFocusReason);
            status(Backend::Raster);
            q->updateProjection();
        }
        queueCheck();
    }
};

SpatialItem::SpatialItem(SpatialView* view) : QObject(view), d(new Private)
{
    d->owner = view;
}
SpatialItem::~SpatialItem()
{
    if (d->owner)
        d->owner->detachItem(this, true);
}
QWidget* SpatialItem::widget() const
{
    return d->widget;
}
QVector3D SpatialItem::position() const
{
    return d->position;
}
void SpatialItem::setPosition(const QVector3D& value)
{
    if (!finite(value) || value == d->position)
        return;
    d->position = value;
    if (d->owner)
        d->owner->updateProjection();
    emit positionChanged(value);
}
QVector3D SpatialItem::rotation() const
{
    return d->rotation;
}
void SpatialItem::setRotation(const QVector3D& value)
{
    if (!finite(value))
        return;
    const QVector3D angle(std::remainder(value.x(), 360.f), std::remainder(value.y(), 360.f),
        std::remainder(value.z(), 360.f));
    if (angle == d->rotation)
        return;
    d->rotation = angle;
    if (d->owner)
        d->owner->updateProjection();
    emit rotationChanged(angle);
}
qreal SpatialItem::scale() const
{
    return d->scale;
}
void SpatialItem::setScale(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, .05, 8);
    if (value == d->scale)
        return;
    d->scale = value;
    if (d->owner)
        d->owner->updateProjection();
    emit scaleChanged(value);
}
qreal SpatialItem::surfaceIntensity() const
{
    return d->surfaceIntensity;
}
void SpatialItem::setSurfaceIntensity(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0, 1);
    if (value == d->surfaceIntensity)
        return;
    d->surfaceIntensity = value;
    if (d->owner)
        d->owner->updateProjection();
    emit surfaceIntensityChanged(value);
}
qreal SpatialItem::hoverLift() const
{
    return d->hoverLift;
}
void SpatialItem::setHoverLift(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 0, 16);
    if (value == d->hoverLift)
        return;
    d->hoverLift = value;
    if (d->owner)
        d->owner->updateProjection();
    emit hoverLiftChanged(value);
}
QPointF SpatialItem::pivot() const
{
    return d->pivot;
}
void SpatialItem::setPivot(const QPointF& value)
{
    if (!finite(value))
        return;
    const QPointF point(std::clamp(value.x(), 0.0, 1.0), std::clamp(value.y(), 0.0, 1.0));
    if (point == d->pivot)
        return;
    d->pivot = point;
    if (d->owner)
        d->owner->updateProjection();
    emit pivotChanged(point);
}
QPolygonF SpatialItem::projectedPolygon() const
{
    if (!d->owner || !d->widget || !d->visible)
        return {};
    auto* owner = d->owner;
    if (!owner->isSpatialEnabled()) {
        return QPolygonF(QRectF(d->widget->mapTo(owner, QPoint()), d->widget->size()));
    }
    owner->d->flushPendingGeometry();
    if (!d->proxy || !d->proxy->isVisible())
        return {};
    const auto scenePolygon = d->proxy->mapToScene(d->proxy->boundingRect());
    QPolygonF result(owner->d->canvas->mapFromScene(scenePolygon));
    result.translate(owner->d->canvas->viewport()->mapTo(owner, QPoint()));
    return result;
}
int SpatialItem::addAnnotation(const QPointF& anchor, const QString& text, int priority)
{
    if (!d->owner || !finite(anchor) || !QRectF(0, 0, 1, 1).contains(anchor) || text.trimmed().isEmpty())
        return -1;
    const int index = annotationCount();
    d->labels.append(detail::Annotation{anchor, text.simplified(), priority, 0, {-1, -1}, {}});
    d->owner->d->invalidateAnnotations();
    emit annotationCountChanged(index + 1);
    return index;
}
void SpatialItem::clearAnnotations()
{
    if (d->labels.isEmpty())
        return;
    d->labels.clear();
    const bool selected = d->current >= 0;
    d->current = -1;
    if (d->owner) {
        auto* canvas = d->owner->d->canvas;
        if (canvas->pressedItem == this)
            canvas->cancelLabelPress();
        if (canvas->lastPinItem == this)
            canvas->lastPinItem.clear();
        d->owner->d->invalidateAnnotations();
    }
    const QPointer<SpatialItem> guard(this);
    emit annotationCountChanged(0);
    if (guard && selected && d->current == -1)
        emit currentAnnotationChanged(-1);
}
int SpatialItem::annotationCount() const
{
    return d->labels.size();
}
QRectF SpatialItem::annotationRect(int index) const
{
    if (!d->owner || !d->owner->isVisible() || index < 0 || index >= annotationCount())
        return {};
    d->owner->d->ensureAnnotations();
    if (d->labels.at(index).box.isEmpty())
        return {};
    return d->labels.at(index).box.translated(d->owner->d->canvas->viewport()->mapTo(d->owner, QPoint()));
}
QPointF SpatialItem::annotationPosition(int index) const
{
    if (!d->owner || !d->owner->isVisible() || index < 0 || index >= annotationCount())
        return {-1, -1};
    d->owner->d->ensureAnnotations();
    if (d->labels.at(index).point.x() < 0)
        return {-1, -1};
    return d->labels.at(index).point + d->owner->d->canvas->viewport()->mapTo(d->owner, QPoint());
}
int SpatialItem::currentAnnotation() const
{
    return d->current;
}
void SpatialItem::setCurrentAnnotation(int index)
{
    if (index < -1 || index >= annotationCount() || d->current == index)
        return;
    d->current = index;
    if (d->owner)
        d->owner->d->invalidateAnnotations();
    emit currentAnnotationChanged(index);
}
QPointF SpatialItem::rayIntersection(const QVector3D& origin, const QVector3D& direction) const
{
    if (d->owner)
        d->owner->d->flushPendingGeometry();
    QPointF hit(-1, -1);
    d->intersect(origin, direction, hit);
    return hit;
}
bool SpatialItem::isVisible() const
{
    return d->visible;
}
void SpatialItem::setVisible(bool visible)
{
    if (visible == d->visible)
        return;
    d->visible = visible;
    if (d->owner) {
        if (d->owner->isSpatialEnabled())
            d->owner->updateProjection();
        else if (d->widget)
            d->widget->setVisible(visible);
    }
    emit visibleChanged(visible);
}

SpatialView::SpatialView(QWidget* parent) : QWidget(parent), d(new Private)
{
    d->q = this;
    d->spatial = d->requestedSpatial = d->allowsSpatial();
    d->stack = new QStackedLayout(this);
    d->stack->setContentsMargins(0, 0, 0, 0);
    d->canvas = new SpatialCanvas(this);
    d->canvas->setObjectName(QStringLiteral("spatialCanvas"));
    d->scene = new QGraphicsScene(d->canvas);
    d->canvas->setScene(d->scene);
    d->flat = new scrolling::ScrollView(this);
    d->flat->setFrameShape(QFrame::NoFrame);
    d->flatContent = new layout::Card;
    d->flatContent->setAppearance(layout::Card::Canvas);
    d->flatContent->setBorderVisible(false);
    d->flatLayout = new QVBoxLayout(d->flatContent);
    d->flatLayout->setContentsMargins(24, 24, 24, 24);
    d->flatLayout->setSpacing(20);
    d->flatLayout->addStretch();
    d->flat->setWidgetResizable(true);
    d->flat->setWidget(d->flatContent);
    d->stack->addWidget(d->canvas);
    d->stack->addWidget(d->flat);
    d->stack->setCurrentWidget(d->spatial ? static_cast<QWidget*>(d->canvas) : d->flat);
    setFocusPolicy(Qt::StrongFocus);
    setFocusProxy(d->spatial ? static_cast<QWidget*>(d->canvas) : d->flat);
    d->motion = new QTimer(this);
    d->motion->setObjectName(QStringLiteral("spatialMotionTimer"));
    d->motion->setTimerType(Qt::PreciseTimer);
    d->motion->setInterval(17);
    connect(d->motion, &QTimer::timeout, this, [this] { d->advance(); });
    d->modeChange = new QTimer(this);
    d->modeChange->setObjectName(QStringLiteral("spatialModeChangeTimer"));
    d->modeChange->setSingleShot(true);
    connect(d->modeChange, &QTimer::timeout, this, [this] { setSpatialEnabled(d->requestedSpatial); });
    d->canvas->pointer = [this](QPointF p) { d->pointAt(p); };
    d->canvas->prepareLabelHit = [this] { d->ensureAnnotations(); };
    d->canvas->paintLabels = [this](QPainter& painter) {
        // Paint against the projection already drawn by the scene. A queued
        // sheet resize will invalidate this snapshot again before its next frame.
        d->ensureAnnotations(false);
        if (d->canvas->labels.isEmpty())
            return;
        painter.save();
        painter.translate(d->canvas->mapToScene(QPoint()));
        painter.setFont(themeFont(Typography::FontRole::Caption).toQFont());
        detail::drawAnnotations(painter, d->canvas->labels, themeColorsRef());
        painter.restore();
    };
    d->canvas->resized = [this] {
        updateProjection();
        d->queueCheck();
    };
    d->canvas->nativeRequested = [this] {
        setSpatialEnabled(false);
        for (auto* item : d->items) {
            if (!item->widget())
                continue;
            auto children = item->widget()->findChildren<QWidget*>();
            children.prepend(item->widget());
            for (auto* child : children)
                if (child->isEnabled() && child->focusPolicy() != Qt::NoFocus && child->isVisible()) {
                    child->setFocus(Qt::TabFocusReason);
                    return;
                }
        }
    };
    connect(&MotionPolicy::instance(), &MotionPolicy::modeChanged, this, [this] {
        if (!d->allowsSpatial())
            setSpatialEnabled(false);
    });
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this] { d->settle(); });
    onThemeUpdated();
    d->applyBackend();
    d->inspectEnvironment(QEvent::ParentChange);
}
SpatialView::~SpatialView()
{
    d->destroying = true;
    for (const auto& connection : d->ancestorDestructionConnections)
        disconnect(connection);
    d->motion->stop();
    d->modeChange->stop();
    d->canvas->pointer = {};
    d->canvas->resized = {};
    d->canvas->nativeRequested = {};
    d->canvas->prepareLabelHit = {};
    d->canvas->paintLabels = {};
    while (!d->items.isEmpty())
        delete d->items.last();
}
bool SpatialView::isHostTearingDown() const
{
    return d->destroying || d->ancestorDestroying;
}
SpatialItem* SpatialView::addWidget(QWidget* widget, WidgetOwnership ownership)
{
    if (!widget)
        return nullptr;
    for (auto* item : d->items)
        if (item->widget() == widget)
            return item;
    if (widget == this || widget->isAncestorOf(this) || isAncestorOf(widget))
        return nullptr;
    if (widget->graphicsProxyWidget() || !supported(widget)
        || (ownership != WidgetOwnership::Borrowed && ownership != WidgetOwnership::Reparented
            && ownership != WidgetOwnership::Owned))
        return nullptr;
    auto* item = new SpatialItem(this);
    item->d->widget = widget;
    item->d->originalParent = widget->parentWidget();
    item->d->ownership = ownership;
    item->d->inheritsHostTheme = !widget->property(kThemeOverride).isValid();
    if (!widget->testAttribute(Qt::WA_Resized) && widget->sizeHint().isValid())
        widget->resize(widget->sizeHint());
    d->items.append(item);
    widget->installEventFilter(this);
    item->d->destroyedConnection = connect(widget, &QObject::destroyed, this, [this, item](QObject* object) {
        if (!d->destroying && d->items.removeOne(item)) {
            disconnect(item->d->destroyedConnection);
            object->removeEventFilter(this);
            item->d->owner = nullptr;
            item->d->widget.clear();
            if (!item->d->labels.isEmpty())
                d->invalidateAnnotations();
            // Focus chain is broken during widget destruction; let Qt unbind before emitting itemCountChanged().
            if (auto* proxy = item->d->proxy.data())
                proxy->moved = {};
            item->deleteLater();
            if (!d->countNotificationQueued) {
                d->countNotificationQueued = true;
                QTimer::singleShot(0, this, [this] {
                    if (!d->countNotificationQueued)
                        return;
                    d->countNotificationQueued = false;
                    emit itemCountChanged(itemCount());
                });
            }
        }
    });
    if (d->spatial)
        d->embed(item);
    else {
        d->flatLayout->insertWidget(d->flatLayout->count() - 1, widget, 0, Qt::AlignHCenter);
        widget->show();
        d->syncContentTheme(item);
    }
    updateProjection();
    QPointer<SpatialItem> itemGuard(item);
    d->countNotificationQueued = false;
    emit itemCountChanged(itemCount());
    return itemGuard.data();
}
QWidget* SpatialView::detachItem(SpatialItem* item, bool applyOwnership)
{
    if (!item || item->d->owner != this || !d->items.removeOne(item))
        return nullptr;
    auto* widget = item->d->widget.data();
    item->d->owner = nullptr;
    // Unparent item early so an itemCountChanged() handler that deletes the view won't double-delete it.
    item->setParent(nullptr);
    if (widget) {
        widget->removeEventFilter(this);
        disconnect(item->d->destroyedConnection);
    }
    d->unembed(item);
    if (!d->destroying && !item->d->labels.isEmpty())
        d->invalidateAnnotations();
    if (widget) {
        d->flatLayout->removeWidget(widget);
        widget->hide();
        widget->setParent(nullptr);
        if (applyOwnership && item->d->ownership == WidgetOwnership::Owned) {
            delete widget;
            widget = nullptr;
        } else if (applyOwnership && item->d->ownership == WidgetOwnership::Reparented) {
            if (d->parentIsTearingDown(item->d->originalParent)) {
                // Original parent is also tearing down; delete directly instead of attaching to a broken focus chain.
                delete widget;
                widget = nullptr;
            } else {
                widget->setParent(item->d->originalParent);
            }
        }
        if (widget) {
            if (item->d->inheritsHostTheme)
                widget->setProperty(kThemeOverride, QVariant());
            refreshContentTheme(widget);
        }
    }
    if (!d->destroying) {
        d->countNotificationQueued = false;
        emit itemCountChanged(itemCount());
    }
    return widget;
}
QWidget* SpatialView::takeWidget(SpatialItem* item)
{
    if (!item || item->d->owner != this)
        return nullptr;
    QPointer<SpatialItem> itemGuard(item);
    QPointer<QWidget> widget(item->widget());
    detachItem(item, false);
    delete itemGuard.data();
    return widget.data();
}
void SpatialView::releaseItem(SpatialItem* item)
{
    if (item && item->d->owner == this)
        delete item;
}
QList<SpatialItem*> SpatialView::items() const
{
    return d->items;
}
int SpatialView::itemCount() const
{
    return d->items.size();
}
bool SpatialView::activateRay(const QVector3D& origin, const QVector3D& direction)
{
    if (!isVisible() || !isEnabled() || isHostTearingDown() || !d->spatial)
        return false;
    if (inputBlocked(this) || d->canvas->pressedLabel >= 0 || d->scene->mouseGrabberItem())
        return false;
    d->flushPendingGeometry();
    double nearest = std::numeric_limits<double>::infinity();
    SpatialItem* target = nullptr;
    QPointF hit;
    for (auto* item : d->items) {
        QPointF local;
        const auto t = item->d->intersect(origin, direction, local);
        if (t > 0 && t <= nearest) {
            nearest = t;
            target = item;
            hit = local;
        }
    }
    if (!target || !target->widget()->isEnabled())
        return false;
    emit target->rayActivated(hit);
    return true;
}
bool SpatialView::isSpatialEnabled() const
{
    return d->spatial;
}
void SpatialView::setSpatialEnabled(bool enabled)
{
    if (isHostTearingDown())
        return;
    enabled = enabled && d->allowsSpatial();
    d->requestedSpatial = enabled;
    d->modeChange->stop();
    if (enabled == d->spatial)
        return;
    if (d->scene->mouseGrabberItem() && isVisible()) {
        // Coalesce pending mode switches while a mouse grab is active; hidden views won't get a release event.
        d->modeChange->start(16);
        return;
    }
    d->motion->stop();
    d->pointer = d->target = {};
    d->spatial = enabled;
    d->canvas->cancelLabelPress();
    d->canvas->lastPinItem.clear();
    for (auto* item : d->items) {
        if (enabled)
            d->embed(item);
        else {
            d->unembed(item);
            if (item->widget()) {
                d->flatLayout->insertWidget(d->flatLayout->count() - 1, item->widget(), 0, Qt::AlignHCenter);
                item->widget()->setVisible(item->d->visible);
            }
        }
    }
    d->stack->setCurrentWidget(enabled ? static_cast<QWidget*>(d->canvas) : d->flat);
    setFocusProxy(enabled ? static_cast<QWidget*>(d->canvas) : d->flat);
    d->queueBackend();
    updateProjection();
    emit spatialEnabledChanged(enabled);
}
qreal SpatialView::cameraDistance() const
{
    return d->camera;
}
void SpatialView::setCameraDistance(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, 100, 10000);
    if (value == d->camera)
        return;
    d->camera = value;
    updateProjection();
    emit cameraDistanceChanged(value);
}
qreal SpatialView::zoom() const
{
    return d->zoom;
}
void SpatialView::setZoom(qreal value)
{
    if (!std::isfinite(value))
        return;
    value = std::clamp<qreal>(value, .1, 4);
    if (value == d->zoom)
        return;
    d->zoom = value;
    updateProjection();
    emit zoomChanged(value);
}
bool SpatialView::isPointerTrackingEnabled() const
{
    return d->tracking;
}
void SpatialView::setPointerTrackingEnabled(bool enabled)
{
    if (enabled == d->tracking)
        return;
    d->tracking = enabled;
    if (!enabled)
        d->settle();
    emit pointerTrackingEnabledChanged(enabled);
}
QPointF SpatialView::maximumTilt() const
{
    return d->tilt;
}
void SpatialView::setMaximumTilt(const QPointF& value)
{
    if (!finite(value))
        return;
    const QPointF tilt(std::clamp(value.x(), 0.0, 45.0), std::clamp(value.y(), 0.0, 45.0));
    if (tilt == d->tilt)
        return;
    d->tilt = tilt;
    updateProjection();
    emit maximumTiltChanged(tilt);
}
int SpatialView::responseTime() const
{
    return d->response;
}
void SpatialView::setResponseTime(int value)
{
    value = std::clamp(value, 0, 1000);
    if (value == d->response)
        return;
    d->response = value;
    emit responseTimeChanged(value);
}
int SpatialView::maximumFrameRate() const
{
    return d->frameRate;
}
void SpatialView::setMaximumFrameRate(int value)
{
    value = std::clamp(value, 15, 120);
    if (value == d->frameRate)
        return;
    d->frameRate = value;
    d->motion->setInterval((1000 + value - 1) / value);
    emit maximumFrameRateChanged(value);
}
bool SpatialView::isCacheEnabled() const
{
    return d->cache;
}
void SpatialView::setCacheEnabled(bool enabled)
{
    if (enabled == d->cache)
        return;
    d->cache = enabled;
    for (auto* item : d->items)
        if (item->d->proxy)
            item->d->proxy->setCacheMode(enabled ? QGraphicsItem::ItemCoordinateCache : QGraphicsItem::NoCache);
    emit cacheEnabledChanged(enabled);
}
SpatialView::RenderMode SpatialView::renderMode() const
{
    return d->mode;
}
void SpatialView::setRenderMode(RenderMode mode)
{
    if (isHostTearingDown() || (mode != RenderMode::Auto && mode != RenderMode::Raster && mode != RenderMode::OpenGL)
        || mode == d->mode)
        return;
    d->mode = mode;
    d->gpuFailure.clear();
    d->preflightChecked = false;
    d->queueBackend();
    emit renderModeChanged(mode);
}
SpatialView::Backend SpatialView::activeBackend() const
{
    return d->backend;
}
QString SpatialView::rendererName() const
{
    return d->renderer;
}
QString SpatialView::fallbackReason() const
{
    return d->reason;
}
void SpatialView::updateProjection()
{
    if (isHostTearingDown() || d->projecting || !d->canvas)
        return;
    d->projecting = true;
    const QSize size = d->canvas->viewport()->size();
    d->scene->setSceneRect(-size.width() / 2.0, -size.height() / 2.0, size.width(), size.height());
    QMatrix4x4 observer;
    observer.rotate(float(d->pointer.x() * d->tilt.y()), 0, 1, 0);
    observer.rotate(float(-d->pointer.y() * d->tilt.x()), 1, 0, 0);
    bool hasAnnotations = false;
    for (auto* item : d->items) {
        hasAnnotations |= !item->d->labels.isEmpty();
        if (!item->d->proxy || !item->widget())
            continue;
        const QRectF rect(QPointF(), item->widget()->size());
        const auto* theme = dynamic_cast<const FluentElement*>(item->widget());
        item->d->proxy->configure(item->d->surfaceIntensity, item->d->hoverLift, theme ? *theme : *this);
        const QPointF pivot(rect.width() * item->d->pivot.x(), rect.height() * item->d->pivot.y());
        QMatrix4x4 model = observer;
        model.translate(item->d->position);
        model.translate(0, -float(item->d->proxy->liftOffset()), 0);
        model.rotate(item->d->rotation.z(), 0, 0, 1);
        model.rotate(item->d->rotation.y(), 0, 1, 0);
        model.rotate(item->d->rotation.x(), 1, 0, 0);
        model.scale(float(item->d->scale));
        QPolygonF source;
        source << rect.topLeft() << rect.topRight() << rect.bottomRight() << rect.bottomLeft();
        QPolygonF projected;
        bool valid = !rect.isEmpty();
        for (const QPointF& corner : source) {
            const QVector3D p = model.map(QVector3D(float(corner.x() - pivot.x()), float(corner.y() - pivot.y()), 0));
            const qreal distance = d->camera - p.z();
            if (!finite(p) || distance <= 1) {
                valid = false;
                break;
            }
            const qreal factor = d->zoom * d->camera / distance;
            projected.append(QPointF(p.x() * factor, p.y() * factor));
        }
        QTransform transform;
        valid = valid && QTransform::quadToQuad(source, projected, transform) && transform.isInvertible();
        item->d->proxy->setVisible(valid && item->d->visible);
        if (valid) {
            item->d->sheet = model;
            item->d->sheet.translate(-float(pivot.x()), -float(pivot.y()), 0);
            item->d->proxy->setTransform(transform);
            item->d->proxy->setZValue(
                model.map(QVector3D(float(rect.center().x() - pivot.x()), float(rect.center().y() - pivot.y()), 0))
                    .z());
        }
    }
    if (hasAnnotations)
        d->invalidateAnnotations();
    d->projecting = false;
}
void SpatialView::layoutAnnotations()
{
    if (isHostTearingDown())
        return;
    auto* canvas = d->canvas;
    detail::AnnotationLayout layout;
    const QRectF viewport(canvas->viewport()->rect());
    const auto sceneToViewport = canvas->viewportTransform();
    const bool projected = isVisible() && d->spatial;
    for (auto* item : d->items) {
        if (item->d->labels.isEmpty())
            continue;
        const auto* proxy = item->d->proxy.data();
        const bool visible = projected && proxy && proxy->isVisible();
        const auto size = visible ? proxy->boundingRect().size() : QSizeF();
        const auto sheetToScene = visible ? proxy->sceneTransform() : QTransform();
        for (int i = 0; i < item->annotationCount(); ++i) {
            auto& label = item->d->labels[i];
            label.point = {-1, -1};
            label.box = {};
            if (!visible)
                continue;
            const QPointF local(label.anchor.x() * size.width(), label.anchor.y() * size.height());
            const auto point = sceneToViewport.map(sheetToScene.map(local));
            if (finite(point) && viewport.contains(point)) {
                label.point = point;
                layout.add(item, i, label);
            }
        }
    }
    canvas->labels = layout.place(viewport.adjusted(4, 4, -4, -4), themeFont(Typography::FontRole::Caption).toQFont());
}
bool SpatialView::eventFilter(QObject* watched, QEvent* event)
{
    d->inspectEnvironment(event->type());
    if (!d->destroying && !d->updatingTheme && event->type() == QEvent::DynamicPropertyChange
        && static_cast<QDynamicPropertyChangeEvent*>(event)->propertyName() == kThemeOverride) {
        for (auto* item : d->items)
            if (item->widget() == watched) {
                item->d->inheritsHostTheme = !watched->property(kThemeOverride).isValid();
                d->syncContentTheme(item);
                break;
            }
    }
    if (!d->destroying && !d->projecting && event->type() == QEvent::Resize && !d->geometryQueued) {
        // A mode-change handler can resize a sheet and issue a pick in the same turn.
        // Let geometry readers consume the pending projection before the queued refresh.
        d->geometryQueued = true;
        QTimer::singleShot(0, this, [this] { d->flushPendingGeometry(); });
    }
    return QWidget::eventFilter(watched, event);
}
bool SpatialView::event(QEvent* event)
{
    const QPointer<SpatialView> guard(this);
    const bool handled = QWidget::event(event);
    if (!guard)
        return handled;
    if (d && d->canvas)
        d->inspectEnvironment(event->type());
    return handled;
}
void SpatialView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    d->invalidateAnnotations();
    // Defer backend switch so replacing the viewport doesn't mutate QWidget's child list mid-show.
    d->queueBackend();
}
void SpatialView::hideEvent(QHideEvent* event)
{
    d->canvas->cancelLabelPress();
    d->canvas->lastPinItem.clear();
    d->settle();
    if (auto* grabber = d->scene->mouseGrabberItem())
        grabber->ungrabMouse();
    // Apply pending mode change after hide traversal finishes rather than waiting for an unreachable release.
    if (d->requestedSpatial != d->spatial)
        d->modeChange->start(0);
    else
        d->modeChange->stop();
    d->queueBackend();
    QWidget::hideEvent(event);
}
void SpatialView::onThemeUpdated()
{
    if (!d || !d->canvas)
        return;
    auto palette = this->palette();
    palette.setColor(QPalette::Window, themeColorsRef().bgCanvas);
    palette.setColor(QPalette::Base, themeColorsRef().bgCanvas);
    setPalette(palette);
    setAutoFillBackground(true);
    // Force Fluent canvas color so styled-host palette repolishing doesn't overwrite it.
    d->flatContent->onThemeUpdated();
    d->flat->viewport()->setPalette(palette);
    d->canvas->setBackgroundBrush(themeColorsRef().bgCanvas);
    for (auto* item : d->items)
        d->syncContentTheme(item);
    updateProjection();
    if (!d->allowsSpatial())
        setSpatialEnabled(false);
}
QSize SpatialView::sizeHint() const
{
    return {720, 480};
}
} // namespace fluent::spatial
