#pragma once

#include <FluentQt/FluentQt.h>
#include <QAbstractTableModel>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace fluent::gallery {

class AdvancedDataGridModel final : public QAbstractTableModel {
public:
    explicit AdvancedDataGridModel(QObject* parent = nullptr) : QAbstractTableModel(parent) {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() || m_empty ? 0 : 1000;
    }

    int columnCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : 4; }

    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        if (!index.isValid())
            return Qt::NoItemFlags;
        Qt::ItemFlags f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
        if (index.column() == 1 || index.column() == 2)
            f |= Qt::ItemIsEditable;
        return f;
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
    {
        if (!index.isValid() || m_empty || index.row() < 0 || index.row() >= 1000)
            return {};
        if (role == Qt::TextAlignmentRole && (index.column() == 0 || index.column() == 3))
            return int(Qt::AlignRight | Qt::AlignVCenter);
        if (role != Qt::DisplayRole && role != Qt::EditRole)
            return {};
        static const char* kCategories[] = {"Alpha", "Beta", "Gamma"};
        static constexpr int kValues[] = {25, 80, 50, 100, 10};
        const QPair<int, int> key(index.row(), index.column());
        if (m_overrides.contains(key))
            return m_overrides.value(key);
        if (index.column() == 0)
            return QString::number(index.row() + 1);
        if (index.column() == 1)
            return QStringLiteral("Item %1").arg(index.row() + 1);
        if (index.column() == 2)
            return QString::fromLatin1(kCategories[index.row() % 3]);
        return kValues[index.row() % 5];
    }

    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::EditRole) override
    {
        if (!index.isValid() || role != Qt::EditRole || (index.column() != 1 && index.column() != 2))
            return false;
        m_overrides.insert(qMakePair(index.row(), index.column()), value.toString());
        emit dataChanged(index, index, {Qt::DisplayRole, Qt::EditRole});
        return true;
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override
    {
        if (role != Qt::DisplayRole)
            return {};
        if (orientation == Qt::Horizontal) {
            static const char* kHeaders[] = {"ID", "Name", "Category", "Value"};
            return section >= 0 && section < 4 ? QString::fromLatin1(kHeaders[section]) : QVariant();
        }
        return QString::number(section + 1);
    }

    void setEmpty(bool empty)
    {
        if (m_empty == empty)
            return;
        beginResetModel();
        m_empty = empty;
        endResetModel();
    }

private:
    bool m_empty = false;
    QHash<QPair<int, int>, QVariant> m_overrides;
};

inline QWidget* createDataGridOptions(QWidget* parent = nullptr)
{
    auto* panel = new QWidget(parent);
    panel->setMaximumWidth(860);
    auto* row = new QHBoxLayout(panel);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(16);
    auto* model = new AdvancedDataGridModel(panel);
    auto* grid = new collections::DataGrid(panel);
    grid->setAccessibleName(QStringLiteral("Advanced table view"));
    grid->setMinimumWidth(460);
    grid->setFixedHeight(324);
    grid->setModel(model);
    grid->setPlaceholderText(QStringLiteral("No items to display"));
    grid->setAlternatingRowColors(true);
    grid->setGridLinesVisibility(collections::DataGrid::GridLinesVisibility::Vertical);
    grid->verticalHeader()->setDefaultSectionSize(30);
    grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    grid->horizontalHeader()->setStretchLastSection(true);
    grid->setColumnWidth(0, 64);
    grid->setColumnWidth(1, 160);
    grid->setColumnWidth(2, 130);
    row->addWidget(grid, 1);

    auto* controls = new QWidget(panel);
    controls->setFixedWidth(196);
    auto* column = new QVBoxLayout(controls);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(10);

    auto* densityLabel = new textfields::Label(QStringLiteral("Density"), controls);
    densityLabel->setFluentTypography(Typography::FontRole::Caption);
    column->addWidget(densityLabel);
    auto* density = new basicinput::ComboBox(controls);
    density->setAccessibleName(QStringLiteral("Density"));
    density->addItems({QStringLiteral("Compact"), QStringLiteral("Standard"), QStringLiteral("Comfortable")});
    density->setCurrentIndex(0);
    QObject::connect(density, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), grid, [grid](int index) {
        static constexpr int kHeights[] = {30, 36, 44};
        if (index >= 0 && index < 3)
            grid->verticalHeader()->setDefaultSectionSize(kHeights[index]);
    });
    column->addWidget(density);

    auto* linesLabel = new textfields::Label(QStringLiteral("Grid lines"), controls);
    linesLabel->setFluentTypography(Typography::FontRole::Caption);
    column->addWidget(linesLabel);
    auto* lines = new basicinput::ComboBox(controls);
    lines->setAccessibleName(QStringLiteral("Grid lines"));
    lines->addItems(
        {QStringLiteral("None"), QStringLiteral("Horizontal"), QStringLiteral("Vertical"), QStringLiteral("Both")});
    lines->setCurrentIndex(2);
    QObject::connect(lines, qOverload<int>(&basicinput::ComboBox::currentIndexChanged), grid, [grid](int index) {
        static constexpr collections::DataGrid::GridLinesVisibility kModes[] = {
            collections::DataGrid::GridLinesVisibility::None,
            collections::DataGrid::GridLinesVisibility::Horizontal,
            collections::DataGrid::GridLinesVisibility::Vertical,
            collections::DataGrid::GridLinesVisibility::Both,
        };
        if (index >= 0 && index < 4)
            grid->setGridLinesVisibility(kModes[index]);
    });
    column->addWidget(lines);

    auto* banding = new basicinput::ToggleSwitch(controls);
    banding->setAccessibleName(QStringLiteral("Alternating rows"));
    banding->setIsOn(true);
    banding->setOnContent(QStringLiteral("Alternating rows"));
    banding->setOffContent(QStringLiteral("Alternating rows"));
    QObject::connect(banding, &basicinput::ToggleSwitch::toggled, grid,
        &collections::DataGrid::setAlternatingRowColors);
    column->addWidget(banding);

    auto* editable = new basicinput::ToggleSwitch(controls);
    editable->setAccessibleName(QStringLiteral("Editable"));
    editable->setIsOn(true);
    editable->setOnContent(QStringLiteral("Editable"));
    editable->setOffContent(QStringLiteral("Read-only"));
    QObject::connect(editable, &basicinput::ToggleSwitch::toggled, grid, [grid](bool enabled) {
        grid->setEditTriggers(enabled
                ? QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                : QAbstractItemView::NoEditTriggers);
    });
    column->addWidget(editable);

    auto* itemsToggle = new basicinput::ToggleSwitch(controls);
    itemsToggle->setAccessibleName(QStringLiteral("1,000 items"));
    itemsToggle->setIsOn(true);
    itemsToggle->setOnContent(QStringLiteral("1,000 items"));
    itemsToggle->setOffContent(QStringLiteral("Empty"));
    QObject::connect(itemsToggle, &basicinput::ToggleSwitch::toggled, model, [model](bool populated) {
        model->setEmpty(!populated);
    });
    column->addWidget(itemsToggle);
    column->addStretch(1);

    row->addWidget(controls, 0, Qt::AlignTop);
    return panel;
}

} // namespace fluent::gallery
