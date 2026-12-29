#include <FluentQt/WebBridge.h>
#include <gtest/gtest.h>
#include <QSignalSpy>
#include <QTest>
#include <limits>

namespace {
using fluent::webbridge::WebSession;
using fluent::webbridge::WebView;

TEST(WebBridgeTest, BorrowsViewsExclusivelyAndUnloadsOnSessionTeardown)
{
    QWidget parent;
    WebView view;
    WebSession second;
    ASSERT_TRUE(second.activate());
    QPointer<WebView> child;
    {
        WebSession session;
        EXPECT_FALSE(view.setHtml("not attached"));
        EXPECT_FALSE(session.createView(&parent));
        EXPECT_FALSE(session.attachView(&view));
        ASSERT_TRUE(session.activate());
        ASSERT_TRUE(session.attachView(&view));
        EXPECT_TRUE(session.attachView(&view));
        EXPECT_FALSE(second.attachView(&view));
        child = session.createView(&parent);
        ASSERT_TRUE(child);
        EXPECT_EQ(child->parentWidget(), &parent);
        EXPECT_TRUE(child->isActive());
        EXPECT_FALSE(child->accessibleName().isEmpty());
        ASSERT_TRUE(view.setHtml("<p>Deferred</p>"));
        EXPECT_EQ(view.status(), WebView::Status::Loading);
        EXPECT_FALSE(view.postMessage({}));
        ASSERT_TRUE(session.deactivate());
        EXPECT_EQ(view.status(), WebView::Status::Unloaded);
        EXPECT_FALSE(view.isActive());
        EXPECT_FALSE(second.attachView(&view));
        ASSERT_TRUE(session.activate());
        ASSERT_TRUE(view.isActive());
        EXPECT_EQ(view.status(), WebView::Status::Unloaded);
        ASSERT_TRUE(child->setPreviewHtml("<p>Hello</p>"));
    }
    ASSERT_TRUE(child);
    EXPECT_FALSE(child->isActive());
    EXPECT_EQ(child->status(), WebView::Status::Unloaded);
    EXPECT_TRUE(second.attachView(&view));
}

TEST(WebBridgeTest, ViewDestructionAndSignalReentryAreSafe)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    auto* view = session.createView();
    ASSERT_TRUE(view);
    QObject::connect(view, &WebView::activeChanged, view, [view](bool active) {
        if (!active)
            delete view;
    });
    ASSERT_TRUE(session.deactivate());
    ASSERT_TRUE(session.activate());
    WebView parent;
    WebSession nested(nullptr, &parent);
    ASSERT_TRUE(nested.activate());
    EXPECT_FALSE(nested.attachView(&parent));
}

TEST(WebBridgeTest, ACallerDestroyedSlotCanDeactivateBeforePluginCleanup)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    WebView survivor;
    ASSERT_TRUE(session.attachView(&survivor));
    for (int i = 0; i < 10; ++i) {
        auto view = std::make_unique<WebView>();
        // This slot predates attachView and runs while QWidget is still
        // destroying the sender. No WebView state can be accessed by then.
        QObject::connect(view.get(), &QObject::destroyed, &session, [&] {
            EXPECT_TRUE(session.deactivate());
            EXPECT_FALSE(survivor.isActive());
        });
        ASSERT_TRUE(session.attachView(view.get()));
        view.reset();
        ASSERT_FALSE(session.isActive());
        ASSERT_TRUE(session.activate());
        EXPECT_TRUE(survivor.isActive());
    }
}

TEST(WebBridgeTest, RejectsInvalidContentAndBoundsScale)
{
    WebView view;
    WebSession session;
    ASSERT_TRUE(session.activate());
    ASSERT_TRUE(session.attachView(&view));
    EXPECT_FALSE(view.setHtml(QString(512 * 1024 + 1, 'x')));
    EXPECT_EQ(view.status(), WebView::Status::Error);
    EXPECT_FALSE(view.lastError().isEmpty());
    EXPECT_FALSE(view.setPreviewHtml(QString(QChar(0))));
    ASSERT_TRUE(view.setPreviewHtml("<b>OK</b>"));
    EXPECT_TRUE(view.lastError().isEmpty());
    QSignalSpy zoom(&view, &WebView::zoomFactorChanged);
    view.setZoomFactor(3);
    view.setZoomFactor(std::numeric_limits<qreal>::quiet_NaN());
    EXPECT_EQ(view.zoomFactor(), 2);
    view.setZoomFactor(0);
    view.setZoomFactor(0.5);
    EXPECT_EQ(view.zoomFactor(), 0.5);
    EXPECT_EQ(zoom.size(), 2);
    view.unload();
    view.unload();
    EXPECT_EQ(view.status(), WebView::Status::Unloaded);
}

TEST(WebBridgeTest, NoDisplayReportsAnErrorInsteadOfCreatingAnExternalWindow)
{
    WebSession session;
    ASSERT_TRUE(session.activate());
    std::unique_ptr<WebView> view(session.createView());
    ASSERT_TRUE(view);
    ASSERT_TRUE(view->setHtml("<p>test</p>"));
    if (QGuiApplication::platformName() == QStringLiteral("offscreen")
        || QGuiApplication::platformName() == QStringLiteral("minimal")) {
        view->show();
        ASSERT_TRUE(QTest::qWaitFor([&] { return view->status() == WebView::Status::Error; }, 3000));
        EXPECT_FALSE(view->lastError().isEmpty());
    }
    view->unload();
    EXPECT_FALSE(view->postMessage({}));
}

TEST(WebBridgeTest, PropertiesExposeErrorsAndDiscardSupersededFailures)
{
    WebView view;
    WebSession session;
    ASSERT_TRUE(session.activate());
    ASSERT_TRUE(session.attachView(&view));
    EXPECT_GT(view.sizeHint().width(), 0);
    EXPECT_GT(view.sizeHint().height(), 0);
    EXPECT_EQ(view.property("backendName").toString(), view.backendName());
    QSignalSpy changed(&view, &WebView::lastErrorChanged);
    QSignalSpy errors(&view, &WebView::errorOccurred);
    const QString invalid(QChar(0));
    EXPECT_FALSE(view.setPreviewHtml(invalid));
    ASSERT_EQ(errors.size(), 1);
    EXPECT_EQ(errors.first().first().toString(), view.property("lastError").toString());
    EXPECT_FALSE(view.setHtml(invalid));
    EXPECT_EQ(errors.size(), 2);
    EXPECT_EQ(changed.size(), 1);
    view.unload();
    EXPECT_EQ(changed.size(), 2);
    EXPECT_TRUE(view.property("lastError").toString().isEmpty());

    int loading = 0;
    QObject::connect(&view, &WebView::lastErrorChanged, &view, [&] {
        if (view.status() == WebView::Status::Loading && view.lastError().isEmpty())
            EXPECT_TRUE(view.setHtml("<p>Latest</p>"));
    });
    QObject::connect(&view, &WebView::statusChanged, &view, [&](WebView::Status status) {
        if (status == WebView::Status::Error)
            EXPECT_TRUE(view.setPreviewHtml("<p>Recovered</p>"));
        if (status == WebView::Status::Loading)
            ++loading;
    });
    EXPECT_FALSE(view.setHtml(invalid));
    EXPECT_EQ(view.status(), WebView::Status::Loading);
    EXPECT_TRUE(view.lastError().isEmpty());
    EXPECT_EQ(errors.size(), 2);
    EXPECT_EQ(changed.size(), 4);
    EXPECT_EQ(loading, 1);
}
} // namespace
