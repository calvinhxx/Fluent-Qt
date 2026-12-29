"""Portable WebBridge cards. Qt renders only the fixed Gallery documents."""

from pathlib import Path
from textwrap import dedent

from .native_samples import register_source_samples
from .native_source_files import complete_sample_source_files


_TABLE = """<h2>Release notes</h2><p>New options in Display settings.</p>
<table width="100%" cellpadding="6">
  <thead><tr><th>Setting</th><th>Options</th></tr></thead>
  <tbody>
    <tr><td>Theme</td><td>Light or dark</td></tr>
    <tr><td>Web zoom</td><td>100%, 125%, 150%, 200%</td></tr>
  </tbody>
</table>"""
_COUNTER = '<p>Page · Checks {value} &nbsp; <a href="#increment">Add one</a></p>'


def _journal_html():
    page = Path(__file__).with_name("assets") / "webbridge/index.html"
    if not page.is_file():
        # Source checkouts keep the canonical page with the C++ samples.
        page = Path(__file__).resolve().parents[5] / "app/view/widgets/samples/webbridge/index.html"
    return page.read_text(encoding="utf-8") if page.is_file() else ""


_PAGES = {
    "web-view-page": ("index.html", _journal_html()),
    "web-view-preview": ("preview.html", _TABLE),
    "web-view-controls": ("counter.html", _COUNTER),
}


def display_source(route_id, sample_id):
    if sample_id == "web-view-page":
        return dedent('''\
            from pathlib import Path
            from PySide6.QtCore import QUrl
            from PySide6.QtWidgets import QTextBrowser

            # Save the HTML tab beside this file. The full example also fits the cover.
            page = Path(__file__).with_name("index.html").read_text(encoding="utf-8")
            view = QTextBrowser()
            view.setOpenLinks(False)
            view.setOpenExternalLinks(False)

            def jump(link):
                if link in (QUrl("#top"), QUrl("#route"), QUrl("#packing")):
                    view.scrollToAnchor(link.fragment())

            view.anchorClicked.connect(jump)
            _, _, article = page.partition("<!-- article:begin -->")
            article, end, _ = article.partition("<!-- article:end -->")
            if end:
                view.setHtml(article)
        ''')
    if sample_id == "web-view-preview":
        return dedent('''\
            from PySide6.QtWidgets import QTextBrowser

            # Only display this fixed document. QTextBrowser does not run scripts.
            view = QTextBrowser()
            view.setOpenLinks(False)
            view.setOpenExternalLinks(False)
        ''') + 'view.setHtml("""' + _TABLE + '""")\n'
    return dedent('''\
        from PySide6.QtCore import QUrl
        from PySide6.QtWidgets import QTextBrowser

        # The page uses a local action link. No JavaScript engine is involved.
        view = QTextBrowser()
        view.setOpenLinks(False)
        view.setOpenExternalLinks(False)
        view.setProperty("counterValue", 0)
        view.setHtml('@ZERO@')
        add = fluentqt.Button("Add one")
        count = fluentqt.Label("Qt · Checks 0")

        def increment():
            value = view.property("counterValue") + 1
            view.setProperty("counterValue", value)
            count.setText(f"Qt · Checks {value}")
            page = f'@COUNTER@'
            view.setHtml(page)

        def on_link(link):
            if link == QUrl("#increment"):
                add.click()

        add.clicked.connect(increment)
        view.anchorClicked.connect(on_link)
    ''').replace("@ZERO@", _COUNTER.format(value=0)).replace("@COUNTER@", _COUNTER)


def web_source_files(result):
    filename, html = _PAGES[result.sample_id]
    files = complete_sample_source_files(result, "web_preview.py")
    files[0]["code"] = files[0]["code"].replace(
        "html = " + repr(html),
        f'html = Path(__file__).with_name("{filename}").read_text(encoding="utf-8")',
    )
    files.append({"name": filename, "language": "html", "code": html, "usage_snippet": ""})
    return files


_HOST = dedent('''\
    import fluentqt
    from pathlib import Path
    from PySide6.QtCore import QSize, Qt
    from PySide6.QtGui import QPalette
    from PySide6.QtWidgets import QFrame, QHBoxLayout, QTextBrowser, QVBoxLayout, QWidget

    # Only display the fixed Gallery page. No scripts or external links.
    class WebPreview(QWidget):
        dialog = None
        dialog_size = QSize(640, 440)

        def __init__(self, parent=None):
            super().__init__(parent)
            row = QHBoxLayout(self)
            row.setContentsMargins(0, 0, 0, 0)
            row.setAlignment(Qt.AlignLeft | Qt.AlignVCenter)
            button = fluentqt.Button(self.button_title, self)
            button.setObjectName("openWebView")
            button.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
            self.add_button(row, button)
            button.clicked.connect(self.open_window)

        def add_button(self, row, button):
            row.addWidget(button)

        def create_reader(self, canvas):
            return QTextBrowser(canvas)

        def add_actions(self, canvas, body, view, status):
            pass

        def hideEvent(self, event):
            if self.dialog is not None:
                self.dialog.close()
            super().hideEvent(event)

        def finished(self):
            self.dialog = None

        def open_window(self):
            if self.dialog is not None:
                self.dialog.raise_()
                self.dialog.activateWindow()
                return
            window = fluentqt.Dialog(self.window())
            self.dialog = window
            window.setObjectName("webViewExampleWindow")
            window.setThemeSource(self)
            window.finished.connect(self.finished)
            window.finished.connect(window.deleteLater)
            self.destroyed.connect(window.deleteLater)
            window.setWindowTitle("WebView · " + self.title)
            window.resize(self.dialog_size)
            shell = QVBoxLayout(window)
            shell.setContentsMargins(0, 0, 0, 0)
            canvas = fluentqt.Card(window)
            canvas.setAppearance(fluentqt.Card.Appearance.Canvas)
            shell.addWidget(canvas)
            body = QVBoxLayout(canvas)
            body.setContentsMargins(20, 20, 20, 20)
            body.setSpacing(16)
            status = fluentqt.Label("Loading…", canvas)
            status.setObjectName("webStatus")
            status.setTextColorRole(fluentqt.Label.TextColorRole.Secondary)
            status.setWordWrap(True)
            status.setTextFormat(Qt.PlainText)
            view = self.create_reader(canvas)
            view.setObjectName("webDocument")
            view.setOpenLinks(False)
            view.setOpenExternalLinks(False)
            view.setFrameShape(QFrame.NoFrame)
            view.viewport().setAutoFillBackground(False)
            view.setAccessibleName(self.accessible_name)
            view.setMinimumHeight(140)
            controls = fluentqt.FlexLayout()
            controls.setWrap(fluentqt.FlexLayout.Wrap.Wrap)
            controls.setAlignItems(fluentqt.FlexLayout.AlignItems.Center)
            controls.setColumnGap(16)
            controls.setRowGap(8)
            body.addLayout(controls)
            theme = fluentqt.Button("Switch theme", canvas)
            theme.setObjectName("webTheme")
            controls.addWidget(theme)

            def apply_colors():
                colors = fluentqt.widget_theme_tokens(canvas).colors
                palette = view.palette()
                palette.setColor(QPalette.Base, colors.bgCanvas)
                palette.setColor(QPalette.Text, colors.textPrimary)
                palette.setColor(QPalette.Link, colors.accentDefault)
                view.setPalette(palette)
                self.render(view, colors)

            def switch_theme():
                dark = fluentqt.theme_uses_dark_appearance(fluentqt.Theme(fluentqt.widget_theme_tokens(canvas).theme))
                canvas.setProperty("fluentThemeOverride", int(fluentqt.Theme.Light if dark else fluentqt.Theme.Dark))
                canvas.onThemeUpdated()
                for child in canvas.findChildren(QWidget):
                    if hasattr(child, "onThemeUpdated"):
                        child.onThemeUpdated()
                apply_colors()

            def zoom(percent):
                font = fluentqt.font_for_role(fluentqt.FontRole.Body, canvas)
                font.setPixelSize((font.pixelSize() * percent + 50) // 100)
                view.document().setDefaultFont(font)

            theme.clicked.connect(switch_theme)
            apply_colors()
            controls.addWidget(fluentqt.Label("Web zoom", canvas))
            for percent in (100, 125, 150, 200):
                option = fluentqt.RadioButton(f"{percent}%", canvas)
                option.setAccessibleName("Web zoom " + option.text())
                option.setObjectName(f"webZoom{percent}")
                option.setChecked(percent == 100)
                controls.addWidget(option)
                option.clicked.connect(lambda checked=False, scale=percent: zoom(scale))
            zoom(100)

            self.add_actions(canvas, body, view, status)
            body.addWidget(view, 1)
            status.setText("Qt rich text · No browser engine")
            body.addWidget(status)
            close = fluentqt.Button("Close", canvas)
            close.setObjectName("webClose")
            close.clicked.connect(window.accept)
            body.addWidget(close, 0, Qt.AlignRight)
            window.open()

''')

_TABLE_PREVIEW = dedent('''\
    class Preview(WebPreview):
        title = "Static preview"
        button_title = "Open preview"
        accessible_name = "Release notes"

        def render(self, view, colors):
            view.setHtml(html)
''')

_JOURNAL_PREVIEW = dedent('''\
    from PySide6.QtCore import QPointF, QRectF, QUrl
    from PySide6.QtGui import QImage, QPainter, QPainterPath, QPixmap, QTextDocument
    from PySide6.QtSvg import QSvgRenderer
    from PySide6.QtWidgets import QLabel

    def section(name):
        _, _, value = html.partition(f"<!-- {name}:begin -->")
        value, end, _ = value.partition(f"<!-- {name}:end -->")
        return value.strip() if end else ""

    def journal_cover(size, radius=0):
        svg = QSvgRenderer(section("cover").encode("utf-8"))
        source = svg.viewBoxF().size()
        if not svg.isValid() or source.isEmpty():
            return QImage()
        if size.height() <= 0:
            size.setHeight(max(1, round(size.width() * source.height() / source.width())))
        image = QImage(size, QImage.Format_ARGB32_Premultiplied)
        image.fill(Qt.transparent)
        painter = QPainter(image)
        if radius:
            mask = QPainterPath()
            mask.addRoundedRect(QRectF(image.rect()), radius, radius)
            painter.setRenderHint(QPainter.Antialiasing)
            painter.setClipPath(mask)
        target = QRectF(QPointF(), source.scaled(size, Qt.KeepAspectRatioByExpanding))
        target.moveCenter(QRectF(image.rect()).center())
        svg.render(painter, target)
        painter.end()
        return image

    class Journal(QTextBrowser):
        def __init__(self, cover, parent):
            super().__init__(parent)
            self.article = section("article")
            svg = section("cover")
            if not svg or svg not in self.article or cover.isNull():
                self.article = "The journal is unavailable. Check the bundled index.html file."
                return
            self.document().addResource(QTextDocument.ImageResource, QUrl("fieldnotes:cover"), cover)
            self.height_per_width = cover.height() / cover.width()
            self.article = self.article.replace(
                svg, '<p style="line-height:100%"><img src="fieldnotes:cover" alt="Sunrise on Cedar Ridge"></p>'
            )
            self.anchorClicked.connect(self.jump)

        def jump(self, link):
            if link in (QUrl("#top"), QUrl("#route"), QUrl("#packing")):
                self.scrollToAnchor(link.fragment())

        def display(self, link, secondary):
            scroll = self.verticalScrollBar().value()
            self.document().setDefaultStyleSheet(
                "a {color: " + link.name() + ";}"
                "p, li {line-height: 135%;}"
                ".issue {color: " + secondary.name() + ";}"
            )
            self.setHtml(self.article)
            self.cover = self.document().find(chr(0xfffc))
            self.fit_cover()
            self.verticalScrollBar().setValue(scroll)

        def resizeEvent(self, event):
            super().resizeEvent(event)
            self.fit_cover()

        def fit_cover(self):
            if not hasattr(self, "cover") or self.cover.isNull():
                return
            image = self.cover.charFormat().toImageFormat()
            width = max(1, self.viewport().width() - 2 * self.document().documentMargin())
            if image.width() != width:
                image.setWidth(width)
                image.setHeight(width * self.height_per_width)
                self.cover.setCharFormat(image)

    class Preview(WebPreview):
        title = "Fieldnotes"
        button_title = "Open journal"
        accessible_name = "Fieldnotes travel journal"
        dialog_size = QSize(800, 640)
        reader_cover = None

        def add_button(self, row, button):
            row.setSpacing(16)
            self.photo = QLabel(self)
            self.photo.setObjectName("webJournalCover")
            self.photo.setAccessibleName("Sunrise on Cedar Ridge")
            self.photo.setFixedSize(168, 96)
            picture = QPixmap.fromImage(journal_cover(QSize(336, 192), 16))
            picture.setDevicePixelRatio(2)
            self.photo.setPixmap(picture)
            row.addWidget(self.photo)
            details = QVBoxLayout()
            details.setSpacing(8)
            heading = fluentqt.Label("A day above the clouds", self)
            heading.setObjectName("webJournalTitle")
            heading.setFluentTypography(fluentqt.FontRole.BodyStrong)
            heading.setWordWrap(True)
            details.addWidget(heading)
            details.addWidget(button, 0, Qt.AlignLeft)
            row.addLayout(details, 1)

        def resizeEvent(self, event):
            super().resizeEvent(event)
            self.photo.setVisible(self.width() >= 380)

        def create_reader(self, canvas):
            if self.reader_cover is None:
                self.reader_cover = journal_cover(QSize(1440, 0))
            return Journal(self.reader_cover, canvas)

        def render(self, view, colors):
            view.display(colors.accentDefault, colors.textSecondary)
''')

_COUNTER_PREVIEW = dedent('''\
    from PySide6.QtCore import QUrl

    class Preview(WebPreview):
        title = "Shared counter"
        button_title = "Compare Qt and web"
        accessible_name = "Web counter"

        def render(self, view, colors):
            value = view.property("counterValue")
            if value is None:
                value = 0
                view.setProperty("counterValue", value)
            view.document().setDefaultStyleSheet("a {color: " + colors.accentDefault.name() + ";}")
            view.setHtml(html.format(value=value))

        def add_actions(self, canvas, body, view, status):
            card = fluentqt.Card(canvas)
            card.setBorderVisible(True)
            row = QHBoxLayout(card)
            row.setContentsMargins(17, 17, 17, 17)
            row.setSpacing(16)
            count = fluentqt.Label("Qt · Checks 0", card)
            count.setMinimumWidth(120)
            count.setObjectName("qtCount")
            add = fluentqt.Button("Add one", card)
            add.setObjectName("qtIncrement")
            add.setFixedWidth(96)
            add.setFluentStyle(fluentqt.Button.ButtonStyle.Accent)
            row.addWidget(count)
            row.addWidget(add)
            row.addStretch()
            body.addWidget(card)

            def increment():
                value = view.property("counterValue") + 1
                view.setProperty("counterValue", value)
                count.setText(f"Qt · Checks {value}")
                view.setHtml(html.format(value=value))
                status.setText(f"Qt rich text · Displayed count {value}")

            def on_link(link):
                if link == QUrl("#increment"):
                    add.click()

            add.clicked.connect(increment)
            view.anchorClicked.connect(on_link)
''')

_PREVIEWS = {
    "web-view-page": _JOURNAL_PREVIEW,
    "web-view-preview": _TABLE_PREVIEW,
    "web-view-controls": _COUNTER_PREVIEW,
}

_ENTRY = dedent('''\
    panel = Preview(globals().get("gallery_parent"))
    if __name__ == "__main__":
        panel.resize(760, 560)
''')

register_source_samples(
    "web-view",
    ("QTextBrowser",),
    {
        sample_id: ("panel", _HOST + _PREVIEWS[sample_id] + f"\nhtml = {html!r}\n" + _ENTRY)
        for sample_id, (_, html) in _PAGES.items()
    },
)
