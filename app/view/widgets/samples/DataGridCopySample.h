#pragma once

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

inline QWidget* createDataGridCopySample(QWidget* parent)
{
    auto* panel = new QWidget(parent);
    panel->setMaximumWidth(560);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto* grid = new collections::DataGrid(panel);
    grid->setAccessibleName(QStringLiteral("Service versions"));
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setSelectionMode(collections::SelectionMode::Extended);
    grid->setCopyMenuEnabled(true);
    auto* model = new QStandardItemModel(grid);
    model->setHorizontalHeaderLabels({QStringLiteral("Service"), QStringLiteral("Version"), QStringLiteral("Status")});
    model->appendRow({new QStandardItem(QStringLiteral("Gateway")), new QStandardItem(QStringLiteral("2.8.1")),
        new QStandardItem(QStringLiteral("Ready"))});
    model->appendRow({new QStandardItem(QStringLiteral("Search")), new QStandardItem(QStringLiteral("4.2.0")),
        new QStandardItem(QStringLiteral("Updating"))});
    model->appendRow({new QStandardItem(QStringLiteral("Queue")), new QStandardItem(QStringLiteral("3.1.5")),
        new QStandardItem(QStringLiteral("Ready"))});
    grid->setModel(model);
    grid->horizontalHeader()->setStretchLastSection(true);
    grid->setColumnWidth(0, 164);
    grid->setFixedHeight(148);
    grid->setCurrentIndex(model->index(0, 0));
    const QItemSelection range(model->index(0, 0), model->index(1, 1));
    grid->selectionModel()->select(range, QItemSelectionModel::ClearAndSelect);
    layout->addWidget(grid);

    auto* copy = new basicinput::Button(QStringLiteral("Copy with headers"), panel);
    copy->setObjectName(QStringLiteral("gridCopyWithHeaders"));
    layout->addWidget(copy, 0, Qt::AlignLeading);
    QObject::connect(copy, &basicinput::Button::clicked, grid, [grid] { grid->copySelection(true); });
    const auto showCopyResult = [panel](bool ok) {
        using status_info::Toast;
        Toast::showOrUpdateToast(panel, QStringLiteral("gallery.action-feedback"),
            ok ? QStringLiteral("Copied to clipboard") : QStringLiteral("Copy failed. Try again."),
            ok ? Toast::Success : Toast::Warning, ok ? 2200 : 4500, Toast::Top, QMargins(16, 50, 16, 16));
    };
    QObject::connect(grid, &collections::DataGrid::copyCompleted, panel, showCopyResult);
    return panel;
}

} // namespace fluent::gallery
