#pragma once

#include <FluentQt/FluentQt.h>
#include <QAbstractTableModel>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QSortFilterProxyModel>
#include <QVBoxLayout>
#include <QVector>
#include <cmath>
#include <limits>

namespace fluent::gallery {

class OrderLinesModel final : public QAbstractTableModel {
public:
    static constexpr int SortRole = Qt::UserRole + 1;

    struct OrderLine {
        QString item;
        qint64 priceCents = 0;
        int quantity = 0;

        qint64 amountCents() const { return priceCents * quantity; }
    };

    explicit OrderLinesModel(QObject* parent = nullptr) : QAbstractTableModel(parent) { resetDefaults(); }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : m_rows.size();
    }

    int columnCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : 4; }

    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        if (!index.isValid())
            return Qt::NoItemFlags;
        Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
        if (index.column() < 3)
            f |= Qt::ItemIsEditable;
        return f;
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
            return {};
        const OrderLine& line = m_rows.at(index.row());
        if (role == Qt::TextAlignmentRole && index.column() >= 1)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (role == Qt::FontRole && index.column() >= 1)
            return QFontDatabase::systemFont(QFontDatabase::FixedFont);
        if (role == SortRole || role == Qt::EditRole) {
            switch (index.column()) {
            case 0:
                return line.item;
            case 1:
                if (role == Qt::EditRole)
                    return line.priceCents / 100.0;
                return line.priceCents;
            case 2:
                return line.quantity;
            case 3:
                return role == SortRole ? QVariant(line.amountCents()) : QVariant();
            default:
                return {};
            }
        }
        if (role == Qt::DisplayRole) {
            switch (index.column()) {
            case 0:
                return line.item;
            case 1:
                return dollars(line.priceCents);
            case 2:
                return line.quantity;
            case 3:
                return dollars(line.amountCents());
            default:
                return {};
            }
        }
        return {};
    }

    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override
    {
        if (!index.isValid() || role != Qt::EditRole || index.row() < 0 || index.row() >= m_rows.size())
            return false;
        OrderLine& line = m_rows[index.row()];
        if (index.column() == 0) {
            const QString text = value.toString().trimmed();
            if (text.isEmpty() || text == line.item)
                return false;
            line.item = text;
            emit dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole, SortRole});
            return true;
        }
        bool ok = false;
        const double number = value.toDouble(&ok);
        if (!ok || !std::isfinite(number) || number < 0)
            return false;
        qint64 cents = line.priceCents;
        int quantity = line.quantity;
        if (index.column() == 1) {
            QString price = QString::number(number, 'f', 2);
            if (price.toDouble() != number)
                return false;
            cents = price.remove(QLatin1Char('.')).toLongLong(&ok);
            if (!ok || cents == line.priceCents)
                return false;
        } else if (index.column() == 2) {
            if (number > std::numeric_limits<int>::max() || std::trunc(number) != number || number == quantity)
                return false;
            quantity = static_cast<int>(number);
        } else {
            return false;
        }
        const qint64 otherLines = m_totalCents - line.amountCents();
        if (quantity && cents > (std::numeric_limits<qint64>::max() - otherLines) / quantity)
            return false;
        line.priceCents = cents;
        line.quantity = quantity;
        m_totalCents = otherLines + line.amountCents();
        emit dataChanged(index, this->index(index.row(), 3), {Qt::DisplayRole, Qt::EditRole, SortRole});
        return true;
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override
    {
        if (orientation == Qt::Horizontal && role == Qt::TextAlignmentRole && section >= 1)
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (role != Qt::DisplayRole)
            return {};
        if (orientation == Qt::Horizontal) {
            static const char* kHeaders[] = {"Item", "Unit Price", "Quantity", "Amount"};
            return section >= 0 && section < 4 ? QString::fromLatin1(kHeaders[section]) : QVariant();
        }
        return QString::number(section + 1);
    }

    void ensureRowCount(int requiredRows)
    {
        if (requiredRows <= m_rows.size())
            return;
        const int first = m_rows.size();
        const int last = requiredRows - 1;
        beginInsertRows(QModelIndex(), first, last);
        for (int row = first; row <= last; ++row)
            m_rows.append({QStringLiteral("Item %1").arg(row + 1), 0, 0});
        endInsertRows();
    }

    void resetDefaults()
    {
        beginResetModel();
        m_rows = {
            {QStringLiteral("USB-C Dock"), 14900, 1},
            {QStringLiteral("Mechanical Keyboard"), 12900, 2},
            {QStringLiteral("Monitor Stand"), 8900, 2},
            {QStringLiteral("Braided Cable Kit"), 1950, 4},
            {QStringLiteral("Webcam Privacy Shield"), 950, 5},
        };
        m_totalCents = 0;
        for (const OrderLine& line : m_rows)
            m_totalCents += line.amountCents();
        endResetModel();
    }

    QString formattedTotal() const { return dollars(m_totalCents); }

private:
    static QString dollars(qint64 cents)
    {
        return QStringLiteral("$%1.%2").arg(cents / 100).arg(cents % 100, 2, 10, QLatin1Char('0'));
    }

    QVector<OrderLine> m_rows;
    qint64 m_totalCents = 0;
};

inline QWidget* createOrderTotalsSample(QWidget* parent = nullptr)
{
    auto* panel = new QWidget(parent);
    panel->setObjectName(QStringLiteral("orderTotalsSample"));
    panel->setMaximumWidth(760);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto* model = new OrderLinesModel(panel);
    auto* proxy = new QSortFilterProxyModel(panel);
    proxy->setSortRole(OrderLinesModel::SortRole);
    proxy->setDynamicSortFilter(true);
    proxy->setSourceModel(model);

    auto* grid = new collections::DataGrid(panel);
    grid->setObjectName(QStringLiteral("orderTotalsGrid"));
    grid->setAccessibleName(QStringLiteral("Order line items"));
    grid->setFixedHeight(264);
    grid->setModel(proxy);
    grid->setSortingEnabled(true);
    grid->sortByColumn(3, Qt::DescendingOrder);
    grid->setClipboardPasteEnabled(true);
    grid->setAlternatingRowColors(true);
    grid->setGridLinesVisibility(collections::DataGrid::GridLinesVisibility::Horizontal);
    grid->setSelectionBehavior(QAbstractItemView::SelectItems);
    grid->setSelectionMode(collections::SelectionMode::Extended);
    grid->setEditTriggers(
        QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    grid->horizontalHeader()->setStretchLastSection(true);
    grid->setColumnWidth(0, 240);
    grid->setColumnWidth(1, 130);
    grid->setColumnWidth(2, 110);
    layout->addWidget(grid);

    auto* footer = new QHBoxLayout;
    footer->setSpacing(8);
    auto* summary = new textfields::Label(panel);
    summary->setObjectName(QStringLiteral("orderTotalsSummary"));
    summary->setFluentTypography(Typography::FontRole::Caption);
    summary->setTextColorRole(textfields::Label::TextColorRole::Secondary);
    summary->setWordWrap(true);
    footer->addWidget(summary, 1);

    auto* pasteSample = new basicinput::Button(QStringLiteral("Paste 3 quantities"), panel);
    pasteSample->setObjectName(QStringLiteral("orderPasteSampleButton"));
    auto* reset = new basicinput::Button(QStringLiteral("Reset"), panel);
    reset->setObjectName(QStringLiteral("orderResetButton"));
    footer->addWidget(pasteSample);
    footer->addWidget(reset);
    layout->addLayout(footer);

    const auto updateSummary = [model, summary] {
        summary->setText(
            QStringLiteral("%1 line items · Total: %2").arg(model->rowCount()).arg(model->formattedTotal()));
    };
    QObject::connect(grid, &collections::DataGrid::pasteRowsAppendRequested, model, [model](int requiredRows, int) {
        model->ensureRowCount(requiredRows);
    });
    QObject::connect(model, &QAbstractItemModel::dataChanged, panel,
        [updateSummary](const QModelIndex&, const QModelIndex& last) {
            if (last.column() == 3)
                updateSummary();
        });
    QObject::connect(model, &QAbstractItemModel::rowsInserted, panel, [updateSummary] { updateSummary(); });
    QObject::connect(model, &QAbstractItemModel::modelReset, panel, [updateSummary] { updateSummary(); });
    QObject::connect(pasteSample, &QAbstractButton::clicked, grid, [grid] {
        const QModelIndex topQuantity = grid->model()->index(0, 2);
        grid->setCurrentIndex(topQuantity);
        grid->pasteText(QStringLiteral("4\n6\n2"), topQuantity);
    });
    QObject::connect(reset, &QAbstractButton::clicked, model, [model] { model->resetDefaults(); });
    updateSummary();
    return panel;
}

} // namespace fluent::gallery
