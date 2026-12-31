"""Bounded backdrop cache policy and native texture-lifetime contracts."""
import os
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

from PySide6.QtCore import QDeadlineTimer, QSizeF, Qt
from PySide6.QtGui import QImage, QPixmap
from PySide6.QtWidgets import QApplication

from fluentqt_gallery.spatial_support import SPATIAL_AVAILABLE
from fluentqt._qt_compat import delete_qobject


@unittest.skipUnless(SPATIAL_AVAILABLE, "optional Spatial binding")
class GallerySpatialBackdropTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = QApplication.instance() or QApplication([])

    def setUp(self):
        self.errors, self.old_hook = [], sys.excepthook
        sys.excepthook = lambda *error: self.errors.append(error)

    def tearDown(self):
        sys.excepthook = self.old_hook
        self.assertEqual(self.errors, [], "unhandled Qt callback error")

    def test_first_surface_show_observes_prepared_window_backdrop(self):
        import fluentqt
        from fluentqt_gallery import spatial_controller as compositor
        from fluentqt_gallery.settings import gallery_settings
        from PySide6.QtWidgets import QWidget

        class ObservedSurface(QWidget):
            def __init__(self, controller, parent):
                super().__init__(parent)
                self.controller = controller
                self.first_backdrop = None
                self.hide()

            def showEvent(self, event):
                self.first_backdrop = self.controller.backdrop.toImage()
                super().showEvent(event)

            def request_frame(self):
                pass

        fluentqt.initialize_resources()
        settings = gallery_settings()
        previous = settings.spatial_mode_enabled
        settings.set_spatial_mode_enabled(False)
        window = fluentqt.Window()
        window._splash = window._dismissal_splash = None
        try:
            window.setBackdropEffect(fluentqt.BackdropEffect.Solid)
            window.resize(800, 600)
            navigation = fluentqt.NavigationView(window)
            navigation.resize(window.size())
            with patch.object(compositor, "_session_unavailable_reason", return_value=""):
                controller = compositor.GallerySpatialController(window, navigation)
            surface = ObservedSurface(controller, window)
            controller.canvas = surface
            window.show()
            self.assertTrue(surface.isHidden())
            self.assertTrue(controller.backdrop.isNull())
            controller.ensure_renderer()
            self.assertIsNotNone(surface.first_backdrop)
            self.assertFalse(surface.first_backdrop.isNull(),
                             "the first synchronous surface show must already have the window material")
            self.assertEqual(surface.first_backdrop, controller.backdrop.toImage())
            self.assertEqual(surface.first_backdrop.devicePixelRatioF(), window.devicePixelRatioF())
        finally:
            delete_qobject(window)
            settings.set_spatial_mode_enabled(previous)

    def test_zoom_commit_keeps_panel_bounds_until_the_new_layout_is_ready(self):
        import fluentqt
        from PySide6.QtCore import QRect, QRectF
        from PySide6.QtGui import QTransform
        from fluentqt_gallery.spatial_controller import GallerySpatialController

        nav = Mock()
        nav.effectiveDisplayMode.return_value = fluentqt.NavigationView.DisplayMode.Top
        nav.contentHost.return_value.geometry.return_value = QRect(0, 70, 960, 680)
        nav.width.return_value = 960
        base = QTransform.fromTranslate(12., 7.)
        scene = SimpleNamespace(navigation=nav, project=lambda *_: base, zoom_commit_active=False)
        GallerySpatialController.layout(scene)
        original = list(scene.panels)
        scene.zoom_commit_active = True
        nav.width.return_value = 1200
        nav.contentHost.return_value.geometry.return_value = QRect(0, 70, 1200, 868)
        GallerySpatialController.layout(scene)
        self.assertEqual(scene.panels, original)
        scene.zoom_commit_active = False
        GallerySpatialController.layout(scene)
        self.assertEqual(scene.panels, [(QRectF(0, 0, 1200, 70), base), (QRectF(0, 70, 1200, 868), base)])

    def test_zoom_avoids_tiny_shared_paint_strips(self):
        from fluentqt_gallery.spatial_controller import _cache_plan, _suitable_for_composition

        panels = [QSizeF(260, 1018), QSizeF(1195, 1018)]
        thin = _cache_plan(panels, 1.6, 16384, 2, reserved_bytes=130964352, paint_sample_bytes=8)
        balanced = _cache_plan(panels, 1.6, 16384, 1.75, reserved_bytes=114829460, paint_sample_bytes=8)
        self.assertIsNotNone(thin)
        self.assertFalse(_suitable_for_composition(thin, 1.6))
        self.assertTrue(_suitable_for_composition(balanced, 1.6))
        self.assertTrue(_suitable_for_composition(thin, thin[0]))

    def test_reservation_shortens_paint_strip_without_lowering_density(self):
        from fluentqt_gallery.spatial_controller import (
            _cache_plan, _CACHE_BUDGET_BYTES, _PAINT_SAMPLES, _GLYPH_WORKING_SET_BYTES,
        )
        panels = [QSizeF(240, 900), QSizeF(1360, 900)]
        normal = _cache_plan(panels, 2, 16384)
        backdrop_bytes = 3200 * 1800 * 4
        plan = _cache_plan(panels, 2, 16384, backdrop_bytes=backdrop_bytes,
                           glyph_scratch_bytes=_GLYPH_WORKING_SET_BYTES)
        self.assertIsNotNone(plan)
        self.assertEqual(plan[0], 4)
        self.assertEqual(plan[1], normal[1])
        self.assertLess(plan[2].height(), normal[2].height())
        panel_bytes = sum(size.width() * size.height() * 4 for size in plan[1])
        paint_bytes = plan[2].width() * plan[2].height() * (12 * _PAINT_SAMPLES + 4)
        self.assertEqual(_GLYPH_WORKING_SET_BYTES, (512 + 2 * 2048) * 1024)
        self.assertLessEqual(backdrop_bytes + _GLYPH_WORKING_SET_BYTES + panel_bytes + paint_bytes,
                             _CACHE_BUDGET_BYTES)
        for invalid in (-1, _CACHE_BUDGET_BYTES, _CACHE_BUDGET_BYTES + 1):
            self.assertIsNone(_cache_plan(panels, 2, 16384, backdrop_bytes=invalid))
        for invalid in (-1, _CACHE_BUDGET_BYTES - 1, _CACHE_BUDGET_BYTES):
            self.assertIsNone(_cache_plan(panels, 2, 16384, backdrop_bytes=1,
                                         glyph_scratch_bytes=invalid))

    def test_frame_and_context_release_drop_retained_glyph_images(self):
        from fluentqt_gallery import spatial_controller as compositor
        from fluentqt_gallery.glyph_paint_device import GlyphImageCache
        image = QImage(8, 8, QImage.Format_ARGB32_Premultiplied)
        image.fill(Qt.red)
        for release in (compositor._Surface.clear_frame_caches, compositor._Surface.release_context):
            with self.subTest(release=release.__name__):
                cache = GlyphImageCache()
                cache.retain(image)
                surface = Mock(glyph_cache=cache, qml_layer=None,
                               owner=SimpleNamespace(grabbed=None, manipulation=[QDeadlineTimer(), QDeadlineTimer()],
                                                     context_lost=Mock()))
                surface.static_cache_bytes.return_value = 0
                surface.particles.allocatedBytes.return_value = 0
                self.assertGreater(compositor._Surface.statistics(surface)["glyphCacheBytes"], 0)
                release(surface)
                self.assertEqual(compositor._Surface.statistics(surface)["glyphCacheBytes"], 0)
                self.assertEqual(cache.entry_count(), 0)

    def test_cache_statistics_include_particle_and_live_qml_allocations(self):
        from fluentqt_gallery import spatial_controller as compositor
        from fluentqt_gallery.glyph_paint_device import GlyphImageCache
        surface = Mock(glyph_cache=GlyphImageCache(),
                       owner=SimpleNamespace(grabbed=None, manipulation=[QDeadlineTimer(), QDeadlineTimer()]))
        surface.static_cache_bytes.return_value = 8192
        surface.particles.allocatedBytes.return_value = 4096
        surface.qml_layer.statistics.return_value = {"allocatedBytes": 2048}
        with patch.object(compositor, "_alive", return_value=True):
            statistics = compositor._Surface.statistics(surface)
        self.assertEqual(statistics["cacheEstimatedBytes"], 8192 + 4096 + 2048)
        with patch.object(compositor, "_alive", return_value=False):
            surface.qml_layer.statistics.reset_mock()
            statistics = compositor._Surface.statistics(surface)
            surface.qml_layer.statistics.assert_not_called()
        self.assertEqual(statistics["cacheEstimatedBytes"], 8192 + 4096)

    def test_direct_glyph_path_releases_previous_retained_images(self):
        from fluentqt_gallery import spatial_controller as compositor
        from fluentqt_gallery.glyph_paint_device import GlyphImageCache
        cache = GlyphImageCache()
        image = QImage(8, 8, QImage.Format_ARGB32_Premultiplied)
        image.fill(Qt.red)
        cache.retain(image)
        surface = Mock(glyph_cache=cache, paint_samples=2,
                       owner=SimpleNamespace(panels=[], backdrop=QPixmap(8, 8)))
        surface.devicePixelRatioF.return_value = 2
        surface.max_extra = 2
        with patch.object(compositor, "needs_native_glyph_coverage", return_value=False), \
                patch.object(compositor, "_cache_plan", return_value=None) as plan:
            self.assertFalse(compositor._Surface.prepare_caches(surface))
            self.assertEqual(plan.call_args.kwargs["glyph_scratch_bytes"], 0)
        self.assertEqual(cache.cost(), 0)

    def test_upload_is_keyed_by_content_size_dpr_and_context(self):
        from fluentqt_gallery import spatial_controller as compositor
        pixmap = QPixmap(240, 160)
        pixmap.fill(Qt.red)
        pixmap.setDevicePixelRatio(2)
        context = Mock()
        context.functions.return_value.glGetError.return_value = 0
        surface = Mock(owner=SimpleNamespace(backdrop=pixmap), backdrop_cache={}, backdrop_uploads=0,
                       max_dimension=16384)
        surface.context.return_value = context
        surface.clear_backdrop.side_effect = lambda: compositor._Surface.clear_backdrop(surface)
        texture = Mock()
        texture.create.return_value = True
        texture.isStorageAllocated.return_value = True
        real_type = compositor.QOpenGLTexture
        with patch.object(compositor, "QOpenGLTexture", wraps=real_type) as constructor:
            constructor.return_value = texture
            self.assertTrue(compositor._Surface.update_backdrop(surface))
            self.assertEqual(surface.backdrop_uploads, 1)
            texture.setSize.assert_called_once_with(240, 160)
            self.assertIsInstance(texture.setData.call_args.args[2], compositor.VoidPtr)
            compositor._Surface.invalidate_backdrop(surface)
            self.assertTrue(compositor._Surface.update_backdrop(surface))
            self.assertEqual(surface.backdrop_uploads, 1)
            self.assertEqual(constructor.call_count, 1)
            pixmap.setDevicePixelRatio(1.25)
            compositor._Surface.invalidate_backdrop(surface)
            texture.destroy.assert_called_once()
            self.assertTrue(compositor._Surface.update_backdrop(surface))
            self.assertEqual(surface.backdrop_uploads, 2)
            pixmap.fill(Qt.blue)
            compositor._Surface.invalidate_backdrop(surface)
            self.assertTrue(compositor._Surface.update_backdrop(surface))
            self.assertEqual(surface.backdrop_uploads, 3)
            replacement_context = Mock()
            replacement_context.functions.return_value.glGetError.return_value = 0
            surface.context.return_value = replacement_context
            compositor._Surface.invalidate_backdrop(surface)
            self.assertTrue(compositor._Surface.update_backdrop(surface))
            self.assertEqual(surface.backdrop_uploads, 4)
            compositor._Surface.clear_frame_caches(surface)
            self.assertEqual(surface.backdrop_cache, {})
            self.assertEqual(surface.caches, [{}, {}])
            self.assertIsNone(surface.plan)

    def test_failed_upload_releases_storage_and_does_not_publish_cache(self):
        from fluentqt_gallery import spatial_controller as compositor
        pixmap = QPixmap(16, 16)
        pixmap.fill(Qt.red)
        surface = Mock(owner=SimpleNamespace(backdrop=pixmap), backdrop_cache={}, backdrop_uploads=0,
                       max_dimension=16384)
        surface.context.return_value.functions.return_value.glGetError.return_value = 0x0505
        real_type = compositor.QOpenGLTexture
        with patch.object(compositor, "QOpenGLTexture", wraps=real_type) as constructor:
            texture = Mock()
            constructor.return_value = texture
            texture.create.return_value = True
            texture.isStorageAllocated.return_value = True
            self.assertFalse(compositor._Surface.update_backdrop(surface))
            texture.destroy.assert_called_once()
        self.assertEqual(surface.backdrop_cache, {})
        self.assertEqual(surface.backdrop_uploads, 0)

    def test_binding_upload_failure_releases_texture(self):
        from fluentqt_gallery import spatial_controller as compositor
        pixmap = QPixmap(16, 16)
        pixmap.fill(Qt.red)
        surface = Mock(owner=SimpleNamespace(backdrop=pixmap), backdrop_cache={}, backdrop_uploads=0,
                       max_dimension=16384)
        texture = Mock()
        texture.setData.side_effect = ValueError("unsupported pointer overload")
        with patch.object(compositor, "QOpenGLTexture", wraps=compositor.QOpenGLTexture) as constructor:
            constructor.return_value = texture
            self.assertFalse(compositor._Surface.update_backdrop(surface))
            texture.destroy.assert_called_once()
        self.assertEqual(surface.backdrop_cache, {})
        self.assertEqual(surface.backdrop_uploads, 0)

    def test_native_parent_destruction_releases_texture_with_current_context(self):
        if QApplication.platformName() in ("offscreen", "minimal", "vnc"):
            self.assertNotEqual(os.environ.get("FLUENTQT_REQUIRE_NATIVE_TEST"), "1",
                                "native lifetime lane requires a desktop QPA platform")
            self.skipTest("requires a native OpenGL texture; offscreen is not visual approval")
        from PySide6.QtCore import QEventLoop, QTimer
        from PySide6.QtTest import QTest
        from PySide6.QtWidgets import QWidget
        from shiboken6 import isValid
        from fluentqt_gallery import spatial_controller as compositor

        class BackdropSurface(compositor._Surface):
            def paintGL(self):
                self.invalidate_backdrop()
                self.upload_ok = self.update_backdrop()

        def wait_for(predicate):
            # PySide's QtTest does not bind the C++ qWaitFor template.
            for _ in range(60):
                if predicate():
                    return True
                loop = QEventLoop()
                QTimer.singleShot(50, loop.quit)
                loop.exec()
            return predicate()

        window = QWidget()
        pixmap = QPixmap(32, 32)
        pixmap.fill(Qt.red)
        owner = SimpleNamespace(window=window, backdrop=pixmap, queue_check=lambda: None,
                                context_lost=lambda: None, render_failure_timer=QTimer(window),
                                _capture_content=Mock(), qml_rendering_failed=Mock())
        try:
            surface = BackdropSurface(owner, window)
            surface.resize(64, 64)
            window.show()
            self.assertTrue(QTest.qWaitForWindowExposed(window))
            self.assertTrue(wait_for(lambda: surface.backdrop_uploads > 0))
            self.assertTrue(surface.upload_ok)
            texture = surface.backdrop_cache["texture"]
            self.assertTrue(texture.isCreated())
            surface.clear_frame_caches()
            self.assertFalse(texture.isCreated())
            surface.update()
            self.assertTrue(wait_for(lambda: surface.backdrop_uploads == 2))
            texture = surface.backdrop_cache["texture"]
            delete_qobject(window)
            self.assertFalse(texture.isCreated(), "parent destruction must free the texture before its context")
        finally:
            if isValid(window):
                delete_qobject(window)


if __name__ == "__main__":
    unittest.main()
