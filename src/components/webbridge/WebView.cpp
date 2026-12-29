#include "WebView.h"

#include "../../compatibility/ApplicationCompat.h"
#include "../../compatibility/private/web/WebHost_p.h"
#include "../foundation/MotionPolicy.h"
#include <FluentQt/FluentQt.h>
#include <QFile>
#include <QFontInfo>
#include <QHash>
#include <QRegularExpression>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScreen>
#include <QThread>
#include <QTimer>
#include <QUuid>
#include <QWindow>
#include <cmath>

static void initializeWebResources()
{
    Q_INIT_RESOURCE(webbridge);
}

namespace fluent::webbridge {
namespace {
constexpr int MaximumBodyBytes = 512 * 1024;
constexpr int MaximumMessageBytes = 64 * 1024;

QByteArray resource(const QString& name)
{
    QFile file(QStringLiteral(":/fluentqt/webbridge/") + name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

enum Face { Regular = 1, Semibold = 2, Chinese = 4 };

// Only a hint. The rendered document can also ask for a face after a script or style change.
int initialFaces(const QString& body)
{
    static const QRegularExpression bold(
        QStringLiteral(R"(<(?:h[1-6]|b|strong|th)\b|font-weight\s*:\s*(?:[6-9]00|bold))"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression cjk(QStringLiteral(R"([\x{3000}-\x{9fff}\x{ff01}-\x{ff60}\x{ffe0}-\x{ffe6}])"));
    return Regular | (body.contains(bold) ? Semibold : 0) | (body.contains(cjk) ? Chinese : 0);
}

// GUI-thread only. Share encoded faces across live engines, then release the
// bytes when the last engine unloads, including during application shutdown.
using FontCache = QHash<int, QByteArray>;
std::shared_ptr<FontCache> acquireFontCache()
{
    static std::weak_ptr<FontCache> active;
    auto fonts = active.lock();
    if (!fonts) {
        fonts = std::make_shared<FontCache>();
        active = fonts;
    }
    return fonts;
}

QByteArray fontSources(int faces, FontCache& cache)
{
    fluent::initializeResources();
    QByteArrayList sources;
    auto append = [&](Face face, const char* name, const QString& path, const char* mime) {
        if (!(faces & face))
            return;
        const auto existing = cache.constFind(face);
        if (existing != cache.cend()) {
            sources << existing.value();
            return;
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            sources << (QByteArray(name) + ":null");
            return;
        }
        sources << (QByteArray(name) + ":'data:font/" + mime + ";base64," + file.readAll().toBase64() + "'");
        cache.insert(face, sources.last());
    };
    append(Regular, "regular", QStringLiteral(":/res/fonts/FluentQtUIText-Regular.ttf"), "ttf");
    append(Semibold, "bold", QStringLiteral(":/res/fonts/FluentQtUIText-Semibold.ttf"), "ttf");
    append(Chinese, "cjk", QStringLiteral(":/fluentqt/webbridge/fonts/FluentQtUISimplifiedChinese-Regular.otf"), "otf");
    return "{" + sources.join(',') + "}";
}

QByteArray themeData(const WebView& view, const ::compatibility::detail::WebHost& host)
{
    const auto& colors = view.themeColorsRef();
    auto font = view.themeFont();
    if (view.testAttribute(Qt::WA_SetFont)) {
        const QFontInfo info(view.font());
        const int size = info.pixelSize();
        if (size > 0) {
            font.lineHeight = qRound(qreal(font.lineHeight) * size / qMax(1, font.size));
            font.size = size;
        }
        font.family = view.font().family();
    }
    auto px = [](int value) { return QString::number(value) + QStringLiteral("px"); };
    QString family = font.family;
    family.replace("\\", "\\\\").replace("\"", "\\\"");
    const QJsonObject css{{"background", host.cssColor(colors.bgCanvas)}, {"surface", host.cssColor(colors.bgLayer)},
        {"text-primary", host.cssColor(colors.textPrimary)}, {"text-secondary", host.cssColor(colors.textSecondary)},
        {"accent", host.cssColor(colors.accentDefault)}, {"on-accent", host.cssColor(colors.textOnAccent)},
        {"border", host.cssColor(colors.strokeCard)}, {"radius", px(view.themeRadius().control)},
        {"spacing", px(view.themeSpacing().standard)},
        {"font-family", QStringLiteral("\"") + family + QStringLiteral("\"")}, {"font-size", px(font.size)},
        {"line-height", px(font.lineHeight)}, {"zoom", QString::number(view.zoomFactor())}};
    const QJsonObject theme{{"css", css}, {"dark", view.effectiveThemeUsesDarkAppearance()},
        {"contrast", view.effectiveTheme() == FluentElement::HighContrast ? "high" : "normal"},
        {"direction", view.isRightToLeft() ? "rtl" : "ltr"},
        {"motion", MotionPolicy::instance().mode() == MotionPolicy::Mode::Full ? "full" : "reduced"}};
    return QJsonDocument(theme).toJson(QJsonDocument::Compact);
}

QByteArray document(const QByteArray& page, const QByteArray& theme, const QByteArray& body, bool preview)
{
    static const auto css = resource(QStringLiteral("fluent-web.css"));
    static const auto bootstrap = resource(QStringLiteral("bridge.js"));
    if (css.isEmpty() || bootstrap.isEmpty())
        return {};
    QByteArray script = bootstrap;
    script.replace("%PAGE%", "'" + page + "'")
        .replace("%THEME%", "'" + theme.toBase64() + "'")
        .replace("%PREVIEW%", preview ? "'" + body.toBase64() + "'" : QByteArrayLiteral("null"));
    const QByteArray policy = preview ? "'nonce-" + page + "'" : QByteArrayLiteral("'unsafe-inline'");
    return QByteArrayLiteral(
               "<!doctype html><html><head><meta charset=\"utf-8\">"
               "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; base-uri 'none'; "
               "form-action 'none'; img-src data:; font-src data:; style-src 'unsafe-inline'; script-src ")
        + policy + "\"><style>" + css + "</style><script nonce=\"" + page + "\">" + script + "</script></head><body>"
        + (preview ? QByteArray() : body) + "</body></html>";
}
} // namespace

struct WebView::Private {
    explicit Private(WebView* view) : surface(::compatibility::detail::createWebSurface(view))
    {
        timer.setSingleShot(true);
        timer.setInterval(15000);
    }

    // Upstream dispatches bindings asynchronously, even after the originating page closes.
    // Store only a non-reused key in its callback, never a pointer into an engine or widget.
    static QHash<quintptr, WebView*>& receivers()
    {
        static QHash<quintptr, WebView*> table;
        return table;
    }
    static void dispatch(const char*, const char* json, void* context)
    {
        auto* view = receivers().value(reinterpret_cast<quintptr>(context));
        if (!view || !json)
            return;
        constexpr int limit = MaximumMessageBytes + 128;
        int size = 0;
        while (size <= limit && json[size])
            ++size;
        if (size > limit)
            return;
        // Using the view as context drops the invocation on destruction.
        QMetaObject::invokeMethod(
            view, [view, request = QByteArray(json, size)] { view->receive(request); }, Qt::QueuedConnection);
    }
    std::unique_ptr<::compatibility::detail::WebHost> takeHost()
    {
        timer.stop();
        QObject::disconnect(screen);
        window.clear();
        ++generation;
        installedFaces = 0;
        fonts.reset();
        lateFaces = 0;
        sentTheme.clear();
        if (key)
            receivers().remove(key);
        key = 0;
        return std::move(host);
    }
    void reset()
    {
        auto previous = takeHost();
        requestedFaces = 0;
        page.clear();
        body.clear();
        surface->hide();
    }
    bool send(const QByteArray& type, const QByteArray& payload)
    {
        const auto script = "window.__fluentReceive('" + page + "','" + type + "','" + payload.toBase64() + "')";
        return WEBVIEW_SUCCEEDED(webview_eval(host->handle(), script.constData()));
    }

    QWidget* surface;
    std::unique_ptr<::compatibility::detail::WebHost> host;
    std::shared_ptr<FontCache> fonts;
    QTimer timer;
    QMetaObject::Connection screen;
    QPointer<QWindow> window;
    QByteArray sentTheme;
    quint64 generation = 0;
    int installedFaces = 0;
    int requestedFaces = 0;
    int lateFaces = 0;
    QByteArray page;
    QByteArray body;
    QString error;
    Status status = Status::Unloaded;
    quintptr key = 0;
    qreal zoom = 1;
    bool active = false;
    bool preview = false;
    bool starting = false;
    bool startQueued = false;
};

WebView::WebView(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>(this))
{
    static const bool initialized = [] {
        initializeWebResources();
        return true;
    }();
    Q_UNUSED(initialized);
    setAccessibleName(tr("Web content"));
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    connect(&d->timer, &QTimer::timeout, this, [this] { fail(tr("Web content did not become ready in time.")); });
    connect(&MotionPolicy::instance(), &MotionPolicy::modeChanged, this, &WebView::onThemeUpdated);
}
WebView::~WebView()
{
    // Hide and focus callbacks can still run before QObject clears its guarded pointers.
    d->active = false;
    d->status = Status::Unloaded;
    d->reset();
}
bool WebView::isActive() const
{
    return d->active;
}
WebView::Status WebView::status() const
{
    return d->status;
}
QString WebView::lastError() const
{
    return d->error;
}
QString WebView::backendName() const
{
    return ::compatibility::detail::webHostBackend();
}
QSize WebView::sizeHint() const
{
    return QSize(420, 300);
}
qreal WebView::zoomFactor() const
{
    return d->zoom;
}

void WebView::setZoomFactor(qreal factor)
{
    if (!std::isfinite(factor))
        return;
    factor = qBound(qreal(0.5), factor, qreal(2));
    if (qFuzzyCompare(d->zoom, factor))
        return;
    d->zoom = factor;
    onThemeUpdated();
    emit zoomFactorChanged(factor);
}
void WebView::setActive(bool active)
{
    if (d->active == active)
        return;
    d->active = active;
    QPointer<WebView> guard(this);
    if (!active)
        unload();
    if (guard)
        emit activeChanged(active);
}
bool WebView::setHtml(const QString& body)
{
    return load(body, false);
}
bool WebView::setPreviewHtml(const QString& markup)
{
    return load(markup, true);
}

bool WebView::load(const QString& body, bool preview)
{
    if (QThread::currentThread() != thread() || !isActive())
        return false;
    const bool tooLong = body.size() > MaximumBodyBytes;
    const auto bytes = tooLong ? QByteArray() : body.toUtf8();
    if (tooLong || bytes.size() > MaximumBodyBytes || bytes.contains('\0')) {
        fail(tr("Use an HTML fragment of at most 512 KiB without embedded nulls."));
        return false;
    }
    // A WebView2 initialization callback may reenter here. Keep one replaceable request.
    d->timer.stop();
    const bool hadError = !d->error.isEmpty();
    const bool changed = d->status != Status::Loading;
    d->error.clear();
    d->page = QUuid::createUuid().toRfc4122().toHex();
    d->body = bytes;
    d->preview = preview;
    d->requestedFaces = initialFaces(body) | (isVisible() ? d->lateFaces : 0);
    d->lateFaces = 0;
    d->status = Status::Loading;
    // A replacement in a hide or error callback shares the ongoing Loading transition.
    const auto generation = d->generation;
    QPointer<WebView> guard(this);
    const auto current = [&] { return guard && d->generation == generation && d->status == Status::Loading; };
    d->surface->hide();
    if (current() && hadError)
        emit lastErrorChanged();
    if (current() && changed)
        emit statusChanged(Status::Loading);
    if (current())
        scheduleStart();
    return true;
}

void WebView::scheduleStart()
{
    if (d->status != Status::Loading || d->timer.isActive())
        return;
    if (!isVisible()) {
        // Keep the replacement queued, never the previous page's scripts.
        if (d->host || d->starting)
            d->takeHost();
        return;
    }
    if (d->starting || d->startQueued)
        return;
    d->startQueued = true;
    QTimer::singleShot(0, this, &WebView::start);
}

void WebView::start()
{
    d->startQueued = false;
    if (d->status != Status::Loading || d->starting || d->timer.isActive())
        return;
    if (!isVisible()) {
        scheduleStart();
        return;
    }

    // Creation, binding and document-start script registration may all pump native events.
    // Keep the engine alive locally until returning to the same view and session.
    QPointer<WebView> guard(this);
    const auto generation = d->generation;
    const auto page = d->page;
    const int missing = d->requestedFaces & ~d->installedFaces;
    if (!d->host || missing) {
        d->starting = true;
        auto host = std::move(d->host);
        auto key = d->key;
        QString error;
        const auto current = [&] { return guard && generation == d->generation; };
        if (!host) {
            host = ::compatibility::detail::createWebHost(d->surface, &error);
            static quintptr next = 0;
            key = ++next;
            if (current() && host
                && !WEBVIEW_SUCCEEDED(
                    webview_bind(host->handle(), "__fluentQt", Private::dispatch, reinterpret_cast<void*>(key))))
                error = tr("Could not initialize web messaging.");
        }
        if (current() && host && error.isEmpty() && missing && page == d->page) {
            if (!d->fonts)
                d->fonts = acquireFontCache();
            const auto script = "window.__fluentSources=Object.assign(window.__fluentSources||{},"
                + fontSources(missing, *d->fonts) + ");";
            if (!WEBVIEW_SUCCEEDED(webview_init(host->handle(), script.constData())))
                error = tr("Could not initialize web typography.");
            else if (current())
                d->installedFaces |= missing;
        }
        if (!guard)
            return;
        d->starting = false;
        if (!current()) {
            scheduleStart();
            return;
        }
        if (!host || !error.isEmpty())
            return fail(error);
        d->host = std::move(host);
        d->key = key;
        Private::receivers().insert(key, this);
        if (!isVisible() || d->page != page) {
            scheduleStart();
            return;
        }
    }
    syncSurface();
    if (!guard || d->page != page || !isVisible())
        return;
    d->sentTheme = themeData(*this, *d->host);
    const auto html = document(page, d->sentTheme, d->body, d->preview);
    d->body.clear();
    if (html.isEmpty() || !d->host->setHtml(html))
        return fail(tr("Could not load web content."));
    d->timer.start();
}

void WebView::receive(const QByteArray& request)
{
    const auto args = QJsonDocument::fromJson(request).array();
    if (d->page.isEmpty() || args.size() != 3 || args.at(0).toString().toLatin1() != d->page || !args.at(2).isObject())
        return;
    const auto type = args.at(1).toString();
    if (type == QStringLiteral("fonts") && d->host && (d->status == Status::Ready || d->status == Status::Loading)) {
        const auto needs = args.at(2).toObject();
        const int requested = (needs.value("bold").toBool() ? Semibold : 0)
            | (needs.value("cjk").toBool() ? Chinese : 0);
        const int missing = requested & ~(d->installedFaces | d->lateFaces);
        if (!missing)
            return;
        d->lateFaces |= missing;
        const auto script = "window.__fluentFonts('" + d->page + "'," + fontSources(missing, *d->fonts) + ")";
        if (!WEBVIEW_SUCCEEDED(webview_eval(d->host->handle(), script.constData())))
            fail(tr("Could not load additional web fonts."));
    } else if (type == QStringLiteral("ready") && d->status == Status::Loading && d->host && d->timer.isActive()) {
        d->host->documentReady();
        d->timer.stop();
        d->status = Status::Ready;
        QPointer<WebView> guard(this);
        // Showing or focusing a child can synchronously unload the view from an event filter.
        d->surface->show();
        if (!guard || d->status != Status::Ready)
            return;
        d->host->sync();
        if (!guard || d->status != Status::Ready)
            return;
        onThemeUpdated();
        if (hasFocus())
            d->host->focus();
        if (guard && d->status == Status::Ready)
            emit statusChanged(Status::Ready);
    } else if (type == QStringLiteral("message") && !d->preview && d->status == Status::Ready) {
        const auto message = args.at(2).toObject();
        if (QJsonDocument(message).toJson(QJsonDocument::Compact).size() <= MaximumMessageBytes)
            emit messageReceived(message);
    }
}
bool WebView::postMessage(const QJsonObject& message)
{
    if (QThread::currentThread() != thread() || d->preview || d->status != Status::Ready || !d->host)
        return false;
    const auto payload = QJsonDocument(message).toJson(QJsonDocument::Compact);
    return payload.size() <= MaximumMessageBytes && d->send("message", payload);
}
void WebView::fail(const QString& error)
{
    const bool changed = d->status != Status::Error;
    const bool errorChanged = d->error != error;
    d->status = Status::Error;
    d->error = error;
    const auto generation = d->generation + 1;
    QPointer<WebView> guard(this);
    d->reset();
    const auto current = [&] { return guard && d->generation == generation && d->status == Status::Error; };
    if (current() && errorChanged)
        emit lastErrorChanged();
    if (current() && changed)
        emit statusChanged(Status::Error);
    if (current())
        emit errorOccurred(error);
}
void WebView::unload()
{
    if (d->status == Status::Unloaded)
        return;
    const bool hadError = !d->error.isEmpty();
    d->status = Status::Unloaded;
    d->error.clear();
    QPointer<WebView> guard(this);
    d->reset();
    if (guard && d->status == Status::Unloaded && hadError)
        emit lastErrorChanged();
    if (guard && d->status == Status::Unloaded)
        emit statusChanged(Status::Unloaded);
}
void WebView::onThemeUpdated()
{
    if (!d || !d->host || d->status != Status::Ready)
        return;
    const auto theme = themeData(*this, *d->host);
    if (theme != d->sentTheme && d->send("theme", theme))
        d->sentTheme = theme;
}

void WebView::syncSurface()
{
    if (!d->host)
        return;
    auto* handle = window()->windowHandle();
    if (handle != d->window) {
        QObject::disconnect(d->screen);
        d->window = handle;
        if (handle)
            d->screen = connect(handle, &QWindow::screenChanged, this, &WebView::syncSurface);
    }
    QPointer<WebView> guard(this);
    d->host->sync();
    if (guard)
        onThemeUpdated();
}

bool WebView::event(QEvent* event)
{
    const bool geometryChanged = event->type() == QEvent::ParentChange || fluentIsDisplayScaleChangeEvent(event);
    if (!geometryChanged && event->type() != QEvent::LayoutDirectionChange && event->type() != QEvent::FontChange)
        return QWidget::event(event);
    QPointer<WebView> guard(this);
    const bool result = QWidget::event(event);
    if (!guard)
        return result;
    if (geometryChanged)
        syncSurface();
    else
        onThemeUpdated();
    return result;
}
void WebView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    scheduleStart();
    syncSurface();
}
void WebView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    d->surface->setGeometry(rect());
    if (d->host)
        d->host->sync();
}
void WebView::focusInEvent(QFocusEvent* event)
{
    QWidget::focusInEvent(event);
    if (d->host && d->status == Status::Ready)
        d->host->focus();
}
} // namespace fluent::webbridge
