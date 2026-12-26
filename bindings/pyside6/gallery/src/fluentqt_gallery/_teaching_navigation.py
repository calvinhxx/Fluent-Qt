"""Focused teaching snippets for navigation."""

from __future__ import annotations

from ._teaching import _source, focused


def display_source(route_id: str, sample_id: str) -> str | None:
    key = (route_id, sample_id)
    if key == ("breadcrumb", "breadcrumb-address-bar"):
        return focused(
            """
            field = fluentqt.Field()
            field.setLabelText("Location")
            bar = fluentqt.AddressBar()
            field.setOwnedEditor(bar)
            bar.setAddress("Workspace/Documents/Reports")
            bar.setChildItems(1, ["Reports", "Letters"])
            # The application validates a request before confirming it.
            bar.addressSubmitted.connect(navigate)
            bar.segmentActivated.connect(lambda i: navigate(prefix(i)))
            bar.childActivated.connect(lambda i, child: navigate(prefix(i) + "/" + child))
            """
        )
    if key == ("breadcrumb", "breadcrumb-size"):
        return focused(
            """
            path = ["Home", "Documents", "Images"]

            standard = fluentqt.Breadcrumb()
            standard.setItems(path)
            standard.setBreadcrumbSize(
                fluentqt.Breadcrumb.BreadcrumbSize.Standard
            )
            standard.setFixedHeight(20)

            large = fluentqt.Breadcrumb()
            large.setItems(path)
            large.setBreadcrumbSize(
                fluentqt.Breadcrumb.BreadcrumbSize.Large
            )
            large.setFixedHeight(40)
            """
        )
    if key == ("navigation-view", "navigation-view-chrome-slots"):
        return focused(
            """
            nav = fluentqt.NavigationView()
            nav.setMinimumWidth(440)
            nav.setMaximumWidth(620)
            nav.setFixedHeight(340)
            nav.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Fixed,
            )
            nav.setDisplayMode(fluentqt.NavigationView.DisplayMode.Left)
            nav.setExpandedPaneWidth(180)
            nav.setHeaderChromeWidget(header_section)
            nav.setMainChromeWidget(main_section)
            nav.setFooterChromeWidget(footer_section)
            populate_navigation_pages(nav.contentHost())

            def route_to_page(page_index):
                host = nav.contentHost()
                direction = 1 if page_index >= host.currentIndex() else -1
                host.setCurrentIndex(page_index, direction, True)

            header_section.on_activated = route_to_page
            main_section.on_activated = route_to_page
            footer_section.on_activated = route_to_page
            """,
            imports="from PySide6.QtWidgets import QSizePolicy",
        )
    if key == ("navigation-view", "navigation-view-display-modes"):
        return focused(
            """
            nav = fluentqt.NavigationView()
            nav.setMinimumWidth(440)
            nav.setMaximumWidth(620)
            nav.setFixedHeight(340)
            nav.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Fixed,
            )
            nav.setAnimationEnabled(True)
            nav.setExpandedPaneWidth(180)
            nav.setCompactPaneWidth(52)
            nav.setTopBarHeight(48)

            # Keep side icons pinned in the compact slot across pane width changes.
            # Only top rows center icons in the full row.
            def apply_display_mode(mode):
                top = mode == fluentqt.NavigationView.DisplayMode.Top
                compact = mode != fluentqt.NavigationView.DisplayMode.Left
                orientation = (
                    Qt.Orientation.Horizontal
                    if top
                    else Qt.Orientation.Vertical
                )
                header_section.set_orientation(orientation)
                main_section.set_orientation(orientation)
                footer_section.set_orientation(orientation)
                header_section.set_compact(compact)
                main_section.set_compact(compact)
                footer_section.set_compact(compact)
                nav.contentHost().setTransitionEffect(
                    fluentqt.StackContentHost.TransitionEffect.SlideFromBottom
                    if top
                    else fluentqt.StackContentHost.TransitionEffect.SlideFromLeft
                )
                nav.setPaneOpen(
                    mode == fluentqt.NavigationView.DisplayMode.Left or top
                )
                nav.setDisplayMode(mode)

            def route_to_page(page_index):
                host = nav.contentHost()
                direction = 1 if page_index >= host.currentIndex() else -1
                host.setCurrentIndex(page_index, direction, True)

            header_section.on_activated = route_to_page
            main_section.on_activated = route_to_page
            footer_section.on_activated = route_to_page
            left_button.clicked.connect(
                lambda: apply_display_mode(
                    fluentqt.NavigationView.DisplayMode.Left
                )
            )
            compact_button.clicked.connect(
                lambda: apply_display_mode(
                    fluentqt.NavigationView.DisplayMode.LeftCompact
                )
            )
            minimal_button.clicked.connect(
                lambda: apply_display_mode(
                    fluentqt.NavigationView.DisplayMode.LeftMinimal
                )
            )
            top_button.clicked.connect(
                lambda: apply_display_mode(
                    fluentqt.NavigationView.DisplayMode.Top
                )
            )
            """,
            imports=(
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtWidgets import QSizePolicy"
            ),
        )
    if key == ("navigation-view", "navigation-view-nested-menu"):
        return focused(
            """
            def toggle_library():
                global expanded
                if not nav.isPaneOpen():
                    flyout.showAt(library)
                    return
                expanded = not expanded
                refresh()

            library.clicked.connect(toggle_library)

            # Both sets of child buttons call navigate(index).
            def navigate(index):
                global expanded
                host.setCurrentIndex(index, 1 if index >= host.currentIndex() else -1, True)
                if index:
                    expanded = True
                flyout.close()
                refresh()
            """
        )
    if key == ("navigation-view", "navigation-view-content-host"):
        return focused(
            """
            nav = fluentqt.NavigationView()
            nav.setMinimumWidth(440)
            nav.setMaximumWidth(620)
            nav.setFixedHeight(320)
            nav.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Fixed,
            )
            nav.setAnimationEnabled(True)
            nav.setDisplayMode(fluentqt.NavigationView.DisplayMode.Left)
            host = nav.contentHost()
            nav.setExpandedPaneWidth(180)
            populate_navigation_pages(host)
            host.setTransitionEffect(
                fluentqt.StackContentHost.TransitionEffect.SlideFromLeft
            )

            def route_to_page(page_index):
                direction = 1 if page_index >= host.currentIndex() else -1
                host.setCurrentIndex(page_index, direction, True)

            main_section.on_activated = route_to_page
            """,
            imports="from PySide6.QtWidgets import QSizePolicy",
        )
    if key == ("pivot", "pivot-basic"):
        return focused(
            """
            pivot = fluentqt.Pivot()
            pivot.addItem(
                fluentqt.PivotItem(
                    "All", fluentqt.Typography.Icons.Mail
                )
            )
            pivot.addItem(
                fluentqt.PivotItem(
                    "Unread", fluentqt.Typography.Icons.Filter
                )
            )
            pivot.addItem(
                fluentqt.PivotItem(
                    "Flagged", fluentqt.Typography.Icons.Flag
                )
            )
            pivot.addItem(
                fluentqt.PivotItem(
                    "Locked", fluentqt.Typography.Icons.Lock, False
                )
            )
            pivot.addItem(
                fluentqt.PivotItem(
                    "Mentions", fluentqt.Typography.Icons.Contact
                )
            )

            host = fluentqt.StackContentHost()
            for index in range(pivot.itemCount()):
                host.insertOwnedPage(
                    index,
                    create_page(pivot.itemAt(index).header),
                )

            pivot.currentChanged.connect(
                lambda index: host.setCurrentIndex(index, 0, True)
            )
            """
        )
    if key == ("pivot", "pivot-item-state"):
        return focused(
            """
            pivot = fluentqt.Pivot()
            pivot.addItem(
                fluentqt.PivotItem(
                    "Inbox", fluentqt.Typography.Icons.Mail,
                    True, "inbox", "Inbox view",
                )
            )
            pivot.addItem(
                fluentqt.PivotItem(
                    "Flagged", fluentqt.Typography.Icons.Flag,
                    True, "flagged", "Flagged mail",
                )
            )
            pivot.addItem(
                fluentqt.PivotItem(
                    "Locked", fluentqt.Typography.Icons.Lock,
                    False, "locked", "Locked view",
                )
            )
            pivot.setSelectedIndex(0)

            def rename_flagged():
                pivot.setItemHeader(1, "Priority")
                pivot.setItemIconGlyph(
                    1, fluentqt.Typography.Icons.ImportantBadge12
                )
                pivot.setItemData(1, "priority")

            rename_button.clicked.connect(rename_flagged)
            unlock_button.clicked.connect(
                lambda: pivot.setItemEnabled(2, True)
            )
            pivot.currentChanged.connect(
                lambda index: pivot.itemAt(index).data
            )
            """
        )
    if key == ("pivot", "pivot-overflow-behavior"):
        return focused(
            """
            items = (
                fluentqt.PivotItem(
                    "All", fluentqt.Typography.Icons.Mail
                ),
                fluentqt.PivotItem(
                    "Unread", fluentqt.Typography.Icons.Filter
                ),
                fluentqt.PivotItem(
                    "Flagged", fluentqt.Typography.Icons.Flag
                ),
                fluentqt.PivotItem(
                    "Mentions", fluentqt.Typography.Icons.Contact
                ),
                fluentqt.PivotItem(
                    "Archive", fluentqt.Typography.Icons.Storage
                ),
                fluentqt.PivotItem(
                    "Long category", fluentqt.Typography.Icons.Folder
                ),
            )

            scroll_buttons = fluentqt.Pivot()
            for item in items:
                scroll_buttons.addItem(item)
            scroll_buttons.setOverflowBehavior(
                fluentqt.Pivot.OverflowBehavior.ScrollButtons
            )
            scroll_buttons.setFixedWidth(420)

            more_button = fluentqt.Pivot()
            for item in items:
                more_button.addItem(item)
            more_button.setOverflowBehavior(
                fluentqt.Pivot.OverflowBehavior.MoreButton
            )
            more_button.setFixedWidth(420)
            more_button.overflowActivated.connect(inspect_hidden_indexes)
            """
        )
    if key == ("selector-bar", "selector-bar-basic"):
        return focused(
            """
            selector = fluentqt.SelectorBar()
            selector.addItem(
                fluentqt.SelectorBarItem(
                    "Inbox", fluentqt.Typography.Icons.Mail,
                    True, True, "inbox",
                )
            )
            selector.addItem(
                fluentqt.SelectorBarItem(
                    "Calendar", fluentqt.Typography.Icons.Calendar,
                    True, True, "calendar",
                )
            )
            selector.addItem(
                fluentqt.SelectorBarItem(
                    "Settings", fluentqt.Typography.Icons.Settings,
                    True, True, "settings",
                )
            )

            host = fluentqt.StackContentHost()
            for index in range(selector.itemCount()):
                host.insertOwnedPage(
                    index,
                    create_page(selector.itemAt(index).text),
                )

            selector.currentChanged.connect(
                lambda index: host.setCurrentIndex(index, 0, True)
            )
            selector.selectionChanged.connect(
                lambda _index, item: item.data
            )
            """
        )
    if key == ("selector-bar", "selector-bar-item-state"):
        return focused(
            """
            selector = fluentqt.SelectorBar()
            selector.addItem(
                fluentqt.SelectorBarItem(
                    "Overview", fluentqt.Typography.Icons.Home,
                    True, True, "overview",
                )
            )
            selector.addItem(
                fluentqt.SelectorBarItem(
                    "Sample code", fluentqt.Typography.Icons.Document,
                    True, False, "code",
                )
            )
            selector.addItem(
                fluentqt.SelectorBarItem(
                    "Disabled", fluentqt.Typography.Icons.Lock,
                    False, True, "disabled",
                )
            )
            selector.addItem(
                fluentqt.SelectorBarItem(
                    "Settings", fluentqt.Typography.Icons.Settings,
                    True, True, "settings",
                )
            )
            selector.setItemVisible(1, False)
            selector.setItemEnabled(2, False)
            selector.setItemSelected(0, True)
            show_code_button.clicked.connect(
                lambda: selector.setItemVisible(1, True)
            )
            """
        )
    if key == ("tab-view", "tab-view-hosted-pages"):
        return focused(
            """
            surface = QWidget()
            surface.setMinimumWidth(360)
            surface.setMaximumWidth(560)
            surface.setFixedHeight(186)
            surface.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Fixed,
            )
            surface_layout = QVBoxLayout(surface)
            surface_layout.setContentsMargins(0, 0, 0, 0)
            surface_layout.setSpacing(0)

            tabs = fluentqt.TabView(surface)
            tabs.setFixedHeight(40)
            tabs.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Fixed,
            )
            tabs.setTabWidthMode(
                fluentqt.TabView.TabWidthMode.SizeToContent
            )
            tabs.setTabReorderEnabled(True)
            tabs.setTabsClosable(False)
            tabs.setAddTabButtonVisible(False)
            tabs.addTab(
                fluentqt.TabViewItem(
                    "Home", fluentqt.Typography.Icons.Home
                )
            )
            tabs.addTab(
                fluentqt.TabViewItem(
                    "Details", fluentqt.Typography.Icons.Document
                )
            )
            tabs.addTab(
                fluentqt.TabViewItem(
                    "Activity", fluentqt.Typography.Icons.Calendar
                )
            )

            host = fluentqt.StackContentHost(surface)
            host.setFixedHeight(146)
            host.setSizePolicy(
                QSizePolicy.Policy.Expanding,
                QSizePolicy.Policy.Fixed,
            )
            for index in range(tabs.tabCount()):
                host.insertOwnedPage(
                    index,
                    create_page(tabs.tabAt(index).text),
                )

            tabs.currentChanged.connect(
                lambda index: host.setCurrentIndex(index, 0, True)
            )
            tabs.tabMoved.connect(host.movePage)
            surface_layout.addWidget(tabs)
            surface_layout.addWidget(host)
            """,
            imports=(
                "from PySide6.QtWidgets import "
                "QSizePolicy, QVBoxLayout, QWidget"
            ),
        )
    if key == ("tab-view", "tab-view-add-close"):
        return focused(
            """
            tabs = fluentqt.TabView()
            tabs.setTabWidthMode(fluentqt.TabView.TabWidthMode.SizeToContent)
            tabs.setCloseButtonOverlayMode(
                fluentqt.TabView.CloseButtonOverlayMode.Always
            )
            tabs.setAddTabButtonVisible(True)
            tabs.setTabsClosable(True)
            tabs.addTab(
                fluentqt.TabViewItem(
                    "Home", fluentqt.Typography.Icons.Home, False
                )
            )
            tabs.addTab(
                fluentqt.TabViewItem(
                    "Draft", fluentqt.Typography.Icons.Document
                )
            )
            tabs.addTab(
                fluentqt.TabViewItem(
                    "Review", fluentqt.Typography.Icons.Edit
                )
            )
            tabs.addTab(
                fluentqt.TabViewItem(
                    "Disabled", fluentqt.Typography.Icons.Lock,
                    True, False,
                )
            )

            status = fluentqt.Label("Home is pinned; Disabled is not selectable.")
            tabs.currentChanged.connect(lambda index:
                status.setText("Selected " + tabs.tabAt(index).text) if index >= 0 else None)
            number = [0]
            def add_tab():
                number[0] += 1
                title = f"Document {number[0]}"
                tabs.setSelectedIndex(tabs.addTab(fluentqt.TabViewItem(
                    title, fluentqt.Typography.Icons.Document)))
                fluentqt.Toast.showOrUpdateToast(
                    tabs, "gallery.action-feedback", "Added " + title,
                    fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                )
            def close_tab(index):
                title = tabs.tabAt(index).text
                closed = tabs.closeTab(index)
                fluentqt.Toast.showOrUpdateToast(
                    tabs, "gallery.action-feedback",
                    "Closed " + title if closed else title + " cannot be closed",
                    fluentqt.Toast.Informational if closed else fluentqt.Toast.Warning,
                    2200 if closed else 4500, fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                )
            tabs.addTabRequested.connect(add_tab)
            tabs.tabCloseRequested.connect(close_tab)
            """,
            imports="from PySide6.QtCore import QMargins",
        )
    if key == ("tab-view", "tab-view-overflow-reorder"):
        return focused(
            """
            tabs = fluentqt.TabView()
            tabs.setTabWidthMode(
                fluentqt.TabView.TabWidthMode.SizeToContent
            )
            tabs.setTabReorderEnabled(True)
            tabs.setTabsClosable(False)
            tabs.setAddTabButtonVisible(False)
            tabs.setFixedWidth(360)
            for index in range(1, 9):
                tabs.addTab(
                    fluentqt.TabViewItem(
                        f"Document {index} with longer title",
                        fluentqt.Typography.Icons.Document,
                    )
                )
            tabs.tabMoved.connect(keep_page_order_aligned)
            """
        )
    if key == ("breadcrumb", "breadcrumb-overflow-mode"):
        return _source(
            'path = ["Home", "Projects", "Fluent", "Controls", "Breadcrumb"]',
            "",
            "none = fluentqt.Breadcrumb()",
            "none.setItems(path)",
            "none.setOverflowMode(fluentqt.Breadcrumb.OverflowMode.None_)",
            "none.setFixedWidth(520)",
            "",
            "beginning = fluentqt.Breadcrumb()",
            "beginning.setItems(path)",
            "beginning.setOverflowMode(",
            "    fluentqt.Breadcrumb.OverflowMode.Beginning",
            ")",
            "beginning.setFixedWidth(260)",
            "",
            "middle = fluentqt.Breadcrumb()",
            "middle.setItems(path)",
            "middle.setOverflowMode(fluentqt.Breadcrumb.OverflowMode.Middle)",
            "middle.setFixedWidth(260)",
            "",
            "def inspect_hidden_indexes(hidden_indexes):",
            "    return hidden_indexes",
            "",
            "middle.overflowActivated.connect(inspect_hidden_indexes)",
        )
    if key == ("tab-view", "tab-view-width-modes"):
        return _source(
            "def add_tabs(tabs):",
            "    tabs.addTab(",
            '        fluentqt.TabViewItem("Home", fluentqt.Typography.Icons.Home)',
            "    )",
            "    tabs.addTab(",
            "        fluentqt.TabViewItem(",
            '            "Long document", fluentqt.Typography.Icons.File',
            "        )",
            "    )",
            "    tabs.addTab(",
            "        fluentqt.TabViewItem(",
            '            "Activity", fluentqt.Typography.Icons.Calendar',
            "        )",
            "    )",
            "    tabs.setTabsClosable(False)",
            "    tabs.setAddTabButtonVisible(False)",
            "",
            "equal = fluentqt.TabView()",
            "add_tabs(equal)",
            "equal.setTabWidthMode(fluentqt.TabView.TabWidthMode.Equal)",
            "",
            "size_to_content = fluentqt.TabView()",
            "add_tabs(size_to_content)",
            "size_to_content.setTabWidthMode(",
            "    fluentqt.TabView.TabWidthMode.SizeToContent",
            ")",
            "",
            "compact = fluentqt.TabView()",
            "add_tabs(compact)",
            "compact.setTabWidthMode(fluentqt.TabView.TabWidthMode.Compact)",
            "compact.setSelectedIndex(1)",
        )
    if key == ("tab-view", "tab-view-keyboard-accelerators"):
        return _source(
            "tabs = fluentqt.TabView()",
            "tabs.setAddTabButtonVisible(True)",
            "tabs.setTabsClosable(True)",
            "tabs.setKeyboardAcceleratorsEnabled(True)",
            "tabs.addTab(",
            '    fluentqt.TabViewItem("Shortcut A", fluentqt.Typography.Icons.File)',
            ")",
            "tabs.addTab(",
            '    fluentqt.TabViewItem("Shortcut B", fluentqt.Typography.Icons.File)',
            ")",
            "tabs.addTab(",
            '    fluentqt.TabViewItem("Shortcut C", fluentqt.Typography.Icons.File)',
            ")",
            "",
            "def add_tab():",
            "    index = tabs.addTab(",
            '        fluentqt.TabViewItem("Added", fluentqt.Typography.Icons.File)',
            "    )",
            "    tabs.setSelectedIndex(index)",
            "",
            "tabs.addTabRequested.connect(add_tab)",
            "tabs.tabCloseRequested.connect(tabs.closeTab)",
            "disable_button.clicked.connect(",
            "    lambda: tabs.setKeyboardAcceleratorsEnabled(False)",
            ")",
            "enable_button.clicked.connect(",
            "    lambda: tabs.setKeyboardAcceleratorsEnabled(True)",
            ")",
        )
    if key == ("selector-bar", "selector-bar-overflow-behavior"):
        return _source(
            "items = [",
            "    fluentqt.SelectorBarItem(",
            '        "Category 1", fluentqt.Typography.Icons.Folder',
            "    ),",
            "    fluentqt.SelectorBarItem(",
            '        "Category 2", fluentqt.Typography.Icons.File',
            "    ),",
            "    fluentqt.SelectorBarItem(",
            '        "Category 3", fluentqt.Typography.Icons.Folder',
            "    ),",
            "    fluentqt.SelectorBarItem(",
            '        "Category 4", fluentqt.Typography.Icons.File',
            "    ),",
            "    fluentqt.SelectorBarItem(",
            '        "Category 5", fluentqt.Typography.Icons.Folder',
            "    ),",
            "    fluentqt.SelectorBarItem(",
            '        "Category 6", fluentqt.Typography.Icons.File',
            "    ),",
            "]",
            "",
            "scroll_buttons = fluentqt.SelectorBar()",
            "for item in items:",
            "    scroll_buttons.addItem(item)",
            "scroll_buttons.setOverflowBehavior(",
            "    fluentqt.SelectorBar.OverflowBehavior.ScrollButtons",
            ")",
            "scroll_buttons.setFixedWidth(360)",
            "",
            "more_button = fluentqt.SelectorBar()",
            "for item in items:",
            "    more_button.addItem(item)",
            "more_button.setOverflowBehavior(",
            "    fluentqt.SelectorBar.OverflowBehavior.MoreButton",
            ")",
            "more_button.setFixedWidth(360)",
            "more_button.overflowActivated.connect(inspect_hidden_indexes)",
        )
    if key == ("tab-view", "tab-view-close-button-modes"):
        return _source(
            "def add_tabs(tabs):",
            "    tabs.addTab(",
            '        fluentqt.TabViewItem("Primary", "\uea3a")',
            "    )",
            '    tabs.addTab(fluentqt.TabViewItem("Reference", "\ue8a5"))',
            '    tabs.addTab(fluentqt.TabViewItem("Pinned", "\ue718", False))',
            "    tabs.setAddTabButtonVisible(False)",
            "",
            "auto_tabs = fluentqt.TabView()",
            "add_tabs(auto_tabs)",
            "auto_tabs.setCloseButtonOverlayMode(",
            "    fluentqt.TabView.CloseButtonOverlayMode.Auto",
            ")",
            "",
            "hover_tabs = fluentqt.TabView()",
            "add_tabs(hover_tabs)",
            "hover_tabs.setCloseButtonOverlayMode(",
            "    fluentqt.TabView.CloseButtonOverlayMode.OnHover",
            ")",
            "",
            "always_tabs = fluentqt.TabView()",
            "add_tabs(always_tabs)",
            "always_tabs.setCloseButtonOverlayMode(",
            "    fluentqt.TabView.CloseButtonOverlayMode.Always",
            ")",
        )
    return None
