#include <gtest/gtest.h>
#include "compatibility/WindowChromeCompat.h"
#include "components/basicinput/Button.h"
#include "components/dialogs_flyouts/Dialog.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/overlay/OverlayScrim.h"
#include "components/windowing/TitleBar.h"
#include "components/windowing/Window.h"
#include "components/windowing/WindowBackdrop.h"
#include "components/windowing/WindowBackdropMaterial.h"

#include <QApplication>
#include <QGuiApplication>
#include <QImage>
#include <QPalette>
#include <QOperatingSystemVersion>
#include <QPointer>
#include <QSignalSpy>
#include <QScreen>
#include <QTest>
#include <QVBoxLayout>
#include <QWindow>
#include <QWindowStateChangeEvent>
#include <vector>
#ifdef FLUENT_QT_HAS_SPATIAL
#include "components/spatial/SpatialRuntime.h"
#include <QOpenGLFunctions>
#include <QOpenGLWidget>
#endif

// Windows headers define small as a macro; include them after FluentQt declarations.
// zh_CN: Windows 头文件将 small 定义为宏，应在 FluentQt 声明之后包含。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

using fluent::windowing::BackdropBackend;
using fluent::windowing::BackdropEffect;
using fluent::windowing::BackdropSurfaceMode;
using fluent::windowing::Window;

namespace {

bool hasNativeSnapLayouts()
{
    return QGuiApplication::platformName() == QLatin1String("windows")
        && QOperatingSystemVersion::current()
        >= QOperatingSystemVersion(QOperatingSystemVersion::Windows, 10, 0, 22000);
}

LPARAM nativeCaptionPoint(QWidget& window, const QPoint& point, bool screen = true)
{
    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    RECT client = {};
    EXPECT_TRUE(GetClientRect(hwnd, &client));
    POINT native = {qRound(qreal(point.x()) * (client.right - client.left) / window.width()),
        qRound(qreal(point.y()) * (client.bottom - client.top) / window.height())};
    if (screen)
        EXPECT_TRUE(ClientToScreen(hwnd, &native));
    return MAKELPARAM(native.x, native.y);
}

QPoint captionCenter(QWidget& window, QWidget* button)
{
    return button->mapTo(&window, button->rect().center());
}

class CaptionAdapterWindow final : public QWidget {
public:
    CaptionAdapterWindow() : chrome(this)
    {
        resize(360, 240);
        chrome.applyPlatformWindowFlags();
    }

    void setMaximizeButton(QAbstractButton* button)
    {
        auto options = chrome.options();
        options.titleBarRect = QRect(0, 0, width(), 40);
        options.maximizeButton = button;
        options.dragExclusionRects = {button->geometry()};
        chrome.configure(options);
    }

protected:
    bool nativeEvent(const QByteArray& type, void* message, compatibility::FluentNativeEventResult* result) override
    {
        return chrome.handleNativeEvent(type, message, result);
    }

private:
    compatibility::WindowChromeCompat chrome;
};

int nativeBackdropType(HWND hwnd)
{
    using GetAttribute = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);
    const auto getAttribute = reinterpret_cast<GetAttribute>(
        GetProcAddress(GetModuleHandleW(L"dwmapi.dll"), "DwmGetWindowAttribute"));
    int type = -1;
    if (getAttribute)
        getAttribute(hwnd, 38, &type, sizeof(type));
    return type;
}

// Use a real GDI surface so native erase behavior is checked independently of
// QWidget::grab(), which can repaint and conceal a wrong first background.
class NativeEraseSurface final {
public:
    explicit NativeEraseSurface(HWND hwnd)
    {
        if (!GetClientRect(hwnd, &m_rect) || m_rect.right <= 0 || m_rect.bottom <= 0)
            return;
        m_dc = CreateCompatibleDC(nullptr);
        if (!m_dc)
            return;

        BITMAPINFO info = {};
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = m_rect.right;
        info.bmiHeader.biHeight = -m_rect.bottom;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* pixels = nullptr;
        m_bitmap = CreateDIBSection(m_dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!m_bitmap)
            return;
        const auto previous = SelectObject(m_dc, m_bitmap);
        if (previous && previous != HGDI_ERROR)
            m_previousBitmap = previous;
    }

    ~NativeEraseSurface()
    {
        if (m_previousBitmap)
            SelectObject(m_dc, m_previousBitmap);
        if (m_bitmap)
            DeleteObject(m_bitmap);
        if (m_dc)
            DeleteDC(m_dc);
    }

    bool isValid() const { return m_previousBitmap != nullptr; }
    HDC dc() const { return m_dc; }

    bool fill(COLORREF color)
    {
        const HBRUSH brush = CreateSolidBrush(color);
        if (!brush)
            return false;
        const bool filled = FillRect(m_dc, &m_rect, brush) != 0;
        DeleteObject(brush);
        return filled;
    }

    void expectColor(COLORREF color) const
    {
        for (const QPoint point :
            {QPoint(0, 0), QPoint(m_rect.right / 2, m_rect.bottom / 2), QPoint(m_rect.right - 1, m_rect.bottom - 1)}) {
            SCOPED_TRACE(::testing::Message() << "GDI pixel=" << point.x() << ',' << point.y());
            EXPECT_EQ(GetPixel(m_dc, point.x(), point.y()), color);
        }
    }

private:
    NativeEraseSurface(const NativeEraseSurface&) = delete;
    NativeEraseSurface& operator=(const NativeEraseSurface&) = delete;
    RECT m_rect = {};
    HDC m_dc = nullptr;
    HBITMAP m_bitmap = nullptr;
    HGDIOBJ m_previousBitmap = nullptr;
};

class NativeActivationProbeWindow final : public Window {
public:
    int activationCount = 0;
    int deactivationCount = 0;
    int shows = 0;
    int hides = 0;
    int nativeIdChanges = 0;
    int backgroundEraseCount = 0;
    bool lastBackgroundEraseHandled = false;
    QVector<fluent::windowing::BackdropState> paintedStates;
    QVector<int> nativeTypesAtPaint;

    void resetActivationCounts()
    {
        activationCount = 0;
        deactivationCount = 0;
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        paintedStates.append(backdropState());
        nativeTypesAtPaint.append(nativeBackdropType(reinterpret_cast<HWND>(winId())));
        Window::paintEvent(event);
    }

    bool event(QEvent* event) override
    {
        if (event->type() == QEvent::Show)
            ++shows;
        else if (event->type() == QEvent::Hide)
            ++hides;
        else if (event->type() == QEvent::WinIdChange)
            ++nativeIdChanges;
        return Window::event(event);
    }

    bool nativeEvent(const QByteArray& eventType, void* message, compatibility::FluentNativeEventResult* result)
        override
    {
        const auto* nativeMessage = static_cast<MSG*>(message);
        if (nativeMessage && nativeMessage->message == WM_NCACTIVATE) {
            if (nativeMessage->wParam)
                ++activationCount;
            else
                ++deactivationCount;
        }
        if (nativeMessage && nativeMessage->message == WM_ERASEBKGND) {
            ++backgroundEraseCount;
            lastBackgroundEraseHandled = Window::nativeEvent(eventType, message, result);
            return lastBackgroundEraseHandled;
        }
        return Window::nativeEvent(eventType, message, result);
    }
};

#ifdef FLUENT_QT_HAS_SPATIAL
class BackdropProbeOpenGLWidget final : public QOpenGLWidget, protected QOpenGLFunctions {
public:
    explicit BackdropProbeOpenGLWidget(Window* window, QWidget* parent) : QOpenGLWidget(parent), m_window(window)
    {
        auto alphaFormat = format();
        alphaFormat.setAlphaBufferSize(8);
        setFormat(alphaFormat);
        connect(this, &QOpenGLWidget::frameSwapped, this, [this] {
            if (m_lastFrameOpaque)
                nativeTypesAtOpaqueSwap.append(nativeBackdropType(reinterpret_cast<HWND>(m_window->winId())));
        });
    }

    QVector<int> nativeTypesAtOpaqueSwap;

protected:
    void initializeGL() override { initializeOpenGLFunctions(); }

    void paintGL() override
    {
        m_lastFrameOpaque = m_window->backdropState().surfaceMode == BackdropSurfaceMode::SolidOpaque;
        const float channel = m_lastFrameOpaque ? 0.2f : 0.0f;
        glClearColor(channel, channel, channel, m_lastFrameOpaque ? 1.0f : 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }

private:
    Window* m_window;
    bool m_lastFrameOpaque = false;
};
#endif

} // namespace

TEST(WindowsSnapLayoutTest, MaximizeHitTestTracksAvailabilityAndGeometry)
{
    if (!hasNativeSnapLayouts())
        GTEST_SKIP() << "Snap caption integration requires Windows 11 and the Windows platform plugin";
    Window window;
    window.resize(720, 480);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
    auto* maximize = window.findChild<fluent::basicinput::Button*>(QStringLiteral("fluentWindowMaximizeButton"));
    ASSERT_NE(maximize, nullptr);
    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    const auto hit = [&](const QPoint& point) {
        return SendMessageW(hwnd, WM_NCHITTEST, 0, nativeCaptionPoint(window, point));
    };
    EXPECT_EQ(hit(captionCenter(window, maximize)), HTMAXBUTTON);
    for (const auto* name : {"fluentWindowMinimizeButton", "fluentWindowCloseButton"}) {
        auto* button = window.findChild<fluent::basicinput::Button*>(QLatin1String(name));
        ASSERT_NE(button, nullptr);
        EXPECT_EQ(hit(captionCenter(window, button)), HTCLIENT);
    }
    EXPECT_EQ(hit(QPoint(window.width() - 1, 1)), HTTOPRIGHT);
    const QPoint previous = captionCenter(window, maximize);
    window.resize(560, 400);
    QApplication::processEvents();
    EXPECT_NE(captionCenter(window, maximize), previous);
    EXPECT_NE(hit(previous), HTMAXBUTTON);
    EXPECT_EQ(hit(captionCenter(window, maximize)), HTMAXBUTTON);
    window.setLayoutDirection(Qt::RightToLeft);
    QApplication::processEvents();
    EXPECT_EQ(hit(captionCenter(window, maximize)), HTMAXBUTTON);

    maximize->setEnabled(false);
    EXPECT_EQ(hit(captionCenter(window, maximize)), HTCLIENT);
    maximize->setEnabled(true);
    const QPoint hidden = captionCenter(window, maximize);
    maximize->hide();
    EXPECT_NE(hit(hidden), HTMAXBUTTON);
    maximize->show();
    QApplication::processEvents();
    window.setChromeInteractive(false);
    EXPECT_EQ(hit(captionCenter(window, maximize)), HTCLIENT);
    window.setChromeInteractive(true);
    EXPECT_EQ(hit(captionCenter(window, maximize)), HTMAXBUTTON);

    fluent::dialogs_flyouts::Dialog dialog(&window);
    dialog.setAnimationEnabled(false);
    dialog.setModal(true);
    dialog.setFixedSize(280, 160);
    dialog.open();
    QApplication::processEvents();
    EXPECT_NE(hit(captionCenter(window, maximize)), HTMAXBUTTON);
    dialog.close();
    QApplication::processEvents();
    EXPECT_EQ(hit(captionCenter(window, maximize)), HTMAXBUTTON);
    window.showFullScreen();
    QApplication::processEvents();
    EXPECT_NE(hit(captionCenter(window, maximize)), HTMAXBUTTON);
    window.showNormal();
    QApplication::processEvents();
    window.setFixedSize(window.size());
    EXPECT_NE(hit(captionCenter(window, maximize)), HTMAXBUTTON);
}

TEST(WindowsSnapLayoutTest, NativeMousePreservesQtClickAndCancelsOutsideRelease)
{
    if (!hasNativeSnapLayouts())
        GTEST_SKIP() << "Snap caption integration requires Windows 11 and the Windows platform plugin";
    Window window;
    window.resize(720, 480);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
    auto* maximize = window.findChild<fluent::basicinput::Button*>(QStringLiteral("fluentWindowMaximizeButton"));
    ASSERT_NE(maximize, nullptr);
    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    QSignalSpy clicks(maximize, &QAbstractButton::clicked);
    QSignalSpy maximizeRequests(&window, &Window::maximizeRequested);
    QSignalSpy restoreRequests(&window, &Window::restoreRequested);
    const auto press = [&] {
        const LPARAM point = nativeCaptionPoint(window, captionCenter(window, maximize));
        SendMessageW(hwnd, WM_NCMOUSEMOVE, HTMAXBUTTON, point);
        EXPECT_TRUE(maximize->underMouse());
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTMAXBUTTON, point);
        EXPECT_TRUE(maximize->isDown());
        EXPECT_EQ(GetCapture(), hwnd);
    };
    press();
    const LPARAM outside = nativeCaptionPoint(window, QPoint(-12, -12), false);
    SendMessageW(hwnd, WM_MOUSEMOVE, MK_LBUTTON, outside);
    EXPECT_FALSE(maximize->isDown());
    SendMessageW(hwnd, WM_LBUTTONUP, 0, outside);
    EXPECT_EQ(clicks.count(), 0);
    EXPECT_NE(GetCapture(), hwnd);

    press();
    SendMessageW(hwnd, WM_LBUTTONUP, 0, nativeCaptionPoint(window, captionCenter(window, maximize), false));
    EXPECT_EQ(clicks.count(), 1);
    EXPECT_EQ(maximizeRequests.count(), 1);
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isMaximized(); }, 2000));
    press();
    SendMessageW(hwnd, WM_LBUTTONUP, 0, nativeCaptionPoint(window, captionCenter(window, maximize), false));
    EXPECT_EQ(clicks.count(), 2);
    EXPECT_EQ(restoreRequests.count(), 1);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !window.isMaximized(); }, 2000));

    press();
    ReleaseCapture();
    EXPECT_FALSE(maximize->isDown());
    EXPECT_FALSE(maximize->underMouse());
    EXPECT_EQ(clicks.count(), 2);
    press();
    window.setChromeInteractive(false);
    EXPECT_FALSE(maximize->isDown());
    EXPECT_NE(GetCapture(), hwnd);
    EXPECT_EQ(clicks.count(), 2);
    window.setChromeInteractive(true);
    press();
    SendMessageW(hwnd, WM_CANCELMODE, 0, 0);
    EXPECT_FALSE(maximize->isDown());
    EXPECT_NE(GetCapture(), hwnd);
    EXPECT_EQ(clicks.count(), 2);

    fluent::dialogs_flyouts::Dialog dialog(&window);
    dialog.setAnimationEnabled(false);
    dialog.setModal(true);
    dialog.setFixedSize(280, 160);
    const auto connection = QObject::connect(maximize, &QAbstractButton::pressed, &dialog, [&] { dialog.open(); });
    press();
    ASSERT_TRUE(dialog.isVisible());
    SendMessageW(hwnd, WM_LBUTTONUP, 0, nativeCaptionPoint(window, captionCenter(window, maximize), false));
    EXPECT_EQ(clicks.count(), 2) << "A modal surface appearing during press must cancel the underlying action";
    EXPECT_FALSE(maximize->isDown());
    EXPECT_NE(GetCapture(), hwnd);
    QObject::disconnect(connection);
    dialog.close();
}

TEST(WindowsSnapLayoutTest, DestructionDuringPressReleasesNativeCapture)
{
    if (!hasNativeSnapLayouts())
        GTEST_SKIP() << "Snap caption integration requires Windows 11 and the Windows platform plugin";
    QPointer<Window> window = new Window;
    window->resize(720, 480);
    window->show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(window, 2000));
    auto* maximize = window->findChild<fluent::basicinput::Button*>(QStringLiteral("fluentWindowMaximizeButton"));
    ASSERT_NE(maximize, nullptr);
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    const LPARAM point = nativeCaptionPoint(*window, captionCenter(*window, maximize));
    QObject::connect(maximize, &QAbstractButton::pressed, window, [window] { delete window.data(); });
    SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTMAXBUTTON, point);
    EXPECT_TRUE(window.isNull());
    EXPECT_NE(GetCapture(), hwnd);
}

TEST(WindowsSnapLayoutTest, BorrowedControlDeletionAndReplacementClearNativeState)
{
    if (!hasNativeSnapLayouts())
        GTEST_SKIP() << "Snap caption integration requires Windows 11 and the Windows platform plugin";
    CaptionAdapterWindow window;
    const auto makeButton = [&] {
        auto* button = new fluent::basicinput::Button(&window);
        button->setGeometry(250, 0, 46, 36);
        window.setMaximizeButton(button);
        button->show();
        return button;
    };
    auto* first = makeButton();
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    const LPARAM point = nativeCaptionPoint(window, captionCenter(window, first));
    EXPECT_EQ(SendMessageW(hwnd, WM_NCHITTEST, 0, point), HTMAXBUTTON);
    SendMessageW(hwnd, WM_NCMOUSEMOVE, HTMAXBUTTON, point);
    ASSERT_TRUE(first->underMouse());
    delete first;
    EXPECT_EQ(SendMessageW(hwnd, WM_NCHITTEST, 0, point), HTCLIENT);

    QPointer<fluent::basicinput::Button> second = makeButton();
    SendMessageW(hwnd, WM_NCMOUSEMOVE, HTMAXBUTTON, point);
    EXPECT_TRUE(second->underMouse());
    QObject::connect(second, &QAbstractButton::pressed, &window, [second] { delete second.data(); });
    SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTMAXBUTTON, point);
    EXPECT_TRUE(second.isNull());
    EXPECT_NE(GetCapture(), hwnd);
    EXPECT_EQ(SendMessageW(hwnd, WM_NCHITTEST, 0, point), HTCLIENT);

    auto* third = makeButton();
    SendMessageW(hwnd, WM_NCMOUSEMOVE, HTMAXBUTTON, point);
    EXPECT_TRUE(third->underMouse());
    SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTMAXBUTTON, point);
    EXPECT_TRUE(third->isDown());
    auto* replacement = makeButton();
    EXPECT_FALSE(third->isDown());
    EXPECT_NE(GetCapture(), hwnd);
    SendMessageW(hwnd, WM_NCMOUSEMOVE, HTMAXBUTTON, point);
    EXPECT_TRUE(replacement->underMouse());
}

TEST(WindowsWindowOverlayTest, ModalDialogFollowsCaptionMaximizeRestore)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Caption transitions require the Windows desktop platform";

    Window window;
    window.resize(720, 520);
    window.setCustomWindowChromeEnabled(true);
    window.showMaximized();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isMaximized(); }, 2000));

    fluent::dialogs_flyouts::Dialog dialog(&window);
    dialog.setAnimationEnabled(false);
    dialog.setModal(true);
    dialog.setDim(true);
    dialog.setBackdropBlurRadius(0.0);
    dialog.setFixedSize(320, 220);
    dialog.open();
    auto* scrim = window.findChild<fluent::overlay::OverlayScrim*>(QStringLiteral("DialogSmokeScrim"));
    ASSERT_NE(scrim, nullptr);
    QSignalSpy finished(&dialog, &QDialog::finished);
    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    for (int cycle = 0; cycle < 2; ++cycle) {
        for (const bool maximized : {false, true}) {
            SCOPED_TRACE(::testing::Message() << "cycle=" << cycle << ", maximized=" << maximized);
            SendMessageW(hwnd, WM_NCLBUTTONDBLCLK, HTCAPTION, 0);
            ASSERT_TRUE(QTest::qWaitFor([&] { return window.isMaximized() == maximized; }, 2000));
            QApplication::processEvents();
            const QRect expectedSurface = fluent::overlay::overlaySurfaceRect(&window);
            EXPECT_EQ(scrim->geometry(), expectedSurface);
            EXPECT_EQ(expectedSurface, window.rect());
            EXPECT_LE((dialog.geometry().center() - expectedSurface.center()).manhattanLength(), 2);
            EXPECT_TRUE(dialog.isVisible());
            EXPECT_TRUE(scrim->isVisible());
            EXPECT_EQ(finished.count(), 0);
        }
    }
    dialog.close();
    window.close();
}

TEST(WindowsWindowOverlayTest, MaximizedTopEdgeHitTestsAsCaptionAndCaptionButtons)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Native hit-test regression requires the Windows desktop platform";

    Window window;
    window.resize(720, 520);
    window.setCustomWindowChromeEnabled(true);
    window.showMaximized();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isMaximized() && IsZoomed(hwnd) != FALSE; }, 2000));
    QApplication::processEvents();

    auto* maximize = window.findChild<fluent::basicinput::Button*>(QStringLiteral("fluentWindowMaximizeButton"));
    ASSERT_NE(maximize, nullptr);
    const auto hit = [&](const QPoint& point) {
        return SendMessageW(hwnd, WM_NCHITTEST, 0, nativeCaptionPoint(window, point));
    };

    EXPECT_EQ(hit(QPoint(window.width() / 2, 0)), HTCAPTION);
    EXPECT_EQ(hit(QPoint(window.width() / 2, 3)), HTCAPTION);
    EXPECT_EQ(hit(QPoint(0, 0)), HTCAPTION);
    EXPECT_EQ(hit(QPoint(window.width() - 1, 0)), HTCLIENT);
    EXPECT_EQ(hit(QPoint(captionCenter(window, maximize).x(), 0)), hasNativeSnapLayouts() ? HTMAXBUTTON : HTCLIENT);
    EXPECT_EQ(hit(QPoint(0, window.height() / 2)), HTCLIENT);
    EXPECT_EQ(hit(QPoint(window.width() - 1, window.height() / 2)), HTCLIENT);
    EXPECT_EQ(hit(QPoint(window.width() / 2, window.height() - 1)), HTCLIENT);

    window.showNormal();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !window.isMaximized() && IsZoomed(hwnd) == FALSE; }, 2000));
    QApplication::processEvents();

    EXPECT_EQ(hit(QPoint(window.width() / 2, 0)), HTTOP);
    EXPECT_EQ(hit(QPoint(window.width() - 1, 1)), HTTOPRIGHT);
    window.close();

    CaptionAdapterWindow adapter;
    auto* adapterMaximize = new fluent::basicinput::Button(&adapter);
    adapterMaximize->setGeometry(250, 0, 46, 36);
    adapter.setMaximizeButton(adapterMaximize);
    adapter.showMaximized();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&adapter, 2000));
    const HWND adapterHwnd = reinterpret_cast<HWND>(adapter.winId());
    ASSERT_TRUE(QTest::qWaitFor([&] { return adapter.isMaximized() && IsZoomed(adapterHwnd) != FALSE; }, 2000));
    QApplication::processEvents();

    EXPECT_EQ(SendMessageW(adapterHwnd, WM_NCHITTEST, 0, nativeCaptionPoint(adapter, QPoint(20, 0))), HTCAPTION);
    adapter.close();
}

TEST(WindowsWindowBackdropTest, HiddenPreparedWindowKeepsRequestedGeometryDuringChromeConfiguration)
{
#ifdef FLUENT_QT_HAS_SPATIAL
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Prepared native window geometry requires the Windows desktop platform";

    const QSize requestedSize(1180, 760);
    const auto configure = [&](Window& window) {
        window.resize(requestedSize);
        window.setMinimumSize(460, 500);
        window.setCustomWindowChromeEnabled(true);
        window.setChromeInteractive(true);
        window.setBackdropEffect(BackdropEffect::Mica);
        window.titleBar()->setTitleBarHeight(42);
    };

    Window control;
    configure(control);
    ASSERT_EQ(control.size(), requestedSize);
    control.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&control, 2000));
    const QSize exposedSize = control.size();
    control.close();

    Window prepared;
    if (!fluent::spatial::SpatialRuntime::prepareWindow(&prepared))
        GTEST_SKIP() << "This Qt runtime does not require native surface preparation";
    QPointer<QWindow> handle = prepared.windowHandle();
    ASSERT_NE(handle, nullptr);
    const bool hadNativeSurface = handle->handle() != nullptr;
    prepared.resize(requestedSize);
    const QRect requestedGeometry = prepared.geometry();
    configure(prepared);
    EXPECT_EQ(prepared.size(), requestedSize);
    EXPECT_EQ(prepared.geometry(), requestedGeometry);
    EXPECT_EQ(prepared.normalGeometry(), requestedGeometry);
    ASSERT_EQ(prepared.windowHandle(), handle.data());
    EXPECT_EQ(handle->handle() != nullptr, hadNativeSurface);

    prepared.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&prepared, 2000));
    ASSERT_NE(prepared.windowHandle(), nullptr);
    EXPECT_NE(prepared.windowHandle()->handle(), nullptr);
    // Native frame conversion must match the ordinary window, without fixed DPI assumptions.
    // zh_CN: 原生边框换算应与普通窗口一致，不硬编码 DPI 或边框像素。
    EXPECT_EQ(prepared.size(), exposedSize);
    prepared.close();
#else
    GTEST_SKIP() << "Requires the Spatial target";
#endif
}

TEST(WindowsWindowGeometryTest, MaximizedClientStaysInsideProposedMonitorRect)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Native client bounds require the Windows desktop platform";

    Window window;
    window.setBackdropEffect(BackdropEffect::Solid);
    window.showMaximized();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
    const HWND hwnd = reinterpret_cast<HWND>(window.winId());
    ASSERT_TRUE(IsZoomed(hwnd));
    RECT previous{};
    ASSERT_TRUE(GetWindowRect(hwnd, &previous));
    auto checkProposal = [&](const RECT& proposed, const RECT& expected) {
        SCOPED_TRACE(::testing::Message()
            << "proposal " << proposed.left << ',' << proposed.top << " to " << proposed.right << ','
            << proposed.bottom);
        WINDOWPOS position{hwnd, nullptr, proposed.left, proposed.top, proposed.right - proposed.left,
            proposed.bottom - proposed.top, 0};
        NCCALCSIZE_PARAMS parameters{{proposed, previous, previous}, &position};
        SendMessageW(hwnd, WM_NCCALCSIZE, TRUE, reinterpret_cast<LPARAM>(&parameters));
        EXPECT_TRUE(EqualRect(&parameters.rgrc[0], &expected))
            << "client " << parameters.rgrc[0].left << ',' << parameters.rgrc[0].top << " to "
            << parameters.rgrc[0].right << ',' << parameters.rgrc[0].bottom;
    };

    std::vector<HMONITOR> monitors;
    ASSERT_TRUE(EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR monitor, HDC, LPRECT, LPARAM data) -> BOOL {
            reinterpret_cast<std::vector<HMONITOR>*>(data)->push_back(monitor);
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&monitors)));
    ASSERT_FALSE(monitors.empty());
    for (const auto monitor : monitors) {
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        ASSERT_TRUE(GetMonitorInfoW(monitor, &info));
        RECT partial = info.rcWork;
        InflateRect(&partial, -12, -12);
        checkProposal(partial, partial);
        checkProposal(info.rcMonitor, info.rcWork);
    }
    // Windows can still report a maximized HWND while negotiating an iconic or restored rectangle.
    // zh_CN: 协商最小化或还原矩形时，HWND 仍可能报告最大化。
    const RECT iconic{-32000, -32000, -31840, -31972};
    checkProposal(iconic, iconic);
}

TEST(WindowsWindowGeometryTest, NativeRestorePresentsMaximizedAndFullScreenContent)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Native restore requires the Windows desktop platform";

    const auto verifyRestore = [](QScreen* screen, bool fullScreen) {
        SCOPED_TRACE(screen->name().toStdString());
        SCOPED_TRACE(fullScreen);
        Window window;
        window.setBackdropEffect(BackdropEffect::Solid);
        auto* content = new QWidget;
        content->setAutoFillBackground(true);
        const QColor marker(32, 103, 168);
        QPalette colors = content->palette();
        colors.setColor(QPalette::Window, marker);
        content->setPalette(colors);
        window.setContentWidget(content);
        const QRect workArea = screen->availableGeometry();
        QRect initial(QPoint(), QSize(480, 320).boundedTo(workArea.size()));
        initial.moveCenter(workArea.center());
        window.setGeometry(initial);
        window.show();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        ASSERT_EQ(window.windowHandle()->screen(), screen);
        if (fullScreen)
            window.showFullScreen();
        else
            window.showMaximized();
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&window));
        window.requestForegroundActivation();
        const HWND hwnd = reinterpret_cast<HWND>(window.winId());
        // Read the desktop pixel on the requested monitor without triggering a paint.
        // zh_CN: 在目标显示器上读取已呈现的桌面像素，不触发窗口补绘。
        const auto hasContent = [&] {
            RECT rect{};
            if (!GetClientRect(hwnd, &rect) || rect.right < 2 || rect.bottom < 2)
                return false;
            POINT point{rect.right / 2, rect.bottom / 2};
            if (!ClientToScreen(hwnd, &point))
                return false;
            const auto dc = GetDC(nullptr);
            if (!dc)
                return false;
            const auto pixel = GetPixel(dc, point.x, point.y);
            ReleaseDC(nullptr, dc);
            return pixel == RGB(marker.red(), marker.green(), marker.blue());
        };
        ASSERT_TRUE(QTest::qWaitFor(hasContent, 3000));
        const auto hasExpectedPlacement = [&] {
            const QRect target = fullScreen ? screen->geometry() : screen->availableGeometry();
            if (window.size() != target.size() || window.isMinimized()
                || (fullScreen ? !window.isFullScreen() : !window.isMaximized()))
                return false;
            RECT client{};
            POINT origin{};
            MONITORINFO info{};
            info.cbSize = sizeof(info);
            if (!GetClientRect(hwnd, &client) || !ClientToScreen(hwnd, &origin)
                || !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL), &info))
                return false;
            OffsetRect(&client, origin.x, origin.y);
            return EqualRect(&client, fullScreen ? &info.rcMonitor : &info.rcWork) != FALSE;
        };
        ASSERT_TRUE(QTest::qWaitFor(hasExpectedPlacement, 3000));
        const QSize shownSize = window.size();
        const QPointer<QWindow> handle = window.windowHandle();
        SendMessageW(hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
        ASSERT_TRUE(QTest::qWaitFor([&] { return IsIconic(hwnd) && window.isMinimized(); }, 2000));
        ShowWindow(hwnd, SW_RESTORE);
        ASSERT_TRUE(QTest::qWaitFor([&] { return !IsIconic(hwnd) && handle && handle->isExposed(); }, 3000));
        EXPECT_EQ(window.windowHandle(), handle.data());
        EXPECT_EQ(handle->screen(), screen);
        EXPECT_EQ(reinterpret_cast<HWND>(window.internalWinId()), hwnd);
        EXPECT_TRUE(QTest::qWaitFor(hasExpectedPlacement, 3000));
        EXPECT_EQ(window.size(), shownSize);
        EXPECT_TRUE(QTest::qWaitFor(hasContent, 3000));
    };
    const auto screens = QGuiApplication::screens();
    ASSERT_FALSE(screens.isEmpty());
    for (auto* screen : screens) {
        verifyRestore(screen, false);
        verifyRestore(screen, true);
    }
}

TEST(WindowsWindowGeometryTest, FirstShowKeepsRequestedClientSizeAndLaterSystemSizes)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Native client geometry requires the Windows desktop platform";

    const QRect available = QGuiApplication::primaryScreen()->availableGeometry();
    // Sizes stay above Window's minimum and inside a 1080p screen at 2x, so any
    // change comes from the platform rather than a size constraint.
    // zh_CN: 尺寸大于 Window 最小尺寸且在 2 倍 1080p 屏幕内，任何变化都来自平台而非尺寸约束。
    const QSize change(41, -3);
    for (const bool customChrome : {true, false}) {
        for (const QSize requested : {QSize(640, 503), QSize(723, 511)}) {
            if (requested.width() + change.width() > available.width() || requested.height() > available.height())
                GTEST_SKIP() << "The primary screen's available area is too small at this scale";
            for (const bool maximized : {false, true}) {
                SCOPED_TRACE(::testing::Message()
                    << "customChrome=" << customChrome << " size=" << requested.width() << "x" << requested.height()
                    << " maximized=" << maximized);
                Window window;
                ASSERT_TRUE(window.customWindowChromeEnabled());
                // Disabling custom chrome restores the native caption and frame flags it replaced.
                // zh_CN: 关闭自定义 chrome 会恢复其替换的原生标题栏与边框标志。
                window.setCustomWindowChromeEnabled(customChrome);
                if (customChrome)
                    EXPECT_TRUE(window.windowFlags().testFlag(Qt::CustomizeWindowHint));
                else
                    EXPECT_EQ(window.windowFlags(), QWidget().windowFlags());
                window.resize(requested);
                window.move(available.center() - QPoint(requested.width() / 2, requested.height() / 2));
                // Both first-show paths create the native surface. Neither may
                // keep a client extent enlarged by the system frame.
                // zh_CN: 两种首次显示都会创建原生表面，均不能保留计入系统边框后放大的客户区。
                if (maximized) {
                    window.showMaximized();
                    ASSERT_TRUE(QTest::qWaitFor([&] { return window.isMaximized(); }, 2000));
                    window.showNormal();
                } else {
                    window.show();
                }
                ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
                ASSERT_TRUE(QTest::qWaitFor([&] { return !window.isMaximized(); }, 2000));
                QTest::qWait(100);
                EXPECT_EQ(window.size(), requested) << "first-show size " << window.width() << "x" << window.height();
                const auto hwnd = reinterpret_cast<HWND>(window.winId());
                EXPECT_EQ((GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION, !customChrome);
                const qreal dpr = window.windowHandle()->devicePixelRatio();
                RECT client{};
                ASSERT_TRUE(GetClientRect(hwnd, &client));
                EXPECT_NEAR(client.right, requested.width() * dpr, 1.0);
                EXPECT_NEAR(client.bottom, requested.height() * dpr, 1.0);

                // The creation correction is one-shot: a later system resize of
                // the visible window must reach QWidget unchanged.
                // zh_CN: 创建期修正只生效一次；可见窗口之后的系统缩放须原样到达 QWidget。
                RECT outer{};
                ASSERT_TRUE(GetWindowRect(hwnd, &outer));
                const QSize later = requested + change;
                const int frameWidth = (outer.right - outer.left) - client.right;
                const int frameHeight = (outer.bottom - outer.top) - client.bottom;
                ASSERT_TRUE(SetWindowPos(hwnd, nullptr, 0, 0, qRound(later.width() * dpr) + frameWidth,
                    qRound(later.height() * dpr) + frameHeight, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE));
                EXPECT_TRUE(QTest::qWaitFor(
                    [&] {
                        return qAbs(window.width() - later.width()) <= 1 && qAbs(window.height() - later.height()) <= 1;
                    },
                    2000))
                    << "system size " << window.width() << "x" << window.height();
                window.close();
            }
        }
    }
}

TEST(WindowsWindowBackdropTest, SolidFirstShowPreparesNativeThemeBackground)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Native first-show background requires the Windows desktop platform";

    const auto globalTheme = fluent::FluentElement::currentTheme();
    for (const bool customChrome : {false, true}) {
        for (const auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
            SCOPED_TRACE(::testing::Message() << "customChrome=" << customChrome << ", theme=" << theme);
            NativeActivationProbeWindow window;
            window.setCustomWindowChromeEnabled(customChrome);
            window.setProperty("fluentThemeOverride", static_cast<int>(theme));
            window.setBackdropEffect(BackdropEffect::Solid);
            window.onThemeUpdated();
            window.resize(640, 480);
            window.move(100, 100);
            const WId firstId = window.winId();
            const auto hwnd = reinterpret_cast<HWND>(firstId);
            QPointer<QWindow> firstHandle = window.windowHandle();
            ASSERT_NE(firstHandle, nullptr);
            const QRect firstGeometry = window.geometry();
            const Qt::WindowFlags firstFlags = window.windowFlags();
            const bool firstAlpha = window.testAttribute(Qt::WA_TranslucentBackground);
            const auto classBrush = GetClassLongPtrW(hwnd, GCLP_HBRBACKGROUND);
            EXPECT_EQ(window.effectiveTheme(), theme);
            EXPECT_EQ(fluent::FluentElement::currentTheme(), globalTheme);
            ASSERT_TRUE(window.paintedStates.isEmpty());

            NativeEraseSurface surface(hwnd);
            ASSERT_TRUE(surface.isValid());
            ASSERT_TRUE(surface.fill(RGB(211, 23, 173)));
            const auto eraseCount = window.backgroundEraseCount;
            EXPECT_EQ(SendMessageW(hwnd, WM_ERASEBKGND, reinterpret_cast<WPARAM>(surface.dc()), 0), 1);
            EXPECT_EQ(window.backgroundEraseCount, eraseCount + 1);
            EXPECT_TRUE(window.lastBackgroundEraseHandled);
            const QColor expected = window.themeBackdrop(false);
            surface.expectColor(RGB(expected.red(), expected.green(), expected.blue()));
            EXPECT_TRUE(window.paintedStates.isEmpty())
                << "The native theme base must be ready before the first Qt paint";

            QSignalSpy visibilitySpy(firstHandle, &QWindow::visibleChanged);
            window.shows = window.hides = window.nativeIdChanges = 0;
            window.show();
            ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
            EXPECT_EQ(window.winId(), firstId);
            EXPECT_EQ(window.windowHandle(), firstHandle);
            EXPECT_EQ(window.geometry(), firstGeometry);
            EXPECT_EQ(window.windowFlags(), firstFlags);
            EXPECT_EQ(window.testAttribute(Qt::WA_TranslucentBackground), firstAlpha);
            EXPECT_EQ(window.shows, 1);
            EXPECT_EQ(window.hides, 0);
            EXPECT_EQ(window.nativeIdChanges, 0);
            ASSERT_EQ(visibilitySpy.count(), 1);
            EXPECT_TRUE(visibilitySpy.first().first().toBool());
            EXPECT_EQ(GetClassLongPtrW(hwnd, GCLP_HBRBACKGROUND), classBrush)
                << "Preparing one window must not replace Qt's shared window-class brush";
            window.close();
        }
    }
}

TEST(WindowsWindowBackdropTest, NativeErasePaintsFallbackAndPreservesCompositedPixels)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "Native erase behavior requires the Windows desktop platform";

    constexpr COLORREF sentinel = RGB(211, 23, 173);
    for (const bool customChrome : {false, true}) {
        for (const auto effect : {BackdropEffect::Mica, BackdropEffect::Acrylic}) {
            SCOPED_TRACE(
                ::testing::Message() << "customChrome=" << customChrome << ", effect=" << static_cast<int>(effect));
            NativeActivationProbeWindow window;
            window.setCustomWindowChromeEnabled(customChrome);
            window.setBackdropEffect(effect);
            window.resize(640, 480);
            const auto hwnd = reinterpret_cast<HWND>(window.winId());
            ASSERT_EQ(window.backdropState().surfaceMode, BackdropSurfaceMode::PaintedOpaque);
            NativeEraseSurface pendingSurface(hwnd);
            ASSERT_TRUE(pendingSurface.isValid());
            ASSERT_TRUE(pendingSurface.fill(sentinel));
            EXPECT_EQ(SendMessageW(hwnd, WM_ERASEBKGND, reinterpret_cast<WPARAM>(pendingSurface.dc()), 0), 1);
            EXPECT_TRUE(window.lastBackgroundEraseHandled);
            const auto& colors = window.themeColors();
            auto material = fluent::windowing::WindowBackdropMaterialOptions::forTheme(
                window.effectiveThemeUsesDarkAppearance(), colors.bgCanvas, colors.accentDefault);
            material.effect = effect;
            material.active = false;
            const QColor fallback = fluent::windowing::WindowBackdropMaterial::opaqueBaseColor(material);
            pendingSurface.expectColor(RGB(fallback.red(), fallback.green(), fallback.blue()));
            EXPECT_TRUE(window.paintedStates.isEmpty());

            // A hidden cache render does not initialize the native surface.
            QImage cache(window.size(), QImage::Format_ARGB32_Premultiplied);
            cache.fill(Qt::transparent);
            window.render(&cache);
            EXPECT_EQ(cache.pixelColor(cache.rect().center()).alpha(), 255);
            ASSERT_TRUE(pendingSurface.fill(sentinel));
            EXPECT_EQ(SendMessageW(hwnd, WM_ERASEBKGND, reinterpret_cast<WPARAM>(pendingSurface.dc()), 0), 1);
            pendingSurface.expectColor(RGB(fallback.red(), fallback.green(), fallback.blue()));
            window.paintedStates.clear();
            window.nativeTypesAtPaint.clear();

            window.show();
            ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
            ASSERT_TRUE(QTest::qWaitFor([&] { return !window.paintedStates.isEmpty(); }, 2000));
            NativeEraseSurface exposedSurface(hwnd);
            ASSERT_TRUE(exposedSurface.isValid());
            const auto expectWarmPixelsPreserved = [&] {
                ASSERT_TRUE(exposedSurface.fill(sentinel));
                const auto paintCount = window.paintedStates.size();
                const auto eraseCount = window.backgroundEraseCount;
                EXPECT_EQ(SendMessageW(hwnd, WM_ERASEBKGND, reinterpret_cast<WPARAM>(exposedSurface.dc()), 0), 1);
                EXPECT_EQ(window.backgroundEraseCount, eraseCount + 1);
                EXPECT_TRUE(window.lastBackgroundEraseHandled);
                exposedSurface.expectColor(sentinel);
                EXPECT_EQ(window.paintedStates.size(), paintCount)
                    << "WM_ERASEBKGND must not dispatch Qt paint or OpenGL composition";
                EXPECT_EQ(reinterpret_cast<HWND>(window.winId()), hwnd);
            };
            expectWarmPixelsPreserved();

            // Effect and local-theme changes must keep the submitted surface warm,
            // both while a repaint is queued and after its new pixels are submitted.
            for (const auto nextEffect : {BackdropEffect::Solid, effect}) {
                SCOPED_TRACE(static_cast<int>(nextEffect));
                const auto paintCount = window.paintedStates.size();
                window.setBackdropEffect(nextEffect);
                expectWarmPixelsPreserved();
                ASSERT_TRUE(QTest::qWaitFor([&] { return window.paintedStates.size() > paintCount; }, 2000));
                expectWarmPixelsPreserved();
            }
            for (const auto theme : {fluent::FluentElement::Dark, fluent::FluentElement::Light}) {
                SCOPED_TRACE(static_cast<int>(theme));
                const auto paintCount = window.paintedStates.size();
                window.setProperty("fluentThemeOverride", static_cast<int>(theme));
                window.onThemeUpdated();
                expectWarmPixelsPreserved();
                ASSERT_TRUE(QTest::qWaitFor([&] { return window.paintedStates.size() > paintCount; }, 2000));
                expectWarmPixelsPreserved();
            }
            window.close();
        }
    }
}

TEST(WindowsWindowBackdropTest, EffectChangesPreserveNativeWindowWithoutActivationCompensation)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "DWM effect transitions require the Windows desktop platform";

    for (const bool withOpenGL : {false, true}) {
#ifndef FLUENT_QT_HAS_SPATIAL
        if (withOpenGL)
            break;
#endif
        SCOPED_TRACE(::testing::Message() << "withOpenGL=" << withOpenGL);
        NativeActivationProbeWindow window;
        if (!window.backdropCapabilities().nativeMica || !window.backdropCapabilities().nativeAcrylic)
            GTEST_SKIP() << "This Windows session does not support DWM Mica and Acrylic";
        auto* content = new QWidget;
        auto* layout = new QVBoxLayout(content);
        auto* focusButton = new fluent::basicinput::Button(QStringLiteral("Keep focus"), content);
        layout->addWidget(focusButton);
#ifdef FLUENT_QT_HAS_SPATIAL
        BackdropProbeOpenGLWidget* glSurface = nullptr;
        if (withOpenGL) {
            glSurface = new BackdropProbeOpenGLWidget(&window, content);
            glSurface->setFixedHeight(96);
            layout->addWidget(glSurface);
        }
#endif
        layout->addStretch();
        window.setContentWidget(content);
        window.setBackdropEffect(BackdropEffect::Mica);
        window.resize(640, 500);
        window.show();
        window.requestForegroundActivation();
        ASSERT_TRUE(QTest::qWaitForWindowActive(&window, 2000));
        QTest::qWait(100);
        ASSERT_EQ(window.backdropState().backend, BackdropBackend::DwmSystemBackdrop);
#ifdef FLUENT_QT_HAS_SPATIAL
        if (glSurface)
            ASSERT_TRUE(QTest::qWaitFor([&] { return glSurface->isValid(); }, 3000));
#endif
        focusButton->setFocus(Qt::OtherFocusReason);
        ASSERT_TRUE(QTest::qWaitFor([&] { return focusButton->hasFocus(); }, 1000));
        const auto firstId = window.winId();
        QPointer<QWindow> firstHandle = window.windowHandle();
        const QRect firstGeometry = window.geometry();
        const Qt::WindowFlags firstFlags = window.windowFlags();
        const bool firstAlpha = window.testAttribute(Qt::WA_TranslucentBackground);
        const auto hwnd = reinterpret_cast<HWND>(firstId);
        QSignalSpy visibilitySpy(firstHandle, &QWindow::visibleChanged);
        window.shows = window.hides = window.nativeIdChanges = 0;

        for (BackdropEffect effect : {BackdropEffect::Acrylic, BackdropEffect::Mica, BackdropEffect::Solid,
                 BackdropEffect::Mica, BackdropEffect::Solid, BackdropEffect::Acrylic}) {
            SCOPED_TRACE(static_cast<int>(effect));
            window.resetActivationCounts();
            window.paintedStates.clear();
            window.nativeTypesAtPaint.clear();
#ifdef FLUENT_QT_HAS_SPATIAL
            if (glSurface)
                glSurface->nativeTypesAtOpaqueSwap.clear();
#endif
            const int previousNativeType = nativeBackdropType(hwnd);
            window.setBackdropEffect(effect);
            // Check the setter synchronously: a fake NCACTIVATE round-trip may
            // flash the material even though real keyboard focus never changes.
            EXPECT_EQ(window.deactivationCount, 0);
            EXPECT_EQ(window.activationCount, 0);
            const bool solid = effect == BackdropEffect::Solid;
            const int expectedNativeType = solid ? 1 : (effect == BackdropEffect::Mica ? 2 : 3);
            if (solid) {
                EXPECT_TRUE(window.paintedStates.isEmpty())
                    << "The setter must schedule painting without reentering native presentation";
                EXPECT_EQ(window.backdropState().surfaceMode, BackdropSurfaceMode::SolidOpaque);
                EXPECT_EQ(nativeBackdropType(hwnd), previousNativeType)
                    << "The old material must remain until a real opaque frame is submitted";
            }
            ASSERT_TRUE(QTest::qWaitFor(
                [&] { return nativeBackdropType(hwnd) == expectedNativeType && !window.paintedStates.isEmpty(); },
                2000));
            if (solid) {
                EXPECT_EQ(window.paintedStates.first().surfaceMode, BackdropSurfaceMode::SolidOpaque);
                EXPECT_EQ(window.nativeTypesAtPaint.first(), previousNativeType)
                    << "The old material must protect the last transparent frame until the "
                       "opaque replacement is submitted";
#ifdef FLUENT_QT_HAS_SPATIAL
                if (glSurface)
                    EXPECT_TRUE(glSurface->nativeTypesAtOpaqueSwap.contains(previousNativeType))
                        << "Opaque GL composition must swap before native material removal";
#endif
            }
            EXPECT_EQ(window.deactivationCount, 0);
            EXPECT_EQ(window.activationCount, 0);
            EXPECT_EQ(window.winId(), firstId);
            EXPECT_EQ(window.windowHandle(), firstHandle);
            EXPECT_EQ(window.geometry(), firstGeometry);
            EXPECT_EQ(window.windowFlags(), firstFlags);
            EXPECT_EQ(window.testAttribute(Qt::WA_TranslucentBackground), firstAlpha);
            EXPECT_EQ(GetActiveWindow(), hwnd);
            EXPECT_EQ(QApplication::focusWidget(), focusButton);
            EXPECT_EQ(window.shows, 0);
            EXPECT_EQ(window.hides, 0);
            EXPECT_EQ(window.nativeIdChanges, 0);
            EXPECT_TRUE(visibilitySpy.isEmpty());

            const auto state = window.backdropState();
            EXPECT_EQ(state.requestedEffect, effect);
            EXPECT_EQ(state.effectiveEffect, effect);
            EXPECT_EQ(state.surfaceMode,
                solid ? BackdropSurfaceMode::SolidOpaque : BackdropSurfaceMode::CompositedTransparent);
            EXPECT_EQ(state.platformApplied, !solid);
            EXPECT_EQ(nativeBackdropType(hwnd), expectedNativeType);
            for (int i = 0; i < window.paintedStates.size(); ++i) {
                EXPECT_EQ(window.paintedStates.at(i), state);
                if (solid) {
                    EXPECT_TRUE(window.nativeTypesAtPaint.at(i) == previousNativeType
                        || window.nativeTypesAtPaint.at(i) == expectedNativeType);
                } else {
                    EXPECT_EQ(window.nativeTypesAtPaint.at(i), expectedNativeType)
                        << "The first transparent paint must already have its native material";
                }
            }

            // The first requested backing-store render must match the typed
            // surface contract, including Solid after a transparent material.
            const QImage rendered = window.grab().toImage();
            ASSERT_FALSE(rendered.isNull());
            const QColor pixel = rendered.pixelColor(rendered.width() / 2, rendered.height() - 20);
            EXPECT_EQ(pixel.alpha(), solid ? 255 : 0);
        }
        window.close();
    }
}

TEST(WindowsWindowBackdropTest, SuspendedUpdatesKeepMaterialUntilOpaqueFrameCommits)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "DWM presentation ordering requires the Windows desktop platform";

    NativeActivationProbeWindow window;
    if (!window.backdropCapabilities().nativeMica || !window.backdropCapabilities().nativeAcrylic)
        GTEST_SKIP() << "This Windows session does not support DWM Mica and Acrylic";
    window.resize(520, 420);
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
    QTest::qWait(100);
    const auto hwnd = reinterpret_cast<HWND>(window.winId());

    for (BackdropEffect material : {BackdropEffect::Mica, BackdropEffect::Acrylic}) {
        SCOPED_TRACE(static_cast<int>(material));
        window.setBackdropEffect(material);
        QTest::qWait(50);
        const int materialType = nativeBackdropType(hwnd);
        ASSERT_EQ(materialType, material == BackdropEffect::Mica ? 2 : 3);
        window.setUpdatesEnabled(false);
        window.paintedStates.clear();
        window.nativeTypesAtPaint.clear();
        window.setBackdropEffect(BackdropEffect::Solid);
        EXPECT_EQ(window.backdropState().surfaceMode, BackdropSurfaceMode::SolidOpaque);
        EXPECT_EQ(nativeBackdropType(hwnd), materialType);
        EXPECT_TRUE(window.paintedStates.isEmpty());
        QTest::qWait(30);
        EXPECT_EQ(window.backdropState().surfaceMode, BackdropSurfaceMode::SolidOpaque);
        EXPECT_TRUE(window.paintedStates.isEmpty());
        EXPECT_EQ(nativeBackdropType(hwnd), materialType) << "No opaque frame was submitted while painting is disabled";

        window.setUpdatesEnabled(true);
        EXPECT_EQ(nativeBackdropType(hwnd), materialType);
        QImage cache(window.size(), QImage::Format_ARGB32_Premultiplied);
        cache.fill(Qt::transparent);
        window.render(&cache);
        EXPECT_EQ(cache.pixelColor(cache.rect().center()).alpha(), 255);
        EXPECT_EQ(nativeBackdropType(hwnd), materialType) << "A cache capture cannot release the native material";
        window.paintedStates.clear();
        window.nativeTypesAtPaint.clear();
        ASSERT_TRUE(QTest::qWaitFor([&] { return nativeBackdropType(hwnd) == 1; }, 1000));
        ASSERT_FALSE(window.paintedStates.isEmpty());
        EXPECT_EQ(window.paintedStates.first().surfaceMode, BackdropSurfaceMode::SolidOpaque);
        EXPECT_EQ(window.nativeTypesAtPaint.first(), materialType);
    }

    // Replacing a deferred Solid request must not remove the newer material.
    window.setBackdropEffect(BackdropEffect::Acrylic);
    QTest::qWait(30);
    window.setUpdatesEnabled(false);
    window.setBackdropEffect(BackdropEffect::Solid);
    EXPECT_EQ(nativeBackdropType(hwnd), 3);
    window.setBackdropEffect(BackdropEffect::Mica);
    EXPECT_EQ(nativeBackdropType(hwnd), 2);
    window.setUpdatesEnabled(true);
    QTest::qWait(50);
    EXPECT_EQ(window.backdropState().surfaceMode, BackdropSurfaceMode::CompositedTransparent);
    EXPECT_EQ(nativeBackdropType(hwnd), 2);

    // A hidden surface cannot submit a replacement until it is exposed again.
    window.hide();
    window.setBackdropEffect(BackdropEffect::Solid);
    EXPECT_EQ(nativeBackdropType(hwnd), 2);
    window.paintedStates.clear();
    window.nativeTypesAtPaint.clear();
    window.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&window, 2000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return nativeBackdropType(hwnd) == 1; }, 1000));
    ASSERT_FALSE(window.paintedStates.isEmpty());
    EXPECT_EQ(window.nativeTypesAtPaint.first(), 2);

    // Synchronous observers may supersede the effect while the safe state is published.
    window.setBackdropEffect(BackdropEffect::Acrylic);
    QTest::qWait(30);
    const auto connection = QObject::connect(&window, &Window::backdropStateChanged, &window,
        [&](const fluent::windowing::BackdropState& state) {
            if (state.surfaceMode == BackdropSurfaceMode::SolidOpaque) {
                window.reapplySystemBackdrop();
                EXPECT_EQ(nativeBackdropType(hwnd), 3)
                    << "Reentrant native repair must honor the pending opaque commit";
                window.setBackdropEffect(BackdropEffect::Mica);
            }
        });
    window.setBackdropEffect(BackdropEffect::Solid);
    QObject::disconnect(connection);
    QTest::qWait(30);
    EXPECT_EQ(window.backdropEffect(), BackdropEffect::Mica);
    EXPECT_EQ(window.backdropState().surfaceMode, BackdropSurfaceMode::CompositedTransparent);
    EXPECT_EQ(nativeBackdropType(hwnd), 2);
    window.close();
}

TEST(WindowsWindowBackdropTest, StateChangesDoNotRepeatActivationCompensation)
{
    if (QGuiApplication::platformName() != QLatin1String("windows"))
        GTEST_SKIP() << "DWM activation regression requires the Windows desktop platform";

    NativeActivationProbeWindow window;
    if (!window.backdropCapabilities().nativeMica || !window.backdropCapabilities().nativeAcrylic)
        GTEST_SKIP() << "This Windows session does not support DWM Mica and Acrylic";

    window.setBackdropEffect(BackdropEffect::Mica);
    window.resize(520, 500);
    window.show();
    window.requestForegroundActivation();
    if (!QTest::qWaitForWindowActive(&window, 2000))
        GTEST_SKIP() << "The desktop did not activate the DWM probe window";

    // Let first-show backdrop priming and native chrome repair finish before observing runtime work.
    QTest::qWait(100);
    if (window.backdropState().backend != BackdropBackend::DwmSystemBackdrop)
        GTEST_SKIP() << "DWM did not accept a native backdrop in this session";

    ASSERT_NE(window.windowHandle(), nullptr);
    const auto hwnd = reinterpret_cast<HWND>(window.windowHandle()->winId());
    ASSERT_NE(hwnd, nullptr);
    ASSERT_EQ(GetActiveWindow(), hwnd);

    // Positive control: observe the same synchronous messages as DWM's first-show compensation.
    // These change non-client painting only; they do not transfer keyboard focus.
    window.resetActivationCounts();
    SendMessageW(hwnd, WM_NCACTIVATE, FALSE, 0);
    SendMessageW(hwnd, WM_NCACTIVATE, TRUE, 0);
    ASSERT_GT(window.deactivationCount, 0);
    ASSERT_GT(window.activationCount, 0);
    ASSERT_EQ(GetActiveWindow(), hwnd);

    for (BackdropEffect effect : {BackdropEffect::Mica, BackdropEffect::Acrylic}) {
        SCOPED_TRACE(static_cast<int>(effect));
        window.setBackdropEffect(effect);
        QTest::qWait(50);
        ASSERT_EQ(window.backdropState().backend, BackdropBackend::DwmSystemBackdrop);

        // Inject only the Qt notification, so real desktop activation cannot mask the regression.
        for (Qt::WindowStates oldState : {Qt::WindowStates(Qt::WindowNoState), Qt::WindowStates(Qt::WindowMaximized),
                 Qt::WindowStates(Qt::WindowFullScreen)}) {
            SCOPED_TRACE(static_cast<int>(oldState));
            ASSERT_EQ(GetActiveWindow(), hwnd);
            window.resetActivationCounts();
            QWindowStateChangeEvent stateChange(oldState);
            QApplication::sendEvent(&window, &stateChange);
            QTest::qWait(50);

            EXPECT_EQ(window.deactivationCount, 0)
                << "Runtime window-state changes must not repeat first-show DWM compensation";
            EXPECT_EQ(GetActiveWindow(), hwnd);
            EXPECT_EQ(window.backdropState().backend, BackdropBackend::DwmSystemBackdrop);
        }
    }
    window.close();
}
