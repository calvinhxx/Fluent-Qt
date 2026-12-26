#pragma once

#include <FluentQt/FluentQt.h>
#include <QBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QPainter>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>

namespace fluent::gallery {

// The fixed source is in preorder. Only visible rows reach DataGrid, so stripes,
// selection, grid lines and clipboard operations use ordinary table indexes.
// zh_CN: 固定数据按先序排列，只将可见行交给表格，保留表格原有的绘制、选择和复制行为。
class ProjectHierarchyModel final : public QSortFilterProxyModel {
    enum Role { ParentRow = Qt::UserRole + 1, Depth, Expanded };

public:
    explicit ProjectHierarchyModel(collections::DataGrid* grid) : QSortFilterProxyModel(grid), m_grid(grid)
    {
        auto* source = new QStandardItemModel(this);
        source->setHorizontalHeaderLabels({"Project", "Owner", "Status", "Tasks"});
        const auto numeric = Qt::AlignRight | Qt::AlignVCenter;
        source->setHeaderData(3, Qt::Horizontal, int(numeric), Qt::TextAlignmentRole);
        const auto add =
            [source, numeric](int parent, const QString& name, const QString& owner, const QString& status, int tasks,
                const QVariant& expanded = {}) {
                auto* title = new QStandardItem(name);
                title->setEditable(false);
                title->setData(parent, ParentRow);
                title->setData(parent < 0 ? 0 : source->item(parent)->data(Depth).toInt() + 1, Depth);
                if (expanded.isValid()) {
                    title->setData(expanded, Expanded);
                    auto font = title->font();
                    font.setWeight(QFont::DemiBold);
                    title->setFont(font);
                }
                auto* count = new QStandardItem;
                count->setEditable(false);
                count->setData(tasks, Qt::DisplayRole);
                count->setTextAlignment(numeric);
                source->appendRow({title, new QStandardItem(owner), new QStandardItem(status), count});
                return title->row();
            };
        const int desktop = add(-1, "Desktop", "Maya", "In review", 16, true);
        add(desktop, "Navigation", "Kai", "Done", 8);
        const int tables = add(desktop, "Tables", "Ian", "In review", 5, true);
        add(tables, "Sorting", "Kai", "Done", 2);
        add(tables, "Editing", "Ian", "Active", 3);
        add(desktop, "Settings", "Ada", "Active", 3);
        const int mobile = add(-1, "Mobile", "Noah", "Active", 12, false);
        add(mobile, "Search", "Sam", "Active", 10);
        add(mobile, "Alerts", "Jade", "Done", 2);
        setSourceModel(source);
        grid->installEventFilter(this);
        connect(grid, &QAbstractItemView::clicked, this, [this](const QModelIndex& index) { toggle(index); });
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
    {
        if (index.column() != 0 || (role != Qt::DecorationRole && role != Qt::AccessibleTextRole))
            return QSortFilterProxyModel::data(index, role);
        const auto source = mapToSource(index);
        const int depth = source.data(Depth).toInt();
        const auto expanded = source.data(Expanded);
        if (role == Qt::DecorationRole)
            return disclosure(depth, expanded);
        QString label = QStringLiteral("%1, level %2").arg(source.data().toString()).arg(depth + 1);
        if (expanded.isValid())
            label += expanded.toBool() ? QStringLiteral(", expanded") : QStringLiteral(", collapsed");
        return label;
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override
    {
        int ancestor = sourceModel()->index(row, 0, parent).data(ParentRow).toInt();
        while (ancestor >= 0) {
            const auto branch = sourceModel()->index(ancestor, 0);
            if (!branch.data(Expanded).toBool())
                return false;
            ancestor = branch.data(ParentRow).toInt();
        }
        return true;
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched != m_grid)
            return false;
        if (event->type() == QEvent::PaletteChange || event->type() == QEvent::LayoutDirectionChange)
            m_icons.clear();
        if (event->type() != QEvent::KeyPress)
            return false;
        const auto* key = static_cast<QKeyEvent*>(event);
        const auto index = m_grid->currentIndex();
        if (key->modifiers() != Qt::NoModifier || index.column() != 0 || !index.data(Expanded).isValid())
            return false;
        const int open = m_grid->isRightToLeft() ? Qt::Key_Left : Qt::Key_Right;
        const int close = m_grid->isRightToLeft() ? Qt::Key_Right : Qt::Key_Left;
        if (key->key() != Qt::Key_Space && key->key() != Qt::Key_Return && key->key() != Qt::Key_Enter
            && key->key() != (index.data(Expanded).toBool() ? close : open))
            return false;
        if (!key->isAutoRepeat())
            toggle(index);
        return true;
    }

private:
    void toggle(const QModelIndex& index)
    {
        if (index.column() != 0)
            return;
        const auto expanded = index.data(Expanded);
        if (expanded.isValid() && setData(index, !expanded.toBool(), Expanded))
            invalidateFilter();
    }

    // Reserve the same slot for leaves, keeping DisplayRole free of indentation and arrows.
    // zh_CN: 叶节点也预留箭头空间，复制时不带缩进和装饰符号。
    QPixmap disclosure(int depth, const QVariant& expanded) const
    {
        const int key = depth * 3 + (expanded.isValid() ? 1 + int(expanded.toBool()) : 0);
        if (m_icons.contains(key))
            return m_icons.value(key);
        const int width = 16 + 18 * depth;
        QPixmap icon(width * 2, 32);
        icon.setDevicePixelRatio(2);
        icon.fill(Qt::transparent);
        if (expanded.isValid()) {
            QPainter painter(&icon);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(
                QPen(m_grid->palette().color(QPalette::Text), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter.translate(m_grid->isRightToLeft() ? 8 : width - 8, 8);
            if (!expanded.toBool())
                painter.rotate(m_grid->isRightToLeft() ? 90 : -90);
            const QPoint points[] = {{-4, -2}, {0, 2}, {4, -2}};
            painter.drawPolyline(points, 3);
        }
        m_icons.insert(key, icon);
        return icon;
    }

    collections::DataGrid* m_grid;
    mutable QHash<int, QPixmap> m_icons;
};

inline QWidget* createDataGridHierarchy(QWidget* parent)
{
    using Grid = collections::DataGrid;
    using Lines = Grid::GridLinesVisibility;
    auto* panel = new QWidget(parent);
    panel->setMaximumWidth(720);
    auto* body = new QVBoxLayout(panel);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(12);
    auto* options = new layout::FlexLayout;
    options->setWrap(layout::FlexLayout::Wrap::Wrap);
    options->setAlignItems(layout::FlexLayout::AlignItems::Center);
    options->setColumnGap(16);
    options->setRowGap(8);
    body->addLayout(options);
    auto* grid = new Grid(panel);
    grid->setObjectName("projectHierarchyGrid");
    grid->setAccessibleName("Hierarchical project rows");
    grid->setAccessibleDescription("In the Project column, press Space to expand or collapse a group.");
    grid->setModel(new ProjectHierarchyModel(grid));
    grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setSelectionMode(collections::SelectionMode::Single);
    grid->setScrollChainingEnabled(false);
    grid->setCopyMenuEnabled(true);
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setGridLinesVisibility(Lines::Both);
    grid->setAlternatingRowColors(true);
    grid->verticalHeader()->setDefaultSectionSize(36);
    grid->horizontalHeader()->setStretchLastSection(true);
    grid->setColumnWidth(0, 240);
    grid->setColumnWidth(1, 126);
    grid->setColumnWidth(2, 148);
    grid->setColumnWidth(3, 88);
    grid->setFixedHeight(340);
    grid->setCurrentIndex(grid->model()->index(2, 0));
    body->addWidget(grid);

    const auto choice =
        [panel, options](const QString& name, const QString& caption, const QStringList& values, int initial) {
            auto* group = new QWidget(panel);
            auto* row = new QHBoxLayout(group);
            row->setContentsMargins(0, 0, 0, 0);
            row->setSpacing(6);
            auto* label = new textfields::Label(caption, group);
            label->setFluentTypography(Typography::FontRole::Caption);
            auto* combo = new basicinput::ComboBox(group);
            combo->setObjectName(name);
            combo->setAccessibleName(caption);
            combo->addItems(values);
            combo->setCurrentIndex(initial);
            row->addWidget(label);
            row->addWidget(combo);
            options->addWidget(group);
            return combo;
        };
    auto* density = choice("hierarchyDensity", "Density", {"Compact", "Standard", "Comfortable"}, 1);
    auto* lines = choice("hierarchyGridLines", "Grid lines", {"None", "Horizontal", "Vertical", "Both"}, 3);
    QObject::connect(density, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), grid, [grid](int index) {
        static constexpr int heights[] = {30, 36, 44};
        if (index >= 0 && index < 3)
            grid->verticalHeader()->setDefaultSectionSize(heights[index]);
    });
    QObject::connect(lines, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), grid, [grid](int index) {
        static constexpr Lines modes[] = {Lines::None, Lines::Horizontal, Lines::Vertical, Lines::Both};
        if (index >= 0 && index < 4)
            grid->setGridLinesVisibility(modes[index]);
    });
    const auto addSwitch = [panel, options](const QString& name, const QString& caption, bool on) {
        auto* control = new basicinput::ToggleSwitch(panel);
        control->setObjectName(name);
        control->setAccessibleName(caption);
        control->setOnContent(caption);
        control->setOffContent(caption);
        control->setIsOn(on);
        options->addWidget(control);
        return control;
    };
    auto* stripes = addSwitch("hierarchyAlternatingRows", "Alternating rows", true);
    auto* editable = addSwitch("hierarchyEditable", "Editable", false);
    QObject::connect(stripes, &basicinput::ToggleSwitch::toggled, grid, &Grid::setAlternatingRowColors);
    QObject::connect(editable, &basicinput::ToggleSwitch::toggled, grid, [grid](bool enabled) {
        grid->setEditTriggers(enabled
                ? QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                : QAbstractItemView::NoEditTriggers);
    });
    return panel;
}

} // namespace fluent::gallery
