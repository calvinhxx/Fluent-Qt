#pragma once

#include <FluentQt/FluentQt.h>
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
#include <FluentQt/WebBridge.h>
#else
#include <QScrollBar>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QtMath>
#endif
#include <QDialog>
#include <QFile>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QSvgRenderer>
#include <QVBoxLayout>

namespace fluent::gallery {

// A separate surface keeps the native browser out of scrolling and transformed Gallery cards.
class WebViewSample final : public QWidget {
public:
    enum class Mode { Page, Preview, Interactive };

    static QString journalHtml()
    {
        static const QString html = [] {
            QFile file(QStringLiteral(":/app/samples/webbridge/index.html"));
            return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
        }();
        return html;
    }

    // These markers belong to the bundled page. Never try to parse arbitrary HTML here.
    static QString journalPart(const QString& name)
    {
        const auto page = journalHtml();
        const auto begin = QStringLiteral("<!-- %1:begin -->").arg(name);
        const auto marker = page.indexOf(begin);
        if (marker < 0)
            return {};
        const auto start = marker + begin.size();
        const auto end = page.indexOf(QStringLiteral("<!-- %1:end -->").arg(name), start);
        return end > start ? page.mid(start, end - start).trimmed() : QString();
    }

private:
    static QImage journalCover(QSize size, int radius = 0)
    {
        QSvgRenderer svg(journalPart("cover").toUtf8());
        const auto source = svg.viewBoxF().size();
        if (!svg.isValid() || source.isEmpty())
            return {};
        if (size.height() <= 0)
            size.setHeight(qMax(1, qRound(size.width() * source.height() / source.width())));
        QImage result(size, QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        if (radius) {
            QPainterPath mask;
            mask.addRoundedRect(result.rect(), radius, radius);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setClipPath(mask);
        }
        QRectF target(QPointF(), source.scaled(size, Qt::KeepAspectRatioByExpanding));
        target.moveCenter(QRectF(result.rect()).center());
        svg.render(&painter, target);
        painter.end();
        return result;
    }

#ifndef FLUENT_QT_HAS_WEB_BRIDGE
public:
    // QTextDocument supports a subset of HTML. Keep the article and its anchors,
    // render its inline illustration once, and leave the page script to browsers.
    class JournalBrowser final : public QTextBrowser {
    public:
        JournalBrowser(const QImage& cover, QWidget* parent) : QTextBrowser(parent)
        {
            setOpenLinks(false);
            setOpenExternalLinks(false);
            m_article = journalPart("article");
            const auto svg = journalPart("cover");
            if (m_article.isEmpty() || svg.isEmpty() || !m_article.contains(svg) || cover.isNull()) {
                m_article = QStringLiteral("The journal is unavailable. Check the bundled index.html file.");
                return;
            }
            document()->addResource(QTextDocument::ImageResource, QUrl("fieldnotes:cover"), cover);
            m_heightPerWidth = qreal(cover.height()) / cover.width();
            m_article.replace(svg,
                QStringLiteral(
                    "<p style=\"line-height:100%\"><img src=\"fieldnotes:cover\" "
                    "alt=\"Sunrise on Cedar Ridge\"></p>"));
            connect(this, &QTextBrowser::anchorClicked, this, [this](const QUrl& link) {
                if (link == QUrl("#route") || link == QUrl("#packing") || link == QUrl("#top"))
                    scrollToAnchor(link.fragment());
            });
        }

        void display(const QColor& link, const QColor& secondary)
        {
            const int scroll = verticalScrollBar()->value();
            document()->setDefaultStyleSheet(QStringLiteral("a {color:%1} p, li {line-height:135%} .issue {color:%2}")
                    .arg(link.name(), secondary.name()));
            setHtml(m_article);
            m_cover = document()->find(QString(QChar::ObjectReplacementCharacter));
            fitCover();
            verticalScrollBar()->setValue(scroll);
        }

    protected:
        void resizeEvent(QResizeEvent* event) override
        {
            QTextBrowser::resizeEvent(event);
            fitCover();
        }

    private:
        void fitCover()
        {
            if (m_cover.isNull())
                return;
            auto image = m_cover.charFormat().toImageFormat();
            const auto width = qMax(1, viewport()->width() - 2 * qCeil(document()->documentMargin()));
            if (image.width() != width) {
                image.setWidth(width);
                image.setHeight(width * m_heightPerWidth);
                m_cover.setCharFormat(image);
            }
        }

        QString m_article;
        QTextCursor m_cover;
        qreal m_heightPerWidth = 0;
    };
#endif

public:
    explicit WebViewSample(Mode mode, QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(0, 0, 0, 0);
        const auto caption = mode == Mode::Page ? "Open journal"
            : mode == Mode::Preview
            ? "Open preview"
            : "Compare Qt and web";
        auto* open = new basicinput::Button(caption, this);
        open->setObjectName("openWebView");
        open->setFluentStyle(basicinput::Button::Accent);
        if (mode == Mode::Page) {
            row->setSpacing(16);
            m_cover = new QLabel(this);
            m_cover->setObjectName("webJournalCover");
            m_cover->setAccessibleName("Sunrise on Cedar Ridge");
            m_cover->setFixedSize(168, 96);
            static const auto thumbnail = journalCover({336, 192}, 16);
            auto picture = QPixmap::fromImage(thumbnail);
            picture.setDevicePixelRatio(2);
            m_cover->setPixmap(picture);
            row->addWidget(m_cover);
            auto* intro = new QVBoxLayout;
            intro->setSpacing(8);
            auto* title = new Label("A day above the clouds", this);
            title->setObjectName("webJournalTitle");
            title->setFluentTypography(Typography::FontRole::BodyStrong);
            title->setWordWrap(true);
            intro->addWidget(title);
            intro->addWidget(open, 0, Qt::AlignLeft);
            row->addLayout(intro, 1);
        } else {
            row->addWidget(open);
        }
        connect(open, &basicinput::Button::clicked, this, [this, mode] {
            if (m_window) {
                m_window->raise();
                m_window->activateWindow();
                return;
            }
            openWindow(mode);
        });
    }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        if (m_cover)
            m_cover->setVisible(width() >= 380);
    }

    void hideEvent(QHideEvent* event) override
    {
        if (m_window)
            m_window->close();
        QWidget::hideEvent(event);
    }

private:
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
    using PageView = webbridge::WebView;
#else
    using PageView = QTextBrowser;
#endif
    using Button = basicinput::Button;
    using Label = textfields::Label;

    void openWindow(Mode mode)
    {
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
        auto* window = new QDialog(this);
        window->setAttribute(Qt::WA_DeleteOnClose);
#else
        auto* window = new dialogs_flyouts::Dialog(this->window());
        window->setThemeSource(this);
        connect(window, &QDialog::finished, window, &QObject::deleteLater);
        connect(this, &QObject::destroyed, window, &QObject::deleteLater);
#endif
        m_window = window;
        window->setObjectName("webViewExampleWindow");
        window->resize(mode == Mode::Page ? QSize(800, 640) : QSize(640, 440));
        window->setWindowTitle(mode == Mode::Page ? "WebView · Fieldnotes"
                : mode == Mode::Preview
                ? "WebView · Static preview"
                : "WebView · Shared counter");
        auto* shell = new QVBoxLayout(window);
        shell->setContentsMargins(0, 0, 0, 0);
        auto* panel = new layout::Card(window);
        panel->setAppearance(layout::Card::Canvas);
        shell->addWidget(panel);
        auto* body = new QVBoxLayout(panel);
        body->setContentsMargins(20, 20, 20, 20);
        body->setSpacing(16);
        auto* status = new Label("Loading…", panel);
        status->setObjectName("webStatus");
        status->setWordWrap(true);
        status->setTextFormat(Qt::PlainText);
        status->setTextColorRole(Label::TextColorRole::Secondary);
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
        if (mode == Mode::Interactive)
            window->resize(640, 330);
        auto* fallback = new Label(mode == Mode::Page
                ? "Fieldnotes · A day above the clouds\nOpen the HTML tab to read the offline page."
                : mode == Mode::Preview
                ? "Release notes\nNew options in Display settings.\nTheme · Light or dark\nWeb zoom · 100%, 125%, 150%, 200%"
                : "The shared counter needs an active web view.",
            panel);
        fallback->setObjectName("webFallback");
        fallback->setTextFormat(Qt::PlainText);
        fallback->setWordWrap(true);
        auto* session = new webbridge::WebSession(window, window);
        QString error;
        auto* view = session->activate(&error) ? session->createView(panel) : nullptr;
        if (!view) {
            status->setText("WebBridge could not start. " + error);
            body->addWidget(fallback, 1);
            body->addWidget(status);
            window->show();
            return;
        }
#else
        // Render only the fixed Gallery document. No user HTML, JavaScript or external navigation.
        // Retain one full-resolution image only while the journal card is alive.
        if (mode == Mode::Page && m_readerCover.isNull())
            m_readerCover = journalCover({1440, 0});
        QTextBrowser* view = mode == Mode::Page ? new JournalBrowser(m_readerCover, panel) : new QTextBrowser(panel);
        view->setObjectName("webDocument");
        view->setOpenLinks(false);
        view->setOpenExternalLinks(false);
        view->setFrameShape(QFrame::NoFrame);
        // Let the card paint through the opening fade. An opaque viewport can leave a hole on the first frame.
        view->viewport()->setAutoFillBackground(false);
        view->document()->setDefaultFont(panel->themeFont().toQFont());
        if (mode == Mode::Preview)
            view->setHtml(previewHtml());
        else if (mode == Mode::Interactive)
            view->setProperty("counterValue", 0);
        status->setText("Qt rich text · No browser engine");
#endif
        view->setAccessibleName(mode == Mode::Page ? "Fieldnotes travel journal"
                : mode == Mode::Preview
                ? "Release notes"
                : "Web counter");
        view->setMinimumHeight(140);
        addDisplayControls(panel, body, view);
        if (mode == Mode::Interactive)
            addCounter(panel, body, view, status);
        body->addWidget(view, 1);
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
        fallback->hide();
        body->addWidget(fallback, 1);
        body->addWidget(status);
        connect(window, &QDialog::finished, session, [session] { session->deactivate(); });
        const auto showFallback = [view, fallback, status] {
            view->hide();
            fallback->show();
            status->setText("Unable to load this page. " + view->lastError());
        };
        connect(view, &PageView::statusChanged, status, [view, status, showFallback](PageView::Status state) {
            if (state == PageView::Status::Ready)
                status->setText(view->backendName() + " · Ready");
            else if (state == PageView::Status::Error)
                showFallback();
        });
        window->show();
        const auto markup = mode == Mode::Page ? journalPart("fluent")
            : mode == Mode::Preview
            ? previewHtml()
            : counterHtml();
        if (markup.isEmpty()) {
            view->hide();
            fallback->show();
            status->setText("The journal is unavailable. Check the bundled index.html file.");
            return;
        }
        const bool loaded = mode == Mode::Preview ? view->setPreviewHtml(markup) : view->setHtml(markup);
        if (!loaded)
            showFallback();
#else
        auto* close = new Button("Close", panel);
        close->setObjectName("webClose");
        connect(close, &Button::clicked, window, &QDialog::accept);
        body->addWidget(status);
        body->addWidget(close, 0, Qt::AlignRight);
        window->open();
#endif
    }

    static void addDisplayControls(layout::Card* panel, QVBoxLayout* body, PageView* view)
    {
        auto* row = new layout::FlexLayout;
        row->setWrap(layout::FlexLayout::Wrap::Wrap);
        row->setAlignItems(layout::FlexLayout::AlignItems::Center);
        row->setColumnGap(16);
        row->setRowGap(8);
        body->addLayout(row);
        auto* theme = new Button("Switch theme", panel);
        theme->setObjectName("webTheme");
        row->addWidget(theme);
        connect(theme, &Button::clicked, panel, [panel] {
            const auto next = panel->effectiveThemeUsesDarkAppearance() ? FluentElement::Light : FluentElement::Dark;
            panel->setProperty("fluentThemeOverride", int(next));
            panel->onThemeUpdated();
            for (auto* child : panel->findChildren<QWidget*>())
                if (auto* element = dynamic_cast<FluentElement*>(child))
                    element->onThemeUpdated();
        });
#ifndef FLUENT_QT_HAS_WEB_BRIDGE
        const auto updateColors = [panel, view] {
            const auto& colors = panel->themeColorsRef();
            auto palette = view->palette();
            palette.setColor(QPalette::Base, colors.bgCanvas);
            palette.setColor(QPalette::Text, colors.textPrimary);
            palette.setColor(QPalette::Link, colors.accentDefault);
            view->setPalette(palette);
            // QTextDocument resolves link colors when parsing the markup.
            const auto count = view->property("counterValue");
            if (auto* journal = dynamic_cast<JournalBrowser*>(view)) {
                journal->display(colors.accentDefault, colors.textSecondary);
            } else if (count.isValid()) {
                view->document()->setDefaultStyleSheet(
                    QStringLiteral("a { color: %1; }").arg(colors.accentDefault.name()));
                view->setHtml(counterDocument(count.toInt()));
            }
        };
        updateColors();
        connect(theme, &Button::clicked, view, updateColors);
#endif
        row->addWidget(new Label("Web zoom", panel));
        for (int percent : {100, 125, 150, 200}) {
            auto* option = new basicinput::RadioButton(QString::number(percent) + "%", panel);
            option->setAccessibleName("Web zoom " + option->text());
            option->setObjectName(QString("webZoom%1").arg(percent));
            option->setChecked(percent == 100);
            row->addWidget(option);
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
            option->setEnabled(false);
            connect(view, &PageView::statusChanged, option, [option](PageView::Status state) {
                option->setEnabled(state == PageView::Status::Ready);
            });
            connect(option, &basicinput::RadioButton::clicked, view, [view, percent] {
                view->setZoomFactor(percent / 100.0);
            });
#else
            connect(option, &basicinput::RadioButton::clicked, view, [panel, view, percent] {
                auto font = panel->themeFont().toQFont();
                font.setPixelSize(qRound(panel->themeFont().size * percent / 100.0));
                view->document()->setDefaultFont(font);
            });
#endif
        }
    }

    static void addCounter(QWidget* panel, QVBoxLayout* body, PageView* view, Label* status)
    {
        auto* card = new layout::Card(panel);
        card->setBorderVisible(true);
        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(17, 17, 17, 17);
        row->setSpacing(16);
        body->addWidget(card);
        auto* count = new Label("Qt · Checks 0", card);
        count->setMinimumWidth(120);
        count->setObjectName("qtCount");
        auto* add = new Button("Add one", card);
        add->setFixedWidth(96);
        add->setObjectName("qtIncrement");
        add->setFluentStyle(Button::Accent);
        row->addWidget(count);
        row->addWidget(add);
        row->addStretch();
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
        add->setEnabled(false);
        connect(view, &PageView::statusChanged, add, [add](PageView::Status state) {
            add->setEnabled(state == PageView::Status::Ready);
        });
        connect(add, &Button::clicked, view, [view, count, status, value = 0]() mutable {
            if (view->postMessage({{"count", value + 1}}))
                count->setText(QString("Qt · Checks %1").arg(++value));
            else
                status->setText("Message failed. " + view->lastError());
        });
        connect(view, &PageView::messageReceived, add, [add, view, status](const QJsonObject& message) {
            const auto action = message.value("action").toString();
            if (action == "increment")
                add->click();
            else if (action == "displayed")
                status->setText(
                    view->backendName() + QString(" · Confirmed count %1").arg(message.value("count").toInt()));
        });
#else
        connect(add, &Button::clicked, view, [view, count, status] {
            const int value = view->property("counterValue").toInt() + 1;
            view->setProperty("counterValue", value);
            count->setText(QString("Qt · Checks %1").arg(value));
            view->setHtml(counterDocument(value));
            status->setText(QString("Qt rich text · Displayed count %1").arg(value));
        });
        connect(view, &QTextBrowser::anchorClicked, add, [add](const QUrl& link) {
            if (link == QUrl("#increment"))
                add->click();
        });
#endif
    }

public:
    static QString previewHtml()
    {
        const auto table = QStringLiteral(R"html(<table width="100%" cellpadding="6">
  <thead><tr><th>Setting</th><th>Options</th></tr></thead>
  <tbody>
    <tr><td>Theme</td><td>Light or dark</td></tr>
    <tr><td>Web zoom</td><td>100%, 125%, 150%, 200%</td></tr>
  </tbody>
</table>)html");
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
        return QStringLiteral(R"html(<h2>Release notes</h2>
<p>New options in <a href="#display">Display settings</a>.</p>)html")
            + table
            + QStringLiteral(R"html(<script>document.body.textContent = "This script should never run."</script>)html");
#else
        return QStringLiteral("<h2>Release notes</h2><p>New options in Display settings.</p>") + table;
#endif
    }

#ifdef FLUENT_QT_HAS_WEB_BRIDGE
    static QString counterHtml()
    {
        return QStringLiteral(R"html(<style>
body { padding: 0; }
section > span { min-width: 120px; }
section {
  display: flex; flex-wrap: wrap; align-items: center; gap: var(--fluent-spacing);
  padding: var(--fluent-spacing); color: var(--fluent-text-primary);
  background: var(--fluent-surface); border: 1px solid var(--fluent-border);
  border-radius: var(--fluent-radius);
}
button {
  width: 96px;
  color: var(--fluent-on-accent); background: var(--fluent-accent);
  border-color: transparent;
}
</style>
<section>
  <span aria-live="polite">Web · Checks <span id="count">0</span></span>
  <button type="button" id="add">Add one</button>
</section>
<script>
document.getElementById('add').addEventListener('click', () => {
  window.fluent.postMessage({action: 'increment'});
});
window.addEventListener('fluentmessage', e => {
  document.getElementById('count').textContent = e.detail.count;
  window.fluent.postMessage({action: 'displayed', count: e.detail.count});
});
</script>)html");
    }
#else
    static QString counterHtml() { return counterDocument(0); }

private:
    static QString counterDocument(int value)
    {
        return QStringLiteral(R"html(<p>Page · Checks %1 &nbsp; <a href="#increment">Add one</a></p>)html").arg(value);
    }
#endif

private:
#ifndef FLUENT_QT_HAS_WEB_BRIDGE
    QImage m_readerCover;
#endif
    QLabel* m_cover = nullptr;
    QPointer<QDialog> m_window;
};

} // namespace fluent::gallery
