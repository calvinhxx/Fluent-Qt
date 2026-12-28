#pragma once

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QMap>
#include <QPointer>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

// Keep the draft below the filter so validation also sees hidden orders.
// zh_CN: 编辑缓冲放在过滤器下层，校验时也能看到被隐藏的订单。
class DataGridBatchSample final : public QWidget {
    static bool validQuantity(const QString& text, int stock)
    {
        const int value = text.toInt();
        return value >= 1 && value <= stock;
    }

    class Orders final : public QStandardItemModel {
    public:
        using QStandardItemModel::QStandardItemModel;
        bool setData(const QModelIndex& cell, const QVariant& value, int role = Qt::EditRole) override
        {
            // Recheck each write in case a previous write changed the remaining stock.
            if (role == Qt::EditRole && cell.column() == 3
                && !validQuantity(value.toString(), index(cell.row(), 2).data().toInt()))
                return false;
            return QStandardItemModel::setData(cell, value, role);
        }
    };

    class OrderFilter final : public QSortFilterProxyModel {
    public:
        using QSortFilterProxyModel::QSortFilterProxyModel;
        QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
        {
            if (index.column() == 3 && role == Qt::FontRole && sourceModel()) {
                const auto* drafts = qobject_cast<const collections::DataGridEditModel*>(sourceModel());
                if (drafts && drafts->hasConflict(mapToSource(index))) {
                    QFont font;
                    font.setBold(true);
                    font.setUnderline(true);
                    return font;
                }
            }
            return QSortFilterProxyModel::data(index, role);
        }
    };

    // This four-row demo keeps only uncommitted quantity values. A source refresh
    // clears both stacks so undo cannot silently rebase an old draft.
    // zh_CN: 示例仅记录四行订单的未提交数量，源数据刷新时清空历史，避免把旧草稿套用到新值上。
    using Snapshot = QMap<int, QString>;

public:
    explicit DataGridBatchSample(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMaximumWidth(640);
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(0, 0, 0, 0);
        body->setSpacing(10);
        auto* tools = new QHBoxLayout;
        m_scope = new basicinput::ComboBox(this);
        m_scope->setObjectName("batchScope");
        m_scope->setAccessibleName("Show orders");
        m_scope->addItems({"All orders", "My orders"});
        tools->addWidget(m_scope);
        tools->addStretch();
        m_paste = addButton(tools, "Paste sample", "batchPaste", basicinput::Button::StandardSize);
        body->addLayout(tools);

        // Release the sample's source after the draft proxy has disconnected its observers.
        m_drafts = new collections::DataGridEditModel(this);
        m_orders = new Orders(m_drafts);
        m_orders->setHorizontalHeaderLabels({"Item", "Owner", "Stock", "Qty"});
        const auto addOrder = [this](const QString& item, const QString& owner, int stock, int quantity) {
            QList<QStandardItem*> row{new QStandardItem(item), new QStandardItem(owner),
                new QStandardItem(QString::number(stock))};
            for (auto* cell : row)
                cell->setEditable(false);
            row.append(new QStandardItem(QString::number(quantity)));
            m_orders->appendRow(row);
        };
        addOrder("Keyboard", "Me", 32, 8);
        addOrder("Dock", "Maya", 15, 10);
        addOrder("Mouse", "Me", 50, 12);
        addOrder("Stand", "Noah", 8, 6);

        m_drafts->setSourceModel(m_orders);
        m_filter = new OrderFilter(this);
        m_filter->setSourceModel(m_drafts);
        m_filter->setFilterKeyColumn(1);
        m_grid = new collections::DataGrid(this);
        m_grid->setObjectName("batchGrid");
        m_grid->setAccessibleName("Order quantities");
        m_grid->setModel(m_filter);
        m_grid->setClipboardPasteEnabled(true);
        m_grid->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
        m_grid->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_grid->setColumnWidth(1, 68);
        m_grid->setColumnWidth(2, 60);
        m_grid->setColumnWidth(3, 56);
        m_grid->setFixedHeight(210);
        body->addWidget(m_grid);

        auto* refresh = new QHBoxLayout;
        refresh->setSpacing(6);
        refresh->addWidget(new textfields::Label("Keyboard", this));
        refresh->addStretch();
        m_stock = addButton(refresh, "Stock", "batchStock");
        m_remote = addButton(refresh, "Quantity", "batchRemote");
        body->addLayout(refresh);

        m_review = new textfields::Label(this);
        m_review->setObjectName("batchReview");
        m_review->setWordWrap(true);
        m_review->setTextFormat(Qt::PlainText);
        body->addWidget(m_review);
        auto* issues = new QHBoxLayout;
        issues->setSpacing(6);
        m_error = addButton(issues, "Find error", "batchFindError");
        m_latest = addButton(issues, "Use latest", "batchLatest");
        m_keep = addButton(issues, "Keep mine", "batchKeep");
        issues->addStretch();
        body->addLayout(issues);
        auto* actions = new QHBoxLayout;
        actions->setSpacing(6);
        m_undoButton = addButton(actions, "Undo", "batchUndo");
        m_redoButton = addButton(actions, "Redo", "batchRedo");
        actions->addStretch();
        m_discard = addButton(actions, "Discard", "batchDiscard");
        m_apply = addButton(actions, "Apply", "batchApply");
        m_apply->setFluentStyle(basicinput::Button::Accent);
        body->addLayout(actions);
        connect(m_scope, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), this, [this](int i) {
            m_filter->setFilterFixedString(i == 1 ? "Me" : "");
        });
        connect(m_drafts, &collections::DataGridEditModel::pendingChangesChanged, this, [this] {
            if (!m_batch)
                recordStep();
        });
        connect(m_grid, &collections::DataGrid::pasteStarted, this, [this] { m_batch = true; });
        connect(m_grid, &collections::DataGrid::pasteCompleted, this, [this](int applied, int skipped, int rejected) {
            m_batch = false;
            recordStep(
                QStringLiteral("Paste: %1 accepted, %2 skipped, %3 rejected.").arg(applied).arg(skipped).arg(rejected));
        });
        connect(m_paste, &QAbstractButton::clicked, this, [this] {
            m_scope->setCurrentIndex(0);
            m_grid->pasteText("14\n21\n24", m_filter->index(0, 3));
        });
        connect(m_stock, &QAbstractButton::clicked, this, [this] {
            m_orders->setData(m_orders->index(0, 2), m_orders->index(0, 2).data().toInt() == 9 ? "32" : "9");
        });
        connect(m_remote, &QAbstractButton::clicked, this, [this] {
            m_orders->setData(m_orders->index(0, 3), m_orders->index(0, 3).data().toInt() == 9 ? "8" : "9");
        });
        const auto refreshed = [this] {
            m_historyValid = false;
            if (!m_batch)
                resetHistory();
        };
        connect(m_orders, &QStandardItemModel::dataChanged, this, refreshed);
        connect(m_orders, &QStandardItemModel::modelReset, this, refreshed);
        connect(m_orders, &QStandardItemModel::layoutChanged, this, refreshed);
        connect(m_orders, &QStandardItemModel::rowsRemoved, this, refreshed);
        connect(m_orders, &QStandardItemModel::rowsInserted, this, refreshed);
        connect(m_orders, &QStandardItemModel::rowsMoved, this, refreshed);
        connect(m_undoButton, &QAbstractButton::clicked, this, [this] { restore(m_undo, m_redo); });
        connect(m_redoButton, &QAbstractButton::clicked, this, [this] { restore(m_redo, m_undo); });
        connect(m_error, &QAbstractButton::clicked, this, [this] {
            m_scope->setCurrentIndex(0);
            const auto cell = m_filter->mapFromSource(m_firstError);
            m_grid->setCurrentIndex(cell);
            m_grid->scrollTo(cell);
            m_grid->setFocus();
        });
        connect(m_latest, &QAbstractButton::clicked, this, [this] { resolve(false); });
        connect(m_keep, &QAbstractButton::clicked, this, [this] { resolve(true); });
        connect(m_discard, &QAbstractButton::clicked, this, [this] {
            m_batch = true;
            m_drafts->discardChanges();
            m_batch = false;
            resetHistory();
        });
        connect(m_apply, &QAbstractButton::clicked, this, [this] {
            review();
            if (!m_apply->isEnabled())
                return;
            const QPointer<DataGridBatchSample> guard(this);
            m_batch = true;
            const int count = m_drafts->pendingCount();
            const bool success = m_drafts->applyChanges();
            if (!guard)
                return;
            m_batch = false;
            const int left = m_drafts->pendingCount();
            resetHistory(success
                    ? QString()
                    : QStringLiteral("Apply stopped: %1 written, %2 pending.").arg(count - left).arg(left));
            if (success)
                status_info::Toast::showOrUpdateToast(this, "gallery.action-feedback", "Order quantities updated",
                    status_info::Toast::Success, 2200, status_info::Toast::Top, QMargins(16, 50, 16, 16));
        });
        review();
    }

private:
    basicinput::Button* addButton(QHBoxLayout* row,
        const QString& title,
        const QString& name,
        basicinput::Button::ButtonSize size = basicinput::Button::Small)
    {
        auto* button = new basicinput::Button(title, this);
        button->setFluentSize(size);
        button->setObjectName(name);
        row->addWidget(button);
        return button;
    }

    Snapshot snapshot() const
    {
        Snapshot result;
        for (const auto& cell : m_drafts->pendingIndexes())
            result[cell.row()] = cell.data().toString();
        return result;
    }

    void resetHistory(const QString& notice = {})
    {
        m_undo.clear();
        m_redo.clear();
        m_previous = snapshot();
        review(notice);
    }

    void recordStep(const QString& notice = {})
    {
        // A stale snapshot would rebase edits without an explicit conflict decision.
        if (!m_historyValid) {
            resetHistory(notice);
            return;
        }
        auto next = snapshot();
        if (next != m_previous) {
            if (m_undo.size() == 20)
                m_undo.removeFirst();
            m_undo.append(m_previous);
            m_redo.clear();
            m_previous = next;
        }
        review(notice);
    }

    void restore(QList<Snapshot>& from, QList<Snapshot>& to)
    {
        if (from.isEmpty() || m_batch || !m_historyValid)
            return;
        const QPointer<DataGridBatchSample> guard(this);
        to.append(m_previous);
        m_previous = from.takeLast();
        m_batch = true;
        m_drafts->discardChanges();
        if (!guard)
            return;
        for (auto it = m_previous.cbegin(); m_historyValid && it != m_previous.cend(); ++it) {
            const bool restored = m_drafts->setData(m_drafts->index(it.key(), 3), it.value());
            if (!guard)
                return;
            if (!restored)
                m_historyValid = false;
        }
        m_batch = false;
        if (!m_historyValid) {
            resetHistory(QStringLiteral("Undo/redo stopped. Review the current quantities."));
            return;
        }
        review();
    }

    void resolve(bool keep)
    {
        const auto cell = m_firstError;
        if (!m_drafts->hasConflict(cell))
            return;
        const auto value = cell.data();
        m_batch = true;
        m_drafts->setData(cell, m_drafts->mapToSource(cell).data());
        if (keep)
            m_drafts->setData(cell, value);
        m_batch = false;
        resetHistory();
    }

    void review(const QString& notice = {})
    {
        QStringList changes;
        if (!notice.isEmpty())
            changes.append(notice);
        m_firstError = QModelIndex();
        bool hasConflict = false;
        for (const auto& cell : m_drafts->pendingIndexes()) {
            const auto item = m_drafts->index(cell.row(), 0).data().toString();
            const int stock = m_drafts->index(cell.row(), 2).data().toInt();
            const auto draft = cell.data().toString();
            QString note = QStringLiteral("%1: %2 → %3").arg(item, m_drafts->originalValue(cell).toString(), draft);
            const bool conflict = m_drafts->hasConflict(cell);
            const bool invalid = !validQuantity(draft, stock);
            if (conflict)
                note += QStringLiteral(" (latest %1)").arg(m_drafts->mapToSource(cell).data().toString());
            if (invalid)
                note += QStringLiteral(" (enter 1–%1)").arg(stock);
            if ((conflict && !hasConflict) || (invalid && !m_firstError.isValid()))
                m_firstError = cell;
            hasConflict |= conflict;
            changes.append(note);
        }
        m_review->setText(changes.isEmpty()
                ? QStringLiteral("Double-click a quantity or paste the sample.")
                : changes.join(QStringLiteral("   ·   ")));
        m_historyValid = !hasConflict;
        const bool dirty = m_drafts->pendingCount() != 0;
        m_review->setTextColorRole(m_firstError.isValid()
                ? textfields::Label::TextColorRole::Critical
                : textfields::Label::TextColorRole::Secondary);
        m_error->setEnabled(m_firstError.isValid());
        m_latest->setVisible(hasConflict);
        m_keep->setVisible(hasConflict);
        m_apply->setEnabled(dirty && !m_firstError.isValid());
        m_discard->setEnabled(dirty);
        m_paste->setEnabled(!dirty);
        m_undoButton->setEnabled(!m_undo.isEmpty() && m_historyValid);
        m_redoButton->setEnabled(!m_redo.isEmpty() && m_historyValid);
        m_stock->setText(m_orders->index(0, 2).data().toInt() == 9 ? "Stock → 32" : "Stock → 9");
        m_remote->setText(m_orders->index(0, 3).data().toInt() == 9 ? "Quantity → 8" : "Quantity → 9");
    }

    collections::DataGridEditModel* m_drafts;
    Orders* m_orders;
    OrderFilter* m_filter;
    collections::DataGrid* m_grid;
    basicinput::ComboBox* m_scope;
    basicinput::Button *m_paste, *m_error, *m_apply, *m_discard;
    basicinput::Button *m_stock, *m_remote, *m_latest, *m_keep, *m_undoButton, *m_redoButton;
    textfields::Label* m_review;
    QModelIndex m_firstError;
    bool m_batch = false;
    bool m_historyValid = true;
    Snapshot m_previous;
    QList<Snapshot> m_undo, m_redo;
};

} // namespace fluent::gallery
