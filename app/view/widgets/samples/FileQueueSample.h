#pragma once

#include <FluentQt/FluentQt.h>
#include <QFileInfo>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <functional>

namespace fluent::gallery {

// FileDropZone collects paths. The sample owns validation and the queue, without uploading files.
// zh_CN: 拖放区接收路径，示例负责校验和排队，不会上传任何文件。
class FileQueueSample final : public QWidget {
    using Files = collections::FileListView;
    static constexpr int SizeRole = Qt::UserRole + 100;
    static constexpr int Capacity = 5;
    static constexpr qint64 MiB = 1024 * 1024;

public:
    using Selected = std::function<void(const QString&, qint64)>;
    using Picker = std::function<void(QWidget*, const QString&, Selected)>;

    explicit FileQueueSample(QWidget* parent, Picker chooseFiles) : QWidget(parent)
    {
        setMaximumWidth(720);
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(12);
        m_drop = new basicinput::FileDropZone(this);
        m_drop->setObjectName("fileDropZone");
        m_drop->setDescription("Add documents, images or a ZIP archive.");
        m_drop->setHintText("PDF, PNG, JPG, ZIP · Up to 20 MB each · 5 files");
        body->addWidget(m_drop);
        m_summary = new textfields::Label(this);
        m_summary->setObjectName("fileQueueSummary");
        m_summary->setFluentTypography(Typography::FontRole::BodyStrong);
        m_summary->setWordWrap(true);
        body->addWidget(m_summary);
        m_model = new QStandardItemModel(this);
        auto* files = new Files(this);
        files->setObjectName("selectedFiles");
        files->setAccessibleName("Selected files");
        files->setBackgroundVisible(false);
        files->setBorderVisible(false);
        files->setProperty("fluentPreserveParentSurface", true);
        files->viewport()->setProperty("fluentPreserveParentSurface", true);
        files->setMinimumHeight(260);
        files->setModel(m_model);
        body->addWidget(files);

        auto* actions = new layout::FlexLayout;
        actions->setWrap(layout::FlexLayout::Wrap::Wrap);
        actions->setColumnGap(10);
        actions->setRowGap(8);
        auto* demo = new basicinput::Button("Add sample batch", this);
        demo->setObjectName("fileQueueDemo");
        m_retry = new basicinput::Button("Retry waiting", this);
        m_retry->setObjectName("fileQueueRetry");
        m_remove = new basicinput::Button("Remove rejected", this);
        m_remove->setObjectName("fileQueueRemove");
        m_remove->setFluentStyle(basicinput::Button::Subtle);
        actions->addWidget(demo);
        actions->addWidget(m_retry);
        actions->addWidget(m_remove);
        body->addLayout(actions);

        addFile("brand-guidelines.pdf", qRound64(2.4 * MiB));
        addFile("product-shot.png", qRound64(5.8 * MiB));
        auto* upload = m_model->item(1);
        upload->setData(Files::Uploading, Files::StatusRole);
        upload->setData("3.6 / 5.8 MB · Uploading", Files::MetadataRole);
        upload->setData(0.62, Files::ProgressRole);
        addFile("archive.zip", 28 * MiB);
        m_drop->clearError();
        connect(demo, &QAbstractButton::clicked, this, [this, files] {
            addFile("brief.pdf", 2 * MiB);
            addFile("notes.txt", 128);
            addFile("brief.pdf", 2 * MiB);
            addFile("profile.jpg", MiB);
            addFile("report.zip", 4 * MiB);
            files->scrollToBottom();
        });
        connect(m_drop, &basicinput::FileDropZone::filesDropped, this, [this](const QList<QUrl>& urls) {
            for (const auto& url : urls) {
                const QFileInfo file(url.toLocalFile());
                if (file.isFile())
                    addFile(file.fileName(), file.size());
            }
        });
        connect(m_drop, &basicinput::FileDropZone::browseRequested, this, [this, chooseFiles] {
            chooseFiles(this, "Documents (*.pdf *.png *.jpg *.jpeg *.zip)", [this](const QString& name, qint64 bytes) {
                addFile(name, bytes);
            });
        });
        connect(files, &Files::removeRequested, this, [this](const QModelIndex& index) {
            if (!index.isValid() || index.model() != m_model)
                return;
            if (index.data(Files::StatusRole).toInt() != Files::Rejected)
                --m_accepted;
            else if (index.data(Files::RetryableRole).toBool())
                --m_waiting;
            m_model->removeRow(index.row());
            updateSummary();
        });
        connect(files, &Files::retryRequested, this, [this](const QModelIndex& index) {
            if (index.model() == m_model && index.data(Files::RetryableRole).toBool()) {
                retry(m_model->item(index.row()));
                updateSummary();
            }
        });
        connect(m_retry, &QAbstractButton::clicked, this, [this] {
            for (int i = 0; i < m_model->rowCount() && m_accepted < Capacity; ++i) {
                auto* item = m_model->item(i);
                if (item->data(Files::RetryableRole).toBool())
                    retry(item);
            }
            updateSummary();
        });
        connect(m_remove, &QAbstractButton::clicked, this, [this] {
            for (int i = m_model->rowCount() - 1; i >= 0; --i) {
                if (m_model->item(i)->data(Files::StatusRole).toInt() == Files::Rejected)
                    m_model->removeRow(i);
            }
            m_waiting = 0;
            updateSummary();
        });
    }

private:
    void accept(QStandardItem* item)
    {
        const auto bytes = item->data(SizeRole).toLongLong();
        QString detail = QString::number(bytes / double(MiB), 'f', 1) + " MB";
        // Matching metadata is a hint, not proof of equal file contents.
        // zh_CN: 名称和大小相同只能提示可能重复，仍允许添加。
        for (int i = 0; i < m_model->rowCount(); ++i) {
            const auto* other = m_model->item(i);
            if (other->data(Files::StatusRole).toInt() != Files::Rejected && other->text() == item->text()
                && other->data(SizeRole).toLongLong() == bytes) {
                detail += " · Possible duplicate";
                break;
            }
        }
        item->setData(detail, Files::MetadataRole);
        item->setData(Files::Ready, Files::StatusRole);
        item->setData(false, Files::RetryableRole);
        item->setData(1.0, Files::ProgressRole);
        ++m_accepted;
    }

    void retry(QStandardItem* item)
    {
        if (m_accepted == Capacity)
            return;
        --m_waiting;
        accept(item);
    }

    void addFile(const QString& name, qint64 bytes)
    {
        auto* item = new QStandardItem(name);
        item->setData(bytes, SizeRole);
        const QStringList formats{"pdf", "png", "jpg", "jpeg", "zip"};
        QString reason;
        if (!formats.contains(QFileInfo(name).suffix().toLower()))
            reason = "Unsupported file type";
        else if (bytes > 20 * MiB)
            reason = "File exceeds 20 MB";
        else if (m_accepted == Capacity) {
            reason = "Remove an accepted file, then retry";
            item->setData(true, Files::RetryableRole);
            ++m_waiting;
        }
        if (reason.isEmpty()) {
            accept(item);
        } else {
            item->setData(reason, Files::MetadataRole);
            item->setData(Files::Rejected, Files::StatusRole);
            item->setData(0.0, Files::ProgressRole);
        }
        m_model->appendRow(item);
        updateSummary();
    }

    void updateSummary()
    {
        const int rejected = m_model->rowCount() - m_accepted;
        auto summary =
            QStringLiteral("%1 accepted · %2 slots left · %3 rejected")
                .arg(m_accepted)
                .arg(Capacity - m_accepted)
                .arg(rejected);
        if (m_waiting)
            summary += QStringLiteral(" (%1 waiting)").arg(m_waiting);
        m_summary->setText(summary);
        m_retry->setEnabled(m_waiting && m_accepted < Capacity);
        m_remove->setEnabled(rejected > 0);
        if (!rejected)
            m_drop->clearError();
        else if (m_waiting && m_accepted == Capacity)
            m_drop->setErrorMessage("Remove an accepted file before retrying.");
        else
            m_drop->setErrorMessage("Some files need attention. Check the list below.");
    }

    QStandardItemModel* m_model;
    basicinput::FileDropZone* m_drop;
    textfields::Label* m_summary;
    basicinput::Button* m_retry;
    basicinput::Button* m_remove;
    int m_accepted = 0;
    int m_waiting = 0;
};

} // namespace fluent::gallery
