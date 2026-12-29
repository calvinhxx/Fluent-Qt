#include "WebBridgeSamples.h"
#include "SampleBuilders.h"
#include "WebViewSample.h"
#include "support/logging/Log.h"

#include <QFile>

namespace fluent::gallery {
namespace {
using samples::makeSample;

GallerySample withExample(GallerySample sample, const QString& usage, const QString& fileName, const QString& html)
{
    sample.usageSnippet = usage;
    sample.sourceFiles = {{QStringLiteral("WebViewSample.h"), QStringLiteral("cpp"), sample.codeSnippet, usage},
        {fileName, QStringLiteral("html"), html, {}}};
    return sample;
}

QVector<GallerySample> webViewSamples()
{
    QFile source(QStringLiteral(":/app/samples/WebViewSample.h"));
    if (!source.open(QIODevice::ReadOnly))
        LOG_WARN(QStringLiteral("Could not read WebViewSample.h from Gallery resources"));
    const QString example = QString::fromUtf8(source.readAll());
    return {
        withExample(
            makeSample(
                QStringLiteral("web-view-page"), QStringLiteral("Explore a travel journal"),
                QStringLiteral("Open Fieldnotes, jump to a chapter and try another theme or zoom level. "
                               "The HTML tab contains the complete offline page."),
                example, [](QWidget* parent) { return new WebViewSample(WebViewSample::Mode::Page, parent); }, true),
            QStringLiteral(R"cpp(#ifdef FLUENT_QT_HAS_WEB_BRIDGE
#include <FluentQt/WebBridge.h>
#include <QFile>
#include <QVBoxLayout>

// Bundle the trusted HTML tab as :/index.html. WebView supplies the document shell.
void showJournal(QWidget* panel, QVBoxLayout* layout)
{
    QFile file(":/index.html");
    if (!file.open(QIODevice::ReadOnly))
        return;
    const auto page = QString::fromUtf8(file.readAll());
    const QString marker = "<!-- fluent:begin -->";
    const auto begin = page.indexOf(marker);
    const auto start = begin + marker.size();
    const auto end = page.indexOf("<!-- fluent:end -->", start);
    if (begin < 0 || end <= start)
        return;
    auto* session = new fluent::webbridge::WebSession(panel, panel);
    if (auto* view = session->activate() ? session->createView(panel) : nullptr) {
        layout->addWidget(view);
        view->setHtml(page.mid(start, end - start).trimmed());
    }
}
#else
#include <QTextBrowser>
#include <QVBoxLayout>

void showJournal(QWidget* panel, QVBoxLayout* layout, const QString& page)
{
    // Read the HTML tab as page. Full example also fits the cover to the viewport.
    auto* view = new QTextBrowser(panel);
    view->setOpenLinks(false);
    view->setOpenExternalLinks(false);
    const QString marker = "<!-- article:begin -->";
    const auto begin = page.indexOf(marker);
    const auto start = begin + marker.size();
    const auto end = page.indexOf("<!-- article:end -->", start);
    if (begin >= 0 && end > start)
        view->setHtml(page.mid(start, end - start));
    QObject::connect(view, &QTextBrowser::anchorClicked, view, [view](const QUrl& link) {
        if (link == QUrl("#route") || link == QUrl("#packing") || link == QUrl("#top"))
            view->scrollToAnchor(link.fragment());
    });
    layout->addWidget(view);
}
#endif)cpp"),
            QStringLiteral("index.html"), WebViewSample::journalHtml()),
        withExample(
            makeSample(QStringLiteral("web-view-preview"), QStringLiteral("Preview a table in release notes"),
                QStringLiteral("Read a table without running scripts or following links. Switch themes or zoom in."),
                example, [](QWidget* parent) { return new WebViewSample(WebViewSample::Mode::Preview, parent); }),
            QStringLiteral(R"cpp(#ifdef FLUENT_QT_HAS_WEB_BRIDGE
#include <FluentQt/WebBridge.h>
#include <QVBoxLayout>

// Pass the HTML tab as markup. Preview mode drops scripts and links.
void previewNotes(QWidget* panel, QVBoxLayout* layout, const QString& markup)
{
    auto* session = new fluent::webbridge::WebSession(panel, panel);
    if (auto* view = session->activate() ? session->createView(panel) : nullptr) {
        layout->addWidget(view);
        view->setPreviewHtml(markup);
    }
}
#else
#include <QTextBrowser>
#include <QVBoxLayout>

void previewNotes(QWidget* panel, QVBoxLayout* layout, const QString& markup)
{
    // Use only the built-in markup from the portable HTML tab.
    auto* view = new QTextBrowser(panel);
    view->setOpenLinks(false);
    view->setOpenExternalLinks(false);
    view->setHtml(markup);
    layout->addWidget(view);
}
#endif)cpp"),
            QStringLiteral("preview.html"), WebViewSample::previewHtml()),
        withExample(
            makeSample(QStringLiteral("web-view-controls"), QStringLiteral("Share a counter with a trusted page"),
                QStringLiteral("Select Add one on either side. Both counters update together. "
                               "Change the theme or zoom the page independently."),
                example, [](QWidget* parent) { return new WebViewSample(WebViewSample::Mode::Interactive, parent); }),
            QStringLiteral(R"cpp(#ifdef FLUENT_QT_HAS_WEB_BRIDGE
#include <FluentQt/BasicInput.h>
#include <FluentQt/TextFields.h>
#include <FluentQt/WebBridge.h>
#include <QPointer>

// Use an active session's view and the trusted counter fragment from the HTML tab.
void linkCounter(fluent::webbridge::WebView* view, fluent::basicinput::Button* add,
                 fluent::textfields::Label* count, const QString& trustedBody)
{
    using WebView = fluent::webbridge::WebView;
    add->setEnabled(false);
    QObject::connect(view, &WebView::statusChanged, add, [add](WebView::Status state) {
        add->setEnabled(state == WebView::Status::Ready);
    });
    QPointer<fluent::textfields::Label> label(count);
    QObject::connect(add, &fluent::basicinput::Button::clicked, view, [view, label, value = 0]() mutable {
        if (view->postMessage({{"count", value + 1}}) && label)
            label->setText(QString("Qt · Checks %1").arg(++value));
    });
    QObject::connect(view, &WebView::messageReceived, add, [add](const QJsonObject& message) {
        if (message.value("action").toString() == "increment")
            add->click();
    });
    view->setHtml(trustedBody);
}
#else
#include <FluentQt/BasicInput.h>
#include <FluentQt/TextFields.h>
#include <QTextBrowser>

void linkCounter(QTextBrowser* view, fluent::basicinput::Button* add, fluent::textfields::Label* count)
{
    // Both controls update the same Qt rich text counter without running scripts.
    QObject::connect(add, &fluent::basicinput::Button::clicked, view, [view, count, value = 0]() mutable {
        count->setText(QString("Qt · Checks %1").arg(++value));
        view->setHtml(QString("<p>Page · Checks %1 &nbsp; <a href='#increment'>Add one</a></p>").arg(value));
    });
    QObject::connect(view, &QTextBrowser::anchorClicked, add, [add](const QUrl& link) {
        if (link == QUrl("#increment"))
            add->click();
    });
}
#endif)cpp"),
            QStringLiteral("counter.html"), WebViewSample::counterHtml())};
}
} // namespace

QVector<GallerySample> webBridgeSamples(const QString& routeId)
{
    if (routeId == QStringLiteral("web-view"))
        return webViewSamples();
    return {};
}
} // namespace fluent::gallery
