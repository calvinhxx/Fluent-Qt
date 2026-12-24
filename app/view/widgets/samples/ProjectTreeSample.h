#pragma once

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QStandardItemModel>

namespace fluent::gallery {

inline collections::TreeView* createProjectTree(QWidget* parent)
{
    auto* tree = new collections::TreeView(parent);
    tree->setObjectName(QStringLiteral("treeProjectTasks"));
    tree->setAccessibleName(QStringLiteral("Project tasks"));
    tree->setHeaderHidden(false);
    tree->setSelectionIndicatorVisible(true);
    tree->setFixedHeight(280);
    tree->setMaximumWidth(720);

    auto* model = new QStandardItemModel(tree);
    model->setHorizontalHeaderLabels(
        {QStringLiteral("Project"), QStringLiteral("Owner"), QStringLiteral("Status"), QStringLiteral("Tasks")});
    const auto numeric = Qt::AlignRight | Qt::AlignVCenter;
    model->setHeaderData(3, Qt::Horizontal, int(numeric), Qt::TextAlignmentRole);
    auto* root = model->invisibleRootItem();
    auto add =
        [root, numeric](QStandardItem* group, const char* name, const char* owner, const char* status, int tasks) {
            auto* title = new QStandardItem(QString::fromLatin1(name));
            title->setCheckable(true);
            if (group == root) {
                auto font = title->font();
                font.setWeight(QFont::DemiBold);
                title->setFont(font);
            }
            auto* count = new QStandardItem;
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
    return tree;
}

} // namespace fluent::gallery
