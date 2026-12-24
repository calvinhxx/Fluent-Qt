#include <gtest/gtest.h>

#include "components/collections/DataGrid.h"
#include "components/collections/DataGridEditModel.h"
#include <QPointer>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>

namespace {

using fluent::collections::DataGrid;
using fluent::collections::DataGridEditModel;

class BufferedGridSource final : public QStandardItemModel {
public:
    BufferedGridSource() : QStandardItemModel(3, 1)
    {
        for (int row = 0; row < rowCount(); ++row)
            QStandardItemModel::setData(index(row, 0), row + 1);
    }

    bool setData(const QModelIndex& index, const QVariant& value, int role) override
    {
        ++writes;
        return index.row() != rejectedRow && QStandardItemModel::setData(index, value, role);
    }
    bool submit() override
    {
        ++submits;
        return true;
    }
    void revert() override { ++reverts; }
    int rejectedRow = -1;
    int writes = 0;
    int submits = 0;
    int reverts = 0;
};

TEST(DataGridEditModelTest, PasteAndNavigationDoNotWriteUntilExplicitApply)
{
    BufferedGridSource source;
    DataGridEditModel buffer;
    buffer.setSourceModel(&source);
    DataGrid grid;
    grid.setModel(&buffer);
    ASSERT_EQ(grid.pasteText("11\n22\n33", buffer.index(0, 0)), 3);
    EXPECT_EQ(buffer.pendingCount(), 3);
    EXPECT_EQ(buffer.pendingIndexes().size(), 3);
    const auto cell = buffer.index(1, 0);
    EXPECT_EQ(cell.data().toInt(), 22);
    EXPECT_EQ(cell.data(Qt::EditRole).toInt(), 22);
    EXPECT_EQ(buffer.itemData(cell).value(Qt::DisplayRole).toInt(), 22);
    EXPECT_EQ(buffer.originalValue(cell).toInt(), 2);
    grid.setCurrentIndex(cell);
    grid.setCurrentIndex(buffer.index(2, 0));
    EXPECT_TRUE(buffer.submit());
    buffer.revert();
    EXPECT_EQ(source.submits, 0);
    EXPECT_EQ(source.reverts, 0);
    EXPECT_EQ(buffer.pendingCount(), 3);
    buffer.discardChanges();
    EXPECT_EQ(source.writes, 0);
    EXPECT_EQ(buffer.pendingCount(), 0);
    EXPECT_EQ(cell.data().toInt(), 2);
    ASSERT_EQ(grid.pasteText("11\n22\n33", buffer.index(0, 0)), 3);
    ASSERT_TRUE(buffer.applyChanges());
    EXPECT_EQ(source.writes, 3);
    EXPECT_EQ(buffer.pendingCount(), 0);
    EXPECT_EQ(source.index(1, 0).data().toInt(), 22);
    EXPECT_TRUE(buffer.applyChanges());
    EXPECT_EQ(source.writes, 3);
}

TEST(DataGridEditModelTest, RepeatedEditsPreserveOriginalAndNoOpsStaySilent)
{
    QStandardItemModel source(1, 2);
    source.setData(source.index(0, 0), "A");
    source.setData(source.index(0, 0), "id", Qt::UserRole);
    auto* item = new QStandardItem("read only");
    item->setEditable(false);
    source.setItem(0, 1, item);
    DataGridEditModel buffer;
    buffer.setSourceModel(&source);
    const auto cell = buffer.index(0, 0);
    QSignalSpy changes(&buffer, &DataGridEditModel::pendingChangesChanged);
    QSignalSpy count(&buffer, &DataGridEditModel::pendingCountChanged);
    EXPECT_FALSE(buffer.setData(source.index(0, 0), "bad"));
    EXPECT_FALSE(buffer.setData(buffer.index(0, 1), "bad"));
    EXPECT_FALSE(buffer.setData(cell, "bad", Qt::UserRole));
    EXPECT_FALSE(buffer.setItemData(cell, {{Qt::EditRole, "bad"}, {Qt::UserRole, "bad"}}));
    EXPECT_TRUE(buffer.setData(cell, "A"));
    EXPECT_EQ(changes.count(), 0);
    EXPECT_TRUE(buffer.setData(cell, "B"));
    EXPECT_TRUE(buffer.setData(cell, "B"));
    EXPECT_TRUE(buffer.setItemData(cell, {{Qt::EditRole, "C"}}));
    EXPECT_EQ(changes.count(), 2);
    EXPECT_EQ(count.count(), 1);
    EXPECT_TRUE(buffer.isModified(cell));
    EXPECT_EQ(buffer.originalValue(cell).toString(), "A");
    EXPECT_EQ(cell.data(Qt::UserRole).toString(), "id");
    EXPECT_TRUE(buffer.setData(cell, "A"));
    buffer.discardChanges();
    EXPECT_EQ(changes.count(), 3);
    EXPECT_EQ(count.count(), 2);
    EXPECT_FALSE(buffer.isModified(cell));
    EXPECT_EQ(source.index(0, 0).data().toString(), "A");
}

TEST(DataGridEditModelTest, ClearingAllRolesCannotBypassDrafts)
{
    QStandardItemModel source(1, 1);
    const auto original = source.index(0, 0);
    source.setData(original, "before");
    source.setData(original, "record-id", Qt::UserRole);
    DataGridEditModel buffer;
    buffer.setSourceModel(&source);
    const auto cell = buffer.index(0, 0);
    QSignalSpy writes(&source, &QAbstractItemModel::dataChanged);
    EXPECT_FALSE(buffer.clearItemData(cell));
    ASSERT_TRUE(buffer.setData(cell, "after"));
    EXPECT_FALSE(buffer.clearItemData(cell));
    EXPECT_EQ(writes.count(), 0);
    EXPECT_EQ(original.data().toString(), "before");
    EXPECT_EQ(cell.data(Qt::UserRole).toString(), "record-id");
    EXPECT_EQ(cell.data().toString(), "after");
    EXPECT_FALSE(buffer.hasConflict(cell));
    ASSERT_TRUE(buffer.applyChanges());
    EXPECT_EQ(original.data().toString(), "after");
}

TEST(DataGridEditModelTest, SourceSortAndVisibleFiltersKeepDraftsWithTheirRecords)
{
    BufferedGridSource source;
    DataGridEditModel buffer;
    buffer.setSourceModel(&source);
    QSortFilterProxyModel filter;
    filter.setSourceModel(&buffer);
    ASSERT_TRUE(filter.setData(filter.index(0, 0), 10));
    ASSERT_TRUE(filter.setData(filter.index(2, 0), 30));
    filter.setFilterFixedString("2");
    EXPECT_EQ(filter.rowCount(), 1);
    EXPECT_EQ(buffer.pendingCount(), 2);
    source.sort(0, Qt::DescendingOrder);
    EXPECT_EQ(buffer.index(0, 0).data().toInt(), 30);
    EXPECT_EQ(buffer.index(2, 0).data().toInt(), 10);
    ASSERT_TRUE(source.removeRow(0));
    ASSERT_EQ(buffer.pendingCount(), 1);
    ASSERT_EQ(buffer.pendingIndexes().size(), 1);
    EXPECT_EQ(buffer.pendingIndexes().first(), buffer.index(1, 0));
    ASSERT_TRUE(buffer.applyChanges());
    EXPECT_EQ(source.index(1, 0).data().toInt(), 10);
    EXPECT_EQ(source.writes, 1);
}

TEST(DataGridEditModelTest, BulkEditsSurviveSortingAndRemovalOfMultipleDrafts)
{
    QStandardItemModel source(12, 1);
    DataGridEditModel buffer;
    buffer.setSourceModel(&source);
    for (int row = 0; row < source.rowCount(); ++row) {
        source.setData(source.index(row, 0), row);
        ASSERT_TRUE(buffer.setData(buffer.index(row, 0), row + 100));
    }
    source.sort(0, Qt::DescendingOrder);
    const auto check = [&] {
        ASSERT_EQ(buffer.pendingCount(), source.rowCount());
        for (int row = 0; row < source.rowCount(); ++row) {
            const auto cell = buffer.index(row, 0);
            const int original = source.index(row, 0).data().toInt();
            EXPECT_TRUE(buffer.isModified(cell));
            EXPECT_FALSE(buffer.hasConflict(cell));
            EXPECT_EQ(buffer.originalValue(cell).toInt(), original);
            EXPECT_EQ(cell.data().toInt(), original + 100);
            EXPECT_EQ(buffer.itemData(cell).value(Qt::EditRole).toInt(), original + 100);
        }
    };
    check();
    ASSERT_TRUE(source.removeRows(2, 9));
    check();
    ASSERT_TRUE(buffer.applyChanges());
    EXPECT_EQ(buffer.pendingCount(), 0);
    EXPECT_EQ(source.index(0, 0).data().toInt(), 111);
    EXPECT_EQ(source.index(2, 0).data().toInt(), 100);
}

TEST(DataGridEditModelTest, ConflictsBlockAllWritesAndRejectionsRetainRemainingChanges)
{
    BufferedGridSource source;
    DataGridEditModel buffer;
    buffer.setSourceModel(&source);
    for (int row = 0; row < 3; ++row)
        ASSERT_TRUE(buffer.setData(buffer.index(row, 0), row + 10));
    source.QStandardItemModel::setData(source.index(2, 0), 42);
    EXPECT_TRUE(buffer.hasConflict(buffer.index(2, 0)));
    EXPECT_FALSE(buffer.applyChanges());
    EXPECT_EQ(source.writes, 0);
    EXPECT_EQ(buffer.pendingCount(), 3);
    source.QStandardItemModel::setData(source.index(2, 0), 3);
    source.rejectedRow = 1;
    EXPECT_FALSE(buffer.applyChanges());
    EXPECT_EQ(source.index(0, 0).data().toInt(), 10);
    EXPECT_EQ(source.index(1, 0).data().toInt(), 2);
    EXPECT_EQ(source.index(2, 0).data().toInt(), 3);
    EXPECT_EQ(buffer.pendingCount(), 2);
    source.rejectedRow = -1;
    EXPECT_TRUE(buffer.applyChanges());
    EXPECT_EQ(source.writes, 4);
    EXPECT_EQ(buffer.pendingCount(), 0);
}

TEST(DataGridEditModelTest, ReplacingResettingAndDestroyingBorrowedSourcesInvalidateDrafts)
{
    DataGridEditModel buffer;
    auto* first = new BufferedGridSource;
    QPointer<BufferedGridSource> firstGuard(first);
    auto* second = new BufferedGridSource;
    buffer.setSourceModel(first);
    ASSERT_TRUE(buffer.setData(buffer.index(0, 0), 7));
    buffer.setSourceModel(first);
    EXPECT_EQ(buffer.pendingCount(), 1);
    buffer.setSourceModel(second);
    EXPECT_EQ(buffer.pendingCount(), 0);
    ASSERT_TRUE(firstGuard);
    ASSERT_TRUE(buffer.setData(buffer.index(0, 0), 7));
    delete first;
    EXPECT_EQ(buffer.pendingCount(), 1);
    second->clear();
    EXPECT_EQ(buffer.pendingCount(), 0);
    second->appendRow(new QStandardItem("A"));
    ASSERT_TRUE(buffer.setData(buffer.index(0, 0), "B"));
    delete second;
    EXPECT_EQ(buffer.sourceModel(), nullptr);
    EXPECT_EQ(buffer.pendingCount(), 0);
    EXPECT_TRUE(buffer.pendingIndexes().isEmpty());
}

TEST(DataGridEditModelTest, SourceCallbacksCannotSubmitTwiceOrContinueWritingAfterReset)
{
    BufferedGridSource source;
    DataGridEditModel buffer;
    buffer.setSourceModel(&source);
    ASSERT_TRUE(buffer.setData(buffer.index(0, 0), 10));
    ASSERT_TRUE(buffer.setData(buffer.index(1, 0), 11));
    QObject::connect(&source, &QAbstractItemModel::dataChanged, &buffer, [&] {
        EXPECT_FALSE(buffer.applyChanges());
        EXPECT_FALSE(buffer.setData(buffer.index(2, 0), 12));
        source.clear();
    });
    EXPECT_FALSE(buffer.applyChanges());
    EXPECT_EQ(buffer.pendingCount(), 0);
    EXPECT_EQ(source.writes, 1);
}

} // namespace
