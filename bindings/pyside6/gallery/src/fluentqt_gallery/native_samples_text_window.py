"""Standalone Gallery ports for native text fields and windowing."""

from __future__ import annotations

from textwrap import dedent

from .native_samples import register_source_samples
from .native_sample_layouts import input_columns_script


def diff_review_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "diff_review.py")


def caret_completion_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "caret_completion.py", root_name="root")


def async_search_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "async_project_search.py", root_name="root")


def member_selection_source_files(result):
    from .native_source_files import complete_sample_source_files
    return complete_sample_source_files(result, "project_members.py", root_name="root")


def _script(body: str, imports: str = "") -> str:
    prefix = "import fluentqt\n"
    if imports:
        prefix += imports.strip() + "\n"
    return prefix + "\n" + dedent(body).strip() + "\n"


_WIDGETS = "from PySide6.QtWidgets import QHBoxLayout, QVBoxLayout, QWidget"


register_source_samples(
    "tag-input",
    ("TagInput",),
    {
        "tag-input-basic": (
            "input",
            _script(
                """
                input = fluentqt.TagInput()
                input.setAccessibleName("Technologies")
                input.setObjectName("basicTagInput")
                input.setPlaceholderText("Choose a technology")
                input.setSuggestions(["Qt", "C++", "Python"])
                input.addItem("Qt", "Qt")
                input.setMaximumWidth(360)
                """
            ),
        ),
        "tag-input-project-members": (
            "root",
            _script(
                """
                root = QWidget(globals().get("gallery_parent"))
                root.setObjectName("tagMembersSample")
                layout = QVBoxLayout(root)
                layout.setContentsMargins(16, 16, 16, 16)
                layout.setSpacing(12)
                title = fluentqt.Label("Project members", root)
                title.setFluentTypography(fluentqt.FontRole.BodyStrong)
                layout.addWidget(title)
                box = fluentqt.TagInput(root)
                box.setObjectName("projectMemberInput")
                box.setAccessibleName("Project members")
                box.setPlaceholderText("Search members")
                box.setMinimumWidth(180)
                box.setMaximumWidth(360)
                box.setSuggestionItemHeight(36)
                box.setAsyncSuggestionsEnabled(True)
                box.setLoadingText("Searching members…")
                box.setEmptyText("No members found")
                box.setEmptyDescription("Try a name or email address.")
                model = QStandardItemModel(root)
                box.setSuggestionModel(model)
                layout.addWidget(box)
                help_text = fluentqt.Label(
                    "Search Chen Chen or an email. Paste several emails separated by commas or semicolons.", root
                )
                help_text.setWordWrap(True)
                help_text.setFluentTypography(fluentqt.FontRole.Caption)
                help_text.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                layout.addWidget(help_text)
                status = fluentqt.Label(root)
                status.setObjectName("tagSelectionStatus")
                status.setWordWrap(True)
                status.setFluentTypography(fluentqt.FontRole.Caption)
                layout.addWidget(status)
                fail_next = fluentqt.CheckBox("Fail next search", root)
                fail_next.setObjectName("tagFailNext")
                fail_next.setSizePolicy(QSizePolicy.Maximum, QSizePolicy.Fixed)
                layout.addWidget(fail_next)
                readonly = fluentqt.CheckBox("Read only", root)
                readonly.setObjectName("tagReadOnly")
                readonly.setSizePolicy(QSizePolicy.Maximum, QSizePolicy.Fixed)
                layout.addWidget(readonly)
                reset = fluentqt.Button("Reset members", root)
                reset.setObjectName("tagResetMembers")
                layout.addWidget(reset, 0, Qt.AlignLeft)
                readonly.toggled.connect(box.setReadOnly)
                members = [
                    ("chen-design", "Chen Chen", "Design team", "chen.design@example.com"),
                    ("chen-dev", "Chen Chen", "Engineering team", "chen.dev@example.com"),
                    ("lin", "Lin Xiao", "Product team", "lin@example.com"),
                    ("alex", "Alex Chen", "Platform team", "alex@example.com"),
                    ("wang", "Ming Wang", "Engineering team", "wang@example.com"),
                    ("li", "An Li", "Design team", "li@example.com"),
                    ("maria", "María García", "Product team", "maria@example.com"),
                ]

                def selection_label(member):
                    same_name = sum(other[1] == member[1] for other in members)
                    return member[1] + " · " + member[2] if same_name > 1 else member[1]

                def update_selection():
                    status.setText(f"{box.selectedCount()} selected: {', '.join(box.selectedTexts())}")
                    for i in range(model.rowCount()):
                        row = model.item(i)
                        selected = box.containsKey(row.data(Qt.UserRole)["key"])
                        row.setEnabled(not selected)
                        row.setSelectable(not selected)
                        row.setText(row.data(Qt.UserRole + 1) + (" · Added" if selected else ""))

                def reset_members():
                    box.cancelSuggestions()
                    box.clear()
                    box.setSelectedItems([
                        {"key": member[0], "text": selection_label(member)}
                        for member in members if member[0] in ("chen-design", "lin")
                    ])
                    update_selection()

                def resolve_tokens(tokens):
                    unresolved = []
                    selected = box.selectedItems()
                    for token in tokens:
                        matches = [member for member in members
                                   if token == member[0] or token.casefold() == member[3].casefold()
                                   or token == member[1]]
                        if len(matches) == 1:
                            selected.append({"key": matches[0][0], "text": selection_label(matches[0])})
                        else:
                            unresolved.append(token)
                    box.setSelectedItems(selected)
                    box.setText("; ".join(unresolved))
                    update_selection()
                    if unresolved:
                        status.setText(f"No unique match: {', '.join(unresolved)}. Choose a result or use an email.")

                def search(query, token, append):
                    fail = fail_next.isChecked()
                    fail_next.setChecked(False)
                    timer = QTimer(root)
                    timer.setSingleShot(True)

                    def finish():
                        timer.deleteLater()
                        if not box.isSuggestionRequestCurrent(token):
                            return
                        if fail:
                            box.failSuggestionRequest(token, "Couldn’t load members", "Your selection is kept.")
                            return
                        model.clear()
                        for key, name, team, email in members:
                            if query.casefold() not in (name + team + email).casefold():
                                continue
                            row = QStandardItem(name + " · " + team)
                            row.setData({"key": key, "text": selection_label((key, name, team, email))}, Qt.UserRole)
                            row.setData(name + " · " + team, Qt.UserRole + 1)
                            model.appendRow(row)
                        update_selection()
                        box.completeSuggestionRequest(token)

                    timer.timeout.connect(finish)
                    timer.start(650 if len(query) < 2 else 250)

                reset.clicked.connect(reset_members)
                box.selectionChanged.connect(update_selection)
                box.tokensSubmitted.connect(resolve_tokens)
                box.suggestionsRequested.connect(search)
                reset_members()
                """,
                "from PySide6.QtCore import Qt, QTimer\n"
                "from PySide6.QtGui import QStandardItem, QStandardItemModel\n"
                "from PySide6.QtWidgets import QSizePolicy, QVBoxLayout, QWidget",
            ),
        ),
    },
)

_TEXT_IMPORTS = (
    "from PySide6.QtCore import QRectF, Qt\n"
    "from PySide6.QtGui import QPainter, QPen\n"
    "from PySide6.QtWidgets import (QHBoxLayout, QSizePolicy, QVBoxLayout, QWidget)\n"
    "from fluentqt_gallery.foundation_pages import _theme_tokens\n"
    "from fluentqt_gallery.window import gallery_window_editing_command_router"
)

_TEXT_HELPER = dedent(
    """
    class TextFieldSampleSurface(QWidget):
        def __init__(self, parent=None, spacing=12):
            super().__init__(parent)
            self.setSizePolicy(
                QSizePolicy.Policy.MinimumExpanding,
                QSizePolicy.Policy.Fixed,
            )
            layout = QVBoxLayout(self)
            layout.setContentsMargins(16, 14, 16, 16)
            layout.setSpacing(spacing)
            layout.setAlignment(
                Qt.AlignmentFlag.AlignTop | Qt.AlignmentFlag.AlignLeft
            )

        def paintEvent(self, event):
            del event
            colors = _theme_tokens(self)
            painter = QPainter(self)
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setPen(QPen(colors["strokeCard"], 1.0))
            painter.setBrush(colors["bgCanvas"])
            painter.drawRoundedRect(
                QRectF(self.rect()).adjusted(0.0, 0.0, -1.0, -1.0),
                8.0,
                8.0,
            )


    class ElideValueCell(QWidget):
        def __init__(self, text, mode, label_width, parent=None):
            super().__init__(parent)
            self.setFixedSize(label_width + 22, 34)
            self.setSizePolicy(
                QSizePolicy.Policy.Fixed,
                QSizePolicy.Policy.Fixed,
            )
            layout = QHBoxLayout(self)
            layout.setContentsMargins(10, 0, 10, 0)
            layout.setSpacing(0)
            label = fluentqt.Label(text, self)
            label.setFluentTypography(fluentqt.FontRole.Body)
            label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
            label.setTextElideMode(mode)
            label.setAlignment(
                Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
            )
            label.setFixedWidth(label_width)
            layout.addWidget(label, 0, Qt.AlignmentFlag.AlignVCenter)

        def paintEvent(self, event):
            del event
            colors = _theme_tokens(self)
            painter = QPainter(self)
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setPen(QPen(colors["strokeDefault"], 1.0))
            painter.setBrush(colors["controlDefault"])
            painter.drawRoundedRect(
                QRectF(self.rect()).adjusted(0.5, 0.5, -0.5, -0.5),
                4.0,
                4.0,
            )


    def make_text_surface(spacing=12):
        surface = TextFieldSampleSurface(
            globals().get("gallery_parent"), spacing
        )
        return surface, surface.layout()


    def make_status_label(parent, text):
        label = fluentqt.Label(text, parent)
        label.setFluentTypography(fluentqt.FontRole.Body)
        label.setWordWrap(True)
        label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
        return label


    def horizontal_group(parent, spacing=12):
        group = QWidget(parent)
        layout = QHBoxLayout(group)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(spacing)
        layout.setAlignment(
            Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
        )
        return group, layout


    def add_labeled_widget(parent, layout, label_text, widget):
        row, row_layout = horizontal_group(parent, 12)
        label = make_status_label(row, label_text)
        label.setMinimumWidth(
            label.fontMetrics().horizontalAdvance("Header placeholder")
        )
        widget.setParent(row)
        row_layout.addWidget(label, 0, Qt.AlignmentFlag.AlignVCenter)
        row_layout.addWidget(widget, 0, Qt.AlignmentFlag.AlignVCenter)
        row_layout.addStretch(1)
        layout.addWidget(row)


    def add_elide_row(parent, layout, caption, text, mode, width):
        row, row_layout = horizontal_group(parent, 12)
        label = make_status_label(row, caption)
        label.setFluentTypography(fluentqt.FontRole.Caption)
        label.setMinimumWidth(
            label.fontMetrics().horizontalAdvance("ElideMiddle") + 6
        )
        value = ElideValueCell(text, mode, width, row)
        row_layout.addWidget(label, 0, Qt.AlignmentFlag.AlignVCenter)
        row_layout.addWidget(value, 0, Qt.AlignmentFlag.AlignVCenter)
        row_layout.addStretch(1)
        layout.addWidget(row)
    """
).strip()


def _text_script(body: str, imports: str = "") -> str:
    combined_imports = _TEXT_IMPORTS
    if imports:
        combined_imports += "\n" + imports.strip()
    return _script(_TEXT_HELPER + "\n\n" + dedent(body).strip(), combined_imports)


_TITLE_BAR_IMPORTS = (
    "from PySide6.QtCore import QCoreApplication, QEvent, QPoint, QSize, QTimer, Qt\n"
    "from PySide6.QtGui import QFont, QPainter, QPen\n"
    "from PySide6.QtWidgets import (QHBoxLayout, QSizePolicy, QVBoxLayout, QWidget)\n"
    "from fluentqt_gallery.foundation_pages import _theme_tokens"
)

_TITLE_BAR_HELPER = dedent(
    """
    class SampleStatusPill(QWidget):
        def __init__(self, text, parent=None):
            super().__init__(parent)
            self.setAutoFillBackground(False)
            self.setSizePolicy(
                QSizePolicy.Policy.Fixed,
                QSizePolicy.Policy.Fixed,
            )
            self.setFixedHeight(28)
            layout = QHBoxLayout(self)
            layout.setContentsMargins(10, 3, 10, 3)
            layout.setSpacing(0)
            self.label = fluentqt.Label(text, self)
            self.label.setFluentTypography(fluentqt.FontRole.Caption)
            self.label.setTextColorRole(
                fluentqt.Label.TextColorRole.Secondary
            )
            self.label.setAlignment(Qt.AlignmentFlag.AlignCenter)
            self.label.setWordWrap(False)
            layout.addWidget(
                self.label, 0, Qt.AlignmentFlag.AlignCenter
            )

        def setText(self, text):
            self.label.setText(text)

        def paintEvent(self, event):
            del event
            colors = _theme_tokens(self)
            painter = QPainter(self)
            painter.setRenderHint(QPainter.RenderHint.Antialiasing)
            painter.setPen(QPen(colors["strokeCard"], 1.0))
            painter.setBrush(colors["controlSecondary"])
            painter.drawRoundedRect(
                self.rect().adjusted(0, 0, -1, -1), 4.0, 4.0
            )


    def make_windows_caption_button(parent, glyph, tooltip, critical=False):
        button = fluentqt.Button(parent)
        fluentqt.ToolTip.attach(button, tooltip)
        button.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
        button.setFluentLayout(fluentqt.Button.ButtonLayout.IconOnly)
        button.setFluentSize(fluentqt.Button.ButtonSize.Small)
        button.setIconGlyph(glyph)
        button.setFocusPolicy(Qt.FocusPolicy.NoFocus)
        button.setCriticalOnHover(critical)
        return button


    class TitleBarPreview(QWidget):
        CAPTION_BUTTON_WIDTH = 46
        CAPTION_RESERVED_WIDTH = 138

        def __init__(self, width, parent=None):
            super().__init__(parent)
            self.title_bar = fluentqt.TitleBar(self)
            self.setFixedSize(
                width, fluentqt.TitleBar.defaultTitleBarHeight()
            )
            self.caption_buttons = QWidget(self.title_bar)
            caption_layout = QHBoxLayout(self.caption_buttons)
            caption_layout.setContentsMargins(0, 0, 0, 0)
            caption_layout.setSpacing(0)
            caption_layout.addWidget(
                make_windows_caption_button(
                    self.caption_buttons, "\ue921", "Minimize"
                )
            )
            caption_layout.addWidget(
                make_windows_caption_button(
                    self.caption_buttons, "\ue922", "Maximize"
                )
            )
            caption_layout.addWidget(
                make_windows_caption_button(
                    self.caption_buttons, "\ue8bb", "Close", True
                )
            )
            self.title_bar.setSystemReservedLeadingWidth(0)
            self.title_bar.setSystemReservedTrailingWidth(
                self.CAPTION_RESERVED_WIDTH
            )
            self.title_bar.titleBarHeightChanged.connect(
                self._title_bar_height_changed
            )
            self.update_chrome_geometry()
            QCoreApplication.sendEvent(
                self.title_bar,
                QEvent(QEvent.Type.WindowActivate),
            )

        def _title_bar_height_changed(self, height):
            self.setFixedHeight(height)
            self.update_chrome_geometry()

        def update_chrome_geometry(self):
            self.title_bar.setGeometry(self.rect())
            self.caption_buttons.setGeometry(
                self.width() - self.CAPTION_RESERVED_WIDTH,
                0,
                self.CAPTION_RESERVED_WIDTH,
                self.height(),
            )
            for button in self.caption_buttons.findChildren(fluentqt.Button):
                button.setFixedSize(
                    self.CAPTION_BUTTON_WIDTH, self.height()
                )
            self.caption_buttons.raise_()

        def resizeEvent(self, event):
            super().resizeEvent(event)
            self.update_chrome_geometry()


    def make_title_bar_content(parent, title_text, include_search):
        content = QWidget(parent)
        layout = QHBoxLayout(content)
        layout.setContentsMargins(8, 0, 8, 0)
        layout.setSpacing(8)
        layout.setAlignment(Qt.AlignmentFlag.AlignVCenter)
        title = fluentqt.Label(title_text, content)
        title.setFluentTypography(fluentqt.FontRole.Caption)
        title.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
        title.setWordWrap(True)
        title.setMinimumWidth(96)
        title_font = QFont(title.font())
        title_font.setWeight(QFont.Weight.DemiBold)
        title.setFont(title_font)
        layout.addWidget(title, 0, Qt.AlignmentFlag.AlignVCenter)
        if include_search:
            search = fluentqt.AutoSuggestBox(content)
            search.setPlaceholderText("Search")
            search.setSuggestions(
                ["TitleBar", "Window", "Drag regions"]
            )
            search.setQueryIconVisible(False)
            search.setFontRole(fluentqt.FontRole.Caption)
            search.setSuggestionFontRole(fluentqt.FontRole.Caption)
            search.setInputHeight(28)
            search.setQueryButtonSize(16)
            search.setClearButtonSize(16)
            search.setSuggestionItemHeight(24)
            search.setFixedSize(160, 28)
            layout.addWidget(search, 0, Qt.AlignmentFlag.AlignVCenter)
        else:
            layout.addStretch(1)
        share = fluentqt.Button("Share", content)
        share.setFluentSize(fluentqt.Button.ButtonSize.Small)
        share.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
        share.setMinimumWidth(64)
        layout.addWidget(share, 0, Qt.AlignmentFlag.AlignVCenter)
        return content


    def make_sample_label(parent, text, role=fluentqt.FontRole.Body):
        label = fluentqt.Label(text, parent)
        label.setFluentTypography(role)
        label.setWordWrap(True)
        label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
        return label


    def make_command_button(parent, text, glyph):
        button = make_sample_button(
            parent, text, fluentqt.Button.ButtonStyle.Accent
        )
        button.setFluentLayout(fluentqt.Button.ButtonLayout.IconBefore)
        button.setIconGlyph(glyph)
        return button


    def make_sample_button(
        parent,
        text,
        style=fluentqt.Button.ButtonStyle.Standard,
    ):
        button = fluentqt.Button(text, parent)
        button.setFluentSize(fluentqt.Button.ButtonSize.Small)
        button.setFluentStyle(style)
        button.setMinimumWidth(84)
        return button


    def make_window_content(heading, body):
        content = QWidget()
        layout = QVBoxLayout(content)
        layout.setContentsMargins(24, 24, 24, 24)
        layout.setSpacing(12)
        layout.addWidget(
            make_sample_label(
                content, heading, fluentqt.FontRole.Subtitle
            )
        )
        layout.addWidget(make_sample_label(content, body))
        layout.addStretch(1)
        return content
    """
)


register_source_samples(
    "auto-suggest-box",
    ("AutoSuggestBox",),
    {
        "auto-suggest-box-async": (
            "root",
            _script(input_columns_script("""
                from PySide6.QtCore import QTimer
                from PySide6.QtGui import QStandardItem, QStandardItemModel
                root = QWidget(globals().get("gallery_parent"))
                root.setObjectName("asyncSearchSample")
                root.setProperty("staleResponsesIgnored", 0)
                layout = QVBoxLayout(root)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(fluentqt.Spacing.Standard)
                columns = InputSampleColumns(root)
                layout.addWidget(columns)
                fail_next = fluentqt.CheckBox("Fail next search", root)
                fail_next.setObjectName("asyncFailNext")
                fail_next.setSizePolicy(QSizePolicy.Maximum, QSizePolicy.Fixed)
                layout.addWidget(fail_next)
                projects = [
                    "Aurora Workspace", "Aurora Mobile", "Aurora API",
                    "Aurora Docs", "Aurora Design", "Aurora Analytics",
                    "Aurora Release", "Aurora Support", "Canvas",
                    "Canvas Studio", "Delta", "Harbor",
                ]

                def create_search(column, slow):
                    title = fluentqt.Label(
                        "While searching" if slow else "Suggestions", column
                    )
                    title.setMinimumHeight(20)
                    box = fluentqt.AutoSuggestBox(column)
                    box.setObjectName(
                        "asyncProjectSearchSlow" if slow else "asyncProjectSearch"
                    )
                    box.setAccessibleName(
                        "Search projects slowly" if slow else "Search projects"
                    )
                    box.setPlaceholderText("Search projects")
                    box.setQueryButtonPlacement(
                        fluentqt.AutoSuggestBox.QueryButtonPlacement.Leading
                    )
                    box.setSuggestionItemHeight(fluentqt.Spacing.ControlHeight.Standard)
                    box.setMaximumWidth(370)
                    box.setMinimumWidth(180)
                    box.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
                    box.setLoadingText("Searching projects…")
                    box.setEmptyText("No projects found")
                    box.setEmptyDescription("Try a different name.")
                    title.setBuddy(box)
                    model = QStandardItemModel(root)
                    box.setSuggestionModel(model)
                    box.setAsyncSuggestionsEnabled(True)
                    count = fluentqt.Label()
                    count.setObjectName(
                        "asyncSearchSlowTrailingStatus" if slow
                        else "asyncSearchTrailingStatus"
                    )
                    count.setFluentTypography(fluentqt.FontRole.Caption)
                    count.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                    count.setAttribute(Qt.WA_TransparentForMouseEvents)
                    count.setFocusPolicy(Qt.NoFocus)
                    box.setTrailingWidget(count, fluentqt.WidgetOwnership.Owned)

                    def update_trailing(*_args):
                        state = box.loadState()
                        State = fluentqt.AutoSuggestBox.LoadState
                        count.setText(
                            f"{box.suggestionCount()} shown" if state == State.Ready
                            else "Failed" if state == State.Failed else ""
                        )
                        count.setTextColorRole(
                            fluentqt.Label.TextColorRole.Critical if state == State.Failed
                            else fluentqt.Label.TextColorRole.Secondary
                        )
                        count.setVisible(bool(count.text()))

                    box.loadStateChanged.connect(update_trailing)
                    box.suggestionCountChanged.connect(update_trailing)
                    update_trailing()
                    status = fluentqt.Label(
                        "Keep typing while we search your projects." if slow
                        else "Try Aurora for paged results, or zzz for no results.", column
                    )
                    status.setObjectName(
                        "asyncSearchSlowResult" if slow else "asyncSearchResult"
                    )
                    status.setWordWrap(True)
                    status.setFluentTypography(fluentqt.FontRole.Caption)
                    status.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                    for widget in (title, box, status):
                        column.layout().addWidget(widget)

                    def search(query, token, append):
                        fail = fail_next.isChecked()
                        fail_next.setChecked(False)
                        timer = QTimer(root)
                        timer.setSingleShot(True)

                        def finish():
                            timer.deleteLater()
                            if not box.isSuggestionRequestCurrent(token):
                                root.setProperty(
                                    "staleResponsesIgnored",
                                    root.property("staleResponsesIgnored") + 1,
                                )
                                return
                            if fail:
                                box.failSuggestionRequest(
                                    token, "Couldn’t load projects", "Try again in a moment."
                                )
                                return
                            matches = [
                                name for name in projects
                                if query.strip().casefold() in name.casefold()
                            ]
                            if not append:
                                model.removeRows(0, model.rowCount())
                            end = min(model.rowCount() + 4, len(matches))
                            for name in matches[model.rowCount():end]:
                                item = QStandardItem(name)
                                item.setData(f"project-{projects.index(name) + 1}", Qt.UserRole)
                                model.appendRow(item)
                            box.completeSuggestionRequest(token, end < len(matches))

                        timer.timeout.connect(finish)
                        timer.start(1500 if slow else 850 if len(query) < 3 else 350)

                    box.suggestionsRequested.connect(search)
                    box.querySubmitted.connect(
                        lambda query, chosen: status.setText(
                            f"Selected: {query}" if chosen else f"Search: {query}"
                        )
                    )
                    return box

                create_search(columns.add_column(), False)
                create_search(columns.add_column(), True)
                """)),
        ),
        "auto-suggest-box-suggestions": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                box = fluentqt.AutoSuggestBox(root)
                box.setHeader("Fruit")
                box.setPlaceholderText("Type a fruit name")
                box.setSuggestions(
                    [
                        "Apple",
                        "Apricot",
                        "Banana",
                        "Blueberry",
                        "Cherry",
                        "Grape",
                        "Orange",
                        "Strawberry",
                    ]
                )
                box.setFixedWidth(320)
                status = make_status_label(
                    root, "Text: , reason: ProgrammaticChange"
                )
                status.setMinimumWidth(
                    status.fontMetrics().horizontalAdvance(
                        "Submitted: Strawberry (Strawberry)"
                    )
                )

                def reason_name(reason):
                    name = reason.name
                    return name.decode("ascii") if isinstance(name, bytes) else str(name)

                box.textChangedWithReason.connect(
                    lambda text, reason: status.setText(
                        f"Text: {text}, reason: {reason_name(reason)}"
                    )
                )
                box.suggestionChosen.connect(
                    lambda item: status.setText(f"Chosen: {item}")
                )
                box.querySubmitted.connect(
                    lambda query, chosen: status.setText(f"Submitted: {query} ({chosen})")
                )
                layout.addWidget(box)
                layout.addWidget(status)
                """
            ),
        ),
        "auto-suggest-box-query-placement": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                box = fluentqt.AutoSuggestBox(root)
                box.setPlaceholderText("Filter commands")
                box.setSuggestions([
                    "Open", "Open recent", "Save", "Save as", "Settings", "Sync"
                ])
                box.setQueryButtonPlacement(
                    fluentqt.AutoSuggestBox.QueryButtonPlacement.Left
                )
                box.setQueryIconGlyph("ic_fluent_filter_20_regular")
                box.setInputHeight(28)
                box.setQueryButtonSize(20)
                box.setClearButtonSize(18)
                box.setSuggestionFontRole(fluentqt.FontRole.Caption)
                box.setSuggestionItemHeight(28)
                box.setFixedWidth(320)
                status = make_status_label(root, "Filter:")
                box.querySubmitted.connect(
                    lambda query, _chosen: status.setText(f"Filter: {query}")
                )
                layout.addWidget(box)
                layout.addWidget(status)
                """
            ),
        ),
    },
)


register_source_samples(
    "label",
    ("Label",),
    {
        "label-typography": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface(8)
                roles = (
                    (fluentqt.FontRole.Caption, "Caption"),
                    (fluentqt.FontRole.Body, "Body"),
                    (fluentqt.FontRole.BodyStrong, "Body strong"),
                    (fluentqt.FontRole.Subtitle, "Subtitle"),
                    (fluentqt.FontRole.Title, "Title"),
                )
                for role, text in roles:
                    label = fluentqt.Label(text, root)
                    label.setFluentTypography(role)
                    label.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
                    layout.addWidget(label)
                """
            ),
        ),
        "label-elide": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface(10)
                add_elide_row(
                    root,
                    layout,
                    "ElideRight",
                    "Quarterly release summary for the planning review",
                    Qt.TextElideMode.ElideRight,
                    190,
                )
                add_elide_row(
                    root,
                    layout,
                    "ElideMiddle",
                    "src/components/textfields/examples/LabelSample.cpp",
                    Qt.TextElideMode.ElideMiddle,
                    260,
                )
                add_elide_row(
                    root,
                    layout,
                    "ElideLeft",
                    "fluent-qt-release-textfields-label-preview-bundle",
                    Qt.TextElideMode.ElideLeft,
                    240,
                )
                """
            ),
        ),
    },
)


register_source_samples(
    "line-edit",
    ("LineEdit",),
    {
        "line-edit-trailing-content": (
            "root",
            _script(input_columns_script("""
                from PySide6.QtGui import QFont
                root = InputSampleColumns(globals().get("gallery_parent"))
                width_column = root.add_column()
                name_column = root.add_column()
                width = fluentqt.LineEdit(width_column)
                width.setObjectName("galleryTrailingWidth")
                width.setAccessibleName("Canvas width")
                width.setText("1280")
                width.setTrailingText("px")
                width.setClearButtonAccessibleName("Clear canvas width")
                width.setClearButtonFocusPolicy(Qt.StrongFocus)
                name = fluentqt.LineEdit(name_column)
                name.setObjectName("galleryTrailingName")
                name.setAccessibleName("Export name")
                name.setText("gallery-preview-v2")
                name.setClearButtonEnabled(False)
                reset = fluentqt.Button("Reset")
                reset.setObjectName("galleryTrailingReset")
                reset.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
                reset.setFluentSize(fluentqt.Button.ButtonSize.Small)
                reset.setFontRole(fluentqt.FontRole.Caption)
                action_font = reset.font()
                action_font.setStyleName("")
                action_font.setWeight(QFont.DemiBold)
                reset.setFont(action_font)
                reset.setTextColorRole(fluentqt.Button.TextColorRole.Accent)
                reset.setFixedSize(fluentqt.Spacing.XXLarge,
                                   fluentqt.Spacing.ControlHeight.Small)
                reset.setFocusVisual(True)
                reset.setAccessibleName("Reset export name")
                name.setTrailingWidget(reset, fluentqt.WidgetOwnership.Owned)
                reset.clicked.connect(lambda: name.setText("gallery-preview"))
                for field in (width, name):
                    field.setMaximumWidth(370)
                    field.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
                    column = field.parentWidget()
                    label = fluentqt.Label(field.accessibleName(), column)
                    label.setMinimumHeight(20)
                    label.setBuddy(field)
                    column.layout().addWidget(label)
                    column.layout().addWidget(field)
                """)),
        ),
        "line-edit-clear": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                line_edit = fluentqt.LineEdit(root)
                line_edit.setPlaceholderText("Enter your name")
                line_edit.setClearButtonEnabled(True)
                line_edit.setFixedWidth(300)
                status = make_status_label(root, "Text length: 0")
                line_edit.textChanged.connect(
                    lambda text: status.setText(f"Text length: {len(text)}")
                )
                layout.addWidget(line_edit)
                layout.addWidget(status)
                """
            ),
        ),
        "line-edit-editing-commands": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                router = gallery_window_editing_command_router(root)
                menu_bar = fluentqt.FluentMenuBar(root)
                menu_bar.setBackgroundVisible(False)
                menu_bar.setFixedWidth(360)
                edit_menu = fluentqt.FluentMenu("Edit", menu_bar)
                Command = fluentqt.EditingCommandRouter.Command
                for command in (Command.Undo, Command.Redo):
                    edit_menu.addAction(router.action(command))
                edit_menu.addSeparator()
                for command in (Command.Cut, Command.Copy, Command.Paste, Command.Delete):
                    edit_menu.addAction(router.action(command))
                edit_menu.addSeparator()
                edit_menu.addAction(router.action(Command.SelectAll))
                menu_bar.addMenu(edit_menu)
                line_edit = fluentqt.LineEdit(root)
                line_edit.setAccessibleName("Single line")
                line_edit.setText("Edit this line")
                line_edit.setFixedWidth(360)
                line_label = fluentqt.Label("LineEdit — single line", root)
                line_label.setBuddy(line_edit)
                text_edit = fluentqt.TextEdit(root)
                text_edit.setAccessibleName("Multiple lines")
                text_edit.setPlainText("The same actions follow this editor.")
                text_edit.setFixedWidth(360)
                text_label = fluentqt.Label("TextEdit — multiple lines", root)
                text_label.setBuddy(text_edit)
                status = make_status_label(root, "No editing target")
                router.activeTargetChanged.connect(
                    lambda active: status.setText(
                        "Editing target active" if active else "No editing target"
                    )
                )
                for widget in (menu_bar, line_label, line_edit, text_label, text_edit, status):
                    layout.addWidget(widget)
                """,
            ),
        ),
        "line-edit-validator": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                line_edit = fluentqt.LineEdit(root)
                line_edit.setPlaceholderText("0-100")
                line_edit.setValidator(QIntValidator(0, 100, line_edit))
                line_edit.setText("42")
                line_edit.setFixedWidth(220)
                status = make_status_label(root, "Acceptable input")
                line_edit.textChanged.connect(
                    lambda _text: status.setText(
                        "Acceptable input" if line_edit.hasAcceptableInput() else "Out of range"
                    )
                )
                layout.addWidget(line_edit)
                layout.addWidget(status)
                """,
                "from PySide6.QtGui import QIntValidator",
            ),
        ),
        "line-edit-frame-metrics": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface(10)
                emphasized = fluentqt.LineEdit(root)
                emphasized.setText("Border thickness demo")
                emphasized.setContentMargins(QMargins(10, 4, 10, 4))
                emphasized.setFocusedBorderWidth(3)
                emphasized.setUnfocusedBorderWidth(2)
                emphasized.setFixedWidth(300)
                inline = fluentqt.LineEdit(root)
                inline.setText("Frameless inline field")
                inline.setFrameVisible(False)
                inline.setClearButtonOffset(QPoint(12, 0))
                inline.setFixedWidth(300)
                add_labeled_widget(root, layout, "Emphasized", emphasized)
                add_labeled_widget(root, layout, "Frameless", inline)
                """,
                "from PySide6.QtCore import QMargins, QPoint",
            ),
        ),
    },
)


register_source_samples(
    "number-box",
    ("NumberBox",),
    {
        "number-box-scrubbing": (
            "number",
            "import fluentqt\n\n"
            "number = fluentqt.NumberBox()\n"
            "number.setObjectName(\"scrubNumber\")\n"
            "number.setAccessibleName(\"Rotation angle\")\n"
            "number.setHeader(\"Rotation angle\")\n"
            "number.setRange(-180, 180)\n"
            "number.setValue(30)\n"
            "number.setScrubbingEnabled(True)\n"
            "number.setScrubSensitivity(0.5)\n"
            "number.setDisplayPrecision(1)\n"
            "number.setFixedWidth(260)\n",
        ),
        "number-box-expression": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                number_box = fluentqt.NumberBox(root)
                number_box.setHeader("Equation")
                number_box.setPlaceholderText("1 + 2^2")
                number_box.setAcceptsExpression(True)
                number_box.setFixedWidth(260)
                status = make_status_label(root, "Value: NaN")

                def update(value):
                    status.setText(
                        "Value: NaN" if math.isnan(value) else f"Value: {value:.2f}"
                    )

                number_box.valueChanged.connect(update)
                layout.addWidget(number_box)
                layout.addWidget(status)
                """,
                "import math",
            ),
        ),
        "number-box-spin-placement": (
            "root",
            _script(
                """
                root = QWidget(globals().get("gallery_parent"))
                form = QFormLayout(root)
                form.setContentsMargins(0, 0, 0, 0)
                form.setRowWrapPolicy(QFormLayout.RowWrapPolicy.WrapLongRows)
                form.setFormAlignment(Qt.AlignLeading | Qt.AlignTop)
                form.setSpacing(12)
                placement = fluentqt.NumberBox.SpinButtonPlacementMode

                def field(label, mode, minimum, maximum):
                    box = fluentqt.NumberBox(root)
                    box.setHeader(label)
                    box.setRange(minimum, maximum)
                    box.setSpinButtonPlacementMode(mode)
                    box.setFixedWidth(168)
                    return box

                quantity = field("Purchase quantity", placement.Split, 1, 99)
                quantity.setEmptyAllowed(False)
                quantity.setValue(3)

                precision = field("Decimal places", placement.Compact, 0, 6)
                precision.setEmptyAllowed(False)
                precision.setValue(2)
                form.addRow(quantity, precision)

                discount = field("Discount (optional)", placement.Inline, 0, 100)
                discount.setTrailingText("%")
                form.addRow(discount)
                """,
                "from PySide6.QtCore import Qt\nfrom PySide6.QtWidgets import QFormLayout, QWidget",
            ),
        ),
        "number-box-formatting": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                number_box = fluentqt.NumberBox(root)
                number_box.setHeader("Amount")
                number_box.setDisplayPrecision(2)
                number_box.setFormatStep(0.25)
                number_box.setValue(1.13)
                number_box.setFixedWidth(240)
                status = make_status_label(
                    root, f"Rounded: {number_box.value():.2f}"
                )
                number_box.valueChanged.connect(
                    lambda value: status.setText(f"Rounded: {value:.2f}")
                )
                layout.addWidget(number_box)
                layout.addWidget(status)
                """
            ),
        ),
    },
)


register_source_samples(
    "password-box",
    ("PasswordBox",),
    {
        "password-box-basic": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                password_box = fluentqt.PasswordBox(root)
                password_box.setPassword("Fluent123")
                password_box.setFixedWidth(300)
                status = make_status_label(root, "Length: 9")
                password_box.passwordChanged.connect(
                    lambda password: status.setText(f"Length: {len(password)}")
                )
                layout.addWidget(password_box)
                layout.addWidget(status)
                """
            ),
        ),
        "password-box-header-placeholder": (
            "password_box",
            _script(
                """
                password_box = fluentqt.PasswordBox(globals().get("gallery_parent"))
                password_box.setHeader("Password")
                password_box.setPlaceholderText("Enter your password")
                password_box.setFixedWidth(300)
                """
            ),
        ),
        "password-box-reveal-modes": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface(10)
                for caption, text, mode in (
                    ("Peek", "Peek mode", fluentqt.PasswordBox.PasswordRevealMode.Peek),
                    ("Hidden", "Hidden mode", fluentqt.PasswordBox.PasswordRevealMode.Hidden),
                    ("Visible", "Visible mode", fluentqt.PasswordBox.PasswordRevealMode.Visible),
                ):
                    box = fluentqt.PasswordBox(root)
                    box.setPassword(text)
                    box.setPasswordRevealMode(mode)
                    box.setFixedWidth(280)
                    add_labeled_widget(root, layout, caption, box)
                """
            ),
        ),
    },
)


register_source_samples(
    "text-edit",
    ("TextEdit",),
    {
        "text-edit-visible-lines": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                text_edit = fluentqt.TextEdit(root)
                text_edit.setAccessibleName("Notes")
                text_edit.setPlaceholderText("Type your notes here")
                text_edit.setMinVisibleLines(2)
                text_edit.setMaxVisibleLines(4)
                text_edit.setPlainText("First line\\nSecond line")
                text_edit.setFixedWidth(360)

                def line_count_text():
                    count = max(1, text_edit.toPlainText().count("\\n") + 1)
                    return (
                        f"Lines: {count}, visible range: "
                        f"{text_edit.minVisibleLines()}-{text_edit.maxVisibleLines()}"
                    )

                status = make_status_label(root, line_count_text())
                text_edit.textChanged.connect(
                    lambda: status.setText(line_count_text())
                )
                layout.addWidget(text_edit)
                layout.addWidget(status)
                """
            ),
        ),
        "text-edit-scrollable-content": (
            "text_edit",
            _script(
                """
                text_edit = fluentqt.TextEdit(globals().get("gallery_parent"))
                text_edit.setAccessibleName("Scrollable notes")
                text_edit.setMinVisibleLines(3)
                text_edit.setMaxVisibleLines(3)
                text_edit.setLineHeight(28)
                text_edit.setPlainText("Alpha\\nBeta\\nGamma\\nDelta\\nEpsilon\\nZeta")
                text_edit.setFixedWidth(360)
                """
            ),
        ),
        "text-edit-log-append": (
            "root",
            _text_script(
                """
                root, layout = make_text_surface()
                log = fluentqt.TextEdit(root)
                log.setObjectName("appendLog")
                log.setAccessibleName("Activity log")
                log.setReadOnly(True)
                log.setMinVisibleLines(3)
                log.setMaxVisibleLines(3)
                log.setPlaceholderText("No log entries")
                log.setFixedWidth(360)
                log.appendPlainText("INFO Connection opened\\nINFO Waiting for records")
                layout.addWidget(log)
                actions = QHBoxLayout()
                actions.setSpacing(8)
                append_button = fluentqt.Button("Append entry", root)
                append_button.setObjectName("appendLogEntry")
                clear_button = fluentqt.Button("Clear", root)
                clear_button.setObjectName("clearLog")
                append_button.clicked.connect(
                    lambda: log.appendPlainText("INFO Received: <ready>")
                )
                clear_button.clicked.connect(log.clear)
                actions.addWidget(append_button)
                actions.addWidget(clear_button)
                actions.addStretch()
                layout.addLayout(actions)
                """
            ),
        ),
        "text-edit-read-only": (
            "text_edit",
            _script(
                """
                text_edit = fluentqt.TextEdit(globals().get("gallery_parent"))
                text_edit.setAccessibleName("Review terms")
                text_edit.setPlainText("Terms reviewed and locked for approval.")
                text_edit.setReadOnly(True)
                text_edit.setFontRole(fluentqt.FontRole.BodyStrong)
                text_edit.setContentMargins(QMargins(12, 6, 12, 6))
                text_edit.setFixedWidth(360)
                """,
                "from PySide6.QtCore import QMargins",
            ),
        ),
    },
)


register_source_samples(
    "title-bar",
    ("TitleBar",),
    {
        "title-bar-content-regions": (
            "root",
            _script(
                _TITLE_BAR_HELPER
                + dedent("""
                root = QWidget(globals().get("gallery_parent"))
                root_layout = QVBoxLayout(root)
                root_layout.setContentsMargins(0, 0, 0, 0)
                root_layout.setSpacing(8)
                root_layout.setAlignment(
                    Qt.AlignmentFlag.AlignTop | Qt.AlignmentFlag.AlignLeft
                )
                preview = TitleBarPreview(620, root)
                title_bar = preview.title_bar
                title_bar.setContentWidget(
                    make_title_bar_content(
                        title_bar, "Project window", True
                    )
                )
                status = SampleStatusPill("", root)

                def update_status():
                    status.setText(
                        f"Leading {title_bar.systemReservedLeadingWidth()} px | "
                        f"Trailing {title_bar.systemReservedTrailingWidth()} px | "
                        f"{len(title_bar.dragExclusionRects())} exclusions"
                    )

                title_bar.chromeGeometryChanged.connect(update_status)
                deferred_status = QTimer(title_bar)
                deferred_status.setSingleShot(True)
                deferred_status.timeout.connect(update_status)
                deferred_status.start(0)
                root_layout.addWidget(preview)
                root_layout.addWidget(status)
                """),
                _TITLE_BAR_IMPORTS,
            ),
        ),
        "title-bar-height-exclusions": (
            "root",
            _script(
                _TITLE_BAR_HELPER
                + dedent("""
                root = QWidget(globals().get("gallery_parent"))
                root_layout = QVBoxLayout(root)
                root_layout.setContentsMargins(0, 0, 0, 0)
                root_layout.setSpacing(10)
                root_layout.setAlignment(
                    Qt.AlignmentFlag.AlignTop | Qt.AlignmentFlag.AlignLeft
                )
                preview = TitleBarPreview(620, root)
                title_bar = preview.title_bar
                title_bar.setTitleBarHeight(48)
                title_bar.setContentWidget(
                    make_title_bar_content(title_bar, "Review", False)
                )

                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(8)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                compact = make_sample_button(controls, "Compact")
                tall = make_sample_button(
                    controls,
                    "Tall",
                    fluentqt.Button.ButtonStyle.Accent,
                )
                refresh = make_sample_button(controls, "Refresh")
                refresh.setFluentStyle(fluentqt.Button.ButtonStyle.Subtle)
                refresh.setFluentLayout(fluentqt.Button.ButtonLayout.IconBefore)
                refresh.setIconGlyph("\ue72c")
                status = SampleStatusPill("", controls)

                def update_status():
                    status.setText(
                        f"{title_bar.titleBarHeight()} px height | "
                        f"{len(title_bar.dragExclusionRects())} exclusions"
                    )
                    compact.setFluentStyle(
                        fluentqt.Button.ButtonStyle.Accent
                        if title_bar.titleBarHeight() <= 32
                        else fluentqt.Button.ButtonStyle.Standard
                    )
                    tall.setFluentStyle(
                        fluentqt.Button.ButtonStyle.Standard
                        if title_bar.titleBarHeight() <= 32
                            else fluentqt.Button.ButtonStyle.Accent
                    )
                title_bar.titleBarHeightChanged.connect(
                    lambda _height: update_status()
                )
                title_bar.chromeGeometryChanged.connect(update_status)
                compact.clicked.connect(
                    lambda: title_bar.setTitleBarHeight(32)
                )
                tall.clicked.connect(
                    lambda: title_bar.setTitleBarHeight(48)
                )
                refresh.clicked.connect(
                    title_bar.refreshChromeExclusions
                )
                controls_layout.addWidget(
                    compact, 0, Qt.AlignmentFlag.AlignVCenter
                )
                controls_layout.addWidget(
                    tall, 0, Qt.AlignmentFlag.AlignVCenter
                )
                controls_layout.addWidget(
                    refresh, 0, Qt.AlignmentFlag.AlignVCenter
                )
                controls_layout.addWidget(
                    status, 0, Qt.AlignmentFlag.AlignVCenter
                )
                deferred_status = QTimer(title_bar)
                deferred_status.setSingleShot(True)
                deferred_status.timeout.connect(update_status)
                deferred_status.start(0)
                root_layout.addWidget(preview)
                root_layout.addWidget(controls)
                """),
                _TITLE_BAR_IMPORTS,
            ),
        ),
    },
)


register_source_samples(
    "window",
    ("Window", "TitleBar"),
    {
        "window-content-host": (
            "root",
            _script(
                _TITLE_BAR_HELPER
                + dedent("""
                root = QWidget(globals().get("gallery_parent"))
                root_layout = QVBoxLayout(root)
                root_layout.setContentsMargins(0, 0, 0, 0)
                root_layout.setSpacing(10)
                root_layout.setAlignment(
                    Qt.AlignmentFlag.AlignTop | Qt.AlignmentFlag.AlignLeft
                )
                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(10)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                launch = make_command_button(
                    controls, "Open window", "\ue73f"
                )
                status = SampleStatusPill("Closed", controls)
                controls_layout.addWidget(
                    launch, 0, Qt.AlignmentFlag.AlignVCenter
                )
                controls_layout.addWidget(
                    status, 0, Qt.AlignmentFlag.AlignVCenter
                )
                root_layout.addWidget(controls)
                state = {"window": None}

                def open_window():
                    window = state["window"]
                    if window is not None:
                        window.showNormal()
                        window.requestForegroundActivation()
                        status.setText("Focused")
                        return
                    window = fluentqt.Window()
                    state["window"] = window
                    window.setAttribute(
                        Qt.WidgetAttribute.WA_DeleteOnClose, True
                    )
                    window.setWindowTitle("Fluent content window")
                    window.setCustomWindowChromeEnabled(True)
                    window.setBackdropEffect(fluentqt.BackdropEffect.Mica)
                    content = make_window_content(
                        "Hosted content",
                        "This widget is parented under Window::contentHost().",
                    )
                    content.setAutoFillBackground(False)
                    window.setContentWidget(content)

                    def window_destroyed():
                        state["window"] = None
                        status.setText("Closed")

                    window.destroyed.connect(window_destroyed)
                    size = QSize(640, 520)
                    window.resize(size)
                    center = root.mapToGlobal(root.rect().center())
                    window.move(
                        center - QPoint(size.width() // 2, size.height() // 2)
                    )
                    window.show()
                    window.requestForegroundActivation()
                    status.setText("Open")

                launch.clicked.connect(open_window)
                """),
                _TITLE_BAR_IMPORTS,
            ),
        ),
        "window-custom-titlebar": (
            "root",
            _script(
                _TITLE_BAR_HELPER
                + dedent("""
                root = QWidget(globals().get("gallery_parent"))
                root_layout = QVBoxLayout(root)
                root_layout.setContentsMargins(0, 0, 0, 0)
                root_layout.setSpacing(10)
                root_layout.setAlignment(
                    Qt.AlignmentFlag.AlignTop | Qt.AlignmentFlag.AlignLeft
                )
                controls = QWidget(root)
                controls_layout = QHBoxLayout(controls)
                controls_layout.setContentsMargins(0, 0, 0, 0)
                controls_layout.setSpacing(10)
                controls_layout.setAlignment(
                    Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter
                )
                launch = make_command_button(
                    controls, "Open custom", "\ue73f"
                )
                status = SampleStatusPill("Closed", controls)
                controls_layout.addWidget(
                    launch, 0, Qt.AlignmentFlag.AlignVCenter
                )
                controls_layout.addWidget(
                    status, 0, Qt.AlignmentFlag.AlignVCenter
                )
                root_layout.addWidget(controls)
                state = {"window": None}

                def open_window():
                    window = state["window"]
                    if window is not None:
                        window.showNormal()
                        window.requestForegroundActivation()
                        status.setText("Focused")
                        return
                    window = fluentqt.Window()
                    state["window"] = window
                    window.setAttribute(
                        Qt.WidgetAttribute.WA_DeleteOnClose, True
                    )
                    window.setWindowTitle("Custom title bar")
                    window.setCustomWindowChromeEnabled(True)
                    window.setBackdropEffect(fluentqt.BackdropEffect.Mica)
                    window.setCaptionButtonToolTips(
                        "Minimize", "Maximize", "Close", "Restore"
                    )
                    window.setCaptionButtonAccessibleNames(
                        "Minimize", "Maximize", "Close", "Restore"
                    )
                    window.titleBar().setContentWidget(
                        make_title_bar_content(
                            window.titleBar(), "Samples", True
                        )
                    )
                    window.titleBar().refreshChromeExclusions()
                    window.setContentWidget(make_window_content(
                        "Custom title bar",
                        "Interactive title-bar children are excluded from drag hit testing.",
                    ))

                    def window_destroyed():
                        state["window"] = None
                        status.setText("Closed")

                    window.destroyed.connect(window_destroyed)
                    size = QSize(720, 520)
                    window.resize(size)
                    center = root.mapToGlobal(root.rect().center())
                    window.move(
                        center - QPoint(size.width() // 2, size.height() // 2)
                    )
                    window.show()
                    window.requestForegroundActivation()
                    status.setText("Open")

                launch.clicked.connect(open_window)
                """),
                _TITLE_BAR_IMPORTS,
            ),
        ),
    },
)


register_source_samples(
    "code-block",
    ("CodeBlock", "ToggleSwitch"),
    {
        "code-block-basic": (
            "code",
            _script(
                '''
                code = fluentqt.CodeBlock(globals().get("gallery_parent"))
                code.setObjectName("sampleCodeBlock")
                code.setLanguage("cpp")
                code.setCode(
                    '// A small FluentQt window\\n'
                    'auto* button = new Button("Continue");\\n'
                    'button->setFluentStyle(Button::Accent);'
                )
                '''
            ),
        ),
        "code-block-scrolling": (
            "root",
            _script(
                '''
                root = QWidget(globals().get("gallery_parent"))
                layout = QVBoxLayout(root)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(12)
                layout.setAlignment(Qt.AlignmentFlag.AlignTop)
                code = fluentqt.CodeBlock(root)
                code.setObjectName("sampleCodeBlock")
                code.setLanguage("python")
                source = "# Project destinations\\nprojects = [\\n"
                for i in range(1, 17):
                    entry = f'    {{"name": "Project {i}", '
                    entry += f'"path": "workspace/design/components/project-{i}"}},\\n'
                    source += entry
                code.setCode(source + "]")
                code.setMaxVisibleLines(6)
                wrap = fluentqt.ToggleSwitch(root)
                wrap.setOnContent("Wrap long lines")
                wrap.setOffContent("Wrap long lines")
                wrap.setAccessibleName("Wrap long lines")
                wrap.setObjectName("codeBlockWrap")
                wrap.setIsOn(True)
                wrap.toggled.connect(code.setWordWrap)
                layout.addWidget(wrap)
                layout.addWidget(code)
                ''',
                _WIDGETS + "\nfrom PySide6.QtCore import Qt",
            ),
        ),
        "code-block-diff": (
            "code",
            _script(
                '''
                code = fluentqt.CodeBlock(globals().get("gallery_parent"))
                code.setObjectName("sampleCodeBlock")
                code.setLanguage("diff")
                code.setCode(
                    "--- a/settings.ini\\n"
                    "+++ b/settings.ini\\n"
                    "@@ -1,2 +1,2 @@\\n"
                    " [network]\\n"
                    "-timeout = 30\\n"
                    "+timeout = 60"
                )
                '''
            ),
        ),
    },
)

register_source_samples(
    "diff-view",
    ("DiffView",),
    {
        "diff-view-basic": (
            "diff",
            _script(
                '''
                diff = fluentqt.DiffView(globals().get("gallery_parent"))
                diff.setObjectName("sampleDiffView")
                diff.setFixedSize(760, 210)
                diff.setOriginalTitle("v1/Server.cpp")
                diff.setModifiedTitle("v2/Server.cpp")
                diff.setLanguage("cpp")
                diff.setOriginalText(
                    "struct ServerConfig {\\n"
                    "    int timeoutSeconds = 30;\\n"
                    "    bool autoReconnect = false;\\n"
                    "};\\n"
                    "void startServer() { listen(8080); }"
                )
                diff.setModifiedText(
                    "struct ServerConfig {\\n"
                    "    int timeoutSeconds = 120;\\n"
                    "    bool autoReconnect = true;\\n"
                    "    int maxConnections = 64;\\n"
                    "};\\n"
                    "void startServer() { listen(8443); }"
                )
                '''
            ),
        ),
        "diff-view-review": (
            "panel",
            _script(
                """
                panel = QWidget()
                body = QVBoxLayout(panel)
                body.setContentsMargins(0, 0, 0, 0)
                body.setSpacing(10)
                diff = fluentqt.DiffView(panel)
                diff.setObjectName("reviewDiff")
                diff.setOriginalTitle("Current")
                diff.setModifiedTitle("Proposed")
                diff.setOriginalText("timeout = 30\\nretry = 3\\ncache = true\\nport = 80\\n")
                diff.setModifiedText("timeout = 60\\nretry = 3\\ncache = true\\nport = 443\\n")
                diff.setViewMode(fluentqt.DiffView.ViewMode.Unified)
                diff.setLineAnnotation(1, "Check latency")
                diff.setLineAnnotation(4, "TLS required")
                diff.setFixedHeight(240)
                body.addWidget(diff)
                bar = fluentqt.FlexLayout()
                bar.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
                bar.setColumnGap(8)
                bar.setRowGap(8)
                body.addLayout(bar)

                def action(text, name):
                    button = fluentqt.Button(text, panel)
                    button.setObjectName(name)
                    bar.addWidget(button)
                    return button

                accept = action("Accept", "reviewAccept")
                reject = action("Reject", "reviewReject")
                mark = action("Mark reviewed", "reviewMark")
                copy = action("Copy change", "reviewCopy")
                comment = fluentqt.LineEdit(panel)
                comment.setAccessibleName("Modified line note")
                comment.setObjectName("reviewNote")
                comment.setPlaceholderText("Comment on this change")
                body.addWidget(comment)
                state = fluentqt.DiffView.ReviewState

                def confirm(index, accepted):
                    diff.setHunkReviewState(index, state.Accepted if accepted else state.Rejected)

                def toggle_review():
                    index = diff.currentHunkIndex()
                    pending = diff.hunkReviewState(index) == state.Unreviewed
                    diff.setHunkReviewState(index, state.Reviewed if pending else state.Unreviewed)

                def copied(ok):
                    fluentqt.Toast.showOrUpdateToast(panel, "gallery.action-feedback",
                        "Patch copied" if ok else "Copy failed",
                        fluentqt.Toast.Success if ok else fluentqt.Toast.Warning,
                        2200 if ok else 4500, fluentqt.Toast.Top, QMargins(16, 50, 16, 16))

                def line():
                    return 1 if diff.currentHunkIndex() == 0 else 4

                def sync():
                    pending = diff.hunkReviewState(diff.currentHunkIndex()) == state.Unreviewed
                    mark.setText("Mark reviewed" if pending else "Mark unreviewed")
                    comment.setText(diff.lineAnnotation(line()))

                diff.hunkDecisionRequested.connect(confirm)
                accept.clicked.connect(lambda: diff.requestHunkDecision(diff.currentHunkIndex(), True))
                reject.clicked.connect(lambda: diff.requestHunkDecision(diff.currentHunkIndex(), False))
                mark.clicked.connect(toggle_review)
                copy.clicked.connect(lambda: diff.copyHunk(diff.currentHunkIndex()))
                diff.copyFinished.connect(copied)
                diff.currentHunkChanged.connect(sync)
                diff.hunkReviewStateChanged.connect(sync)
                comment.textEdited.connect(lambda text: diff.setLineAnnotation(line(), text))
                sync()
                """,
                _WIDGETS + "\nfrom PySide6.QtCore import QMargins",
            ),
        ),
    },
)

register_source_samples(
    "markdown-view",
    ("MarkdownView",),
    {
        "markdown-view-citations": (
            "root",
            _script(
                """
                root = QWidget(globals().get("gallery_parent"))
                layout = QVBoxLayout(root)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(8)
                layout.setAlignment(Qt.AlignTop | Qt.AlignLeft)
                report = fluentqt.MarkdownView(root)
                report.setObjectName("citationReport")
                report.setCitation("cfg.fan", "Fan speed")
                report.setCitation("cfg.temp", "Temperature limit")
                report.setScrollable(False)
                report.setFrameVisible(False)
                fan = "Fan speed increased [1](cite:cfg.fan)."
                limit = "Temperature limit lowered [2](cite:cfg.temp)."
                report.setMarkdown(fan + " " + limit)
                diff = fluentqt.DiffView(root)
                diff.setObjectName("citationDiff")
                diff.setViewMode(fluentqt.DiffView.ViewMode.Unified)
                diff.setFixedHeight(230)
                diff.setContextLines(1)
                common = "\\nmode=auto\\nport=3\\nunit=C\\nlog=true\\nzone=1\\nsensor=board\\ncycle=20\\n"
                diff.setOriginalText("rpm=900" + common + "limit=95")
                diff.setModifiedText("rpm=1200" + common + "limit=85")
                report.citationActivated.connect(lambda key: diff.jumpToHunk(0 if key == "cfg.fan" else 1))
                layout.addWidget(report)
                layout.addWidget(diff)
                """, "from PySide6.QtCore import Qt\n" + _WIDGETS
            ),
        ),
        "markdown-view-basic": (
            "root",
            _script(
                '''
                root = QWidget(globals().get("gallery_parent"))
                layout = QVBoxLayout(root)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(8)
                controls = QHBoxLayout()
                append = fluentqt.Button("Append chunk", root)
                append.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                finish = fluentqt.Button("Finish stream", root)
                controls.addWidget(append)
                controls.addWidget(finish)
                controls.addStretch()
                layout.addLayout(controls)
                view = fluentqt.MarkdownView(root)
                view.setObjectName("sampleMarkdownView")
                view.setMaximumWidth(760)
                view.setFixedHeight(260)
                view.setCodeBlockMaxVisibleLines(5)
                view.setStreaming(True)
                view.setMarkdown(
                    "## Release Notes\\n\\n"
                    "> **Tip:** Choose Append chunk to add a paragraph.\\n\\n"
                    "- [x] Check the accent color\\n"
                    "- [ ] Review the Markdown preview\\n\\n"
                    "| Target | Status |\\n"
                    "| :--- | ---: |\\n"
                    "| FluentQt | Ready |\\n\\n"
                    "```json\\n"
                    "{\\"ready\\": true}\\n"
                    "```"
                )
                layout.addWidget(view)
                def append_chunk():
                    view.setStreaming(True)
                    view.appendMarkdownChunk("\\n\\n**Delta:** Synced token snapshot cleanly.")
                append.clicked.connect(append_chunk)
                finish.clicked.connect(view.finishStreaming)
                ''', _WIDGETS
            ),
        ),
    },
)

register_source_samples(
    "prompt-composer",
    ("PromptComposer", "PromptAttachment"),
    {
        "prompt-composer-basic": (
            "root",
            _script(
                '''
                root = QWidget(globals().get("gallery_parent"))
                layout = QVBoxLayout(root)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(8)
                composer = fluentqt.PromptComposer("Ask anything about this project...", root)
                composer.setObjectName("samplePromptComposer")
                composer.setMaximumWidth(740)
                composer.setModeOptions(["Gemini 2.5 Pro", "Claude 3.7", "Local Qwen"])
                source = fluentqt.PromptAttachment("PromptComposer.cpp", "C++", "Component source")
                tokens = fluentqt.PromptAttachment("ThemeColors.h", "Context", "Design tokens")
                composer.setAttachments([source, tokens])
                layout.addWidget(composer)
                status = fluentqt.Label("Ready — press Enter to send or + to attach context.", root)
                status.setFluentTypography(fluentqt.FontRole.Caption)
                status.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                layout.addWidget(status)
                def show_sent(prompt, files):
                    mode = composer.currentMode()
                    status.setText(f"Sent ({mode}, {len(files)} attachments): {prompt[:48]}")

                def attach_context():
                    name = f"Context-{composer.attachmentCount() + 1}.md"
                    composer.addAttachment(fluentqt.PromptAttachment(name, "Note"))

                composer.submitted.connect(show_sent)
                composer.attachRequested.connect(attach_context)
                ''', _WIDGETS
            ),
        ),
        "prompt-composer-streaming": (
            "root",
            _script(
                '''
                root = QWidget(globals().get("gallery_parent"))
                layout = QVBoxLayout(root)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(8)
                controls = QHBoxLayout()
                toggle = fluentqt.Button("Toggle generating", root)
                toggle.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
                controls.addWidget(toggle)
                controls.addStretch()
                layout.addLayout(controls)
                composer = fluentqt.PromptComposer("Draft a detailed specification...", root)
                composer.setObjectName("samplePromptComposerStreaming")
                composer.setMaximumWidth(740)
                composer.setSubmitBehavior(fluentqt.PromptComposer.SubmitBehavior.CtrlEnterSubmits)
                composer.setMaxLength(160)
                composer.setGenerating(True)
                composer.setText("Edit this draft while the response is generating, or click Stop.")
                layout.addWidget(composer)
                toggle.clicked.connect(lambda: composer.setGenerating(not composer.isGenerating()))
                composer.stopRequested.connect(lambda: composer.setGenerating(False))
                ''', _WIDGETS
            ),
        ),
    },
)

register_source_samples("text-edit", ("TextEdit",), {
    "text-edit-caret-completion": ("root", _script(
        r'''
        class CompletionPopup(fluentqt.Popup):
            def __init__(self, parent):
                super().__init__(parent)
                self.setModal(False)
                self.setDim(False)
                self._setFocusOnOpenEnabled(False)
                self.setAnimationEnabled(False)
                self.setClosePolicy(fluentqt.Popup.CloseFlag.CloseOnPressOutside |
                                    fluentqt.Popup.CloseFlag.CloseOnEscape)

        class CaretCompletionDemo(QWidget):
            def __init__(self):
                super().__init__()
                self.setObjectName("caretCompletionSample")
                self.setMaximumWidth(740)
                self.pending = False
                self.composing = False
                self.dismissed = False
                self.committing = False
                self.query = None
                self.start = -1
                self.host = None
                layout = QVBoxLayout(self)
                layout.setContentsMargins(0, 0, 0, 0)
                layout.setSpacing(fluentqt.Spacing.Standard)
                self.editor = fluentqt.TextEdit(self)
                self.editor.setObjectName("caretCompletionEditor")
                self.editor.setAccessibleName("Review comment")
                self.editor.setAccessibleDescription("Type @ to mention a member. Use Up and Down to choose, Enter to insert, and Escape to dismiss.")
                self.editor.setPlaceholderText("Type @ to mention a member")
                self.editor.setMinVisibleLines(3)
                self.editor.setMaxVisibleLines(5)
                self.editor.setPlainText("Ready for the next design review.\nPlease review with @lin")
                cursor = self.editor.textCursor()
                cursor.movePosition(QTextCursor.MoveOperation.End)
                self.editor.setTextCursor(cursor)
                layout.addWidget(self.editor)
                layout.addSpacing(160)
                hint = fluentqt.Label("Type @lin, @zhou or a name with no matches. The popup follows the caret.", self)
                hint.setFluentTypography(fluentqt.FontRole.Caption)
                hint.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                hint.setWordWrap(True)
                layout.addWidget(hint)
                self.popup = CompletionPopup(self)
                self.popup.setObjectName("caretCompletionPopup")
                self.popup.setThemeSource(self.editor)
                self.destroyed.connect(self.popup.deleteLater)
                box = QVBoxLayout(self.popup)
                box.setContentsMargins(4, 8, 4, 8)
                box.setSpacing(4)
                heading = fluentqt.Label("Mention a member", self.popup)
                heading.setContentsMargins(8, 0, 8, 0)
                heading.setFluentTypography(fluentqt.FontRole.Caption)
                heading.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
                box.addWidget(heading)
                self.model = QStandardItemModel(self)
                self.results = fluentqt.ListView(self.popup)
                self.results.setObjectName("caretCompletionResults")
                self.results.setAccessibleName("Mention suggestions")
                self.results.setModel(self.model)
                self.results.setTrailingTextRole(Qt.ItemDataRole.UserRole)
                self.results.setSelectionIndicatorVisible(False)
                self.results.setBorderVisible(False)
                self.results.setBackgroundVisible(False)
                self.results.setProperty("fluentPreserveParentSurface", True)
                self.results.setFocusPolicy(Qt.FocusPolicy.NoFocus)
                self.results.setPlaceholderText("No matching members")
                box.addWidget(self.results)
                self.editor.focusProxy().installEventFilter(self)
                self.editor.textChanged.connect(self.text_changed)
                self.editor.cursorPositionChanged.connect(self.schedule)
                self.editor.cursorRectChanged.connect(self.schedule)
                self.results.clicked.connect(self.insert_member)
                self.popup.isOpenChanged.connect(self.open_changed)
                self.timer = QTimer(self)
                self.timer.setSingleShot(True)
                self.timer.timeout.connect(self.update_suggestions)

            def showEvent(self, event):
                super().showEvent(event)
                if self.host is not self.window():
                    if self.host is not None:
                        self.host.removeEventFilter(self)
                    self.host = self.window()
                    self.host.installEventFilter(self)

            def hideEvent(self, event):
                self.popup.close()
                super().hideEvent(event)

            def open_changed(self, opened):
                self.setProperty("completionOpen", opened)
                if not opened:
                    self.dismissed = True

            def text_changed(self):
                if not self.committing:
                    self.dismissed = False
                    self.schedule()

            def schedule(self):
                self.timer.start(0)

            def eventFilter(self, obj, event):
                kind = event.type()
                if obj is self.host and kind == QEvent.Type.Resize:
                    self.schedule()
                if obj is not self.editor.focusProxy():
                    return super().eventFilter(obj, event)
                if kind == QEvent.Type.InputMethod:
                    self.composing = bool(event.preeditString())
                    self.schedule()
                elif kind == QEvent.Type.FocusIn:
                    self.dismissed = False
                    self.schedule()
                elif kind in (QEvent.Type.FocusOut, QEvent.Type.EnabledChange):
                    self.schedule()
                elif kind in (QEvent.Type.KeyPress, QEvent.Type.ShortcutOverride) and self.popup.isOpen() and not self.composing:
                    key = event.key()
                    keys = (Qt.Key.Key_Up, Qt.Key.Key_Down, Qt.Key.Key_Return, Qt.Key.Key_Enter, Qt.Key.Key_Escape)
                    if (event.modifiers() & ~Qt.KeyboardModifier.KeypadModifier) != Qt.KeyboardModifier.NoModifier or key not in keys:
                        return False
                    if not self.model.rowCount() and key != Qt.Key.Key_Escape:
                        return False
                    if kind == QEvent.Type.ShortcutOverride:
                        event.accept()
                        return True
                    if key == Qt.Key.Key_Escape:
                        self.popup.close()
                    elif key in (Qt.Key.Key_Return, Qt.Key.Key_Enter):
                        self.insert_member(self.results.currentIndex())
                    else:
                        row = max(0, self.results.currentIndex().row())
                        row = (row + (1 if key == Qt.Key.Key_Down else -1)) % self.model.rowCount()
                        self.results.setCurrentIndex(self.model.index(row, 0))
                    event.accept()
                    return True
                return super().eventFilter(obj, event)

            def update_suggestions(self):
                editor = self.editor
                if (not self.isVisible() or not editor.hasFocus() or not editor.isEnabled() or
                        editor.isReadOnly() or self.composing or self.dismissed or editor.textCursor().hasSelection()):
                    self.popup.close()
                    return
                cursor = editor.textCursor()
                before = editor.toPlainText().encode("utf-16-le")[:cursor.position() * 2].decode("utf-16-le")
                match = QRegularExpression(r"(?:^|[\s(，。])@([^\s@，。]{0,32})$").match(before)
                caret = editor.cursorRect()
                if not match.hasMatch() or not caret.intersects(editor.rect()):
                    self.popup.close()
                    return
                self.start = len(before[:before.rfind("@")].encode("utf-16-le")) // 2
                query = match.captured(1)
                if query != self.query:
                    self.query = query
                    self.model.clear()
                    for name, role in (("Lin Xiao", "Design"), ("Lin Yue", "Engineering"),
                                       ("Zhou Ning", "Engineering"), ("Xu An", "QA")):
                        if query.casefold() in name.casefold():
                            item = QStandardItem(name)
                            item.setData(role, Qt.ItemDataRole.UserRole)
                            self.model.appendRow(item)
                    if self.model.rowCount():
                        self.results.setCurrentIndex(self.model.index(0, 0))
                self.results.setFixedHeight(max(40, self.model.rowCount() * 40))
                margins = self.popup.contentsMargins()
                card_width = min(300, max(160, self.window().width() - 16))
                self.popup.setFixedWidth(card_width + margins.left() + margins.right())
                self.popup.adjustSize()
                card_height = self.popup.height() - margins.top() - margins.bottom()
                bottom = editor.mapTo(self.window(), caret.bottomLeft())
                top = editor.mapTo(self.window(), caret.topLeft())
                x = bottom.x() - card_width if self.layoutDirection() == Qt.LayoutDirection.RightToLeft else bottom.x()
                x = max(8, min(x, self.window().width() - card_width - 8))
                y = bottom.y() + 8
                if y + card_height > self.window().height() - 8:
                    y = top.y() - card_height - 8
                y = max(8, min(y, self.window().height() - card_height - 8))
                self.popup.setPosition(editor, editor.mapFrom(self.window(), QPoint(x, y)))
                if not self.popup.isOpen():
                    self.popup.open()

            def insert_member(self, index):
                if not index.isValid() or self.start < 0 or self.composing or self.editor.isReadOnly():
                    return
                name = index.data()
                cursor = self.editor.textCursor()
                end = cursor.position()
                cursor.setPosition(self.start)
                cursor.setPosition(end, QTextCursor.MoveMode.KeepAnchor)
                self.committing = True
                cursor.beginEditBlock()
                cursor.insertText("@" + name + " ")
                cursor.endEditBlock()
                self.editor.setTextCursor(cursor)
                self.committing = False
                self.popup.close()
                self.editor.setFocus()

        root = CaretCompletionDemo()
        ''',
        "from PySide6.QtCore import QEvent, QPoint, QRegularExpression, QTimer, Qt\n"
        "from PySide6.QtGui import QStandardItem, QStandardItemModel, QTextCursor\n"
        "from PySide6.QtWidgets import QVBoxLayout, QWidget",
    )),
})
