"""Executable Python counterparts of the layout samples."""

from textwrap import dedent

from .native_samples import _source, register_source_samples
from .native_source_files import complete_sample_source_files


def _script(body: str) -> str:
    return (
        "import fluentqt\n"
        "from PySide6.QtCore import QMarginsF, QPointF, Qt\n"
        "from PySide6.QtWidgets import QHBoxLayout, QSizePolicy, QVBoxLayout, QWidget\n\n"
        + dedent(body).strip() + "\n"
    )


def connection_form_source_files(result):
    return complete_sample_source_files(result, "connection_form.py")


def file_browser_source_files(result):
    return complete_sample_source_files(result, "file_browser.py")


register_source_samples(
    "list-detail-view",
    ("ListDetailView", "ListView", "TextEdit"),
    {
        "list-detail-basic": (
            "panel",
            _script('''
                panel = QWidget()
                body = QVBoxLayout(panel)
                body.setContentsMargins(0, 0, 0, 0)
                body.setSpacing(12)
                width = fluentqt.ComboBox(panel)
                width.setObjectName("listDetailPreviewWidth")
                width.setAccessibleName("Preview width")
                width.addItems(["Wide preview", "Narrow preview"])
                body.addWidget(width, 0, Qt.AlignLeft)
                view = fluentqt.ListDetailView(panel)
                view.setObjectName("basicListDetailView")
                view.setCompactThreshold(520)
                view.setMaximumWidth(640)
                view.setFixedHeight(156)
                body.addWidget(view, 0, Qt.AlignLeft)
                list_layout = QVBoxLayout(view.listPane())
                list_layout.addWidget(fluentqt.Label("Notes", view.listPane()))
                open_button = fluentqt.Button("Open meeting note", view.listPane())
                list_layout.addWidget(open_button)
                list_layout.addStretch()
                detail_layout = QVBoxLayout(view.detailPane())
                back = fluentqt.Button("Back to notes", view.detailPane())
                back.setFluentStyle(fluentqt.Button.Subtle)
                back.setVisible(view.isCompact())
                detail_layout.addWidget(back, 0, Qt.AlignLeft)
                detail_layout.addWidget(fluentqt.Label("Meeting note", view.detailPane()))
                editor = fluentqt.LineEdit(view.detailPane())
                editor.setAccessibleName("Note draft")
                editor.setText("Discuss the next release")
                detail_layout.addWidget(editor)
                detail_layout.addStretch()
                open_button.clicked.connect(view.showDetail)
                back.clicked.connect(view.showList)
                view.compactChanged.connect(back.setVisible)
                width.currentIndexChanged.connect(
                    lambda index: view.setMaximumWidth(640 if index == 0 else 360))
            '''),
        ),
        "list-detail-file-browser": (
            "panel",
            _script(r'''
                from PySide6.QtCore import QMargins, QPersistentModelIndex, QSignalBlocker, QSize
                from PySide6.QtCore import QSortFilterProxyModel
                from PySide6.QtGui import QAction, QColor, QIcon, QKeySequence, QPixmap
                from PySide6.QtGui import QStandardItem, QStandardItemModel, QRegion
                from PySide6.QtWidgets import QHBoxLayout, QLayout


                class FileBrowserSample(fluentqt.FluentWidget):
                    Draft, Modified, Saved, Folder = range(int(Qt.UserRole), int(Qt.UserRole) + 4)

                    def __init__(self, parent=None):
                        super().__init__(parent)
                        self.model = None
                        self.current = QPersistentModelIndex()
                        self.filtering = False
                        self.new_count = 0
                        self.setObjectName("fileBrowserSample")
                        self.setMaximumWidth(960)
                        self.setMinimumHeight(644)
                        body = self.column(self)
                        body.setSpacing(fluentqt.Spacing.Medium)
                        body.setSizeConstraint(QLayout.SetNoConstraint)
                        self.surface = fluentqt.Card(self)
                        self.surface.setObjectName("fileBrowserSurface")
                        self.surface.setFixedHeight(600)
                        fluentqt.set_widget_theme_overrides(self.surface, {"radius": {"control": 8}})
                        surface = self.column(self.surface, 1)
                        surface.setSizeConstraint(QLayout.SetNoConstraint)
                        body.addWidget(self.surface)
                        toolbar = self.row(self.surface, 52, fluentqt.Spacing.Medium)
                        self.breadcrumb = QWidget(self.surface)
                        path = QHBoxLayout(self.breadcrumb)
                        path.setContentsMargins(0, 0, 0, 0)
                        path.setSpacing(fluentqt.Spacing.Medium)
                        path.addWidget(fluentqt.FontIcon("ic_fluent_folder_20_regular", self.breadcrumb))
                        path.addWidget(self.label("Workspace", secondary=True))
                        chevron = fluentqt.FontIcon("ic_fluent_chevron_right_20_regular", self.breadcrumb)
                        chevron.setIconSize(fluentqt.Typography.IconSize.Compact)
                        path.addWidget(chevron)
                        toolbar.addWidget(self.breadcrumb)
                        self.folder_title = self.label("Documents", fluentqt.FontRole.BodyStrong)
                        toolbar.addWidget(self.folder_title)
                        self.back = self.button("Files", "fileBrowserBack", fluentqt.Button.Subtle)
                        self.back.setIconGlyph(fluentqt.Typography.Icons.Back)
                        self.back.setAccessibleName("Back to files")
                        toolbar.addWidget(self.back)
                        toolbar.addStretch()
                        self.wide_search = self.search("fileBrowserSearch")
                        self.wide_search.setFixedWidth(204)
                        toolbar.addWidget(self.wide_search)
                        self.new = self.button("New file", "fileBrowserNew")
                        self.new.setIconGlyph(fluentqt.Typography.Icons.Add)
                        self.new.setAccessibleName("New file")
                        toolbar.addWidget(self.new)
                        self.more = self.button("", "fileBrowserMore", fluentqt.Button.Subtle)
                        self.more.setIconGlyph(fluentqt.Typography.Icons.More)
                        self.more.setAccessibleName("File options")
                        fluentqt.ToolTip.attach(self.more, self.more.accessibleName())
                        toolbar.addWidget(self.more)
                        self.compact_save = self.button("Save", "fileBrowserCompactSave", fluentqt.Button.Accent)
                        toolbar.addWidget(self.compact_save)
                        surface.addWidget(toolbar.parentWidget())
                        surface.addWidget(fluentqt.Divider(self.surface))
                        self.view = fluentqt.ListDetailView(self.surface)
                        self.view.setObjectName("fileBrowserLayout")
                        self.view.setListPaneWidth(320)
                        surface.addWidget(self.view, 1)
                        listing = self.column(self.view.listPane())
                        search_row = self.row(self.view.listPane(), 56, fluentqt.Spacing.Medium)
                        self.search_row = search_row.parentWidget()
                        self.narrow_search = self.search("fileBrowserCompactSearch")
                        search_row.addWidget(self.narrow_search)
                        listing.addWidget(self.search_row)
                        headings = self.row(self.view.listPane(), 36, 0)
                        headings.setContentsMargins(48, 0, 12, 0)
                        headings.addWidget(self.label("Name", fluentqt.FontRole.Caption, True))
                        headings.addStretch()
                        headings.addWidget(self.label("Modified", fluentqt.FontRole.Caption, True))
                        listing.addWidget(headings.parentWidget())
                        self.files = fluentqt.ListView(self.view.listPane())
                        self.files.setObjectName("fileBrowserList")
                        self.files.setAccessibleName("Documents")
                        self.files.setBorderVisible(False)
                        self.files.setScrollChainingEnabled(False)
                        self.files.setTrailingTextRole(self.Modified)
                        self.files.setIconSize(QSize(20, 20))
                        self.files.setSpacing(0)
                        self.files.setPlaceholderText("No matching files")
                        listing.addWidget(self.files, 1)
                        listing.addWidget(fluentqt.Divider(self.view.listPane()))
                        footer = self.row(self.view.listPane(), 28, fluentqt.Spacing.Standard)
                        self.count = self.label("", fluentqt.FontRole.Caption, True)
                        footer.addWidget(self.count)
                        listing.addWidget(footer.parentWidget())
                        detail = self.column(self.view.detailPane())
                        heading = self.row(self.view.detailPane(), 64, fluentqt.Spacing.Large)
                        identity = QVBoxLayout()
                        identity.setSpacing(fluentqt.Spacing.XSmall)
                        identity.setAlignment(Qt.AlignVCenter)
                        self.title = self.label("", fluentqt.FontRole.BodyStrong)
                        self.title.setObjectName("fileBrowserTitle")
                        self.title.setMinimumWidth(0)
                        identity.addWidget(self.title)
                        state = QHBoxLayout()
                        state.setSpacing(fluentqt.Spacing.XSmall)
                        self.dirty = fluentqt.InfoBadge(self)
                        self.dirty.setDisplayMode(fluentqt.InfoBadge.InfoBadgeDisplayMode.Dot)
                        self.dirty.setStatus(fluentqt.InfoBadge.InfoBadgeStatus.Caution)
                        self.dirty.setBeaconDiameter(5)
                        self.dirty.setFixedSize(5, 5)
                        self.dirty.setAccessibleName("Unsaved changes")
                        state.addWidget(self.dirty)
                        self.status = self.label("", fluentqt.FontRole.Caption, True)
                        self.status.setObjectName("fileBrowserStatus")
                        state.addWidget(self.status)
                        state.addStretch()
                        identity.addLayout(state)
                        heading.addLayout(identity, 1)
                        self.save = self.button("Save", "fileBrowserSave", fluentqt.Button.Accent)
                        heading.addWidget(self.save)
                        detail.addWidget(heading.parentWidget())
                        detail.addWidget(fluentqt.Divider(self.view.detailPane()))
                        self.editor = fluentqt.TextEdit(self.view.detailPane())
                        self.editor.setObjectName("fileBrowserEditor")
                        self.editor.setAccessibleName("File contents")
                        self.editor.setAutoResizeEnabled(False)
                        self.editor.setFrameVisible(False)
                        self.editor.setContentMargins(QMargins(24, 24, 24, 24))
                        self.editor.setLineHeight(fluentqt.Spacing.ControlHeight.Small)
                        self.editor.setScrollChainingEnabled(False)
                        detail.addWidget(self.editor, 1)
                        detail.addWidget(fluentqt.Divider(self.view.detailPane()))
                        footer = self.row(self.view.detailPane(), 28, fluentqt.Spacing.Standard)
                        self.file_type = self.label("", fluentqt.FontRole.Caption, True)
                        self.position = self.label("", fluentqt.FontRole.Caption, True)
                        footer.addWidget(self.file_type)
                        footer.addStretch()
                        footer.addWidget(self.position)
                        detail.addWidget(footer.parentWidget())
                        narrow = self.button("Narrow preview", "fileBrowserNarrow", fluentqt.Button.Subtle)
                        narrow.setCheckable(True)
                        narrow.toggled.connect(self.preview_narrow)
                        body.addWidget(narrow, 0, Qt.AlignLeft)
                        self.document_icon = self.glyph_icon("ic_fluent_document_text_20_regular", 20)
                        self.folder_icon = self.glyph_icon("ic_fluent_folder_20_regular", 20)
                        self.model = QStandardItemModel(self)
                        names = ["Design assets", "getting-started.md", "layout-notes.md",
                                 "architecture.md", "keyboard.md", "roadmap.md", "changelog.md",
                                 "theme-tokens.json", "contributing.md", "license.txt",
                                 "release-notes.md", "readme.md"]
                        dates = ["Oct 18", "11:20", "10:42", "Yesterday", "Oct 18", "Oct 18",
                                 "Oct 17", "Oct 17", "Oct 16", "Oct 15", "Oct 15", "Oct 14"]
                        for index, (name, date) in enumerate(zip(names, dates)):
                            contents = self.layout_notes() if index == 2 else f"# {name}\n\nNotes for this workspace.\n"
                            self.add_file(name, date, contents, index == 0)
                        self.model.item(0).setData(
                            "Design assets\n\nFolder contents\n\napp-icon.svg\ncolor-tokens.json\nREADME.md", self.Draft)
                        self.model.item(2).setData(self.layout_notes().split("Next:")[0], self.Saved)
                        for index in range(1, 21):
                            self.add_file(f"meeting-notes-{index:02d}.md", "Oct 12",
                                          f"# Meeting notes {index}\n\nDecisions\n\n"
                                          + "Keep the next step small and reviewable.\n" * 40)
                        self.proxy = QSortFilterProxyModel(self)
                        self.proxy.setSourceModel(self.model)
                        self.proxy.setFilterCaseSensitivity(Qt.CaseInsensitive)
                        self.proxy.setFilterKeyColumn(0)
                        self.files.setModel(self.proxy)
                        self.files.selectionModel().currentChanged.connect(self.select_file)
                        self.files.clicked.connect(self.open_file)
                        self.files.activated.connect(self.open_file)
                        self.open_action = QAction(self.files)
                        self.open_action.setShortcuts([QKeySequence(Qt.Key_Return), QKeySequence(Qt.Key_Enter)])
                        self.open_action.setShortcutContext(Qt.WidgetShortcut)
                        self.files.addAction(self.open_action)
                        self.open_action.triggered.connect(self.open_file)
                        self.back.clicked.connect(self.show_files)
                        self.view.compactChanged.connect(self.update_chrome)
                        self.view.currentPaneChanged.connect(self.update_chrome)
                        self.wide_search.textChanged.connect(self.filter_files)
                        self.narrow_search.textChanged.connect(self.filter_files)
                        self.editor.textChanged.connect(self.update_draft)
                        self.editor.cursorPositionChanged.connect(self.update_position)
                        self.save_action = QAction(self)
                        self.save_action.setShortcut(QKeySequence.Save)
                        self.save_action.setShortcutContext(Qt.WidgetWithChildrenShortcut)
                        self.addAction(self.save_action)
                        self.save_action.triggered.connect(self.save_file)
                        self.save.clicked.connect(self.save_action.trigger)
                        self.compact_save.clicked.connect(self.save_action.trigger)
                        self.new.clicked.connect(self.new_file)
                        self.menu = fluentqt.FluentMenu("File options", self)
                        self.menu.addAction("Show current file").triggered.connect(self.reveal_current)
                        self.menu.addAction("Clear search").triggered.connect(self.wide_search.clear)
                        self.more.clicked.connect(lambda: self.menu.popup(
                            self.more.mapToGlobal(self.more.rect().bottomLeft())))
                        self.files.setCurrentIndex(self.proxy.index(2, 0))
                        self.view.showList()
                        self.on_theme_updated()
                        self.update_chrome()

                    @staticmethod
                    def column(parent, margin=0):
                        layout = QVBoxLayout(parent)
                        layout.setContentsMargins(margin, margin, margin, margin)
                        layout.setSpacing(0)
                        return layout

                    @staticmethod
                    def row(parent, height, inset):
                        widget = QWidget(parent)
                        widget.setFixedHeight(height)
                        layout = QHBoxLayout(widget)
                        layout.setContentsMargins(inset, 0, inset, 0)
                        layout.setSpacing(fluentqt.Spacing.Small)
                        return layout

                    def label(self, text, role=fluentqt.FontRole.Body, secondary=False):
                        label = fluentqt.Label(text, self)
                        label.setFluentTypography(role)
                        label.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Fixed)
                        if secondary:
                            label.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                        return label

                    def button(self, text, name, style=fluentqt.Button.Standard):
                        button = fluentqt.Button(text, self)
                        button.setObjectName(name)
                        button.setFluentStyle(style)
                        return button

                    def search(self, name):
                        field = fluentqt.LineEdit(self)
                        field.setObjectName(name)
                        field.setPlaceholderText("Search files…")
                        field.setAccessibleName("Search files")
                        icon = fluentqt.FontIcon("ic_fluent_search_20_regular", field)
                        icon.setIconSize(16)
                        icon.setFixedSize(16, 16)
                        icon.setAttribute(Qt.WA_TransparentForMouseEvents)
                        layout = QHBoxLayout(field)
                        layout.setContentsMargins(fluentqt.Spacing.Small, 0, fluentqt.Spacing.Small, 0)
                        layout.addWidget(icon, 0, Qt.AlignVCenter)
                        layout.addStretch()
                        margins = field.contentMargins()
                        margins.setLeft(32)
                        field.setContentMargins(margins)
                        return field

                    def glyph_icon(self, glyph, size):
                        icon = fluentqt.FontIcon(glyph, self)
                        icon.hide()
                        icon.setIconSize(size)
                        icon.resize(size, size)
                        dpr = max(1.0, self.devicePixelRatioF())
                        pixmap = QPixmap(round(size * dpr), round(size * dpr))
                        pixmap.setDevicePixelRatio(dpr)
                        pixmap.fill(Qt.transparent)
                        icon.render(pixmap, QPointF(0, 0).toPoint(), QRegion(), QWidget.DrawChildren)
                        icon.deleteLater()
                        return QIcon(pixmap)

                    def on_theme_updated(self):
                        if getattr(self, "model", None) is None:
                            return
                        colors = self.theme_tokens().colors
                        self.document_icon = self.glyph_icon("ic_fluent_document_text_20_regular", 20)
                        self.folder_icon = self.glyph_icon("ic_fluent_folder_20_regular", 20)
                        for row in range(self.model.rowCount()):
                            item = self.model.item(row)
                            item.setIcon(self.folder_icon if item.data(self.Folder) else self.document_icon)
                        secondary = QColor(colors.textSecondary)
                        search_text = (f"#{secondary.red():02x}{secondary.green():02x}"
                                       f"{secondary.blue():02x}{secondary.alpha():02x}")
                        mode = {fluentqt.Theme.Dark: "dark", fluentqt.Theme.HighContrast: "contrast"}.get(
                            self.effective_theme(), "light")
                        search_theme = {mode: {"textTertiary": search_text}}
                        fluentqt.set_widget_theme_overrides(self.wide_search, search_theme)
                        fluentqt.set_widget_theme_overrides(self.narrow_search, search_theme)
                        self.update()

                    def add_file(self, name, modified, contents, folder=False):
                        item = QStandardItem(name)
                        item.setEditable(False)
                        item.setSizeHint(QSize(0, fluentqt.Spacing.ControlHeight.Large))
                        for role, value in [(self.Draft, contents), (self.Saved, contents),
                                            (self.Modified, modified), (self.Folder, folder)]:
                            item.setData(value, role)
                        item.setData(f"{name}, modified {modified}", Qt.AccessibleTextRole)
                        item.setIcon(self.folder_icon if folder else self.document_icon)
                        self.model.appendRow(item)

                    def select_file(self, index):
                        if self.filtering or not index.isValid():
                            return
                        source = self.proxy.mapToSource(index)
                        if source == self.current:
                            return
                        self.current = QPersistentModelIndex(source)
                        self.title.setText(index.data())
                        with QSignalBlocker(self.editor):
                            self.editor.setPlainText(source.data(self.Draft))
                            self.editor.setReadOnly(bool(source.data(self.Folder)))
                        self.update_state()
                        self.update_position()
                        if not self.view.isCompact():
                            self.view.showDetail()

                    def open_file(self):
                        if self.files.currentIndex().isValid():
                            self.view.showDetail()
                            self.editor.setFocus()

                    def preview_narrow(self, checked):
                        if checked:
                            self.preview_width = self.width()
                        self.setMaximumWidth(400 if checked else 960)
                        self.resize(400 if checked else self.preview_width, self.height())

                    def show_files(self):
                        self.view.showList()
                        self.files.setFocus()

                    def filter_files(self, text):
                        with QSignalBlocker(self.wide_search), QSignalBlocker(self.narrow_search):
                            if self.wide_search.text() != text:
                                self.wide_search.setText(text)
                            if self.narrow_search.text() != text:
                                self.narrow_search.setText(text)
                        self.filtering = True
                        self.proxy.setFilterFixedString(text)
                        self.files.setCurrentIndex(self.proxy.mapFromSource(self.current))
                        self.filtering = False
                        self.update_state()

                    def update_draft(self):
                        if self.current.isValid():
                            self.model.setData(self.current, self.editor.toPlainText(), self.Draft)
                            self.update_state()
                            self.view.showDetail()

                    def save_file(self):
                        if not self.current.isValid() or self.current.data(self.Folder):
                            return
                        self.model.setData(self.current, self.current.data(self.Draft), self.Saved)
                        self.model.setData(self.current, "Just now", self.Modified)
                        self.model.setData(self.current, f"{self.current.data()}, modified Just now",
                                           Qt.AccessibleTextRole)
                        self.update_state()

                    def new_file(self):
                        self.filter_files("")
                        self.new_count += 1
                        self.add_file(f"untitled-{self.new_count}.md", "Just now", "# Untitled\n\n")
                        row = self.model.rowCount() - 1
                        self.model.item(row).setData("", self.Saved)
                        self.files.setCurrentIndex(self.proxy.mapFromSource(self.model.index(row, 0)))
                        self.open_file()

                    def reveal_current(self):
                        self.filter_files("")
                        self.files.scrollTo(self.files.currentIndex())

                    def update_state(self):
                        folder = bool(self.current.data(self.Folder))
                        dirty = not folder and self.current.data(self.Draft) != self.current.data(self.Saved)
                        self.dirty.setVisible(dirty)
                        self.status.setText("Folder · 3 items" if folder else
                                            "Unsaved changes" if dirty else "Saved in memory")
                        self.save.setEnabled(dirty)
                        self.compact_save.setEnabled(dirty)
                        name = self.current.data() or ""
                        kind = "Markdown" if name.endswith(".md") else "Plain text"
                        self.file_type.setText("Folder" if folder else f"{kind} · UTF-8")
                        selected = " · 1 selected" if self.files.currentIndex().isValid() else ""
                        self.count.setText(f"{self.proxy.rowCount()} items{selected}")

                    def update_position(self):
                        cursor = self.editor.textCursor()
                        self.position.setText(f"Ln {cursor.blockNumber() + 1}, Col {cursor.positionInBlock() + 1}")

                    def update_chrome(self):
                        compact = self.view.isCompact()
                        detail = compact and self.view.currentPane() == fluentqt.ListDetailView.Pane.Detail
                        self.breadcrumb.setVisible(not compact)
                        self.folder_title.setVisible(not detail)
                        self.back.setVisible(detail)
                        self.wide_search.setVisible(not compact)
                        self.new.setVisible(not detail)
                        self.new.setText("" if compact else "New file")
                        self.more.setVisible(compact and not detail)
                        self.compact_save.setVisible(detail)
                        self.search_row.setVisible(compact)
                        self.save.setVisible(not compact)

                    @staticmethod
                    def layout_notes():
                        return (
                            "# Layout notes\n\nKeep the browser quiet. Let the document lead.\n\n"
                            "## Wide windows\n- List on the left, content on the right.\n"
                            "- One divider. No cards inside cards.\n\n## Small windows\n"
                            "- Open a file to focus on its contents.\n"
                            "- Return to the same place in the list.\n\nNext: refine the empty state."
                        )


                panel = FileBrowserSample()
            '''),
        ),
    },
)


register_source_samples(
    "field",
    ("Field", "FormController"),
    {
        "field-connection-form": (
            "panel",
            _script('''
                from PySide6.QtCore import QMargins, QTimer, QUrl
                from PySide6.QtWidgets import QBoxLayout

                class ConnectionForm(fluentqt.Card):
                    def __init__(self, parent=None):
                        super().__init__(parent)
                        self.setObjectName("connectionForm")
                        self.setMaximumWidth(560)
                        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Maximum)
                        self.body = QVBoxLayout(self)
                        self.body.setContentsMargins(32, 32, 32, 32)
                        self.body.setSpacing(24)
                        self.body.setAlignment(Qt.AlignTop)
                        heading = QWidget(self)
                        header = QVBoxLayout(heading)
                        header.setContentsMargins(0, 0, 0, 0)
                        header.setSpacing(8)
                        header.addWidget(self.label("Connection settings", fluentqt.FontRole.Subtitle))
                        header.addWidget(self.label(
                            "Configure the endpoint used by this workspace.", fluentqt.FontRole.Body, True))
                        self.body.addWidget(heading)
                        self.form = fluentqt.FormController(self)
                        self.form.setObjectName("connectionFormController")
                        self.editors = {}
                        self.add_field("name", "Connection name",
                            "A name to identify this connection.", "Production API")
                        self.add_field("address", "Server address",
                            "Use HTTPS. Try offline.example to see a connection error.",
                            "https://api.example.com/v1")
                        self.add_field("token", "API token", "Use any 8 characters in this demo.", "", True)
                        self.status = self.label("No unsaved changes", fluentqt.FontRole.Caption, True)
                        self.status.setObjectName("connectionStatus")
                        self.status.setMinimumHeight(16)
                        self.body.addWidget(self.status)
                        actions = QWidget(self)
                        self.actions = QBoxLayout(QBoxLayout.LeftToRight, actions)
                        self.actions.setContentsMargins(0, 0, 0, 0)
                        self.actions.setSpacing(8)
                        self.test_button = fluentqt.Button("Test connection", actions)
                        self.test_button.setObjectName("connectionTest")
                        self.save_button = fluentqt.Button("Save connection", actions)
                        self.save_button.setObjectName("connectionSave")
                        self.save_button.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                        self.actions.addWidget(self.test_button)
                        self.actions.addWidget(self.save_button)
                        self.body.addWidget(actions)
                        self.body.addWidget(self.label(
                            "Local demo · no credentials are sent or stored.", fluentqt.FontRole.Caption, True))
                        self.form.validationRequested.connect(self.validate_field)
                        self.form.submitRequested.connect(lambda token: self.later(
                            450, lambda: self.form.completeSubmit(token, True)))
                        self.form.stateChanged.connect(self.update_status)
                        self.form.submissionFinished.connect(lambda success:
                            fluentqt.Toast.showOrUpdateToast(
                                self, "gallery.action-feedback", "Connection saved for this demo",
                                fluentqt.Toast.Success, 2200, fluentqt.Toast.Top,
                                QMargins(16, 50, 16, 16),
                            ) if success else None)
                        self.test_button.clicked.connect(self.form.validate)
                        self.save_button.clicked.connect(self.form.submit)

                    def label(self, text, role, secondary=False):
                        result = fluentqt.Label(text, self)
                        result.setFluentTypography(role)
                        result.setTextColorRole(fluentqt.Label.TextColorRole.Secondary if secondary
                                                else fluentqt.Label.TextColorRole.Primary)
                        result.setWordWrap(True)
                        return result

                    def add_field(self, key, title, helper, value, secret=False):
                        field = fluentqt.Field(self)
                        field.setObjectName("connectionField_" + key)
                        field.setLabelText(title)
                        field.setHelperText(helper)
                        editor = fluentqt.PasswordBox() if secret else fluentqt.LineEdit()
                        editor.setObjectName("connectionInput_" + key)
                        editor.setText(value)
                        editor.setMinimumHeight(fluentqt.Spacing.ControlHeight.Standard)
                        if secret:
                            editor.setPlaceholderText("Enter a demo token")
                        field.setOwnedEditor(editor)
                        self.body.addWidget(field)
                        self.editors[key] = editor
                        self.form.addField(key, field)
                        editor.textChanged.connect(lambda _text: self.form.markFieldChanged(key))
                        editor.editingFinished.connect(lambda: self.form.setFieldTouched(key))

                    def later(self, delay, callback):
                        timer = QTimer(self.form)
                        timer.setSingleShot(True)
                        def finish():
                            timer.deleteLater()
                            callback()
                        timer.timeout.connect(finish)
                        timer.start(delay)

                    def validate_field(self, key, token):
                        value = self.editors[key].text().strip()
                        if key == "name":
                            self.form.completeValidation(key, token, bool(value),
                                "" if value else "Enter a connection name.")
                        elif key == "token":
                            self.form.completeValidation(key, token, len(value) >= 8,
                                "" if len(value) >= 8 else "Enter at least 8 characters.")
                        else:
                            url = QUrl(value, QUrl.StrictMode)
                            if not url.isValid() or url.scheme() != "https" or not url.host():
                                self.form.completeValidation(key, token, False, "Enter a valid HTTPS address.")
                                return
                            reachable = "offline" not in value.lower()
                            self.later(650, lambda: self.form.completeValidation(key, token, reachable,
                                "Connection verified." if reachable else "Server unavailable. Try another address."))

                    def update_status(self):
                        busy = self.form.isValidating() or self.form.isSubmitting()
                        self.test_button.setEnabled(not busy)
                        self.save_button.setEnabled(not busy)
                        self.save_button.setText("Saving…" if self.form.isSubmitting() else "Save connection")
                        if self.form.isValidating():
                            message = "Checking connection…"
                        elif self.form.isSubmitting():
                            message = "Saving connection…"
                        elif self.form.errorMessages():
                            message = chr(10).join(self.form.errorMessages())
                        elif self.form.submissionError():
                            message = self.form.submissionError()
                        elif self.form.isValid():
                            message = "Ready to save · unsaved changes" if self.form.isDirty() else "Connection verified."
                        else:
                            message = "Unsaved changes" if self.form.isDirty() else "No unsaved changes"
                        self.status.setText(message)

                    def resizeEvent(self, event):
                        super().resizeEvent(event)
                        narrow = self.width() < 400
                        padding = 16 if narrow else 32
                        self.body.setContentsMargins(padding, padding, padding, padding)
                        self.actions.setDirection(QBoxLayout.TopToBottom if narrow else QBoxLayout.LeftToRight)

                panel = ConnectionForm()
            '''),
        ),
    },
)

register_source_samples(
    "flex-layout",
    ("FlexLayout", "FlexItemOptions"),
    {
        "flex-layout-basic": (
            "root",
            _script('''
                root = QWidget()
                vbox = QVBoxLayout(root)
                vbox.setContentsMargins(0, 0, 0, 0)
                vbox.setSpacing(10)
                controls = QWidget(root)
                ctrl_row = QHBoxLayout(controls)
                ctrl_row.setContentsMargins(0, 0, 0, 0)
                ctrl_row.setSpacing(10)
                justify = fluentqt.ComboBox(controls)
                justify.setAccessibleName("Justify content")
                justify.addItems(["FlexStart", "Center", "FlexEnd", "SpaceBetween", "SpaceAround"])
                wrap_check = fluentqt.CheckBox("Wrap lines", controls)
                wrap_check.setChecked(True)
                grow_check = fluentqt.CheckBox("Grow primary (flexGrow)", controls)
                grow_check.setChecked(False)
                ctrl_row.addWidget(justify)
                ctrl_row.addWidget(wrap_check)
                ctrl_row.addWidget(grow_check)
                ctrl_row.addStretch()
                vbox.addWidget(controls)

                width_bar = QWidget(root)
                width_row = QHBoxLayout(width_bar)
                width_row.setContentsMargins(0, 0, 0, 0)
                width_row.setSpacing(10)
                width_label = fluentqt.Label("Container width: 340 px", width_bar)
                width_slider = fluentqt.Slider(Qt.Horizontal, width_bar)
                width_slider.setAccessibleName("Container width")
                width_slider.setRange(220, 560)
                width_slider.setValue(340)
                width_slider.setFixedWidth(220)
                width_row.addWidget(width_label)
                width_row.addWidget(width_slider)
                width_row.addStretch()
                vbox.addWidget(width_bar)

                surface = fluentqt.Card(root)
                flex = fluentqt.FlexLayout(surface)
                flex.setContentsMargins(12, 12, 12, 12)
                flex.setGap(8)
                flex.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
                primary = fluentqt.Button("Primary", surface)
                primary.setFluentStyle(fluentqt.Button.Accent)
                flex.addWidget(primary)
                flex.addWidget(fluentqt.Button("Filters", surface))
                flex.addWidget(fluentqt.Button("Metrics", surface))
                flex.addWidget(fluentqt.Button("Alerts", surface))
                flex.addWidget(fluentqt.Button("Export", surface))
                flex.addWidget(fluentqt.Button("Settings", surface))
                vbox.addWidget(surface)

                J = fluentqt.FlexLayout.JustifyContent
                W = fluentqt.FlexLayout.Wrap
                modes = [J.FlexStart, J.Center, J.FlexEnd, J.SpaceBetween, J.SpaceAround]
                def apply_width(width):
                    surface.setFixedWidth(width)
                    surface.setFixedHeight(max(56, flex.heightForWidth(width)))
                def on_justify(idx):
                    if 0 <= idx < len(modes): flex.setJustifyContent(modes[idx])
                def on_wrap(checked):
                    flex.setWrap(W.Wrap if checked else W.NoWrap)
                    apply_width(width_slider.value())
                def on_grow(checked):
                    opts = fluentqt.FlexItemOptions()
                    opts.flexGrow = 1.0 if checked else 0.0
                    flex.setItemOptions(primary, opts)
                    apply_width(width_slider.value())
                def on_width(width):
                    width_label.setText(f"Container width: {width} px")
                    apply_width(width)
                apply_width(340)
                justify.currentIndexChanged.connect(on_justify)
                wrap_check.toggled.connect(on_wrap)
                grow_check.toggled.connect(on_grow)
                width_slider.valueChanged.connect(on_width)
            '''),
        ),
    },
)


register_source_samples(
    "setting-card",
    ("SettingCard", "ToggleSwitch", "ComboBox", "Button", "Label", "Slider"),
    {
        "setting-card-basic": (
            "stack",
            _script('''
                stack = QWidget()
                layout = QVBoxLayout(stack)

                toggle_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Brush,
                    "Animations",
                    "Play smooth Fluent transitions across views and overlays.",
                    stack,
                )
                toggle = fluentqt.ToggleSwitch(toggle_card)
                toggle.setIsOn(True)
                toggle_card.setOwnedActionWidget(toggle)

                choice_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Volume,
                    "Sound output",
                    "Select the default playback device for alerts.",
                    stack,
                )
                output_box = fluentqt.ComboBox(choice_card)
                output_box.addItems(["Studio Speakers", "Desk Headphones"])
                choice_card.setOwnedActionWidget(output_box)

                text_only_card = fluentqt.SettingCard(
                    "",
                    "Startup workspace",
                    "Text aligns flush left when iconGlyph is empty.",
                    stack,
                )
                reset = fluentqt.Button("Reset", text_only_card)
                text_only_card.setOwnedActionWidget(reset)

                layout.addWidget(toggle_card)
                layout.addWidget(choice_card)
                layout.addWidget(text_only_card)
            '''),
        ),
        "setting-card-clickable": (
            "stack",
            _script('''
                stack = QWidget()
                layout = QVBoxLayout(stack)

                status = fluentqt.Label("Click any enabled card or press Enter/Space.", stack)
                status.setObjectName("settingCardClickableStatus")
                status.setFluentTypography(fluentqt.Typography.FontRole.Caption)
                status.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                status.setWordWrap(True)

                account_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Accounts,
                    "Account & sync",
                    "Review active sessions, passkeys, and cloud backup status.",
                    stack,
                )
                account_card.setObjectName("settingCardAccount")
                account_card.setClickable(True)
                signed_in_label = fluentqt.Label("Signed in", account_card)
                signed_in_label.setFluentTypography(fluentqt.Typography.FontRole.Caption)
                signed_in_label.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                account_card.setOwnedActionWidget(signed_in_label)

                docs_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Link,
                    "Release notes",
                    "Uses a custom actionIconGlyph next to the summary label.",
                    stack,
                )
                docs_card.setObjectName("settingCardDocs")
                docs_card.setClickable(True)
                docs_card.setActionIconGlyph(fluentqt.Typography.Icons.Forward)
                version_label = fluentqt.Label("v1.13", docs_card)
                version_label.setFluentTypography(fluentqt.Typography.FontRole.Caption)
                version_label.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                docs_card.setOwnedActionWidget(version_label)

                disabled_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Shield,
                    "Organization policy",
                    "Disabled clickable cards keep focus and pointer activation off.",
                    stack,
                )
                disabled_card.setClickable(True)
                disabled_card.setEnabled(False)

                account_card.clicked.connect(lambda: status.setText("Activated: Account & sync"))
                docs_card.clicked.connect(lambda: status.setText("Activated: Release notes"))

                layout.addWidget(account_card)
                layout.addWidget(docs_card)
                layout.addWidget(disabled_card)
                layout.addWidget(status)
            '''),
        ),
        "setting-card-responsive": (
            "root",
            _script('''
                root = QWidget()
                root_layout = QVBoxLayout(root)

                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(12)
                width_slider = fluentqt.Slider(Qt.Horizontal, controls)
                width_slider.setObjectName("settingCardWidthSlider")
                width_slider.setAccessibleName("Maximum card width")
                width_slider.setRange(340, 680)
                width_slider.setValue(580)
                width_slider.setMaximumWidth(180)

                mode_box = fluentqt.ComboBox(controls)
                mode_box.setObjectName("settingCardModeCombo")
                mode_box.setAccessibleName("Layout mode")
                mode_box.addItems(["Automatic (< 520px)", "Inline", "Stacked"])

                width_label = fluentqt.Label("", controls)
                width_label.setObjectName("settingCardWidthLabel")
                width_label.setFluentTypography(fluentqt.Typography.FontRole.Caption)
                width_label.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                controls_layout.addWidget(width_slider)
                controls_layout.addWidget(mode_box)
                controls_layout.addWidget(width_label, 1)

                frame_host = QWidget(root)
                frame_layout = QVBoxLayout(frame_host)
                frame_layout.setContentsMargins(0, 0, 0, 0)
                card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Settings,
                    "Telemetry pipeline",
                    "Route diagnostics to a local collector or secure regional relay.",
                    frame_host,
                )
                card.setObjectName("settingCardResponsiveTarget")
                card.setStackThreshold(520)
                card.setLayoutMode(fluentqt.SettingCard.LayoutMode.Automatic)
                collector_box = fluentqt.ComboBox(card)
                collector_box.addItems(["Local collector", "Regional relay"])
                card.setOwnedActionWidget(collector_box)
                frame_layout.addWidget(card)
                frame_host.setMaximumWidth(width_slider.value())

                modes = (
                    fluentqt.SettingCard.LayoutMode.Automatic,
                    fluentqt.SettingCard.LayoutMode.Inline,
                    fluentqt.SettingCard.LayoutMode.Stacked,
                )
                def sync_status(*_args):
                    state = "Stacked" if card.isStacked() else "Inline"
                    width_label.setText(f"≤ {width_slider.value()} px · {state}")
                def on_width(value):
                    frame_host.setMaximumWidth(value)
                    sync_status()
                def on_mode(idx):
                    if 0 <= idx < len(modes):
                        card.setLayoutMode(modes[idx])
                        sync_status()
                width_slider.valueChanged.connect(on_width)
                mode_box.currentIndexChanged.connect(on_mode)
                card.stackedChanged.connect(sync_status)
                sync_status()

                root_layout.addWidget(controls)
                root_layout.addWidget(frame_host)
            '''),
        ),
    },
)


register_source_samples(
    "setting-group",
    ("SettingGroup", "SettingCard", "Expander", "ToggleSwitch", "ComboBox", "Button", "Label"),
    {
        "setting-group-basic": (
            "stack",
            _script('''
                stack = QWidget()
                layout = QVBoxLayout(stack)

                appearance = fluentqt.SettingGroup(
                    "Appearance",
                    "Configure window chrome, surface contrast, and visual density.",
                    stack,
                )
                color_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Brush,
                    "App theme",
                    "Follow system appearance or pin Light/Dark tokens.",
                )
                color_box = fluentqt.ComboBox(color_card)
                color_box.addItems(["Use system setting", "Light", "Dark"])
                color_card.setOwnedActionWidget(color_box)

                compact_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Settings,
                    "Dense layout spacing",
                    "Reduce row padding across high-density workspaces.",
                )
                compact_toggle = fluentqt.ToggleSwitch(compact_card)
                compact_card.setOwnedActionWidget(compact_toggle)

                appearance.addOwnedCard(color_card)
                appearance.addOwnedCard(compact_card)

                updates = fluentqt.SettingGroup(
                    "Network & updates",
                    "Choose how updates sync over metered connections.",
                    stack,
                )
                metered_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Download,
                    "Download over metered connections",
                )
                metered_toggle = fluentqt.ToggleSwitch(metered_card)
                metered_toggle.setIsOn(True)
                metered_card.setOwnedActionWidget(metered_toggle)

                check_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Cloud,
                    "Check for updates",
                    "Last checked today at 09:40",
                )
                check_card.setClickable(True)

                updates.addOwnedCard(metered_card)
                updates.addOwnedCard(check_card)

                layout.addWidget(appearance)
                layout.addWidget(updates)
            '''),
        ),
        "setting-group-expander": (
            "stack",
            _script('''
                stack = QWidget()
                layout = QVBoxLayout(stack)

                toolbar = QWidget(stack)
                toolbar_layout = QHBoxLayout(toolbar)
                toolbar_layout.setContentsMargins(0, 0, 0, 0)
                toolbar_layout.setSpacing(8)
                spacing_box = fluentqt.ComboBox(toolbar)
                spacing_box.setObjectName("settingGroupSpacingCombo")
                spacing_box.setAccessibleName("Card spacing")
                spacing_box.addItems(["Spacing: 4 px (Win11)", "Spacing: 8 px"])
                add_btn = fluentqt.Button("Add extra card", toolbar)
                add_btn.setObjectName("settingGroupAddBtn")
                release_btn = fluentqt.Button("Release last", toolbar)
                release_btn.setObjectName("settingGroupReleaseBtn")
                toolbar_layout.addWidget(spacing_box)
                toolbar_layout.addWidget(add_btn)
                toolbar_layout.addWidget(release_btn)

                group = fluentqt.SettingGroup(
                    "Connectivity",
                    "Combine SettingCard rows and collapsible Expander details in one group.",
                    stack,
                )
                group.setObjectName("settingGroupConnectivity")
                group.setCardSpacing(4)

                sync_card = fluentqt.SettingCard(
                    fluentqt.Typography.Icons.Sync,
                    "Background sync",
                    "Keep offline workspace caches fresh automatically.",
                )
                sync_toggle = fluentqt.ToggleSwitch(sync_card)
                sync_toggle.setIsOn(True)
                sync_card.setOwnedActionWidget(sync_toggle)

                proxy_expander = fluentqt.Expander()
                proxy_expander.setHeaderText("Manual proxy setup")
                body = QWidget()
                body_layout = QVBoxLayout(body)
                body_layout.setContentsMargins(16, 12, 16, 12)
                detail = fluentqt.Label(
                    "Use PAC scripts or specify an HTTP/SOCKS gateway for outbound requests.",
                    body,
                )
                detail.setFluentTypography(fluentqt.Typography.FontRole.Caption)
                detail.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                detail.setWordWrap(True)
                body_layout.addWidget(detail)
                proxy_expander.setOwnedContentWidget(body)

                group.addOwnedCard(sync_card)
                group.addOwnedCard(proxy_expander)

                def update_buttons():
                    release_btn.setEnabled(group.count() > 2)
                update_buttons()

                def on_spacing(idx):
                    group.setCardSpacing(4 if idx == 0 else 8)
                def on_add():
                    number = group.count() - 1
                    extra = fluentqt.SettingCard(
                        fluentqt.Typography.Icons.Info,
                        f"Diagnostic endpoint #{number}",
                        "Managed via WidgetOwnership::Owned.",
                    )
                    extra.setClickable(True)
                    group.addOwnedCard(extra)
                    update_buttons()
                def on_release():
                    if group.count() > 2:
                        group.releaseCard(group.count() - 1)
                    update_buttons()

                spacing_box.currentIndexChanged.connect(on_spacing)
                add_btn.clicked.connect(on_add)
                release_btn.clicked.connect(on_release)

                layout.addWidget(toolbar)
                layout.addWidget(group)
            '''),
        ),
    },
)


def _accordion_source(sample_id: str) -> str:
    multiple = sample_id == "accordion-multiple-expansion"
    mode = "Multiple" if multiple else "Single"
    source_lines = [
        "def make_section(title, detail):",
        "    body = QWidget()",
        "    body_layout = QVBoxLayout(body)",
        "    body_layout.setContentsMargins(16, 12, 16, 14)",
        "    body_layout.setSpacing(4)",
        '    heading = fluentqt.Label("Additional details", body)',
        "    heading.setFluentTypography(fluentqt.FontRole.BodyStrong)",
        "    heading.setTextColorRole(fluentqt.Label.TextColorRole.Primary)",
        "    heading.setWordWrap(True)",
        "    body_layout.addWidget(heading)",
        "    detail_label = fluentqt.Label(detail, body)",
        "    detail_label.setFluentTypography(fluentqt.FontRole.Body)",
        "    detail_label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)",
        "    detail_label.setWordWrap(True)",
        "    body_layout.addWidget(detail_label)",
        "    item = fluentqt.Expander()",
        "    item.setHeaderText(title)",
        "    item.setOwnedContentWidget(body)",
        "    return item",
        "",
        "root = QWidget()",
        "layout = QVBoxLayout(root)",
        "accordion = fluentqt.Accordion(root)",
        "accordion.setExpansionMode(fluentqt.Accordion.ExpansionMode.{0})".format(mode),
        "accordion.setFixedWidth(520)",
    ]
    values = (
        (("Network", "Wi-Fi and Ethernet are connected."), ("Proxy", "Use system proxy settings."))
        if multiple
        else (
            ("Account", "Profile, sign-in, and recovery options."),
            ("Notifications", "Choose which activity can interrupt you."),
            ("Privacy", "Review diagnostics and personalization settings."),
        )
    )
    for index, (title, detail) in enumerate(values):
        source_lines.extend(
            (
                'item_{0} = make_section({1!r}, {2!r})'.format(index, title, detail),
                "accordion.addOwnedItem(item_{0})".format(index),
            )
        )
    source_lines.append("item_0.setExpandedAnimated(True, False)")
    if multiple:
        source_lines.append("item_1.setExpandedAnimated(True, False)")
    source_lines.append("layout.addWidget(accordion)")
    return _source(
        *source_lines,
        imports="from PySide6.QtCore import Qt\nfrom PySide6.QtWidgets import QVBoxLayout, QWidget",
    )


def _card_source(sample_id: str) -> str:
    if sample_id == "card-surface-appearances":
        values = (
            ("Layer", "Default grouped surface", "Layer", True),
            ("LayerAlt", "Alternate layer tone", "LayerAlt", True),
            ("Canvas", "Matches the page canvas", "Canvas", True),
        )
    else:
        values = (
            ("Bordered", "Independent surface", "Layer", True),
            ("Borderless", "Nested composition", "Layer", False),
        )
    source_lines = [
        "root = QWidget()",
        "layout = QHBoxLayout(root)",
    ]
    for index, (title, detail, appearance, border) in enumerate(values):
        source_lines.extend(
            (
                "card_{0} = fluentqt.Card(root)".format(index),
                "card_{0}.setAppearance(fluentqt.Card.Appearance.{1})".format(
                    index, appearance
                ),
                "card_{0}.setBorderVisible({1})".format(index, border),
                "card_{0}.setFixedSize(170, 88)".format(index),
                "card_{0}_layout = QVBoxLayout(card_{0})".format(index),
                "card_{0}_layout.setContentsMargins(16, 12, 16, 12)".format(index),
                "card_{0}_layout.setSpacing(3)".format(index),
                "card_{0}_title = fluentqt.Label({1!r}, card_{0})".format(index, title),
                "card_{0}_title.setFluentTypography(fluentqt.FontRole.BodyStrong)".format(index),
                "card_{0}_title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)".format(index),
                "card_{0}_title.setWordWrap(True)".format(index),
                "card_{0}_layout.addWidget(card_{0}_title)".format(index),
                "card_{0}_detail = fluentqt.Label({1!r}, card_{0})".format(index, detail),
                "card_{0}_detail.setFluentTypography(fluentqt.FontRole.Caption)".format(index),
                "card_{0}_detail.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)".format(index),
                "card_{0}_detail.setWordWrap(True)".format(index),
                "card_{0}_layout.addWidget(card_{0}_detail)".format(index),
                "card_{0}_layout.addStretch(1)".format(index),
                "layout.addWidget(card_{0})".format(index),
            )
        )
    source_lines.append("layout.addStretch()")
    return _source(
        *source_lines,
        imports="from PySide6.QtCore import Qt\nfrom PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget",
    )


register_source_samples(
    "accordion",
    ("Accordion", "Expander"),
    {
        "accordion-single-expansion": ("root", _accordion_source("accordion-single-expansion")),
        "accordion-multiple-expansion": ("root", _accordion_source("accordion-multiple-expansion")),
    },
)


register_source_samples(
    "card",
    ("Card",),
    {
        "card-surface-appearances": ("root", _card_source("card-surface-appearances")),
        "card-border-visibility": ("root", _card_source("card-border-visibility")),
    },
)


register_source_samples(
    "divider",
    ("Divider",),
    {
        "divider-horizontal-insets": ("card", dedent('''\
            import fluentqt
            from PySide6.QtWidgets import QVBoxLayout

            card = fluentqt.Card()
            card.setFixedSize(520, 116)
            layout = QVBoxLayout(card)
            layout.setContentsMargins(16, 14, 16, 14)
            layout.setSpacing(10)
            full_label = fluentqt.Label("Full-width separator", card)
            full_label.setFluentTypography(fluentqt.FontRole.BodyStrong)
            full_label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
            full_label.setWordWrap(True)
            layout.addWidget(full_label)
            full = fluentqt.Divider(card)
            layout.addWidget(full)
            inset_label = fluentqt.Label("Inset separator", card)
            inset_label.setFluentTypography(fluentqt.FontRole.BodyStrong)
            inset_label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
            inset_label.setWordWrap(True)
            layout.addWidget(inset_label)
            inset = fluentqt.Divider(card)
            inset.setLeadingInset(24)
            inset.setTrailingInset(48)
            layout.addWidget(inset)
        ''')),
        "divider-vertical-orientation": ("card", dedent('''\
            import fluentqt
            from PySide6.QtCore import Qt
            from PySide6.QtWidgets import QHBoxLayout

            card = fluentqt.Card()
            card.setFixedSize(420, 76)
            layout = QHBoxLayout(card)
            layout.setContentsMargins(20, 16, 20, 16)
            layout.setSpacing(16)
            details = fluentqt.Label("Details", card)
            details.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
            details.setWordWrap(True)
            layout.addWidget(details)
            first = fluentqt.Divider(Qt.Vertical, card)
            first.setLeadingInset(4)
            first.setTrailingInset(4)
            first.setFixedHeight(44)
            layout.addWidget(first)
            activity = fluentqt.Label("Activity", card)
            activity.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
            activity.setWordWrap(True)
            layout.addWidget(activity)
            second = fluentqt.Divider(Qt.Vertical, card)
            second.setLeadingInset(4)
            second.setTrailingInset(4)
            second.setFixedHeight(44)
            layout.addWidget(second)
            history = fluentqt.Label("History", card)
            history.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
            history.setWordWrap(True)
            layout.addWidget(history)
            layout.addStretch(1)
        ''')),
    },
)


register_source_samples(
    "expander",
    ("Expander",),
    {
        "expander-text-content": ("root", dedent('''\
            import fluentqt
            from PySide6.QtCore import Qt
            from PySide6.QtWidgets import QVBoxLayout, QWidget

            root = QWidget()
            layout = QVBoxLayout(root)
            body = QWidget()
            body_layout = QVBoxLayout(body)
            body_layout.setContentsMargins(16, 12, 16, 14)
            body_layout.setSpacing(4)
            heading = fluentqt.Label("Additional details", body)
            heading.setFluentTypography(fluentqt.FontRole.BodyStrong)
            body_layout.addWidget(heading)
            detail = fluentqt.Label("Server: api.example.com\\nTransport: TLS 1.3", body)
            detail.setWordWrap(True)
            body_layout.addWidget(detail)
            expander = fluentqt.Expander(root)
            expander.setHeaderText("Connection details")
            expander.setFixedWidth(520)
            expander.setOwnedContentWidget(body)
            expander.setExpandedAnimated(True, False)
            layout.addWidget(expander)
        ''')),
        "expander-state-signal": ("root", dedent('''\
            import fluentqt
            from PySide6.QtCore import Qt
            from PySide6.QtWidgets import QVBoxLayout, QWidget

            root = QWidget()
            layout = QVBoxLayout(root)
            body = QWidget()
            body_layout = QVBoxLayout(body)
            body_layout.addWidget(fluentqt.Label("Additional details", body))
            body_layout.addWidget(fluentqt.Label("Diagnostic logging and retry behavior.", body))
            expander = fluentqt.Expander(root)
            expander.setHeaderText("Advanced options")
            expander.setFixedWidth(520)
            expander.setOwnedContentWidget(body)
            status = fluentqt.Label("Collapsed", root)
            status.setFluentTypography(fluentqt.FontRole.Caption)
            expander.expandedChanged.connect(
                lambda expanded: status.setText("Expanded" if expanded else "Collapsed")
            )
            layout.addWidget(expander)
            layout.addWidget(status)
        ''')),
    },
)


register_source_samples(
    "field",
    ("Field",),
    {
        "field-helper-text": ("card", dedent('''\
            import fluentqt
            from PySide6.QtWidgets import QVBoxLayout

            card = fluentqt.Card()
            card.setFixedSize(520, 220)
            layout = QVBoxLayout(card)
            layout.setContentsMargins(16, 14, 16, 14)
            layout.setSpacing(12)
            email_field = fluentqt.Field(card)
            email_field.setLabelText("Email")
            email_field.setHelperText("Used only for account recovery.")
            email_editor = fluentqt.LineEdit()
            email_editor.setPlaceholderText("name@example.com")
            email_field.setOwnedEditor(email_editor)
            layout.addWidget(email_field)
            role_field = fluentqt.Field(card)
            role_field.setLabelText("Role")
            role_editor = fluentqt.ComboBox()
            role_editor.addItems(["Designer", "Developer", "Researcher"])
            role_field.setOwnedEditor(role_editor)
            layout.addWidget(role_field)
        ''')),
        "field-required-error": ("card", dedent('''\
            import fluentqt
            from PySide6.QtWidgets import QVBoxLayout

            card = fluentqt.Card()
            card.setFixedSize(520, 148)
            layout = QVBoxLayout(card)
            layout.setContentsMargins(16, 14, 16, 14)
            layout.setSpacing(0)
            field = fluentqt.Field(card)
            field.setLabelText("Password")
            field.setRequired(True)
            field.setValidationState(
                fluentqt.Field.ValidationState.Error
            )
            field.setValidationMessage(
                "Password must be at least 8 characters."
            )
            editor = fluentqt.LineEdit()
            editor.setText("1234")
            field.setOwnedEditor(editor)
            layout.addWidget(field)
        ''')),
        "field-warning-success": ("card", dedent('''\
            import fluentqt
            from PySide6.QtWidgets import QVBoxLayout

            card = fluentqt.Card()
            card.setFixedSize(520, 220)
            layout = QVBoxLayout(card)
            layout.setContentsMargins(16, 14, 16, 14)
            layout.setSpacing(16)
            warning = fluentqt.Field(card)
            warning.setLabelText("Username")
            warning.setValidationState(
                fluentqt.Field.ValidationState.Warning
            )
            warning.setValidationMessage("This name is already taken.")
            warning_editor = fluentqt.LineEdit()
            warning_editor.setText("alex")
            warning.setOwnedEditor(warning_editor)
            layout.addWidget(warning)
            success = fluentqt.Field(card)
            success.setLabelText("Display name")
            success.setValidationState(
                fluentqt.Field.ValidationState.Success
            )
            success.setValidationMessage("Looks good")
            success_editor = fluentqt.LineEdit()
            success_editor.setText("Alex Chen")
            success.setOwnedEditor(success_editor)
            layout.addWidget(success)
        ''')),
    },
)
