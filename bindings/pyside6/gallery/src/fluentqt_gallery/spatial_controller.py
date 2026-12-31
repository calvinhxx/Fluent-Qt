"""GPU composition of the Gallery shell, matching GallerySpatialController.cpp.

The live widgets retain their parents and keyboard focus. Two cached surfaces
share one OpenGL canvas; pointer events are mapped back into the native layout.
Only the optional Spatial entry path imports this module.
"""

import os
import math
import weakref
from functools import partial

import fluentqt
from fluentqt.spatial import SpatialRuntime, SpatialSession
from fluentqt._fluentqt import fluent as _native_fluent
from PySide6.QtCore import (
    QAbstractAnimation, QDeadlineTimer, QEasingCurve, QElapsedTimer, QEvent, QLineF, QObject, QPoint, QPointF,
    QRect, QRectF, QSize, Qt, QTimer, QVariantAnimation, Signal, Slot,
)
from PySide6.QtGui import (
    QColor, QContextMenuEvent, QEnterEvent, QGuiApplication, QHelpEvent,
    QHoverEvent, QImage, QMatrix4x4, QMouseEvent,
    QPainter, QPainterPath, QPixmap, QPolygonF, QRegion, QTransform,
    QVector3D, QWheelEvent,
)
from PySide6.QtOpenGL import (
    QOpenGLFramebufferObject, QOpenGLFramebufferObjectFormat, QOpenGLPaintDevice,
    QOpenGLTexture,
)
from PySide6.QtOpenGLWidgets import QOpenGLWidget
from PySide6.QtWidgets import (
    QApplication, QGraphicsEffect, QMenu, QWidget,
)
from shiboken6 import VoidPtr, invalidate, isValid

from fluentqt._qt_painting import (
    apply_render_target_scale, draw_pixmap_at, region_rects, set_render_target_device_pixel_ratio,
)
from fluentqt._qt_widgets import clamp_popup_position

from .settings import gallery_settings
from .glyph_paint_device import (
    GLYPH_IMAGE_CACHE_BYTES, GlyphImageCache, GlyphPaintDevice, needs_native_glyph_coverage,
)
from .panel_sampler import _PanelSampler
from .qmlbridge_support import QML_BRIDGE_AVAILABLE


def _alive(widget):
    return widget is not None and isValid(widget)


_PRESENTATION_TRANSFORM = "_fluent_qt_overlay_presentation_transform"
_PRESENTED_MENU_SOURCE = "_fluent_qt_presented_menu_source"
_PRESENTED_MENU_POINT = "_fluent_qt_presented_menu_point"
_DIRECT_COMPOSITION_REQUIRED = "fluentqtDirectCompositionRequired"
_QML_FAILURE_PENDING = "galleryQmlFailurePending"


class _DirectCompositionObserver(QObject):
    """Observe renderer requirements even while projected input is paused."""

    def __init__(self, controller):
        super().__init__(controller)
        self.controller = weakref.ref(controller)
        QApplication.instance().installEventFilter(self)

    def eventFilter(self, watched, event):
        controller = self.controller()
        if not _alive(controller) or not isinstance(watched, QWidget):
            return False
        if not _alive(controller.window) or watched.window() != controller.window.window():
            return False
        kind = event.type()
        changed = (kind == QEvent.DynamicPropertyChange
                   and bytes(event.propertyName()) == _DIRECT_COMPOSITION_REQUIRED.encode())
        if changed or (kind in (QEvent.Show, QEvent.Hide)
                       and watched.property(_DIRECT_COMPOSITION_REQUIRED)):
            controller.composition_requirement_changed(watched, changed)
        return False


def _invalidate_context_functions(reference):
    functions = reference()
    if _alive(functions):
        # Qt owns the C++ functions. Only retire their borrowed Python wrapper:
        # native-created contexts do not invalidate it reliably on older PySide.
        invalidate(functions)


def _mouse_global_position(receiver, event):
    # Nested Qt hover events can overwrite a native mouse event's shared global
    # point. Receiver-local position survives; synthetic callers own their global.
    if event.spontaneous():
        return receiver.mapToGlobal(event.position().toPoint())
    return event.globalPosition().toPoint()


# Runtime/driver compatibility is shared with the native library and C++ Gallery.
def _software(renderer):
    return not SpatialRuntime.isHardwareRenderer(renderer)


def _renderer(context):
    return SpatialRuntime.currentRendererName()


def _session_unavailable_reason():
    if os.environ.get("FLUENT_QT_GALLERY_DISABLE_3D", "0") != "0":
        return "3D is disabled for this session."
    graphics_failure = QApplication.instance().property("fluentqtGalleryGraphicsBackendFailure")
    if graphics_failure:
        return str(graphics_failure)
    if not SpatialRuntime.supportsOpenGLDisplay():
        return "This display uses the 2D Gallery."
    return ""


def _unavailable_reason():
    return SpatialRuntime.preflightFailure()


def _maximum_cache_dimension(context):
    return SpatialRuntime.maximumTextureDimension()


# Same aggregate cache budget and sampling ladder as GallerySpatialRenderPolicy.h.
_CACHE_BUDGET_BYTES = 192 * 1024 * 1024
_CACHE_BYTES_PER_PIXEL = 4
_PAINT_SAMPLES = 2
_GLYPH_SCRATCH_BYTES = 512 * 1024
_GLYPH_WORKING_SET_BYTES = _GLYPH_SCRATCH_BYTES + 2 * GLYPH_IMAGE_CACHE_BYTES
# Continuous updates covering this share of a panel paint at native density and are
# refined after _REFINE_DELAY_MS. Only actual wheel/drag input enables this tradeoff.
_INTERACTIVE_DAMAGE_SHARE = .3
_INTERACTIVE_INTERVAL_MS = 120
_REFINE_DELAY_MS = 160
# Such an update keeps cache density while its estimated cost, added to the texture
# work already spent in the frame, fits this budget: half of a 60 Hz frame.
_CACHE_DENSITY_BUDGET_MS = 8
# The navigation pixel dirtied to bring a backing-store pass to the GPU surface.
_SYNTHETIC_PASS_RECT = QRect(0, 0, 2, 2)
# Native-density frames slower than this for _SLOW_FRAME_STREAK frames suggest 2D once.
_SLOW_FRAME_MS = 33
_SLOW_FRAME_STREAK = 60
# Content frames whose composition and swap exceed this _SLOW_PRESENTATION_STREAK times
# in a row return the Gallery to 2D once, as in GallerySpatialRenderPolicy.h.
_SLOW_PRESENTATION_MS = 150
_SLOW_PRESENTATION_STREAK = 6


def _preferred_extra_sampling(native_dpr):
    # Match the native Gallery: retain perspective headroom on dense displays
    # without forcing dirty widgets through many narrow paint strips.
    return 1.5 if native_dpr >= 2 else 2.


def _cache_plan(panels, native_dpr, max_dimension, max_extra=2., budget=_CACHE_BUDGET_BYTES,
                paint_samples=_PAINT_SAMPLES, backdrop_bytes=0, glyph_scratch_bytes=0,
                reserved_bytes=0, paint_sample_bytes=12):
    if (not math.isfinite(native_dpr) or native_dpr <= 0 or max_dimension <= 0
            or budget <= 0 or paint_samples <= 1 or backdrop_bytes < 0 or backdrop_bytes >= budget
            or glyph_scratch_bytes < 0 or glyph_scratch_bytes >= budget - backdrop_bytes
            or reserved_bytes < 0 or reserved_bytes >= budget - backdrop_bytes - glyph_scratch_bytes
            or paint_sample_bytes not in (8, 12)):
        return None
    for extra in (2., 1.75, 1.5, 1.25, 1.):
        if extra > max_extra:
            continue
        dpr = native_dpr * extra
        sizes = []
        for panel in panels:
            if panel.isEmpty():
                sizes.append(QSize())
                continue
            width, height = panel.width() * dpr, panel.height() * dpr
            if (not math.isfinite(width) or not math.isfinite(height)
                    or width > max_dimension or height > max_dimension):
                break
            sizes.append(QSize(math.ceil(width), math.ceil(height)))
        pixels = sum(size.width() * size.height() for size in sizes if not size.isEmpty())
        paint_size = QSize()
        for size in sizes:
            paint_size = paint_size.expandedTo(size)
        if len(sizes) != len(panels) or paint_size.isEmpty():
            continue
        texture_bytes = pixels * _CACHE_BYTES_PER_PIXEL
        row_bytes = paint_size.width() * (paint_sample_bytes * paint_samples + 4)
        rows = (budget - backdrop_bytes - glyph_scratch_bytes - reserved_bytes - texture_bytes) // row_bytes
        if rows < min(32, paint_size.height()):
            continue
        paint_size.setHeight(min(paint_size.height(), rows))
        return dpr, sizes, paint_size
    return None


def _suitable_for_composition(plan, native_dpr):
    # Match the C++ shell's minimum useful strip height for shared GPU targets.
    # zh_CN: 与 C++ 窗口共用相同的 GPU 绘制条带高度策略。
    if plan is None:
        return False
    dpr, sizes, paint = plan
    return dpr <= native_dpr or 8 * paint.height() >= max(size.height() for size in sizes)


class _PanelDamage:
    """Texture damage since ``base``, the revision its consumer last painted.

    Mirrors GallerySpatialRenderPolicy.h: logical panel coordinates; ``full``
    means the changed extent is unknown.
    """

    def __init__(self, base=0, region=None, full=True):
        self.base = base
        self.region = QRegion() if region is None else region
        self.full = full

    def add(self, dirty):
        if dirty is None or dirty.isEmpty():
            self.full = True
        if self.full:
            return
        self.region = self.region.united(dirty)
        if self.region.rectCount() > 32:
            self.region = QRegion(self.region.boundingRect())

    def take(self, revision):
        changes = _PanelDamage(self.base, self.region, self.full)
        self.base, self.region, self.full = revision, QRegion(), False
        return changes


class _SlowFrameTracker:
    """Per-frame texture cost and sustained-slowness streak, as in GallerySpatialRenderPolicy.h.

    Both panels of a frame count together; a frame without native-density updates
    neither confirms nor clears a streak.
    """

    def __init__(self):
        self.cost_ms = 0.  # every frame with texture work; drives adaptive thresholds
        self.interactive_cost_ms = 0.  # native-density frames only; drives the streak
        self.streak = 0
        self.reported = False

    def record(self, frame_ms, interactive):
        """Return True once, when the streak first reaches _SLOW_FRAME_STREAK."""
        def average(current):
            return current * .8 + frame_ms * .2 if current > 0 else frame_ms
        self.cost_ms = average(self.cost_ms)
        if not interactive:
            return False
        self.interactive_cost_ms = average(self.interactive_cost_ms)
        self.streak = self.streak + 1 if self.interactive_cost_ms > _SLOW_FRAME_MS else 0
        if self.reported or self.streak < _SLOW_FRAME_STREAK:
            return False
        self.reported = True
        return True


class _CacheDensityCost:
    """Measured cache-density paint cost per texture row, as in GallerySpatialRenderPolicy.h.

    Only updates covering at least _INTERACTIVE_DAMAGE_SHARE of a panel are sampled, so
    per-update overhead does not dominate the estimate.
    """

    def __init__(self):
        self.ms_per_row = 0.  # zero until the first sample

    def record(self, paint_ms, rows):
        if rows <= 0 or not paint_ms >= 0:
            return
        sample = paint_ms / rows
        self.ms_per_row = self.ms_per_row * .8 + sample * .2 if self.ms_per_row > 0 else sample

    def fits(self, rows, frame_spent_ms):
        """Whether ``rows`` more cache-density rows keep the frame within the budget."""
        return self.ms_per_row > 0 and frame_spent_ms + rows * self.ms_per_row <= _CACHE_DENSITY_BUDGET_MS


class _SlowPresentationTracker:
    """Presentation latency of content frames, as in GallerySpatialRenderPolicy.h.

    Content frames repainted panel texture rows while the window was active. The
    caller skips other frames, which neither confirm nor clear a streak; a resize or
    cache release interrupts it.
    """

    def __init__(self):
        self.last_ms = 0.
        self.streak = 0
        self.reported = False

    def record(self, presentation_ms):
        """Return True once, when the streak first reaches _SLOW_PRESENTATION_STREAK."""
        self.last_ms = presentation_ms
        self.streak = self.streak + 1 if presentation_ms > _SLOW_PRESENTATION_MS else 0
        if self.reported or self.streak < _SLOW_PRESENTATION_STREAK:
            return False
        self.reported = True
        return True

    def interrupt(self):
        self.streak = 0


def _covered_rows(bands):
    return sum(bottom - top for top, bottom in bands)


def _damage_rows(damage, dpr, height, quantum=1):
    """Texture rows covered by logical damage, aligned outward to ``quantum``."""
    rows = []
    if not dpr > 0 or height <= 0 or quantum <= 0:
        return rows
    for rect in region_rects(damage):
        top = min(max(math.floor(rect.top() * dpr) // quantum * quantum, 0), height)
        bottom = math.ceil((rect.top() + rect.height()) * dpr)
        bottom = min(max((bottom + quantum - 1) // quantum * quantum, 0), height)
        if bottom > top:
            rows.append([top, bottom])
    rows.sort()
    merged = []
    gap = max(8, quantum)
    for top, bottom in rows:
        if merged and top <= merged[-1][1] + gap:
            merged[-1][1] = max(merged[-1][1], bottom)
        else:
            merged.append([top, bottom])
    return [(top, bottom) for top, bottom in merged]


def _shared_row_quantum(native_dpr, cache_dpr):
    """Smallest logical row step that is whole pixels at both densities, or 0."""
    for step in range(1, 9):
        if (abs(step * native_dpr - round(step * native_dpr)) < 1e-6
                and abs(step * cache_dpr - round(step * cache_dpr)) < 1e-6):
            return step
    return 0


def _plan_strips(top, bottom, height, capacity, guard, quantum=1):
    """Split rows into strips whose guarded paint range fits ``capacity``."""
    strips = []
    if top < 0 or bottom > height or capacity <= 0 or guard < 0 or quantum <= 0:
        return strips
    while top < bottom:
        paint_top = max(0, top - guard)
        lead = top - paint_top
        rows = bottom - top
        if lead + rows + min(guard, height - bottom) > capacity:
            rows = (capacity - lead - guard) // quantum * quantum
            if rows <= 0:
                return []
        strips.append((top, rows, paint_top, min(height, top + rows + guard)))
        top += rows
    return strips


class _Capture(QGraphicsEffect):
    def __init__(self, invalidated, parent, target=None):
        super().__init__(parent)
        # Receives the changed region in target coordinates; empty means all of it.
        self.invalidated = invalidated
        self.target = target
        self.rendering = self.composing = False
        self.render_origin = QPoint()
        self.setEnabled(False)

    def draw(self, painter):
        if self.rendering:
            painter.save()
            try:
                # Cancel the root offset reapplied by drawSource. Descendant
                # effects retain QWidget's strip-local clipping coordinates.
                painter.translate(self.render_origin)
                self.drawSource(painter)
            finally:
                painter.restore()
        elif not self.composing and self.invalidated:
            self.invalidated(_native_fluent._SpatialTextureHost.graphicsEffectDirtyRegion(painter, self.target))


class _SceneTheme(fluentqt.FluentWidget):
    changed = Signal()

    def on_theme_updated(self):
        super().on_theme_updated()
        self.changed.emit()


class _RhiSurface(_native_fluent._SpatialTextureHost):
    """Shared native compositor: Direct3D on Windows, Metal for native validation."""
    def __init__(self, owner, parent):
        super().__init__(parent)
        self.owner = owner
        self.setObjectName("gallerySpatialSurface")
        self.setProperty("galleryGpuComposition", True)
        self.initialized.connect(self._initialized)
        self.renderingFailed.connect(owner.rendering_failed)
        self.cacheUnavailable.connect(owner.release_oversized_presentation)
        self.paint_pending = False
        self.fallback_timer = QTimer(self)
        self.fallback_timer.setSingleShot(True)
        self.fallback_timer.setInterval(50)
        self.fallback_timer.timeout.connect(self._fallback)

    @Slot()
    def _fallback(self):
        if self.paint_pending:
            self.requestFrame()

    def _initialized(self):
        self.owner.renderer_initialized = True
        self.owner.queue_check()

    def update(self):
        self.requestFrame()

    def request_frame(self, with_input=False, in_paint_pass=False):
        # Same backing-store pass policy as the OpenGL surface.
        if self.property("presenting") and self.scheduleFrameInBackingStorePass():
            if not self.paint_pending and not in_paint_pass:
                self.owner.request_backing_store_pass()
            self.paint_pending = True
            # Arm once per pending frame; continuous requests must not postpone it.
            if not self.fallback_timer.isActive():
                self.fallback_timer.start()
            return
        self.requestFrame()

    def clear_frame_caches(self):
        self.clearFrameCaches()

    def synchronizeFrame(self):
        self.paint_pending = False
        self.fallback_timer.stop()
        owner = self.owner
        presenting = bool(self.property("presenting") and owner.navigation_revision)
        self.setLayerCount(3 if presenting else 1)
        backdrop = owner.backdrop
        size = QSize() if backdrop.isNull() else backdrop.size() / backdrop.devicePixelRatioF()
        self.setLayer(0, QRectF(QPoint(), size), QTransform(), backdrop.cacheKey())
        self.setSceneClip(owner.panels[0][0].united(owner.panels[1][0]).adjusted(1, 1, -1, -1)
                          if presenting and owner.progress > 0 else QRectF())
        if not presenting:
            return
        colors = owner.tokens.theme_tokens().colors
        dark = fluentqt.theme_uses_dark_appearance(fluentqt.current_theme())
        for layer, panel in ((1, 1), (2, 0)):
            rect, transform = owner.panels[panel]
            nav = panel == 0
            material = QColor(colors.bgLayerAlt)
            material.setAlphaF((.32 if dark else .34) if nav else (.62 if dark else .56))
            reflection = QColor(colors.grey10)
            reflection.setAlphaF(.18 if dark else .72)
            revision = owner.navigation_revision if nav else owner.content_revision
            self.setLayer(layer, rect, transform, revision,
                          12., material, reflection, owner.progress, .06 if nav else .085)
            changes = (owner.navigation_damage if nav else owner.content_damage).take(revision)
            self.setLayerDamage(layer, changes.base, QRegion() if changes.full else changes.region)

    def paintLayer(self, painter, index, region):
        if index == 0:
            draw_pixmap_at(painter, QPointF(), self.owner.backdrop)
        else:
            nav = index == 2
            origin = QPoint() if nav else self.owner.panels[1][0].topLeft().toPoint()
            # QWidget.render places the region's top-left at the painter origin.
            painter.translate(region.boundingRect().topLeft())
            self.owner.render_widgets(painter, nav, region.translated(-origin))


class _Surface(QOpenGLWidget):
    qmlCompositionFailed = Signal(object, str)

    def __init__(self, owner, parent):
        super().__init__(parent)
        from .particle_compositor import GalleryParticleCompositor
        self.owner = owner
        self.input_frame_requested = False
        self.particles = GalleryParticleCompositor(self, getattr(owner, "session", None))
        self.particles.frameRequested.connect(self.request_frame)
        self.particles.staticContentInvalidated.connect(self._static_content_invalidated)
        self.qml_layer = None
        if QML_BRIDGE_AVAILABLE:
            from fluentqt.qmlbridge import QmlTextureLayer
            self.qml_layer = QmlTextureLayer(self)
            self.qml_layer.frameRequested.connect(self.request_frame)
            self.qml_layer.renderingFailed.connect(self.qml_rendering_failed)
            self.qmlCompositionFailed.connect(owner.qml_rendering_failed, Qt.QueuedConnection)
        self.presented_content_texture = 0
        self.has_presented_frame = False
        self._functions = None
        self.backdrop_cache = {}
        self.backdrop_uploads = 0
        self.glyph_cache = GlyphImageCache()
        # A Python subclass has no C++ destructor override. Release GL resources
        # before the parent destroys its child QOpenGLWidget/context; its own
        # aboutToBeDestroyed connection is too late once the receiver is deleted.
        owner.window.destroyed.connect(self.release_window_context)
        self.setObjectName("gallerySpatialSurface")
        self.setProperty("galleryGpuComposition", True)
        self.setAttribute(Qt.WA_TransparentForMouseEvents)
        self.setAttribute(Qt.WA_NoSystemBackground)
        self.setFocusPolicy(Qt.NoFocus)
        # A failed auxiliary frame keeps the completed scene; successful frames
        # still clear the whole target before drawing.
        self.setUpdateBehavior(QOpenGLWidget.UpdateBehavior.PartialUpdate)
        fmt = self.format()
        samples = 4
        if os.environ.get("FLUENT_QT_SPATIAL_BENCHMARK", "0") != "0":
            requested = os.environ.get("FLUENT_QT_SPATIAL_SAMPLES")
            if requested in ("0", "2", "4"):
                samples = int(requested)
        fmt.setSamples(samples)
        fmt.setAlphaBufferSize(8)
        self.setFormat(fmt)

        # Always-on counters and native-density refinement, as in the C++ surface.
        self.navigation_painted_rows = self.content_painted_rows = 0
        self.partial_updates = self.interactive_updates = self.refinements = 0
        self.frame_update_ms = 0.
        self.frame_interactive = False
        self.slow_tracker = _SlowFrameTracker()
        self.cache_density_cost = _CacheDensityCost()
        # Time the window composition that presents a content frame, including its
        # buffer swap. Forwarded displays can spend far longer there than in paintGL().
        self.judge_presentation = False
        self.presentation_clock = QElapsedTimer()
        self.presentation_tracker = _SlowPresentationTracker()
        self.aboutToCompose.connect(self._begin_presentation)
        self.frameSwapped.connect(self._end_presentation)
        self.interactive = (os.environ.get("FLUENT_QT_SPATIAL_BENCHMARK", "0") == "0"
                            or os.environ.get("FLUENT_QT_SPATIAL_INTERACTIVE") != "0")
        self.clock = QElapsedTimer()
        self.clock.start()
        self.refine_timer = QTimer(self)
        self.refine_timer.setSingleShot(True)
        self.refine_timer.setInterval(_REFINE_DELAY_MS)
        self.refine_timer.timeout.connect(self._refine)
        self.paint_pending = False
        self.fallback_timer = QTimer(self)
        self.fallback_timer.setSingleShot(True)
        self.fallback_timer.setInterval(50)
        self.fallback_timer.timeout.connect(self._fallback)

    @Slot()
    def _static_content_invalidated(self):
        self.owner.mark_dirty(False)
        self.request_frame()

    @Slot()
    def _fallback(self):
        # No backing-store pass reached this surface; queue it normally.
        if self.paint_pending:
            self.update()

    @Slot()
    def _refine(self):
        # Repaint rows drawn at native density during continuous updates.
        refined = False
        for index, cache in enumerate(self.caches):
            degraded = cache.get("degraded") if cache else None
            dpr = cache.get("dpr", 0) if cache else 0
            if degraded is None or degraded.isEmpty() or not dpr > 0:
                continue
            logical = QRegion()
            width = cache["rect"].width()
            for rows in region_rects(degraded):
                logical = logical.united(QRegion(QRectF(
                    0, rows.top() / dpr, width, rows.height() / dpr).toAlignedRect()))
            # A refinement is not part of the continuous update that degraded it.
            cache["updated_at"] = -1
            self.owner.mark_dirty(index == 0, logical)
            refined = True
        if refined:
            self.refinements += 1
            self.request_frame()

    def request_frame(self, with_input=False, in_paint_pass=False):
        # While presenting, paint inside a backing-store pass instead of queuing this
        # texture widget: Qt repaints everything beneath a queued texture widget whenever
        # another widget is dirty in the same pass, which would retire both panel textures.
        if self.input_frame_requested:
            return
        self.input_frame_requested = with_input
        if (self.property("presenting")
                and _native_fluent._SpatialTextureHost.schedulePaintInBackingStorePass(self)):
            if not self.paint_pending and not in_paint_pass:
                self.owner.request_backing_store_pass()
            self.paint_pending = True
            # Arm once per pending frame; continuous requests must not postpone it.
            if not self.fallback_timer.isActive():
                self.fallback_timer.start()
            return
        self.update()

    @Slot(str)
    def qml_rendering_failed(self, message):
        self.setProperty(_QML_FAILURE_PENDING, True)
        page = self.qml_layer.rootWidget() if _alive(self.qml_layer) else None
        # Queue the originating borrowed wrapper, not a later current-page query.
        # Qt deletion invalidates it; the receiver checks validity before use.
        self.qmlCompositionFailed.emit(page, message)

    def initializeGL(self):
        self.has_presented_frame = False
        self.glyph_cache.clear()
        context = self.context()
        # Keep one registered wrapper for this context, including on PySide
        # versions that otherwise recreate it for each functions() query.
        self._functions = context.functions()
        self.blitter = _PanelSampler()
        reference = (os.environ.get("FLUENT_QT_SPATIAL_BENCHMARK", "0") != "0"
                     and os.environ.get("FLUENT_QT_SPATIAL_SAMPLER") == "monotone")
        self.blitter.create(monotone_reference=reference)
        self.caches = [{}, {}]
        self.paint_target = None
        self.resolve_target = None
        self.plan = None
        self.max_extra = 2.
        self.cache_failure_pending = False
        self.max_dimension = 0
        self.paint_samples = 0
        self.paint_sample_bytes = 12
        context.aboutToBeDestroyed.connect(self.release_context)
        # No controller/context capture: this also runs if Qt has already
        # invalidated the Python QOpenGLWidget receiver during destruction.
        context.aboutToBeDestroyed.connect(partial(
            _invalidate_context_functions, weakref.ref(self._functions)))
        try:
            self.max_dimension = _maximum_cache_dimension(self.context())
        except (AttributeError, OSError, TypeError, ValueError):
            self.owner.render_failure_timer.start(0)
            return
        sample_format = QOpenGLFramebufferObjectFormat()
        sample_format.setAttachment(QOpenGLFramebufferObject.CombinedDepthStencil)
        sample_format.setInternalTextureFormat(0x8058)  # GL_RGBA8
        sample_format.setSamples(_PAINT_SAMPLES)
        probe = QOpenGLFramebufferObject(QSize(1, 1), sample_format)
        self.paint_samples = probe.format().samples() if probe.isValid() else 0
        if probe.isValid() and probe.bind():
            self.paint_sample_bytes = _native_fluent._SpatialTextureHost.currentPaintSampleBytes()
            probe.release()
        del probe
        self.owner.renderer_initialized = True
        self.owner.queue_check()

    def resizeGL(self, width, height):
        self.has_presented_frame = False
        self.presentation_tracker.interrupt()

    def _begin_presentation(self):
        if self.judge_presentation:
            self.presentation_clock.start()
        else:
            self.presentation_clock.invalidate()
        self.judge_presentation = False

    def _end_presentation(self):
        if not self.presentation_clock.isValid():
            return
        presentation_ms = self.presentation_clock.nsecsElapsed() / 1e6
        self.presentation_clock.invalidate()
        handle = self.window().windowHandle()
        if (not self.property("presenting") or not self.isActiveWindow()
                or handle is None or not handle.isExposed()):
            return
        if self.presentation_tracker.record(presentation_ms):
            QTimer.singleShot(0, self.owner.release_slow_presentation)

    def clear_frame_caches(self):
        self.input_frame_requested = False
        self.has_presented_frame = False
        self.judge_presentation = False
        self.presentation_tracker.interrupt()
        self.cache_density_cost = _CacheDensityCost()
        self.refine_timer.stop()
        self.makeCurrent()
        self.glyph_cache.clear()
        self.particles.release()
        if _alive(self.qml_layer):
            self.qml_layer.clearFrameCaches()
        self.presented_content_texture = 0
        self.clear_backdrop()
        self.caches = [{}, {}]
        self.paint_target = None
        self.resolve_target = None
        self.plan = None
        self.max_extra = 2.
        self.cache_failure_pending = False
        self.doneCurrent()

    def release_window_context(self):
        self.clear_frame_caches()
        self.invalidate_functions()

    def invalidate_functions(self):
        if self._functions is not None:
            _invalidate_context_functions(weakref.ref(self._functions))
            self._functions = None

    def release_context(self):
        self.has_presented_frame = False
        self.cache_density_cost = _CacheDensityCost()
        self.makeCurrent()
        self.glyph_cache.clear()
        self.particles.release()
        if _alive(self.qml_layer):
            self.qml_layer.clearFrameCaches()
        self.presented_content_texture = 0
        self.clear_backdrop()
        self.caches = [{}, {}]
        self.paint_target = None
        self.resolve_target = None
        self.plan = None
        self.blitter.destroy()
        self.doneCurrent()
        self.invalidate_functions()
        self.owner.context_lost()

    def qml_source(self):
        if not _alive(self.qml_layer):
            return QRectF()
        page = self.qml_layer.rootWidget()
        if not _alive(page) or not _alive(self.owner.navigation):
            return QRectF()
        host = self.owner.navigation.contentHost()
        origin = page.mapFrom(host, QPoint())
        return QRectF(origin.x(), origin.y(), host.width(), host.height())

    def qml_required_bytes(self, dpr):
        if not _alive(self.qml_layer) or self.qml_source().isEmpty():
            return 0
        return self.qml_layer.requiredBytes(self.qml_source(), dpr)

    def prepare_caches(self):
        if self.paint_samples <= 1:
            return False
        panels = [rect.size() for rect, _ in self.owner.panels]
        backdrop = self.owner.backdrop
        backdrop_bytes = backdrop.width() * backdrop.height() * 4
        glyph_scratch = (_GLYPH_WORKING_SET_BYTES
                        if needs_native_glyph_coverage(self.devicePixelRatioF()) else 0)
        if not glyph_scratch:
            self.glyph_cache.clear()
        extra_sampling = _preferred_extra_sampling(self.devicePixelRatioF())
        if os.environ.get("FLUENT_QT_SPATIAL_BENCHMARK", "0") != "0":
            try:
                requested = float(os.environ.get("FLUENT_QT_SPATIAL_EXTRA_SAMPLING", ""))
                if 1 <= requested <= 2:
                    extra_sampling = requested
            except ValueError:
                pass
        while True:
            plan = _cache_plan(panels, self.devicePixelRatioF(), self.max_dimension,
                               min(self.max_extra, extra_sampling), paint_samples=self.paint_samples,
                               backdrop_bytes=backdrop_bytes,
                               glyph_scratch_bytes=glyph_scratch, paint_sample_bytes=self.paint_sample_bytes)
            if plan is None:
                return False
            for extra in (2., 1.75, 1.5, 1.25, 1.):
                if self.devicePixelRatioF() * extra > plan[0]:
                    continue
                candidate = _cache_plan(
                    panels, self.devicePixelRatioF(), self.max_dimension, extra,
                    paint_samples=self.paint_samples, backdrop_bytes=backdrop_bytes,
                    glyph_scratch_bytes=glyph_scratch, paint_sample_bytes=self.paint_sample_bytes)
                if candidate is None or candidate[0] != self.devicePixelRatioF() * extra:
                    continue
                particle_bytes = self.particles.requiredBytes(
                    self.owner.navigation.contentHost(), self.owner.content_revision, candidate[1][1],
                    self.devicePixelRatioF(), candidate[0], True)
                reserved_bytes = particle_bytes + self.qml_required_bytes(candidate[0])
                if not reserved_bytes:
                    break
                if reserved_bytes >= _CACHE_BUDGET_BYTES:
                    continue
                joint = _cache_plan(
                    panels, self.devicePixelRatioF(), self.max_dimension, extra,
                    paint_samples=self.paint_samples,
                    backdrop_bytes=backdrop_bytes, glyph_scratch_bytes=glyph_scratch,
                    reserved_bytes=reserved_bytes, paint_sample_bytes=self.paint_sample_bytes)
                if _suitable_for_composition(joint, self.devicePixelRatioF()) and joint[0] == candidate[0]:
                    plan = joint
                    break
            if plan == self.plan:
                return True
            # Free the old pair before allocating replacements, including on resize.
            self.particles.release()
            if _alive(self.qml_layer):
                self.qml_layer.clearFrameCaches()
            self.presented_content_texture = 0
            self.caches = [{}, {}]
            self.paint_target = None
            self.resolve_target = None
            self.plan = None
            allocated = True
            paint_format = QOpenGLFramebufferObjectFormat()
            paint_format.setAttachment(QOpenGLFramebufferObject.CombinedDepthStencil)
            paint_format.setInternalTextureFormat(0x8058)
            paint_format.setSamples(self.paint_samples)
            self.paint_target = QOpenGLFramebufferObject(plan[2], paint_format)
            texture_format = QOpenGLFramebufferObjectFormat()
            texture_format.setAttachment(QOpenGLFramebufferObject.NoAttachment)
            texture_format.setInternalTextureFormat(0x8058)
            self.resolve_target = QOpenGLFramebufferObject(plan[2], texture_format)
            allocated = self.paint_target.isValid() and self.resolve_target.isValid()
            for index, size in enumerate(plan[1]):
                if not allocated:
                    break
                if size.isEmpty():
                    continue
                texture = QOpenGLFramebufferObject(size, texture_format)
                if not texture.isValid():
                    allocated = False
                    del texture
                    break
                self.caches[index] = {"texture": texture}
                gl = self.context().functions()
                gl.glBindTexture(0x0DE1, texture.texture())
                gl.glTexParameteri(0x0DE1, 0x2801, 0x2601)
                gl.glTexParameteri(0x0DE1, 0x2800, 0x2601)
                gl.glBindTexture(0x0DE1, 0)
                del texture
            if allocated:
                self.plan = plan
                return True
            self.caches = [{}, {}]
            self.max_extra = plan[0] / self.devicePixelRatioF() - .25

    def static_cache_bytes(self):
        backdrop = self.owner.backdrop
        total = backdrop.width() * backdrop.height() * 4
        if self.plan is None:
            return total
        total += sum(size.width() * size.height() * 4 for size in self.plan[1])
        total += self.plan[2].width() * self.plan[2].height() * (self.paint_sample_bytes * self.paint_samples + 4)
        if needs_native_glyph_coverage(self.devicePixelRatioF()):
            total += _GLYPH_WORKING_SET_BYTES
        return total

    def statistics(self):
        total = self.static_cache_bytes() + self.particles.allocatedBytes()
        if _alive(self.qml_layer):
            total += self.qml_layer.statistics().get("allocatedBytes", 0)
        return {"pointerCaptured": _alive(self.owner.grabbed),
                "navigationManipulationActive": not self.owner.manipulation[0].hasExpired(),
                "contentManipulationActive": not self.owner.manipulation[1].hasExpired(),
                "glyphCacheBytes": self.glyph_cache.cost(),
                "cacheEstimatedBytes": total,
                "navigationPaintedRows": self.navigation_painted_rows,
                "contentPaintedRows": self.content_painted_rows,
                "partialUpdates": self.partial_updates,
                "interactiveUpdates": self.interactive_updates,
                "refinements": self.refinements,
                "updateCostMs": self.slow_tracker.cost_ms,
                "slowFrames": self.slow_tracker.streak,
                "cacheDensityMsPerRow": self.cache_density_cost.ms_per_row,
                "presentationMs": self.presentation_tracker.last_ms,
                "slowPresentations": self.presentation_tracker.streak}

    def update_texture(self, index):
        owner = self.owner
        rect = owner.panels[index][0]
        navigation = index == 0
        revision = owner.navigation_revision if navigation else owner.content_revision
        if not revision or rect.isEmpty():
            return True
        cache = self.caches[index]
        dpr = self.plan[0]
        key = (revision, rect, dpr)
        if cache.get("key") == key:
            return True
        if not cache or not cache["texture"].isValid():
            return False
        clock = QElapsedTimer()
        clock.start()
        pixels = cache["texture"].size()
        height = pixels.height()
        # Damage applies only to the texture state it was accumulated against.
        changes = (owner.navigation_damage if navigation else owner.content_damage).take(revision)
        reusable = (cache.get("revision") and cache.get("revision") == changes.base
                    and cache.get("rect") == rect and cache.get("dpr") == dpr and not changes.full)
        bands = _damage_rows(changes.region, dpr, height) if reusable else []
        known = bool(reusable and bands)
        partial = known and _covered_rows(bands) * 10 < height * 6
        if not partial:
            bands = [(0, height)]
        # Only real scrolling/dragging may reduce density. Hover, clicks and layout
        # animations retain a stable glyph raster even when their damage is frequent.
        native_dpr = self.devicePixelRatioF()
        now = self.clock.elapsed()
        slow = self.slow_tracker.cost_ms > 16
        share = _INTERACTIVE_DAMAGE_SHARE / 3 if slow else _INTERACTIVE_DAMAGE_SHARE
        interval = 2 * _INTERACTIVE_INTERVAL_MS if slow else _INTERACTIVE_INTERVAL_MS
        quantum = _shared_row_quantum(native_dpr, dpr)
        updated_at = cache.get("updated_at", -1)
        continuous = updated_at >= 0 and now - updated_at < interval
        damaged_rows = _covered_rows(bands)
        large = damaged_rows >= _INTERACTIVE_DAMAGE_SHARE * height
        interactive = (self.interactive and not owner.manipulation[index].hasExpired()
                       and known and quantum and dpr > native_dpr and continuous
                       and damaged_rows >= share * height
                       and not self.cache_density_cost.fits(damaged_rows, self.frame_update_ms))
        cache["updated_at"] = now
        # Qt caches nested effect pixmaps in device pixels and invalidates them only when
        # the painter transform changes, so a density switch would replay them misplaced.
        if interactive:
            first, last = bands[0][0], bands[-1][1]
            interactive = not owner.has_nested_effects(
                navigation, QRectF(0, first / dpr, rect.width(), (last - first) / dpr).toAlignedRect())
        if interactive and partial:
            bands = _damage_rows(changes.region, dpr, height, round(quantum * dpr))
        degraded = cache.get("degraded") or QRegion()
        for top, bottom in bands:
            if not self.paint_rows(cache, rect, navigation, top, bottom,
                                   native_dpr if interactive else dpr, quantum):
                return False
            rows = QRegion(0, top, 1, bottom - top)
            degraded = degraded.united(rows) if interactive else degraded.subtracted(rows)
            if navigation:
                self.navigation_painted_rows += bottom - top
            else:
                self.content_painted_rows += bottom - top
        if not partial:
            degraded = QRegion(0, 0, 1, height) if interactive else QRegion()
        cache["degraded"] = degraded
        self.partial_updates += bool(partial)
        self.interactive_updates += bool(interactive)
        if interactive:
            self.refine_timer.start()
        update_ms = clock.nsecsElapsed() / 1e6
        # A texture's first paint also compiles paint-engine shaders and fills glyph and
        # image caches; it does not predict the cost of later updates.
        if not interactive and large and cache.get("revision"):
            self.cache_density_cost.record(update_ms, damaged_rows)
        self.frame_update_ms += update_ms
        self.frame_interactive = self.frame_interactive or bool(interactive)
        cache["key"] = key
        cache["revision"], cache["rect"], cache["dpr"] = revision, QRectF(rect), dpr
        return True

    def finish_texture_frame(self):
        if not self.frame_update_ms > 0:
            return
        # Judge the composition that presents these rows; a first or resized frame warms up.
        self.judge_presentation = self.has_presented_frame
        report = self.slow_tracker.record(self.frame_update_ms, self.frame_interactive)
        self.frame_update_ms = 0.
        self.frame_interactive = False
        # Sustained slow native-density frames: let the controller suggest 2D once.
        if report:
            QTimer.singleShot(0, self.owner.report_slow_rendering)

    def paint_rows(self, cache, rect, navigation, top, bottom, paint_dpr, quantum):
        """Paint texture rows [top, bottom); a lower density is scaled into the texture."""
        dpr = self.plan[0]
        pixels = cache["texture"].size()
        scaled = paint_dpr != dpr
        texture_step = round(quantum * dpr) if scaled else 1
        paint_step = round(quantum * paint_dpr) if scaled else 1
        paint_height = math.ceil(rect.height() * paint_dpr) if scaled else pixels.height()
        paint_width = min(pixels.width(), math.ceil(rect.width() * paint_dpr)) if scaled else pixels.width()

        def to_paint(row):
            return paint_height if row >= pixels.height() else min(paint_height, row // texture_step * paint_step)

        def to_texture(row):
            return pixels.height() if row >= paint_height else min(pixels.height(), row // paint_step * texture_step)

        # QWidget clips in logical pixels; guard a full logical pixel on each side.
        guard = max(1, math.ceil(paint_dpr))
        strips = _plan_strips(to_paint(top), to_paint(bottom), paint_height,
                              self.plan[2].height(), guard, paint_step)
        if not strips:
            return top >= bottom
        gl = self.context().functions()
        for strip_top, strip_height, paint_top, paint_bottom in strips:
            paint_rows = paint_bottom - paint_top
            self.paint_target.bind()
            # Clear only the strip and its guard pixels in the shared target.
            gl.glEnable(0x0C11)
            gl.glScissor(0, 0, paint_width, paint_rows)
            gl.glColorMask(True, True, True, True)
            gl.glStencilMask(0xFFFFFFFF)
            gl.glClearColor(0, 0, 0, 0)
            gl.glClear(0x4000 | 0x0400)
            gl.glDisable(0x0C11)
            device = QOpenGLPaintDevice(QSize(paint_width, paint_rows))
            set_render_target_device_pixel_ratio(device, paint_dpr)
            glyph_device = GlyphPaintDevice(device, self.devicePixelRatioF(),
                                            QPointF(0, paint_top / paint_dpr), self.glyph_cache)
            painter = QPainter(glyph_device if needs_native_glyph_coverage(self.devicePixelRatioF())
                               else device)
            apply_render_target_scale(painter, paint_dpr)
            painter.setRenderHints(QPainter.Antialiasing | QPainter.SmoothPixmapTransform)
            strip = QRectF(0, paint_top / paint_dpr, rect.width(), paint_rows / paint_dpr)
            painter.setClipRect(QRectF(0, 0, rect.width(), paint_rows / paint_dpr))
            origin = rect.topLeft() if navigation else QPointF()
            source_rect = strip.translated(origin).toAlignedRect()
            # QWidget owns the integer offset for nested effect clips; the
            # painter carries only the fractional pixel alignment.
            painter.translate(QPointF(source_rect.topLeft()) - origin - strip.topLeft())
            self.owner.render_widgets(painter, navigation, QRegion(source_rect))
            painter.end()
            gl.glDisable(0x0C11)
            # GLES requires matching rectangles/formats when resolving multisampling.
            painted = QRect(0, 0, paint_width, paint_rows)
            QOpenGLFramebufferObject.blitFramebuffer(
                self.resolve_target, painted, self.paint_target, painted)
            texture_top = to_texture(strip_top)
            texture_bottom = to_texture(strip_top + strip_height)
            QOpenGLFramebufferObject.blitFramebuffer(
                cache["texture"],
                QRect(0, pixels.height() - texture_bottom, pixels.width(), texture_bottom - texture_top),
                self.resolve_target,
                QRect(0, paint_bottom - strip_top - strip_height, paint_width, strip_height),
                0x4000, 0x2601 if scaled else 0x2600)  # GL_COLOR_BUFFER_BIT, GL_LINEAR/GL_NEAREST
        return True

    def draw_texture(self, painter, index, colors, dark):
        cache = self.caches[index]
        if not cache:
            return
        rect, transform = self.owner.panels[index]
        painter.beginNativePainting()
        gl = self.context().functions()
        gl.glEnable(0x0BE2)  # GL_BLEND; premultiplied alpha
        gl.glBlendFunc(1, 0x0303)
        projection = QMatrix4x4()
        viewport = painter.window() if self.owner.zoom_commit_active else self.rect()
        projection.ortho(0., float(viewport.width()), float(viewport.height()), 0., -1., 1.)
        quad = QMatrix4x4()
        quad.translate(rect.center().x(), rect.center().y())
        quad.scale(rect.width() / 2, -rect.height() / 2)
        appearance = (rect.size(), 12., self.owner.progress, colors.bgLayerAlt, colors.grey10,
                      (.32 if dark else .34) if index == 0 else (.62 if dark else .56),
                      .18 if dark else .72)
        texture = (self.presented_content_texture if index == 1 and self.presented_content_texture
                   else cache["texture"].texture())
        self.blitter.blit(texture, cache["texture"].size(),
                          projection * QMatrix4x4(transform) * quad, appearance)
        painter.endNativePainting()

    def clear_backdrop(self):
        if self.backdrop_cache:
            self.backdrop_cache["texture"].destroy()
        self.backdrop_cache = {}

    def invalidate_backdrop(self):
        pixmap = self.owner.backdrop
        key = (pixmap.cacheKey(), pixmap.size(), pixmap.devicePixelRatioF(), self.context())
        if self.backdrop_cache.get("key") != key:
            self.clear_backdrop()

    def update_backdrop(self):
        pixmap = self.owner.backdrop
        if pixmap.isNull() or self.backdrop_cache:
            return True
        size = pixmap.size()
        if (not self.blitter.isCreated() or size.width() > self.max_dimension
                or size.height() > self.max_dimension
                or size.width() * size.height() * 4 > _CACHE_BUDGET_BYTES):
            return False
        image = pixmap.toImage().convertToFormat(QImage.Format_RGBA8888_Premultiplied)
        if image.isNull():
            return False
        texture = QOpenGLTexture(QOpenGLTexture.Target2D)
        if not texture.create():
            return False
        texture.setFormat(QOpenGLTexture.RGBA8_UNorm)
        texture.setSize(size.width(), size.height())
        texture.setMipLevels(1)
        texture.setMinMagFilters(QOpenGLTexture.Linear, QOpenGLTexture.Linear)
        texture.setWrapMode(QOpenGLTexture.ClampToEdge)
        texture.allocateStorage(QOpenGLTexture.RGBA, QOpenGLTexture.UInt8)
        if not texture.isStorageAllocated():
            texture.destroy()
            return False
        # PySide advertises this void* overload as int but rejects 64-bit integers.
        # The explicit buffer pointer works across supported PySide versions.
        # Keep the QImage alive through this synchronous upload.
        try:
            texture.setData(QOpenGLTexture.RGBA, QOpenGLTexture.UInt8, VoidPtr(image.bits()))
        except (TypeError, ValueError, RuntimeError):
            texture.destroy()
            return False
        if self.context().functions().glGetError():
            texture.destroy()
            return False
        self.backdrop_cache = {
            "texture": texture,
            "key": (pixmap.cacheKey(), size, pixmap.devicePixelRatioF(), self.context()),
        }
        self.backdrop_uploads += 1
        return True

    def draw_backdrop(self, painter):
        if not self.backdrop_cache:
            return
        _, size, dpr, _ = self.backdrop_cache["key"]
        painter.beginNativePainting()
        gl = self.context().functions()
        gl.glEnable(0x0BE2)
        gl.glBlendFunc(1, 0x0303)
        projection = QMatrix4x4()
        projection.ortho(0., float(self.width()), float(self.height()), 0., -1., 1.)
        quad = QMatrix4x4()
        quad.translate(size.width() / dpr / 2, size.height() / dpr / 2)
        # QImage upload rows start at the top, unlike the panel FBO textures.
        quad.scale(size.width() / dpr / 2, size.height() / dpr / 2)
        self.blitter.blit(self.backdrop_cache["texture"].textureId(), size, projection * quad)
        painter.endNativePainting()

    def paintGL(self):
        self.input_frame_requested = False
        self.paint_pending = False
        self.fallback_timer.stop()
        gl = self.context().functions()
        self.invalidate_backdrop()
        # Qt can synchronously repaint before both the new DPR and surface size agree.
        # zh_CN: Qt 可能在新像素比与画布尺寸对齐之前同步重绘。
        resizing = self.owner.zoom_commit_active and self.presented_content_texture and self.blitter.isCreated()
        if self.property("presenting") and not resizing:
            # Layout may still be pending during first exposure or a resize.
            # An empty scene is not an allocation failure or a user 2D choice.
            if all(rect.isEmpty() for rect, _ in self.owner.panels):
                return
            if not self.prepare_caches():
                if not self.cache_failure_pending:
                    self.cache_failure_pending = True
                    self.owner.cache_failure_timer.start(0)
                return
            accelerated_particles = self.particles.prepare(
                self.owner.navigation.contentHost(), self.owner.content_revision, self.plan[1][1],
                self.devicePixelRatioF(), self.plan[0],
                max(0, _CACHE_BUDGET_BYTES - self.static_cache_bytes()
                    - self.qml_required_bytes(self.plan[0])),
                True)
            qml_ready = True
            if _alive(self.qml_layer):
                qml_ready = self.qml_layer.prepareFrame(
                    self.context(), self.qml_source(), self.plan[0],
                    max(0, _CACHE_BUDGET_BYTES - self.static_cache_bytes()
                        - self.particles.allocatedBytes()))
                if not _alive(self) or not _alive(self.owner):
                    return
                if not self.property("presenting"):
                    self.bind_surface_target()
                    return
                if not qml_ready and self.has_presented_frame:
                    self.bind_surface_target()
                    return
                # A first/resized FBO has no previous scene. Finish its ordinary
                # panels while native QML restoration waits for the event loop.
            if (not self.blitter.isCreated() or not self.update_texture(1)
                    or not self.update_texture(0)):
                self.owner.render_failure_timer.start(0)
                return
            self.presented_content_texture = self.caches[1]["texture"].texture() if self.caches[1] else 0
            if accelerated_particles:
                revision = self.owner.content_revision
                self.presented_content_texture = self.particles.compose(
                    self.presented_content_texture, revision, self.paint_target, self.resolve_target,
                    self.owner.render_foreground)
                if revision != self.owner.content_revision and not self.particles.activeLayerCount():
                    if not self.update_texture(1):
                        self.owner.render_failure_timer.start(0)
                        return
                    self.presented_content_texture = self.caches[1]["texture"].texture() if self.caches[1] else 0
            self.finish_texture_frame()
            if qml_ready and _alive(self.qml_layer):
                texture = self.qml_layer.compose(
                    self.presented_content_texture, self.plan[1][1],
                    self.owner.content_revision + self.particles.compositionCount())
                if not _alive(self) or not _alive(self.owner):
                    return
                if not self.property("presenting"):
                    self.bind_surface_target()
                    return
                if texture:
                    self.presented_content_texture = texture
                elif self.has_presented_frame:
                    self.bind_surface_target()
                    return
        if not self.update_backdrop():
            self.owner.render_failure_timer.start(0)
            return
        self.bind_surface_target()
        gl.glDisable(0x0C11)  # GL_SCISSOR_TEST
        gl.glColorMask(True, True, True, True)
        gl.glClearColor(0, 0, 0, 0)
        gl.glClear(0x4000)  # GL_COLOR_BUFFER_BIT
        painter = QPainter(self)
        self.draw_backdrop(painter)
        if resizing:
            painter.setWindow(self.owner.panels[0][0].united(self.owner.panels[1][0]).toAlignedRect())
        if self.property("presenting"):
            self.owner.paint(painter)
        painter.end()
        self.has_presented_frame = bool(self.property("presenting"))

    def bind_surface_target(self):
        gl = self.context().functions()
        gl.glBindFramebuffer(0x8D40, self.defaultFramebufferObject())
        gl.glViewport(0, 0, round(self.width() * self.devicePixelRatioF()),
                      round(self.height() * self.devicePixelRatioF()))


class GallerySpatialController(QObject):
    def __init__(self, window, navigation):
        super().__init__(window)
        self.setObjectName("gallerySpatialController")
        self.window = window
        self.navigation = navigation
        self.session = getattr(window, "_spatial_session", None)
        activated = True
        if self.session is None:
            self.session = SpatialSession(window, self)
            activated = self.session.activate()
        self.settings = gallery_settings()
        self.canvas = None
        self.capture = self.content_capture = None
        self.reset_revisions()
        self.synthetic_pass_pending = False
        self.backdrop = QPixmap()
        self.backdrop_dirty = True
        self.renderer_initialized = False
        self.renderer_ready = self.renderer_failed = False
        self.renderer_name = ""
        self.progress = 0.
        self.zoom_commit_active = False
        self.pointer = QPointF()
        self.target = False
        self.top = False
        self.panels = [(QRectF(), QTransform()), (QRectF(), QTransform())]
        self.forwarding = False
        self.filtering = False
        self.grabbed = self.hovered = None
        self.hover_path = []
        self.press_position = QPoint()
        self.manipulation = [QDeadlineTimer(), QDeadlineTimer()]
        self.native_popup_anchors = {}
        self._direct_composition_required = False
        self._composing_requirements = False
        self._qml_failed_page = None
        self._qml_texture_failure = ""
        self._native_background = navigation.testAttribute(Qt.WA_NoSystemBackground)
        # A public FluentWidget supplies inherited semantic tokens and theme changes.
        self.tokens = _SceneTheme(window)
        self.tokens.hide()
        self.motion = QVariantAnimation(self)
        self.motion.setObjectName("galleryAssemblyAnimation")
        self.motion.setEasingCurve(QEasingCurve.InOutCubic)
        self.motion.valueChanged.connect(self._advance)
        self.motion.finished.connect(self.settle)
        self.pointer_motion = QVariantAnimation(self)
        self.pointer_motion.setObjectName("galleryPointerAnimation")
        self.pointer_motion.setDuration(180)
        self.pointer_motion.setEasingCurve(QEasingCurve.OutCubic)
        self.pointer_motion.valueChanged.connect(self._tilt)
        self._composition_resume_timer = QTimer(self)
        self._composition_resume_timer.setSingleShot(True)
        self._composition_resume_timer.timeout.connect(self._resume_content_presentation)
        self.zoom_refresh = QTimer(self)
        self.zoom_refresh.setSingleShot(True)
        self.zoom_refresh.timeout.connect(self._refresh_zoom)
        self.sync_timer = QTimer(self)
        self.sync_timer.setSingleShot(True)
        self.sync_timer.timeout.connect(self.sync)
        self.check_timer = QTimer(self)
        self.check_timer.setSingleShot(True)
        self.check_timer.timeout.connect(self.check_renderer)
        self.renderer_timeout = QTimer(self)
        self.renderer_timeout.setSingleShot(True)
        self.renderer_timeout.setInterval(5000)
        self.renderer_timeout.timeout.connect(self.initialization_timed_out)
        self.cache_failure_timer = QTimer(self)
        self.cache_failure_timer.setSingleShot(True)
        self.cache_failure_timer.timeout.connect(self.release_oversized_presentation)
        self.render_failure_timer = QTimer(self)
        self.render_failure_timer.setSingleShot(True)
        self.render_failure_timer.timeout.connect(self.rendering_failed)
        self._composition_observer = _DirectCompositionObserver(self)
        shared_connections = [
            self.navigation.contentHost().currentIndexChanged.connect(self.sync_content_capabilities),
            self.settings.spatialModeEnabledChanged.connect(self.apply_mode),
            self.settings.themeModeChanged.connect(self.refresh),
            self.settings.accentColorChanged.connect(self.refresh),
            self.settings.windowEffectChanged.connect(self.refresh),
            fluentqt.motion_policy().modeChanged.connect(self.refresh),
        ]
        if _alive(self.session):
            shared_connections.append(self.session.activeChanged.connect(self._session_active_changed))
        if isinstance(window, fluentqt.Window):
            shared_connections.append(window.backdropStateChanged.connect(self._backdrop_state_changed))
        # PySide 6.2 can retain Python slots after their QObject receiver dies.
        # Capture connection handles, not the controller, and disconnect senders
        # which outlive the window before its child timers are destroyed.
        def disconnect_shared_settings(*_args):
            for connection in shared_connections:
                QObject.disconnect(connection)
        self.destroyed.connect(disconnect_shared_settings)
        roots = (weakref.ref(navigation), weakref.ref(navigation.contentHost()))
        def clear_presentation_roots(*_args):
            for root_ref in roots:
                root = root_ref()
                if _alive(root):
                    root.setProperty(_PRESENTATION_TRANSFORM, None)
        self.destroyed.connect(clear_presentation_roots)
        self.tokens.changed.connect(self.refresh, Qt.QueuedConnection)
        self.settings.spatial_available = False
        self.settings.spatial_availability_pending = True
        self.settings.spatialAvailabilityChanged.emit()
        if not activated or not self._session_active():
            self.disable("Spatial could not activate. Using the 2D Gallery.")
            return
        reason = _session_unavailable_reason()
        if reason:
            self.disable(reason)
            return
        self.apply_mode(self.settings.spatial_mode_enabled)

    def _session_active(self):
        return _alive(self.session) and self.session.isActive()

    def _current_page(self):
        if not _alive(self.navigation):
            return None
        host = self.navigation.contentHost()
        return host.pageWidget(host.currentIndex())

    @staticmethod
    def _qml_views(page):
        if not QML_BRIDGE_AVAILABLE or not _alive(page):
            return []
        from fluentqt.qmlbridge import QmlView
        return ([page] if isinstance(page, QmlView) else []) + page.findChildren(QmlView)

    def _content_requires_direct_composition(self):
        if not _alive(self.window) or not _alive(self.navigation):
            return False
        page = self._current_page()
        if not _alive(page):
            return False
        # Only the selected page participates. A pending load can request this
        # before its placeholder reveals the view; cached pages cannot pause it.
        return any(widget.property(_DIRECT_COMPOSITION_REQUIRED)
                   for widget in (page, *page.findChildren(QWidget)))

    def _suspend_direct_composition(self):
        self.renderer_timeout.stop()
        self.target = False
        self.motion.stop()
        self.pointer_motion.stop()
        self.pointer = QPointF()
        self.progress = 0.
        self.publish_presentation_transforms(False)
        self.set_filtering(False)
        self.window.setProperty("gallerySpatialEnabled", False)
        if _alive(self.canvas):
            self.canvas.setProperty("presenting", False)
            self.canvas.setProperty("galleryDepthProgress", 0.)
            self.canvas.hide()
            self.canvas.clear_frame_caches()
        # QQuickWidget cannot be captured through an ancestor QGraphicsEffect.
        # Remove the effects synchronously, before a newly requested scene loads.
        if _alive(self.content_capture):
            self.content_capture.invalidated = None
            self.navigation.contentHost().setGraphicsEffect(None)
        if _alive(self.capture):
            self.capture.invalidated = None
            self.navigation.setGraphicsEffect(None)
        self.capture = self.content_capture = None
        self.navigation.setAttribute(Qt.WA_NoSystemBackground, self._native_background)
        self.reset_revisions()
        self.backdrop = QPixmap()
        self.backdrop_dirty = True
        self.grabbed = self.hovered = None
        self.hover_path = []
        self.press_position = QPoint()
        self.manipulation = [QDeadlineTimer(), QDeadlineTimer()]
        self.navigation.update()
        self.window.update()

    def sync_content_capabilities(self, *_unused):
        if not _alive(self.window) or not _alive(self.navigation):
            return
        if self._composing_requirements:
            self._composition_resume_timer.start(0)
        else:
            self.apply_mode(self.settings.spatial_mode_enabled)

    def composition_requirement_changed(self, widget, property_changed):
        page = self._current_page()
        if property_changed and (not _alive(page)
                                 or (page != widget and not page.isAncestorOf(widget))):
            return
        if (property_changed and widget.property(_DIRECT_COMPOSITION_REQUIRED)
                and not self._composing_requirements):
            # Remove capture effects before Quick creates or restores its native scene.
            self.sync_content_capabilities()
        elif not self._composition_resume_timer.isActive():
            self._composition_resume_timer.start(0)

    def _resume_content_presentation(self):
        if not _alive(self.window) or not _alive(self.navigation):
            return
        self.apply_mode(self.settings.spatial_mode_enabled)

    @Slot(bool)
    def _session_active_changed(self, active):
        if not active and _alive(self.window):
            self.disable("Spatial is inactive. Using the 2D Gallery.")

    def set_filtering(self, active):
        if self.filtering == active:
            return
        self.filtering = active
        app = QApplication.instance()
        if active:
            app.installEventFilter(self)
        else:
            app.removeEventFilter(self)

    def ensure_renderer(self):
        if not self._session_active():
            self.disable("Spatial is inactive. Using the 2D Gallery.")
            return
        if self.renderer_failed:
            return
        if not _alive(self.canvas):
            use_rhi = _RhiSurface.isPreferred()
            reason = QApplication.instance().property("fluentqtGalleryGraphicsBackendFailure")
            if not reason:
                reason = _RhiSurface.preflightFailure() if use_rhi else _unavailable_reason()
                if use_rhi and reason:
                    allow_opengl = True
                    if QML_BRIDGE_AVAILABLE:
                        from fluentqt.qmlbridge import QmlSession
                        allow_opengl = QmlSession.isGraphicsApiCompatible(QmlSession.GraphicsApi.OpenGL)
                    if allow_opengl:
                        use_rhi = False
                        reason = _unavailable_reason()
            if reason:
                self.disable(reason)
                return
            self.canvas = (_RhiSurface if use_rhi else _Surface)(self, self.window)
            self.canvas.lower()
            self.navigation.setMouseTracking(True)
            self.window.setMouseTracking(True)
        self.set_filtering(True)
        self.canvas.setGeometry(QRect(self.navigation.mapTo(self.window, QPoint()), self.navigation.size()))
        # Showing the native child may paint it synchronously.
        self._prepare_backdrop()
        self.canvas.show()
        self.sync()
        self.start_presentation()

    def queue_check(self):
        self.check_timer.start(0)

    @Slot()
    def context_lost(self):
        self.renderer_initialized = self.renderer_ready = False
        self.queue_check()

    def can_initialize_renderer(self):
        handle = self.window.window().windowHandle()
        return (not self._direct_composition_required and self._session_active()
                and self.settings.spatial_mode_enabled and _alive(self.canvas)
                and self.canvas.isVisible() and not self.canvas.size().isEmpty()
                and handle is not None and handle.isExposed())

    @Slot()
    def initialization_timed_out(self):
        self.check_renderer()
        if not self.renderer_ready and self.can_initialize_renderer():
            self.disable("3D could not start. Using the 2D Gallery.")

    @Slot()
    def check_renderer(self):
        if not self._session_active():
            self.disable("Spatial is inactive. Using the 2D Gallery.")
            return
        if self.renderer_failed or self.renderer_ready or not _alive(self.canvas):
            return
        if not self.can_initialize_renderer():
            self.renderer_timeout.stop()
            return
        # An uninitialized surface is pending, including zero-sized/hidden startup.
        if not self.renderer_timeout.isActive():
            self.renderer_timeout.start()
        if not self.renderer_initialized:
            return
        if isinstance(self.canvas, _RhiSurface):
            if not self.canvas.isReady():
                self.disable("3D could not start. Using the 2D Gallery.")
                return
            self.renderer_name = self.canvas.rendererName()
        else:
            if not self.canvas.isValid() or not self.canvas.blitter.isCreated():
                self.disable("3D could not start. Using the 2D Gallery.")
                return
            self.canvas.makeCurrent()
            self.renderer_name = _renderer(self.canvas.context())
            self.canvas.doneCurrent()
        if _software(self.renderer_name):
            self.disable("Hardware acceleration is unavailable. Using the 2D Gallery.")
            return
        self.renderer_ready = True
        self.renderer_timeout.stop()
        self.settings.set_spatial_availability(True)
        self.start_presentation()

    @Slot()
    def start_presentation(self):
        if not self._session_active():
            self.disable("Spatial is inactive. Using the 2D Gallery.")
            return
        if (self._direct_composition_required or not self.renderer_ready
                or not self.settings.spatial_mode_enabled
                or fluentqt.current_motion_mode() != fluentqt.MotionMode.Full
                or fluentqt.current_theme() == fluentqt.Theme.HighContrast
                or self.window._splash is not None
                or self.window._dismissal_splash is not None):
            return
        if self.capture is not None:
            if not self.canvas.property("presenting"):
                self.apply_mode(True)
            return
        self.navigation.setAttribute(Qt.WA_NoSystemBackground)
        self.content_capture = _Capture(self._capture_content, self, self.navigation.contentHost())
        self.navigation.contentHost().setGraphicsEffect(self.content_capture)
        self.capture = _Capture(self._capture_navigation, self, self.navigation)
        self.navigation.setGraphicsEffect(self.capture)
        self.apply_mode(self.settings.spatial_mode_enabled)

    def mark_dirty(self, navigation, dirty=None):
        """Retire a panel texture; ``dirty`` is panel-local, empty means all of it."""
        (self.navigation_damage if navigation else self.content_damage).add(dirty)
        if navigation:
            self.navigation_revision += 1
        else:
            self.content_revision += 1

    def reset_revisions(self):
        self.navigation_revision = self.content_revision = 0
        self.navigation_damage = _PanelDamage()
        self.content_damage = _PanelDamage()

    def _capture_content(self, dirty=None):
        self.mark_dirty(False, dirty)
        if _alive(self.canvas):
            self.canvas.request_frame(in_paint_pass=True)

    def request_backing_store_pass(self):
        """Raster-dirty a navigation pixel so a backing-store pass reaches the surface."""
        self.synthetic_pass_pending = True
        self.navigation.update(QRect(0, 0, 1, 1))

    def has_nested_effects(self, navigation, area):
        root = self.navigation if navigation else self.navigation.contentHost()
        for child in root.findChildren(QWidget):
            effect = child.graphicsEffect()
            if (effect is not None and effect.isEnabled()
                    and effect is not self.capture and effect is not self.content_capture
                    and child.isVisibleTo(root)
                    and QRect(child.mapTo(root, QPoint()), child.size()).intersects(area)):
                return True
        return False

    @Slot()
    def report_slow_rendering(self):
        if _alive(self.canvas) and self.canvas.property("presenting"):
            fluentqt.Toast.showToast(
                self.window,
                "3D is running slowly on this device. Turn off 3D Gallery in Settings for smoother scrolling.",
                fluentqt.Toast.Severity.Warning,
                6000,
            )

    def _capture_navigation(self, dirty=None):
        # The pixel dirtied only to bring a backing-store pass to the surface is not content.
        synthetic = (self.synthetic_pass_pending and dirty is not None and not dirty.isEmpty()
                     and _SYNTHETIC_PASS_RECT.contains(dirty.boundingRect()))
        self.synthetic_pass_pending = False
        if synthetic:
            if _alive(self.canvas):
                self.canvas.request_frame(in_paint_pass=True)
            return
        # The content host is a descendant of the navigation view, so Qt reports
        # every change here. Attribute it by region instead of retiring both.
        self.layout()
        host = self.navigation.contentHost()
        content = QRect(host.mapTo(self.navigation, QPoint()), host.size())
        # A panel at revision zero was never captured; its first capture is whole.
        if (dirty is None or dirty.isEmpty() or not self.navigation_revision
                or not self.content_revision):
            self.mark_dirty(True)
            self.mark_dirty(False)
        else:
            navigation = self.panels[0][0].toAlignedRect()
            navigation_dirty = dirty.intersected(navigation)
            content_dirty = dirty.intersected(content)
            if not navigation_dirty.isEmpty():
                self.mark_dirty(True, navigation_dirty.translated(-navigation.topLeft()))
            if not content_dirty.isEmpty():
                self.mark_dirty(False, content_dirty.translated(-content.topLeft()))
        if _alive(self.canvas):
            self.canvas.request_frame(in_paint_pass=True)

    def render_widgets(self, painter, navigation, region):
        # Widgets paint directly into the GPU cache. Suppress the other panel's effect
        # during this pass so a floating drawer never becomes part of the content.
        capture = self.capture if navigation else self.content_capture
        widget = self.navigation if navigation else self.navigation.contentHost()
        self.capture.composing = self.content_capture.composing = True
        capture.rendering = True
        capture.render_origin = region.boundingRect().topLeft()
        try:
            widget.render(painter, QPoint(), region, QWidget.DrawChildren)
        finally:
            capture.rendering = False
            capture.render_origin = QPoint()
            self.capture.composing = self.content_capture.composing = False

    def render_foreground(self, painter, widget, region):
        previous = (self.capture.composing, self.capture.rendering,
                    self.content_capture.composing, self.content_capture.rendering)
        self.capture.composing = self.content_capture.composing = True
        self.capture.rendering = self.content_capture.rendering = True
        try:
            widget.render(painter, region.boundingRect().topLeft(), region, QWidget.DrawChildren)
        finally:
            (self.capture.composing, self.capture.rendering,
             self.content_capture.composing, self.content_capture.rendering) = previous

    @Slot()
    def release_oversized_presentation(self):
        # Resource pressure can recover; keep the GPU available for another attempt.
        self.settings.set_spatial_mode_enabled(False)
        self.settle()

    @Slot()
    def release_slow_presentation(self):
        # The renderer works, but every presented change stalls the window. Return to
        # 2D as after a cache limit; turning 3D on again is honored for this surface.
        # Rendering-contract tests keep 3D on hosts whose presentation is slow.
        application = QGuiApplication.instance()
        if (not _alive(self.window) or not self.settings.spatial_mode_enabled
                or (application is not None and application.property("fluentqtGalleryKeepSlowPresentation"))):
            return
        self.release_oversized_presentation()
        fluentqt.Toast.showToast(
            self.window,
            "3D presentation is too slow on this device, so the Gallery switched to 2D. "
            "You can turn 3D Gallery on again in Settings.",
            fluentqt.Toast.Severity.Warning,
            6000,
        )

    @Slot()
    def rendering_failed(self):
        self.disable("3D rendering is unavailable. Using the 2D Gallery.")

    @Slot(object, str)
    def qml_rendering_failed(self, page, message):
        try:
            if not _alive(self.window) or not _alive(self.navigation) or not _alive(page):
                return
            self._qml_failed_page = page
            self._qml_texture_failure = message
            self.apply_mode(self.settings.spatial_mode_enabled)
        finally:
            if _alive(self.canvas):
                self.canvas.setProperty(_QML_FAILURE_PENDING, False)

    def disable(self, reason):
        self.publish_presentation_transforms(False)
        if self.renderer_failed:
            return
        self.renderer_failed = True
        self.renderer_timeout.stop()
        self.set_filtering(False)
        self.renderer_ready = self.target = False
        self.motion.stop()
        self.pointer_motion.stop()
        self.progress = 0.
        self.pointer = QPointF()
        if _alive(self.content_capture):
            self.content_capture.invalidated = None
            self.navigation.contentHost().setGraphicsEffect(None)
        if _alive(self.capture):
            self.capture.invalidated = None
            self.navigation.setGraphicsEffect(None)
        self.capture = self.content_capture = None
        if isinstance(self.canvas, _Surface) and _alive(self.canvas.qml_layer):
            self.canvas.qml_layer.release()
        self.reset_revisions()
        self.backdrop = QPixmap()
        self.grabbed = self.hovered = None
        self.hover_path = []
        self.press_position = QPoint()
        self.manipulation = [QDeadlineTimer(), QDeadlineTimer()]
        if _alive(self.canvas):
            self.canvas.clear_frame_caches()
            self.canvas.hide()
            self.canvas.deleteLater()
        self.canvas = None
        self.navigation.setAttribute(Qt.WA_NoSystemBackground, self._native_background)
        self.window.setProperty("gallerySpatialEnabled", False)
        self.settings.set_spatial_availability(False, reason)
        self.navigation.update()
        self.window.update()

    @staticmethod
    def is_native_overlay(widget):
        return (bool(widget.property("_fluent_qt_overlay_surface"))
                or "Scrim" in widget.metaObject().className()
                or widget.objectName() == "GalleryIntroTour.Scrim")

    def first_overlay(self):
        for child in self.window.window().children():
            if (isinstance(child, QWidget) and child.isVisible() and not child.isWindow()
                    and self.is_native_overlay(child)):
                return child
        return None

    def native_overlay_at(self, global_pos):
        if not self.first_overlay():
            return False
        # Native hit testing respects masks and skips mouse-transparent dim-only scrims.
        top = self.window.window()
        hit = top.childAt(top.mapFromGlobal(global_pos))
        while hit and hit != top:
            if self.is_native_overlay(hit):
                return True
            hit = hit.parentWidget()
        return False

    def raise_presentation(self):
        overlay = self.first_overlay()
        if overlay and overlay.parentWidget() == self.canvas.parentWidget():
            self.canvas.stackUnder(overlay)
        else:
            self.canvas.raise_()

    @Slot()
    def refresh(self, *args):
        self.backdrop_dirty = True
        # The new material and its widget textures must use the same theme.
        self.mark_dirty(True)
        self.mark_dirty(False)
        if fluentqt.current_theme() == fluentqt.Theme.HighContrast:
            self.settings.set_spatial_mode_enabled(False)
        self.apply_mode(self.settings.spatial_mode_enabled)

    @Slot()
    def _backdrop_state_changed(self):
        # Native material removal must see the new opaque GPU background before
        # the later Gallery Settings notification. Do not restart 3D motion.
        self.backdrop_dirty = True
        self.mark_dirty(True)
        self.mark_dirty(False)
        self.sync()

    @Slot(bool)
    def apply_mode(self, enabled):
        if not _alive(self.window) or not _alive(self.navigation) or self._composing_requirements:
            return
        if not self._session_active():
            self.disable("Spatial is inactive. Using the 2D Gallery.")
            return
        requested = enabled
        enabled = (enabled and fluentqt.current_motion_mode() == fluentqt.MotionMode.Full
                   and fluentqt.current_theme() != fluentqt.Theme.HighContrast)
        self._composing_requirements = True
        try:
            page = self._current_page()
            views = self._qml_views(page)
            has_qml_scene = any(view.status() == view.Status.Loading
                                or _alive(view.rootObject())
                                or view.property(_DIRECT_COMPOSITION_REQUIRED)
                                for view in views if _alive(view))
            if not requested:
                self._qml_failed_page = None
                self._qml_texture_failure = ""
            if enabled and has_qml_scene and not _alive(self.canvas) and not self.renderer_failed:
                # Initialize GL without captures; native Quick must surrender
                # composition before the ancestor effects can be installed.
                self._direct_composition_required = True
                self.ensure_renderer()
            layer = (self.canvas.qml_layer if isinstance(self.canvas, _Surface)
                     and _alive(self.canvas) else None)
            if not enabled and _alive(layer) and layer.statistics().get("views", 0):
                self._suspend_direct_composition()
                layer.release()
                self._direct_composition_required = self._content_requires_direct_composition()
                return
            adapted = True
            if enabled and has_qml_scene:
                adapted = _alive(layer) and self._qml_failed_page != page
                if adapted:
                    layer.setRootWidget(page)
                    adapted = layer.synchronize()
            elif _alive(layer):
                layer.setRootWidget(page)
            self._direct_composition_required = (not adapted
                                                 or self._content_requires_direct_composition())
            if self._direct_composition_required:
                self._suspend_direct_composition()
                # Keep the request while loading: Ready will migrate the same
                # scene and notify the observer, allowing presentation to resume.
                pending = any(view.status() == view.Status.Loading
                              or (view.isTextureRenderingEnabled()
                                  and view.status() == view.Status.Unloaded)
                              for view in views if _alive(view))
                if _alive(layer) and not pending:
                    layer.release()
                return
        finally:
            self._composing_requirements = False
        if enabled and (not _alive(self.capture) or not self.renderer_ready):
            self.ensure_renderer()
            return
        if not _alive(self.capture):
            self.renderer_timeout.stop()
            if _alive(self.canvas):
                self.canvas.hide()
            self.set_filtering(False)
            return
        if enabled:
            if not self.capture.isEnabled():
                leaf = self.navigation if self.navigation.underMouse() else None
                for candidate in self.navigation.findChildren(QWidget):
                    if candidate.underMouse() and (leaf is None or leaf.isAncestorOf(candidate)):
                        leaf = candidate
                self.hovered, self.hover_path = leaf, []
                while _alive(leaf):
                    self.hover_path.append(leaf)
                    if leaf is self.navigation:
                        break
                    leaf = leaf.parentWidget()
            self.set_filtering(True)
            self.layout()
            self.canvas.show()
            self.navigation.setAttribute(Qt.WA_NoSystemBackground)
        self.motion.stop()
        self.pointer_motion.stop()
        self.pointer = QPointF()
        self.target = (enabled and self.renderer_ready
                       and fluentqt.current_motion_mode() == fluentqt.MotionMode.Full
                       and fluentqt.current_theme() != fluentqt.Theme.HighContrast)
        self.window.setProperty("gallerySpatialEnabled", self.target)
        target = 1. if self.target else 0.
        if (not self.window.isVisible() or abs(self.progress - target) < .001
                or fluentqt.current_motion_mode() != fluentqt.MotionMode.Full):
            self.settle()
            return
        self.content_capture.setEnabled(True)
        self.capture.setEnabled(True)
        self.canvas.setProperty("presenting", True)
        self.raise_presentation()
        self.sync()
        self.motion.setDuration(max(1, round(420 * abs(target - self.progress))))
        self.motion.setStartValue(self.progress)
        self.motion.setEndValue(target)
        self.motion.start()

    @Slot()
    def settle(self):
        self.motion.stop()
        self.pointer_motion.stop()
        self.pointer = QPointF()
        self.progress = 1. if self.target else 0.
        if not _alive(self.capture):
            return
        self.content_capture.setEnabled(self.target)
        self.capture.setEnabled(self.target)
        self.canvas.setProperty("presenting", self.target)
        if self.target:
            self.navigation.setAttribute(Qt.WA_NoSystemBackground)
            self.raise_presentation()
        else:
            self.publish_presentation_transforms(False)
            self.navigation.setAttribute(Qt.WA_NoSystemBackground, self._native_background)
            self.canvas.hide()
            self.canvas.clear_frame_caches()
            self.set_filtering(False)
            self.canvas.setProperty("galleryDepthProgress", 0.)
            self.zoom_commit_active = False
            self.reset_revisions()
            self.backdrop = QPixmap()
            self.backdrop_dirty = True
            self.grabbed = self.hovered = None
            self.hover_path = []
            for intent in self.manipulation:
                intent.setRemainingTime(0)
        self.sync()
        self.navigation.update()
        self.window.update()

    def _advance(self, value):
        self.progress = value
        self.sync()

    def _tilt(self, value):
        self.pointer = value
        self.sync()

    def follow_pointer(self, tilt):
        if self.pointer_motion.state() == QAbstractAnimation.Running:
            self.pointer_motion.setEndValue(tilt)
        elif QLineF(self.pointer, tilt).length() > .001:
            self.pointer_motion.setStartValue(self.pointer)
            self.pointer_motion.setEndValue(tilt)
            self.pointer_motion.start()

    def project(self, rect, angle, navigation):
        if rect.isEmpty() or self.progress == 0:
            return QTransform()
        camera = max(1400., max(rect.width(), rect.height()) * 6.)
        rotation = QMatrix4x4()
        rotation.rotate(((angle if self.top else 0) + self.pointer.y()) * self.progress, 1, 0, 0)
        rotation.rotate(((0 if self.top else angle) + self.pointer.x()) * self.progress, 0, 1, 0)
        original = QPolygonF([rect.topLeft(), rect.topRight(), rect.bottomRight(), rect.bottomLeft()])
        projected = QPolygonF()
        for corner in original:
            p = rotation.map(QVector3D(corner.x() - rect.center().x(), corner.y() - rect.center().y(), 0))
            scale = camera / (camera - p.z())
            projected.append(QPointF(p.x() * scale, p.y() * scale))
        horizontal = ((5. if self.top else min(3., rect.width() * 6. / rect.height()))
                      if navigation else 6.) * self.progress
        vertical = (min(.5, rect.height() * 5. / rect.width())
                    if navigation and self.top else 6.) * self.progress
        available = rect.adjusted(horizontal, vertical, -horizontal, -vertical)
        bounds = projected.boundingRect()
        fit = min(available.width() / bounds.width(), available.height() / bounds.height())
        points = QPolygonF([available.center() + (p - bounds.center()) * fit for p in projected])
        transform = QTransform()
        QTransform.quadToQuad(original, points, transform)
        return transform

    def is_presenting(self):
        return (self.target and self.renderer_ready and self.motion.state() == QAbstractAnimation.Stopped
                and _alive(self.window) and _alive(self.navigation)
                and _alive(self.canvas) and self.canvas.isVisible() and self.canvas.property("presenting")
                and fluentqt.current_motion_mode() == fluentqt.MotionMode.Full
                and fluentqt.current_theme() != fluentqt.Theme.HighContrast)

    def set_zoom_commit_active(self, active):
        if active:
            self.zoom_refresh.stop()
            self.zoom_commit_active = isinstance(self.canvas, _Surface) and self.is_presenting()
        elif self.zoom_commit_active:
            # Present one frame at the corrected canvas size before rebuilding the textures.
            # zh_CN: 画布尺寸对齐后先呈现一帧，再重建纹理。
            screen = self.canvas.screen() if _alive(self.canvas) else None
            rate = screen.refreshRate() if screen and screen.refreshRate() > 0 else 60
            self.zoom_refresh.start(round(1000 / rate))

    @Slot()
    def _refresh_zoom(self):
        if not self.zoom_commit_active:
            return
        self.zoom_commit_active = False
        if _alive(self.window) and _alive(self.navigation) and _alive(self.canvas):
            self.sync_timer.stop()
            self.mark_dirty(True)
            self.mark_dirty(False)
            self.sync()

    def layout(self):
        if self.zoom_commit_active:
            return
        nav = self.navigation
        self.top = nav.effectiveDisplayMode() == fluentqt.NavigationView.DisplayMode.Top
        content = QRectF(nav.contentHost().geometry())
        width = max((w.geometry().right() + 1 for w in (
            nav.headerChromeWidget(), nav.mainChromeWidget(), nav.footerChromeWidget()
        ) if w and not w.isHidden()), default=0)
        navigation = (QRectF(0, 0, nav.width(), content.top()) if self.top
                      else QRectF(0, 0, width, nav.height()))
        angle = 3. if self.top else 5.
        self.panels = [(navigation, self.project(navigation, angle, True)),
                       (content, self.project(content, -angle, False))]

    def _prepare_backdrop(self):
        if not _alive(self.canvas):
            return
        bounds = QRect(self.navigation.mapTo(self.window, QPoint()), self.navigation.size())
        self.backdrop_dirty |= self.canvas.geometry() != bounds
        self.backdrop_dirty |= (not self.backdrop.isNull()
                                and self.backdrop.devicePixelRatioF() != self.window.devicePixelRatioF())
        self.canvas.setGeometry(bounds)
        # The visible GL surface needs the window material during splash fade-out,
        # before it starts presenting the projected panels.
        if self.backdrop_dirty:
            self.backdrop_dirty = False
            self.backdrop = QPixmap()
            if self.window.backdropState().surfaceMode != fluentqt.BackdropSurfaceMode.CompositedTransparent:
                dpr = self.window.devicePixelRatioF()
                self.backdrop = QPixmap(bounds.size() * dpr)
                set_render_target_device_pixel_ratio(self.backdrop, dpr)
                self.backdrop.fill(Qt.transparent)
                painter = QPainter(self.backdrop)
                apply_render_target_scale(painter, dpr)
                painter.translate(-bounds.topLeft())
                # The backdrop excludes both panels; rendering it is not a panel change.
                captures = [capture for capture in (self.capture, self.content_capture)
                            if capture is not None]
                previous = [capture.composing for capture in captures]
                for capture in captures:
                    capture.composing = True
                try:
                    self.window.render(painter, QPoint(), QRegion(), QWidget.RenderFlags())
                finally:
                    for capture, composing in zip(captures, previous):
                        capture.composing = composing
                painter.end()
                self.backdrop.setDevicePixelRatio(dpr)

    @Slot()
    def sync(self):
        if not _alive(self.canvas) or self.canvas.isHidden():
            return
        self._prepare_backdrop()
        if not self.canvas.property("presenting"):
            self.canvas.request_frame()
            return
        self.layout()
        self.publish_presentation_transforms(True)
        self.canvas.setProperty("galleryRotationAxis", "X" if self.top else "Y")
        self.canvas.setProperty("galleryNavigationRotation", (3. if self.top else 5.) * self.progress)
        self.canvas.setProperty("galleryContentRotation", -(3. if self.top else 5.) * self.progress)
        self.canvas.setProperty("galleryPointerTilt", self.pointer)
        self.canvas.setProperty("galleryDepthProgress", self.progress)
        self.canvas.request_frame()

    def publish_presentation_transforms(self, enabled):
        if not _alive(self.navigation):
            return
        host = self.navigation.contentHost()
        if enabled:
            origin = host.mapTo(self.navigation, QPoint())
            transform = (QTransform.fromTranslate(origin.x(), origin.y()) * self.panels[1][1]
                         * QTransform.fromTranslate(-origin.x(), -origin.y()))
            self.navigation.setProperty(_PRESENTATION_TRANSFORM, self.panels[0][1])
            host.setProperty(_PRESENTATION_TRANSFORM, transform)
        else:
            self.navigation.setProperty(_PRESENTATION_TRANSFORM, None)
            host.setProperty(_PRESENTATION_TRANSFORM, None)
        for key, (popup, source, point, offset) in list(self.native_popup_anchors.items()):
            if not _alive(popup):
                self.native_popup_anchors.pop(key, None)
                continue
            if (not _alive(source) or not popup.isVisible()
                    or source.window() != self.window.window()):
                continue
            presented = (self.window.mapToGlobal(self.projected_position(source, point))
                         if enabled else source.mapToGlobal(point))
            position = presented + offset
            screen = QGuiApplication.screenAt(presented) or popup.screen()
            if screen:
                position = clamp_popup_position(popup, position, screen)
            was_forwarding = self.forwarding
            self.forwarding = True
            try:
                popup.move(position)
            finally:
                self.forwarding = was_forwarding

    def _settle_native_popup_offset(self, key):
        if not _alive(self):
            return
        entry = self.native_popup_anchors.get(key)
        if not entry:
            return
        popup, source, point, _offset = entry
        if not _alive(popup) or not _alive(source) or not popup.isVisible():
            return
        presented = self.window.mapToGlobal(self.projected_position(source, point))
        self.native_popup_anchors[key] = (popup, source, point, popup.pos() - presented)

    def paint(self, painter):
        if not self.navigation_revision:
            return
        painter.setRenderHints(QPainter.Antialiasing | QPainter.SmoothPixmapTransform)
        colors = self.tokens.theme_tokens().colors
        dark = fluentqt.theme_uses_dark_appearance(fluentqt.current_theme())
        for index in (1, 0):
            rect, transform = self.panels[index]
            if rect.isEmpty():
                continue
            body = rect.adjusted(.5, .5, -.5, -.5)
            path = QPainterPath()
            path.addRoundedRect(body, 12, 12)
            painter.save()
            if self.progress > 0:
                painter.setClipRect(self.panels[0][0].united(self.panels[1][0]).adjusted(1, 1, -1, -1))
            painter.setTransform(transform)
            shadow = QPainterPath()
            shadow.addRect(body.adjusted(-20, -20, 20, 24))
            shadow.addPath(path)
            shadow.setFillRule(Qt.OddEvenFill)
            painter.save()
            painter.setClipPath(shadow, Qt.IntersectClip)
            painter.setPen(Qt.NoPen)
            for spread in range(10, 0, -1):
                painter.setBrush(QColor(0, 0, 0, round((1.5 if index == 0 else 2.2) * self.progress)))
                painter.drawRoundedRect(body.adjusted(-spread, -spread + 3, spread, spread + 3), 12 + spread, 12 + spread)
            painter.restore()
            # Use the sampler's single projected boundary for widget coverage,
            # material and reflection instead of independently rasterized edges.
            self.canvas.draw_texture(painter, index, colors, dark)
            painter.restore()

    def in_content(self, widget):
        host = self.navigation.contentHost()
        return widget == host or host.isAncestorOf(widget)

    def projected_position(self, widget, point):
        nav = self.navigation
        if _alive(self.capture) and self.capture.isEnabled() and (widget == nav or nav.isAncestorOf(widget)):
            local = widget.mapTo(nav, point)
            panel = 1 if self.in_content(widget) else 0
            return self.panels[panel][1].map(QPointF(local)).toPoint() + nav.mapTo(self.window, QPoint())
        return widget.mapTo(self.window, point)

    def hover(self, target, source):
        next_path = []
        widget = target
        while _alive(widget):
            next_path.append(widget)
            if widget is self.navigation:
                break
            widget = widget.parentWidget()
        previous_source = getattr(self, "hover_source", QPoint())
        self.hover_source = QPoint(source)
        previous = self.hover_path
        leaving, entering = len(previous), len(next_path)
        while leaving and entering and previous[leaving - 1] is next_path[entering - 1]:
            leaving -= 1
            entering -= 1
        self.hovered, self.hover_path = target, next_path
        for widget in previous[:leaving]:
            if _alive(widget):
                QApplication.sendEvent(widget, QEvent(QEvent.Leave))
                if not _alive(self):
                    return
                if _alive(widget) and _alive(self.navigation) and widget.testAttribute(Qt.WA_Hover):
                    QApplication.sendEvent(widget, QHoverEvent(
                        QEvent.HoverLeave, QPointF(-1, -1), QPointF(widget.mapFrom(self.navigation, previous_source))))
                    if not _alive(self):
                        return
        for widget in reversed(next_path[:entering]):
            if _alive(widget) and _alive(self.navigation) and _alive(self.window):
                local = widget.mapFrom(self.navigation, source)
                QApplication.sendEvent(widget, QEnterEvent(
                    local, widget.mapTo(self.window, local), widget.mapToGlobal(local)))
                if not _alive(self):
                    return
                if _alive(widget) and widget.testAttribute(Qt.WA_Hover):
                    QApplication.sendEvent(widget, QHoverEvent(QEvent.HoverEnter, QPointF(local), QPointF(-1, -1)))
                    if not _alive(self):
                        return

    def _blocks_pending_qml_input(self, watched, event):
        if not (self.canvas.property(_QML_FAILURE_PENDING) and self.canvas.property("presenting")):
            return False
        nav = self.navigation

        def in_source(widget):
            return (isinstance(widget, QWidget) and _alive(widget)
                    and widget.window() == self.window.window()
                    and (widget == nav or nav.isAncestorOf(widget)))

        source = in_source(watched)
        top = watched in (self.window, self.window.window(), self.window.window().windowHandle())
        if not source and not top:
            return False
        kind = event.type()
        if kind in (QEvent.KeyPress, QEvent.KeyRelease, QEvent.ShortcutOverride, QEvent.InputMethod):
            return source or in_source(QApplication.focusWidget())
        if kind in (QEvent.MouseMove, QEvent.MouseButtonPress, QEvent.MouseButtonRelease,
                    QEvent.MouseButtonDblClick, QEvent.Wheel):
            global_pos = event.globalPosition().toPoint()
        elif kind == QEvent.ContextMenu:
            global_pos = event.globalPos()
        elif kind in (QEvent.TouchBegin, QEvent.TouchUpdate, QEvent.TouchEnd, QEvent.TouchCancel):
            if not event.points():
                return source
            global_pos = event.points()[0].globalPosition().toPoint()
        else:
            return False
        return ((source or nav.rect().contains(nav.mapFromGlobal(global_pos)))
                and not self.native_overlay_at(global_pos))

    def eventFilter(self, watched, event):
        if not _alive(self.canvas) or not _alive(self.window) or not _alive(self.navigation):
            return False
        if self._blocks_pending_qml_input(watched, event):
            event.accept()
            return True
        native_menu_show = event.type() == QEvent.Show and isinstance(watched, QMenu)
        if self.forwarding and not native_menu_show:
            return False
        kind = event.type()
        nav = self.navigation
        if (kind == QEvent.MouseMove and _alive(self.hovered) and _alive(self.capture)
                and self.capture.isEnabled() and event.buttons() == Qt.NoButton
                and watched == self.window.window().windowHandle()):
            global_pos = event.globalPosition().toPoint()
            presented = nav.mapFromGlobal(global_pos)
            target = None
            if nav.rect().contains(presented) and not self.native_overlay_at(global_pos):
                for rect, transform in self.panels:
                    source = transform.inverted()[0].map(QPointF(presented))
                    if rect.contains(source):
                        target = nav.childAt(source.toPoint())
                        break
            if target != self.hovered:
                # Clear projected hover before Qt dispatches the native QWidget
                # move and starts its tooltip timer. A later synthetic Leave
                # cancels that timer; the forwarded move cannot restart it.
                self.forwarding = True
                try:
                    self.hover(target, source.toPoint() if target is not None else QPoint())
                finally:
                    if _alive(self):
                        self.forwarding = False
                if not _alive(self) or not _alive(watched):
                    return True
        if watched == self.window and not self.renderer_ready and kind in (QEvent.Show, QEvent.UpdateRequest):
            self.queue_check()
        if not isinstance(watched, QWidget):
            return False
        mouse = kind in (QEvent.MouseMove, QEvent.MouseButtonPress, QEvent.MouseButtonRelease, QEvent.MouseButtonDblClick)
        mouse_global = _mouse_global_position(watched, event) if mouse else QPoint()
        if not _alive(self.grabbed):
            self.grabbed = None
        if kind in (QEvent.MouseMove, QEvent.Wheel) and event.buttons() == Qt.NoButton:
            self.grabbed = None
        in_source = watched == nav or nav.isAncestorOf(watched)
        if not in_source and watched != self.window and kind == QEvent.MouseButtonRelease:
            self.grabbed = None
        if watched in (self.window, nav, nav.contentHost(), nav.mainChromeWidget(), nav.footerChromeWidget(), nav.headerChromeWidget()):
            if kind in (QEvent.Resize, QEvent.Move, QEvent.Show, QEvent.LayoutRequest, QEvent.ActivationChange):
                if kind == QEvent.Resize and watched == nav and self.zoom_commit_active:
                    self.backdrop_dirty = True
                    self.canvas.setGeometry(QRect(nav.mapTo(self.window, QPoint()), nav.size()))
                if kind == QEvent.Resize and self.motion.state() == QAbstractAnimation.Running:
                    self.settle()
                if kind in (QEvent.Resize, QEvent.Move):
                    self.pointer_motion.stop()
                    self.pointer = QPointF()
                if kind == QEvent.ActivationChange:
                    self.backdrop_dirty = True
                self.sync_timer.start(0)
        if not _alive(self.capture) or not self.capture.isEnabled():
            return False
        if kind in (QEvent.MouseButtonPress, QEvent.Wheel) or (kind == QEvent.Show and (watched.isWindow() or self.first_overlay())):
            self.pointer_motion.stop()
        outside_move = (not in_source and watched != self.canvas and kind == QEvent.MouseMove
                        and (watched != self.window or not nav.rect().contains(nav.mapFromGlobal(mouse_global))))
        if (watched == self.window and kind == QEvent.Leave) or outside_move:
            self.forwarding = True
            self.hover(None, QPoint())
            self.forwarding = False
            if not self.grabbed and not self.first_overlay():
                self.follow_pointer(QPointF())
        if watched == self.window and kind in (QEvent.WindowDeactivate, QEvent.Hide):
            self.settle()
        if isinstance(watched, QMenu) and kind == QEvent.Show:
            key = id(watched)
            if key in self.native_popup_anchors:
                self.native_popup_anchors[key] = (watched, None, QPoint(), QPoint())
            declared = watched.property(_PRESENTED_MENU_SOURCE)
            source = declared if _alive(declared) else watched.parentWidget()
            # Child menus and other top-levels already have native coordinates.
            if (_alive(source) and source.window() == self.window.window()
                    and (source == nav or nav.isAncestorOf(source))):
                point = (watched.property(_PRESENTED_MENU_POINT) if declared
                         else source.mapFromGlobal(watched.pos()))
                presented = self.window.mapToGlobal(self.projected_position(source, point))
                if not declared:
                    was_forwarding = self.forwarding
                    self.forwarding = True
                    try:
                        watched.move(presented)
                    finally:
                        self.forwarding = was_forwarding
                anchors = self.native_popup_anchors
                if key not in anchors:
                    watched.destroyed.connect(lambda _=None, key=key: anchors.pop(key, None))
                anchors[key] = (watched, source, point, watched.pos() - presented)
                QTimer.singleShot(0, partial(self._settle_native_popup_offset, key))
        if watched.window() != self.window.window() or (not in_source and watched != self.window):
            return False
        if in_source and kind in (QEvent.Enter, QEvent.Leave, QEvent.HoverEnter, QEvent.HoverLeave, QEvent.HoverMove):
            return True
        wheel = kind == QEvent.Wheel
        tooltip = kind == QEvent.ToolTip
        context = kind == QEvent.ContextMenu
        if not (mouse or wheel or tooltip or context):
            return False
        # Qt's tooltip timer may have saved the same overwritten global point.
        global_pos = (mouse_global if mouse else watched.mapToGlobal(event.pos()) if tooltip
                      else event.globalPosition().toPoint() if wheel else event.globalPos())
        if self.native_overlay_at(global_pos):
            # Ignored label/card input may bubble to the host; never forward it behind the overlay.
            self.forwarding = True
            try:
                self.grabbed = None
                self.hover(None, QPoint())
            finally:
                self.forwarding = False
            return True
        presented = nav.mapFromGlobal(global_pos)
        if not in_source and not nav.rect().contains(presented):
            return False
        if (kind == QEvent.MouseMove and event.buttons() == Qt.NoButton
                and self.motion.state() != QAbstractAnimation.Running
                and not QApplication.activePopupWidget() and not self.first_overlay()):
            x = max(-1., min(1., 2. * presented.x() / max(1, nav.width()) - 1))
            y = max(-1., min(1., 2. * presented.y() / max(1, nav.height()) - 1))
            self.follow_pointer(QPointF(x * .65, -y * .45))
        hit, source = None, QPointF()
        for index, (rect, transform) in enumerate(self.panels):
            candidate = transform.inverted()[0].map(QPointF(presented))
            if rect.contains(candidate):
                hit, source = index, candidate
                break
        floating = not self.top and self.panels[0][0].right() > self.panels[1][0].left()
        if not self.grabbed and floating and hit != 0 and kind == QEvent.MouseButtonPress:
            nav.setPaneOpen(False)
            return True
        # Match Qt: retain hover during capture, then resolve the actual hit on final release.
        hover_position = source.toPoint()
        if self.grabbed:
            index = 1 if self.in_content(self.grabbed) else 0
            source = self.panels[index][1].inverted()[0].map(QPointF(presented))
        target = self.grabbed or (nav.childAt(source.toPoint()) if hit is not None else None)
        self.forwarding = True
        try:
            if not target:
                self.hover(None, QPoint())
                return True
            local = target.mapFrom(nav, source.toPoint())
            source_global = nav.mapToGlobal(source.toPoint())
            if mouse:
                self.hover(target, source.toPoint())
                if not _alive(self) or not _alive(target):
                    return True
                if kind == QEvent.MouseButtonPress:
                    self.grabbed = target
                    self.press_position = QPoint(global_pos)
                    for intent in self.manipulation:
                        intent.setRemainingTime(0)
                elif (kind == QEvent.MouseMove and self.grabbed and event.buttons() != Qt.NoButton
                      and (global_pos - self.press_position).manhattanLength() >= QApplication.startDragDistance()):
                    self.manipulation[1 if self.in_content(target) else 0].setRemainingTime(_REFINE_DELAY_MS)
                forwarded = QMouseEvent(kind, local, target.mapTo(self.window, local), source_global,
                                        event.button(), event.buttons(), event.modifiers(), event.source(), event.pointingDevice())
                # Compose the drag's source update in this frame, not a later one.
                if (event.buttons() != Qt.NoButton or event.button() != Qt.NoButton) and _alive(self.canvas):
                    self.canvas.request_frame(with_input=True)
                forwarded.setTimestamp(event.timestamp())
                QApplication.sendEvent(target, forwarded)
                if _alive(self) and kind == QEvent.MouseButtonRelease and event.buttons() == Qt.NoButton:
                    self.grabbed = None
                    for intent in self.manipulation:
                        intent.setRemainingTime(0)
                    hover_target = (nav.childAt(hover_position) if hit is not None
                                    and nav.rect().contains(presented) and not self.native_overlay_at(global_pos) else None)
                    self.hover(hover_target, hover_position)
            elif wheel:
                if not event.pixelDelta().isNull() or not event.angleDelta().isNull():
                    self.manipulation[1 if self.in_content(target) else 0].setRemainingTime(_REFINE_DELAY_MS)
                receiver = target
                while _alive(receiver):
                    forwarded = QWheelEvent(receiver.mapFromGlobal(source_global), source_global,
                                            event.pixelDelta(), event.angleDelta(), event.buttons(),
                                            event.modifiers(), event.phase(), event.inverted(), event.source())
                    forwarded.setTimestamp(event.timestamp())
                    forwarded.ignore()
                    QApplication.sendEvent(receiver, forwarded)
                    if not _alive(receiver) or forwarded.isAccepted() or receiver.isWindow() or receiver.testAttribute(Qt.WA_NoMousePropagation):
                        break
                    receiver = receiver.parentWidget()
            elif tooltip:
                QApplication.sendEvent(target, QHelpEvent(QEvent.ToolTip, local, source_global))
            else:
                QApplication.sendEvent(target, QContextMenuEvent(event.reason(), local, source_global, event.modifiers()))
        finally:
            if _alive(self):
                self.forwarding = False
        return True
