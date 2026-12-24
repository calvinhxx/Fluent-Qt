#pragma once

#include <QAbstractItemModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>

namespace fluent::collections::detail {

constexpr int maxColumnStateBytes = 1024 * 1024;

// Import checks the record alone. Applying it also checks the target model's column schema.
// zh_CN: 导入时仅检查记录，应用布局时还需核对目标模型的列结构。
inline bool
validColumnState(const QJsonObject& root, const QAbstractItemModel* model = nullptr, const QModelIndex& parent = {})
{
    const QJsonArray columns = root.value("columns").toArray();
    const int count = model ? model->columnCount(parent) : int(columns.size());
    const int sort = root.value("sortColumn").toInt(-2);
    const int order = root.value("sortOrder").toInt(-1);
    if (root.value("version").toInt() != 1 || columns.size() != count || sort < -1 || sort >= count
        || (order != 0 && order != 1) || !root.value("sorting").isBool()
        || (!model && !root.value("columns").isArray()))
        return false;
    QSet<int> seen;
    bool sawUnpinned = false;
    for (const auto& value : columns) {
        const auto item = value.toObject();
        const int c = item.value("column").toInt(-1);
        const int width = item.value("width").toInt(-1);
        if (c < 0 || c >= count || seen.contains(c) || width < 0 || width > 16777215 || !item.value("visible").isBool()
            || !item.value("pinned").isBool()
            || (model ? item.value("title").toString() != model->headerData(c, Qt::Horizontal).toString()
                      : !item.value("title").isString())
            || (sawUnpinned && item.value("pinned").toBool()))
            return false;
        sawUnpinned |= !item.value("pinned").toBool();
        seen.insert(c);
    }
    return true;
}

} // namespace fluent::collections::detail
