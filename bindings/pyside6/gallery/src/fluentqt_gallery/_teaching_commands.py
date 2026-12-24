"""Focused teaching snippets for menus-toolbars."""

from __future__ import annotations

from textwrap import dedent

from ._teaching import focused


def display_source(route_id: str, sample_id: str) -> str | None:
    key = (route_id, sample_id)
    if key == ("menu", "menu-command-shortcuts"):
        return focused(
            """
            def add_command(menu, anchor, text, glyph, shortcut=None):
                action = menu.addAction(text)
                if shortcut is not None:
                    action.setShortcut(shortcut)
                icon = fluentqt.FontIcon(glyph)
                icon.setIconSize(16)
                icon.resize(20, 20)
                pixmap = QPixmap(20, 20)
                pixmap.fill(Qt.GlobalColor.transparent)
                icon.render(pixmap)
                action.setIcon(QIcon(pixmap))
                action.triggered.connect(lambda: fluentqt.Toast.showOrUpdateToast(
                    anchor, "gallery.action-feedback", text + " selected",
                    fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                ))
                return action

            button = fluentqt.DropDownButton("File")
            button.setIconGlyph(fluentqt.Typography.Icons.Document)
            menu = fluentqt.FluentMenu("", button)
            add_command(
                menu, button, "New", fluentqt.Typography.Icons.Add,
                QKeySequence.StandardKey.New,
            )
            add_command(
                menu, button, "Open...", fluentqt.Typography.Icons.Folder,
                QKeySequence.StandardKey.Open,
            )
            add_command(
                menu, button, "Save", fluentqt.Typography.Icons.Save,
                QKeySequence.StandardKey.Save,
            )
            menu.addSeparator()
            menu.addAction("Publish").setEnabled(False)
            add_command(menu, button, "Close", fluentqt.Typography.Icons.Cancel)
            button.setMenu(menu)
            """,
            imports="from PySide6.QtCore import QMargins, Qt\nfrom PySide6.QtGui import QIcon, QKeySequence, QPixmap",
        )
    if key == ("menu", "menu-cascading-selection"):
        return focused(
            """
            button = fluentqt.DropDownButton("View options")
            menu = fluentqt.FluentMenu("", button)
            button.setMenu(menu)
            sort_menu = fluentqt.FluentMenu("Sort by", menu)
            sort_menu.addAction("Name")
            sort_menu.addAction("Date modified")
            sort_menu.addAction("Type")
            for action in sort_menu.actions():
                action.triggered.connect(lambda checked=False, item=action:
                    fluentqt.Toast.showOrUpdateToast(
                        button, "gallery.action-feedback", item.text() + " selected",
                        fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                        QMargins(16, 50, 16, 16),
                    ))
            order_menu = fluentqt.FluentMenu("Order", sort_menu)
            order_group = QActionGroup(order_menu)
            order_group.setExclusive(True)
            for name in ("Ascending", "Descending"):
                action = order_menu.addAction(name)
                action.setCheckable(True)
                action.setChecked(name == "Ascending")
                order_group.addAction(action)
            sort_menu.addMenu(order_menu)
            menu.addMenu(sort_menu)

            view_group = QActionGroup(menu)
            view_group.setExclusive(True)
            compact = menu.addAction("Compact list")
            compact.setCheckable(True)
            view_group.addAction(compact)
            comfortable = menu.addAction("Comfortable list")
            comfortable.setCheckable(True)
            comfortable.setChecked(True)
            view_group.addAction(comfortable)

            hidden = menu.addAction("Show hidden files")
            hidden.setCheckable(True)
            """,
            imports="from PySide6.QtCore import QMargins\nfrom PySide6.QtGui import QActionGroup",
        )
    if key == ("menu-bar", "menu-bar-hosted-surface"):
        return focused(
            """
            def add_command(menu, anchor, text, shortcut=None):
                action = menu.addAction(text)
                if shortcut is not None:
                    action.setShortcut(shortcut)
                action.triggered.connect(lambda: fluentqt.Toast.showOrUpdateToast(
                    anchor, "gallery.action-feedback", text + " selected",
                    fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                ))
                return action

            menu_bar = fluentqt.FluentMenuBar()
            menu_bar.setBackgroundVisible(False)
            file_menu = fluentqt.FluentMenu("File", menu_bar)
            add_command(file_menu, menu_bar, "New", QKeySequence.StandardKey.New)
            add_command(file_menu, menu_bar, "Open...", QKeySequence.StandardKey.Open)
            add_command(file_menu, menu_bar, "Save", QKeySequence.StandardKey.Save)
            menu_bar.addMenu(file_menu)
            edit_menu = fluentqt.FluentMenu("Edit", menu_bar)
            add_command(edit_menu, menu_bar, "Undo", QKeySequence.StandardKey.Undo)
            add_command(edit_menu, menu_bar, "Cut", QKeySequence.StandardKey.Cut)
            add_command(edit_menu, menu_bar, "Copy", QKeySequence.StandardKey.Copy)
            add_command(edit_menu, menu_bar, "Paste", QKeySequence.StandardKey.Paste)
            menu_bar.addMenu(edit_menu)
            view_menu = fluentqt.FluentMenu("View", menu_bar)
            wrap = view_menu.addAction("Word wrap")
            wrap.setCheckable(True)
            wrap.setChecked(True)
            menu_bar.addMenu(view_menu)
            help_menu = fluentqt.FluentMenu("Help", menu_bar)
            add_command(help_menu, menu_bar, "About")
            menu_bar.addMenu(help_menu)
            """,
            imports="from PySide6.QtCore import QMargins, Qt\nfrom PySide6.QtGui import QAction, QKeySequence",
        )
    if key == ("menu-bar", "menu-bar-access-keys"):
        return focused(
            """
            def add_command(menu, anchor, text, shortcut=None):
                action = menu.addAction(text)
                if shortcut is not None:
                    action.setShortcut(shortcut)
                action.triggered.connect(lambda: fluentqt.Toast.showOrUpdateToast(
                    anchor, "gallery.action-feedback", text + " selected",
                    fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                ))
                return action

            menu_bar = fluentqt.FluentMenuBar()
            focus_button = fluentqt.Button("Focus")
            def focus_menu():
                menu_bar.setFocus(Qt.OtherFocusReason)
                fluentqt.Toast.showOrUpdateToast(
                    menu_bar, "gallery.action-feedback", "Menu bar focused",
                    fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                    QMargins(16, 50, 16, 16),
                )
            focus_button.clicked.connect(focus_menu)
            file_menu = fluentqt.FluentMenu("&File", menu_bar)
            file_menu.menuAction().setProperty("accessKey", "F")
            add_command(file_menu, menu_bar, "New", QKeySequence.New)
            add_command(file_menu, menu_bar, "Save", QKeySequence.Save)
            menu_bar.addMenu(file_menu)
            view_menu = fluentqt.FluentMenu("&View", menu_bar)
            view_menu.menuAction().setProperty("accessKey", "V")
            add_command(view_menu, menu_bar, "Zoom in")
            add_command(view_menu, menu_bar, "Zoom out")
            menu_bar.addMenu(view_menu)
            run_action = QAction("Run", menu_bar)
            run_action.triggered.connect(lambda: fluentqt.Toast.showOrUpdateToast(
                menu_bar, "gallery.action-feedback", "Run selected",
                fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                QMargins(16, 50, 16, 16),
            ))
            menu_bar.addAction(run_action)
            menu_bar.addAction("Deploy").setEnabled(False)
            """,
            imports="from PySide6.QtCore import QMargins, Qt\nfrom PySide6.QtGui import QAction, QKeySequence",
        )
    if key in {
        ("command-bar", "command-bar-submenus"),
        ("command-bar-flyout", "command-bar-flyout-submenus"),
    }:
        hierarchy = dedent(
            """
            status = fluentqt.Label("Order: Ascending", window)
            view = fluentqt.FluentMenu("View", window)
            sort = fluentqt.FluentMenu("Sort by", view)
            order = fluentqt.FluentMenu("Order", sort)
            view.addMenu(sort)
            sort.addMenu(order)
            group = QActionGroup(view)
            ascending = order.addAction("Ascending")
            descending = order.addAction("Descending")
            ascending.setCheckable(True)
            descending.setCheckable(True)
            group.addAction(ascending)
            group.addAction(descending)
            ascending.setChecked(True)
            group.triggered.connect(
                lambda action: status.setText("Order: " + action.text())
            )
            """
        )
        surface = (
            """
            bar = fluentqt.CommandBar(window)
            bar.setLabelPosition(fluentqt.CommandBar.LabelPosition.Right)
            bar.setFixedWidth(480)
            bar.addPrimaryAction(view.menuAction())
            bar.addSecondaryAction(sort.menuAction())
            compact = fluentqt.Button("Compact width", window)
            compact.setCheckable(True)
            compact.toggled.connect(
                lambda checked: bar.setFixedWidth(80 if checked else 480)
            )
            layout = QVBoxLayout(window)
            layout.addWidget(bar, 0, Qt.AlignLeft)
            layout.addWidget(compact, 0, Qt.AlignLeft)
            layout.addWidget(status)
            """
            if route_id == "command-bar"
            else """
            flyout = fluentqt.CommandBarFlyout(window)
            flyout.setAlwaysExpanded(True)
            flyout.addPrimaryAction(view.menuAction())
            flyout.addSecondaryAction(sort.menuAction())
            open_button = fluentqt.Button("Open view commands", window)
            open_button.clicked.connect(lambda: flyout.showAt(open_button))
            """
        )
        return focused(
            hierarchy + dedent(surface),
            imports=(
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtGui import QActionGroup\n"
                "from PySide6.QtWidgets import QVBoxLayout"
            ),
        )
    if key == ("command-bar", "command-bar-responsive-overflow"):
        return focused(
            """
            bar_host = QWidget()
            bar_host.setFixedWidth(536)
            bar_layout = QHBoxLayout(bar_host)
            bar_layout.setContentsMargins(0, 0, 0, 0)
            bar = fluentqt.CommandBar(bar_host)
            bar.setAccessibleName("Document commands")
            bar.setLabelPosition(
                fluentqt.CommandBar.LabelPosition.Right
            )
            bar.setBackgroundVisible(False)
            bar_layout.addWidget(bar)

            add_action = QAction(QIcon(":/icons/add.svg"), "Add", bar)
            edit_action = QAction(QIcon(":/icons/edit.svg"), "Edit", bar)
            edit_action.setPriority(QAction.Priority.HighPriority)
            share_action = QAction(
                QIcon(":/icons/share.svg"), "Share", bar
            )
            separator = QAction(bar)
            separator.setSeparator(True)
            sync_action = QAction(QIcon(":/icons/sync.svg"), "Sync", bar)
            sync_action.setPriority(QAction.Priority.LowPriority)
            pin_action = QAction(QIcon(":/icons/pin.svg"), "Pin", bar)
            pin_action.setCheckable(True)

            bar.addPrimaryAction(add_action)
            bar.addPrimaryAction(edit_action)
            bar.addPrimaryAction(share_action)
            bar.addPrimaryAction(separator)
            bar.addPrimaryAction(sync_action)
            bar.addPrimaryAction(pin_action)
            bar.addSecondaryAction(
                QAction(QIcon(":/icons/settings.svg"), "Settings", bar)
            )
            bar.addSecondaryAction(
                QAction(QIcon(":/icons/help.svg"), "Help", bar)
            )

            compact_button = fluentqt.Button("Compact view")
            labels_button = fluentqt.Button("Labels: Right")
            background_button = fluentqt.Button("Show background")

            def toggle_compact():
                bar_host.setFixedWidth(
                    288 if bar_host.width() > 300 else 536
                )

            def toggle_labels():
                collapsed = (
                    bar.labelPosition()
                    == fluentqt.CommandBar.LabelPosition.Collapsed
                )
                bar.setLabelPosition(
                    fluentqt.CommandBar.LabelPosition.Right
                    if collapsed
                    else fluentqt.CommandBar.LabelPosition.Collapsed
                )

            def toggle_background():
                bar.setBackgroundVisible(not bar.backgroundVisible())

            compact_button.clicked.connect(toggle_compact)
            labels_button.clicked.connect(toggle_labels)
            background_button.clicked.connect(toggle_background)
            for action in bar.primaryActions() + bar.secondaryActions():
                if action.isSeparator():
                    continue
                action.triggered.connect(lambda checked=False, item=action:
                    fluentqt.Toast.showOrUpdateToast(
                        bar, "gallery.action-feedback",
                        item.text().split(chr(9), 1)[0].replace("&", "") + " selected",
                        fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                        QMargins(16, 50, 16, 16),
                    ))
            """,
            imports="from PySide6.QtCore import QMargins\nfrom PySide6.QtGui import QAction, QIcon\nfrom PySide6.QtWidgets import QHBoxLayout, QWidget",
        )
    if key == ("command-palette", "command-palette-basic"):
        return focused(
            """
            layout = QVBoxLayout(window)
            location = fluentqt.Label("Current page: Home", window)
            palette = fluentqt.CommandPalette(window)
            palette.setPlaceholderText("Search pages...")
            palette.setDim(True)
            palette.setDimOpacity(0.12)
            actions = []
            for page in ("Home", "Inbox", "Documents", "Folders"):
                action = QAction(page, window)
                actions.append(action)
                action.triggered.connect(
                    lambda checked=False, name=page: location.setText(
                        f"Current page: {name}"
                    )
                )
            palette.addCommands(actions, "Navigation")
            open_button = fluentqt.Button("Search pages", window)
            open_button.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
            open_button.setIconGlyph(fluentqt.Typography.Icons.Search)
            open_button.clicked.connect(palette.open)
            layout.addWidget(open_button, 0, Qt.AlignmentFlag.AlignLeft)
            layout.addWidget(location)
            """,
            imports=(
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtGui import QAction\n"
                "from PySide6.QtWidgets import QVBoxLayout"
            ),
        )
    if key == ("command-palette", "command-palette-steps"):
        return focused(
            """
            layout = QVBoxLayout(window)
            open_button = fluentqt.Button("Choose export options", window)
            open_button.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
            result = fluentqt.Label("Choose a format and scope.", window)
            result.setTextColorRole(fluentqt.Label.TextColorRole.Primary)
            palette = fluentqt.CommandPalette(window)
            palette.setPlaceholderText("Search this step...")
            start = QAction("Export", window)
            palette.addCommand(start, "1/3 · Command")
            for fmt in ("CSV", "JSON"):
                option = QAction(fmt, window)
                palette.addSubcommand(start, option, "2/3 · Format")
                for scope in ("Current view", "All rows"):
                    choice = QAction(scope, window)
                    palette.addSubcommand(option, choice, "3/3 · Scope")
                    choice.triggered.connect(
                        lambda checked=False, label=fmt + " / " + scope: result.setText(label)
                    )
            open_button.clicked.connect(palette.open)
            layout.addWidget(open_button, 0, Qt.AlignmentFlag.AlignLeft)
            layout.addWidget(result)
            """,
            imports=(
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtGui import QAction\n"
                "from PySide6.QtWidgets import QVBoxLayout"
            ),
        )
    if key == ("command-palette", "command-palette-shared-actions"):
        return focused(
            """
            # Actions, menu and toolbar are in Full example.
            palette = fluentqt.CommandPalette(window)
            palette.setModal(True)
            palette.setPlaceholderText("Type a command or search…")
            for action in menu.actions():
                if not action.isSeparator():
                    palette.addCommand(action, "Navigation")
            # Update metadata without copying or taking ownership of actions.
            palette.addCommand(add, "Notes", ["new", "create"])
            palette.addCommand(clear, "Notes", ["delete", "remove"])
            palette.addCommand(details, "View", ["count", "properties"])
            palette.addCommand(sort, "View", ["order"])
            open_button.clicked.connect(palette.open)
            """
        )
    if key == ("command-palette", "command-palette-editing-context"):
        return focused(
            """
            editor = fluentqt.LineEdit(window)
            editor.setText("Review the release notes")
            editor.setAccessibleName("Text to edit")
            editor.setPlaceholderText("Type text or reset the sample")
            router = fluentqt.EditingCommandRouter(window)
            palette = fluentqt.CommandPalette(window)
            palette.setPlaceholderText("Search Copy, Cut, or Select All")
            palette.setEmptyText("No matching commands")
            palette.addCommand(
                router.action(fluentqt.EditingCommandRouter.Command.Copy), "Edit", ["copy"]
            )
            palette.addCommand(
                router.action(fluentqt.EditingCommandRouter.Command.Cut), "Edit", ["cut"]
            )
            palette.addCommand(
                router.action(fluentqt.EditingCommandRouter.Command.SelectAll), "Edit", ["select all"]
            )
            open_button = fluentqt.Button("Search editing commands", window)
            open_button.setFocusPolicy(Qt.FocusPolicy.NoFocus)
            def open_commands():
                editor.setFocus()
                if not editor.hasSelectedText():
                    editor.setSelection(0, min(6, len(editor.text())))
                palette.setQuery("")
                palette.setCurrentAction(palette.commands()[0])
                palette.open()
            open_button.clicked.connect(open_commands)
            editor.textChanged.connect(lambda text: open_button.setEnabled(bool(text)))
            reset = fluentqt.Button("Reset text", window)
            def reset_text():
                editor.setText("Review the release notes")
                editor.setFocus()
            reset.clicked.connect(reset_text)
            layout = QVBoxLayout(window)
            layout.addWidget(editor)
            buttons = QHBoxLayout()
            buttons.addWidget(open_button)
            buttons.addWidget(reset)
            buttons.addStretch()
            layout.addLayout(buttons)
            """,
            imports="from PySide6.QtCore import Qt\nfrom PySide6.QtWidgets import QHBoxLayout, QVBoxLayout",
        )
    if key == ("command-bar", "command-bar-editing-router"):
        return focused(
            """
            editor = fluentqt.LineEdit()
            editor.setText("Review the release notes before Friday")
            router = fluentqt.EditingCommandRouter(window)
            bar = fluentqt.CommandBar()
            bar.setAccessibleName("Editing commands")
            bar.setLabelPosition(
                fluentqt.CommandBar.LabelPosition.Right
            )
            bar.setBackgroundVisible(False)
            Command = fluentqt.EditingCommandRouter.Command

            def command_action(command, icon_path):
                action = router.action(command)
                action.setIcon(QIcon(icon_path))
                return action

            bar.addPrimaryAction(
                command_action(Command.Undo, ":/icons/undo.svg")
            )
            bar.addPrimaryAction(
                command_action(Command.Redo, ":/icons/redo.svg")
            )
            separator = QAction(bar)
            separator.setSeparator(True)
            bar.addPrimaryAction(separator)
            bar.addPrimaryAction(
                command_action(Command.Cut, ":/icons/cut.svg")
            )
            bar.addPrimaryAction(
                command_action(Command.Copy, ":/icons/copy.svg")
            )
            bar.addPrimaryAction(
                command_action(Command.Paste, ":/icons/paste.svg")
            )
            bar.addSecondaryAction(
                command_action(Command.Delete, ":/icons/delete.svg")
            )
            bar.addSecondaryAction(
                command_action(
                    Command.SelectAll, ":/icons/select-all.svg"
                )
            )

            select_text = fluentqt.Button("Select text")
            clear_selection = fluentqt.Button("Clear selection")
            read_only = fluentqt.Button("Read-only: Off")
            read_only.setCheckable(True)

            def select_all():
                editor.setFocus(Qt.FocusReason.OtherFocusReason)
                editor.selectAll()
                router.refresh()

            def deselect():
                editor.setFocus(Qt.FocusReason.OtherFocusReason)
                editor.deselect()
                router.refresh()

            def set_read_only(value):
                editor.setFocus(Qt.FocusReason.OtherFocusReason)
                editor.setReadOnly(value)
                editor.selectAll()
                router.refresh()

            select_text.clicked.connect(select_all)
            clear_selection.clicked.connect(deselect)
            read_only.toggled.connect(set_read_only)
            """,
            imports=(
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtGui import QAction, QIcon"
            ),
        )
    if key == ("command-bar-flyout", "command-bar-flyout-always-expanded"):
        return focused(
            """
            flyout = fluentqt.CommandBarFlyout()
            flyout.setAlwaysExpanded(True)
            copy_link = QAction(
                QIcon(":/icons/link.svg"), "Copy link", flyout
            )
            favorite = QAction(
                QIcon(":/icons/favorite.svg"), "Favorite", flyout
            )
            favorite.setCheckable(True)
            rename = QAction(
                QIcon(":/icons/edit.svg"), "Rename", flyout
            )
            properties = QAction(
                QIcon(":/icons/info.svg"), "Properties", flyout
            )
            flyout.addPrimaryAction(copy_link)
            flyout.addPrimaryAction(favorite)
            flyout.addSecondaryAction(rename)
            flyout.addSecondaryAction(properties)

            open_button = fluentqt.Button("Open actions")
            always_expanded = fluentqt.Button("Always expanded: On")
            open_button.clicked.connect(
                lambda: flyout.showAt(
                    open_button,
                    fluentqt.CommandBarFlyout.ShowMode.Transient,
                )
            )
            always_expanded.setCheckable(True)
            always_expanded.setChecked(True)
            always_expanded.toggled.connect(flyout.setAlwaysExpanded)
            for action in flyout.primaryActions() + flyout.secondaryActions():
                if action.isSeparator():
                    continue
                action.triggered.connect(lambda checked=False, item=action:
                    fluentqt.Toast.showOrUpdateToast(
                        open_button, "gallery.action-feedback",
                        item.text().split(chr(9), 1)[0].replace("&", "") + " selected",
                        fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                        QMargins(16, 50, 16, 16),
                    ))
            """,
            imports="from PySide6.QtCore import QMargins\nfrom PySide6.QtGui import QAction, QIcon",
        )
    if key == ("command-bar-flyout", "command-bar-flyout-show-modes"):
        return focused(
            """
            flyout = fluentqt.CommandBarFlyout()
            share_action = QAction("Share")
            save_action = QAction("Save")
            delete_action = QAction("Delete")
            resize_action = QAction("Resize")
            move_action = QAction("Move")
            flyout.addPrimaryAction(share_action)
            flyout.addPrimaryAction(save_action)
            flyout.addPrimaryAction(delete_action)
            flyout.addSecondaryAction(resize_action)
            flyout.addSecondaryAction(move_action)

            photo.clicked.connect(
                lambda: flyout.showAt(
                    photo, fluentqt.CommandBarFlyout.ShowMode.Transient
                )
            )
            photo.setContextMenuPolicy(Qt.ContextMenuPolicy.CustomContextMenu)
            photo.customContextMenuRequested.connect(
                lambda point: flyout.showAtPoint(
                    photo,
                    point,
                    fluentqt.CommandBarFlyout.ShowMode.Standard,
                )
            )
            for action in flyout.primaryActions() + flyout.secondaryActions():
                if action.isSeparator():
                    continue
                action.triggered.connect(lambda checked=False, item=action:
                    fluentqt.Toast.showOrUpdateToast(
                        photo, "gallery.action-feedback",
                        item.text().split(chr(9), 1)[0].replace("&", "") + " selected",
                        fluentqt.Toast.Informational, 2200, fluentqt.Toast.Top,
                        QMargins(16, 50, 16, 16),
                    ))
            """,
            imports="from PySide6.QtCore import QMargins\nfrom PySide6.QtCore import Qt\nfrom PySide6.QtGui import QAction",
        )
    return None
