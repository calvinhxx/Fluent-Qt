#include "WebHost_p.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPointer>
#include <QStandardPaths>
#include <QWidget>
#include <QWindow>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <WebView2.h>
#include <wrl.h>
#include <algorithm>
#include <string>
#include <string_view>

namespace fluentqt_webview::detail {
// Private hook for the patched engine. Use the entire executable path, not just its file name.
// zh_CN: 使用完整可执行文件路径区分同名程序，浏览器数据仅保存在本机。
std::wstring fluentqt_webview2_data_folder()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QString executable = QCoreApplication::applicationFilePath();
    if (base.isEmpty() || executable.isEmpty())
        return {};
    const QString canonical = QFileInfo(executable).canonicalFilePath();
    const auto id =
        QCryptographicHash::hash((canonical.isEmpty() ? executable : canonical).toUtf8(), QCryptographicHash::Sha256)
            .toHex();
    const QString path = QDir(base).filePath(QStringLiteral("FluentQt/WebBridge/") + QString::fromLatin1(id));
    if (!QDir().mkpath(path))
        return {};
    return QDir::toNativeSeparators(path).toStdWString();
}
} // namespace fluentqt_webview::detail

namespace compatibility::detail {
namespace {
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

bool matchesInlineDocument(std::wstring_view uri, const QByteArray& html)
{
    // NavigateToString may report the encoded document at NavigationStarting even
    // when the resulting page has an about:blank source. Accept only our own bytes.
    // zh_CN: 部分 WebView2 在导航开始时报告编码后的文档，只允许宿主刚提交的内容。
    if (html.isEmpty())
        return false;
    if (uri == L"about:blank")
        return true;
    constexpr std::wstring_view prefix = L"data:text/html;charset=utf-8;base64,";
    if (uri.substr(0, prefix.size()) != prefix)
        return false;
    uri.remove_prefix(prefix.size());
    const auto encoded = html.toBase64();
    return std::equal(uri.begin(), uri.end(), encoded.cbegin(), encoded.cend());
}

HRESULT restrictNavigation(ICoreWebView2NavigationStartingEventArgs* args, InlineNavigation& requests)
{
    LPWSTR uri = nullptr;
    const bool local = SUCCEEDED(args->get_Uri(&uri)) && uri && matchesInlineDocument(uri, requests.pendingHtml());
    CoTaskMemFree(uri);
    if (!local)
        return args->put_Cancel(TRUE);
#ifdef __ICoreWebView2NavigationStartingEventArgs3_INTERFACE_DEFINED__
    ComPtr<ICoreWebView2NavigationStartingEventArgs3> navigation;
    if (SUCCEEDED(args->QueryInterface(IID_PPV_ARGS(&navigation)))) {
        COREWEBVIEW2_NAVIGATION_KIND kind{};
        if (FAILED(navigation->get_NavigationKind(&kind)) || kind != COREWEBVIEW2_NAVIGATION_KIND_NEW_DOCUMENT)
            return args->put_Cancel(TRUE);
    }
#endif
    // WebView2 reports NavigateToString as user initiated too.
    // zh_CN: WebView2 也会将宿主调用的 NavigateToString 视为用户发起的导航。
    return requests.accept() ? S_OK : args->put_Cancel(TRUE);
}

HRESULT restrictShortcuts(ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* args)
{
    // Leave editing, find and caret browsing shortcuts to the embedded page.
    // zh_CN: 保留页面的文本编辑、查找和光标浏览快捷键。
    UINT key{};
    if (FAILED(args->get_VirtualKey(&key)))
        return S_OK;
    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
    if (key == VK_F5 || key == VK_BROWSER_REFRESH || key == VK_BROWSER_BACK || key == VK_BROWSER_FORWARD
        || (ctrl && !alt && (key == 'R' || key == 'P')) || (alt && !ctrl && (key == VK_LEFT || key == VK_RIGHT)))
        return args->put_Handled(TRUE);
    return S_OK;
}

bool configureBrowser(ICoreWebView2Controller* controller, const std::shared_ptr<InlineNavigation>& requests)
{
    ComPtr<ICoreWebView2> browser;
    ComPtr<ICoreWebView2Settings> settings;
    ComPtr<ICoreWebView2_4> downloads;
    if (FAILED(controller->get_CoreWebView2(&browser)) || FAILED(browser->get_Settings(&settings))
        || FAILED(browser.As(&downloads)) || FAILED(settings->put_AreDefaultContextMenusEnabled(FALSE))
        || FAILED(settings->put_AreDefaultScriptDialogsEnabled(FALSE))
        || FAILED(settings->put_IsZoomControlEnabled(FALSE)))
        return false;

    const auto navigation = Callback<ICoreWebView2NavigationStartingEventHandler>(
        [requests](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) {
            return restrictNavigation(args, *requests);
        });
    const auto frame = Callback<ICoreWebView2NavigationStartingEventHandler>(
        [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) { return args->put_Cancel(TRUE); });
    const auto shortcuts = Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>(restrictShortcuts);
    const auto popup = Callback<ICoreWebView2NewWindowRequestedEventHandler>(
        [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) { return args->put_Handled(TRUE); });
    const auto download = Callback<ICoreWebView2DownloadStartingEventHandler>(
        [](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* args) { return args->put_Cancel(TRUE); });

    // The engine denies permissions and releases these handlers when it closes the controller.
    // zh_CN: 内核拒绝权限请求，并在关闭控制器时释放这些回调。
    EventRegistrationToken token{};
    return navigation && frame && shortcuts && popup && download
        && SUCCEEDED(controller->add_AcceleratorKeyPressed(shortcuts.Get(), &token))
        && SUCCEEDED(browser->add_NavigationStarting(navigation.Get(), &token))
        && SUCCEEDED(browser->add_FrameNavigationStarting(frame.Get(), &token))
        && SUCCEEDED(browser->add_NewWindowRequested(popup.Get(), &token))
        && SUCCEEDED(downloads->add_DownloadStarting(download.Get(), &token));
}

class EdgeHost final : public WebHost {
public:
    explicit EdgeHost(QWidget* surface) : m_surface(surface) {}

    ~EdgeHost() override
    {
        m_controller.Reset();
        if (m_view)
            webview_destroy(m_view);
    }

    bool initialize()
    {
        const HWND parent = reinterpret_cast<HWND>(m_surface->winId());
        if (!m_surface || !IsWindow(parent))
            return false;
        m_view = webview_create(false, parent);
        if (!m_view)
            return false;
        const HWND widget = widgetHandle();
        auto* controller = static_cast<ICoreWebView2Controller*>(
            webview_get_native_handle(m_view, WEBVIEW_NATIVE_HANDLE_KIND_BROWSER_CONTROLLER));
        if (!m_surface || !IsWindow(widget) || !controller || GetParent(widget) != parent
            || FAILED(controller->QueryInterface(IID_PPV_ARGS(&m_controller)))
            || FAILED(m_controller->put_ShouldDetectMonitorScaleChanges(FALSE))
            || !configureBrowser(controller, m_inlineNavigation))
            return false;
        sync();
        return true;
    }

    void* handle() const override { return m_view; }

    void sync() override
    {
        if (!m_surface)
            return;
        const HWND widget = widgetHandle();
        // Qt 5 can leave a native child on the old top-level window when an
        // intermediate, non-native QWidget moves. Preserve the WebView2 controller.
        // zh_CN: Qt 5 移动非原生祖先时可能保留原来的窗口父级，仅调整原生子窗口，保留网页状态。
        auto* window = m_surface->windowHandle();
        auto* ancestor = m_surface->nativeParentWidget();
        auto* owner = ancestor ? ancestor->windowHandle() : nullptr;
        if (window && owner && !owner->isAncestorOf(window))
            window->setParent(owner);

        RECT bounds{};
        if (!IsWindow(widget))
            return;
        const auto parent = m_surface ? reinterpret_cast<HWND>(m_surface->internalWinId()) : nullptr;
        if (!IsWindow(parent) || !GetClientRect(parent, &bounds))
            return;
        if (GetParent(widget) != parent && !SetParent(widget, parent))
            return;

        // The child HWND handles WM_SIZE and updates the controller's pixel bounds.
        // webview_set_size would resize the caller's Qt window instead.
        // zh_CN: 由子窗口的 WM_SIZE 同步物理像素范围，避免调整 Qt 宿主的尺寸。
        const double scale = m_surface->devicePixelRatioF();
        if (!qFuzzyCompare(scale, m_scale) && SUCCEEDED(m_controller->put_RasterizationScale(scale)))
            m_scale = scale;
        SetWindowPos(widget, nullptr, 0, 0, bounds.right, bounds.bottom, SWP_NOACTIVATE | SWP_NOZORDER);
        m_controller->NotifyParentWindowPositionChanged();
    }

    void focus() override
    {
        if (m_surface && IsWindowVisible(widgetHandle()))
            m_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    }

private:
    HWND widgetHandle() const
    {
        return static_cast<HWND>(webview_get_native_handle(m_view, WEBVIEW_NATIVE_HANDLE_KIND_UI_WIDGET));
    }

    QPointer<QWidget> m_surface;
    webview_t m_view = nullptr;
    ComPtr<ICoreWebView2Controller3> m_controller;
    double m_scale = 0;
};
} // namespace

std::unique_ptr<WebHost> createWebHost(QWidget* surface, QString* error)
{
    if (surface && QGuiApplication::platformName() == QStringLiteral("windows")) {
        auto host = std::make_unique<EdgeHost>(surface);
        if (host->initialize())
            return host;
    }
    if (error)
        *error = QStringLiteral(
            "WebView2 initialization failed or timed out. Check the native Windows surface and "
            "WebView2 runtime.");
    return {};
}

QString webHostBackend()
{
    return QStringLiteral("WebView2");
}
} // namespace compatibility::detail
