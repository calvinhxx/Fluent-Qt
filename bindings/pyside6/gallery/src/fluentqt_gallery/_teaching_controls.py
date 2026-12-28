"""Focused teaching snippets for basic-input, date-time, foundation, text-fields, windowing."""

from __future__ import annotations

from ._teaching import _source, focused


def display_source(route_id: str, sample_id: str) -> str | None:
    key = (route_id, sample_id)
    if key == ("checkbox", "checkbox-hit-regions"):
        return focused(
            """
            check = fluentqt.CheckBox("Enable selected items", panel)
            # Inspect after showing the window and settling the layout.
            regions = fluentqt.inspect_hit_regions(check)
            hit = regions["hit"]
            missed = regions["unreachable_label"]
            """
        )
    if key == ("diff-view", "diff-view-review"):
        return focused(
            """
            # Use the DiffView containing the two versions.
            diff.setLineAnnotation(4, "TLS required")
            state = fluentqt.DiffView.ReviewState

            def confirm(index, accepted):
                diff.setHunkReviewState(index, state.Accepted if accepted else state.Rejected)

            diff.hunkDecisionRequested.connect(confirm)
            diff.requestHunkDecision(diff.currentHunkIndex(), True)
            diff.copyHunk(diff.currentHunkIndex())
            """
        )
    if key == ("hyperlink-button", "hyperlink-button-preview-links"):
        return focused(
            """
            # Use a preset with public data only.
            token = QJsonDocument(state).toJson(QJsonDocument.JsonFormat.Compact).toBase64(
                QByteArray.Base64UrlEncoding | QByteArray.OmitTrailingEquals
            )
            url = QUrl("https://calvinhxx.github.io/Fluent-Qt/api/button/?playground=1")
            url.setFragment("preview=v1." + bytes(token).decode("ascii"))
            link = fluentqt.HyperlinkButton("Playground · Dark · C++", panel)
            link.setUrl(url)
            """,
            imports="from PySide6.QtCore import QByteArray, QJsonDocument, QUrl",
        )
    if key == ("file-drop-zone", "file-drop-zone-workspace"):
        return focused(
            """
            # The application checks file type, size and remaining slots.
            drop = fluentqt.FileDropZone(panel)
            drop.setHintText("PDF, PNG, JPG, ZIP · Up to 20 MB each · 5 files")
            drop.filesDropped.connect(lambda urls: add_paths(url.toLocalFile() for url in urls))
            drop.browseRequested.connect(browse)
            files = fluentqt.FileListView(panel)
            files.setModel(model)
            files.removeRequested.connect(remove_file)
            files.retryRequested.connect(retry_file)
            """
        )
    if key == ("date-time-range-picker", "date-time-range-reporting-periods"):
        return focused(
            """
            picker = fluentqt.DateTimeRangePicker()
            picker.setTimeEnabled(False)
            picker.setLocale(QLocale("de_DE"))
            picker.setCalendarWeek(QDate(2025, 1, 1))
            # For a quarterly report, select the year and quarter.
            picker.setCalendarQuarter(2025, 2)
            """,
            imports="from PySide6.QtCore import QDate, QLocale",
        )
    if key == ("tree-select", "tree-select-project-teams"):
        return focused(
            """
            # The application owns the hierarchical team model.
            # Column zero: DisplayRole labels and unique UserRole keys.
            owner = fluentqt.TreeSelect(self)
            owner.setModel(team_model)
            owner.setPlaceholderText("Search teams…")
            owner.setSelectedKeys(["client"])

            collaborators = fluentqt.TreeSelect(self)
            collaborators.setModel(team_model)
            collaborators.setSelectionMode(fluentqt.TreeSelect.SelectionMode.Multiple)
            collaborators.setPlaceholderText("Add teams…")
            collaborators.setSelectedKeys(["brand-design"])
            # Read selectedItems() for key, text and full path.
            # The runnable model and form are in Full example.
            """
        )
    if key == ("tag-input", "tag-input-project-members"):
        return focused(
            """
            box = fluentqt.TagInput(self)
            model = QStandardItemModel(self)
            box.setSuggestionModel(model)
            box.setAsyncSuggestionsEnabled(True)
            box.addItem("chen-design", "Chen Chen · Design team")
            box.addItem("lin", "Lin Xiao")
            # Each suggestion carries a stable key and a display label.
            item = QStandardItem("Chen Chen · Engineering team")
            item.setData({"key": "chen-dev", "text": "Chen Chen · Engineering team"}, Qt.UserRole)
            # Guard the request before updating the model; see Full example.
            box.suggestionsRequested.connect(search_members)
            box.tokensSubmitted.connect(resolve_member_emails)
            """,
            imports="from PySide6.QtCore import Qt\nfrom PySide6.QtGui import QStandardItem, QStandardItemModel",
        )
    if key == ("text-edit", "text-edit-caret-completion"):
        return focused(
            """
            editor = fluentqt.TextEdit(self)
            editor.setPlaceholderText("Type @ to mention a member")
            editor.cursorRectChanged.connect(update_popup_position)
            caret = editor.cursorRect()
            popup.setPosition(editor, caret.bottomLeft() + QPoint(0, 8))
            # Full example includes matching, keyboard navigation, IME,
            # window containment, and undoable insertion.
            """,
            imports="from PySide6.QtCore import QPoint",
        )
    if key == ("auto-suggest-box", "auto-suggest-box-async"):
        return focused(
            """
            box = fluentqt.AutoSuggestBox(self)
            model = QStandardItemModel(self)
            box.setSuggestionModel(model)
            box.setAsyncSuggestionsEnabled(True)
            box.setDebounceInterval(200)
            box.setLoadingText("Searching projects…")
            box.setEmptyText("No projects found")
            # The application performs the search; the full example simulates it.
            box.suggestionsRequested.connect(search_projects)

            def deliver(token, names, append=False, has_more=False):
                # Check before changing the application-owned model.
                if not box.isSuggestionRequestCurrent(token):
                    return
                if not append:
                    model.removeRows(0, model.rowCount())
                for name in names:
                    model.appendRow(QStandardItem(name))
                box.completeSuggestionRequest(token, has_more)

            def failed(token):
                box.failSuggestionRequest(token, "Couldn’t load projects")

            # Deliver callbacks on the GUI thread. Transport stays in the app.
            """,
            imports="from PySide6.QtGui import QStandardItem, QStandardItemModel",
        )
    if key == ("checkbox", "checkbox-two-state"):
        return focused(
            """
            check_box = fluentqt.CheckBox("Accept terms")
            status = fluentqt.Label("State: Unchecked")
            check_box.stateChanged.connect(
                lambda state: status.setText(
                    "State: Checked"
                    if Qt.CheckState(state) == Qt.CheckState.Checked
                    else "State: Unchecked"
                )
            )
            disabled_off = fluentqt.CheckBox("Disabled off")
            disabled_off.setEnabled(False)
            disabled_on = fluentqt.CheckBox("Disabled on")
            disabled_on.setChecked(True)
            disabled_on.setEnabled(False)
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("checkbox", "checkbox-three-state"):
        return focused(
            """
            check_box = fluentqt.CheckBox("Enable selected items")
            check_box.setTristate(True)
            check_box.setCheckState(Qt.CheckState.PartiallyChecked)
            status = fluentqt.Label("State: Mixed")
            check_box.stateChanged.connect(
                lambda state: status.setText(
                    "State: Checked"
                    if Qt.CheckState(state) == Qt.CheckState.Checked
                    else "State: Mixed"
                    if Qt.CheckState(state) == Qt.CheckState.PartiallyChecked
                    else "State: Unchecked"
                )
            )
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("toggle-switch", "toggle-switch-state"):
        return focused(
            """
            toggle = fluentqt.ToggleSwitch()
            toggle.setOnContent("On")
            toggle.setOffContent("Off")
            toggle.setAccessibleName("Feature toggle")
            status = fluentqt.Label("State: Off")
            toggle.toggled.connect(
                lambda on: status.setText(
                    "State: On" if on else "State: Off"
                )
            )
            """
        )
    if key == ("toggle-switch", "toggle-switch-content"):
        return focused(
            """
            label = fluentqt.Label("Wi-Fi")
            toggle = fluentqt.ToggleSwitch()
            toggle.setOnContent("Connected")
            toggle.setOffContent("Disconnected")
            toggle.setIsOn(True)
            """
        )
    if key == ("line-edit", "line-edit-editing-commands"):
        return focused(
            """
            Command = fluentqt.EditingCommandRouter.Command
            router = fluentqt.EditingCommandRouter(window)
            menu_bar = fluentqt.FluentMenuBar()
            menu_bar.setBackgroundVisible(False)
            menu_bar.setFixedWidth(360)

            edit_menu = fluentqt.FluentMenu("Edit", menu_bar)
            edit_menu.addAction(router.action(Command.Undo))
            edit_menu.addAction(router.action(Command.Redo))
            edit_menu.addSeparator()
            edit_menu.addAction(router.action(Command.Cut))
            edit_menu.addAction(router.action(Command.Copy))
            edit_menu.addAction(router.action(Command.Paste))
            edit_menu.addAction(router.action(Command.Delete))
            edit_menu.addSeparator()
            edit_menu.addAction(router.action(Command.SelectAll))
            menu_bar.addMenu(edit_menu)

            line_edit = fluentqt.LineEdit()
            line_edit.setAccessibleName("Single line")
            line_edit.setText("Edit this line")
            line_edit.setFixedWidth(360)
            line_label = fluentqt.Label("LineEdit — single line")
            line_label.setBuddy(line_edit)

            text_edit = fluentqt.TextEdit()
            text_edit.setAccessibleName("Multiple lines")
            text_edit.setPlainText(
                "The same actions follow this editor."
            )
            text_edit.setFixedWidth(360)
            text_label = fluentqt.Label("TextEdit — multiple lines")
            text_label.setBuddy(text_edit)

            status = fluentqt.Label("No editing target")
            router.activeTargetChanged.connect(
                lambda active: status.setText(
                    "Editing target active"
                    if active
                    else "No editing target"
                )
            )
            """
        )
    if key == ("password-box", "password-box-reveal-modes"):
        return focused(
            """
            peek_box = fluentqt.PasswordBox()
            peek_box.setPassword("Peek mode")
            peek_box.setPasswordRevealMode(
                fluentqt.PasswordBox.PasswordRevealMode.Peek
            )

            hidden_box = fluentqt.PasswordBox()
            hidden_box.setPassword("Hidden mode")
            hidden_box.setPasswordRevealMode(
                fluentqt.PasswordBox.PasswordRevealMode.Hidden
            )

            visible_box = fluentqt.PasswordBox()
            visible_box.setPassword("Visible mode")
            visible_box.setPasswordRevealMode(
                fluentqt.PasswordBox.PasswordRevealMode.Visible
            )
            """
        )
    if key == ("title-bar", "title-bar-content-regions"):
        return focused(
            """
            title_bar = fluentqt.TitleBar()
            title_bar.setSystemReservedLeadingWidth(
                platform_leading_width
            )
            title_bar.setSystemReservedTrailingWidth(
                platform_trailing_width
            )

            content = QWidget(title_bar)
            layout = QHBoxLayout(content)
            layout.addWidget(title_label)
            layout.addWidget(search_box)
            layout.addWidget(share_button)
            title_bar.setContentWidget(content)
            """,
            imports="from PySide6.QtWidgets import QHBoxLayout, QWidget",
        )
    if key == ("window", "window-content-host"):
        return focused(
            """
            window = fluentqt.Window()
            window.setAttribute(
                Qt.WidgetAttribute.WA_DeleteOnClose, True
            )
            window.setWindowTitle("Fluent window")
            window.setCustomWindowChromeEnabled(True)
            window.setBackdropEffect(fluentqt.BackdropEffect.Mica)

            content = QWidget()
            content.setAutoFillBackground(False)
            window.setContentWidget(content)
            window.resize(640, 520)
            window.show()
            """,
            imports=(
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtWidgets import QWidget"
            ),
        )
    if key == ("window", "window-custom-titlebar"):
        return focused(
            """
            window = fluentqt.Window()
            window.setWindowTitle("Custom title bar")
            window.setCustomWindowChromeEnabled(True)
            window.setBackdropEffect(fluentqt.BackdropEffect.Mica)
            window.setCaptionButtonToolTips(
                "Minimize", "Maximize", "Close", "Restore"
            )
            window.setCaptionButtonAccessibleNames(
                "Minimize", "Maximize", "Close", "Restore"
            )

            title_bar_content = QWidget(window.titleBar())
            layout = QHBoxLayout(title_bar_content)
            layout.addWidget(title_label)
            layout.addWidget(search_box)
            layout.addWidget(share_button)
            window.titleBar().setContentWidget(title_bar_content)
            window.titleBar().refreshChromeExclusions()
            window.setContentWidget(page_content)
            window.resize(720, 520)
            window.show()
            """,
            imports="from PySide6.QtWidgets import QHBoxLayout, QWidget",
        )
    if key == ("slider", "slider-range-steps"):
        return focused(
            """
            slider = fluentqt.Slider(Qt.Orientation.Horizontal)
            slider.setRange(500, 1000)
            slider.setSingleStep(10)
            slider.setPageStep(50)
            slider.setValue(800)
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("slider", "slider-tick-marks"):
        return focused(
            """
            slider = fluentqt.Slider(Qt.Orientation.Horizontal)
            slider.setRange(0, 10)
            slider.setTickInterval(1)
            slider.setTickPosition(
                fluentqt.Slider.TickPosition.TicksBelow
            )
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("slider", "slider-vertical"):
        return focused(
            """
            slider = fluentqt.Slider(Qt.Orientation.Vertical)
            slider.setRange(0, 100)
            slider.setValue(25)
            slider.setFixedHeight(160)
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("button", "button-interaction-state"):
        return _source(
            'rest = fluentqt.Button("Rest")',
            "",
            'hover = fluentqt.Button("Hover")',
            "hover.setInteractionState(",
            "    fluentqt.Button.InteractionState.Hover",
            ")",
            "",
            'pressed = fluentqt.Button("Pressed")',
            "pressed.setInteractionState(",
            "    fluentqt.Button.InteractionState.Pressed",
            ")",
            "",
            'focused = fluentqt.Button("Focus")',
            "focused.setFocusVisual(True)",
            "",
            'disabled = fluentqt.Button("Disabled")',
            "disabled.setInteractionState(",
            "    fluentqt.Button.InteractionState.Disabled",
            ")",
        )
    if key == ("label", "label-elide"):
        return _source(
            'component_label = fluentqt.Label(',
            '    "src/components/textfields/examples/LabelSample.cpp"',
            ")",
            "component_label.setTextElideMode(Qt.TextElideMode.ElideMiddle)",
            "component_label.setFixedWidth(260)",
            "",
            'release_label = fluentqt.Label(',
            '    "Quarterly release summary for the planning review"',
            ")",
            "release_label.setTextElideMode(Qt.TextElideMode.ElideRight)",
            "release_label.setFixedWidth(190)",
            "",
            'artifact_label = fluentqt.Label(',
            '    "fluent-qt-release-textfields-label-preview-bundle"',
            ")",
            "artifact_label.setTextElideMode(Qt.TextElideMode.ElideLeft)",
            "artifact_label.setFixedWidth(240)",
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("checkbox", "checkbox-select-all"):
        return _source(
            'select_all = fluentqt.CheckBox("Select all")',
            "select_all.setTristate(True)",
            'mail = fluentqt.CheckBox("Mail")',
            'calendar = fluentqt.CheckBox("Calendar")',
            'people = fluentqt.CheckBox("People")',
            "",
            "def update_select_all():",
            "    checked = sum(",
            "        item.isChecked() for item in (mail, calendar, people)",
            "    )",
            "    state = (",
            "        Qt.CheckState.Unchecked if checked == 0",
            "        else Qt.CheckState.Checked if checked == 3",
            "        else Qt.CheckState.PartiallyChecked",
            "    )",
            "    select_all.setCheckState(state)",
            "",
            "def apply_select_all():",
            "    checked = select_all.checkState() == Qt.CheckState.Checked",
            "    mail.setChecked(checked)",
            "    calendar.setChecked(checked)",
            "    people.setChecked(checked)",
            "",
            "select_all.clicked.connect(apply_select_all)",
            "mail.clicked.connect(update_select_all)",
            "calendar.clicked.connect(update_select_all)",
            "people.clicked.connect(update_select_all)",
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("color-picker", "color-picker-rgba"):
        return _source(
            "picker = fluentqt.ColorPicker()",
            "picker.setColor(QColor(0, 120, 212, 180))",
            "picker.colorChanged.connect(apply_color)",
            imports="from PySide6.QtGui import QColor",
        )
    if key == ("title-bar", "title-bar-height-exclusions"):
        return _source(
            "title_bar = fluentqt.TitleBar()",
            "title_bar.setTitleBarHeight(48)",
            "title_bar.setContentWidget(toolbar_content)",
            "title_bar.chromeGeometryChanged.connect(update_exclusions)",
            "title_bar.refreshChromeExclusions()",
        )
    if key == ("number-box", "number-box-spin-placement"):
        return _source(
            'placement = fluentqt.NumberBox.SpinButtonPlacementMode',
            '',
            'quantity = fluentqt.NumberBox()',
            'quantity.setHeader("Purchase quantity")',
            'quantity.setRange(1, 99)',
            'quantity.setEmptyAllowed(False)',
            'quantity.setValue(3)',
            'quantity.setSpinButtonPlacementMode(placement.Split)',
            '',
            'precision = fluentqt.NumberBox()',
            'precision.setHeader("Decimal places")',
            'precision.setRange(0, 6)',
            'precision.setEmptyAllowed(False)',
            'precision.setValue(2)',
            'precision.setSpinButtonPlacementMode(placement.Compact)',
            '',
            'discount = fluentqt.NumberBox()',
            'discount.setHeader("Discount (optional)")',
            'discount.setRange(0, 100)',
            'discount.setTrailingText("%")',
            'discount.setSpinButtonPlacementMode(placement.Inline)',
        )
    if key == ("font-icon", "font-icon-optical-sizes"):
        return _source(
            'compact = fluentqt.FontIcon("ic_fluent_search_20_regular")',
            "compact.setIconSize(fluentqt.Typography.IconSize.Compact)",
            "",
            'standard = fluentqt.FontIcon("ic_fluent_search_20_regular")',
            "standard.setIconSize(fluentqt.Typography.IconSize.Standard)",
            "",
            'medium = fluentqt.FontIcon("ic_fluent_search_20_regular")',
            "medium.setIconSize(24)",
            "",
            'large = fluentqt.FontIcon("ic_fluent_search_20_regular")',
            "large.setIconSize(32)",
        )
    if key == ("font-icon", "font-icon-custom-font"):
        return _source(
            'family = fluentqt.font_for_role(fluentqt.FontRole.Body).family()',
            'custom = fluentqt.FontIcon("F")',
            'custom.setFontFamily(family)',
            'custom.setIconSize(24)',
            '',
            'rotated = fluentqt.FontIcon("F")',
            'rotated.setFontFamily(family)',
            'rotated.setIconSize(24)',
            'rotated.setRotation(90.0)',
            '',
            'disabled = fluentqt.FontIcon("F")',
            'disabled.setFontFamily(family)',
            'disabled.setIconSize(24)',
            'disabled.setEnabled(False)',
        )
    if key == ("font-icon", "font-icon-color-rotation"):
        return _source(
            'inherited = fluentqt.FontIcon("ic_fluent_arrow_right_20_regular")',
            "inherited.setIconSize(24)",
            "",
            'accent = fluentqt.FontIcon("ic_fluent_arrow_right_20_regular")',
            "accent.setIconSize(24)",
            'accent.setColor(QColor("#0F6CBD"))',
            "accent.setRotation(90.0)",
            "",
            'warning = fluentqt.FontIcon("ic_fluent_arrow_right_20_regular")',
            "warning.setIconSize(24)",
            'warning.setColor(QColor("#F7630C"))',
            "warning.setRotation(180.0)",
            imports="from PySide6.QtGui import QColor",
        )
    return None
