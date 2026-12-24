#include "CollectionClipboard_p.h"

#include <QCoreApplication>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QPointer>
#include <QHash>
#include <QTableView>
#include <QTreeView>
#include <algorithm>
#include <limits>
#include <optional>

#include "compatibility/private/ClipboardCompat_p.h"
#include "components/foundation/overlay/OverlayPresentation.h"
#include "components/menus_toolbars/Menu.h"

namespace fluent::collections::detail {
namespace {

struct CopyRow {
    QModelIndex anchor;
    QVector<int> order;
    QVector<int> columns;
};

// The installed model may already be sorted or filtered by a proxy. Never
// walk the source model, the frozen mirror, or unrelated collapsed branches.
// zh_CN: 按视图当前模型读取，不回溯代理源模型，也不遍历冻结副本或无关的折叠分支。
class CopyLayout {
public:
    explicit CopyLayout(const QAbstractItemView* view)
        : view(view), tree(qobject_cast<const QTreeView*>(view)), table(qobject_cast<const QTableView*>(view)),
          header(tree ? tree->header() : table->horizontalHeader())
    {}

    bool visibleColumn(const QModelIndex& index) const
    {
        return index.isValid() && index.model() == view->model() && index.column() < header->count()
            && !header->isSectionHidden(index.column())
            && !(tree && index.column() != 0 && tree->isFirstColumnSpanned(index.row(), index.parent()));
    }

    QVector<int> rowOrder(const QModelIndex& index) const
    {
        const auto root = view->rootIndex();
        if (table) {
            if (index.parent() != root || table->isRowHidden(index.row()))
                return {};
            return {table->verticalHeader()->visualIndex(index.row())};
        }
        QVector<int> path;
        for (QModelIndex node = index; node.isValid() && node != root;) {
            const auto parent = node.parent();
            if (tree->isRowHidden(node.row(), parent))
                return {};
            path.append(node.row());
            if (parent == root) {
                std::reverse(path.begin(), path.end());
                return path;
            }
            if (!tree->isExpanded(parent))
                return {};
            node = parent;
        }
        return {};
    }

    const QAbstractItemView* view;
    const QTreeView* tree;
    const QTableView* table;
    const QHeaderView* header;
};

void appendField(QString& text, QString field, bool singleColumn)
{
    // A single-column list is also valid CSV. Quote commas and trailing
    // empty fields so the existing paste parser can round-trip either form.
    // zh_CN: 单列数据也可能被识别成 CSV。转义逗号和空值，供粘贴时还原。
    if (field.contains(QLatin1Char('"')) || field.contains(QLatin1Char('\t')) || field.contains(QLatin1Char('\n'))
        || field.contains(QLatin1Char('\r'))
        || (singleColumn && (field.isEmpty() || field.contains(QLatin1Char(','))))) {
        field.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        text += QLatin1Char('"') + field + QLatin1Char('"');
    } else {
        text += field;
    }
}

QVector<int> visibleSections(const QHeaderView* header, int first, int last)
{
    QVector<int> result;
    for (int section = first; section <= last && section < header->count(); ++section) {
        if (!header->isSectionHidden(section))
            result.append(section);
    }
    if (header->sectionsMoved()) {
        std::sort(result.begin(), result.end(), [header](int a, int b) {
            return header->visualIndex(a) < header->visualIndex(b);
        });
    }
    return result;
}

template <typename CellAt>
std::optional<QString> encodeTable(const QAbstractItemModel* model,
    int rowCount,
    const QVector<int>& columns,
    bool includeHeaders,
    CellAt cellAt)
{
    if (!rowCount || columns.isEmpty() || qint64(rowCount) * columns.size() > std::numeric_limits<int>::max())
        return std::nullopt;
    const bool singleColumn = columns.size() == 1;
    QString text;
    if (includeHeaders) {
        for (int i = 0; i < columns.size(); ++i) {
            if (i)
                text += QLatin1Char('\t');
            appendField(text, model->headerData(columns.at(i), Qt::Horizontal, Qt::DisplayRole).toString(),
                singleColumn);
        }
    }
    bool any = false;
    for (int r = 0; r < rowCount; ++r) {
        if (includeHeaders || r)
            text += QLatin1Char('\n');
        for (int i = 0; i < columns.size(); ++i) {
            if (i)
                text += QLatin1Char('\t');
            const auto cell = cellAt(r, columns.at(i));
            if (!cell.isValid())
                continue;
            any = true;
            const auto value = cell.data(Qt::DisplayRole).toString();
            if (singleColumn && rowCount == 1 && !includeHeaders)
                return value;
            appendField(text, value, singleColumn);
        }
    }
    if (!any)
        return std::nullopt;
    return text;
}

std::optional<QString> copyText(const QAbstractItemView* view,
    CollectionClipboard::Scope scope,
    const QModelIndex& target,
    bool includeHeaders)
{
    if (!view->model() || !view->isEnabled() || !view->selectionModel())
        return std::nullopt;
    const CopyLayout layout(view);
    const auto* model = view->model();
    const auto ranges =
        scope == CollectionClipboard::Selection ? view->selectionModel()->selection() : QItemSelection{};
    if (ranges.isEmpty()) {
        const auto index = scope == CollectionClipboard::Selection ? view->currentIndex() : target;
        if (!layout.visibleColumn(index) || layout.rowOrder(index).isEmpty())
            return std::nullopt;
        if (scope == CollectionClipboard::Cell)
            return index.data(Qt::DisplayRole).toString();
        const auto columns = scope == CollectionClipboard::Row
            ? visibleSections(layout.header, 0, layout.header->count() - 1)
            : QVector<int>{index.column()};
        return encodeTable(model, 1, columns, includeHeaders, [&](int, int column) {
            const auto cell = index.siblingAtColumn(column);
            return layout.visibleColumn(cell) ? cell : QModelIndex{};
        });
    }

    // A rectangular selection needs only the two axes, even for Select All.
    // zh_CN: 连续区域只保留两个轴的下标，避免全选时为每个单元格分配索引。
    if (layout.table && ranges.size() == 1) {
        const auto& range = ranges.first();
        const auto parent = view->rootIndex();
        if (!range.isValid() || range.model() != model || range.parent() != parent)
            return std::nullopt;
        auto rows = visibleSections(layout.table->verticalHeader(), range.top(), range.bottom());
        auto columns = visibleSections(layout.header, range.left(), range.right());
        const auto selectedCell = [&](int row, int column) {
            const auto cell = model->index(row, column, parent);
            const auto flags = cell.flags();
            return (flags & Qt::ItemIsSelectable) && (flags & Qt::ItemIsEnabled) ? cell : QModelIndex{};
        };
        // A Qt range can cover entire disabled sections. Match selectedIndexes()
        // without expanding the range or reading unselected display values.
        // zh_CN: Qt 选区可能覆盖整行或整列禁用项。按实际可选项收缩范围，保留内部空位。
        const auto emptyRow = [&](int row) {
            return std::none_of(columns.cbegin(), columns.cend(), [&](int column) {
                return selectedCell(row, column).isValid();
            });
        };
        rows.erase(std::remove_if(rows.begin(), rows.end(), emptyRow), rows.end());
        const auto emptyColumn = [&](int column) {
            return std::none_of(rows.cbegin(), rows.cend(), [&](int row) {
                return selectedCell(row, column).isValid();
            });
        };
        columns.erase(std::remove_if(columns.begin(), columns.end(), emptyColumn), columns.end());
        return encodeTable(model, rows.size(), columns, includeHeaders, [&](int row, int column) {
            return selectedCell(rows.at(row), column);
        });
    }

    // Disjoint cells and tree nodes may have different parents. Keep only
    // participating rows and columns. Do not query data() for the holes.
    // zh_CN: 离散选区和树节点可能跨越多个父项。只保留选中行列，空位不读取模型值。
    QVector<CopyRow> rows;
    QHash<QModelIndex, int> offsets;
    QHash<int, int> marks;
    const auto indexes = view->selectionModel()->selectedIndexes();
    for (const auto& cell : indexes) {
        if (!layout.visibleColumn(cell))
            continue;
        const auto anchor = cell.siblingAtColumn(0);
        int offset = offsets.value(anchor, -1);
        if (offset < 0) {
            auto order = layout.rowOrder(anchor);
            if (order.isEmpty())
                continue;
            offset = rows.size();
            offsets.insert(anchor, offset);
            rows.append(CopyRow{anchor, std::move(order), {}});
        }
        rows[offset].columns.append(cell.column());
        marks.insert(cell.column(), -1);
    }
    std::sort(rows.begin(), rows.end(), [](const CopyRow& a, const CopyRow& b) { return a.order < b.order; });
    auto columns = marks.keys().toVector();
    std::sort(columns.begin(), columns.end(), [&](int a, int b) {
        return layout.header->visualIndex(a) < layout.header->visualIndex(b);
    });
    return encodeTable(model, rows.size(), columns, includeHeaders, [&](int r, int column) {
        const auto& row = rows.at(r);
        if (column == columns.first()) {
            for (int c : row.columns)
                marks[c] = r;
        }
        return marks.value(column) == r ? row.anchor.siblingAtColumn(column) : QModelIndex{};
    });
}

} // namespace

void CollectionClipboard::copy(Scope scope, const QModelIndex& index, bool includeHeaders) const
{
    const QPointer<QAbstractItemView> guard(m_view);
    const auto text = copyText(m_view, scope, index, includeHeaders);
    if (!guard)
        return;
    if (!text) {
        m_completed(false);
        return;
    }
    ::compatibility::detail::copyText(m_view, *text, m_completed);
}

bool CollectionClipboard::showMenu(const QPoint& point, bool keyboard) const
{
    if (m_view->contextMenuPolicy() != Qt::DefaultContextMenu || !m_view->isEnabled() || !m_view->model())
        return false;
    const auto index = keyboard ? m_view->currentIndex() : m_view->indexAt(point);
    if (!index.isValid())
        return false;
    const QPoint pos = keyboard ? m_view->visualRect(index).intersected(m_view->viewport()->rect()).center() : point;
    auto* menu = new menus_toolbars::FluentMenu(QString(), m_view);
    menu->setObjectName(QStringLiteral("fluentCollectionCopyMenu"));
    const QPersistentModelIndex anchor(index);
    // Each action keeps its own copy after the temporary menu request expires.
    const auto& request = *this;
    const auto add =
        [menu, &request, &anchor](const QString& name, const QString& label, Scope scope, bool headers = false) {
            auto* action = menu->addAction(label);
            action->setObjectName(name);
            if (scope == Selection && !headers) {
                action->setShortcut(QKeySequence::Copy);
                action->setShortcutContext(Qt::WidgetShortcut);
            }
            QObject::connect(action, &QAction::triggered, request.m_view, [request, anchor, scope, headers] {
                if (anchor.isValid() && anchor.model() == request.m_view->model())
                    request.copy(scope, anchor, headers);
                else
                    request.m_completed(false);
            });
        };
    add(QStringLiteral("copyCell"), QCoreApplication::translate("FluentCollectionCopy", "Copy cell"), Cell);
    add(QStringLiteral("copyRow"), QCoreApplication::translate("FluentCollectionCopy", "Copy row"), Row);
    if (m_view->selectionModel() && m_view->selectionModel()->isSelected(index)) {
        menu->addSeparator();
        add(QStringLiteral("copySelection"), QCoreApplication::translate("FluentCollectionCopy", "Copy selection"),
            Selection);
        add(QStringLiteral("copyWithHeaders"), QCoreApplication::translate("FluentCollectionCopy", "Copy with headers"),
            Selection, true);
    } else {
        add(QStringLiteral("copyWithHeaders"),
            QCoreApplication::translate("FluentCollectionCopy", "Copy row with headers"), Row, true);
    }
    QObject::connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    overlay::presentation::popupMenu(menu, m_view->viewport(), pos);
    return true;
}

} // namespace fluent::collections::detail
