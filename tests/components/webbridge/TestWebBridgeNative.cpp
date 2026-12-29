#include <FluentQt/WebBridge.h>
#include "components/foundation/MotionPolicy.h"
#include <gtest/gtest.h>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>
#include <QWindow>

namespace {
using fluent::webbridge::WebSession;
using fluent::webbridge::WebView;

const QString fixture = QStringLiteral(R"HTML(
<button style="width:160px;height:32px" id="check">Check 123</button>
<script>
const button = document.getElementById("check");
button.onclick = () => window.fluent.postMessage({clicked:true});
window.addEventListener("fluentmessage", e => {
    if (e.detail.click) return button.click();
    const box = button.getBoundingClientRect();
    // Fractional page zoom rounds scrollWidth up and clientWidth down in WebKit.
    // Compare the actual text range to the button in the same viewport coordinates.
    const range = document.createRange();
    range.selectNodeContents(button);
    const label = range.getBoundingClientRect();
    const root = document.documentElement;
    const style = getComputedStyle(root);
    window.fluent.postMessage({
        x:box.left, y:box.top, w:box.width, h:box.height, viewport:window.innerWidth,
        fontLoaded:Array.from(document.fonts).some(f=>f.family.includes("FluentQt UI Text") && f.status==="loaded"),
        labelWidth:label.width, labelHeight:label.height,
        clipping:!label.width || !label.height || label.left < box.left || label.right > box.right ||
                 label.top < box.top || label.bottom > box.bottom || range.getClientRects().length !== 1,
        overflow:box.left<0 || box.right>window.innerWidth ||
                 document.body.scrollWidth-document.body.clientWidth>1,
        scheme:root.style.colorScheme, motion:root.dataset.motion, contrast:root.dataset.contrast,
        accent:style.getPropertyValue("--fluent-accent"), text:style.color,
        data:e.detail
    });
});
</script>)HTML");

bool ready(WebView& view)
{
    return QTest::qWaitFor([&] { return view.status() != WebView::Status::Loading; }, 20000)
        && view.status() == WebView::Status::Ready;
}

QJsonObject measure(WebView& view, const QJsonObject& data = {})
{
    QSignalSpy reply(&view, &WebView::messageReceived);
    if (!view.postMessage(data) || (reply.isEmpty() && !reply.wait(5000)))
        return {};
    return reply.first().at(0).toJsonObject();
}

TEST(WebBridgeNativeTest, NativeGeometryThemeAndMessagesAtFourScales)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    view->resize(560, 320);
    view->setProperty("fluentThemeOverride", int(fluent::FluentElement::Light));
    ASSERT_TRUE(view->setHtml(fixture));
    view->show();
    ASSERT_TRUE(ready(*view)) << view->lastError().toStdString();
    const QJsonObject data{{"text", QStringLiteral("</script> \"内联\" & Ω 🚀\n")}};
    RecordProperty("browser", view->backendName().toStdString());
    RecordProperty("qtScale", qEnvironmentVariable("QT_SCALE_FACTOR", "1").toStdString());
    for (const qreal zoom : {1.0, 1.25, 1.5, 2.0}) {
        view->setZoomFactor(zoom);
        const auto metrics = measure(*view, data);
        ASSERT_FALSE(metrics.isEmpty());
        RecordProperty("zoom" + std::to_string(qRound(zoom * 100)),
            QJsonDocument(metrics).toJson(QJsonDocument::Compact).toStdString());
        EXPECT_EQ(metrics.value("data").toObject(), data);
        EXPECT_NEAR(metrics.value("viewport").toDouble(), view->width(), 2);
        EXPECT_NEAR(metrics.value("w").toDouble(), 160 * zoom, 2);
        EXPECT_NEAR(metrics.value("h").toDouble(), 32 * zoom, 2);
        EXPECT_NEAR(metrics.value("x").toDouble(), view->themeSpacing().standard * zoom, 2);
        EXPECT_NEAR(metrics.value("y").toDouble(), view->themeSpacing().standard * zoom, 2);
        EXPECT_FALSE(metrics.value("clipping").toBool(true));
        EXPECT_FALSE(metrics.value("overflow").toBool(true));
        EXPECT_TRUE(metrics.value("fontLoaded").toBool());
        EXPECT_EQ(metrics.value("scheme").toString(), "light");
        EXPECT_FALSE(metrics.value("accent").toString().isEmpty());
    }
    const auto light = measure(*view);
    view->setProperty("fluentThemeOverride", int(fluent::FluentElement::Dark));
    view->onThemeUpdated();
    const auto dark = measure(*view);
    EXPECT_EQ(dark.value("scheme").toString(), "dark");
    EXPECT_NE(light.value("text"), dark.value("text"));
    view->setProperty("fluentThemeOverride", int(fluent::FluentElement::HighContrast));
    view->onThemeUpdated();
    auto& motion = fluent::MotionPolicy::instance();
    const auto previous = motion.mode();
    motion.setMode(fluent::MotionPolicy::Mode::Reduced);
    const auto contrast = measure(*view);
    motion.setMode(previous);
    EXPECT_EQ(contrast.value("contrast").toString(), "high");
    EXPECT_EQ(contrast.value("motion").toString(), "reduced");
    EXPECT_TRUE(measure(*view, {{"click", true}}).value("clicked").toBool());
    EXPECT_FALSE(view->postMessage({{"oversize", QString(65536, 'x')}}));
}

TEST(WebBridgeNativeTest, FixedContentStaysInPlaceWhileTheDocumentScrolls)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    view->resize(540, 320);
    view->show();
    ASSERT_TRUE(view->setHtml(QStringLiteral(R"HTML(
<div id="bar" style="position:fixed;top:0">Toolbar</div>
<div id="content" style="height:2400px;width:100px">Content</div>
<script>
window.addEventListener("fluentmessage", () => {
  const scroller = document.documentElement.hasAttribute("data-scaled") ? document.body : document.scrollingElement;
  const content = document.getElementById("content");
  scroller.scrollTop = 0;
  const before = content.getBoundingClientRect().top;
  scroller.scrollTop = 200;
  const rect = content.getBoundingClientRect();
  window.fluent.postMessage({top:document.getElementById("bar").getBoundingClientRect().top,
    distance:before-rect.top, width:rect.width, viewport:innerWidth, windowScroll:scrollY});
});
</script>)HTML")));
    ASSERT_TRUE(ready(*view)) << view->lastError().toStdString();
    for (qreal scale : {1.0, 0.5, 0.75, 1.25, 2.0, 1.0}) {
        SCOPED_TRACE(scale);
        view->setZoomFactor(scale);
        const auto metrics = measure(*view);
        ASSERT_FALSE(metrics.isEmpty());
        EXPECT_NEAR(metrics.value("top").toDouble(), 0, 2);
        EXPECT_NEAR(metrics.value("distance").toDouble(), 200 * scale, 2);
        EXPECT_NEAR(metrics.value("width").toDouble(), 100 * scale, 2);
        EXPECT_NEAR(metrics.value("viewport").toDouble(), view->width(), 2);
        if (scale == 1)
            EXPECT_NEAR(metrics.value("windowScroll").toDouble(), 200, 2);
    }
}

TEST(WebBridgeNativeTest, HiddenReplacementDropsOldEngineAndLoadsOnlyTheLastRequest)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    const auto report = QStringLiteral(R"HTML(
<script>window.addEventListener("fluentmessage", () => window.fluent.postMessage({
  text:document.body.firstElementChild.textContent,
  bold:Array.from(document.fonts).some(face=>face.weight==="600")}));</script>)HTML");
    view->show();
    ASSERT_TRUE(view->setHtml("<strong>old</strong>" + report));
    ASSERT_TRUE(ready(*view));
    EXPECT_TRUE(measure(*view).value("bold").toBool());
    view->hide();
    ASSERT_TRUE(view->setPreviewHtml("<b>intermediate</b>"));
    ASSERT_TRUE(view->setHtml("<p>new</p>" + report));
    QApplication::processEvents();
    EXPECT_EQ(view->status(), WebView::Status::Loading);
    EXPECT_FALSE(view->postMessage({}));
    view->show();
    ASSERT_TRUE(ready(*view)) << view->lastError().toStdString();
    const auto current = measure(*view);
    EXPECT_EQ(current.value("text").toString(), "new");
    EXPECT_FALSE(current.value("bold").toBool());
}

TEST(WebBridgeNativeTest, OnlyHostLoadsMayReplaceTheInlinePage)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    view->show();
    const auto body = QStringLiteral(R"HTML(
<script>
window.addEventListener("fluentmessage", e => {
  const event = new MouseEvent("contextmenu", {bubbles:true,cancelable:true});
  document.body.dispatchEvent(event);
  if (e.detail.invalid) window.webkit.messageHandlers.__webview__.postMessage({});
  if (e.detail.navigate) window.location.href = "about:blank";
  if (e.detail.inlinePage) window.location.href = "data:text/html;charset=utf-8;base64,PGgxPk90aGVyPC9oMT4=";
  window.fluent.postMessage({menuBlocked:event.defaultPrevented});
});
</script>)HTML");
    ASSERT_TRUE(view->setHtml(body));
    ASSERT_TRUE(ready(*view)) << view->lastError().toStdString();
    const bool cocoa = view->backendName() == QStringLiteral("WKWebView");
    EXPECT_TRUE(measure(*view, {{"invalid", cocoa}}).value("menuBlocked").toBool());
    for (const auto& type : {QStringLiteral("navigate"), QStringLiteral("inlinePage")}) {
        SCOPED_TRACE(type.toStdString());
        ASSERT_TRUE(view->postMessage({{type, true}}));
        QTest::qWait(200);
        EXPECT_TRUE(measure(*view).value("menuBlocked").toBool());
    }
    ASSERT_TRUE(view->setHtml(fixture));
    ASSERT_TRUE(ready(*view)) << view->lastError().toStdString();
    EXPECT_TRUE(measure(*view, {{"click", true}}).value("clicked").toBool());
}

TEST(WebBridgeNativeTest, PreviewReloadIsolationAndConcurrentWindows)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> first(session.createView());
    std::unique_ptr<WebView> second(session.createView());
    ASSERT_TRUE(first && second);
    first->show();
    second->show();
    ASSERT_TRUE(first->setHtml(fixture));
    ASSERT_TRUE(second->setHtml(fixture));
    ASSERT_TRUE(ready(*first)) << first->lastError().toStdString();
    ASSERT_TRUE(ready(*second)) << second->lastError().toStdString();
    QSignalSpy messages(first.get(), &WebView::messageReceived);
    ASSERT_TRUE(first->postMessage({{"click", true}}));
    ASSERT_TRUE(first->setPreviewHtml(QStringLiteral(
        "<h1>Hello</h1><p>你好</p><script>window.fluent.postMessage({bad:1})</script>"
        "<img src=x onerror='window.fluent.postMessage({bad:2})'><meta http-equiv=refresh content='0'>")));
    ASSERT_TRUE(ready(*first)) << first->lastError().toStdString();
    EXPECT_FALSE(first->postMessage({}));
    EXPECT_TRUE(messages.isEmpty());
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(first->setHtml(fixture));
        ASSERT_TRUE(ready(*first));
        EXPECT_TRUE(measure(*first, {{"click", true}}).value("clicked").toBool());
    }
    ASSERT_TRUE(first->postMessage({{"click", true}}));
    first.reset();
    EXPECT_TRUE(measure(*second, {{"click", true}}).value("clicked").toBool());
    ASSERT_TRUE(session.deactivate());
    EXPECT_EQ(second->status(), WebView::Status::Unloaded);
    EXPECT_FALSE(second->postMessage({}));
}
TEST(WebBridgeNativeTest, DeactivationDuringPresentationCannotResurrectThePage)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    class StopOnShow final : public QObject {
    public:
        explicit StopOnShow(WebSession& session) : m_session(session) {}
        bool eventFilter(QObject*, QEvent* event) override
        {
            if (event->type() == QEvent::Show)
                m_session.deactivate();
            return false;
        }

    private:
        WebSession& m_session;
    } filter(session);
    view->show();
    auto* surface = view->findChild<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_TRUE(surface);
    surface->installEventFilter(&filter);
    bool announced = false;
    QObject::connect(view.get(), &WebView::statusChanged, view.get(), [&](WebView::Status status) {
        if (status == WebView::Status::Ready)
            announced = true;
    });
    ASSERT_TRUE(view->setPreviewHtml(QStringLiteral("<b>Ready</b>")));
    EXPECT_TRUE(QTest::qWaitFor([&] { return view->status() != WebView::Status::Loading; }, 20000));
    EXPECT_FALSE(announced);
    EXPECT_FALSE(session.isActive());
    EXPECT_EQ(view->status(), WebView::Status::Unloaded);
}

TEST(WebBridgeNativeTest, NativeHideDuringDestructionRejectsMessagesAndLoads)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    view->show();
    ASSERT_TRUE(view->setHtml(fixture));
    ASSERT_TRUE(ready(*view));
    auto* surface = view->findChild<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_TRUE(surface);
    class CheckHide final : public QObject {
    public:
        explicit CheckHide(WebView& target) : view(target) {}
        bool eventFilter(QObject*, QEvent* event) override
        {
            if (event->type() == QEvent::Hide && !observed) {
                observed = true;
                EXPECT_FALSE(view.isActive());
                EXPECT_EQ(view.status(), WebView::Status::Unloaded);
                EXPECT_FALSE(view.postMessage({}));
                EXPECT_FALSE(view.setHtml("late"));
            }
            return false;
        }
        WebView& view;
        bool observed = false;
    } filter(*view);
    surface->installEventFilter(&filter);
    view.reset();
    EXPECT_TRUE(filter.observed);
}

TEST(WebBridgeNativeTest, ReentrantNativeCreationKeepsOnlyTheLastDocument)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    class ReplaceOnCreation final : public QObject {
    public:
        explicit ReplaceOnCreation(WebView& target) : view(target) {}
        bool eventFilter(QObject*, QEvent* event) override
        {
            // Cocoa/Windows create a native child. GTK attaches a foreign-window container.
            if (!replaced && (event->type() == QEvent::WinIdChange || event->type() == QEvent::ChildAdded)
                && view.status() == WebView::Status::Loading) {
                replaced = true;
                EXPECT_TRUE(view.setPreviewHtml("<p>intermediate</p>"));
                EXPECT_TRUE(view.setHtml(fixture));
            }
            return false;
        }
        WebView& view;
        bool replaced = false;
    } filter(*view);
    auto* surface = view->findChild<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_TRUE(surface);
    surface->installEventFilter(&filter);
    int readyCount = 0;
    QObject::connect(view.get(), &WebView::statusChanged, view.get(), [&](WebView::Status status) {
        if (status == WebView::Status::Ready)
            ++readyCount;
    });
    ASSERT_TRUE(view->setHtml("<p>first</p>"));
    view->show();
    ASSERT_TRUE(ready(*view)) << view->lastError().toStdString();
    ASSERT_TRUE(filter.replaced);
    EXPECT_TRUE(measure(*view, {{"click", true}}).value("clicked").toBool());
    EXPECT_EQ(readyCount, 1);
}

TEST(WebBridgeNativeTest, WindowMoveDirectionFontAndReloadKeepTheSameDocument)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    QWidget first;
    QWidget second;
    QWidget container(&first);
    WebView view(&container);
    ASSERT_TRUE(session.attachView(&view));
    first.resize(550, 340);
    second.resize(550, 340);
    container.resize(520, 320);
    view.resize(480, 280);
    first.show();
    second.show();
    auto* const containerHandle = container.windowHandle();
    auto* surface = view.findChild<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_TRUE(surface);
    const auto checkHost = [&](QWidget& owner) {
        EXPECT_EQ(container.windowHandle(), containerHandle);
        // Some backends embed a foreign window without giving the Qt surface its own handle.
        if (auto* handle = surface->windowHandle())
            EXPECT_TRUE(owner.windowHandle()->isAncestorOf(handle));
    };
    ASSERT_TRUE(view.setHtml(QStringLiteral(R"HTML(
<script>
let count = 0;
window.addEventListener("fluentmessage", e => {
    if (e.detail.reload) location.reload();
    const root = document.documentElement;
    window.fluent.postMessage({count:++count, dir:root.dir, font:getComputedStyle(root).fontSize});
});
</script>)HTML")));
    ASSERT_TRUE(ready(view)) << view.lastError().toStdString();
    checkHost(first);
    EXPECT_EQ(measure(view).value("count").toInt(), 1);
    container.setParent(&second);
    container.show();
    view.setLayoutDirection(Qt::RightToLeft);
    QFont font = view.font();
    font.setPixelSize(21);
    view.setFont(font);
    const auto after = measure(view);
    checkHost(second);
    EXPECT_EQ(after.value("count").toInt(), 2);
    EXPECT_EQ(after.value("dir").toString(), "rtl");
    EXPECT_EQ(after.value("font").toString(), "21px");
    view.setLayoutDirection(Qt::LeftToRight);
    EXPECT_EQ(measure(view, {{"reload", true}}).value("dir").toString(), "ltr");
    QTest::qWait(150);
    EXPECT_EQ(measure(view).value("count").toInt(), 4);
}

TEST(WebBridgeNativeTest, AttributeBurstsAreBatchedAndLaterTextStillGetsItsFont)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    view->show();
    ASSERT_TRUE(view->setHtml(QStringLiteral(R"HTML(
<div id="rows"></div>
<script>
const rows = document.getElementById("rows");
rows.innerHTML = '<span class="row">item</span>'.repeat(500);
let reads = 0;
window.addEventListener("fluentmessage", async event => {
  if (event.detail.start) {
    const original = window.getComputedStyle;
    window.getComputedStyle = function(...args) {
      ++reads;
      return original.apply(window, args);
    };
    for (let i = 0; i < 50; ++i) {
      rows.className = "phase" + i;
      await Promise.resolve();
    }
    await new Promise(resolve => requestAnimationFrame(resolve));
    window.getComputedStyle = original;
    rows.style.fontWeight = "600";
  }
  if (event.detail.text) rows.firstChild.firstChild.data = event.detail.text;
  const faces = Array.from(document.fonts);
  window.fluent.postMessage({reads, bold:faces.some(face=>face.weight==="600"),
    chinese:faces.some(face=>face.family.includes("Simplified Chinese"))});
});
</script>)HTML")));
    ASSERT_TRUE(ready(*view)) << view->lastError().toStdString();
    const auto burst = measure(*view, {{"start", true}});
    ASSERT_FALSE(burst.isEmpty());
    EXPECT_LT(burst.value("reads").toInt(), 10);
    EXPECT_FALSE(burst.value("chinese").toBool());
    ASSERT_TRUE(QTest::qWaitFor([&] { return measure(*view).value("bold").toBool(); }, 10000));
    ASSERT_TRUE(view->postMessage({{"text", QString(QChar(0xff01))}}));
    EXPECT_TRUE(QTest::qWaitFor([&] { return measure(*view).value("chinese").toBool(); }, 10000));
}

TEST(WebBridgeNativeTest, DynamicAndPreloadedFontsSurviveRepeatedLoads)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    view->show();
    const auto script = QStringLiteral(R"HTML(
<div id="sample">text</div>
<script>
window.addEventListener("fluentmessage", e => {
  if (e.detail.text) {
    const wrapper = document.createElement("div");
    const span = document.createElement("span");
    span.style.fontWeight = e.detail.weight;
    span.textContent = e.detail.text;
    wrapper.appendChild(span);
    document.getElementById("sample").replaceChildren(wrapper);
  }
  const faces = Array.from(document.fonts);
  window.fluent.postMessage({
    bold:faces.some(f => f.family.includes("FluentQt UI Text") && f.weight==="600" && f.status==="loaded"),
    cjk:faces.some(f => f.family.includes("FluentQt UI Simplified Chinese") && f.status==="loaded"),
    regular:faces.some(f => f.family.includes("FluentQt UI Text") && f.weight==="400" && f.status==="loaded"),
    total:faces.length
  });
});
</script>)HTML");
    ASSERT_TRUE(view->setHtml(script));
    ASSERT_TRUE(ready(*view));
    const auto initial = measure(*view);
    EXPECT_TRUE(initial.value("regular").toBool());
    EXPECT_FALSE(initial.value("bold").toBool());
    EXPECT_FALSE(initial.value("cjk").toBool());
    const QJsonObject update{{"text", QStringLiteral("Hello 中文")}, {"weight", "600"}};
    ASSERT_TRUE(view->postMessage(update));
    QJsonObject fonts;
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            fonts = measure(*view);
            return fonts.value("cjk").toBool() && fonts.value("bold").toBool();
        },
        12000));
    const auto count = fonts.value("total");
    EXPECT_EQ(measure(*view, update).value("total"), count);
    for (int i = 0; i < 3; ++i) {
        ASSERT_TRUE(view->setHtml(QStringLiteral("<strong>Title 中文</strong>") + script));
        ASSERT_TRUE(ready(*view));
        fonts = measure(*view);
        EXPECT_TRUE(fonts.value("bold").toBool());
        EXPECT_TRUE(fonts.value("cjk").toBool());
        EXPECT_EQ(fonts.value("total"), count);
    }
    view->unload();
    ASSERT_TRUE(view->setHtml(script));
    ASSERT_TRUE(ready(*view));
    EXPECT_EQ(measure(*view).value("total"), initial.value("total"));
}
} // namespace
