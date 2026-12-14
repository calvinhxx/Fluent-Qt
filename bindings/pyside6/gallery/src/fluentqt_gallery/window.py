"""Native-shaped shell and pages for the standalone PySide6 Gallery."""

from __future__ import annotations

from pathlib import Path
import os
import sys
from typing import Callable, Iterable

import fluentqt
from fluentqt._qt_events import is_display_scale_change_event
from shiboken6 import isValid
import fluentqt._fluentqt as _native
from PySide6.QtCore import (
    QEasingCurve,
    QElapsedTimer,
    QEvent,
    QObject,
    QPoint,
    QPropertyAnimation,
    QRect,
    QRectF,
    QSize,
    QStandardPaths,
    Signal,
    Qt,
    QTimer,
    QUrl,
    QVariantAnimation,
)
from PySide6.QtGui import (
    QAction,
    QColor,
    QDesktopServices,
    QFontMetrics,
    QKeySequence,
    QPalette,
    QPainter,
    QPainterPath,
    QPen,
    QSurface,
)
from PySide6.QtWidgets import (
    QAbstractButton,
    QAbstractItemView,
    QComboBox,
    QSlider,
    QApplication,
    QFrame,
    QGridLayout,
    QGraphicsOpacityEffect,
    QHBoxLayout,
    QLabel,
    QLineEdit,
    QScrollArea,
    QSizePolicy,
    QVBoxLayout,
    QWidget,
)

from .catalog import (
    CATEGORIES,
    CATEGORY_BY_ID,
    ENTRIES,
    ENTRY_BY_ROUTE_ID,
    ROUTES,
    ROUTE_BY_ID,
    GalleryEntry,
    GalleryRoute,
    GallerySampleEntry,
    entries_for_category,
)
from .commands import CommandGroup, GalleryCommands
from .foundation_pages import populate_foundation_topic_page
from .interface_zoom import supports_interface_zoom
from .interface_zoom_controller import GalleryInterfaceZoomController
from .intro_tour import GalleryIntroTour, TourStep
from .whats_new import ANNOUNCEMENT_ICON, GalleryWhatsNew
from .metrics import TITLE_BAR_HEIGHT
from .motion import start_finite_transition
from .samples import PreviewResult, build_sample
from .spatial_support import SPATIAL_AVAILABLE, SpatialSupportBadge
from .settings import (
    NavigationStyle,
    gallery_settings,
    persistence_available,
)
from .update_checker import (
    GalleryUpdateChecker,
    UpdateResult,
    UpdateStatus,
)
from .visual import (
    GalleryCodeBlock,
    GalleryEntryCard,
    GalleryEntryGrid,
    GalleryHomeHero,
    GalleryNavigationFooter,
    GalleryNavigationPane,
    GalleryPageSkeleton,
    GalleryReferenceCard,
    GallerySplashScreen,
    GalleryTopNavigationPane,
    app_icon,
    app_icon_pixmap,
    control_image_path,
    css_color,
    _draw_native_font_icon,
    _single_shot,
    gallery_colors,
    refresh_gallery_display_scale,
    refresh_gallery_visuals,
    route_icon_name,
)


CONTENT_MARGINS = (24, 34, 24, 48)
FEATURED_ROUTES = (
    "button",
    "toggle-switch",
    "combobox",
    "list-view",
    "calendar-view",
    "info-bar",
    "tree-view",
    "slider",
    "tab-view",
)
_EDITING_COMMAND_ROUTER_OBJECT_NAME = "Gallery.WindowEditingCommandRouter"


_CONTENT_PRIMARY_LABEL_NAMES = frozenset(
    ("galleryContentTitle", "galleryContentSectionHeader")
)
_CONTENT_SECONDARY_LABEL_NAMES = frozenset(
    ("galleryContentBody", "galleryContentSubtitle")
)


def gallery_window_editing_command_router(
    fallback_context: QWidget,
) -> fluentqt.EditingCommandRouter:
    """Return the one editing-command router owned by the current window."""

    scope_window = fallback_context.window() or fallback_context
    router = scope_window.findChild(
        fluentqt.EditingCommandRouter,
        _EDITING_COMMAND_ROUTER_OBJECT_NAME,
        Qt.FindDirectChildrenOnly,
    )
    if router is not None:
        return router
    router = fluentqt.EditingCommandRouter(scope_window, scope_window)
    router.setObjectName(_EDITING_COMMAND_ROUTER_OBJECT_NAME)
    return router


def _apply_content_label_color(
    label: fluentqt.Label,
    *,
    primary: bool,
) -> None:
    """Give app-owned copy a semantic color that survives ancestor QSS."""

    role = (
        fluentqt.Label.TextColorRole.Primary
        if primary
        else fluentqt.Label.TextColorRole.Secondary
    )
    label.setTextColorRole(role)


def _search_tokens(query: str) -> tuple[str, ...]:
    return tuple(token.casefold() for token in query.strip().split() if token)


def _title_matches_tokens(title: str, tokens: tuple[str, ...]) -> bool:
    folded = title.casefold()
    return all(token in folded for token in tokens)


def _ranked_route_titles(query: str) -> list[str]:
    needle = query.strip()
    tokens = _search_tokens(needle)
    titles = sorted((route.title for route in ROUTES), key=str.casefold)
    if not tokens:
        return titles
    matched = [
        title for title in titles if _title_matches_tokens(title, tokens)
    ]
    folded_needle = needle.casefold()
    return sorted(
        matched,
        key=lambda title: (
            0 if title.casefold().startswith(folded_needle) else 1,
            title.casefold(),
        ),
    )


def _best_search_route(query: str) -> GalleryRoute | None:
    needle = query.strip()
    tokens = _search_tokens(needle)
    if not tokens:
        return None
    folded_needle = needle.casefold()
    candidates = []
    for route in ROUTES:
        if not _title_matches_tokens(route.title, tokens):
            continue
        folded_title = route.title.casefold()
        score = 0 if folded_title == folded_needle else (
            1 if folded_title.startswith(folded_needle) else 2
        )
        candidates.append((score, folded_title, route))
    if not candidates:
        return None
    return min(candidates, key=lambda value: (value[0], value[1]))[2]


class _GalleryContentScrollView(fluentqt.ScrollView):
    """Keep the native NavigationView content frame visible behind each page."""

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self._gallery_first_show = True
        self._apply_transparent_surface()

    def _apply_transparent_surface(self) -> None:
        self.setAutoFillBackground(False)
        palette = self.palette()
        palette.setColor(QPalette.Window, Qt.transparent)
        palette.setColor(QPalette.Base, Qt.transparent)
        self.setPalette(palette)
        viewport = self.viewport()
        if viewport is None:
            return
        viewport.setAutoFillBackground(False)
        viewport.setAttribute(Qt.WA_TranslucentBackground, False)
        viewport.setAttribute(Qt.WA_OpaquePaintEvent, False)
        viewport_palette = viewport.palette()
        viewport_palette.setColor(QPalette.Window, Qt.transparent)
        viewport_palette.setColor(QPalette.Base, Qt.transparent)
        viewport.setPalette(viewport_palette)

    def _apply_content_label_colors(self) -> None:
        for label in self.findChildren(fluentqt.Label):
            object_name = label.objectName()
            if object_name in _CONTENT_PRIMARY_LABEL_NAMES:
                _apply_content_label_color(label, primary=True)
            elif object_name in _CONTENT_SECONDARY_LABEL_NAMES:
                _apply_content_label_color(label, primary=False)

    def onThemeUpdated(self) -> None:
        super().onThemeUpdated()
        self._apply_transparent_surface()
        self._apply_content_label_colors()

    def showEvent(self, event) -> None:
        super().showEvent(event)
        if not self._gallery_first_show:
            return
        self._gallery_first_show = False
        scroll_bar = self.verticalScrollBar()
        for delay_ms in (0, 50, 250):
            _single_shot(
                delay_ms,
                scroll_bar,
                lambda bar=scroll_bar: bar.setValue(bar.minimum()),
            )


def _scroll_page(
    object_name: str,
    margins: tuple[int, int, int, int] = CONTENT_MARGINS,
) -> tuple[fluentqt.ScrollView, QVBoxLayout]:
    scroll = _GalleryContentScrollView()
    scroll.setObjectName(object_name)
    scroll.setWidgetResizable(True)
    scroll.setFrameShape(QFrame.NoFrame)
    scroll.setHorizontalScrollMode(fluentqt.ScrollView.ScrollMode.Disabled)
    scroll.setHorizontalScrollBarVisibility(
        fluentqt.ScrollView.ScrollBarVisibility.Hidden
    )
    scroll.setVerticalScrollBarVisibility(
        fluentqt.ScrollView.ScrollBarVisibility.Visible
    )
    content = QWidget()
    content.setObjectName(object_name + ".Content")
    content.setAutoFillBackground(False)
    content.setAttribute(Qt.WA_OpaquePaintEvent, False)
    content_palette = content.palette()
    content_palette.setColor(QPalette.Window, Qt.transparent)
    content_palette.setColor(QPalette.Base, Qt.transparent)
    content.setPalette(content_palette)
    layout = QVBoxLayout(content)
    layout.setContentsMargins(*margins)
    layout.setSpacing(16)
    layout.setAlignment(Qt.AlignTop)
    scroll.setOwnedContentWidget(content)
    scroll._gallery_content = content
    scroll._gallery_layout = layout
    return scroll, layout


def _heading(text: str, parent: QWidget) -> fluentqt.Label:
    label = fluentqt.Label(text, parent)
    label.setObjectName("galleryContentTitle")
    label.setFluentTypography(fluentqt.FontRole.Title)
    label.setWordWrap(True)
    _apply_content_label_color(label, primary=True)
    return label


def _section_heading(text: str, parent: QWidget) -> fluentqt.Label:
    label = fluentqt.Label(text, parent)
    label.setObjectName("galleryContentSectionHeader")
    label.setFluentTypography(fluentqt.FontRole.Subtitle)
    label.setWordWrap(True)
    _apply_content_label_color(label, primary=True)
    return label


def _add_section_heading(
    layout: QVBoxLayout,
    text: str,
    parent: QWidget,
) -> fluentqt.Label:
    layout.addSpacing(8)
    label = _section_heading(text, parent)
    layout.addWidget(label)
    return label


def _body(text: str, parent: QWidget) -> fluentqt.Label:
    label = fluentqt.Label(text, parent)
    label.setObjectName("galleryContentBody")
    label.setFluentTypography(fluentqt.FontRole.Body)
    label.setWordWrap(True)
    _apply_content_label_color(label, primary=False)
    return label


def _enum_name(value: object) -> str:
    name = value.name
    return name.decode("ascii") if isinstance(name, bytes) else str(name)


def _add_page_header(
    layout: QVBoxLayout,
    content: QWidget,
    title: str,
    subtitle: str = "",
    action: QWidget | None = None,
) -> None:
    row = QWidget(content)
    row.setObjectName("galleryContentHeaderRow")
    row_layout = QHBoxLayout(row)
    row_layout.setContentsMargins(0, 0, 0, 0)
    row_layout.setSpacing(8)
    row_layout.addWidget(_heading(title, row), 1, Qt.AlignVCenter)
    if action is not None:
        row_layout.addWidget(action, 0, Qt.AlignVCenter)
    layout.addWidget(row)
    if subtitle:
        subtitle_label = _body(subtitle, content)
        subtitle_label.setObjectName("galleryContentSubtitle")
        _apply_content_label_color(subtitle_label, primary=False)
        layout.addWidget(subtitle_label)


def _component_card(
    entry: GalleryEntry,
    navigate: Callable[[str], None],
    parent: QWidget,
) -> GalleryEntryCard:
    card = GalleryEntryCard(
        entry.route_id,
        entry.title,
        entry.description,
        image_path=control_image_path(entry.category_id, entry.title),
        parent=parent,
    )
    card.activated.connect(navigate)
    return card


def _route_card(
    route: GalleryRoute,
    navigate: Callable[[str], None],
    parent: QWidget,
    image_category: str = "",
) -> GalleryEntryCard:
    image = (
        control_image_path(image_category, route.title)
        if image_category
        else None
    )
    card = GalleryEntryCard(
        route.id,
        route.title,
        route.description,
        image_path=image,
        icon_name=route_icon_name(route.id),
        parent=parent,
    )
    card.activated.connect(navigate)
    return card


def _add_entry_grid(
    layout: QVBoxLayout,
    cards: Iterable[GalleryEntryCard],
    object_name: str,
    parent: QWidget,
) -> GalleryEntryGrid:
    grid = GalleryEntryGrid(parent)
    grid.setObjectName(object_name)
    grid.set_cards(cards)
    layout.addWidget(grid)
    return grid


def _populate_entry_cards(
    page: fluentqt.ScrollView,
    entries: Iterable[GalleryEntry | GalleryRoute],
    navigate: Callable[[str], None],
    *,
    defer_entries: bool,
    image_category: str = "",
) -> None:
    page._gallery_pending_entries = list(entries)
    page._gallery_entry_image_category = image_category
    page._gallery_buttons = ()
    if not defer_entries:
        while page._gallery_pending_entries:
            _append_entry_card(page, navigate)


def _append_entry_card(
    page: fluentqt.ScrollView, navigate: Callable[[str], None]
) -> None:
    entry = page._gallery_pending_entries[0]
    grid = page._gallery_entry_grid
    if isinstance(entry, GalleryEntry):
        card = _component_card(entry, navigate, grid)
    else:
        card = _route_card(
            entry, navigate, grid, image_category=page._gallery_entry_image_category
        )
    card.hide()
    page._gallery_buttons += (card,)
    page._gallery_pending_entries.pop(0)
    if not page._gallery_pending_entries:
        # Install the completed collection once; repeated set_cards calls would
        # turn one-card chunks into quadratic reparenting and row measurement.
        grid.set_cards(page._gallery_buttons)


def build_home_page(
    navigate: Callable[[str], None],
    parent: QWidget | None = None,
) -> fluentqt.ScrollView:
    page, layout = _scroll_page(
        "FluentQtPythonGallery.HomePage",
        margins=(0, 0, 0, 0),
    )
    page.setParent(parent)
    content = page._gallery_content
    layout.setSpacing(0)

    hero = GalleryHomeHero(content)
    layout.addWidget(hero)

    body = QWidget(content)
    body.setObjectName("galleryHomeBody")
    body_layout = QVBoxLayout(body)
    body_layout.setContentsMargins(24, 20, 24, 48)
    body_layout.setSpacing(16)
    body_layout.setAlignment(Qt.AlignTop)

    featured_header = _section_heading("Featured components", body)
    featured_header.setObjectName("galleryHomeFeaturedHeader")
    body_layout.addWidget(featured_header)
    featured_cards = [
        _component_card(ENTRY_BY_ROUTE_ID[route_id], navigate, body)
        for route_id in FEATURED_ROUTES
    ]
    featured_grid = _add_entry_grid(
        body_layout,
        featured_cards,
        "galleryHomeCards",
        body,
    )

    body_layout.addSpacing(12)
    categories_header = _section_heading("Browse by category", body)
    categories_header.setObjectName("galleryHomeCategoriesHeader")
    body_layout.addWidget(categories_header)
    category_routes = [
        ROUTE_BY_ID["all-controls"],
        ROUTE_BY_ID["foundation"],
    ] + [
        route for route in ROUTES
        if route.kind == "category" and route.depth == 0 and route.id != "foundation"
    ]
    category_cards = [
        _route_card(route, navigate, body) for route in category_routes
    ]
    category_grid = _add_entry_grid(
        body_layout,
        category_cards,
        "galleryHomeCategoryCards",
        body,
    )
    layout.addWidget(body)

    page._gallery_hero = hero
    page._gallery_buttons = tuple(featured_cards + category_cards)
    page._gallery_featured_grid = featured_grid
    page._gallery_category_grid = category_grid
    return page


def build_category_page(
    route: GalleryRoute,
    entries: Iterable[GalleryEntry | GalleryRoute],
    navigate: Callable[[str], None],
    parent: QWidget | None = None,
    *,
    defer_entries: bool = False,
) -> fluentqt.ScrollView:
    page, layout = _scroll_page(
        "FluentQtPythonGallery.CategoryPage.{0}".format(route.id)
    )
    page.setParent(parent)
    content = page._gallery_content
    _add_page_header(layout, content, route.title, route.description)
    _add_section_heading(layout, "Plugin modules" if route.id == "plugins" else "Components", content)
    grid = _add_entry_grid(
        layout,
        (),
        "galleryCategoryCards.{0}".format(route.id),
        content,
    )
    layout.addStretch()
    page._gallery_entry_grid = grid
    _populate_entry_cards(page, entries, navigate, defer_entries=defer_entries)
    return page


def build_all_controls_page(
    navigate: Callable[[str], None],
    parent: QWidget | None = None,
    *,
    defer_entries: bool = False,
) -> fluentqt.ScrollView:
    route = ROUTE_BY_ID["all-controls"]
    page, layout = _scroll_page("FluentQtPythonGallery.CategoryPage.all-controls")
    page.setParent(parent)
    content = page._gallery_content
    _add_page_header(layout, content, "All controls", route.description)
    _add_section_heading(layout, "Components", content)

    foundation_route_ids = (
        "foundation-qmlplus",
        "foundation-typography",
        "foundation-color",
        "foundation-iconography",
        "font-icon",
        "foundation-geometry",
        "foundation-spacing",
    )
    entries = [
        ENTRY_BY_ROUTE_ID[route_id] if route_id == "font-icon" else ROUTE_BY_ID[route_id]
        for route_id in foundation_route_ids
    ]
    entries.extend(
        entry
        for entry in ENTRIES
        if entry.route_id != "font-icon" and not CATEGORY_BY_ID[entry.category_id].plugin
    )
    grid = _add_entry_grid(
        layout,
        (),
        "galleryCategoryCards.all-controls",
        content,
    )
    layout.addStretch()
    page._gallery_entry_grid = grid
    _populate_entry_cards(
        page, entries, navigate, defer_entries=defer_entries, image_category="foundation"
    )
    return page


def build_foundation_page(
    navigate: Callable[[str], None],
    parent: QWidget | None = None,
    *,
    defer_entries: bool = False,
) -> fluentqt.ScrollView:
    page, layout = _scroll_page("FluentQtPythonGallery.FoundationPage")
    page.setParent(parent)
    content = page._gallery_content
    route = ROUTE_BY_ID["foundation"]
    _add_page_header(layout, content, route.title, route.description)
    _add_section_heading(layout, "Topics", content)
    child_routes = tuple(
        candidate for candidate in ROUTES if candidate.parent_id == "foundation"
    )
    grid = _add_entry_grid(
        layout,
        (),
        "galleryFoundationCards",
        content,
    )
    layout.addStretch()
    page._gallery_entry_grid = grid
    _populate_entry_cards(
        page, child_routes, navigate,
        defer_entries=defer_entries, image_category="foundation",
    )
    return page


class _TypographyRampCard(fluentqt.Card):
    _ROWS = (
        (fluentqt.FontRole.Display, "Display", 68, 92, "SemiBold"),
        (fluentqt.FontRole.TitleLarge, "Title Large", 40, 52, "SemiBold"),
        (fluentqt.FontRole.Title, "Title", 28, 36, "SemiBold"),
        (fluentqt.FontRole.Subtitle, "Subtitle", 20, 28, "SemiBold"),
        (
            fluentqt.FontRole.BodyLargeStrong,
            "Body Large Strong",
            18,
            24,
            "SemiBold",
        ),
        (fluentqt.FontRole.BodyLarge, "Body Large", 18, 24, "Regular"),
        (fluentqt.FontRole.BodyStrong, "Body Strong", 14, 20, "SemiBold"),
        (fluentqt.FontRole.Body, "Body", 14, 20, "Regular"),
        (fluentqt.FontRole.Caption, "Caption", 12, 16, "Regular"),
    )

    def __init__(self, parent: QWidget) -> None:
        super().__init__(parent)
        self.setAppearance(fluentqt.Card.Appearance.Layer)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)

    def _row_height(self, role: object, line_height: int) -> int:
        return max(line_height, QFontMetrics(fluentqt.font_for_role(role)).height())

    def _total_height(self) -> int:
        return 40 + sum(
            self._row_height(role, line_height)
            for role, _name, _size, line_height, _weight in self._ROWS
        ) + 12 * (len(self._ROWS) - 1)

    def sizeHint(self) -> QSize:
        return QSize(480, self._total_height())

    def minimumSizeHint(self) -> QSize:
        return QSize(0, self._total_height())

    def paintEvent(self, event) -> None:
        super().paintEvent(event)
        colors = gallery_colors()
        painter = QPainter(self)
        painter.setRenderHint(QPainter.TextAntialiasing)
        caption_font = fluentqt.font_for_role(fluentqt.FontRole.Caption)
        content_left = 20
        content_right = self.width() - 20
        metrics_width = 220
        y = 20
        divider = (
            QColor(255, 255, 255, 20)
            if fluentqt.theme_uses_dark_appearance(
                fluentqt.current_theme()
            )
            else QColor(0, 0, 0, 20)
        )
        for index, (role, name, size, line_height, weight) in enumerate(self._ROWS):
            role_font = fluentqt.font_for_role(role)
            height = self._row_height(role, line_height)
            painter.setFont(role_font)
            painter.setPen(colors.text_primary)
            painter.drawText(
                QRect(
                    content_left,
                    y,
                    content_right - content_left - metrics_width,
                    height,
                ),
                Qt.AlignLeft | Qt.AlignVCenter,
                name,
            )
            painter.setFont(caption_font)
            painter.setPen(colors.text_secondary)
            painter.drawText(
                QRect(content_right - metrics_width, y, metrics_width, height),
                Qt.AlignRight | Qt.AlignVCenter,
                "{0} / {1} · {2}".format(size, line_height, weight),
            )
            y += height
            if index != len(self._ROWS) - 1:
                painter.setPen(QPen(divider, 1.0))
                painter.drawLine(content_left, y + 6, content_right, y + 6)
                y += 12


def _typography_specimens(parent: QWidget) -> QWidget:
    return _TypographyRampCard(parent)


def _iconography_specimens(parent: QWidget) -> QWidget:
    card = fluentqt.Card(parent)
    card.setAppearance(fluentqt.Card.Appearance.Layer)
    grid = QGridLayout(card)
    grid.setContentsMargins(20, 18, 20, 20)
    grid.setSpacing(12)
    icons = (
        "ic_fluent_home_20_regular",
        "ic_fluent_settings_20_regular",
        "ic_fluent_search_20_regular",
        "ic_fluent_add_20_regular",
        "ic_fluent_calendar_20_regular",
        "ic_fluent_checkmark_20_regular",
        "ic_fluent_copy_20_regular",
        "ic_fluent_edit_20_regular",
        "ic_fluent_grid_20_regular",
        "ic_fluent_info_20_regular",
        "ic_fluent_navigation_20_regular",
        "ic_fluent_save_20_regular",
    )
    for index, icon_name in enumerate(icons):
        tile = fluentqt.Card(card)
        tile.setAppearance(fluentqt.Card.Appearance.LayerAlt)
        tile.setFixedSize(72, 64)
        tile_layout = QVBoxLayout(tile)
        tile_layout.setContentsMargins(0, 0, 0, 0)
        glyph = fluentqt.FontIcon(icon_name, tile)
        glyph.setFixedSize(28, 28)
        tile_layout.addWidget(glyph, 0, Qt.AlignCenter)
        grid.addWidget(tile, index // 6, index % 6)
    grid.setColumnStretch(6, 1)
    return card


def _foundation_token_card(route: GalleryRoute, parent: QWidget) -> QWidget:
    card = fluentqt.Card(parent)
    card.setAppearance(fluentqt.Card.Appearance.Layer)
    layout = QVBoxLayout(card)
    layout.setContentsMargins(20, 18, 20, 20)
    layout.setSpacing(12)
    labels = {
        "foundation-qmlplus": (
            "Anchor layouts",
            "Reactive property binding",
            "Named visual states",
        ),
        "foundation-color": (
            "Text and fill tokens",
            "Stroke and background tokens",
            "Light and dark palettes",
        ),
        "foundation-geometry": (
            "4 px control radius",
            "8 px card radius",
            "1 px standard stroke",
        ),
        "foundation-spacing": (
            "4 px base unit",
            "12 px related-item gap",
            "24 px page inset",
        ),
    }.get(route.id, (route.description,))
    for text in labels:
        row = fluentqt.Card(card)
        row.setAppearance(fluentqt.Card.Appearance.LayerAlt)
        row.setMinimumHeight(54)
        row_layout = QHBoxLayout(row)
        row_layout.setContentsMargins(16, 10, 16, 10)
        label = fluentqt.Label(text, row)
        label.setFluentTypography(fluentqt.FontRole.BodyStrong)
        row_layout.addWidget(label)
        row_layout.addStretch()
        layout.addWidget(row)
    return card


def build_foundation_topic_page(
    route: GalleryRoute,
    navigate: Callable[[str], None],
    parent: QWidget | None = None,
) -> fluentqt.ScrollView:
    del navigate
    page, layout = _scroll_page(
        "FluentQtPythonGallery.FoundationTopicPage.{0}".format(route.id)
    )
    page.setParent(parent)
    content = page._gallery_content
    _add_page_header(layout, content, route.title, route.description)
    widgets = populate_foundation_topic_page(route.id, layout, content)
    page._gallery_foundation_widgets = widgets
    page._gallery_foundation_specimen = widgets[0]
    page._gallery_foundation_code_blocks = tuple(
        widget for widget in widgets if isinstance(widget, GalleryCodeBlock)
    )
    return page


def _refresh_fluent_subtree(root: QWidget) -> None:
    # Match GallerySampleCard::refreshFluentSubtree: the native adapter can
    # reach the intentionally hidden FluentElement hook on both bound C++
    # controls and Python-authored FluentWidget subclasses.
    _native.refreshWidgetThemeForBinding(root)


def _preserve_backgroundless_collection_surfaces(root: QWidget) -> None:
    """Keep a sample card's painted preview surface beneath transparent views."""

    views = list(root.findChildren(QAbstractItemView))
    if isinstance(root, QAbstractItemView):
        views.insert(0, root)
    for view in views:
        background_visible = getattr(view, "backgroundVisible", None)
        if not callable(background_visible) or background_visible():
            continue
        view.setProperty("fluentPreserveParentSurface", True)
        viewport = view.viewport()
        if viewport is not None:
            viewport.setProperty("fluentPreserveParentSurface", True)


class _GallerySampleCardLayout(QVBoxLayout):
    """Preserve AnchorLayout's explicit gaps inside a styled QFrame."""

    def setGeometry(self, rect: QRect) -> None:
        super().setGeometry(rect)
        previous: QWidget | None = None
        for index in range(self.count()):
            widget = self.itemAt(index).widget()
            if widget is None:
                continue
            if previous is not None:
                card = self.parentWidget()
                gap = (card._DESCRIPTION_SPACING if widget is card._gallery_description
                       else card._SPACING)
                anchored_y = previous.geometry().bottom() + 1 + gap
                if widget.y() != anchored_y:
                    widget.move(widget.x(), anchored_y)
            previous = widget


class _GallerySampleCard(QFrame):
    """Responsive port of the native ``GallerySampleCard`` geometry."""

    _LEFT_MARGIN = 20
    _TOP_MARGIN = 18
    _RIGHT_MARGIN = 20
    _BOTTOM_MARGIN = 18
    _SPACING = 12
    _DESCRIPTION_SPACING = 12
    _DEFAULT_WIDTH = 640
    _MINIMUM_WIDTH = 280

    def __init__(self, parent: QWidget | None = None) -> None:
        super().__init__(parent)
        self.setObjectName("gallerySampleCard")
        self.setFrameShape(QFrame.NoFrame)
        self.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Fixed)
        self._gallery_title: QWidget | None = None
        self._gallery_description: QWidget | None = None
        self._gallery_preview_surface: QWidget | None = None
        self._gallery_preview_widget: QWidget | None = None
        self._gallery_source_expander: QWidget | None = None
        self._layout_update_queued = False
        self._updating_layout = False
        self.refresh_theme()

    @staticmethod
    def _preferred_height(widget: QWidget | None, width: int) -> int:
        if widget is None:
            return 0
        if width > 0 and widget.hasHeightForWidth():
            return max(0, widget.heightForWidth(width))
        return max(0, widget.sizeHint().height())

    def _content_width(self, width: int) -> int:
        frame = self.contentsMargins()
        return max(0, width - frame.left() - self._LEFT_MARGIN - self._RIGHT_MARGIN - frame.right())

    def _calculated_height(self, width: int) -> int:
        content_width = self._content_width(width)
        frame = self.contentsMargins()
        widgets = (
            self._gallery_title,
            self._gallery_description,
            self._gallery_preview_surface,
            self._gallery_source_expander,
        )
        heights = [
            self._preferred_height(widget, content_width)
            for widget in widgets
            if widget is not None
        ]
        return (
            frame.top()
            + self._TOP_MARGIN
            + self._BOTTOM_MARGIN
            + frame.bottom()
            + sum(heights)
            + self._SPACING * max(0, len(heights) - 1)
            - (self._SPACING - self._DESCRIPTION_SPACING
               if self._gallery_description is not None else 0)
        )

    def sizeHint(self) -> QSize:
        width = max(self.width(), self._DEFAULT_WIDTH)
        return QSize(width, self._calculated_height(width))

    def minimumSizeHint(self) -> QSize:
        return QSize(
            self._MINIMUM_WIDTH,
            self._calculated_height(self._MINIMUM_WIDTH),
        )

    def _update_anchored_layout(self, *, synchronize_ancestors: bool = False) -> None:
        self._layout_update_queued = False
        if self._updating_layout:
            return
        self._updating_layout = True
        try:
            card_width = max(self.width(), self._MINIMUM_WIDTH)
            content_width = self._content_width(card_width)
            for widget in (
                self._gallery_title,
                self._gallery_description,
                self._gallery_preview_surface,
            ):
                if widget is not None:
                    height = self._preferred_height(widget, content_width)
                    if widget.minimumHeight() != height or widget.maximumHeight() != height:
                        widget.setFixedHeight(height)
            height = self._calculated_height(card_width)
            height_changed = self.minimumHeight() != height or self.maximumHeight() != height
            if height_changed:
                self.setFixedHeight(height)
            if self.layout() is not None:
                self.layout().activate()
            self.updateGeometry()
            if (height_changed or synchronize_ancestors) and self.isVisible():
                self._synchronize_viewport_layout()
        finally:
            self._updating_layout = False

    def _synchronize_viewport_layout(self) -> None:
        scroll = self.parentWidget()
        while scroll is not None and not isinstance(scroll, QScrollArea):
            scroll = scroll.parentWidget()
        content = scroll.widget() if scroll is not None else None
        if content is None or content.layout() is None:
            return

        # Match the native card: settle sibling positions before same-frame capture.
        ancestor = self.parentWidget()
        while ancestor is not None and ancestor is not content:
            outer = ancestor.layout()
            if outer is not None:
                outer.invalidate()
                outer.activate()
            ancestor = ancestor.parentWidget()
        outer = content.layout()
        outer.invalidate()
        height = max(scroll.viewport().height(), outer.minimumSize().height())
        if content.height() != height:
            content.resize(content.width(), height)
        outer.activate()

    def _update_code_block_transition_layout(self) -> None:
        updating = self._updating_layout
        self._updating_layout = True
        try:
            self.setFixedHeight(self._calculated_height(max(self.width(), self._MINIMUM_WIDTH)))
            self.updateGeometry()
            # Expander settles the scroll page after all layoutHeightChanged slots.
            # Suppress the intermediate resize path so its scroll anchor is kept.
            if self.layout() is not None:
                self.layout().invalidate()
                self.layout().activate()
        finally:
            self._updating_layout = updating

    def _queue_layout_update(self, *_unused: object) -> None:
        if self._layout_update_queued:
            return
        self._layout_update_queued = True
        _single_shot(0, self, self._update_anchored_layout)

    def eventFilter(self, watched, event) -> bool:
        if event.type() == QEvent.Type.LayoutRequest and watched in (
            self._gallery_preview_surface,
            self._gallery_preview_widget,
            self._gallery_source_expander,
        ):
            self._queue_layout_update()
        return super().eventFilter(watched, event)

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self._update_anchored_layout()

    def showEvent(self, event) -> None:
        super().showEvent(event)
        self._update_anchored_layout(synchronize_ancestors=True)

    def refresh_theme(self) -> None:
        colors = gallery_colors()
        self.setStyleSheet(
            "#gallerySampleCard {{ background: {0}; border: 1px solid {1}; "
            "border-radius: 8px; }}".format(
                css_color(colors.layer), css_color(colors.stroke)
            )
        )
        title = self.findChild(fluentqt.Label, "gallerySampleCardTitle")
        if title is not None:
            title.setStyleSheet(
                "color: {0}; background: transparent;".format(
                    css_color(colors.text_primary)
                )
            )
        description = self.findChild(
            fluentqt.Label, "gallerySampleCardDescription"
        )
        if description is not None:
            description.setStyleSheet(
                "color: {0}; background: transparent;".format(
                    css_color(colors.text_secondary)
                )
            )


def _build_sample_card(
    entry: GalleryEntry,
    sample: GallerySampleEntry,
    parent: QWidget,
) -> tuple[QFrame, PreviewResult]:
    card = _GallerySampleCard(parent)
    card.setProperty("gallerySampleId", sample.id)
    card.setProperty("galleryRouteId", entry.route_id)
    card_layout = _GallerySampleCardLayout(card)
    card_layout.setContentsMargins(
        card._LEFT_MARGIN, card._TOP_MARGIN, card._RIGHT_MARGIN, card._BOTTOM_MARGIN
    )
    card_layout.setSpacing(card._SPACING)

    title = fluentqt.Label(sample.title, card)
    title.setObjectName("gallerySampleCardTitle")
    title.setFluentTypography(fluentqt.FontRole.BodyStrong)
    card_layout.addWidget(title)
    description = None
    if sample.description:
        description = fluentqt.Label(sample.description, card)
        description.setObjectName("gallerySampleCardDescription")
        description.setFluentTypography(fluentqt.FontRole.Body)
        description.setTextColorRole(
            fluentqt.Label.TextColorRole.Secondary
        )
        description.setWordWrap(True)
        card_layout.addWidget(description)

    preview_surface = fluentqt.Card(card)
    preview_surface.setObjectName("gallerySampleCardPreview")
    preview_surface.setProperty("gallerySampleId", sample.id)
    preview_surface.setProperty("galleryRouteId", entry.route_id)
    preview_surface.setAppearance(fluentqt.Card.Appearance.LayerAlt)
    preview_surface.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Fixed)
    preview_layout = QHBoxLayout(preview_surface)
    preview_layout.setContentsMargins(20, 20, 20, 20)
    preview_layout.setSpacing(16)
    result = build_sample(entry.route_id, sample.id, preview_surface)
    _preserve_backgroundless_collection_surfaces(result.widget)
    result.widget.setObjectName("gallerySamplePreviewWidget")
    expanding_preview = sample.fill_available_width
    preview_layout.addWidget(result.widget, 1 if expanding_preview else 0)
    preview_layout.addStretch(0 if expanding_preview else 1)
    preview_layout.activate()
    card_layout.addWidget(preview_surface)

    full_code = None
    source_files = None
    if entry.category_id == "spatial":
        from .native_samples_spatial import full_example_source
        full_code = full_example_source(sample.id)
    elif entry.category_id == "qml-bridge":
        from .native_samples_qmlbridge import example_source_files
        source_files = example_source_files(sample.id)
    from .native_source_files import source_files_for_sample
    source_files = source_files_for_sample(sample.id, result) or source_files
    source_expander = GalleryCodeBlock(
        result.source, card,
        full_code=full_code,
        source_files=source_files,
    )
    source_expander.setObjectName("galleryCodeBlock")
    source_expander.setProperty("gallerySampleId", sample.id)
    source_expander.setProperty("galleryRouteId", entry.route_id)
    card_layout.addWidget(source_expander)

    card._gallery_title = title
    card._gallery_description = description
    card._gallery_preview_surface = preview_surface
    card._gallery_preview_widget = result.widget
    card._gallery_source_expander = source_expander
    preview_surface.installEventFilter(card)
    result.widget.installEventFilter(card)
    source_expander.installEventFilter(card)
    source_expander.layoutHeightChanged.connect(card._update_code_block_transition_layout)
    card._update_anchored_layout()
    card.refresh_theme()

    card._gallery_result = result
    card._gallery_preview_surface = preview_surface
    card._gallery_source_expander = source_expander
    return card, result


def _update_component_theme_button(page: fluentqt.ScrollView) -> None:
    theme = page._gallery_sample_theme
    is_dark = fluentqt.theme_uses_dark_appearance(theme)
    theme_name = {
        fluentqt.Theme.Light: "Light",
        fluentqt.Theme.Dark: "Dark",
        fluentqt.Theme.HighContrast: "High contrast",
    }[theme]
    next_theme_name = "Light" if is_dark else "Dark"
    description = "Preview theme: {0}. Switch to {1}.".format(
        theme_name, next_theme_name
    )
    button = page._gallery_theme_button
    button.setProperty("gallerySampleTheme", theme_name)
    button.setAccessibleName(description)
    fluentqt.ToolTip.attach(button, description)
    glyph = "ic_fluent_weather_moon_16_regular" if is_dark else "\uE706"
    button.setProperty("gallerySampleThemeGlyph", glyph)
    button.setIconGlyph(glyph, 16)


def _sync_component_sample_theme(page: fluentqt.ScrollView) -> None:
    """Mirror GalleryComponentPage::onThemeUpdated for global changes."""

    if page._gallery_sample_theme_explicit:
        # An explicit preview override survives application-theme changes.
        for card in page._gallery_sample_cards:
            surface = card._gallery_preview_surface
            surface.setProperty(
                "fluentThemeOverride", int(page._gallery_sample_theme)
            )
            _refresh_fluent_subtree(surface)
            card._update_anchored_layout()
    else:
        # Without an override, C++ previews follow the global theme directly.
        page._gallery_sample_theme = fluentqt.current_theme()
    _update_component_theme_button(page)


def _toggle_component_sample_theme(page: fluentqt.ScrollView) -> None:
    current = page._gallery_sample_theme
    target = (
        fluentqt.Theme.Light
        if fluentqt.theme_uses_dark_appearance(current)
        else fluentqt.Theme.Dark
    )
    for card in page._gallery_sample_cards:
        surface = card._gallery_preview_surface
        surface.setProperty("fluentThemeOverride", int(target))
        _refresh_fluent_subtree(surface)
        card._update_anchored_layout()
    page._gallery_sample_theme = target
    page._gallery_sample_theme_explicit = True
    _update_component_theme_button(page)


def build_component_page(
    entry: GalleryEntry,
    navigate: Callable[[str], None],
    parent: QWidget | None = None,
    *,
    defer_samples: bool = False,
) -> fluentqt.ScrollView:
    page, layout = _scroll_page(
        "FluentQtPythonGallery.ComponentPage.{0}".format(entry.route_id)
    )
    page.setParent(parent)
    content = page._gallery_content
    category = CATEGORY_BY_ID[entry.category_id]

    theme_button = fluentqt.Button("", content)
    theme_button.setObjectName("galleryComponentPageThemeButton")
    theme_button.setFluentStyle(fluentqt.Button.ButtonStyle.Standard)
    theme_button.setFluentLayout(fluentqt.Button.ButtonLayout.IconOnly)
    theme_button.setIconGlyph(
        "ic_fluent_weather_moon_16_regular"
        if fluentqt.theme_uses_dark_appearance(fluentqt.current_theme())
        else "\uE706",
        16,
    )
    theme_button.setFixedSize(32, 32)
    header_actions = theme_button
    if entry.category_id == "spatial":
        header_actions = QWidget(content)
        actions_layout = QHBoxLayout(header_actions)
        actions_layout.setContentsMargins(0, 0, 0, 0)
        actions_layout.setSpacing(8)
        settings_button = fluentqt.Button("3D settings", header_actions)
        settings_button.setObjectName("gallerySpatialSettingsLink")
        settings_button.setIconGlyph(fluentqt.Typography.Icons.Settings)
        settings_button.clicked.connect(lambda: navigate("settings"))
        actions_layout.addWidget(settings_button)
        actions_layout.addWidget(theme_button)
    _add_page_header(layout, content, entry.title, action=header_actions)

    _add_section_heading(layout, "Overview", content)
    layout.addWidget(_body(entry.description, content))
    _add_section_heading(layout, "Use", content)
    reference = GalleryReferenceCard(entry.name, entry.category_id, content)
    layout.addWidget(reference)
    _add_section_heading(layout, "Live examples", content)
    if entry.category_id == "spatial":
        status = _body("", content)
        status.setObjectName("gallerySpatialModeStatus")
        settings = gallery_settings()

        def update_spatial_status():
            if not isValid(status):
                return
            enabled = settings.spatial_available and settings.spatial_mode_enabled
            status.setText(
                "3D is on. All examples follow Settings > 3D Gallery."
                if enabled else "2D is on. Enable 3D in Settings > 3D Gallery."
            )

        settings.spatialModeEnabledChanged.connect(update_spatial_status)
        settings.spatialAvailabilityChanged.connect(update_spatial_status)
        update_spatial_status()
        layout.addWidget(status)

    # A stable sample container keeps the footer in place while startup builds
    # one card per event-loop turn. Ordinary callers still get a complete page.
    samples = QWidget(content)
    samples.setObjectName("galleryComponentSamples")
    samples_layout = QVBoxLayout(samples)
    samples_layout.setContentsMargins(0, 0, 0, 0)
    samples_layout.setSpacing(16)
    layout.addWidget(samples)

    _add_section_heading(layout, "Category", content)
    related_route = ROUTE_BY_ID[category.id]
    category_card = _route_card(related_route, navigate, content)
    layout.addWidget(category_card)
    layout.addStretch()

    page._gallery_sample_cards = ()
    page._gallery_sample_results = ()
    page._gallery_sample_entry = entry
    page._gallery_pending_samples = list(entry.samples)
    page._gallery_samples_layout = samples_layout
    page._gallery_more_samples = None
    page._gallery_reference_card = reference
    page._gallery_category_card = category_card
    page._gallery_theme_button = theme_button
    page._gallery_sample_theme = fluentqt.current_theme()
    page._gallery_sample_theme_explicit = False
    _update_component_theme_button(page)
    theme_button.clicked.connect(lambda: _toggle_component_sample_theme(page))
    if not defer_samples:
        while page._gallery_pending_samples:
            _append_component_sample(page)
    return page


def _append_component_sample(page: fluentqt.ScrollView) -> None:
    """Construct one hidden sample; callers choose when to yield the GUI thread."""

    entry = page._gallery_sample_entry
    sample = page._gallery_pending_samples[0]
    content = page._gallery_samples_layout.parentWidget()
    card, result = _build_sample_card(entry, sample, content)
    if entry.route_id == "spatial-view" and sample.id not in {
        "spatial-view-scene", "spatial-view-cards", "spatial-view-donut",
        "spatial-view-hybrid", "spatial-view-annotations", "spatial-view-telemetry",
    }:
        if page._gallery_more_samples is None:
            more = fluentqt.Expander(content)
            more.setObjectName("galleryMoreSpatialExamples")
            more.setHeaderText("More component combinations")
            combinations = QWidget()
            combinations_layout = QVBoxLayout(combinations)
            combinations_layout.setContentsMargins(0, 0, 0, 0)
            combinations_layout.setSpacing(16)
            more.setOwnedContentWidget(combinations)
            page._gallery_samples_layout.addWidget(more)
            page._gallery_more_samples = combinations_layout
        page._gallery_more_samples.addWidget(card)
    else:
        # The collapsed extra examples always follow the primary examples,
        # even if the catalog interleaves their construction order.
        position = page._gallery_samples_layout.count()
        if page._gallery_more_samples is not None:
            position -= 1
        page._gallery_samples_layout.insertWidget(position, card)
    page._gallery_sample_cards += (card,)
    page._gallery_sample_results += (result,)
    page._gallery_pending_samples.pop(0)
    if page._gallery_sample_theme_explicit:
        card._gallery_preview_surface.setProperty(
            "fluentThemeOverride", int(page._gallery_sample_theme)
        )
        _refresh_fluent_subtree(card._gallery_preview_surface)


class _GallerySettingsPage(_GalleryContentScrollView):
    """Settings scroll surface with the same 640/520 px C++ breakpoints."""

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        layout = getattr(self, "_gallery_layout", None)
        if layout is None:
            return
        narrow = 0 < self.width() < 640
        horizontal = 24 if narrow else 48
        layout.setContentsMargins(horizontal, 24 if narrow else 34, horizontal, 48)
        for row in getattr(self, "_gallery_settings_rows", ()):
            row.set_stacked(narrow or (0 < row.width() < 520))


class _SettingsRow(fluentqt.Card):
    def __init__(
        self,
        icon_name: str,
        title: str,
        subtitle: str,
        trailing: QWidget,
        parent: QWidget,
    ) -> None:
        super().__init__(parent)
        self.setObjectName("gallerySettingsRow")
        self.setAppearance(fluentqt.Card.Appearance.Layer)
        self._trailing = trailing
        self._stacked = False
        self._grid = QGridLayout(self)
        self._grid.setContentsMargins(20, 8, 20, 8)
        self._grid.setHorizontalSpacing(16)
        self._grid.setVerticalSpacing(6)
        self._grid.setColumnStretch(1, 1)
        icon = fluentqt.FontIcon(icon_name, self)
        icon.setObjectName("gallerySettingsRowIcon")
        icon.setIconSize(16)
        icon.setFixedSize(30, 30)
        text = QWidget(self)
        text_layout = QVBoxLayout(text)
        text_layout.setContentsMargins(0, 0, 0, 0)
        text_layout.setSpacing(1)
        title_label = fluentqt.Label(title, text)
        title_label.setFluentTypography(fluentqt.FontRole.BodyStrong)
        title_label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
        subtitle_label = fluentqt.Label(subtitle, text)
        subtitle_label.setObjectName("gallerySettingsSubtitle")
        subtitle_label.setFluentTypography(fluentqt.FontRole.Caption)
        subtitle_label.setTextColorRole(
            fluentqt.Label.TextColorRole.Secondary
        )
        subtitle_label.setWordWrap(True)
        text_layout.addStretch(1)
        text_layout.addWidget(title_label)
        text_layout.addWidget(subtitle_label)
        text_layout.addStretch(1)
        self._grid.addWidget(icon, 0, 0, Qt.AlignVCenter)
        self._grid.addWidget(text, 0, 1)
        self._title_label = title_label
        self._subtitle_label = subtitle_label
        self.set_stacked(False, force=True)

    def set_stacked(self, stacked: bool, force: bool = False) -> None:
        if not force and self._stacked == bool(stacked):
            return
        self._stacked = bool(stacked)
        self._trailing.setParent(self)
        self._grid.removeWidget(self._trailing)
        if self._stacked:
            self._grid.addWidget(
                self._trailing, 1, 1, Qt.AlignRight | Qt.AlignVCenter
            )
            self.setMinimumHeight(120)
        else:
            self._grid.addWidget(
                self._trailing, 0, 2, Qt.AlignRight | Qt.AlignVCenter
            )
            self.setMinimumHeight(74)
        self._trailing.show()
        self.updateGeometry()

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self.set_stacked(0 < self.width() < 520)


class _AccentSwatch(QWidget):
    def __init__(
        self,
        color: QColor,
        selected: bool,
        on_activated: Callable[[QColor], None],
        parent: QWidget | None = None,
    ) -> None:
        super().__init__(parent)
        self._color = QColor(color)
        self._selected = bool(selected)
        self._on_activated = on_activated
        self._hovered = False
        self.setFixedSize(30, 30)
        self.setCursor(Qt.PointingHandCursor)
        self.setFocusPolicy(Qt.TabFocus)
        self.setToolTip(self._color.name(QColor.HexRgb).upper())

    def paintEvent(self, event) -> None:
        del event
        from .foundation_pages import _radii, _theme_tokens

        tokens = _theme_tokens()
        control_radius, _overlay_radius = _radii()
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing)
        fill = QRectF(self.rect()).adjusted(2.5, 2.5, -2.5, -2.5)
        if self._selected:
            painter.setPen(QPen(tokens["textPrimary"], 2.0))
            painter.setBrush(Qt.NoBrush)
            painter.drawRoundedRect(
                QRectF(self.rect()).adjusted(1, 1, -1, -1),
                control_radius + 1.5,
                control_radius + 1.5,
            )
            fill = QRectF(self.rect()).adjusted(4.5, 4.5, -4.5, -4.5)
        elif self._hovered:
            painter.setPen(QPen(tokens["strokeStrong"], 1.0))
            painter.setBrush(Qt.NoBrush)
            painter.drawRoundedRect(
                QRectF(self.rect()).adjusted(1, 1, -1, -1),
                control_radius + 1.5,
                control_radius + 1.5,
            )
        painter.setPen(QPen(QColor(0, 0, 0, 30), 1.0))
        painter.setBrush(self._color)
        painter.drawRoundedRect(fill, 5.0, 5.0)

    def enterEvent(self, event) -> None:
        super().enterEvent(event)
        self._hovered = True
        self.update()

    def leaveEvent(self, event) -> None:
        super().leaveEvent(event)
        self._hovered = False
        self.update()

    def _activate(self) -> None:
        self._on_activated(QColor(self._color))

    def mousePressEvent(self, event) -> None:
        if event.button() == Qt.LeftButton:
            self._activate()
            event.accept()
            return
        super().mousePressEvent(event)

    def keyPressEvent(self, event) -> None:
        if event.key() in (Qt.Key_Return, Qt.Key_Space):
            self._activate()
            event.accept()
            return
        super().keyPressEvent(event)


def _notify_gallery_visual_change(widget: QWidget) -> None:
    window = widget.window()
    changed = getattr(window, "_gallery_visuals_changed", None)
    if callable(changed):
        changed()
    else:
        refresh_gallery_visuals(window, visible_only=True)


class _AccentColorControl(QWidget):
    _PRESET_SWATCHES = (
        "#005FB8", "#0078D4", "#6750A4", "#007AFF",
        "#038387", "#0099BC", "#107C10", "#498205",
        "#FFB900", "#FF8C00", "#F7630C", "#CA5010",
        "#D13438", "#E81123", "#EA005E", "#E3008C",
    )

    def __init__(self, parent: QWidget) -> None:
        super().__init__(parent)
        self.setObjectName("gallerySettingsAccentControl")
        self.setCursor(Qt.PointingHandCursor)
        self.setFocusPolicy(Qt.TabFocus)
        self.setMinimumSize(64, 32)
        self.setToolTip("Accent color")
        self._hovered = False

    def sizeHint(self) -> QSize:
        return QSize(64, 32)

    def paintEvent(self, event) -> None:
        del event
        from .foundation_pages import _radii, _theme_tokens

        tokens = _theme_tokens()
        dark = fluentqt.theme_uses_dark_appearance(
            fluentqt.current_theme()
        )
        control_radius, _overlay_radius = _radii()
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing)
        box = QRectF(self.rect()).adjusted(0.5, 0.5, -0.5, -0.5)
        painter.setPen(QPen(tokens["strokeDefault"], 1.0))
        painter.setBrush(tokens["controlDefault"])
        painter.drawRoundedRect(box, control_radius, control_radius)
        if self._hovered:
            painter.setPen(Qt.NoPen)
            painter.setBrush(
                QColor(255, 255, 255, 14)
                if dark
                else QColor(0, 0, 0, 10)
            )
            painter.drawRoundedRect(box, control_radius, control_radius)
        swatch = QRectF(8, 7, 24, 18)
        painter.setPen(QPen(QColor(0, 0, 0, 30), 1.0))
        painter.setBrush(QColor(fluentqt.accent_color()))
        painter.drawRoundedRect(swatch, 4.0, 4.0)
        _draw_native_font_icon(
            painter,
            QRectF(self.width() - 22, 0, 18, self.height()),
            "\uE70D",
            12,
            tokens["textSecondary"],
            resolve_optical=False,
        )

    def enterEvent(self, event) -> None:
        self._hovered = True
        self.update()
        super().enterEvent(event)

    def leaveEvent(self, event) -> None:
        self._hovered = False
        self.update()
        super().leaveEvent(event)

    def mousePressEvent(self, event) -> None:
        if event.button() == Qt.LeftButton:
            self._open_flyout()
            event.accept()
            return
        super().mousePressEvent(event)

    def keyPressEvent(self, event) -> None:
        if event.key() in (Qt.Key_Return, Qt.Key_Space):
            self._open_flyout()
            event.accept()
            return
        super().keyPressEvent(event)

    @staticmethod
    def _same_rgb(first: QColor, second: QColor) -> bool:
        return (
            first.isValid()
            and second.isValid()
            and first.rgb() == second.rgb()
        )

    def _apply_accent(
        self, color: QColor, flyout: fluentqt.Flyout
    ) -> None:
        gallery_settings().set_accent_color(color)
        _notify_gallery_visual_change(self)
        flyout.close()

    def _reset_accent(self, flyout: fluentqt.Flyout) -> None:
        gallery_settings().reset_accent_color()
        _notify_gallery_visual_change(self)
        flyout.close()

    def _open_themes_folder(self, flyout: fluentqt.Flyout) -> None:
        folder = Path(
            QStandardPaths.writableLocation(
                QStandardPaths.StandardLocation.AppLocalDataLocation
            )
        ) / "themes"
        folder.mkdir(parents=True, exist_ok=True)
        QDesktopServices.openUrl(QUrl.fromLocalFile(str(folder)))
        flyout.close()

    def _open_flyout(self) -> None:
        flyout = fluentqt.Flyout(self.window())
        flyout.setPlacement(fluentqt.Flyout.Placement.Bottom)
        flyout.closed.connect(flyout.deleteLater)
        layout = QVBoxLayout(flyout)
        layout.setContentsMargins(16, 14, 16, 14)
        layout.setSpacing(10)

        title = fluentqt.Label("Accent color", flyout)
        title.setFluentTypography(fluentqt.FontRole.BodyStrong)
        layout.addWidget(title)

        grid = QGridLayout()
        grid.setSpacing(6)
        current = QColor(fluentqt.accent_color())
        for index, color_name in enumerate(self._PRESET_SWATCHES):
            color = QColor(color_name)
            swatch = _AccentSwatch(
                color,
                self._same_rgb(color, current),
                lambda selected, host=flyout: self._apply_accent(
                    selected, host
                ),
                flyout,
            )
            grid.addWidget(swatch, index // 4, index % 4)
        layout.addLayout(grid)

        actions = QHBoxLayout()
        actions.setSpacing(8)
        custom = fluentqt.Button("Custom…", flyout)
        custom.setFluentStyle(fluentqt.Button.ButtonStyle.Standard)
        custom.setFluentSize(fluentqt.Button.ButtonSize.Small)
        reset = fluentqt.Button("Reset", flyout)
        reset.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
        reset.setFluentSize(fluentqt.Button.ButtonSize.Small)

        def open_custom() -> None:
            flyout.close()
            _single_shot(
                0, self, lambda: self._open_custom_picker(self)
            )

        custom.clicked.connect(open_custom)
        reset.clicked.connect(lambda: self._reset_accent(flyout))
        actions.addWidget(custom)
        actions.addWidget(reset)
        actions.addStretch(1)
        layout.addLayout(actions)

        folder = fluentqt.HyperlinkButton("Open themes folder", flyout)
        folder.setFluentSize(fluentqt.Button.ButtonSize.Small)
        folder.clicked.connect(lambda: self._open_themes_folder(flyout))
        layout.addWidget(folder)
        flyout.showAt(self)

    def _open_custom_picker(self, anchor: QWidget) -> None:
        flyout = fluentqt.Flyout(self.window())
        flyout.setPlacement(fluentqt.Flyout.Placement.Bottom)
        flyout.closed.connect(flyout.deleteLater)
        layout = QVBoxLayout(flyout)
        layout.setContentsMargins(16, 14, 16, 14)
        layout.setSpacing(12)
        picker = fluentqt.ColorPicker(flyout)
        picker.setAlphaEnabled(False)
        picker.setColor(fluentqt.accent_color())
        layout.addWidget(picker)
        actions = QHBoxLayout()
        actions.addStretch(1)
        cancel = fluentqt.Button("Cancel", flyout)
        cancel.setFluentSize(fluentqt.Button.ButtonSize.Small)
        apply = fluentqt.Button("Apply", flyout)
        apply.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
        apply.setFluentSize(fluentqt.Button.ButtonSize.Small)
        cancel.clicked.connect(flyout.close)

        def apply_color() -> None:
            gallery_settings().set_accent_color(picker.color())
            _notify_gallery_visual_change(self)
            flyout.close()

        apply.clicked.connect(apply_color)
        actions.addWidget(cancel)
        actions.addWidget(apply)
        layout.addLayout(actions)
        flyout.showAt(anchor)


def _settings_choice(
    object_name: str,
    choices: Iterable[str],
    current_index: int,
    parent: QWidget,
) -> fluentqt.ComboBox:
    combo = fluentqt.ComboBox(parent)
    combo.setObjectName(object_name)
    combo.addItems(list(choices))
    combo.setCurrentIndex(current_index)
    combo.setMinimumWidth(140)
    combo.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Fixed)
    return combo


def _settings_section(title: str, parent: QWidget) -> fluentqt.Label:
    label = fluentqt.Label(title, parent)
    label.setObjectName("gallerySettingsSectionTitle")
    label.setFluentTypography(fluentqt.FontRole.BodyStrong)
    label.setMinimumHeight(24)
    return label


def build_settings_page(
    set_theme_mode: Callable[[int], None],
    set_motion_mode: Callable[[int], None],
    set_navigation_style: Callable[[int], None] | None = None,
    set_effect: Callable[[int], None] | None = None,
    set_close_behavior: Callable[[int], None] | None = None,
    parent: QWidget | None = None,
) -> fluentqt.ScrollView:
    # Import locally to keep the page module independent from the application
    # controller during startup while sharing its platform terminology.
    from .application_controller import keep_running_choice

    settings = gallery_settings()
    page = _GallerySettingsPage(parent)
    page.setObjectName("gallerySettingsPage")
    page.setWidgetResizable(True)
    page.setFrameShape(QFrame.NoFrame)
    page.setHorizontalScrollMode(fluentqt.ScrollView.ScrollMode.Disabled)
    page.setHorizontalScrollBarVisibility(
        fluentqt.ScrollView.ScrollBarVisibility.Hidden
    )
    page.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
    content = QWidget()
    content.setObjectName("gallerySettingsViewport")
    content.setAutoFillBackground(False)
    layout = QVBoxLayout(content)
    layout.setContentsMargins(48, 34, 48, 48)
    layout.setSpacing(10)
    page.setOwnedContentWidget(content)
    page._gallery_content = content
    page._gallery_layout = layout

    title = _heading("Settings", content)
    title.setObjectName("gallerySettingsTitle")
    layout.addWidget(title)
    layout.addSpacing(16)

    theme = _settings_choice(
        "gallerySettingsThemeChoice",
        ("Use system setting", "Light", "Dark", "High contrast"),
        int(settings.theme_mode),
        content,
    )
    motion = _settings_choice(
        "gallerySettingsMotionChoice",
        ("Full", "Reduced", "Disabled"),
        int(settings.motion_mode),
        content,
    )
    spatial_panel = QWidget(content)
    spatial_layout = QHBoxLayout(spatial_panel)
    spatial_layout.setContentsMargins(0, 0, 0, 0)
    spatial_layout.setSpacing(8)
    spatial_badge = SpatialSupportBadge(spatial_panel)
    spatial_badge.setObjectName("gallerySettingsSpatialSupportBadge")
    spatial = fluentqt.ToggleSwitch(spatial_panel)
    spatial.setObjectName("gallerySettingsSpatialModeToggle")
    spatial.setAccessibleName("3D Gallery")
    spatial.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
    spatial.setIsOn(settings.spatial_mode_enabled)
    spatial.toggled.connect(settings.set_spatial_mode_enabled)

    def refresh_spatial():
        if not isValid(spatial):
            return
        blocked = spatial.blockSignals(True)
        can_try = settings.spatial_available or settings.spatial_availability_pending
        spatial.setIsOn(can_try and settings.spatial_mode_enabled)
        spatial.blockSignals(blocked)
        spatial.setEnabled(can_try
                           and fluentqt.current_motion_mode() == fluentqt.MotionMode.Full
                           and fluentqt.current_theme() != fluentqt.Theme.HighContrast)

    settings.spatialAvailabilityChanged.connect(refresh_spatial)
    settings.spatialModeEnabledChanged.connect(refresh_spatial)
    settings.motionModeChanged.connect(refresh_spatial)
    settings.themeModeChanged.connect(refresh_spatial)
    refresh_spatial()
    spatial_layout.addWidget(spatial_badge)
    spatial_layout.addWidget(spatial)
    home_particles = fluentqt.ToggleSwitch(content)
    home_particles.setObjectName("gallerySettingsHomeParticlesToggle")
    home_particles.setAccessibleName("Home particle effects")
    home_particles.setAccessibleDescription("Show animated particles in the home banner")
    home_particles.setSizePolicy(QSizePolicy.Fixed, QSizePolicy.Fixed)
    home_particles.setIsOn(settings.home_particles_enabled)
    home_particles.toggled.connect(settings.set_home_particles_enabled)
    settings.homeParticlesEnabledChanged.connect(home_particles.setIsOn)
    navigation = _settings_choice(
        "gallerySettingsNavigationChoice",
        ("Left", "Top"),
        1 if settings.navigation_style == NavigationStyle.Top else 0,
        content,
    )
    effect = _settings_choice(
        "gallerySettingsEffectChoice",
        ("Normal", "Mica", "Acrylic"),
        int(settings.window_effect),
        content,
    )
    close_behavior = _settings_choice(
        "gallerySettingsCloseBehaviorChoice",
        ("Minimize window", keep_running_choice(), "Quit app"),
        int(settings.close_behavior),
        content,
    )
    theme.currentIndexChanged.connect(set_theme_mode)
    motion.currentIndexChanged.connect(set_motion_mode)
    settings.motionModeChanged.connect(motion.setCurrentIndex)
    if set_navigation_style is not None:
        navigation.currentIndexChanged.connect(set_navigation_style)
    if set_effect is not None:
        effect.currentIndexChanged.connect(set_effect)
    if set_close_behavior is not None:
        close_behavior.currentIndexChanged.connect(set_close_behavior)

    accent = _AccentColorControl(content)

    update_panel = QWidget(content)
    update_panel.setObjectName("gallerySettingsUpdateCheckControl")
    update_layout = QHBoxLayout(update_panel)
    update_layout.setContentsMargins(0, 0, 0, 0)
    update_layout.setSpacing(12)
    update_layout.setAlignment(Qt.AlignRight | Qt.AlignVCenter)
    update_checker = GalleryUpdateChecker(page)
    update_status = fluentqt.Label(
        "Current {0} / {1}".format(
            update_checker.current_version(), update_checker.platform_label()
        ),
        update_panel,
    )
    update_status.setObjectName("gallerySettingsUpdateStatus")
    update_status.setFluentTypography(fluentqt.FontRole.Caption)
    update_status.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
    update_status.setAlignment(Qt.AlignRight)
    update_status.setWordWrap(True)
    update_status.setMaximumWidth(240)
    update_status.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Fixed)
    update = fluentqt.Button("Check updates", update_panel)
    update.setObjectName("gallerySettingsCheckUpdatesButton")
    update.setFluentLayout(fluentqt.Button.ButtonLayout.IconBefore)
    update.setIconGlyph("\ue72c", 16)
    update.setMinimumWidth(148)
    update_action_url = QUrl()

    def start_update_check() -> None:
        nonlocal update_action_url
        if update_checker.is_checking():
            return
        update_action_url = QUrl()
        update_checker.check_for_updates()

    def update_check_started() -> None:
        nonlocal update_action_url
        update_action_url = QUrl()
        update_status.setText("Checking latest release...")
        update.setText("Checking")
        update.setEnabled(False)

    def update_check_finished(result: UpdateResult) -> None:
        nonlocal update_action_url
        update.setEnabled(True)
        update.setToolTip("")
        if result.status == UpdateStatus.UpdateAvailable:
            asset_url = result.asset_url or QUrl()
            release_url = result.release_url or QUrl()
            update_action_url = asset_url if asset_url.isValid() else release_url
            if asset_url.isValid():
                update_status.setText(
                    "Version {0} available / {1}".format(
                        result.latest_version, update_checker.platform_label()
                    )
                )
                update.setText("Download")
                update.setIconGlyph("\ue896", 16)
            else:
                update_status.setText(
                    "Version {0} available".format(result.latest_version)
                )
                update.setText("Open release")
                update.setIconGlyph("\ue71b", 16)
            update.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
            if update_action_url.isValid():
                update.setToolTip(update_action_url.toString())
        elif result.status == UpdateStatus.UpToDate:
            update_action_url = QUrl()
            update_status.setText(
                "Latest version {0}".format(result.current_version)
            )
            update.setFluentStyle(fluentqt.Button.ButtonStyle.Standard)
            update.setText("Check again")
            update.setIconGlyph("\ue72c", 16)
        else:
            update_action_url = QUrl()
            update_status.setText("Update check failed")
            update.setToolTip(result.message)
            update.setFluentStyle(fluentqt.Button.ButtonStyle.Standard)
            update.setText("Try again")
            update.setIconGlyph("\ue72c", 16)

    def open_update_target() -> None:
        if not update_action_url.isValid():
            start_update_check()
            return
        if not QDesktopServices.openUrl(update_action_url):
            update_status.setText("Could not open the update link.")

    update_checker.checkStarted.connect(update_check_started)
    update_checker.checkFinished.connect(update_check_finished)
    update.clicked.connect(open_update_target)
    update_layout.addWidget(update_status, 1, Qt.AlignRight | Qt.AlignVCenter)
    update_layout.addWidget(update, 0, Qt.AlignRight)

    rows = (
        _SettingsRow(
            "\uE706",
            "App theme",
            "Select which app theme to display",
            theme,
            content,
        ),
        _SettingsRow(
            "\uE790",
            "Accent color",
            "Choose the accent used by the Fluent interface",
            accent,
            content,
        ),
        _SettingsRow(
            "\uE768",
            "Motion",
            "Choose full, reduced, or disabled interface motion",
            motion,
            content,
        ),
        _SettingsRow(
            "\uE734",
            "Home particle effects",
            "Show animated particles in the home banner",
            home_particles,
            content,
        ),
        _SettingsRow(
            "\uEA37",
            "Navigation style",
            "Choose how the navigation pane is presented",
            navigation,
            content,
        ),
        _SettingsRow(
            "\uE80A",
            "Window background effect",
            "Uses the system compositor when available, otherwise a software Fluent material",
            effect,
            content,
        ),
        _SettingsRow(
            "\uE7E8",
            "Close button behavior",
            "Choose what happens when the main window is closed",
            close_behavior,
            content,
        ),
        _SettingsRow(
            "\uE895",
            "Gallery updates",
            "Check GitHub Releases and open the latest package for this platform",
            update_panel,
            content,
        ),
    )
    rows = rows[:3] + (_SettingsRow(
        fluentqt.Typography.Icons.Grid, "3D Gallery",
        "Add depth to navigation, pages and all Spatial examples.",
        spatial_panel, content,
    ),) + rows[3:]
    layout.addWidget(_settings_section("Appearance & behavior", content))
    for row in rows[:-2]:
        layout.addWidget(row)
    layout.addSpacing(10)
    layout.addWidget(_settings_section("App behavior", content))
    layout.addWidget(rows[-2])
    layout.addSpacing(10)
    layout.addWidget(_settings_section("Updates", content))
    layout.addWidget(rows[-1])
    layout.addStretch(1)
    page._gallery_settings_rows = rows
    page._gallery_settings_choices = (
        theme,
        motion,
        navigation,
        effect,
        close_behavior,
    )
    page._gallery_settings_buttons = (accent, update)
    page._gallery_update_checker = update_checker
    page._gallery_update_status = update_status
    page._gallery_update_button = update
    page._gallery_handle_update_result = update_check_finished
    return page


class _GalleryTitleContent(QWidget):
    """Title-bar chrome with the same metrics as GalleryTitleBarController."""

    def __init__(
        self,
        on_back: Callable[[], None],
        on_menu: Callable[[], None],
        on_search: Callable[[str, object], None],
        on_search_text: Callable[[str, object], None],
        search_parent: QWidget | None = None,
        parent: QWidget | None = None,
    ) -> None:
        super().__init__(parent)
        self.setObjectName("FluentQtPythonGallery.TitleContent")
        self._minimal = False
        self._back_available = False
        self._back_reveal = 0.0
        self._bar = search_parent

        back = fluentqt.Button("", self)
        back.setObjectName("GalleryTitleBar.BackButton")
        back.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
        back.setFluentLayout(fluentqt.Button.ButtonLayout.IconOnly)
        back.setFluentSize(fluentqt.Button.ButtonSize.Small)
        back.setIconGlyph("\ue830", 16)
        back.setFixedHeight(24)
        back.setFixedWidth(0)
        back.setContentOpacity(0.0)
        back.setFocusPolicy(Qt.NoFocus)
        back.clicked.connect(on_back)
        fluentqt.ToolTip.attach(back, "Back")
        back.setEnabled(False)
        back.installEventFilter(self)

        menu = fluentqt.Button("", self)
        menu.setObjectName("GalleryTitleBar.MenuButton")
        menu.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
        menu.setFluentLayout(fluentqt.Button.ButtonLayout.IconOnly)
        menu.setFluentSize(fluentqt.Button.ButtonSize.Small)
        menu.setIconGlyph("\ue700", 16)
        menu.setFixedSize(24, 24)
        menu.setFocusPolicy(Qt.NoFocus)
        menu.clicked.connect(on_menu)
        fluentqt.ToolTip.attach(menu, "Toggle navigation pane")
        menu.installEventFilter(self)

        icon = QLabel(self)
        icon.setObjectName("GalleryTitleBar.AppIcon")
        icon.setFixedSize(18, 18)
        icon.setAlignment(Qt.AlignCenter)

        title = fluentqt.Label("Fluent-Qt Gallery", self)
        title.setObjectName("GalleryTitleBar.Title")
        title.setFluentTypography(fluentqt.FontRole.Caption)
        title.setAlignment(Qt.AlignLeft | Qt.AlignVCenter)
        title.setFixedSize(144, 24)

        search = fluentqt.AutoSuggestBox(search_parent or self)
        search.setObjectName("GalleryTitleBar.SearchBox")
        search.setPlaceholderText("Search components and examples...")
        search.setSuggestions(sorted(route.title for route in ROUTES))
        search.setInputHeight(28)
        search.setQueryButtonSize(24)
        search.setClearButtonSize(24)
        search.setFixedHeight(28)
        search.setMaximumWidth(360)
        search.setFocusPolicy(Qt.ClickFocus)
        search.querySubmitted.connect(on_search)
        search.textChangedWithReason.connect(on_search_text)
        search.suggestionChosen.connect(
            lambda item: on_search(str(item), item)
        )

        self._back = back
        self._menu = menu
        self._icon = icon
        self._title = title
        self._search = search
        self._news = fluentqt.Button("What’s new", search_parent or self)
        self._news.setObjectName("GalleryTitleBar.WhatsNew")
        self._news.setAccessibleName(self._news.text())
        self._news.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
        self._news.setTextColorRole(fluentqt.Button.TextColorRole.Accent)
        self._news.setFluentSize(fluentqt.Button.ButtonSize.Small)
        self._news.setIconGlyph(ANNOUNCEMENT_ICON, 16)
        self._news.setFocusPolicy(Qt.StrongFocus)
        fluentqt.ToolTip.attach(self._news, self._news.text())
        self._news.clicked.connect(self._open_whats_new)
        self._updates_dialog = None
        self._chrome_widgets = (back, menu, icon, title, search, self._news)
        self._window_active = bool(
            self._bar is not None and self._bar.isWindowActive()
        )
        self._chrome_visible = True
        self._app_icon_revealed = True
        self._chrome_reveal_opacity = 1.0
        self._back_animation = QVariantAnimation(self)
        self._back_animation.valueChanged.connect(self._apply_back_reveal)
        self._chrome_animation = QVariantAnimation(self)
        self._chrome_animation.setEasingCurve(QEasingCurve.OutCubic)
        self._chrome_animation.valueChanged.connect(
            self._set_chrome_reveal_opacity
        )
        if self._bar is not None:
            active_changed = getattr(self._bar, "windowActiveChanged", None)
            if active_changed is not None:
                active_changed.connect(self._set_window_active)
            self._bar.systemReservedLeadingWidthChanged.connect(self._update_geometry)
            self._bar.systemReservedTrailingWidthChanged.connect(self._update_geometry)
        self.refresh_display_scale()
        self._apply_chrome_opacity()

    def eventFilter(self, watched, event) -> bool:
        if watched in (self._back, self._menu):
            if event.type() == QEvent.Type.MouseButtonPress:
                self._start_button_press(watched)
        return super().eventFilter(watched, event)

    @staticmethod
    def _start_button_press(button: fluentqt.Button) -> None:
        if not button.isEnabled():
            return
        animation = getattr(button, "_gallery_title_press_animation", None)
        if animation is None:
            animation = QPropertyAnimation(button, b"iconScale", button)
            animation.setObjectName("galleryTitleBarButtonPressAnimation")
            animation.finished.connect(lambda: button.setIconScale(1.0))
            button._gallery_title_press_animation = animation
        animation.stop()
        button.setIconScale(1.0)
        animation.setEasingCurve(QEasingCurve.OutCubic)
        animation.setStartValue(1.0)
        animation.setKeyValueAt(0.4, 0.86)
        animation.setEndValue(1.0)
        start_finite_transition(
            animation,
            100,
            complete_disabled=lambda: button.setIconScale(1.0),
        )

    def _open_whats_new(self):
        if self._updates_dialog is not None and isValid(self._updates_dialog):
            return
        dialog = GalleryWhatsNew(self._news)
        self._updates_dialog = dialog
        dialog.finished.connect(dialog.deleteLater)
        dialog.open()

    def _set_window_active(self, active: bool) -> None:
        self._window_active = bool(active)
        self._apply_chrome_opacity()

    def refresh_display_scale(self) -> None:
        source = self._bar if self._bar is not None else self
        self._icon.setPixmap(
            app_icon_pixmap(18, source.devicePixelRatioF())
        )

    def _set_chrome_reveal_opacity(self, value: object) -> None:
        self._chrome_reveal_opacity = max(
            0.0, min(1.0, float(value))
        )
        self._apply_chrome_opacity()

    def set_chrome_visible(
        self, visible: bool, animated: bool = False
    ) -> None:
        visible = bool(visible)
        self._chrome_animation.stop()
        self._chrome_visible = visible
        if not visible:
            self._chrome_reveal_opacity = 0.0
            for widget in self._chrome_widgets:
                widget.setGraphicsEffect(None)
                widget.hide()
            return

        self._back.show()
        self._menu.setVisible(not getattr(self, "_top_navigation", False))
        self._icon.show()
        self._title.setVisible(not self._minimal)
        self._update_geometry()
        if not animated:
            self._set_chrome_reveal_opacity(1.0)
            return
        self._set_chrome_reveal_opacity(0.0)
        self._chrome_animation.setStartValue(0.0)
        self._chrome_animation.setEndValue(1.0)
        start_finite_transition(
            self._chrome_animation,
            250,
            complete_disabled=lambda: self._set_chrome_reveal_opacity(1.0),
        )

    def _apply_chrome_opacity(self) -> None:
        if not self._chrome_visible:
            return
        activation_opacity = 1.0 if self._window_active else 0.55
        opacity = self._chrome_reveal_opacity * activation_opacity
        for widget in self._chrome_widgets:
            widget_opacity = (
                0.0 if widget is self._icon and not self._app_icon_revealed else opacity
            )
            if abs(widget_opacity - 1.0) <= 0.0001:
                widget.setGraphicsEffect(None)
                continue
            effect = widget.graphicsEffect()
            if not isinstance(effect, QGraphicsOpacityEffect):
                effect = QGraphicsOpacityEffect(widget)
                widget.setGraphicsEffect(effect)
            effect.setOpacity(widget_opacity)

    @property
    def app_icon_widget(self) -> QWidget:
        return self._icon

    def set_app_icon_revealed(self, revealed: bool) -> None:
        self._app_icon_revealed = bool(revealed)
        self._apply_chrome_opacity()

    @property
    def search_box(self) -> fluentqt.AutoSuggestBox:
        return self._search

    def set_back_available(self, available: bool) -> None:
        available = bool(available)
        if self._back_available == available:
            return
        self._back_available = available
        self._back.setEnabled(available)
        self._back_animation.stop()
        self._back_animation.setEasingCurve(
            QEasingCurve.Type.OutCubic
            if available
            else QEasingCurve.Type.InOutSine
        )
        self._back_animation.setStartValue(self._back_reveal)
        target_reveal = 1.0 if available else 0.0
        self._back_animation.setEndValue(target_reveal)
        start_finite_transition(
            self._back_animation,
            250,
            complete_disabled=lambda: self._apply_back_reveal(target_reveal),
        )

    def _apply_back_reveal(self, value: object) -> None:
        self._back_reveal = max(0.0, min(1.0, float(value)))
        self._back.setContentOpacity(self._back_reveal)
        self._update_geometry()

    def set_minimal(self, minimal: bool) -> None:
        self._minimal = bool(minimal)
        self._title.setVisible(self._chrome_visible and not self._minimal)
        self._update_geometry()

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self._update_geometry()

    def _update_geometry(self) -> None:
        bar = self._bar or self.parentWidget()
        if not self._chrome_visible:
            for widget in self._chrome_widgets:
                widget.hide()
            refresh_exclusions = getattr(bar, "refreshChromeExclusions", None)
            if callable(refresh_exclusions):
                refresh_exclusions()
            return
        leading = 0
        trailing = 0
        if bar is not None:
            leading_getter = getattr(bar, "systemReservedLeadingWidth", None)
            trailing_getter = getattr(bar, "systemReservedTrailingWidth", None)
            if callable(leading_getter):
                leading = leading_getter()
            if callable(trailing_getter):
                trailing = trailing_getter()

        content_origin_x = self.mapTo(bar, QPoint(0, 0)).x() if bar else 0
        x = leading + 8
        y_button = max(0, (self.height() - 24) // 2)
        back_width = round(self._back_reveal * 24)
        back_gap = round(self._back_reveal * 8)
        self._back.setFixedWidth(back_width)
        self._back.setGeometry(
            x - content_origin_x,
            y_button,
            back_width,
            24,
        )
        x += back_width + back_gap
        self._menu.setVisible(not getattr(self, "_top_navigation", False))
        if not self._menu.isHidden():
            self._menu.setGeometry(x - content_origin_x, y_button, 24, 24)
            x += 32
        bar_width = bar.width() if bar is not None else self.width()
        compact = bar_width <= 640
        action_width = 32 if compact else 109
        end_margin = 12 if trailing else (10 if compact else 20)
        action_x = bar_width - trailing - end_margin - action_width
        right = action_x - 8
        self._news.setFluentLayout(
            fluentqt.Button.ButtonLayout.IconOnly if compact else fluentqt.Button.ButtonLayout.IconBefore
        )
        self._news.setGeometry(action_x, (self.height() - 32) // 2, action_width, 32)
        self._icon.setVisible(not compact)
        self._icon.setGeometry(
            x - content_origin_x,
            max(0, (self.height() - 18) // 2),
            18,
            18,
        )
        if not compact:
            x += 26
        show_title = not compact and not self._minimal and right - x - 152 >= 180
        self._title.setVisible(show_title)
        if show_title:
            self._title.setGeometry(
                x - content_origin_x,
                max(0, (self.height() - 24) // 2),
                144,
                24,
            )
            x += 152

        self._news.setVisible(action_x >= x)
        available = right - x
        show_search = available >= (160 if compact else 180)
        self._search.setVisible(show_search)
        if show_search:
            width = min(available, max(180, min(360, available - 12)))
            centered = (bar_width - width) // 2
            search_x = centered if x <= centered <= right - width else x
            self._search.setGeometry(
                search_x,
                max(0, ((bar.height() if bar is not None else self.height()) - 28) // 2),
                width,
                28,
            )
            self._search.raise_()
        refresh_exclusions = getattr(bar, "refreshChromeExclusions", None)
        if callable(refresh_exclusions):
            refresh_exclusions()


class _PassivePageObserver(QObject):
    """Pin a used page without intercepting application-wide paint or input events."""

    LIMIT = 12
    _categories = frozenset((
        "basic-input", "charts", "date-time", "status-info",
        "scrolling", "menus-toolbars", "collections",
    ))
    _input = frozenset((
        QEvent.MouseButtonPress, QEvent.MouseButtonDblClick, QEvent.TouchBegin,
        QEvent.TabletPress, QEvent.KeyPress, QEvent.InputMethod,
        QEvent.ContextMenu, QEvent.DragEnter, QEvent.Drop, QEvent.Shortcut,
    ))

    @classmethod
    def eligible(cls, route_id: str) -> bool:
        entry = ENTRY_BY_ROUTE_ID.get(route_id)
        return entry is not None and (
            (entry.category_id in cls._categories and route_id != "data-grid")
            or route_id in ("card", "divider", "expander", "accordion")
        )

    def __init__(self, page: QWidget, recency: dict[str, None], route_id: str) -> None:
        super().__init__(page)
        self._recency = recency
        self._route_id = route_id
        recency[route_id] = None
        for child in page.findChildren(QWidget):
            if isinstance(child, QAbstractButton):
                child.clicked.connect(self._mark_used)
                child.toggled.connect(self._mark_used)
            elif isinstance(child, QSlider):
                child.valueChanged.connect(self._mark_used)
            elif isinstance(child, QComboBox):
                child.currentIndexChanged.connect(self._mark_used)
            elif isinstance(child, QLineEdit):
                child.textEdited.connect(self._mark_used)
            elif isinstance(child, fluentqt.ToggleSwitch):
                child.toggled.connect(self._mark_used)
            elif isinstance(child, fluentqt.RatingControl):
                child.valueChanged.connect(self._mark_used)
            elif isinstance(child, fluentqt.RangeSlider):
                child.valuesChanged.connect(self._mark_used)
            elif isinstance(child, QAbstractItemView) and child.selectionModel() is not None:
                child.selectionModel().selectionChanged.connect(self._mark_used)
            if (
                child.focusPolicy() != Qt.NoFocus
                or child.testAttribute(Qt.WA_AcceptTouchEvents)
                or child.objectName() in ("gallerySamplePreviewWidget", "qt_scrollarea_viewport")
            ):
                child.installEventFilter(self)

    def _mark_used(self) -> None:
        if self._route_id in self._recency:
            del self._recency[self._route_id]
            self.deleteLater()

    def eventFilter(self, watched, event) -> bool:
        kind = event.type()
        if kind in self._input or (
            kind == QEvent.Wheel
            and (watched.hasFocus() or event.modifiers() & Qt.ControlModifier)
        ):
            self._mark_used()
        return False


class GalleryWindow(fluentqt.Window):
    """Fluent window presenting the C++ Gallery route and sample ledger."""

    prewarmFailed = Signal(str, str)

    def __init__(self, startup_visuals: bool | None = None) -> None:
        super().__init__()
        self._spatial_session = None
        if SPATIAL_AVAILABLE:
            from fluentqt.spatial import SpatialSession
            self._spatial_session = SpatialSession(self, self)
            activated = self._spatial_session.activate()
            if (activated and os.environ.get("FLUENT_QT_GALLERY_DISABLE_3D", "0") == "0"
                    and not QApplication.instance().property("fluentqtGalleryGraphicsBackendFailure")):
                from fluentqt._fluentqt import fluent as _native_fluent
                # The Gallery's private compositor retains its RHI preference.
                _native_fluent._SpatialTextureHost.prepareWindow(self)
        self._settings = gallery_settings()
        self._startup_visuals = (
            persistence_available()
            if startup_visuals is None
            else bool(startup_visuals)
        )
        self.setObjectName("galleryWindow")
        self.setWindowTitle("Fluent-Qt Gallery")
        self.setWindowIcon(app_icon())
        self.resize(1180, 760)
        self.setMinimumSize(460, 500)
        self._commands: GalleryCommands | None = None
        self._interface_zoom_controller: GalleryInterfaceZoomController | None = None
        self._back_command: QAction | None = None
        self._toggle_navigation_command: QAction | None = None
        use_custom_chrome = sys.platform.startswith(("win", "linux"))
        self.setCustomWindowChromeEnabled(use_custom_chrome)
        self.setChromeInteractive(True)
        caption_tooltips = getattr(self, "setCaptionButtonToolTips", None)
        if use_custom_chrome and callable(caption_tooltips):
            caption_tooltips("Minimize", "Maximize", "Close", "Restore")
        caption_accessible = getattr(
            self, "setCaptionButtonAccessibleNames", None
        )
        if use_custom_chrome and callable(caption_accessible):
            caption_accessible("Minimize", "Maximize", "Close", "Restore")
        effects = (
            fluentqt.BackdropEffect.Solid,
            fluentqt.BackdropEffect.Mica,
            fluentqt.BackdropEffect.Acrylic,
        )
        self.setBackdropEffect(effects[int(self._settings.window_effect)])
        self._editing_command_router = gallery_window_editing_command_router(
            self
        )

        self._pages: dict[str, tuple[int, QWidget]] = {}
        self._passive_pages: dict[str, None] = {}
        self._current_route = ""
        self._history: list[str] = []
        self._splash: GallerySplashScreen | None = None
        self._dismissal_splash: GallerySplashScreen | None = None
        self._skeleton: tuple[int, GalleryPageSkeleton] | None = None
        self._intro_tour: GalleryIntroTour | None = None
        self._startup_finished = not self._startup_visuals
        self._startup_visible_timer = QElapsedTimer()
        self._startup_ready_timer = QElapsedTimer()
        self._startup_finish_timer = QTimer(self)
        self._startup_finish_timer.setSingleShot(True)
        self._startup_finish_timer.setTimerType(Qt.PreciseTimer)
        self._startup_finish_timer.timeout.connect(self._finish_startup)
        fluentqt.motion_policy().modeChanged.connect(
            self._schedule_startup_finish
        )
        self._navigation_request_id = 0
        self._cold_page: tuple[str, QWidget] | None = None
        self._prewarm_queue: list[str] = []
        self._prewarm_total = 0
        self._prewarm_done = 0
        self._prewarm_page: tuple[str, QWidget] | None = None
        self._prewarm_failures: dict[str, str] = {}
        self._prewarm_started = False
        self._prewarm_step_timer = QTimer(self)
        self._prewarm_step_timer.setSingleShot(True)
        self._prewarm_step_timer.timeout.connect(self._prewarm_next_route)
        self._prewarm_paused = False
        self._prewarm_resume_timer = QTimer(self)
        self._prewarm_resume_timer.setSingleShot(True)
        self._prewarm_resume_timer.setInterval(200)
        self._prewarm_resume_timer.timeout.connect(self._resume_prewarm)
        self._navigation_compact_release_timer = QTimer(self)
        self._navigation_compact_release_timer.setInterval(16)
        self._navigation_compact_release_timer.timeout.connect(
            self._release_navigation_compact_state
        )
        self._visual_generation = 0
        self._page_visual_generations: dict[str, int] = {}
        self._build_title_bar()
        self._build_navigation_shell()
        self._apply_navigation_style(self._settings.navigation_style)
        self._install_commands()
        if self._startup_visuals:
            self._start_startup()
        self.navigate("home", record_history=False)
        self._spatial_controller = None
        if SPATIAL_AVAILABLE:
            from .spatial_controller import GallerySpatialController
            self._spatial_controller = GallerySpatialController(self, self._navigation_view)
        else:
            self._settings.set_spatial_availability(
                False, "This FluentQt installation does not include Spatial. Using the 2D Gallery."
            )

    def _start_startup(self) -> None:
        self._startup_finished = False
        self._title_content.set_chrome_visible(False)
        # Match GalleryWindow::installSplashScreen: the startup surface belongs
        # to Window's client-area host, above the complete NavigationView.  The
        # NavigationView content host is only the right-hand page surface and
        # would leave the navigation pane visibly loaded beside the spinner.
        splash = GallerySplashScreen(self.contentHost())
        splash.setTransitionTarget(self._title_content.app_icon_widget)
        self._title_content.set_app_icon_revealed(False)
        splash.dismissed.connect(self._startup_dismissed)
        splash.replaced.connect(self._startup_replaced)
        splash.installEventFilter(self)
        splash.show()
        splash.raise_()
        self._splash = splash
        # Same bounded startup set as C++: Home and Settings, not every demo.
        prioritized = ["home", "settings"]
        self._prewarm_queue = prioritized
        self._prewarm_total = len(prioritized)
        self._prewarm_done = 0
        splash.set_progress(0, self._prewarm_total)

    def eventFilter(self, watched, event) -> bool:
        if (
            watched is getattr(self, "_splash", None)
            and event.type() == QEvent.Paint
            and not self._prewarm_started
        ):
            # Do not spend the first visible frame constructing pages. A posted
            # timer runs after the splash's own paint has returned.
            self._prewarm_started = True
            self._schedule_prewarm_step()
        return super().eventFilter(watched, event)

    def _schedule_prewarm_step(self) -> None:
        if (
            self._splash is not None
            and self._prewarm_started
            and not self._startup_ready_timer.isValid()
            and not self._prewarm_paused
            and self.isVisible()
            and not self.isMinimized()
        ):
            self._prewarm_step_timer.start(0)

    def _prewarm_next_route(self) -> None:
        self._prewarm_step_timer.stop()
        if (
            self._splash is None
            or self._startup_ready_timer.isValid()
            or self._prewarm_paused
            or not self._prewarm_started
            or not self.isVisible()
            or self.isMinimized()
        ):
            return
        if self._prewarm_page is None and not self._prewarm_queue:
            self._splash.set_progress(self._prewarm_done, self._prewarm_total)
            self._startup_ready_timer.start()
            self._schedule_startup_finish()
            return
        route_id = (
            self._prewarm_page[0] if self._prewarm_page is not None
            else self._prewarm_queue.pop(0)
        )
        ready = True
        try:
            if self._prewarm_page is None:
                if route_id not in self._pages:
                    page = self._create_page(route_id, defer_samples=True)
                    page.setParent(self._content_host)
                    page.hide()
                    self._prewarm_page = (route_id, page)
                    self._schedule_prewarm_step()
                    return
            else:
                page = self._prewarm_page[1]
                if getattr(page, "_gallery_pending_samples", ()):
                    _append_component_sample(page)
                    self._schedule_prewarm_step()
                    return
                if getattr(page, "_gallery_pending_entries", ()):
                    _append_entry_card(page, self.navigate)
                    self._schedule_prewarm_step()
                    return
                # Flush the first layout separately from the final sample. No
                # partially built page enters the visible stack or route cache.
                page.resize(self._content_host.contentsRect().size())
                page.grab(QRect(0, 0, 1, 1))
                self._publish_page(route_id, page)
                self._prewarm_page = None
        except Exception as error:
            ready = False
            if self._prewarm_page is not None:
                self._prewarm_page[1].deleteLater()
                self._prewarm_page = None
            detail = "{0}: {1}".format(type(error).__name__, error)
            self._prewarm_failures[route_id] = detail
            self.setProperty("galleryPrewarmFailedRoutes", list(self._prewarm_failures))
            page, layout = _scroll_page("galleryPageLoadError")
            layout.addWidget(_heading("This page could not be prepared", page))
            layout.addWidget(_body(ROUTE_BY_ID[route_id].title + ": " + detail, page))
            page.setProperty("galleryPrewarmError", detail)
            self._publish_page(route_id, page)
            self.prewarmFailed.emit(route_id, detail)
            self._splash.setText(
                "Some pages could not be prepared. Opening available pages."
            )
        if ready:
            self._prewarm_done += 1
        self._splash.set_progress(self._prewarm_done, self._prewarm_total)
        if self._current_route == route_id:
            self._show_content_page(self._pages[route_id][0])
            self._pages[route_id][1].hide()
            self._refresh_route_visuals(route_id)
        self._schedule_prewarm_step()

    def _schedule_startup_finish(self) -> None:
        if (
            self._startup_finished
            or self._splash is None
            or not self._startup_ready_timer.isValid()
            or not self._startup_visible_timer.isValid()
            or not self.isVisible()
            or self.isMinimized()
        ):
            return
        branded = (
            fluentqt.current_motion_mode() == fluentqt.MotionMode.Full
            and self._splash.presentation()
            == fluentqt.SplashScreen.Presentation.Branded
        )
        # Match the C++ shell: loading counts towards presentation time.
        # Reduced motion and Simple retain the brief compositor hold.
        remaining = max(
            0,
            (1400 if branded else 0) - self._startup_visible_timer.elapsed(),
            (250 if branded else 120) - self._startup_ready_timer.elapsed(),
        )
        self._startup_finish_timer.start(remaining)

    def _finish_startup(self) -> None:
        if (
            self._startup_finished
            or self._splash is None
        ):
            return
        self._startup_finished = True
        self._startup_finish_timer.stop()
        self._prewarm_step_timer.stop()
        self._prewarm_resume_timer.stop()
        self._prewarm_paused = False
        current_page = self._pages.get(self._current_route)
        if current_page is not None:
            current_page[1].show()
        self._title_content.set_chrome_visible(True, animated=True)
        reapply = getattr(self, "reapplySystemBackdrop", None)
        if callable(reapply):
            reapply()
        splash = self._splash
        self._splash = None
        if splash is not None:
            self._dismissal_splash = splash
            splash.cache_dismissal_content(self._navigation_view)
            splash.dismiss()

    def _startup_replaced(self) -> None:
        self._finish_startup()
        self._prewarm_queue.clear()
        if self._prewarm_page is not None:
            self._prewarm_page[1].deleteLater()
            self._prewarm_page = None
        if self._current_route not in self._pages:
            index, page = self._ensure_page(self._current_route)
            self._show_content_page(index)
            page.show()
        self._dismissal_splash = None
        self._title_content.set_app_icon_revealed(True)
        if self._spatial_controller is not None:
            _single_shot(0, self._spatial_controller, self._spatial_controller.start_presentation)

    def _startup_dismissed(self) -> None:
        self._dismissal_splash = None
        self._title_content.set_app_icon_revealed(True)
        if self._prewarm_failures:
            fluentqt.Toast.showToast(
                self,
                "{0} Gallery page(s) could not be prepared. Open the page for details.".format(
                    len(self._prewarm_failures)
                ),
                fluentqt.Toast.Severity.Warning,
                6000,
            )
        if self._spatial_controller is not None:
            _single_shot(0, self._spatial_controller, self._spatial_controller.start_presentation)
        if not self._settings.intro_completed:
            _single_shot(480, self, self._maybe_start_intro_tour)

    def _maybe_start_intro_tour(self) -> None:
        if self._intro_tour is not None:
            return
        steps = [
            TourStep(
                None,
                "\ue899",
                "Welcome to Fluent Gallery",
                "A live catalog of Fluent controls for Qt, with runnable "
                "samples. Here's a 15-second tour of the essentials.",
                fluentqt.CoachMark.Placement.Auto,
                True,
            ),
            TourStep(
                self._search,
                "\ue721",
                "Search",
                "Find any control or sample by name — just start typing.",
                fluentqt.CoachMark.Placement.Bottom,
            ),
            TourStep(
                self._navigation_view.mainChromeWidget(),
                "\ue71d",
                "Browse by category",
                "Controls are grouped by category here. Expand one to "
                "explore its samples.",
                (fluentqt.CoachMark.Placement.Bottom
                 if self._navigation_view.effectiveDisplayMode() == fluentqt.NavigationView.DisplayMode.Top
                 else fluentqt.CoachMark.Placement.Right),
            ),
            TourStep(
                self._navigation_view.footerChromeWidget(),
                "\ue713",
                "Make it yours",
                "Switch between light and dark theme and adjust "
                "preferences in Settings.",
                (fluentqt.CoachMark.Placement.Bottom
                 if self._navigation_view.effectiveDisplayMode() == fluentqt.NavigationView.DisplayMode.Top
                 else fluentqt.CoachMark.Placement.Right),
            ),
        ]
        tour = GalleryIntroTour(self, self)
        tour.set_steps(steps)
        tour.finished.connect(self._finish_intro_tour)
        self._intro_tour = tour
        tour.start()

    def _finish_intro_tour(self) -> None:
        self._settings.set_intro_completed(True)

    def _defer_prewarm_during_interaction(self) -> None:
        if (
            getattr(self, "_splash", None) is None
            or self._startup_ready_timer.isValid()
        ):
            return
        self._prewarm_paused = True
        self._prewarm_resume_timer.start()

    def event(self, event: QEvent) -> bool:
        result = super().event(event)
        if (
            event.type() == QEvent.WindowStateChange
            and hasattr(self, "_prewarm_step_timer")
        ):
            if self.isMinimized():
                self._prewarm_step_timer.stop()
                self._startup_finish_timer.stop()
            else:
                self._schedule_prewarm_step()
                self._schedule_startup_finish()
        if is_display_scale_change_event(event):
            # QWidget's DPR changes after the native event has propagated. Match
            # the C++ Gallery by rebuilding DPR-tagged pixmaps on the next turn.
            _single_shot(0, self, self._refresh_display_scale_assets)
        return result

    def _refresh_display_scale_assets(self) -> None:
        if not hasattr(self, "_title_content"):
            return
        refresh_gallery_display_scale(self, visible_only=True)

    def _resume_prewarm(self) -> None:
        self._prewarm_paused = False
        # Resume the state machine even when the queue drained while a window
        # move/resize had it paused.  The next tick emits the same finished
        # transition as GalleryContentPresenter instead of stranding splash.
        self._schedule_prewarm_step()

    def moveEvent(self, event) -> None:
        super().moveEvent(event)
        self._defer_prewarm_during_interaction()

    def showEvent(self, event) -> None:
        super().showEvent(event)
        if getattr(self, "_splash", None) is not None:
            if not self._startup_visible_timer.isValid():
                self._startup_visible_timer.start()
            self._schedule_startup_finish()
            self._schedule_prewarm_step()

    def hideEvent(self, event) -> None:
        super().hideEvent(event)
        if hasattr(self, "_prewarm_step_timer"):
            self._prewarm_step_timer.stop()
            self._prewarm_resume_timer.stop()
            self._startup_finish_timer.stop()
            self._prewarm_paused = False

    def resizeEvent(self, event) -> None:
        super().resizeEvent(event)
        self._defer_prewarm_during_interaction()

    def _build_title_bar(self) -> None:
        bar = self.titleBar()
        content = _GalleryTitleContent(
            self.navigate_back,
            self._toggle_navigation_pane,
            self._submit_search,
            self._filter_search_suggestions,
            search_parent=bar,
        )
        bar.setTitleBarHeight(TITLE_BAR_HEIGHT)
        bar.setContentWidget(content)
        content.show()
        content._update_geometry()
        self._title_content = content
        self._back_button = content._back
        self._menu_button = content._menu
        self._search = content.search_box

    def _install_commands(self) -> None:
        commands = GalleryCommands(self)
        self._commands = commands
        if supports_interface_zoom():
            zoom = GalleryInterfaceZoomController(self, self._settings)
            self._interface_zoom_controller = zoom
            for action in zoom.commands():
                commands.add_action(CommandGroup.View, action)
        toggle = commands.add_command(
            CommandGroup.View,
            "galleryToggleNavigationAction",
            "Toggle Navigation Pane",
        )
        toggle.triggered.connect(self._toggle_navigation_pane)
        self._toggle_navigation_command = toggle

        # Platform Back bindings, without Backspace: a bare Backspace would
        # leave the page whenever focus is outside a text field.
        back_keys = [
            key
            for key in QKeySequence.keyBindings(QKeySequence.StandardKey.Back)
            if key != QKeySequence(Qt.Key_Backspace)
        ]
        back = commands.add_command(
            CommandGroup.Go, "galleryBackAction", "Back", back_keys
        )
        back.triggered.connect(self.navigate_back)
        self._back_command = back
        search = commands.add_command(
            CommandGroup.Go,
            "gallerySearchAction",
            "Search",
            (
                QKeySequence(Qt.CTRL | Qt.Key_K),
            ),
        )
        search.triggered.connect(self._focus_search)
        home = commands.add_command(CommandGroup.Go, "galleryHomeAction", "Home")
        home.triggered.connect(lambda: self.navigate("home"))
        settings = commands.add_command(
            CommandGroup.Go,
            "gallerySettingsAction",
            "Settings",
            (QKeySequence(Qt.CTRL | Qt.Key_Comma),),
        )
        # macOS moves this command to the application menu, where Settings belongs.
        settings.setMenuRole(QAction.MenuRole.PreferencesRole)
        settings.triggered.connect(lambda: self.navigate("settings"))

        updates = commands.add_command(CommandGroup.Help, "galleryWhatsNewAction", "What’s new")
        updates.triggered.connect(self._title_content._open_whats_new)
        shortcuts = commands.add_command(
            CommandGroup.Help,
            "galleryKeyboardShortcutsAction",
            "Keyboard Shortcuts",
            (
                QKeySequence(Qt.CTRL | Qt.SHIFT | Qt.Key_P),
                QKeySequence(Qt.CTRL | Qt.Key_Slash),
            ),
        )
        shortcuts.triggered.connect(self.show_command_palette)
        self._update_navigation_commands()

    def show_command_palette(self) -> None:
        """Open the searchable list of window commands and their shortcuts."""

        if self._commands is not None:
            self._commands.show_palette()

    def _focus_search(self) -> None:
        search = self._search
        if search is None or not search.isVisible():
            return
        search.setFocus(Qt.ShortcutFocusReason)
        if isinstance(search, QLineEdit):
            search.selectAll()

    def _update_navigation_commands(self) -> None:
        if self._back_command is not None:
            self._back_command.setEnabled(bool(self._history))
        if self._toggle_navigation_command is not None:
            self._toggle_navigation_command.setEnabled(
                self._navigation_view.effectiveDisplayMode()
                != fluentqt.NavigationView.DisplayMode.Top
            )

    def _build_navigation_shell(self) -> None:
        nav = fluentqt.NavigationView()
        nav.setObjectName("galleryNavigationView")
        nav.setDisplayMode(fluentqt.NavigationView.DisplayMode.Auto)
        nav.setCompactModeThresholdWidth(640)
        nav.setExpandedModeThresholdWidth(1008)
        nav.setExpandedPaneWidth(260)
        nav.setCompactPaneWidth(48)
        nav.setAnimationEnabled(True)

        foundation_children = tuple(
            (route.id, route.title)
            for route in ROUTES
            if route.parent_id == "foundation"
        )
        categories = tuple(
            (
                category.id,
                category.title,
                tuple(
                    (entry.route_id, entry.title)
                    for entry in entries_for_category(category.id)
                ),
            )
            for category in CATEGORIES
            if category.id != "foundation" and not category.plugin
        )
        plugin_categories = tuple(
            (category.id, category.title,
             tuple((entry.route_id, entry.title) for entry in entries_for_category(category.id)))
            for category in CATEGORIES if category.plugin
        )
        main = GalleryNavigationPane(
            categories, foundation_children, nav, plugin_categories=plugin_categories
        )
        footer = GalleryNavigationFooter(nav)
        top_main_items = (
            (
                "home",
                "Home",
                route_icon_name("home"),
                (),
            ),
            (
                "foundation",
                "Foundation",
                route_icon_name("foundation"),
                foundation_children,
            ),
        )
        if plugin_categories:
            top_main_items += (("plugins", "Plugins", route_icon_name("plugins"),
                                tuple((category_id, title) for category_id, title, _ in plugin_categories)),)
        top_main_items += (("all-controls", "All", route_icon_name("all-controls"), ()),) + tuple(
            (
                category_id,
                title,
                route_icon_name(category_id),
                child_routes,
            )
            for category_id, title, child_routes in categories
        )
        descendants = tuple(
            (route.id, tuple((child.id, child.title) for child in ROUTES if child.parent_id == route.id))
            for route in ROUTES
            if any(child.parent_id == route.id for child in ROUTES)
        )
        top_main = GalleryTopNavigationPane(
            top_main_items, nav, descendants=descendants,
            route_groups=tuple((route.id, route.group) for route in ROUTES),
        )
        top_main.setObjectName("galleryTopMainNavigationPane")
        top_footer = GalleryTopNavigationPane(
            (
                (
                    "settings",
                    "Settings",
                    route_icon_name("settings"),
                    (),
                ),
            ),
            nav,
        )
        top_footer.setObjectName("galleryTopFooterNavigationPane")
        top_main.hide()
        top_footer.hide()
        main.routeActivated.connect(self.navigate)
        footer.routeActivated.connect(self.navigate)
        top_main.routeActivated.connect(self.navigate)
        top_footer.routeActivated.connect(self.navigate)

        nav.setOwnedMainChromeWidget(main)
        nav.setOwnedFooterChromeWidget(footer)
        nav.effectiveDisplayModeChanged.connect(self._navigation_mode_changed)
        nav.paneOpenChanged.connect(self._navigation_pane_changed)
        nav.setPaneOpen(True)
        main.set_compact(False)
        footer.set_compact(False)

        self.setContentWidget(nav)
        self._navigation_view = nav
        self._main_navigation_pane = main
        self._footer_navigation_pane = footer
        self._top_main_navigation_pane = top_main
        self._top_footer_navigation_pane = top_footer
        self._content_host = nav.contentHost()
        self._content_host.setTransitionAnimationEnabled(False)

    @property
    def current_route(self) -> str:
        return self._current_route

    def all_route_ids(self) -> tuple[str, ...]:
        return tuple(route.id for route in ROUTES)

    def _show_content_page(self, index: int) -> None:
        self._content_host.setCurrentIndex(index, 0, False)
        if self._current_route in self._passive_pages:
            del self._passive_pages[self._current_route]
            self._passive_pages[self._current_route] = None
        controller = getattr(self, "_spatial_controller", None)
        if controller is not None and isValid(controller):
            controller.sync_content_capabilities()

    def _ensure_page(self, route_id: str) -> tuple[int, QWidget]:
        existing = self._pages.get(route_id)
        if existing is not None:
            return existing
        if self._prewarm_page is not None and self._prewarm_page[0] == route_id:
            raise RuntimeError("Gallery route is still being prepared: " + route_id)
        return self._publish_page(route_id, self._create_page(route_id))

    def _create_page(
        self, route_id: str, *, defer_samples: bool = False
    ) -> QWidget:
        route = ROUTE_BY_ID.get(route_id)
        if route is None:
            raise KeyError("Unknown native Gallery route: {0}".format(route_id))
        if route.kind == "home":
            page = build_home_page(self.navigate)
        elif route.kind == "foundation":
            page = build_foundation_page(self.navigate, defer_entries=defer_samples)
        elif route.kind == "foundation-topic":
            page = build_foundation_topic_page(route, self.navigate)
        elif route.kind == "all-controls":
            page = build_all_controls_page(self.navigate, defer_entries=defer_samples)
        elif route.kind == "category":
            entries = (tuple(child for child in ROUTES if child.parent_id == route.id)
                       if route.id == "plugins" else entries_for_category(route.id))
            page = build_category_page(
                route, entries, self.navigate,
                defer_entries=defer_samples,
            )
        elif route.kind == "component":
            page = build_component_page(
                ENTRY_BY_ROUTE_ID[route.id],
                self.navigate,
                self._content_host,
                defer_samples=defer_samples,
            )
        elif route.kind == "settings":
            page = build_settings_page(
                self._set_theme_mode,
                self._set_motion_mode,
                self._set_navigation_style,
                self._set_effect,
                self._set_close_behavior,
                parent=self._content_host,
            )
        else:
            raise KeyError(
                "Unsupported native Gallery route kind: {0}".format(route.kind)
            )
        return page

    def _publish_page(self, route_id: str, page: QWidget) -> tuple[int, QWidget]:
        if not self._content_host.addOwnedPage(page):
            raise RuntimeError("Could not host Gallery route: {0}".format(route_id))
        record = (self._content_host.count() - 1, page)
        self._pages[route_id] = record
        self._page_visual_generations[route_id] = self._visual_generation
        if self._splash is not None and not self._startup_finished:
            page.hide()
        if _PassivePageObserver.eligible(route_id):
            _PassivePageObserver(page, self._passive_pages, route_id)
        self._trim_passive_pages(route_id)
        return self._pages[route_id]

    def _trim_passive_pages(self, new_route: str) -> None:
        recency = self._passive_pages
        while len(recency) > _PassivePageObserver.LIMIT:
            current = self._content_host.currentIndex()
            victim = next((
                route for route in recency
                if route not in (new_route, self._current_route)
                and self._pages[route][0] != current
            ), None)
            if victim is None:
                return
            removed = self._pages[victim][0]
            if not self._content_host.releasePage(removed):
                return
            recency.pop(victim, None)
            del self._pages[victim]
            self._page_visual_generations.pop(victim, None)
            for route, (index, widget) in self._pages.items():
                if index > removed:
                    self._pages[route] = (index - 1, widget)
            if self._skeleton is not None and self._skeleton[0] > removed:
                self._skeleton = self._skeleton[0] - 1, self._skeleton[1]

    def _ensure_skeleton(self) -> tuple[int, GalleryPageSkeleton]:
        if self._skeleton is not None:
            return self._skeleton
        skeleton = GalleryPageSkeleton()
        if not self._content_host.addOwnedPage(skeleton):
            raise RuntimeError("Could not host Gallery page skeleton")
        self._skeleton = (self._content_host.count() - 1, skeleton)
        return self._skeleton

    def _cancel_cold_navigation(self) -> None:
        if self._cold_page is not None:
            self._cold_page[1].deleteLater()
            self._cold_page = None

    def _finish_cold_navigation(self, route_id: str, request_id: int) -> None:
        if self._current_route != route_id or self._navigation_request_id != request_id:
            return
        if self._cold_page is None:
            page = self._create_page(route_id, defer_samples=True)
            page.setParent(self._content_host)
            page.hide()
            self._cold_page = (route_id, page)
        else:
            page = self._cold_page[1]
            if getattr(page, "_gallery_pending_samples", ()):
                _append_component_sample(page)
            elif getattr(page, "_gallery_pending_entries", ()):
                _append_entry_card(page, self.navigate)
            else:
                index, _page = self._publish_page(route_id, page)
                self._cold_page = None
                self._show_content_page(index)
                self._refresh_route_visuals(route_id)
                return
        _single_shot(8, self, lambda: self._finish_cold_navigation(route_id, request_id))

    def navigate(
        self,
        route_id: str,
        record_history: bool = True,
        animated: bool | None = None,
    ) -> None:
        del animated
        if route_id not in ROUTE_BY_ID:
            raise KeyError("Unknown native Gallery route: {0}".format(route_id))
        if self._dismissal_splash is not None:
            self._dismissal_splash.clear_dismissal_content()
        resident = self._pages.get(route_id)
        if route_id == self._current_route:
            self._refresh_route_visuals(route_id)
            return
        if record_history and self._current_route:
            self._history.append(self._current_route)
        self._cancel_cold_navigation()
        self._current_route = route_id
        if route_id != "settings":
            self.setProperty("galleryLastContentRoute", route_id)
        self._navigation_request_id += 1
        request_id = self._navigation_request_id
        self._title_content.set_back_available(bool(self._history))
        self._update_navigation_commands()
        self._sync_navigation_selection(route_id)
        display_mode = self._navigation_view.effectiveDisplayMode()
        route_kind = ROUTE_BY_ID[route_id].kind
        # Match the native Gallery: categories expand in place so users can
        # continue drilling down; only leaf destinations dismiss the flyout.
        is_category = route_kind in ("category", "foundation")
        if (
            self._navigation_view.isPaneOpen()
            and self.isVisible()
            and not is_category
            and display_mode
            in (
                fluentqt.NavigationView.DisplayMode.LeftCompact,
                fluentqt.NavigationView.DisplayMode.LeftMinimal,
            )
        ):
            self._navigation_view.setPaneOpen(False)
        if resident is not None:
            self._show_content_page(resident[0])
            if self._splash is not None and not self._startup_finished:
                resident[1].hide()
            self._refresh_route_visuals(route_id)
            return
        if self._splash is not None and not self._startup_finished:
            # Startup owns incomplete pages. Navigation may reprioritize a
            # request but cannot synchronously finish a heavy page or expose it.
            if self._prewarm_page is None or self._prewarm_page[0] != route_id:
                if route_id in self._prewarm_queue:
                    self._prewarm_queue.remove(route_id)
                else:
                    self._prewarm_total += 1
                self._prewarm_queue.insert(0, route_id)
            self._schedule_prewarm_step()
            return
        if not self._startup_visuals or not self._startup_finished:
            index, _page = self._ensure_page(route_id)
            self._show_content_page(index)
            self._refresh_route_visuals(route_id)
            return
        skeleton_index, _skeleton = self._ensure_skeleton()
        self._show_content_page(skeleton_index)
        _single_shot(
            32,
            self,
            lambda: self._finish_cold_navigation(route_id, request_id),
        )

    def navigate_home(self) -> None:
        self.navigate("home")

    def navigate_category(self, category_id: str) -> None:
        self.navigate(category_id)

    def navigate_component(self, route_id: str) -> None:
        self.navigate(route_id)

    def navigate_back(self) -> None:
        if not self._history:
            return
        route_id = self._history.pop()
        self.navigate(route_id, record_history=False)
        self._title_content.set_back_available(bool(self._history))
        self._update_navigation_commands()

    def visit_all_routes(self, process_events: bool = True) -> list[str]:
        failures = []
        for route_id in self.all_route_ids():
            failure = self.visit_route(route_id, process_events=process_events)
            if failure is not None:
                failures.append(failure)
        return failures

    def visit_route(
        self,
        route_id: str,
        process_events: bool = True,
        record_history: bool = False,
    ) -> str | None:
        try:
            self.navigate(
                route_id,
                record_history=record_history,
                animated=False,
            )
            if process_events:
                QApplication.processEvents()
            index, page = self._pages[route_id]
            if self._content_host.pageWidget(index) is not page:
                raise AssertionError("content host lost the route page")
            entry = ENTRY_BY_ROUTE_ID.get(route_id)
            if entry is not None:
                results = page._gallery_sample_results
                if len(results) != len(entry.samples):
                    raise AssertionError("SampleCard count differs from native contract")
                actual_ids = tuple(result.sample_id for result in results)
                expected_ids = tuple(sample.id for sample in entry.samples)
                if actual_ids != expected_ids:
                    raise AssertionError("SampleCard order differs from native contract")
                for result in results:
                    if result.parity_level != "native-equivalent":
                        raise AssertionError(
                            "{0} is only {1}, not a native-equivalent port".format(
                                result.sample_id, result.parity_level
                            )
                        )
                    if entry.name not in result.covered_types:
                        raise AssertionError(
                            "{0} does not instantiate fluentqt.{1}".format(
                                result.sample_id, entry.name
                            )
                        )
                    if not result.source.strip():
                        raise AssertionError(
                            "{0} has no Python source".format(result.sample_id)
                        )
        except Exception as error:
            return "{0}: {1}: {2}".format(route_id, type(error).__name__, error)
        return None

    def _submit_search(self, query: str, chosen_suggestion: object) -> None:
        chosen = str(chosen_suggestion) if chosen_suggestion else query
        route = _best_search_route(chosen)
        if route is not None:
            self.navigate(route.id)

    def _filter_search_suggestions(self, text: str, _reason: object) -> None:
        if _reason is not None and _reason != (
            fluentqt.AutoSuggestBox.TextChangeReason.UserInput
        ):
            return
        self._search.setSuggestions(_ranked_route_titles(text))

    def _sync_navigation_selection(self, route_id: str) -> None:
        self._main_navigation_pane.sync_selected(route_id)
        self._footer_navigation_pane.sync_selected(route_id)
        self._top_main_navigation_pane.sync_selected(route_id)
        self._top_footer_navigation_pane.sync_selected(route_id)

    def _navigation_mode_changed(self, mode: object) -> None:
        display_mode = fluentqt.NavigationView.DisplayMode(mode)
        self._title_content.set_minimal(
            display_mode == fluentqt.NavigationView.DisplayMode.LeftMinimal
        )
        self._title_content._top_navigation = display_mode == fluentqt.NavigationView.DisplayMode.Top
        self._navigation_view.setPaneOpen(
            display_mode == fluentqt.NavigationView.DisplayMode.Left
        )
        self._apply_navigation_pane_density()
        self._title_content._update_geometry()
        self._update_navigation_commands()

    def _navigation_pane_changed(self, opened: bool) -> None:
        del opened
        self._apply_navigation_pane_density()

    def _set_navigation_panes_compact(self, compact: bool) -> None:
        self._main_navigation_pane.set_compact(compact)
        self._footer_navigation_pane.set_compact(compact)

    def _apply_navigation_pane_density(self) -> None:
        self._navigation_compact_release_timer.stop()
        if not self._navigation_view.isPaneOpen():
            self._set_navigation_panes_compact(True)
            return
        progress = float(
            self._navigation_view.property("layoutTransitionProgress") or 0.0
        )
        if self._navigation_view.isAnimationEnabled() and progress < 0.999:
            # Keep labels hidden while the rail is sliding in, then release as
            # soon as NavigationView reports the final geometry.  The old code
            # never performed this release after Top -> Left.
            self._set_navigation_panes_compact(True)
            self._navigation_compact_release_timer.start()
            return
        self._set_navigation_panes_compact(False)

    def _release_navigation_compact_state(self) -> None:
        if not self._navigation_view.isPaneOpen():
            self._navigation_compact_release_timer.stop()
            self._set_navigation_panes_compact(True)
            return
        progress = float(
            self._navigation_view.property("layoutTransitionProgress") or 0.0
        )
        if progress < 0.999:
            return
        self._navigation_compact_release_timer.stop()
        self._set_navigation_panes_compact(False)

    def _toggle_navigation_pane(self) -> None:
        self._navigation_view.setPaneOpen(
            not self._navigation_view.isPaneOpen()
        )

    def _refresh_route_visuals(
        self, route_id: str, *, force: bool = False
    ) -> None:
        record = self._pages.get(route_id)
        if record is None:
            return
        if (
            not force
            and self._page_visual_generations.get(route_id)
            == self._visual_generation
        ):
            return
        page = record[1]
        refresh_gallery_visuals(page)
        _refresh_fluent_subtree(page)
        if hasattr(page, "_gallery_sample_theme_explicit"):
            _sync_component_sample_theme(page)
        self._page_visual_generations[route_id] = self._visual_generation

    def _gallery_visuals_changed(self) -> None:
        """Refresh chrome/current page now and defer hidden pages until shown."""

        self._visual_generation += 1
        roots = (
            self._title_content,
            self._main_navigation_pane,
            self._footer_navigation_pane,
            self._top_main_navigation_pane,
            self._top_footer_navigation_pane,
            self._splash,
            self._skeleton[1] if self._skeleton is not None else None,
        )
        seen: set[int] = set()
        for root in roots:
            if root is None or id(root) in seen:
                continue
            seen.add(id(root))
            refresh_gallery_visuals(root)
        self._refresh_route_visuals(self._current_route, force=True)

    def _toggle_theme(self) -> None:
        uses_dark_appearance = fluentqt.theme_uses_dark_appearance(
            fluentqt.current_theme()
        )
        self._set_theme_mode(1 if uses_dark_appearance else 2)

    def _set_theme_mode(self, index: int) -> None:
        self._settings.set_theme_mode(index)
        self._gallery_visuals_changed()

    def _set_motion_mode(self, index: int) -> None:
        self._settings.set_motion_mode(index)

    def _set_navigation_style(self, index: int) -> None:
        style = (
            NavigationStyle.Top
            if int(index) == 1
            else NavigationStyle.Auto
        )
        self._settings.set_navigation_style(style)
        self._apply_navigation_style(style)

    def _apply_navigation_style(self, style: NavigationStyle | int) -> None:
        style = NavigationStyle(int(style))
        top = style == NavigationStyle.Top
        self._navigation_compact_release_timer.stop()
        self._set_top_navigation_chrome(top)
        display_modes = {
            NavigationStyle.Auto: fluentqt.NavigationView.DisplayMode.Auto,
            NavigationStyle.Left: fluentqt.NavigationView.DisplayMode.Left,
            NavigationStyle.LeftCompact: (
                fluentqt.NavigationView.DisplayMode.LeftCompact
            ),
            NavigationStyle.LeftMinimal: (
                fluentqt.NavigationView.DisplayMode.LeftMinimal
            ),
            NavigationStyle.Top: fluentqt.NavigationView.DisplayMode.Top,
        }
        self._navigation_view.setDisplayMode(display_modes[style])
        effective_mode = self._navigation_view.effectiveDisplayMode()
        self._navigation_view.setPaneOpen(
            effective_mode == fluentqt.NavigationView.DisplayMode.Left
        )
        self._apply_navigation_pane_density()
        self._title_content._update_geometry()
        self._update_navigation_commands()

    def _set_top_navigation_chrome(self, top: bool) -> None:
        navigation = self._navigation_view
        next_main = (
            self._top_main_navigation_pane
            if top
            else self._main_navigation_pane
        )
        next_footer = (
            self._top_footer_navigation_pane
            if top
            else self._footer_navigation_pane
        )
        if navigation.mainChromeWidget() is not next_main:
            previous = navigation.takeMainChromeWidget()
            if not navigation.setOwnedMainChromeWidget(next_main):
                raise RuntimeError("Could not install Gallery main navigation chrome")
            if previous is not None:
                previous.setParent(navigation)
                previous.hide()
        if navigation.footerChromeWidget() is not next_footer:
            previous = navigation.takeFooterChromeWidget()
            if not navigation.setOwnedFooterChromeWidget(next_footer):
                raise RuntimeError("Could not install Gallery footer navigation chrome")
            if previous is not None:
                previous.setParent(navigation)
                previous.hide()

    def _set_effect(self, index: int) -> None:
        effect_index = max(0, min(int(index), 2))
        self._settings.set_window_effect(effect_index)
        effects = (
            fluentqt.BackdropEffect.Solid,
            fluentqt.BackdropEffect.Mica,
            fluentqt.BackdropEffect.Acrylic,
        )
        self.setBackdropEffect(effects[effect_index])

    def _set_close_behavior(self, index: int) -> None:
        self._settings.set_close_behavior(index)
        self._settings.set_close_behavior_confirmed(True)


__all__ = [
    "GalleryWindow",
    "build_category_page",
    "build_all_controls_page",
    "build_component_page",
    "build_foundation_page",
    "build_foundation_topic_page",
    "build_home_page",
    "build_settings_page",
]
