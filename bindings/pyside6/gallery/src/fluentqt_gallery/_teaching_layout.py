"""Focused teaching snippets for layout, collections, charts, dialogs-flyouts."""

from __future__ import annotations

from ._teaching import _source, focused


def display_source(route_id: str, sample_id: str) -> str | None:
    key = (route_id, sample_id)
    if key == ("data-grid", "data-grid-hierarchy"):
        from .native_samples_collections import PROJECT_GRID_OPTIONS
        return focused(
            PROJECT_GRID_OPTIONS,
            imports="from PySide6.QtWidgets import QAbstractItemView",
        )
    if key == ("data-grid", "data-grid-copy"):
        return focused(
            """
            grid.setEditTriggers(QAbstractItemView.EditTrigger.NoEditTriggers)
            grid.setSelectionMode(fluentqt.SelectionMode.Extended)
            grid.setCopyMenuEnabled(True)
            copy.clicked.connect(lambda: grid.copySelection(True))
            grid.copyCompleted.connect(show_copy_result)
            """,
            imports="from PySide6.QtWidgets import QAbstractItemView",
        )
    if key == ("tree-view", "tree-view-projects"):
        from .native_samples_collections import PROJECT_TREE_OPTIONS
        return focused(
            PROJECT_TREE_OPTIONS,
            imports="from PySide6.QtCore import Qt\nfrom PySide6.QtWidgets import QAbstractItemView",
        )
    if key == ("tree-view", "tree-view-copy"):
        return focused(
            """
            tree.setHeaderHidden(False)
            tree.setSelectionMode(fluentqt.SelectionMode.Extended)
            tree.setCopyMenuEnabled(True)
            copy.clicked.connect(lambda: tree.copySelection(True))
            tree.copyCompleted.connect(show_copy_result)
            """
        )
    if key == ("data-grid", "data-grid-batch-edit"):
        return focused(
            """
            from PySide6.QtCore import QSortFilterProxyModel

            drafts = fluentqt.DataGridEditModel(panel)
            drafts.setSourceModel(orders)
            visible = QSortFilterProxyModel(panel)
            visible.setSourceModel(drafts)
            grid.setModel(visible)
            grid.setClipboardPasteEnabled(True)
            grid.pasteStarted.connect(paste_started)
            grid.pasteCompleted.connect(paste_completed)
            # Check all pendingIndexes(), including filtered rows.
            def apply_orders():
                for cell in drafts.pendingIndexes():
                    stock = int(drafts.index(cell.row(), 2).data())
                    if drafts.hasConflict(cell) or not valid_quantity(cell.data(), stock):
                        return
                if not drafts.applyChanges():
                    review()
            apply_button.clicked.connect(apply_orders)
            """
        )
    if key == ("field", "field-connection-form"):
        return focused(
            """
            # Fields and asynchronous handlers are in Full example.
            form = fluentqt.FormController(self)
            form.addField("address", address_field)
            address_editor.textChanged.connect(
                lambda _text: form.markFieldChanged("address")
            )
            # Complete validationRequested(key, token) with completeValidation().
            # Complete submitRequested(token) with completeSubmit().
            form.submit()
            """
        )
    if key == ("transfer", "transfer-project-members"):
        return focused(
            """
            transfer = fluentqt.Transfer(self)
            transfer.setModel(member_model)
            transfer.setDescriptionRole(Qt.UserRole + 1)
            transfer.setSelectedKeys(["zhou", "shen"])
            transfer.selectedKeysChanged.connect(save_project_members)
            # Full example includes the caller-owned model and named panels.
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("file-list-view", "file-list-view-basic"):
        return focused(
            """
            files = fluentqt.FileListView(panel)
            files.setModel(model)
            files.removeRequested.connect(lambda index: model.removeRow(index.row()))
            files.retryRequested.connect(retry)
            # Only retry rows marked retryable by the application's model.
            retry_failed = fluentqt.Button("Retry failed", panel)
            retry_failed.clicked.connect(retry_all)
            """
        )
    if key == ("data-grid-tool-bar", "data-grid-tool-bar-basic"):
        return focused(
            """
            grid = fluentqt.DataGrid(self)
            # Track filtered selections by ID independently of the saved views.
            project_proxy.rowsAboutToBeRemoved.connect(remember_selection)
            grid.setModel(project_proxy)
            project_proxy.rowsInserted.connect(restore_selection)
            toolbar = fluentqt.DataGridToolBar(self)
            toolbar.setDataGrid(grid)
            toolbar.searchField().setPlaceholderText("Search projects…")
            toolbar.addFilter("status", "Status", ["Active", "Review"])
            toolbar.addFilter("owner", "Owner", ["Maya", "Noah", "Priya", "Riley"])
            # Apply searchText() and filters() in the application's proxy model.
            toolbar.searchTextChanged.connect(apply_filters)
            toolbar.filtersChanged.connect(apply_filters)
            toolbar.saveView("My view")
            # Restore a saved view without replacing the application model.
            toolbar.restoreView("My view")
            # Applications can persist saveViews() and load it with restoreViews().
            """
        )
    if key == ("list-detail-view", "list-detail-file-browser"):
        return focused(
            """
            view = fluentqt.ListDetailView(self)
            # Add existing widgets to these persistent panes.
            list_layout = QVBoxLayout(view.listPane())
            detail_layout = QVBoxLayout(view.detailPane())
            view.setCompactThreshold(640)
            view.setListPaneWidth(320)
            # On selection: view.showDetail()
            # On back: view.showList()
            """,
            imports="from PySide6.QtWidgets import QVBoxLayout",
        )
    if key == ("property-panel", "property-panel-chart-workbench"):
        return focused(
            """
            # The full example defines five properties and their defaults.
            properties.setProperties([title, kind, legend, accent, maximum])

            def edited(key, value):
                apply_properties()
                properties.formController().validateField(key)

            properties.valueEdited.connect(edited)
            # Number properties support dragging, typing and keyboard steps.
            png = chart.exportPng(2)
            csv = chart.exportCsv(True)
            # The application chooses when and where to save these bytes.
            """
        )
    if key == ("heat-map-chart", "heat-map-chart-interactive"):
        from .native_samples_charts import heat_map_workbench_usage
        return heat_map_workbench_usage()
    if key == ("heat-map-chart", "heat-map-chart-inspector"):
        return focused(
            """
            # Keep the row profile until a new row or matrix is selected.
            chart.last_profile_row = None
            def update_profile(row, column):
                if row < 0:
                    chart.last_profile_row = None
                    return
                if row != chart.last_profile_row:
                    points = [QPointF(i, model.valueAt(row, i))
                              for i in range(model.columnCount())]
                    series.setPoints(points)
                    chart.last_profile_row = row
                line.setCurrentPoint(0, column)

            def align_profile(row, column):
                if line.currentRow() != column:
                    line.setCurrentPoint(0, column)

            chart.currentCellChanged.connect(update_profile)
            chart.cellActivated.connect(align_profile)
            """,
            imports="from PySide6.QtCore import QPointF",
        )
    if key == ("chart-view", "chart-view-linked-analysis"):
        return focused(
            """
            # Filter rows and synchronize ChartModel series with DataGrid selection.
            summary.setFluentTypography(fluentqt.FontRole.Caption)
            region_filter.currentIndexChanged.connect(apply_filter)
            reset_btn.clicked.connect(
                lambda: region_filter.setCurrentIndex(0)
                if region_filter.currentIndex() != 0
                else sync_row(-1)
            )
            grid.selectionModel().currentRowChanged.connect(
                lambda cur, _prev: sync_row(cur.row() if cur.isValid() else -1)
            )
            latency_chart.currentPointChanged.connect(lambda _s, row: sync_row(row))
            throughput_chart.currentPointChanged.connect(lambda _s, row: sync_row(row))
            """
        )
    if key == ("drawer-view", "drawer-view-basic"):
        return focused(
            """
            drawer = fluentqt.DrawerView(host)
            drawer.setEdge(fluentqt.DrawerView.DrawerEdge.Right)
            drawer.setDrawerLength(260)
            drawer.setOwnedContentWidget(settings_panel)

            open_button = fluentqt.Button("Open drawer", host)
            open_button.clicked.connect(drawer.open)
            """
        )
    if key == ("drawer-view", "drawer-view-close-policy"):
        return focused(
            """
            drawer = fluentqt.DrawerView(host)
            drawer.setAvailableMargins(
                drawer_title_bar_avoidance_margins()
            )
            drawer.setModal(False)
            drawer.setDim(False)
            drawer.setClosePolicy(
                fluentqt.DrawerView.ClosePolicy(
                    fluentqt.DrawerView.NoAutoClose
                )
            )

            panel = QWidget()
            panel_layout = QVBoxLayout(panel)
            panel_layout.setContentsMargins(16, 18, 16, 18)
            drawer.setOwnedContentWidget(panel)
            close_button.clicked.connect(drawer.close)
            """,
            imports=(
                "from PySide6.QtWidgets import QVBoxLayout, QWidget\n"
                "from fluentqt_gallery.metrics import "
                "drawer_title_bar_avoidance_margins"
            ),
        )
    if key == ("list-view", "list-view-basic"):
        return focused(
            """
            def make_initials_avatar(name, background, size=28):
                screen = QGuiApplication.primaryScreen()
                dpr = max(
                    1.0,
                    screen.devicePixelRatio() if screen is not None else 1.0,
                )
                physical = max(1, round(size * dpr))
                pixmap = QPixmap(physical, physical)
                pixmap.setDevicePixelRatio(dpr)
                pixmap.fill(Qt.GlobalColor.transparent)
                painter = QPainter(pixmap)
                painter.setRenderHint(QPainter.RenderHint.Antialiasing)
                painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
                painter.setPen(Qt.PenStyle.NoPen)
                painter.setBrush(background)
                tile = QRectF(0, 0, size, size)
                painter.drawEllipse(tile)
                font = QFont()
                font.setPixelSize(round(size * 0.42))
                font.setWeight(QFont.Weight.DemiBold)
                painter.setFont(font)
                painter.setPen(Qt.GlobalColor.white)
                initials = "".join(word[0].upper() for word in name.split()[:2])
                painter.drawText(tile, Qt.AlignmentFlag.AlignCenter, initials)
                painter.end()
                return pixmap

            accent_palette = (
                QColor(0x00, 0x78, 0xD4), QColor(0x03, 0x83, 0x87),
                QColor(0xCA, 0x50, 0x10), QColor(0x87, 0x64, 0xB8),
                QColor(0xC2, 0x39, 0xB3), QColor(0x49, 0x82, 0x05),
            )
            list_view = fluentqt.ListView()
            list_view.setBackgroundVisible(False)
            list_view.setBorderVisible(False)
            list_view.setProperty("fluentPreserveParentSurface", True)
            list_view.viewport().setProperty("fluentPreserveParentSurface", True)
            list_view.setFixedSize(320, 234)
            list_view.setHeaderText("Contacts")
            list_view.setAccessibleName("Contacts")
            list_view.setIconSize(QSize(28, 28))
            model = QStandardItemModel(list_view)
            contacts = (
                "Kendall Collins", "Henry Ross", "Nicole Wagner",
                "Adam Wolfe", "Stephanie Meyer", "Maya Patel",
                "Alex Chen", "Priya Shah", "Omar Rivera",
                "Elena Rossi", "Jordan Lee", "Riley Brooks",
            )
            for index, contact in enumerate(contacts):
                item = QStandardItem(contact)
                item.setEditable(False)
                item.setData(
                    make_initials_avatar(
                        contact, accent_palette[index % len(accent_palette)]
                    ),
                    Qt.ItemDataRole.DecorationRole,
                )
                model.appendRow(item)
            list_view.setModel(model)
            list_view.setSelectedIndex(0)
            """,
            imports=(
                "from PySide6.QtCore import QRectF, QSize, Qt\n"
                "from PySide6.QtGui import (\n"
                "    QColor, QFont, QGuiApplication, QPainter, QPixmap,\n"
                "    QStandardItem, QStandardItemModel,\n"
                ")"
            ),
        )
    if key == ("list-view", "list-view-multi-select"):
        return focused(
            """
            def make_glyph_pixmap(glyph, background, size):
                screen = QGuiApplication.primaryScreen()
                dpr = max(
                    1.0,
                    screen.devicePixelRatio() if screen is not None else 1.0,
                )
                physical = max(1, round(size * dpr))
                pixmap = QPixmap(physical, physical)
                pixmap.setDevicePixelRatio(dpr)
                pixmap.fill(Qt.GlobalColor.transparent)
                painter = QPainter(pixmap)
                painter.setRenderHint(QPainter.RenderHint.Antialiasing)
                painter.setRenderHint(QPainter.RenderHint.TextAntialiasing)
                painter.setPen(Qt.PenStyle.NoPen)
                painter.setBrush(background)
                tile = QRectF(0, 0, size, size)
                painter.drawRoundedRect(tile, size / 4.0, size / 4.0)
                font = QFont("FluentQt Icons")
                font.setPixelSize(round(size * 0.55))
                painter.setFont(font)
                painter.setPen(Qt.GlobalColor.white)
                painter.drawText(tile, Qt.AlignmentFlag.AlignCenter, glyph)
                painter.end()
                return pixmap

            accent_palette = (
                QColor(0x00, 0x78, 0xD4), QColor(0x03, 0x83, 0x87),
                QColor(0xCA, 0x50, 0x10), QColor(0x87, 0x64, 0xB8),
                QColor(0xC2, 0x39, 0xB3), QColor(0x49, 0x82, 0x05),
            )
            list_view = fluentqt.ListView()
            list_view.setBackgroundVisible(False)
            list_view.setBorderVisible(False)
            list_view.setProperty("fluentPreserveParentSurface", True)
            list_view.viewport().setProperty("fluentPreserveParentSurface", True)
            list_view.setFixedSize(320, 234)
            list_view.setHeaderText("Filters")
            list_view.setAccessibleName("Message filters")
            list_view.setIconSize(QSize(24, 24))
            list_view.setSelectionMode(fluentqt.SelectionMode.Multiple)
            filter_model = QStandardItemModel(list_view)
            for index, (text, glyph) in enumerate((
                ("Unread", fluentqt.Typography.Icons.Mail),
                ("Flagged", fluentqt.Typography.Icons.Flag),
                ("Has photos", fluentqt.Typography.Icons.Camera),
                ("From contacts", fluentqt.Typography.Icons.People),
                ("Favorites", fluentqt.Typography.Icons.FavoriteStar),
                ("With documents", fluentqt.Typography.Icons.Document),
                ("Pinned", fluentqt.Typography.Icons.Pin),
                ("Scheduled", fluentqt.Typography.Icons.Calendar),
                ("Archived", fluentqt.Typography.Icons.Folder),
            )):
                item = QStandardItem(text)
                item.setEditable(False)
                item.setData(
                    make_glyph_pixmap(
                        glyph, accent_palette[index % len(accent_palette)], 24
                    ),
                    Qt.ItemDataRole.DecorationRole,
                )
                filter_model.appendRow(item)
            list_view.setModel(filter_model)
            for row in (0, 2):
                list_view.selectionModel().select(
                    filter_model.index(row, 0),
                    QItemSelectionModel.SelectionFlag.Select
                    | QItemSelectionModel.SelectionFlag.Rows,
                )
            """,
            imports=(
                "from PySide6.QtCore import QItemSelectionModel, QRectF, QSize, Qt\n"
                "from PySide6.QtGui import (\n"
                "    QColor, QFont, QGuiApplication, QPainter, QPixmap,\n"
                "    QStandardItem, QStandardItemModel,\n"
                ")"
            ),
        )
    if key == ("list-view", "list-view-horizontal"):
        return focused(
            """
            list_view.setFlow(QListView.Flow.LeftToRight)
            list_view.setModel(model)
            """,
            imports="from PySide6.QtWidgets import QListView",
        )
    if key == ("list-view", "list-view-reorder"):
        return focused(
            """
            list_view = fluentqt.ListView()
            list_view.setHeaderText("Playlist")
            list_view.setModel(model)
            list_view.setCanReorderItems(True)
            """
        )
    if key == ("list-view", "list-view-sections"):
        return focused(
            """
            list_view = fluentqt.ListView()
            list_view.setSectionEnabled(True)

            def section_key(row):
                if row < 3:
                    return "Today"
                if row < 6:
                    return "Yesterday"
                return "Earlier"

            list_view.setSectionKeyFunction(section_key)
            list_view.setModel(model)
            """
        )
    if key == ("list-view", "list-view-scroll-chaining"):
        return focused(
            """
            list_view = fluentqt.ListView()
            list_view.setScrollChainingEnabled(False)
            list_view.setHeaderText("Queue")
            list_view.setModel(model)
            """
        )
    if key == ("list-view", "list-view-placeholder"):
        return focused(
            """
            list_view = fluentqt.ListView()
            list_view.setHeaderText("Downloads")
            list_view.setAccessibleName(list_view.headerText())
            list_view.setFooterText("0 items")
            list_view.setPlaceholderText("No downloads yet")
            list_view.setModel(QStandardItemModel(list_view))
            """,
            imports="from PySide6.QtGui import QStandardItemModel",
        )
    if key == ("split-view", "split-view-basic"):
        return focused(
            """
            split_view = fluentqt.SplitView()
            split_view.addOwnedPane(first_pane)
            split_view.addOwnedPane(second_pane)
            split_view.addOwnedPane(third_pane)
            split_view.setPanePreferredSize(0, 150)
            split_view.setPaneFill(2, True)
            """
        )
    if key == ("split-view", "split-view-vertical-constraints"):
        return focused(
            """
            split_view = fluentqt.SplitView()
            split_view.setOrientation(Qt.Orientation.Vertical)
            split_view.addOwnedPane(
                top_pane,
                fluentqt.SplitViewPaneOptions(80, 110, 150, False),
            )
            split_view.addOwnedPane(
                fill_pane,
                fluentqt.SplitViewPaneOptions(90, 160, 500, True),
            )
            split_view.addOwnedPane(
                bottom_pane,
                fluentqt.SplitViewPaneOptions(60, 120, 140, False),
            )
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("split-view", "split-view-hidden-pane"):
        return focused(
            """
            split_view = fluentqt.SplitView()
            split_view.addOwnedPane(
                first_pane,
                fluentqt.SplitViewPaneOptions(60, 120, 240, False),
            )
            split_view.addOwnedPane(
                details_pane,
                fluentqt.SplitViewPaneOptions(60, 150, 260, False),
            )
            split_view.addOwnedPane(
                fill_pane,
                fluentqt.SplitViewPaneOptions(60, 180, 500, True),
            )

            def toggle_details():
                details_pane.setVisible(not details_pane.isVisible())

            toggle.clicked.connect(toggle_details)
            """
        )
    if key == ("stack-view", "stack-view-replace-pop-to-root"):
        return focused(
            """
            stack_view = fluentqt.StackView()
            stack_view.setTransitionAnimationEnabled(False)
            stack_view.setInitialOwnedItem(root_page)
            stack_view.pushOwnedItem(details_page)
            stack_view.replaceOwnedItem(replacement_page)
            stack_view.popToRoot()
            """
        )
    if key == ("tree-view", "tree-view-reorder"):
        return focused(
            """
            tree.setCanReorderItems(True)
            tree.itemReordered.connect(update_external_order)
            """
        )
    if key == ("tree-view", "tree-view-indicator-motion"):
        return focused(
            """
            tree.setAccessibleName("Folders and documents")
            tree.setSelectionIndicatorVisible(True)
            tree.setIndicatorMotionAnimationEnabled(True)

            parent_index = model.index(0, 0)
            child_index = model.index(0, 0, parent_index)
            sibling_index = model.index(1, 0, parent_index)
            tree.setSelectedItem(parent_index)

            def bind_target(button, index):
                button.clicked.connect(
                    lambda: tree.setSelectedItem(index)
                )

            bind_target(parent_button, parent_index)
            bind_target(child_button, child_index)
            bind_target(sibling_button, sibling_index)
            tree.indicatorHierarchyTransitionChanged.connect(update_status)
            """
        )
    if key == ("accordion", "accordion-single-expansion"):
        return focused(
            """
            accordion = fluentqt.Accordion()
            accordion.setExpansionMode(
                fluentqt.Accordion.ExpansionMode.Single
            )
            accordion.setFixedWidth(520)

            def make_section(title, detail):
                item = fluentqt.Expander()
                item.setHeaderText(title)
                body = QWidget()
                body_layout = QVBoxLayout(body)
                body_layout.setContentsMargins(16, 12, 16, 14)
                body_layout.addWidget(
                    fluentqt.Label("Additional details", body)
                )
                body_layout.addWidget(fluentqt.Label(detail, body))
                item.setOwnedContentWidget(body)
                return item

            account = make_section(
                "Account", "Profile, sign-in, and recovery options."
            )
            notifications = make_section(
                "Notifications",
                "Choose which activity can interrupt you.",
            )
            privacy = make_section(
                "Privacy",
                "Review diagnostics and personalization settings.",
            )
            accordion.addOwnedItem(account)
            accordion.addOwnedItem(notifications)
            accordion.addOwnedItem(privacy)
            account.setExpandedAnimated(True, False)
            """,
            imports="from PySide6.QtWidgets import QVBoxLayout, QWidget",
        )
    if key == ("accordion", "accordion-multiple-expansion"):
        return focused(
            """
            accordion = fluentqt.Accordion()
            accordion.setExpansionMode(
                fluentqt.Accordion.ExpansionMode.Multiple
            )
            accordion.setFixedWidth(520)

            network_item = fluentqt.Expander()
            network_item.setHeaderText("Network")
            network_body = QWidget()
            network_layout = QVBoxLayout(network_body)
            network_layout.setContentsMargins(16, 12, 16, 14)
            network_layout.addWidget(
                fluentqt.Label("Additional details", network_body)
            )
            network_layout.addWidget(
                fluentqt.Label(
                    "Wi-Fi and Ethernet are connected.", network_body
                )
            )
            network_item.setOwnedContentWidget(network_body)

            proxy_item = fluentqt.Expander()
            proxy_item.setHeaderText("Proxy")
            proxy_body = QWidget()
            proxy_layout = QVBoxLayout(proxy_body)
            proxy_layout.setContentsMargins(16, 12, 16, 14)
            proxy_layout.addWidget(
                fluentqt.Label("Additional details", proxy_body)
            )
            proxy_layout.addWidget(
                fluentqt.Label("Use system proxy settings.", proxy_body)
            )
            proxy_item.setOwnedContentWidget(proxy_body)

            accordion.addOwnedItem(network_item)
            accordion.addOwnedItem(proxy_item)
            network_item.setExpandedAnimated(True, False)
            proxy_item.setExpandedAnimated(True, False)
            """,
            imports="from PySide6.QtWidgets import QVBoxLayout, QWidget",
        )
    if key == ("expander", "expander-text-content"):
        return focused(
            """
            expander = fluentqt.Expander()
            expander.setHeaderText("Connection details")

            body = QWidget()
            body_layout = QVBoxLayout(body)
            body_layout.setContentsMargins(16, 12, 16, 14)
            body_layout.setSpacing(4)
            body_layout.addWidget(
                fluentqt.Label("Additional details", body)
            )
            body_layout.addWidget(
                fluentqt.Label(
                    "Server: api.example.com\\nTransport: TLS 1.3", body
                )
            )

            expander.setOwnedContentWidget(body)
            expander.setExpandedAnimated(True, False)
            """,
            imports="from PySide6.QtWidgets import QVBoxLayout, QWidget",
        )
    if key == ("expander", "expander-state-signal"):
        return focused(
            """
            status = fluentqt.Label("Collapsed")

            options = QWidget()
            options_layout = QVBoxLayout(options)
            options_layout.setContentsMargins(16, 12, 16, 14)
            options_layout.addWidget(
                fluentqt.Label("Additional details", options)
            )
            options_layout.addWidget(
                fluentqt.Label(
                    "Diagnostic logging and retry behavior.", options
                )
            )

            expander = fluentqt.Expander()
            expander.setHeaderText("Advanced options")
            expander.setOwnedContentWidget(options)
            expander.expandedChanged.connect(
                lambda expanded: status.setText(
                    "Expanded" if expanded else "Collapsed"
                )
            )
            """,
            imports="from PySide6.QtWidgets import QVBoxLayout, QWidget",
        )
    if key == ("card", "card-surface-appearances"):
        return focused(
            """
            layer = fluentqt.Card()
            layer.setAppearance(fluentqt.Card.Appearance.Layer)
            layer.setFixedSize(170, 88)
            layer_layout = QVBoxLayout(layer)
            layer_layout.setContentsMargins(16, 12, 16, 12)
            layer_layout.addWidget(fluentqt.Label("Layer", layer))
            layer_layout.addWidget(
                fluentqt.Label("Default grouped surface", layer)
            )

            alternate = fluentqt.Card()
            alternate.setAppearance(fluentqt.Card.Appearance.LayerAlt)
            alternate.setFixedSize(170, 88)
            alternate_layout = QVBoxLayout(alternate)
            alternate_layout.setContentsMargins(16, 12, 16, 12)
            alternate_layout.addWidget(
                fluentqt.Label("LayerAlt", alternate)
            )
            alternate_layout.addWidget(
                fluentqt.Label("Alternate layer tone", alternate)
            )

            canvas = fluentqt.Card()
            canvas.setAppearance(fluentqt.Card.Appearance.Canvas)
            canvas.setFixedSize(170, 88)
            canvas_layout = QVBoxLayout(canvas)
            canvas_layout.setContentsMargins(16, 12, 16, 12)
            canvas_layout.addWidget(fluentqt.Label("Canvas", canvas))
            canvas_layout.addWidget(
                fluentqt.Label("Matches the page canvas", canvas)
            )
            """,
            imports="from PySide6.QtWidgets import QVBoxLayout",
        )
    if key == ("card", "card-border-visibility"):
        return focused(
            """
            bordered = fluentqt.Card()
            bordered.setAppearance(fluentqt.Card.Appearance.Layer)
            bordered.setBorderVisible(True)
            bordered.setFixedSize(170, 88)
            bordered_layout = QVBoxLayout(bordered)
            bordered_layout.addWidget(
                fluentqt.Label("Bordered", bordered)
            )
            bordered_layout.addWidget(
                fluentqt.Label("Independent surface", bordered)
            )

            borderless = fluentqt.Card()
            borderless.setAppearance(fluentqt.Card.Appearance.Layer)
            borderless.setBorderVisible(False)
            borderless.setFixedSize(170, 88)
            borderless_layout = QVBoxLayout(borderless)
            borderless_layout.addWidget(
                fluentqt.Label("Borderless", borderless)
            )
            borderless_layout.addWidget(
                fluentqt.Label("Nested composition", borderless)
            )
            """,
            imports="from PySide6.QtWidgets import QVBoxLayout",
        )
    if key == ("content-dialog", "content-dialog-result-buttons"):
        return focused(
            """
            dialog = fluentqt.ContentDialog(window)
            dialog.setTitle("Save your work?")
            dialog.setContent(fluentqt.Label(
                "Unsaved changes in Quarterly report will be lost unless you save them."
            ))
            dialog.setPrimaryButtonText("Save")
            dialog.setSecondaryButtonText("Don't save")
            dialog.setCloseButtonText("Cancel")
            dialog.setDefaultButton(fluentqt.ContentDialog.Primary)

            def finished(result):
                if result == fluentqt.ContentDialog.Primary:
                    message = "Save selected"
                elif result == fluentqt.ContentDialog.Secondary:
                    message = "Don't save selected"
                else:
                    message = "Cancelled"
                fluentqt.Toast.showOrUpdateToast(
                    window, "gallery.action-feedback", message,
                    fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                )

            dialog.finished.connect(finished)
            dialog.finished.connect(dialog.deleteLater)
            dialog.open()
            """,
            imports="from PySide6.QtCore import QMargins",
        )
    overlay_types = {
        ("popup", "popup-modal-dim"): "Popup",
        ("dialog", "dialog-backdrop-effects"): "Dialog",
        ("drawer-view", "drawer-view-backdrop-effects"): "DrawerView",
    }
    if key in overlay_types:
        kind = overlay_types[key]
        return focused(
            "# Full example includes the controls and background action.\n"
            f"overlay = fluentqt.{kind}(window)\n"
            "overlay.setModal(True)\n"
            "overlay.setDim(True)\n"
            "overlay.setDimOpacity(0.12)\n"
            "overlay.setBackdropBlurRadius(8)\n"
            f"overlay.setClosePolicy(fluentqt.{kind}.CloseOnEscape)\n"
            "overlay.open()\n"
        )
    if key == ("flyout", "flyout-command-confirmation"):
        return focused(
            """
            flyout = fluentqt.Flyout(command_button.window())
            flyout.setPlacement(fluentqt.Flyout.Placement.Right)
            confirm = fluentqt.Button("Empty cart", flyout)
            confirm.clicked.connect(flyout.close)
            flyout.showAt(command_button)
            """
        )
    if key == ("flip-view", "flip-view-basic"):
        return _source(
            "flip_view = fluentqt.FlipView()",
            "flip_view.addOwnedPage(sunrise_photo)",
            "flip_view.addOwnedPage(ocean_photo)",
            "flip_view.addOwnedPage(forest_photo)",
            "flip_view.setDragToFlipEnabled(True)",
            "flip_view.setShowPageIndicator(True)",
        )
    if key == ("flip-view", "flip-view-vertical"):
        return _source(
            "flip_view = fluentqt.FlipView()",
            "flip_view.setOrientation(Qt.Orientation.Vertical)",
            "flip_view.setDragToFlipEnabled(True)",
            "flip_view.setShowPageIndicator(True)",
            "flip_view.addOwnedPage(first_page)",
            "flip_view.addOwnedPage(second_page)",
            "flip_view.addOwnedPage(third_page)",
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("flip-view", "flip-view-long-album"):
        return focused(
            """
            album = fluentqt.FlipView()
            album.setMaximumWidth(320)
            album.setFixedHeight(140)
            album.setDragToFlipEnabled(True)
            for number in range(1, 31):
                page = fluentqt.Label(f"Page {number} of 30", album)
                page.setAlignment(Qt.AlignmentFlag.AlignCenter)
                page.setFluentTypography(fluentqt.FontRole.Subtitle)
                page.setAttribute(Qt.WidgetAttribute.WA_TransparentForMouseEvents)
                album.addOwnedPage(page)
            slider = fluentqt.Slider(Qt.Orientation.Horizontal)
            slider.setAccessibleName("Album page")
            slider.setMaximumWidth(320)
            slider.setRange(1, album.pageCount())
            slider.setTracking(False)
            slider.valueChanged.connect(lambda n: album.setCurrentIndex(n - 1))
            album.currentIndexChanged.connect(lambda i: slider.setValue(i + 1))
            layout = QVBoxLayout()
            layout.addWidget(album)
            layout.addWidget(slider)
            """,
            imports="from PySide6.QtCore import Qt\nfrom PySide6.QtWidgets import QVBoxLayout",
        )
    if key == ("flip-view", "flip-view-external-navigation"):
        return _source(
            "flip_view = fluentqt.FlipView()",
            "flip_view.setShowNavigationButtons(False)",
            "flip_view.setShowPageIndicator(False)",
            "previous.clicked.connect(flip_view.goPrevious)",
            "next_button.clicked.connect(flip_view.goNext)",
            "flip_view.currentIndexChanged.connect(update_status)",
        )
    if key == ("stack-view", "stack-view-basic"):
        return _source(
            "stack_view = fluentqt.StackView()",
            "stack_view.setInitialOwnedItem(first_page)",
            "stack_view.pushOwnedItem(next_page)",
            "stack_view.pop()",
            "stack_view.depthChanged.connect(update_status)",
        )
    if key == ("stack-view", "stack-view-transition-type"):
        return _source(
            "stack_view.setTransitionDuration(220)",
            "stack_view.setTransitionType(",
            "    fluentqt.StackView.StackViewTransitionType.ScaleFade",
            ")",
            "stack_view.pushOwnedItem(next_page)",
            "stack_view.pop()",
        )
    if key == ("teaching-tip", "teaching-tip-placement-tail"):
        return focused(
            """
            top = fluentqt.Button("Top")
            right_top = fluentqt.Button("RightTop")
            automatic = fluentqt.Button("Auto")
            tail = fluentqt.ToggleSwitch()
            tail.setAccessibleName("Show TeachingTip tail")
            tail.setIsOn(True)
            tail.setOnContent("Tail")
            tail.setOffContent("No tail")
            status = fluentqt.Label("Placement: none")

            placement_names = {
                fluentqt.TeachingTip.PreferredPlacement.Top: "Top",
                fluentqt.TeachingTip.PreferredPlacement.RightTop: "RightTop",
                fluentqt.TeachingTip.PreferredPlacement.Auto: "Auto",
            }

            def show_tip(anchor, placement):
                name = placement_names[placement]
                tip = fluentqt.TeachingTip(anchor.window())
                tip.setAccessibleName(f"{name} placement tip")
                tip.setPreferredPlacement(placement)
                tip.setTailVisible(tail.isOn())
                tip.setLightDismissEnabled(True)
                tip.setCardSize(QSize(300, 136))
                populate_teaching_tip(
                    tip,
                    f"{name} placement",
                    (
                        "The tail points back to the control that opened "
                        "the tip."
                        if tail.isOn()
                        else "Hide the tail when the surrounding layout "
                        "already makes context clear."
                    ),
                    status,
                )
                tip.opened.connect(
                    lambda: status.setText(
                        f"Placement: {name}, "
                        f"tail {'on' if tail.isOn() else 'off'}"
                    )
                )
                tip.closed.connect(tip.deleteLater)
                tip.showAt(anchor)

            top.clicked.connect(
                lambda: show_tip(
                    top, fluentqt.TeachingTip.PreferredPlacement.Top
                )
            )
            right_top.clicked.connect(
                lambda: show_tip(
                    right_top,
                    fluentqt.TeachingTip.PreferredPlacement.RightTop,
                )
            )
            automatic.clicked.connect(
                lambda: show_tip(
                    automatic,
                    fluentqt.TeachingTip.PreferredPlacement.Auto,
                )
            )
            """,
            imports="from PySide6.QtCore import QSize",
        )
    if key == ("coach-mark", "coach-mark-targeted-glide"):
        return _source(
            "coach = fluentqt.CoachMark(window)",
            "page.destroyed.connect(coach.deleteLater)",
            "coach.setCardSize(QSize(320, 150))",
            "coach.setPlacement(fluentqt.CoachMark.Placement.Bottom)",
            "coach.setTarget(target_button)",
            'close_button.setAccessibleName("Close")',
            "close_button.clicked.connect(coach.close)",
            "coach.open()",
            imports="from PySide6.QtCore import QSize",
        )
    if key == ("flyout", "flyout-placement-anchors"):
        return _source(
            "flyout = fluentqt.Flyout(window)",
            "flyout.setPlacement(fluentqt.Flyout.Placement.Right)",
            "populate_flyout(flyout)",
            "flyout.closed.connect(flyout.deleteLater)",
            "flyout.showAt(anchor_button)",
        )
    if key == ("drawer-view", "drawer-view-edges"):
        return _source(
            "drawer = fluentqt.DrawerView(host)",
            "drawer.setDrawerLength(170)",
            "drawer.setModal(False)",
            "drawer.setDim(False)",
            "",
            "def open_from(edge):",
            "    drawer.setEdge(edge)",
            "    drawer.open()",
        )
    return None
