#include "WebHost_p.h"
#include <QAbstractEventDispatcher>
#include <QGuiApplication>
#include <QPointer>
#include <QWidget>
#include <QWindow>

// GTK headers have fields named signals.
// zh_CN: GTK 头文件中有名为 signals 的字段。
#undef signals
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#include <gtk/gtkx.h>

namespace compatibility::detail {
namespace {
gboolean decidePolicy(WebKitWebView*, WebKitPolicyDecision* decision, WebKitPolicyDecisionType type, gpointer data)
{
    if (type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION) {
        auto* action = webkit_navigation_policy_decision_get_navigation_action(
            WEBKIT_NAVIGATION_POLICY_DECISION(decision));
        auto* request = webkit_navigation_action_get_request(action);
        if (webkit_navigation_action_get_navigation_type(action) == WEBKIT_NAVIGATION_TYPE_OTHER
            && g_strcmp0(webkit_uri_request_get_uri(request), "about:blank") == 0
#if WEBKIT_CHECK_VERSION(2, 40, 0)
            && !webkit_navigation_action_get_frame_name(action)
#endif
            && static_cast<InlineNavigation*>(data)->accept())
            return FALSE;
    } else if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) {
        auto* response = WEBKIT_RESPONSE_POLICY_DECISION(decision);
        if (webkit_response_policy_decision_is_mime_type_supported(response)
#if WEBKIT_CHECK_VERSION(2, 40, 0)
            && webkit_response_policy_decision_is_main_frame_main_resource(response)
#endif
        )
            return FALSE;
    }
    webkit_policy_decision_ignore(decision);
    return TRUE;
}

gboolean denyPermission(WebKitWebView*, WebKitPermissionRequest* request, gpointer)
{
    webkit_permission_request_deny(request);
    return TRUE;
}

gboolean denyFileChooser(WebKitWebView*, WebKitFileChooserRequest* request, gpointer)
{
    webkit_file_chooser_request_cancel(request);
    return TRUE;
}

void configureBrowser(WebKitWebView* browser, InlineNavigation* requests)
{
    auto* settings = webkit_web_view_get_settings(browser);
    webkit_settings_set_javascript_can_access_clipboard(settings, FALSE);
    webkit_settings_set_javascript_can_open_windows_automatically(settings, FALSE);
    webkit_settings_set_enable_back_forward_navigation_gestures(settings, FALSE);
    webkit_settings_set_enable_fullscreen(settings, FALSE);
    g_signal_connect(browser, "decide-policy", G_CALLBACK(decidePolicy), requests);
    g_signal_connect(browser, "permission-request", G_CALLBACK(denyPermission), nullptr);
    g_signal_connect(browser, "run-file-chooser", G_CALLBACK(denyFileChooser), nullptr);
    g_signal_connect(browser, "context-menu", G_CALLBACK(gtk_true), nullptr);
    g_signal_connect(browser, "script-dialog", G_CALLBACK(gtk_true), nullptr);
}

class GtkHost final : public WebHost {
public:
    explicit GtkHost(QWidget* surface) : m_surface(surface) {}

    ~GtkHost() override
    {
        if (m_browser) {
            g_signal_handlers_disconnect_by_data(m_browser, m_inlineNavigation.get());
            webkit_web_view_stop_loading(m_browser);
            webkit_user_content_manager_unregister_script_message_handler(
                webkit_web_view_get_user_content_manager(m_browser), "__webview__");
        }
        // Qt owns the foreign QWindow wrapper. GTK owns its XID until the plug is destroyed.
        // zh_CN: Qt 负责外部窗口的包装对象，GTK 持有底层 XID，最后再销毁。
        if (m_container)
            m_container->hide();
        delete m_container.data();
        if (m_view)
            webview_destroy(m_view);
        if (m_plug)
            gtk_widget_destroy(m_plug);
    }

    bool initialize()
    {
        m_plug = gtk_plug_new(0);
        if (!m_plug)
            return false;
        g_signal_connect(m_plug, "delete-event", G_CALLBACK(gtk_true), nullptr);
        m_view = webview_create(false, m_plug);
        if (!m_view)
            return false;
        m_browser = static_cast<WebKitWebView*>(
            webview_get_native_handle(m_view, WEBVIEW_NATIVE_HANDLE_KIND_BROWSER_CONTROLLER));
        if (!m_browser || !m_surface)
            return false;
        configureBrowser(m_browser, m_inlineNavigation.get());

        // GtkPlug marks its XEmbed child ready to map. Flush the GTK connection
        // before Qt's separate XCB connection imports the XID.
        // zh_CN: GtkPlug 标记子窗口可以映射，先同步 GTK 的 X11 连接再由 Qt 引入窗口。
        gtk_widget_show_all(m_plug);
        const auto id = gtk_plug_get_id(GTK_PLUG(m_plug));
        gdk_display_sync(gtk_widget_get_display(m_plug));
        if (!id || !m_surface)
            return false;
        m_window = QWindow::fromWinId(static_cast<WId>(id));
        if (!m_window)
            return false;
        m_container = QWidget::createWindowContainer(m_window, m_surface);
        sync();
        m_container->show();
        return true;
    }

    void* handle() const override { return m_view; }

    void sync() override
    {
        if (!m_surface || !m_container)
            return;
        m_container->setGeometry(m_surface->rect());
        // GTK's integer output scale is already applied by WebKit.
        // zh_CN: WebKit 已经应用 GTK 的整数缩放，仅补齐 Qt 的比例差异。
        const int gtkScale = gtk_widget_get_scale_factor(GTK_WIDGET(m_browser));
        const double zoom = m_surface->devicePixelRatioF() / qMax(1, gtkScale);
        if (!qFuzzyCompare(webkit_web_view_get_zoom_level(m_browser), zoom))
            webkit_web_view_set_zoom_level(m_browser, zoom);
    }

    void focus() override
    {
        if (m_window && m_window->isVisible()) {
            gtk_widget_grab_focus(GTK_WIDGET(m_browser));
            m_window->requestActivate();
        }
    }

private:
    QPointer<QWidget> m_surface;
    QPointer<QWidget> m_container;
    QPointer<QWindow> m_window;
    GtkWidget* m_plug = nullptr;
    WebKitWebView* m_browser = nullptr;
    webview_t m_view = nullptr;
};
} // namespace

std::unique_ptr<WebHost> createWebHost(QWidget* surface, QString* error)
{
    if (!surface || QGuiApplication::platformName() != QStringLiteral("xcb")) {
        if (error)
            *error = QStringLiteral("WebBridge requires Qt xcb and GTK X11. Native Wayland embedding is unavailable.");
        return {};
    }
    // During a custom GLib dispatch the context owner is authoritative. A posted
    // Qt event can also run outside g_main_context_iteration on the xcb dispatcher.
    // zh_CN: 自定义分发器可通过当前 GLib 上下文确认，Qt 也可能在迭代外投递事件。
    auto* dispatcher = QAbstractEventDispatcher::instance();
    if (!g_main_context_is_owner(g_main_context_default())
        && (!dispatcher || !dispatcher->inherits("QEventDispatcherGlib"))) {
        if (error)
            *error = QStringLiteral(
                "WebBridge requires GLib event dispatch. Use a GLib-enabled Qt xcb build and "
                "unset QT_NO_GLIB before creating QApplication.");
        return {};
    }
    if (!gtk_init_check(nullptr, nullptr) || !GDK_IS_X11_DISPLAY(gdk_display_get_default())) {
        if (error)
            *error = QStringLiteral("WebBridge requires GTK X11. Set GDK_BACKEND=x11 before starting the application.");
        return {};
    }
    auto host = std::make_unique<GtkHost>(surface);
    if (!host->initialize()) {
        if (error)
            *error = QStringLiteral("WebBridge could not embed WebKitGTK in the X11 surface.");
        return {};
    }
    return host;
}

QString webHostBackend()
{
    return QStringLiteral("WebKitGTK");
}
} // namespace compatibility::detail
