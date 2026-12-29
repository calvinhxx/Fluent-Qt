#pragma once

#include <QByteArray>
#include <QColor>
#include <QString>
#include <QWidget>
#include <memory>

#define WEBVIEW_HEADER
#include <webview/webview.h>

namespace compatibility::detail {
inline QWidget* createWebSurface(QWidget* owner)
{
    auto* surface = new QWidget(owner);
    // Keep native handles local. Promoting the surrounding scroll viewport leaves stale pixels after close.
    // zh_CN: 仅让网页宿主创建原生句柄，避免外围滚动区在预览关闭后出现残影。
    surface->setAttribute(Qt::WA_DontCreateNativeAncestors);
    surface->hide();
    return surface;
}

// Native navigation callbacks can arrive after another fragment was submitted.
// Count only host-initiated loads, then retire any cancelled ones at document ready.
// zh_CN: 每次宿主提交只允许一次内联导航，新文档就绪时清除被合并或取消的请求。
class InlineNavigation {
public:
    const QByteArray& pendingHtml() const { return m_html; }

    bool accept()
    {
        if (!m_pending)
            return false;
        --m_pending;
        if (!m_pending)
            m_html.clear();
        return true;
    }

private:
    friend class WebHost;
    quint64 m_pending = 0;
    QByteArray m_html;
};

class WebHost {
public:
    virtual ~WebHost() = default;
    virtual void* handle() const = 0;
    bool setHtml(const QByteArray& html)
    {
        ++m_inlineNavigation->m_pending;
        m_inlineNavigation->m_html = html;
        if (WEBVIEW_SUCCEEDED(webview_set_html(handle(), html.constData())))
            return true;
        documentReady();
        return false;
    }
    void documentReady()
    {
        m_inlineNavigation->m_pending = 0;
        m_inlineNavigation->m_html.clear();
    }
    virtual QString cssColor(const QColor& color) const
    {
        return QStringLiteral("rgba(%1,%2,%3,%4)")
            .arg(color.red())
            .arg(color.green())
            .arg(color.blue())
            .arg(color.alphaF(), 0, 'f', 4);
    }
    virtual void sync() = 0;
    virtual void focus() = 0;

protected:
    // WebView2 can retain callbacks beyond the controller lifetime.
    const std::shared_ptr<InlineNavigation> m_inlineNavigation = std::make_shared<InlineNavigation>();
};
std::unique_ptr<WebHost> createWebHost(QWidget* surface, QString* error);
QString webHostBackend();
} // namespace compatibility::detail
