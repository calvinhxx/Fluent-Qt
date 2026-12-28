#include "ChartToolsSession.h"

#include "ChartLayer_p.h"
#include "../charts/ChartRows_p.h"
#include "../foundation/plugins/PluginManager.h"
#include <QAbstractProxyModel>
#include <QApplication>
#include <QHash>
#include <QItemSelectionModel>
#include <QMap>
#include <QScopedValueRollback>
#include <QSet>
#include <QTimer>
#include <QThread>
#include <algorithm>
#include <cmath>

namespace fluent::charttools {
namespace {
using charts::ChartModel;
using charts::ChartView;
using detail::ChartLayer;

bool onGuiThread(const QObject* object)
{
    const auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    return app && QThread::currentThread() == app->thread() && object && object->thread() == app->thread();
}

bool sharesSource(const QAbstractItemModel* model, const ChartModel* source)
{
    while (const auto* proxy = qobject_cast<const QAbstractProxyModel*>(model))
        model = proxy->sourceModel();
    return model == source;
}

QModelIndex sourceRow(const QAbstractItemModel* model, QModelIndex index)
{
    while (const auto* proxy = qobject_cast<const QAbstractProxyModel*>(model)) {
        index = proxy->mapToSource(index);
        model = proxy->sourceModel();
    }
    return index;
}

QModelIndex gridRow(const QAbstractItemModel* model, const QModelIndex& source)
{
    if (const auto* proxy = qobject_cast<const QAbstractProxyModel*>(model))
        return proxy->mapFromSource(gridRow(proxy->sourceModel(), source));
    return source;
}

struct SelectionLink {
    QPointer<ChartView> chart;
    QPointer<ChartModel> series;
    QPointer<QAbstractItemView> grid;
    QPointer<QItemSelectionModel> selection;
    QPointer<QAbstractItemModel> table;
    QObject connections;
    QHash<QString, int> idRows;
    int indexedRows = 0;
    QString missingId;
    bool changing = false;
    int idColumn;
    int role;
    bool pendingGrid = false;
    bool updating = false;

    SelectionLink(ChartView* view, ChartModel* model, QAbstractItemView* target, int column, int idRole)
        : chart(view), series(model), grid(target), selection(target->selectionModel()), table(target->model()),
          idColumn(column), role(idRole)
    {}

    int seriesIndex() const
    {
        if (changing || updating || !chart || !series || !grid || !selection || grid->selectionModel() != selection
            || !table || grid->model() != table || (idColumn < 0 && !sharesSource(grid->model(), series)))
            return -1;
        for (int i = 0; i < chart->seriesCount(); ++i)
            if (chart->seriesModel(i) == series)
                return i;
        return -1;
    }

    void fromGrid(const QModelIndex& index)
    {
        const int s = seriesIndex();
        if (s < 0)
            return;
        QScopedValueRollback<bool> lock(updating, true);
        const int row = idColumn < 0
            ? sourceRow(grid->model(), index).row()
            : series->rowForId(index.sibling(index.row(), idColumn).data(role).toString());
        if (row >= 0 || chart->currentSeries() == s)
            chart->setCurrentPoint(s, row);
    }

    // Rows before indexedRows are stable across tail appends. Structural changes
    // invalidate the prefix, but we only pay for a rebuild on a lookup.
    int indexForId(const QString& id, int firstChanged, int lastChanged)
    {
        if (!table || idColumn >= table->columnCount())
            return -1;
        const int count = table->rowCount();
        const auto readId = [this](int row) { return table->index(row, idColumn).data(role).toString(); };
        const auto bound = [this] { return table && grid && grid->model() == table; };

        // A previously absent ID can only appear in the edited rows. Preserve
        // synchronous selection even when an application fills an empty table cell by cell.
        if (!indexedRows && firstChanged >= 0 && missingId == id) {
            for (int i = firstChanged; i <= lastChanged && i < count; ++i) {
                if (!bound())
                    return -1;
                if (readId(i) == id) {
                    missingId.clear();
                    break;
                }
            }
            if (!missingId.isEmpty())
                return -1;
        }
        if (!indexedRows) {
            idRows.clear();
            idRows.reserve(count);
        }
        for (int i = indexedRows; i < count; ++i) {
            if (!bound())
                return -1;
            const auto key = readId(i);
            if (!key.isEmpty())
                idRows.insert(key, idRows.contains(key) ? -1 : i);
        }
        indexedRows = count;
        const auto match = idRows.constFind(id);
        missingId = match == idRows.cend() ? id : QString();
        return match == idRows.cend() ? -1 : match.value();
    }

    void fromChart(int firstChanged = -1, int lastChanged = -1)
    {
        pendingGrid = false;
        const int s = seriesIndex();
        if (s < 0 || (chart->currentSeries() >= 0 && chart->currentSeries() != s))
            return;
        QScopedValueRollback<bool> lock(updating, true);
        const int row = chart->currentRow();
        const auto* model = grid->model();
        QModelIndex match;
        if (row >= 0 && idColumn < 0) {
            match = gridRow(model, series->index(row, 0));
        } else if (row >= 0 && !chart->currentDataId().isEmpty() && model->rowCount() > 0) {
            const auto id = chart->currentDataId();
            const auto current = selection->currentIndex();
            // Keep a selected row through edits and reordering without scanning the table.
            if (!indexedRows && current.isValid() && selection->isSelected(current)
                && current.sibling(current.row(), idColumn).data(role).toString() == id)
                return;
            if (!chart || !grid || !table || table != grid->model())
                return;
            const int matchRow = indexForId(id, firstChanged, lastChanged);
            if (!table || !grid || !selection || !series || !chart || grid->model() != table)
                return;
            if (matchRow >= 0)
                match = model->index(matchRow, idColumn);
        }
        if (!selection || !grid || !table || grid->selectionModel() != selection)
            return;
        if (!match.isValid()) {
            selection->clear();
            return;
        }
        const int column = std::clamp(selection->currentIndex().column(), 0, model->columnCount() - 1);
        const auto cell = match.sibling(match.row(), column);
        auto flags = QItemSelectionModel::SelectionFlags(QItemSelectionModel::ClearAndSelect);
        if (grid->selectionBehavior() == QAbstractItemView::SelectRows)
            flags |= QItemSelectionModel::Rows;
        if (selection->currentIndex() != cell || !selection->isSelected(cell))
            selection->setCurrentIndex(cell, flags);
    }
};

// A bookmark must not pin a sliding data snapshot or borrow a model address.
// zh_CN: 书签仅记录稳定标识，不持有流式数据快照或模型地址。
struct Bookmark {
    QString note;
    QStringList series;
    QString selectedSeries;
    QString selectedPoint;
    bool automatic = true;
    double minimum = 0;
    double maximum = 0;
    QVector<ChartLayer::Mark> marks;
    QStringList trends;
    QHash<QString, ChartLayer::Mapping> mappings;

    bool hasMatchingSeries(const ChartView& chart) const
    {
        return !series.isEmpty() && series.size() == chart.seriesCount()
            && std::all_of(series.cbegin(), series.cend(), [&chart](const QString& id) {
                   return chart.seriesIndex(id) >= 0;
               });
    }

    bool hasMatchingRange(const ChartView& chart) const
    {
        // Auto ranges follow the refreshed data, only manual bounds are fixed.
        return chart.isAutoRange() == automatic
            && (automatic || (chart.minimumX() == minimum && chart.maximumX() == maximum));
    }
};

// One activation owns the connections, never the application views.
class Attachments final : public QObject {
public:
    QHash<ChartView*, QPointer<ChartLayer>> layers;
    QHash<QAbstractItemView*, std::shared_ptr<SelectionLink>> links;
    QHash<ChartView*, QMap<QString, Bookmark>> bookmarks;
    ~Attachments() override
    {
        const auto tracked = layers;
        for (const auto& layer : tracked)
            if (layer)
                layer->detach();
    }

    ChartLayer* layer(ChartView* view, ChartToolsSession* session)
    {
        if (auto existing = layers.value(view))
            return existing;
        auto* added = new ChartLayer(view, session, this);
        if (!view->attachExtension(added)) {
            delete added;
            return nullptr;
        }
        layers.insert(view, added);
        // A model replacement can drop the last series-specific style.
        connect(view, &ChartView::modelChanged, added, [this] { releaseIdle(); });
        connect(view, &QObject::destroyed, added, [this, view, added] {
            layers.remove(view);
            added->chart.clear();
            added->detach();
            added->deleteLater();
            releaseIdle();
        });
        return added;
    }

    void releaseIdle()
    {
        for (auto it = layers.begin(); it != layers.end();) {
            auto* layer = it.value().data();
            if (layer
                && (layer->brush || layer->group || !layer->marks.isEmpty() || !layer->trends.isEmpty()
                    || !layer->mappings.isEmpty())) {
                ++it;
                continue;
            }
            it = layers.erase(it);
            if (layer) {
                layer->detach();
                layer->deleteLater();
            }
        }
    }
};

class ToolsPlugin final : public plugins::Plugin {
public:
    plugins::PluginMetadata metadata() const override
    {
        return {ChartToolsSession::pluginId(), QStringLiteral("Chart Tools"), QVersionNumber(1, 0), {}};
    }
    std::unique_ptr<Attachments> bindings;

protected:
    bool onActivate(const plugins::PluginContext&, QString*) override
    {
        bindings = std::make_unique<Attachments>();
        return true;
    }
    void onDeactivate() noexcept override { bindings.reset(); }
};
} // namespace

struct ChartToolsSession::Private {
    explicit Private(QObject* host) : manager(host) {}
    ToolsPlugin plugin;
    plugins::PluginManager manager;
};

ChartToolsSession::ChartToolsSession(QObject* parent) : QObject(parent), d(std::make_shared<Private>(parent))
{
    connect(&d->manager, &plugins::PluginManager::pluginActivated, this, [this] { emit activeChanged(true); });
    connect(&d->manager, &plugins::PluginManager::pluginDeactivated, this, [this] { emit activeChanged(false); });
}

ChartToolsSession::~ChartToolsSession()
{
    disconnect(&d->manager, nullptr, this, nullptr);
    d.reset();
}

QString ChartToolsSession::pluginId()
{
    return QStringLiteral("fluentqt.charttools");
}

bool ChartToolsSession::isActive() const
{
    return onGuiThread(this) && d && d->plugin.bindings && d->manager.isActive(pluginId());
}

bool ChartToolsSession::activate()
{
    if (!onGuiThread(this) || !d)
        return false;
    const auto state = d;
    if (!state->manager.plugin(pluginId()) && !state->manager.registerPlugin(&state->plugin))
        return false;
    return state->manager.activate(pluginId());
}

bool ChartToolsSession::deactivate()
{
    if (!onGuiThread(this) || !d)
        return false;
    const auto state = d;
    return state->manager.deactivateAll();
}

bool ChartToolsSession::linkXAxis(const QList<ChartView*>& views)
{
    if (!isActive() || views.size() < 2)
        return false;
    auto& bindings = *d->plugin.bindings;
    QSet<ChartView*> visited;
    for (auto* view : views) {
        const auto layer = bindings.layers.value(view);
        if (!onGuiThread(view) || !detail::supported(view) || visited.contains(view) || (layer && layer->group))
            return false;
        visited.insert(view);
    }
    const auto group = std::make_shared<detail::AxisGroup>();
    for (auto* view : views) {
        auto* layer = bindings.layer(view, this);
        if (!layer) {
            bindings.releaseIdle();
            return false;
        }
        group->members.append(layer);
    }
    for (const auto& layer : group->members)
        layer->group = group;
    group->syncRange(views.first());
    return true;
}

bool ChartToolsSession::unlinkXAxis(ChartView* chart)
{
    if (!isActive())
        return false;
    auto& bindings = *d->plugin.bindings;
    const auto layer = bindings.layers.value(chart);
    if (!layer || !layer->group)
        return false;
    layer->unlink();
    bindings.releaseIdle();
    return true;
}

bool ChartToolsSession::unlinkSelection(QAbstractItemView* grid)
{
    return isActive() && d->plugin.bindings->links.remove(grid);
}

bool ChartToolsSession::linkSelection(ChartView* chart, QAbstractItemView* grid, int idColumn, int idRole, int series)
{
    if (!isActive() || !onGuiThread(chart) || !onGuiThread(grid) || !chart->seriesModel(series) || !grid->model()
        || !grid->selectionModel() || idColumn < -1 || idColumn >= grid->model()->columnCount())
        return false;
    auto* source = chart->seriesModel(series);
    if (idColumn < 0 && !sharesSource(grid->model(), source))
        return false;
    auto& bindings = *d->plugin.bindings;
    if (auto previous = bindings.links.value(grid);
        previous && (previous->updating || previous->changing || previous->seriesIndex() >= 0))
        return false;
    const auto link = std::make_shared<SelectionLink>(chart, source, grid, idColumn, idRole);
    bindings.links.insert(grid, link);
    const std::weak_ptr<SelectionLink> weak = link;
    auto* context = &link->connections;
    // Removing a link destroys its connection context, including subscriptions on long-lived models.
    const auto retire = [scope = QPointer<Attachments>(&bindings), weak, grid] {
        if (scope && scope->links.value(grid) == weak.lock())
            scope->links.remove(grid);
    };
    connect(grid, &QObject::destroyed, context, retire);
    connect(chart, &QObject::destroyed, context, retire);
    connect(source, &QObject::destroyed, context, retire);
    connect(link->selection, &QObject::destroyed, context, retire);
    connect(link->table, &QObject::destroyed, context, retire);
    const bool proxy = qobject_cast<QAbstractProxyModel*>(grid->model());
    connect(link->selection, &QItemSelectionModel::currentRowChanged, context, [weak, proxy](const QModelIndex& index) {
        const auto current = weak.lock();
        if (!current || current->updating || current->changing)
            return;
        // The view can select a neighbour before our rowsAboutToBeRemoved handler runs.
        // Let the shared model finish eviction or the proxy finish filtering first.
        const bool publishing = current->series && current->table.data() == current->series.data()
            && charts::ChartRows::isPublishing(*current->series);
        if (!proxy && !publishing) {
            current->fromGrid(index);
            return;
        }
        // A chart update cancels the handoff.
        if (current->pendingGrid)
            return;
        current->pendingGrid = true;
        QTimer::singleShot(0, &current->connections, [weak] {
            if (const auto active = weak.lock(); active && active->pendingGrid && active->selection) {
                active->pendingGrid = false;
                active->fromGrid(active->selection->currentIndex());
            }
        });
    });
    const auto sync = [weak] {
        if (auto current = weak.lock())
            current->fromChart();
    };
    connect(chart, &ChartView::currentPointChanged, context, sync);
    const auto start = [weak] {
        if (auto current = weak.lock())
            current->changing = true;
    };
    const auto finish = [weak] {
        if (auto current = weak.lock()) {
            current->changing = false;
            current->indexedRows = 0;
            current->missingId.clear();
            current->fromChart();
        }
    };
    auto* table = grid->model();
    if (source != table)
        connect(source, &QAbstractItemModel::modelReset, context, sync);
    connect(table, &QAbstractItemModel::modelAboutToBeReset, context, start);
    connect(table, &QAbstractItemModel::modelReset, context, finish);
    connect(table, &QAbstractItemModel::layoutAboutToBeChanged, context, start);
    connect(table, &QAbstractItemModel::layoutChanged, context, finish);
    connect(table, &QAbstractItemModel::rowsAboutToBeRemoved, context, start);
    connect(table, &QAbstractItemModel::rowsRemoved, context, finish);
    connect(table, &QAbstractItemModel::rowsInserted, context, [weak](const QModelIndex& parent, int first, int last) {
        if (parent.isValid())
            return;
        if (auto current = weak.lock()) {
            if (first < current->indexedRows)
                current->indexedRows = 0;
            current->fromChart(first, last);
        }
    });
    connect(table, &QAbstractItemModel::rowsMoved, context, finish);
    if (idColumn >= 0) {
        connect(table, &QAbstractItemModel::columnsRemoved, context, finish);
        connect(table, &QAbstractItemModel::columnsInserted, context, finish);
        connect(table, &QAbstractItemModel::columnsMoved, context, finish);
        connect(table, &QAbstractItemModel::dataChanged, context,
            [weak, idColumn, idRole](const QModelIndex& top, const QModelIndex& bottom, const QVector<int>& roles) {
                if (top.parent().isValid() || top.column() > idColumn || bottom.column() < idColumn
                    || (!roles.isEmpty() && !roles.contains(idRole)))
                    return;
                if (auto current = weak.lock()) {
                    current->indexedRows = 0;
                    current->fromChart(top.row(), bottom.row());
                }
            });
    }
    if (chart->currentSeries() == series)
        link->fromChart();
    else if (grid->currentIndex().isValid())
        link->fromGrid(grid->currentIndex());
    return true;
}

bool ChartToolsSession::enableBrush(ChartView* chart, bool enabled)
{
    if (!isActive() || !onGuiThread(chart) || !detail::supported(chart))
        return false;
    auto& bindings = *d->plugin.bindings;
    auto* layer = enabled ? bindings.layer(chart, this) : bindings.layers.value(chart).data();
    if (!layer)
        return !enabled;
    layer->brush = enabled;
    if (!enabled) {
        layer->cancelDrag();
        bindings.releaseIdle();
    }
    return true;
}

bool ChartToolsSession::brushX(ChartView* chart, double minimum, double maximum)
{
    if (!isActive() || !onGuiThread(chart) || !detail::supported(chart) || !std::isfinite(minimum)
        || !std::isfinite(maximum) || minimum >= maximum)
        return false;
    const auto layer = d->plugin.bindings->layers.value(chart);
    if (!layer || !layer->brush)
        return false;
    QPointer<ChartToolsSession> guard(this);
    chart->setXRange(minimum, maximum);
    if (guard && layer && layer->chart)
        emit rangeBrushed(chart, minimum, maximum);
    return true;
}

bool ChartToolsSession::
    setVisualMap(ChartView* chart, double minimum, double maximum, const QColor& low, const QColor& high, int series)
{
    if (!isActive() || !onGuiThread(chart) || chart->chartType() != ChartView::Scatter || series < -1
        || (series >= 0 && !chart->seriesModel(series)) || !std::isfinite(minimum) || !std::isfinite(maximum)
        || minimum >= maximum || !low.isValid() || !high.isValid())
        return false;
    auto* layer = d->plugin.bindings->layer(chart, this);
    if (!layer)
        return false;
    auto* model = chart->seriesModel(series);
    layer->mappings.insert(model, ChartLayer::Mapping{minimum, maximum, low, high, {}});
    layer->update();
    return true;
}

void ChartToolsSession::clearVisualMap(ChartView* chart, int series)
{
    if (!isActive())
        return;
    if (auto layer = d->plugin.bindings->layers.value(chart)) {
        if (series == -1)
            layer->mappings.clear();
        else if (auto* source = chart->seriesModel(series))
            layer->mappings.remove(source);
        layer->update();
        d->plugin.bindings->releaseIdle();
    }
}

bool ChartToolsSession::addThreshold(ChartView* chart, double y, const QString& label)
{
    if (!isActive() || !onGuiThread(chart) || !detail::supported(chart) || !std::isfinite(y))
        return false;
    auto* layer = d->plugin.bindings->layer(chart, this);
    if (!layer)
        return false;
    layer->marks.append(ChartLayer::Mark{{0, y}, label, true});
    layer->update();
    return true;
}

bool ChartToolsSession::addTrendLine(ChartView* chart, int series)
{
    if (!isActive() || !onGuiThread(chart) || !detail::supported(chart) || !chart->seriesModel(series))
        return false;
    auto* layer = d->plugin.bindings->layer(chart, this);
    if (!layer)
        return false;
    if (!layer->trends.contains(chart->seriesModel(series)))
        layer->trends.append(chart->seriesModel(series));
    layer->update();
    return true;
}

bool ChartToolsSession::addAnnotation(ChartView* chart, const QPointF& point, const QString& text)
{
    if (!isActive() || !onGuiThread(chart) || !detail::supported(chart) || !std::isfinite(point.x())
        || !std::isfinite(point.y()) || text.isEmpty())
        return false;
    auto* layer = d->plugin.bindings->layer(chart, this);
    if (!layer)
        return false;
    layer->marks.append(ChartLayer::Mark{point, text, false});
    layer->update();
    return true;
}

void ChartToolsSession::clearMarks(ChartView* chart)
{
    if (isActive()) {
        if (auto layer = d->plugin.bindings->layers.value(chart)) {
            layer->clearMarks();
            d->plugin.bindings->releaseIdle();
        }
    }
}

bool ChartToolsSession::saveBookmark(ChartView* chart, const QString& name, const QString& note)
{
    if (!isActive() || !onGuiThread(chart) || !detail::supported(chart) || !chart->seriesCount()
        || name.trimmed().isEmpty())
        return false;
    auto& bindings = *d->plugin.bindings;
    const auto layer = bindings.layers.value(chart);
    Bookmark saved;
    saved.note = note;
    saved.automatic = chart->isAutoRange();
    saved.minimum = chart->minimumX();
    saved.maximum = chart->maximumX();
    saved.selectedSeries = chart->currentSeriesId();
    saved.selectedPoint = chart->currentDataId();
    if (chart->currentRow() >= 0 && (saved.selectedSeries.isEmpty() || saved.selectedPoint.isEmpty()))
        return false;

    for (int i = 0; i < chart->seriesCount(); ++i) {
        const auto id = chart->seriesId(i);
        if (id.isEmpty())
            return false;
        saved.series.append(id);
        if (layer && layer->trends.contains(chart->seriesModel(i)))
            saved.trends.append(id);
    }
    if (layer) {
        saved.marks = layer->marks;
        const auto saveMap = [&](ChartModel* model, const QString& id) {
            const auto it = layer->mappings.constFind(model);
            if (it != layer->mappings.cend())
                saved.mappings.insert(id, {it->minimum, it->maximum, it->low, it->high, {}});
        };
        saveMap(nullptr, {});
        for (int i = 0; i < chart->seriesCount(); ++i)
            saveMap(chart->seriesModel(i), saved.series.at(i));
    }
    if (!bindings.bookmarks.contains(chart)) {
        connect(chart, &QObject::destroyed, &bindings, [scope = &bindings, chart] { scope->bookmarks.remove(chart); });
    }
    bindings.bookmarks[chart].insert(name, saved);
    return true;
}

bool ChartToolsSession::restoreBookmark(ChartView* chart, const QString& name)
{
    if (!isActive() || !onGuiThread(chart) || !detail::supported(chart))
        return false;
    QPointer<Attachments> scope(d->plugin.bindings.get());
    const auto saved = scope->bookmarks.value(chart).value(name);
    if (!saved.hasMatchingSeries(*chart))
        return false;
    const auto modelFor = [chart](const QString& id) { return chart->seriesModel(chart->seriesIndex(id)); };
    if (!saved.selectedSeries.isEmpty()) {
        const auto* model = modelFor(saved.selectedSeries);
        if (!model || model->rowForId(saved.selectedPoint) < 0)
            return false;
    }

    auto layer = scope->layers.value(chart);
    if (!saved.marks.isEmpty() || !saved.trends.isEmpty() || !saved.mappings.isEmpty()) {
        layer = scope->layer(chart, this);
        if (!layer)
            return false;
    }
    if (layer) {
        layer->cancelDrag();
        layer->marks = saved.marks;
        layer->trends.clear();
        for (const auto& id : saved.trends)
            layer->trends.append(modelFor(id));
        layer->mappings.clear();
        for (auto it = saved.mappings.cbegin(); it != saved.mappings.cend(); ++it)
            layer->mappings.insert(it.key().isEmpty() ? nullptr : modelFor(it.key()), it.value());
        layer->update();
        scope->releaseIdle();
    }

    // Observers may veto the requested state, tear down the view or stop the session.
    QPointer<ChartView> target(chart);
    const auto matches = [&] {
        return scope && target && saved.hasMatchingRange(*target) && saved.hasMatchingSeries(*target);
    };
    if (saved.automatic)
        chart->resetXRange();
    else
        chart->setXRange(saved.minimum, saved.maximum);
    if (!matches())
        return false;
    if (saved.selectedSeries.isEmpty())
        target->setCurrentPoint(-1, -1);
    else if (!target->setCurrentPointById(saved.selectedSeries, saved.selectedPoint))
        return false;
    return matches() && target->currentSeriesId() == saved.selectedSeries
        && target->currentDataId() == saved.selectedPoint;
}

QStringList ChartToolsSession::bookmarkNames(ChartView* chart) const
{
    return isActive() ? QStringList(d->plugin.bindings->bookmarks.value(chart).keys()) : QStringList{};
}

QString ChartToolsSession::bookmarkNote(ChartView* chart, const QString& name) const
{
    return isActive() ? d->plugin.bindings->bookmarks.value(chart).value(name).note : QString();
}

QStringList ChartToolsSession::bookmarkSeriesIds(ChartView* chart, const QString& name) const
{
    return isActive() ? d->plugin.bindings->bookmarks.value(chart).value(name).series : QStringList{};
}

bool ChartToolsSession::removeBookmark(ChartView* chart, const QString& name)
{
    if (!isActive())
        return false;
    auto& saved = d->plugin.bindings->bookmarks;
    const auto it = saved.find(chart);
    return it != saved.end() && it->remove(name);
}

} // namespace fluent::charttools
