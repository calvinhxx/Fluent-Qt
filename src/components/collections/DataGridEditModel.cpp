#include "DataGridEditModel.h"

#include <QHash>
#include <QPersistentModelIndex>
#include <QPointer>
#include <algorithm>

namespace fluent::collections {
namespace {
bool editable(const QModelIndex& index)
{
    const auto flags = index.flags();
    return flags.testFlag(Qt::ItemIsEnabled) && flags.testFlag(Qt::ItemIsEditable);
}
} // namespace

struct DataGridEditModel::Private {
    struct Draft {
        QVariant original;
        QVariant value;
    };
    // Keep source identities through sorting and row moves, never a visual row number.
    // zh_CN: 按持久源索引跟踪排序和行移动，避免使用显示行号。
    QHash<QPersistentModelIndex, Draft> drafts;
    QMetaObject::Connection destruction;
    int reportedCount = 0;
    bool writing = false;
    bool switching = false;
};

DataGridEditModel::DataGridEditModel(QObject* parent) : QIdentityProxyModel(parent), d(std::make_unique<Private>())
{
    connect(this, &QAbstractItemModel::modelReset, this, &DataGridEditModel::invalidateDrafts);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &DataGridEditModel::pruneDrafts);
    connect(this, &QAbstractItemModel::columnsRemoved, this, &DataGridEditModel::pruneDrafts);
    connect(this, &QAbstractItemModel::layoutChanged, this, &DataGridEditModel::pruneDrafts);
}

DataGridEditModel::~DataGridEditModel() = default;

void DataGridEditModel::setSourceModel(QAbstractItemModel* source)
{
    if (source == sourceModel() || d->switching || (source && source->thread() != thread()))
        return;
    for (auto* upstream = source; upstream;) {
        if (upstream == this)
            return;
        auto* proxy = qobject_cast<QAbstractProxyModel*>(upstream);
        upstream = proxy ? proxy->sourceModel() : nullptr;
    }
    const QPointer<DataGridEditModel> self(this);
    d->switching = true;
    disconnect(d->destruction);
    QIdentityProxyModel::setSourceModel(source);
    if (!self)
        return;
    if (sourceModel())
        d->destruction = connect(sourceModel(), &QObject::destroyed, this, &DataGridEditModel::invalidateDrafts);
    d->switching = false;
}

QModelIndex DataGridEditModel::sourceCell(const QModelIndex& index) const
{
    return index.isValid() && index.model() == this && sourceModel() ? mapToSource(index) : QModelIndex();
}

QVariant DataGridEditModel::data(const QModelIndex& index, int role) const
{
    const auto cell = sourceCell(index);
    if (!d->drafts.isEmpty() && (role == Qt::DisplayRole || role == Qt::EditRole)) {
        const auto draft = d->drafts.constFind(cell);
        if (draft != d->drafts.cend())
            return draft->value;
    }
    return cell.data(role);
}

QMap<int, QVariant> DataGridEditModel::itemData(const QModelIndex& index) const
{
    const auto cell = sourceCell(index);
    if (!cell.isValid())
        return {};
    auto values = sourceModel()->itemData(cell);
    const auto draft = d->drafts.constFind(cell);
    if (draft != d->drafts.cend()) {
        values[Qt::DisplayRole] = draft->value;
        values[Qt::EditRole] = draft->value;
    }
    return values;
}

bool DataGridEditModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (d->writing || d->switching || (role != Qt::EditRole && role != Qt::DisplayRole))
        return false;
    const auto cell = sourceCell(index);
    if (!cell.isValid() || !editable(cell))
        return false;

    const QVariant current = cell.data(Qt::EditRole);
    const auto draft = d->drafts.find(cell);
    if (draft == d->drafts.end()) {
        if (current == value)
            return true;
        d->drafts.insert(cell, {current, value});
    } else if (value == draft->original || value == current) {
        d->drafts.erase(draft);
    } else if (draft->value == value) {
        return true;
    } else {
        draft->value = value;
    }

    const QPointer<DataGridEditModel> self(this);
    emit dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole});
    if (self)
        notifyChanges();
    return true;
}

bool DataGridEditModel::setItemData(const QModelIndex& index, const QMap<int, QVariant>& roles)
{
    return roles.size() == 1 && setData(index, roles.first(), roles.firstKey());
}

int DataGridEditModel::pendingCount() const
{
    return d->drafts.size();
}

QModelIndexList DataGridEditModel::pendingIndexes() const
{
    QModelIndexList indexes;
    indexes.reserve(pendingCount());
    for (auto it = d->drafts.cbegin(); it != d->drafts.cend(); ++it) {
        if (it.key().isValid())
            indexes.append(mapFromSource(it.key()));
    }
    std::sort(indexes.begin(), indexes.end());
    return indexes;
}

bool DataGridEditModel::isModified(const QModelIndex& index) const
{
    return !d->drafts.isEmpty() && d->drafts.contains(sourceCell(index));
}

QVariant DataGridEditModel::originalValue(const QModelIndex& index) const
{
    const auto cell = sourceCell(index);
    const auto draft = d->drafts.constFind(cell);
    return draft == d->drafts.cend() ? cell.data(Qt::EditRole) : draft->original;
}

bool DataGridEditModel::hasConflict(const QModelIndex& index) const
{
    const auto cell = sourceCell(index);
    const auto draft = d->drafts.constFind(cell);
    return draft != d->drafts.cend() && cell.data(Qt::EditRole) != draft->original;
}

bool DataGridEditModel::applyChanges()
{
    if (d->writing || d->switching)
        return false;
    if (d->drafts.isEmpty())
        return true;
    auto cells = d->drafts.keys();
    std::sort(cells.begin(), cells.end());
    const auto canWrite = [this](const QPersistentModelIndex& cell) {
        const auto draft = d->drafts.constFind(cell);
        return cell.isValid() && draft != d->drafts.cend() && editable(cell)
            && cell.data(Qt::EditRole) == draft->original;
    };
    if (!std::all_of(cells.cbegin(), cells.cend(), canWrite))
        return false;

    // Each accepted write can synchronously reorder the source, change another cell or reset the model.
    // zh_CN: 每次源写入都可能同步排序、修改其他单元格或重置模型，因此在写入前重新检查。
    const QPointer<DataGridEditModel> self(this);
    d->writing = true;
    bool success = true;
    for (const auto& cell : cells) {
        if (!canWrite(cell)) {
            success = false;
            break;
        }
        const auto value = d->drafts.value(cell).value;
        const bool accepted = sourceModel()->setData(cell, value, Qt::EditRole);
        if (!self)
            return false;
        if (!accepted || !cell.isValid() || !d->drafts.remove(cell)) {
            success = false;
            break;
        }
        const QModelIndex index = mapFromSource(cell);
        emit dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole});
        if (!self)
            return false;
    }
    d->writing = false;
    if (pendingCount() != d->reportedCount)
        notifyChanges();
    return success;
}

void DataGridEditModel::discardChanges()
{
    if (d->writing || d->drafts.isEmpty())
        return;
    const QPointer<DataGridEditModel> self(this);
    const auto cells = d->drafts.keys();
    d->drafts.clear();
    for (const auto& cell : cells) {
        if (cell.isValid() && cell.model() == sourceModel()) {
            const QModelIndex index = mapFromSource(cell);
            emit dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole});
            if (!self)
                return;
        }
    }
    notifyChanges();
}

void DataGridEditModel::pruneDrafts()
{
    const int before = pendingCount();
    for (auto it = d->drafts.begin(); it != d->drafts.end();) {
        if (it.key().isValid())
            ++it;
        else
            it = d->drafts.erase(it);
    }
    if (pendingCount() != before)
        notifyChanges();
}

void DataGridEditModel::invalidateDrafts()
{
    if (d->drafts.isEmpty())
        return;
    d->drafts.clear();
    notifyChanges();
}

void DataGridEditModel::notifyChanges()
{
    if (d->reportedCount != pendingCount()) {
        const QPointer<DataGridEditModel> self(this);
        d->reportedCount = pendingCount();
        emit pendingCountChanged(d->reportedCount);
        if (!self)
            return;
    }
    emit pendingChangesChanged();
}

} // namespace fluent::collections
