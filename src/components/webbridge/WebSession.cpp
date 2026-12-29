#include "WebSession.h"
#include "WebView.h"
#include "../foundation/plugins/PluginManager.h"
#include "../foundation/plugins/WidgetPlugin.h"

#include <QApplication>
#include <QPointer>
#include <QThread>

namespace fluent::webbridge {
class WebPlugin final : public plugins::WidgetPlugin {
public:
    static QString id() { return QStringLiteral("fluentqt.webbridge"); }
    plugins::PluginMetadata metadata() const override
    {
        return {id(), QStringLiteral("Web bridge"), QVersionNumber(1, 0), {}};
    }
    QStringList widgetKeys() const override { return {QStringLiteral("web-view")}; }

    bool attach(WebView* view)
    {
        if (!m_active || !view || view->thread() != thread() || QThread::currentThread() != thread())
            return false;
        if (view->m_plugin)
            return view->m_plugin == this;
        m_views.append(view);
        view->m_plugin = this;
        // QWidget emits destroyed before QObject clears its guarded pointers.
        connect(view, &QObject::destroyed, this, [this](QObject* object) { m_views.removeAll(object); });
        QPointer<WebView> guard(view);
        view->setActive(true);
        return guard && guard->isActive();
    }

    QWidget* createWidget(const QString& key, QWidget* parent, QString*) override
    {
        if (key != QStringLiteral("web-view") || !m_active)
            return nullptr;
        QPointer<WebView> view = new WebView(parent);
        if (attach(view))
            return view;
        delete view.data();
        return nullptr;
    }

protected:
    bool onActivate(const plugins::PluginContext&, QString* error) override
    {
        auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
        if (!app || app->thread() != QThread::currentThread()) {
            if (error)
                *error = QStringLiteral("WebBridge requires the QApplication GUI thread.");
            return false;
        }
        updateViews(true);
        return true;
    }
    void onDeactivate() noexcept override { updateViews(false); }

private:
    void updateViews(bool active)
    {
        m_active = active;
        const auto views = m_views;
        for (const auto& object : views) {
            // An earlier destroyed slot may reenter the session during QWidget teardown.
            if (auto* view = qobject_cast<WebView*>(object.data()))
                view->setActive(active);
        }
    }
    bool m_active = false;
    QVector<QPointer<QObject>> m_views;
};

struct WebSession::Private {
    explicit Private(QObject* host) : manager(host) {}
    WebPlugin plugin;
    plugins::PluginManager manager;
};

WebSession::WebSession(QObject* host, QObject* parent) : QObject(parent), d(std::make_shared<Private>(host))
{
    connect(&d->manager, &plugins::PluginManager::pluginActivated, this, [this] { emit activeChanged(true); });
    connect(&d->manager, &plugins::PluginManager::pluginDeactivated, this, [this] { emit activeChanged(false); });
}
WebSession::~WebSession()
{
    auto state = std::move(d);
    disconnect(&state->manager, nullptr, this, nullptr);
}
bool WebSession::activate(QString* error)
{
    const auto state = d;
    return state && (state->manager.plugin(WebPlugin::id()) || state->manager.registerPlugin(&state->plugin, error))
        && state->manager.activate(WebPlugin::id(), error);
}
bool WebSession::deactivate(QString* error)
{
    const auto state = d;
    return !state || state->manager.deactivateAll(error);
}
bool WebSession::isActive() const
{
    return d && d->manager.isActive(WebPlugin::id());
}
WebView* WebSession::createView(QWidget* parent)
{
    const auto state = d;
    if (!state || (parent && parent->thread() != thread()))
        return nullptr;
    return qobject_cast<WebView*>(state->manager.createWidget(WebPlugin::id(), QStringLiteral("web-view"), parent));
}
bool WebSession::attachView(WebView* view)
{
    const auto state = d;
    if (!state || QThread::currentThread() != thread())
        return false;
    for (QObject* ancestor = this; ancestor; ancestor = ancestor->parent()) {
        if (ancestor == view)
            return false;
    }
    return state->manager.isActive(WebPlugin::id()) && state->plugin.attach(view);
}
} // namespace fluent::webbridge
