#include "PluginManager.h"

#include <QApplication>
#include <QHash>
#include <QScopedValueRollback>
#include <QSet>
#include <QThread>
#include <QVector>
#include <QWidget>
#include <exception>

#include "WidgetPluginInterface.h"

namespace fluent::plugins {

namespace {

bool fail(QString* error, const QString& message)
{
    if (error) {
        *error = message;
    }
    return false;
}

} // namespace

struct PluginManager::Private {
    struct Entry {
        QPointer<Plugin> plugin;
        PluginMetadata metadata;
        QMetaObject::Connection destroyedConnection;
        bool active = false;
    };

    Private(PluginManager* manager, QObject* host) : q(manager), context(manager, host) {}

    bool canMutate(QString* error) const
    {
        if (error) {
            error->clear();
        }
        if (QThread::currentThread() != q->thread()) {
            return fail(error, QStringLiteral("Plugin operations require the manager's thread."));
        }
        if (busy) {
            return fail(error, QStringLiteral("Plugin manager is processing another operation."));
        }
        return true;
    }

    bool dependenciesActive(const QString& id) const
    {
        const auto entry = entries.constFind(id);
        if (entry == entries.cend() || !entry->plugin) {
            return false;
        }
        for (const QString& dependency : entry->metadata.dependencies) {
            if (!q->isActive(dependency)) {
                return false;
            }
        }
        return true;
    }

    bool activationPlan(const QString& id, QStringList& plan, QString* error) const
    {
        // Planning runs without hooks against the immutable registration snapshot. Active subgraphs
        // have already passed validation and are stopped automatically if a dependency disappears.
        // zh_CN: 规划阶段不执行回调。已激活子图的依赖失效时会级联停用，无需重复遍历。
        struct Frame {
            const Entry* entry;
            int next = 0;
        };
        QVector<Frame> path;
        QHash<const Entry*, int> positions; // -1 means the entry is already in the plan.
        const auto enter = [&](const QString& key) {
            const auto found = entries.constFind(key);
            if (found == entries.cend() || !found->plugin)
                return fail(error, QStringLiteral("Missing plugin dependency: %1").arg(key));
            if (found->active)
                return true;
            const auto* entry = &found.value();
            const auto position = positions.constFind(entry);
            if (position != positions.cend()) {
                if (*position < 0)
                    return true;
                QStringList cycle;
                for (int i = *position; i < path.size(); ++i)
                    cycle.append(path.at(i).entry->metadata.id);
                cycle.append(key);
                return fail(error,
                    QStringLiteral("Plugin dependency cycle: %1").arg(cycle.join(QStringLiteral(" -> "))));
            }
            positions.insert(entry, int(path.size()));
            path.append(Frame{entry});
            return true;
        };
        if (!enter(id))
            return false;
        while (!path.isEmpty()) {
            auto& frame = path.last();
            const auto& dependencies = frame.entry->metadata.dependencies;
            if (frame.next < dependencies.size()) {
                if (!enter(dependencies.at(frame.next++)))
                    return false;
            } else {
                positions[frame.entry] = -1;
                plan.append(frame.entry->metadata.id);
                path.removeLast();
            }
        }
        return true;
    }

    void stop(const QString& id)
    {
        auto entry = entries.find(id);
        if (entry == entries.end() || !entry->active) {
            return;
        }
        QPointer<Plugin> candidate = entry->plugin;
        // Clear state before foreign code: a hook may destroy its own plugin.
        entry->active = false;
        if (!activationOrder.isEmpty() && activationOrder.constLast() == id)
            activationOrder.removeLast();
        else
            activationOrder.removeAll(id);
        if (candidate) {
            candidate->onDeactivate();
        }
        if (!destroying) {
            emit q->pluginDeactivated(id);
        }
    }

    void stopAffected(const QString& id)
    {
        const auto target = entries.constFind(id);
        if (target == entries.cend() || !target->active)
            return;
        QSet<QString> affected{id};
        // Dependencies always activate first. One forward pass finds transitive dependents.
        // zh_CN: 激活顺序已保证依赖在前，正序传播后按快照逆序释放。
        const QStringList order = activationOrder;
        for (const auto& key : order) {
            const auto entry = entries.constFind(key);
            if (entry == entries.cend() || !entry->active || key == id)
                continue;
            for (const auto& dependency : entry->metadata.dependencies) {
                if (affected.contains(dependency)) {
                    affected.insert(key);
                    break;
                }
            }
        }
        for (auto entry = order.crbegin(); entry != order.crend(); ++entry) {
            if (affected.contains(*entry)) {
                stop(*entry);
            }
        }
    }

    void remove(const QString& id)
    {
        const auto entry = entries.constFind(id);
        if (entry == entries.cend()) {
            return;
        }
        if (entry->plugin) {
            entry->plugin->m_manager = nullptr;
        }
        QObject::disconnect(entry->destroyedConnection);
        entries.remove(id);
        if (!destroying)
            registrationOrder.removeAll(id);
        if (!destroying) {
            emit q->pluginUnregistered(id);
        }
    }

    void destroyed(const QString& id)
    {
        QScopedValueRollback<bool> guard(busy, true);
        stopAffected(id);
        remove(id);
    }

    void rollback(QStringList started)
    {
        for (auto entry = started.crbegin(); entry != started.crend(); ++entry) {
            stop(*entry);
        }
    }

    PluginManager* q;
    PluginContext context;
    QHash<QString, Entry> entries;
    QStringList registrationOrder;
    QStringList activationOrder;
    bool busy = false;
    bool destroying = false;
};

PluginManager::PluginManager(QObject* host, QObject* parent) : QObject(parent), d(std::make_unique<Private>(this, host))
{}

PluginManager::~PluginManager()
{
    d->destroying = true;
    d->busy = true;
    d->rollback(d->activationOrder);
    const QStringList ids = d->registrationOrder;
    for (const QString& id : ids) {
        d->remove(id);
    }
}

bool PluginManager::registerPlugin(Plugin* candidate, QString* error)
{
    if (!d->canMutate(error)) {
        return false;
    }
    QScopedValueRollback<bool> guard(d->busy, true);
    if (!candidate) {
        return fail(error, QStringLiteral("Cannot register a null plugin."));
    }
    if (candidate->thread() != thread() || (d->context.host() && d->context.host()->thread() != thread())) {
        return fail(error, QStringLiteral("Plugins and host must share the manager's thread."));
    }
    if (candidate->m_manager) {
        return fail(error, QStringLiteral("Plugin is already registered with a manager."));
    }
    QPointer<Plugin> lifetime(candidate);
    PluginMetadata descriptor;
    try {
        descriptor = candidate->metadata();
    } catch (const std::exception& exception) {
        return fail(error, QStringLiteral("Plugin metadata failed: %1").arg(QString::fromUtf8(exception.what())));
    } catch (...) {
        return fail(error, QStringLiteral("Plugin metadata failed with an unknown exception."));
    }
    if (!lifetime) {
        return fail(error, QStringLiteral("Plugin was destroyed while reading its metadata."));
    }
    if (candidate->m_manager) {
        return fail(error, QStringLiteral("Plugin was registered with another manager while reading metadata."));
    }
    if (QThread::currentThread() != thread() || candidate->thread() != thread()
        || (d->context.host() && d->context.host()->thread() != thread())) {
        return fail(error, QStringLiteral("Plugin, host or manager changed thread while reading metadata."));
    }
    if (descriptor.id.isEmpty() || descriptor.id != descriptor.id.trimmed()) {
        return fail(error, QStringLiteral("Plugin ID must be nonempty and trimmed."));
    }
    if (d->entries.contains(descriptor.id)) {
        return fail(error, QStringLiteral("Duplicate plugin ID: %1").arg(descriptor.id));
    }
    QSet<QString> dependencies;
    for (const QString& dependency : descriptor.dependencies) {
        if (dependency.isEmpty() || dependency != dependency.trimmed() || dependencies.contains(dependency)) {
            return fail(error, QStringLiteral("Plugin dependencies must be nonempty, trimmed and unique."));
        }
        dependencies.insert(dependency);
    }
    Private::Entry entry;
    entry.plugin = candidate;
    entry.metadata = descriptor;
    entry.destroyedConnection = connect(candidate, &QObject::destroyed, this, [this, id = descriptor.id] {
        d->destroyed(id);
    });
    candidate->m_manager = this;
    d->entries.insert(descriptor.id, entry);
    d->registrationOrder.append(descriptor.id);
    emit pluginRegistered(descriptor.id);
    return lifetime ? true : fail(error, QStringLiteral("Plugin was destroyed during registration."));
}

bool PluginManager::unregisterPlugin(const QString& id, QString* error)
{
    if (!d->canMutate(error)) {
        return false;
    }
    QScopedValueRollback<bool> guard(d->busy, true);
    const QString requestedId = id;
    if (!d->entries.contains(requestedId)) {
        return fail(error, QStringLiteral("Unknown plugin: %1").arg(requestedId));
    }
    d->stopAffected(requestedId);
    d->remove(requestedId);
    return true;
}

bool PluginManager::activate(const QString& id, QString* error)
{
    if (!d->canMutate(error)) {
        return false;
    }
    QScopedValueRollback<bool> guard(d->busy, true);
    QStringList plan;
    if (!d->activationPlan(id, plan, error)) {
        return false;
    }
    QStringList started;
    for (const QString& next : plan) {
        if (isActive(next)) {
            continue;
        }
        QPointer<Plugin> candidate = plugin(next);
        QString detail;
        bool activated = false;
        if (candidate) {
            try {
                activated = candidate->onActivate(d->context, &detail);
            } catch (const std::exception& exception) {
                detail = QString::fromUtf8(exception.what());
            } catch (...) {
                detail = QStringLiteral("Unknown exception.");
            }
        }
        if (!activated || !candidate || !d->dependenciesActive(next)) {
            if (candidate) {
                candidate->onDeactivate();
            }
            d->rollback(started);
            if (detail.isEmpty()) {
                detail = QStringLiteral("Activation failed or a required plugin was destroyed.");
            }
            return fail(error, QStringLiteral("Cannot activate %1: %2").arg(next, detail));
        }
        d->entries[next].active = true;
        d->activationOrder.append(next);
        started.append(next);
        emit pluginActivated(next);
        if (!isActive(next) || !d->dependenciesActive(next)) {
            d->rollback(started);
            return fail(error, QStringLiteral("Plugin or dependency was destroyed during activation: %1").arg(next));
        }
    }
    return true;
}

bool PluginManager::deactivate(const QString& id, QString* error)
{
    if (!d->canMutate(error)) {
        return false;
    }
    QScopedValueRollback<bool> guard(d->busy, true);
    if (!d->entries.contains(id)) {
        return fail(error, QStringLiteral("Unknown plugin: %1").arg(id));
    }
    d->stopAffected(id);
    return true;
}

bool PluginManager::deactivateAll(QString* error)
{
    if (!d->canMutate(error)) {
        return false;
    }
    QScopedValueRollback<bool> guard(d->busy, true);
    d->rollback(d->activationOrder);
    return true;
}

QStringList PluginManager::pluginIds() const
{
    return d->registrationOrder;
}

QStringList PluginManager::activePluginIds() const
{
    return d->activationOrder;
}

PluginMetadata PluginManager::metadata(const QString& id) const
{
    return d->entries.value(id).metadata;
}

Plugin* PluginManager::plugin(const QString& id) const
{
    return d->entries.value(id).plugin.data();
}

Plugin* PluginManager::activePlugin(const QString& id) const
{
    return isActive(id) ? plugin(id) : nullptr;
}

bool PluginManager::isActive(const QString& id) const
{
    const auto entry = d->entries.constFind(id);
    return entry != d->entries.cend() && entry->active && entry->plugin;
}

const PluginContext& PluginManager::context() const
{
    return d->context;
}

QWidget* PluginManager::createWidget(const QString& pluginId, const QString& key, QWidget* parent, QString* error)
{
    if (!d->canMutate(error)) {
        return nullptr;
    }
    QScopedValueRollback<bool> guard(d->busy, true);
    const QString requestedId = pluginId;
    const QString requestedKey = key;
    QPointer<QWidget> requestedParent(parent);
    const bool requiresParent = parent != nullptr;
    auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (!app || QThread::currentThread() != app->thread()) {
        fail(error, QStringLiteral("Widget plugins require QApplication's GUI thread."));
        return nullptr;
    }
    QPointer<Plugin> candidate = activePlugin(requestedId);
    auto* factory = qobject_cast<WidgetPluginInterface*>(candidate.data());
    if (!factory) {
        fail(error, QStringLiteral("Plugin is inactive or has no widget interface: %1").arg(requestedId));
        return nullptr;
    }
    QString detail;
    QPointer<QWidget> widget;
    try {
        const QStringList keys = factory->widgetKeys();
        if (!candidate || !isActive(requestedId) || !keys.contains(requestedKey)
            || (requiresParent && !requestedParent)) {
            fail(error, QStringLiteral("Widget key or parent is unavailable: %1").arg(requestedKey));
            return nullptr;
        }
        widget = factory->createWidget(requestedKey, requestedParent.data(), &detail);
    } catch (const std::exception& exception) {
        detail = QString::fromUtf8(exception.what());
    } catch (...) {
        detail = QStringLiteral("Unknown exception.");
    }
    if (!widget || !candidate || !isActive(requestedId) || !d->dependenciesActive(requestedId)
        || (requiresParent && !requestedParent) || widget->parentWidget() != requestedParent.data()) {
        delete widget.data();
        if (detail.isEmpty()) {
            detail = QStringLiteral("Factory failed, returned an incorrect parent, or lost an active dependency.");
        }
        fail(error, QStringLiteral("Cannot create %1/%2: %3").arg(requestedId, requestedKey, detail));
        return nullptr;
    }
    return widget.data();
}

} // namespace fluent::plugins
