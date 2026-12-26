#pragma once

#include <FluentQt/FluentQt.h>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

inline QWidget* createFileTransfers(QWidget* parent)
{
    using collections::FileListView;
    auto* panel = new QWidget(parent);
    panel->setMaximumWidth(720);
    auto* body = new QVBoxLayout(panel);
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(12);
    auto* model = new QStandardItemModel(panel);
    const auto addFile =
        [model](const QString& name, const QString& detail, FileListView::Status state, qreal progress) {
            auto* item = new QStandardItem(name);
            item->setData(detail, FileListView::MetadataRole);
            item->setData(state, FileListView::StatusRole);
            item->setData(progress, FileListView::ProgressRole);
            item->setData(state == FileListView::Rejected, FileListView::RetryableRole);
            model->appendRow(item);
        };
    addFile("brand-guidelines.pdf", "2.4 MB · Ready to use", FileListView::Ready, 1.0);
    addFile("product-shot.png", "3.6 / 5.8 MB · Uploading", FileListView::Uploading, 0.62);
    addFile("research-notes-for-the-autumn-product-release-and-accessibility-review.pdf",
        "Connection lost · Retry when you are ready", FileListView::Rejected, 0.0);
    addFile("icons.zip", "Timed out · Retry when you are ready", FileListView::Rejected, 0.0);
    auto* files = new FileListView(panel);
    files->setObjectName("fileList");
    files->setAccessibleName("Transfer examples");
    files->setMinimumHeight(288);
    files->setBackgroundVisible(false);
    files->setBorderVisible(false);
    files->setProperty("fluentPreserveParentSurface", true);
    files->viewport()->setProperty("fluentPreserveParentSurface", true);
    files->setModel(model);
    body->addWidget(files);

    auto* summary = new textfields::Label(panel);
    summary->setObjectName("transferSummary");
    summary->setWordWrap(true);
    body->addWidget(summary);
    auto* actions = new layout::FlexLayout;
    actions->setWrap(layout::FlexLayout::Wrap::Wrap);
    actions->setColumnGap(10);
    actions->setRowGap(8);
    auto* retryFailed = new basicinput::Button("Retry failed", panel);
    retryFailed->setObjectName("retryFailedTransfers");
    actions->addWidget(retryFailed);
    auto* advance = new basicinput::Button("Advance example transfers", panel);
    advance->setObjectName("advanceTransfer");
    advance->setFluentStyle(basicinput::Button::Subtle);
    actions->addWidget(advance);
    body->addLayout(actions);

    const auto refresh = [model, summary, retryFailed, advance] {
        int uploading = 0, failed = 0;
        for (int i = 0; i < model->rowCount(); ++i) {
            const auto* item = model->item(i);
            uploading += item->data(FileListView::StatusRole).toInt() == FileListView::Uploading;
            failed += item->data(FileListView::RetryableRole).toBool();
        }
        retryFailed->setEnabled(failed > 0);
        advance->setEnabled(uploading > 0);
        summary->setText(QStringLiteral("%1 ready · %2 uploading · %3 failed")
                .arg(model->rowCount() - uploading - failed)
                .arg(uploading)
                .arg(failed));
    };
    const auto retry = [model](const QModelIndex& index) {
        if (!index.data(FileListView::RetryableRole).toBool())
            return;
        model->setData(index, FileListView::Uploading, FileListView::StatusRole);
        model->setData(index, false, FileListView::RetryableRole);
        model->setData(index, "Reconnected · Uploading", FileListView::MetadataRole);
        model->setData(index, 0.0, FileListView::ProgressRole);
    };
    QObject::connect(files, &FileListView::removeRequested, panel, [model, refresh](const QModelIndex& index) {
        model->removeRow(index.row());
        refresh();
    });
    QObject::connect(files, &FileListView::retryRequested, panel, [retry, refresh](const QModelIndex& index) {
        retry(index);
        refresh();
    });
    QObject::connect(retryFailed, &QAbstractButton::clicked, panel, [model, retry, refresh] {
        for (int row = 0; row < model->rowCount(); ++row)
            retry(model->index(row, 0));
        refresh();
    });
    QObject::connect(advance, &QAbstractButton::clicked, panel, [model, refresh] {
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto index = model->index(row, 0);
            if (index.data(FileListView::StatusRole).toInt() != FileListView::Uploading)
                continue;
            const qreal progress = qMin(1.0, index.data(FileListView::ProgressRole).toReal() + 0.19);
            model->setData(index, progress, FileListView::ProgressRole);
            model->setData(index, progress >= 1.0 ? "Ready to use" : "Uploading", FileListView::MetadataRole);
            if (progress >= 1.0)
                model->setData(index, FileListView::Ready, FileListView::StatusRole);
        }
        refresh();
    });
    refresh();
    return panel;
}

} // namespace fluent::gallery
