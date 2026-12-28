"""Focused teaching snippets for status-info, scrolling."""

from __future__ import annotations

from ._teaching import _source, focused


def display_source(route_id: str, sample_id: str) -> str | None:
    key = (route_id, sample_id)
    if key == ("image-viewer", "image-viewer-compare"):
        return _source("comparison = ImageComparison(landscape_pixmap)")
    if key == ("image-viewer", "image-viewer-review"):
        return _source(
            "from image_review import ImageReview\n\n"
            "review = ImageReview()\n"
            "# Store alert regions in image coordinates.\n"
            "# Draw with mapFromImage() and pick with mapToImage()."
        )
    if key == ("pips-pager", "pips-pager-flipview"):
        return focused(
            """
            flip_view = fluentqt.FlipView()
            flip_view.setShowPageIndicator(False)
            for page in pages:
                flip_view.addOwnedPage(page)

            pager = fluentqt.PipsPager()
            pager.setNumberOfPages(flip_view.pageCount())
            pager.setMaxVisiblePips(5)
            pager.selectedPageIndexChanged.connect(
                flip_view.setCurrentIndex
            )
            flip_view.currentIndexChanged.connect(
                pager.setSelectedPageIndex
            )
            """
        )
    if key == ("pips-pager", "pips-pager-orientation"):
        return focused(
            """
            pager = fluentqt.PipsPager()
            pager.setNumberOfPages(7)
            pager.setSelectedPageIndex(3)
            pager.setPreviousButtonVisibility(
                fluentqt.PipsPager.PipsPagerButtonVisibility.Visible
            )
            pager.setNextButtonVisibility(
                fluentqt.PipsPager.PipsPagerButtonVisibility.Visible
            )

            def apply_orientation(orientation):
                pager.setOrientation(orientation)
                pager.setFixedSize(pager.sizeHint())

            horizontal_button.clicked.connect(
                lambda: apply_orientation(Qt.Orientation.Horizontal)
            )
            vertical_button.clicked.connect(
                lambda: apply_orientation(Qt.Orientation.Vertical)
            )
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("annotated-scrollbar", "annotated-scrollbar-scrollview"):
        return focused(
            """
            scroll_view = fluentqt.ScrollView()
            scroll_view.setOwnedContentWidget(color_sections_content)
            scroll_view.setVerticalScrollBarVisibility(
                fluentqt.ScrollView.ScrollBarVisibility.Hidden
            )

            bar = fluentqt.AnnotatedScrollBar()
            bar.setLabels(
                [
                    fluentqt.AnnotatedScrollBarLabel("Azure", 0),
                    fluentqt.AnnotatedScrollBarLabel("Crimson", 900),
                    fluentqt.AnnotatedScrollBarLabel("Cyan", 2430),
                    fluentqt.AnnotatedScrollBarLabel("Fuchsia", 2700),
                    fluentqt.AnnotatedScrollBarLabel("Gold", 4770),
                ]
            )
            bar.setDetailLabelProvider(color_section_for_offset)
            bar.connectToScrollView(scroll_view)
            """
        )
    if key == ("scroll-view", "scroll-view-zoom-aware-content"):
        return focused(
            """
            class ZoomAwareCanvas(fluentqt.ScrollViewZoomAwareWidget):
                def scrollViewUnscaledSize(self):
                    return QSizeF(560, 360)

                def setScrollViewZoomFactor(self, factor):
                    self.resize(round(560 * factor), round(360 * factor))

            scroll_view = fluentqt.ScrollView()
            scroll_view.setZoomMode(
                fluentqt.ScrollView.ZoomMode.Enabled
            )
            scroll_view.setOwnedContentWidget(ZoomAwareCanvas())
            scroll_view.zoomTo(1.5, True)
            """,
            imports="from PySide6.QtCore import QSizeF",
        )
    if key == ("info-badge", "info-badge-custom-metrics"):
        return focused(
            """
            inbox_button = fluentqt.Button("Inbox")
            badge = fluentqt.InfoBadge(inbox_button)
            badge.setDisplayMode(
                fluentqt.InfoBadge.InfoBadgeDisplayMode.Icon
            )
            badge.setIconGlyph(fluentqt.Typography.Icons.Mail)
            badge.setCustomBackgroundColor(QColor("#C42B1C"))
            badge.setCustomTextColor(Qt.GlobalColor.white)
            badge.setBadgeHeight(18)
            badge.setIconGlyphSize(12)
            """,
            imports=(
                "from PySide6.QtCore import Qt\n"
                "from PySide6.QtGui import QColor"
            ),
        )
    if key == ("info-badge", "info-badge-accessibility"):
        return focused(
            """
            inbox = fluentqt.Button("Inbox")
            inbox.setAccessibleName("Inbox")
            badge = fluentqt.InfoBadge(inbox)
            badge.setDisplayMode(
                fluentqt.InfoBadge.InfoBadgeDisplayMode.Value
            )
            badge.setAccessibleName("Unread messages")
            badge.setValue(3)

            increment = fluentqt.Button("Increment")
            toggle = fluentqt.Button("Toggle badge")
            status = fluentqt.Label("Unread value: 3")

            def increment_value():
                badge.setValue(badge.value() + 1)
                status.setText(f"Unread value: {badge.value()}")

            def toggle_badge():
                show_badge = badge.isHidden()
                badge.setVisible(show_badge)
                status.setText(
                    "Badge visible" if show_badge else "Badge hidden"
                )

            increment.clicked.connect(increment_value)
            toggle.clicked.connect(toggle_badge)
            """
        )
    if key == ("info-bar", "info-bar-open-close"):
        return focused(
            """
            status = fluentqt.Label("Visible")
            open_button = fluentqt.Button("Show again")

            info_bar = fluentqt.InfoBar()
            info_bar.setTitle("Draft saved")
            info_bar.setMessage("You can safely leave this page.")
            info_bar.setIsClosable(True)

            def reopen():
                info_bar.setIsOpen(True)
                status.setText("Visible")

            open_button.clicked.connect(reopen)
            info_bar.closed.connect(
                lambda: status.setText("Dismissed")
            )
            """
        )
    if key == ("progress-bar", "progress-bar-determinate-value"):
        return focused(
            """
            progress_bar = fluentqt.ProgressBar()
            progress_bar.setRange(0, 100)
            progress_bar.setBarWidth(260)

            progress_box = fluentqt.NumberBox()
            progress_box.setHeader("Progress")
            progress_box.setRange(0, 100)
            progress_box.setSmallChange(1)
            progress_box.setLargeChange(10)
            progress_box.setDisplayPrecision(0)
            progress_box.setSpinButtonPlacementMode(
                fluentqt.NumberBox.SpinButtonPlacementMode.Inline
            )

            status = fluentqt.Label("Progress: 44%")
            status.setFixedWidth(124)

            def update_progress(value):
                progress_bar.setValue(
                    value if math.isfinite(value) else 0.0
                )
                status.setText(
                    f"Progress: {progress_bar.progressText()}%"
                )

            progress_box.valueChanged.connect(update_progress)
            progress_box.setValue(44)
            """,
            imports="import math",
        )
    if key == ("progress-ring", "progress-ring-determinate-value"):
        return focused(
            """
            ring = fluentqt.ProgressRing()
            ring.setIsIndeterminate(False)
            ring.setIsActive(True)
            ring.setRingSize(
                fluentqt.ProgressRing.ProgressRingSize.Large
            )
            ring.setBackgroundVisible(True)

            progress_box = fluentqt.NumberBox()
            progress_box.setHeader("Progress")
            progress_box.setRange(0, 100)
            progress_box.setSmallChange(1)
            progress_box.setLargeChange(10)
            progress_box.setDisplayPrecision(0)
            progress_box.setSpinButtonPlacementMode(
                fluentqt.NumberBox.SpinButtonPlacementMode.Inline
            )

            status = fluentqt.Label("Value: 44%")
            status.setFixedWidth(124)

            def update_progress(value):
                progress = int(value) if math.isfinite(value) else 0
                ring.setValue(progress)
                status.setText(f"Value: {progress}%")

            progress_box.valueChanged.connect(update_progress)
            progress_box.setValue(44)
            """,
            imports="import math",
        )
    if key == ("toast", "toast-action-lifecycle"):
        return focused(
            """
            retry = QAction("Retry")
            toast = fluentqt.Toast()
            toast.setAction(retry)
            toast.setPauseOnHoverEnabled(True)
            toast.setDuration(5000)

            show_toast = fluentqt.Button("Show actionable toast")
            status = fluentqt.Label("Ready")

            def present():
                toast.setMessage("Upload failed. Retry when ready.")
                toast.setSeverity(fluentqt.Toast.Severity.Error)
                toast.present(show_toast)
                status.setText("Toast open; hover pauses timeout")

            show_toast.clicked.connect(present)
            retry.triggered.connect(
                lambda: status.setText("Retry requested")
            )
            toast.dismissedWithReason.connect(
                lambda reason: status.setText(
                    f"Dismissed: {reason.name}"
                )
            )
            """,
            imports="from PySide6.QtGui import QAction",
        )
    if key == ("toast", "toast-update-key"):
        return focused(
            """
            advance = fluentqt.Button("Advance upload")
            status = fluentqt.Label("Progress: 0%")
            advance.setProperty("progress", 0)

            def advance_upload():
                current = int(advance.property("progress"))
                progress = 25 if current >= 100 else current + 25
                advance.setProperty("progress", progress)
                fluentqt.Toast.showOrUpdateToast(
                    advance,
                    "upload",
                    "Upload complete"
                    if progress == 100
                    else f"Uploading: {progress}%",
                    fluentqt.Toast.Severity.Success
                    if progress == 100
                    else fluentqt.Toast.Severity.Informational,
                    5000,
                    fluentqt.Toast.Placement.TopEnd,
                )
                status.setText(f"Progress: {progress}%")

            advance.clicked.connect(advance_upload)
            """
        )
    if key == ("toast", "toast-stacking"):
        return _source(
            "fluentqt.Toast.setMaximumVisible(3)",
            "",
            "fluentqt.Toast.showToast(",
            '    host, "Draft saved", fluentqt.Toast.Severity.Informational',
            ")",
            "fluentqt.Toast.showToast(",
            '    host, "Upload finished", fluentqt.Toast.Severity.Success',
            ")",
            "fluentqt.Toast.showToast(",
            "    host,",
            '    "Connection is unstable",',
            "    fluentqt.Toast.Severity.Warning,",
            "    2200,",
            "    fluentqt.Toast.Placement.TopEnd,",
            ")",
        )
    if key == ("info-badge", "info-badge-status-colors"):
        return _source(
            "success = fluentqt.InfoBadge()",
            "success.setDisplayMode(",
            "    fluentqt.InfoBadge.InfoBadgeDisplayMode.Value",
            ")",
            "success.setValue(5)",
            "success.setStatus(fluentqt.InfoBadge.InfoBadgeStatus.Success)",
            "",
            "critical = fluentqt.InfoBadge()",
            "critical.setDisplayMode(",
            "    fluentqt.InfoBadge.InfoBadgeDisplayMode.Value",
            ")",
            "critical.setValue(5)",
            "critical.setStatus(",
            "    fluentqt.InfoBadge.InfoBadgeStatus.Critical",
            ")",
        )
    if key == ("scroll-view", "scroll-view-scrollbar-policies"):
        return _source(
            "scroll_view = fluentqt.ScrollView()",
            "",
            "def apply_auto_bars():",
            "    scroll_view.setHorizontalScrollMode(",
            "        fluentqt.ScrollView.ScrollMode.Auto",
            "    )",
            "    scroll_view.setVerticalScrollMode(",
            "        fluentqt.ScrollView.ScrollMode.Auto",
            "    )",
            "    scroll_view.setHorizontalScrollBarVisibility(",
            "        fluentqt.ScrollView.ScrollBarVisibility.Auto",
            "    )",
            "    scroll_view.setVerticalScrollBarVisibility(",
            "        fluentqt.ScrollView.ScrollBarVisibility.Auto",
            "    )",
            "",
            "def apply_visible_bars():",
            "    scroll_view.setHorizontalScrollMode(",
            "        fluentqt.ScrollView.ScrollMode.Enabled",
            "    )",
            "    scroll_view.setVerticalScrollMode(",
            "        fluentqt.ScrollView.ScrollMode.Enabled",
            "    )",
            "    scroll_view.setHorizontalScrollBarVisibility(",
            "        fluentqt.ScrollView.ScrollBarVisibility.Visible",
            "    )",
            "    scroll_view.setVerticalScrollBarVisibility(",
            "        fluentqt.ScrollView.ScrollBarVisibility.Visible",
            "    )",
            "",
            "def apply_hidden_horizontal():",
            "    scroll_view.setHorizontalScrollMode(",
            "        fluentqt.ScrollView.ScrollMode.Enabled",
            "    )",
            "    scroll_view.setHorizontalScrollBarVisibility(",
            "        fluentqt.ScrollView.ScrollBarVisibility.Hidden",
            "    )",
            "",
            "def apply_vertical_disabled():",
            "    scroll_view.setVerticalScrollMode(",
            "        fluentqt.ScrollView.ScrollMode.Disabled",
            "    )",
            "    scroll_view.setVerticalScrollBarVisibility(",
            "        fluentqt.ScrollView.ScrollBarVisibility.Disabled",
            "    )",
        )
    if key == ("annotated-scrollbar", "annotated-scrollbar-basic"):
        return _source(
            "bar = fluentqt.AnnotatedScrollBar()",
            "bar.setRange(0, 960)",
            "bar.setPageStep(120)",
            "bar.setLabels([",
            '    fluentqt.AnnotatedScrollBarLabel("2023", 0, "October 2023"),',
            '    fluentqt.AnnotatedScrollBarLabel("2022", 120, "October 2022"),',
            '    fluentqt.AnnotatedScrollBarLabel("2021", 240, "October 2021"),',
            '    fluentqt.AnnotatedScrollBarLabel("2020", 360, "October 2020"),',
            '    fluentqt.AnnotatedScrollBarLabel("2019", 480, "October 2019"),',
            '    fluentqt.AnnotatedScrollBarLabel("2018", 600, "October 2018"),',
            '    fluentqt.AnnotatedScrollBarLabel("2017", 720, "October 2017"),',
            '    fluentqt.AnnotatedScrollBarLabel("2016", 840, "October 2016"),',
            '    fluentqt.AnnotatedScrollBarLabel("2015", 960, "October 2015"),',
            "])",
            "",
            "def detail_for_offset(offset):",
            "    year = 2023 - max(0, min(offset // 120, 8))",
            '    return f"October {year}"',
            "",
            "bar.setDetailLabelProvider(detail_for_offset)",
        )
    if key == ("annotated-scrollbar", "annotated-scrollbar-label-density"):
        return _source(
            "bar = fluentqt.AnnotatedScrollBar()",
            "bar.setRange(0, 1100)",
            "bar.setMinimumLabelSpacing(28)",
            "bar.setLabels(month_labels)",
            "",
            "height_slider = fluentqt.Slider(Qt.Orientation.Horizontal)",
            "height_slider.setRange(180, 360)",
            "height_slider.valueChanged.connect(bar.setFixedHeight)",
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("avatar", "avatar-initials-sizes"):
        return _source(
            'small = fluentqt.Avatar("Ada Lovelace")',
            "small.setAvatarSize(fluentqt.Avatar.AvatarSize.Small)",
            "",
            'medium = fluentqt.Avatar("Grace Hopper")',
            "medium.setAvatarSize(fluentqt.Avatar.AvatarSize.Medium)",
            "",
            'large = fluentqt.Avatar("Lin Chen")',
            "large.setAvatarSize(fluentqt.Avatar.AvatarSize.Large)",
            "",
            'extra_large = fluentqt.Avatar("Sam Rivera")',
            "extra_large.setAvatarSize(",
            "    fluentqt.Avatar.AvatarSize.ExtraLarge",
            ")",
        )
    if key == ("info-bar", "info-bar-action-layout"):
        return _source(
            'retry_button = fluentqt.Button("Retry")',
            "",
            "info_bar = fluentqt.InfoBar()",
            "info_bar.setSeverity(",
            "    fluentqt.InfoBar.InfoBarSeverity.Warning",
            ")",
            "info_bar.setSingleLine(False)",
            'info_bar.setTitle("Sync paused")',
            "info_bar.setMessage(",
            '    "Some files need attention before the next sync can finish."',
            ")",
            "info_bar.setActionWidget(retry_button)",
            "keep_info_bar_open(info_bar)",
        )
    if key == ("progress-ring", "progress-ring-status"):
        return _source(
            "running = fluentqt.ProgressRing()",
            "running.setIsIndeterminate(False)",
            "running.setIsActive(True)",
            "running.setRingSize(fluentqt.ProgressRing.ProgressRingSize.Large)",
            "running.setValue(65)",
            "running.setStatus(fluentqt.ProgressRing.ProgressRingStatus.Running)",
            "running.setBackgroundVisible(True)",
            "",
            "paused = fluentqt.ProgressRing()",
            "paused.setIsIndeterminate(False)",
            "paused.setIsActive(True)",
            "paused.setRingSize(fluentqt.ProgressRing.ProgressRingSize.Large)",
            "paused.setValue(65)",
            "paused.setStatus(fluentqt.ProgressRing.ProgressRingStatus.Paused)",
            "paused.setBackgroundVisible(True)",
            "",
            "error = fluentqt.ProgressRing()",
            "error.setIsIndeterminate(False)",
            "error.setIsActive(True)",
            "error.setRingSize(fluentqt.ProgressRing.ProgressRingSize.Large)",
            "error.setValue(65)",
            "error.setStatus(fluentqt.ProgressRing.ProgressRingStatus.Error)",
            "error.setBackgroundVisible(True)",
        )
    if key == ("tooltip", "tooltip-hover"):
        return focused(
            """
            subject = fluentqt.Label("Quarterly report and staffing forecast")
            subject.setFixedWidth(208)
            subject.setTextElideMode(Qt.TextElideMode.ElideRight)
            fluentqt.ToolTip.attach(
                subject, "Finance · Quarterly report and staffing forecast"
            )
            archive = fluentqt.Button("Archive")
            fluentqt.ToolTip.attach(
                archive, "Move the selected message to Archive",
                fluentqt.ToolTip.Placement.Below,
            )
            flag = fluentqt.Button("Flag")
            fluentqt.ToolTip.attach(
                flag, "Mark the message for follow-up",
                fluentqt.ToolTip.Placement.Below,
            )
            """,
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("tooltip", "tooltip-animation"):
        return _source(
            'button = fluentqt.Button("Instant tip")',
            "tooltip = fluentqt.ToolTip.attach(",
            '    button, "Animation disabled",',
            "    fluentqt.ToolTip.Placement.Above,",
            ")",
            "tooltip.setAnimationEnabled(False)",
        )
    if key == ("pips-pager", "pips-pager-button-visibility"):
        return _source(
            "def configure(pager, visibility):",
            "    pager.setNumberOfPages(7)",
            "    pager.setSelectedPageIndex(3)",
            "    pager.setPreviousButtonVisibility(visibility)",
            "    pager.setNextButtonVisibility(visibility)",
            "",
            "collapsed = fluentqt.PipsPager()",
            "configure(",
            "    collapsed,",
            "    fluentqt.PipsPager.PipsPagerButtonVisibility.Collapsed,",
            ")",
            "visible = fluentqt.PipsPager()",
            "configure(",
            "    visible,",
            "    fluentqt.PipsPager.PipsPagerButtonVisibility.Visible,",
            ")",
            "hover = fluentqt.PipsPager()",
            "configure(",
            "    hover,",
            "    fluentqt.PipsPager.PipsPagerButtonVisibility.VisibleOnPointerOver,",
            ")",
        )
    if key == ("scrollbar", "scrollbar-thickness"):
        return _source(
            "thin = fluentqt.ScrollBar(Qt.Orientation.Horizontal)",
            "thin.setRange(0, 1000)",
            "thin.setPageStep(100)",
            "thin.setValue(220)",
            "thin.setThickness(6)",
            "thin.setOpacity(1.0)",
            "",
            "standard = fluentqt.ScrollBar(Qt.Orientation.Horizontal)",
            "standard.setRange(0, 1000)",
            "standard.setPageStep(100)",
            "standard.setValue(420)",
            "standard.setThickness(7)",
            "standard.setOpacity(1.0)",
            "",
            "large = fluentqt.ScrollBar(Qt.Orientation.Horizontal)",
            "large.setRange(0, 1000)",
            "large.setPageStep(100)",
            "large.setValue(640)",
            "large.setThickness(24)",
            "large.setOpacity(1.0)",
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("scrollbar", "scrollbar-opacity"):
        return _source(
            "visible = fluentqt.ScrollBar(Qt.Orientation.Horizontal)",
            "visible.setRange(0, 1000)",
            "visible.setPageStep(100)",
            "visible.setValue(420)",
            "visible.setOpacity(1.0)",
            "",
            "subdued = fluentqt.ScrollBar(Qt.Orientation.Horizontal)",
            "subdued.setRange(0, 1000)",
            "subdued.setPageStep(100)",
            "subdued.setValue(420)",
            "subdued.setOpacity(0.45)",
            imports="from PySide6.QtCore import Qt",
        )
    if key == ("info-bar", "info-bar-severities"):
        return _source(
            "info = fluentqt.InfoBar()",
            "info.setSeverity(fluentqt.InfoBar.InfoBarSeverity.Informational)",
            'info.setTitle("Update available")',
            'info.setMessage("Version 3.2 is ready.")',
            "",
            "success = fluentqt.InfoBar()",
            "success.setSeverity(fluentqt.InfoBar.InfoBarSeverity.Success)",
            'success.setTitle("Saved")',
            'success.setMessage("All changes were saved.")',
            "",
            "warning = fluentqt.InfoBar()",
            "warning.setSeverity(fluentqt.InfoBar.InfoBarSeverity.Warning)",
            'warning.setTitle("Storage almost full")',
            'warning.setMessage("Clear space before syncing.")',
            "",
            "error = fluentqt.InfoBar()",
            "error.setSeverity(fluentqt.InfoBar.InfoBarSeverity.Error)",
            'error.setTitle("Upload failed")',
            'error.setMessage("The document could not be saved.")',
        )
    if key == ("shimmer", "shimmer-templates"):
        return _source(
            "image = fluentqt.Shimmer()",
            "image.setShimmerTemplate(",
            "    fluentqt.Shimmer.ShimmerTemplate.ImageCard",
            ")",
            "image.setFixedSize(136, 84)",
            "",
            "avatar_row = fluentqt.Shimmer()",
            "avatar_row.setShimmerTemplate(",
            "    fluentqt.Shimmer.ShimmerTemplate.AvatarTextRow",
            ")",
            "avatar_row.setFixedSize(168, 56)",
            "",
            "text = fluentqt.Shimmer()",
            "text.setShimmerTemplate(",
            "    fluentqt.Shimmer.ShimmerTemplate.TextBlock",
            ")",
            "text.setFixedSize(176, 72)",
        )
    if key == ("toast", "toast-severity"):
        return _source(
            "toast = fluentqt.Toast()",
            "toast.setDuration(2200)",
            "",
            'info_button = fluentqt.Button("Info")',
            "def show_info():",
            '    toast.setMessage("Draft saved locally")',
            "    toast.setSeverity(fluentqt.Toast.Severity.Informational)",
            "    toast.present(info_button)",
            "info_button.clicked.connect(show_info)",
            "",
            'success_button = fluentqt.Button("Success")',
            "def show_success():",
            '    toast.setMessage("Changes published")',
            "    toast.setSeverity(fluentqt.Toast.Severity.Success)",
            "    toast.present(success_button)",
            "success_button.clicked.connect(show_success)",
            "",
            'warning_button = fluentqt.Button("Warning")',
            "def show_warning():",
            '    toast.setMessage("Connection is unstable")',
            "    toast.setSeverity(fluentqt.Toast.Severity.Warning)",
            "    toast.present(warning_button)",
            "warning_button.clicked.connect(show_warning)",
            "",
            'error_button = fluentqt.Button("Error")',
            "def show_error():",
            '    toast.setMessage("Upload could not finish")',
            "    toast.setSeverity(fluentqt.Toast.Severity.Error)",
            "    toast.present(error_button)",
            "error_button.clicked.connect(show_error)",
        )
    if key == ("toast", "toast-title-placement"):
        return _source(
            "toast = fluentqt.Toast()",
            'toast.setTitle("Sync complete")',
            'toast.setMessage("12 files are now available offline.")',
            "toast.setSeverity(fluentqt.Toast.Severity.Success)",
            "toast.setDuration(2600)",
            "",
            "def present(button, placement):",
            "    toast.setPlacement(placement)",
            "    toast.present(button)",
            "",
            'top_start = fluentqt.Button("Top start")',
            "top_start.clicked.connect(",
            "    lambda: present(top_start, fluentqt.Toast.Placement.TopStart)",
            ")",
            'top = fluentqt.Button("Top")',
            "top.clicked.connect(",
            "    lambda: present(top, fluentqt.Toast.Placement.Top)",
            ")",
            'top_end = fluentqt.Button("Top end")',
            "top_end.clicked.connect(",
            "    lambda: present(top_end, fluentqt.Toast.Placement.TopEnd)",
            ")",
            'bottom_start = fluentqt.Button("Bottom start")',
            "bottom_start.clicked.connect(",
            "    lambda: present(",
            "        bottom_start, fluentqt.Toast.Placement.BottomStart",
            "    )",
            ")",
            'bottom = fluentqt.Button("Bottom")',
            "bottom.clicked.connect(",
            "    lambda: present(bottom, fluentqt.Toast.Placement.Bottom)",
            ")",
            'bottom_end = fluentqt.Button("Bottom end")',
            "bottom_end.clicked.connect(",
            "    lambda: present(",
            "        bottom_end, fluentqt.Toast.Placement.BottomEnd",
            "    )",
            ")",
        )
    return None
