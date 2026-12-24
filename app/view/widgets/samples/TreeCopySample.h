#pragma once

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

inline QWidget* createTreeCopySample(QWidget* parent)
{
    auto* panel = new QWidget(parent);
    panel->setMaximumWidth(560);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto* tree = new collections::TreeView(panel);
    tree->setAccessibleName(QStringLiteral("Shared documents"));
    tree->setHeaderHidden(false);
    tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree->setSelectionMode(collections::SelectionMode::Extended);
    tree->setCopyMenuEnabled(true);
    auto* model = new QStandardItemModel(tree);
    model->setHorizontalHeaderLabels({QStringLiteral("Name"), QStringLiteral("Owner"), QStringLiteral("Size")});
    auto* folder = new QStandardItem(QStringLiteral("Design"));
    folder->appendRow({new QStandardItem(QStringLiteral("Brief.pdf")), new QStandardItem(QStringLiteral("Maya")),
        new QStandardItem(QStringLiteral("84 KB"))});
    folder->appendRow({new QStandardItem(QStringLiteral("Logo.svg")), new QStandardItem(QStringLiteral("Kai")),
        new QStandardItem(QStringLiteral("12 KB"))});
    model->appendRow({folder, new QStandardItem(QStringLiteral("Maya")), new QStandardItem(QStringLiteral("96 KB"))});
    model->appendRow({new QStandardItem(QStringLiteral("Notes.txt")), new QStandardItem(QStringLiteral("Sam")),
        new QStandardItem(QStringLiteral("2 KB"))});
    tree->setModel(model);
    tree->setColumnWidth(0, 196);
    tree->setFixedHeight(168);
    tree->expandAll();
    const auto first = folder->child(0)->index();
    tree->setCurrentIndex(first);
    const QItemSelection range(first, folder->child(1)->index());
    tree->selectionModel()->select(range, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    layout->addWidget(tree);

    auto* copy = new basicinput::Button(QStringLiteral("Copy with headers"), panel);
    copy->setObjectName(QStringLiteral("treeCopyWithHeaders"));
    layout->addWidget(copy, 0, Qt::AlignLeading);
    QObject::connect(copy, &basicinput::Button::clicked, tree, [tree] { tree->copySelection(true); });
    const auto showCopyResult = [panel](bool ok) {
        using status_info::Toast;
        Toast::showOrUpdateToast(panel, QStringLiteral("gallery.action-feedback"),
            ok ? QStringLiteral("Copied to clipboard") : QStringLiteral("Copy failed. Try again."),
            ok ? Toast::Success : Toast::Warning, ok ? 2200 : 4500, Toast::Top, QMargins(16, 50, 16, 16));
    };
    QObject::connect(tree, &collections::TreeView::copyCompleted, panel, showCopyResult);
    return panel;
}

} // namespace fluent::gallery
