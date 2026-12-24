#pragma once

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

// Keep the draft below the filter so validation also sees hidden orders.
// zh_CN: 编辑缓冲放在过滤器下层，校验时也能看到被隐藏的订单。
class DataGridBatchSample final : public QWidget {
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
        m_paste = new basicinput::Button("Paste sample", this);
        m_paste->setObjectName("batchPaste");
        tools->addWidget(m_paste);
        body->addLayout(tools);

        // Release the sample's source after the draft proxy has disconnected its observers.
        // zh_CN: 示例数据在草稿代理断开信号后销毁，避免关闭时再次刷新界面。
        m_drafts = new collections::DataGridEditModel(this);
        auto* orders = new QStandardItemModel(m_drafts);
        orders->setHorizontalHeaderLabels({"Item", "Owner", "Stock", "Quantity"});
        const auto addOrder = [orders](const QString& item, const QString& owner, int stock, int quantity) {
            QList<QStandardItem*> row{new QStandardItem(item), new QStandardItem(owner),
                new QStandardItem(QString::number(stock))};
            for (auto* cell : row)
                cell->setEditable(false);
            row.append(new QStandardItem(QString::number(quantity)));
            orders->appendRow(row);
        };
        addOrder("Keyboard", "Me", 32, 8);
        addOrder("Dock", "Maya", 15, 10);
        addOrder("Mouse", "Me", 50, 12);
        addOrder("Stand", "Noah", 8, 6);

        m_drafts->setSourceModel(orders);
        m_filter = new QSortFilterProxyModel(this);
        m_filter->setSourceModel(m_drafts);
        m_filter->setFilterKeyColumn(1);
        m_grid = new collections::DataGrid(this);
        m_grid->setObjectName("batchGrid");
        m_grid->setAccessibleName("Order quantities");
        m_grid->setModel(m_filter);
        m_grid->setClipboardPasteEnabled(true);
        m_grid->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
        m_grid->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_grid->setColumnWidth(1, 88);
        m_grid->setColumnWidth(2, 80);
        m_grid->setColumnWidth(3, 104);
        m_grid->setFixedHeight(210);
        body->addWidget(m_grid);

        m_review = new textfields::Label(this);
        m_review->setObjectName("batchReview");
        m_review->setWordWrap(true);
        body->addWidget(m_review);
        auto* actions = new QHBoxLayout;
        m_error = new basicinput::Button("Find error", this);
        m_error->setObjectName("batchFindError");
        m_discard = new basicinput::Button("Discard", this);
        m_discard->setObjectName("batchDiscard");
        m_apply = new basicinput::Button("Apply", this);
        m_apply->setObjectName("batchApply");
        m_apply->setFluentStyle(basicinput::Button::Accent);
        actions->addWidget(m_error);
        actions->addStretch();
        actions->addWidget(m_discard);
        actions->addWidget(m_apply);
        body->addLayout(actions);
        connect(m_scope, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), this, [this](int i) {
            m_filter->setFilterFixedString(i == 1 ? "Me" : "");
        });
        connect(m_drafts, &collections::DataGridEditModel::pendingChangesChanged, this, &DataGridBatchSample::review);
        connect(m_paste, &QAbstractButton::clicked, this, [this] {
            m_scope->setCurrentIndex(0);
            m_grid->pasteText("14\n21\n24", m_filter->index(0, 3));
        });
        connect(m_error, &QAbstractButton::clicked, this, [this] {
            m_scope->setCurrentIndex(0);
            const auto cell = m_filter->mapFromSource(m_firstError);
            m_grid->setCurrentIndex(cell);
            m_grid->scrollTo(cell);
            m_grid->setFocus();
        });
        connect(m_discard, &QAbstractButton::clicked, m_drafts, &collections::DataGridEditModel::discardChanges);
        connect(m_apply, &QAbstractButton::clicked, this, [this] {
            if (m_drafts->applyChanges())
                status_info::Toast::showOrUpdateToast(this, "gallery.action-feedback", "Order quantities updated",
                    status_info::Toast::Success, 2200, status_info::Toast::Top, QMargins(16, 50, 16, 16));
        });
        review();
    }

private:
    void review()
    {
        QStringList changes;
        m_firstError = QModelIndex();
        for (const auto& cell : m_drafts->pendingIndexes()) {
            const auto item = m_drafts->index(cell.row(), 0).data().toString();
            const int stock = m_drafts->index(cell.row(), 2).data().toInt();
            const auto draft = cell.data().toString();
            const int quantity = draft.toInt();
            QString note = QStringLiteral("%1: %2 → %3").arg(item, m_drafts->originalValue(cell).toString(), draft);
            if (quantity < 1 || quantity > stock) {
                note += QStringLiteral(" (enter 1–%1)").arg(stock);
                if (!m_firstError.isValid())
                    m_firstError = cell;
            }
            changes.append(note);
        }
        m_review->setTextFormat(Qt::PlainText);
        m_review->setText(changes.isEmpty()
                ? QStringLiteral("Double-click a quantity or paste the sample.")
                : changes.join(QStringLiteral("   ·   ")));
        m_review->setTextColorRole(m_firstError.isValid()
                ? textfields::Label::TextColorRole::Critical
                : textfields::Label::TextColorRole::Secondary);
        m_error->setEnabled(m_firstError.isValid());
        m_apply->setEnabled(!changes.isEmpty() && !m_firstError.isValid());
        m_discard->setEnabled(!changes.isEmpty());
        m_paste->setEnabled(changes.isEmpty());
    }

    collections::DataGridEditModel* m_drafts;
    QSortFilterProxyModel* m_filter;
    collections::DataGrid* m_grid;
    basicinput::ComboBox* m_scope;
    basicinput::Button* m_paste;
    basicinput::Button* m_error;
    basicinput::Button* m_apply;
    basicinput::Button* m_discard;
    textfields::Label* m_review;
    QModelIndex m_firstError;
};

} // namespace fluent::gallery
