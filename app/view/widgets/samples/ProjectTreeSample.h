#pragma once

#include <FluentQt/FluentQt.h>
#include <QBoxLayout>
#include <QHeaderView>
#include <QStandardItemModel>

namespace fluent::gallery {

inline QWidget* createProjectTree(QWidget* parent)
{
    using TreeView = collections::TreeView;
    using Lines = TreeView::GridLinesVisibility;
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

    const auto addChoice = [panel, options](const QString& name, const QString& caption) {
        auto* group = new QWidget(panel);
        auto* row = new QHBoxLayout(group);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(6);
        auto* label = new textfields::Label(caption, group);
        label->setFluentTypography(Typography::FontRole::Caption);
        auto* choice = new basicinput::ComboBox(group);
        choice->setObjectName(name);
        choice->setAccessibleName(caption);
        row->addWidget(label);
        row->addWidget(choice);
        options->addWidget(group);
        return choice;
    };
    auto* density = addChoice(QStringLiteral("treeDensity"), QStringLiteral("Density"));
    density->addItems({QStringLiteral("Compact"), QStringLiteral("Standard"), QStringLiteral("Comfortable")});
    density->setCurrentIndex(1);
    auto* lines = addChoice(QStringLiteral("treeGridLines"), QStringLiteral("Grid lines"));
    lines->addItems(
        {QStringLiteral("None"), QStringLiteral("Horizontal"), QStringLiteral("Vertical"), QStringLiteral("Both")});
    lines->setCurrentIndex(1);

    const auto addSwitch = [panel, options](const QString& name, const QString& caption) {
        auto* toggle = new basicinput::ToggleSwitch(panel);
        toggle->setObjectName(name);
        toggle->setAccessibleName(caption);
        toggle->setOnContent(caption);
        toggle->setOffContent(caption);
        options->addWidget(toggle);
        return toggle;
    };
    auto* stripes = addSwitch(QStringLiteral("treeAlternatingRows"), QStringLiteral("Alternating rows"));
    stripes->setIsOn(true);
    auto* editable = addSwitch(QStringLiteral("treeEditable"), QStringLiteral("Editable"));

    auto* tree = new TreeView(panel);
    tree->setObjectName(QStringLiteral("treeProjectTasks"));
    tree->setAccessibleName(QStringLiteral("Project tasks"));
    tree->setHeaderHidden(false);
    tree->setSelectionIndicatorVisible(true);
    tree->setDefaultRowHeight(36);
    tree->setAlternatingRowColors(true);
    tree->setGridLinesVisibility(Lines::Horizontal);
    tree->setFixedHeight(296);
    body->addWidget(tree);

    QObject::connect(density, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), tree, [tree](int index) {
        static constexpr int heights[] = {30, 36, 44};
        if (index >= 0 && index < 3)
            tree->setDefaultRowHeight(heights[index]);
    });
    QObject::connect(lines, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), tree, [tree](int index) {
        static constexpr Lines modes[] = {Lines::None, Lines::Horizontal, Lines::Vertical, Lines::Both};
        if (index >= 0 && index < 4)
            tree->setGridLinesVisibility(modes[index]);
    });
    QObject::connect(stripes, &basicinput::ToggleSwitch::toggled, tree, &TreeView::setAlternatingRowColors);
    QObject::connect(editable, &basicinput::ToggleSwitch::toggled, tree, [tree](bool enabled) {
        tree->setEditTriggers(enabled
                ? QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                : QAbstractItemView::NoEditTriggers);
    });

    auto* model = new QStandardItemModel(tree);
    model->setHorizontalHeaderLabels(
        {QStringLiteral("Project"), QStringLiteral("Owner"), QStringLiteral("Status"), QStringLiteral("Tasks")});
    const auto numeric = Qt::AlignRight | Qt::AlignVCenter;
    model->setHeaderData(3, Qt::Horizontal, int(numeric), Qt::TextAlignmentRole);
    auto* root = model->invisibleRootItem();
    auto add =
        [root, numeric](QStandardItem* group, const char* name, const char* owner, const char* status, int tasks) {
            auto* title = new QStandardItem(QString::fromLatin1(name));
            title->setEditable(false);
            title->setCheckable(true);
            if (group == root) {
                auto font = title->font();
                font.setWeight(QFont::DemiBold);
                title->setFont(font);
            }
            auto* count = new QStandardItem;
            count->setEditable(false);
            count->setData(tasks, Qt::DisplayRole);
            count->setTextAlignment(numeric);
            group->appendRow({title, new QStandardItem(QString::fromLatin1(owner)),
                new QStandardItem(QString::fromLatin1(status)), count});
            return title;
        };
    auto* desktop = add(root, "Desktop", "Maya", "In review", 16);
    add(desktop, "Navigation", "Kai", "Done", 8)->setCheckState(Qt::Checked);
    auto* tables = add(desktop, "Tables", "Ian", "In review", 5);
    add(desktop, "Settings", "Ada", "Active", 3);
    auto* mobile = add(root, "Mobile", "Noah", "Active", 12);
    add(mobile, "Search", "Sam", "Active", 10);
    add(mobile, "Alerts", "Jade", "Done", 2);

    tree->setModel(model);
    tree->setColumnWidth(0, 220);
    tree->setColumnWidth(1, 108);
    tree->setColumnWidth(2, 128);
    tree->setColumnWidth(3, 88);
    tree->header()->setSortIndicator(0, Qt::AscendingOrder);
    tree->setSortingEnabled(true);
    tree->expandAll();
    tree->setSelectedItem(tables->index());
    return panel;
}

} // namespace fluent::gallery
