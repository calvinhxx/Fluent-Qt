#include "QtTestEnvironment.h"
#include <gtest/gtest.h>
#include <QAccessible>
#include <QApplication>
#include <QHeaderView>
#include <QLayout>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <QtTest/QTest>
#include "components/layout/DataGridToolBar.h"
#include "components/collections/DataGrid.h"
#include "components/basicinput/MultiSelectComboBox.h"
#include "components/basicinput/DropDownButton.h"
#include "components/textfields/LineEdit.h"
#include "design/Spacing.h"

using fluent::layout::DataGridToolBar;
using fluent::collections::DataGrid;

TEST(DataGridToolBarTest, Contract_ClearNotificationsCanDestroyTheToolbar)
{
    for (bool withSearch : {false, true}) {
        SCOPED_TRACE(withSearch);
        QPointer<DataGridToolBar> bar = new DataGridToolBar;
        bar->addFilter("status", "Status", {"Active"});
        bar->setFilterValues("status", {"Active"});
        if (withSearch)
            bar->setSearchText("query");
        const auto destroy = [bar] {
            EXPECT_TRUE(bar->searchText().isEmpty());
            EXPECT_TRUE(bar->filters().isEmpty());
            EXPECT_FALSE(bar->clearButton()->isEnabled());
            delete bar.data();
        };
        if (withSearch)
            QObject::connect(bar, &DataGridToolBar::searchTextChanged, bar, destroy);
        else
            QObject::connect(bar, &DataGridToolBar::filtersChanged, bar, destroy);
        bar->clearFilters();
        EXPECT_TRUE(bar.isNull());
    }
}

TEST(DataGridToolBarTest, Contract_ClearCallbacksCanReplaceFacetsAndReapplyValues)
{
    DataGridToolBar bar;
    auto* first = bar.addFilter("first", "First", {"A"});
    bar.addFilter("other", "Other", {"B"});
    bar.setFilterValues("first", {"A"});
    bar.setFilterValues("other", {"B"});
    bar.setSearchText("query");
    QSignalSpy changes(&bar, &DataGridToolBar::filtersChanged);
    QObject::connect(first, &fluent::basicinput::MultiSelectComboBox::selectionChanged, &bar, [&] {
        bar.clearFilters();
        bar.removeFilter("other");
        bar.addFilter("replacement", "Replacement", {"C"});
    });
    QObject::connect(&bar, &DataGridToolBar::searchTextChanged, &bar, [&] {
        bar.setFilterValues("replacement", {"C"});
    });
    bar.clearFilters();
    EXPECT_EQ(bar.filters(), QVariantMap({{"replacement", QStringList{"C"}}}));
    EXPECT_EQ(changes.count(), 1);
}

TEST(DataGridToolBarTest, Contract_RepeatedDisjointFiltersRestoreCurrentItemWithoutChangingMembership)
{
    DataGridToolBar bar;
    auto* control = bar.addFilter("status", "Status", {"A", "B", "C", "D", "E"});
    ASSERT_TRUE(control);
    bar.setFilterValues("status", {"E", "C", "A"});
    EXPECT_EQ(control->selectedRows(), (QList<int>{0, 2, 4}));
    control->selectionModel()->setCurrentIndex(control->model()->index(2, 0), QItemSelectionModel::NoUpdate);
    QSignalSpy changes(&bar, &DataGridToolBar::filtersChanged);
    bar.setFilterValues("status", {"C", "A", "E", "E"});
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(control->selectionModel()->currentIndex().row(), 0);
    EXPECT_EQ(control->selectedRows(), (QList<int>{0, 2, 4}));
}

TEST(DataGridToolBarTest, Contract_SearchFacetsClearAndNoop)
{
    DataGridToolBar bar;
    QSignalSpy search(&bar, &DataGridToolBar::searchTextChanged);
    QSignalSpy filters(&bar, &DataGridToolBar::filtersChanged);
    auto* status = bar.addFilter("status", "Status", {"Active", "Review", "Active"});
    ASSERT_NE(status, nullptr);
    EXPECT_EQ(status->model()->rowCount(), 2);
    EXPECT_EQ(bar.addFilter("status", "Duplicate", {}), nullptr);
    bar.setSearchText("canvas");
    bar.setSearchText("canvas");
    EXPECT_EQ(search.count(), 1);
    bar.setFilterValues("status", {"Review", "Review", "Unknown"});
    EXPECT_EQ(bar.filters().value("status").toStringList(), QStringList{"Review"});
    const int changes = filters.count();
    bar.setFilterValues("status", {"Review"});
    EXPECT_EQ(filters.count(), changes);
    bar.clearFilters();
    EXPECT_TRUE(bar.searchText().isEmpty());
    EXPECT_TRUE(bar.filters().isEmpty());
    EXPECT_EQ(filters.count(), changes + 1);
    bar.clearFilters();
    EXPECT_EQ(filters.count(), changes + 1);
    bar.removeFilter("status");
    EXPECT_NE(bar.addFilter("status", "Status", {"Active"}), nullptr);
}

TEST(DataGridToolBarTest, Contract_GridIsBorrowedAndModelIsUntouched)
{
    QStandardItemModel model(3, 4);
    auto* grid = new DataGrid;
    grid->setModel(&model);
    DataGridToolBar bar;
    QSignalSpy changed(&bar, &DataGridToolBar::dataGridChanged);
    bar.setDataGrid(grid);
    bar.setDataGrid(grid);
    bar.setSearchText("anything");
    EXPECT_EQ(grid->model(), &model);
    EXPECT_EQ(grid->parent(), nullptr);
    EXPECT_EQ(changed.count(), 1);
    delete grid;
    EXPECT_EQ(bar.dataGrid(), nullptr);
    EXPECT_FALSE(bar.columnsButton()->isEnabled());
    EXPECT_EQ(changed.count(), 2);
}

TEST(DataGridToolBarTest, Contract_NamedViewsRoundTripSearchFacetsAndColumnLayout)
{
    QStandardItemModel model(3, 3);
    model.setHorizontalHeaderLabels({"Project", "Owner", "Status"});
    DataGrid grid;
    grid.setModel(&model);
    DataGridToolBar bar;
    QSignalSpy views(&bar, &DataGridToolBar::viewsChanged);
    EXPECT_FALSE(bar.saveView("Unbound"));
    bar.setDataGrid(&grid);
    bar.addFilter("owner", "Owner", {"A", "B"});
    bar.addFilter("status", "Status", {"Active", "Review"});
    EXPECT_FALSE(bar.saveView("  "));
    EXPECT_FALSE(bar.restoreView("Missing"));
    EXPECT_FALSE(bar.removeView("Missing"));
    ASSERT_TRUE(bar.saveView("  All  "));
    ASSERT_TRUE(bar.saveView("All"));
    EXPECT_EQ(views.count(), 1);
    grid.setColumnWidth(1, 152);
    grid.setColumnPinned(1, true);
    grid.setColumnVisible(2, false);
    grid.setSortingEnabled(true);
    grid.sortByColumn(0, Qt::DescendingOrder);
    const auto columns = grid.saveColumnState();
    bar.setSearchText("old");
    bar.setFilterValues("owner", {"B"});
    bar.setFilterValues("status", {"Review"});
    ASSERT_TRUE(bar.saveView("Review"));
    bar.setSearchText("needle");
    ASSERT_TRUE(bar.saveView("Review"));
    EXPECT_EQ(views.count(), 3);
    EXPECT_EQ(bar.viewNames(), (QStringList{"All", "Review"}));
    ASSERT_TRUE(bar.restoreView("All"));
    EXPECT_TRUE(bar.searchText().isEmpty());
    EXPECT_TRUE(bar.filters().isEmpty());
    EXPECT_FALSE(grid.isColumnPinned(1));
    EXPECT_TRUE(grid.isColumnVisible(2));
    EXPECT_FALSE(grid.isSortingEnabled());

    const auto bytes = bar.saveViews();
    DataGridToolBar copy;
    QSignalSpy imports(&copy, &DataGridToolBar::viewsChanged);
    ASSERT_TRUE(copy.restoreViews(bytes));
    ASSERT_TRUE(copy.restoreViews(bytes));
    EXPECT_EQ(copy.saveViews(), bytes);
    EXPECT_EQ(imports.count(), 1);
    EXPECT_FALSE(copy.restoreView("Review"));
    copy.setDataGrid(&grid);
    copy.addFilter("owner", "Owner", {"B", "A"});
    copy.addFilter("status", "Status", {"Review", "Active"});
    QSignalSpy search(&copy, &DataGridToolBar::searchTextChanged);
    QSignalSpy filters(&copy, &DataGridToolBar::filtersChanged);
    QObject::connect(&copy, &DataGridToolBar::searchTextChanged, &copy, [&] {
        EXPECT_EQ(copy.filters().value("owner").toStringList(), QStringList{"B"});
        EXPECT_EQ(copy.filters().value("status").toStringList(), QStringList{"Review"});
    });
    ASSERT_TRUE(copy.restoreView(" Review "));
    ASSERT_TRUE(copy.restoreView("Review"));
    EXPECT_EQ(grid.saveColumnState(), columns);
    EXPECT_EQ(copy.searchText(), "needle");
    EXPECT_EQ(search.count(), 1);
    EXPECT_EQ(filters.count(), 1);
    EXPECT_TRUE(copy.removeView("Review"));
    EXPECT_FALSE(copy.removeView("Review"));
    EXPECT_EQ(imports.count(), 2);
    EXPECT_EQ(copy.viewNames(), QStringList{"All"});
    EXPECT_EQ(copy.searchText(), "needle");
    EXPECT_EQ(grid.saveColumnState(), columns);
    EXPECT_EQ(grid.model(), &model);
}

TEST(DataGridToolBarTest, Contract_InvalidArchivesAndIncompatibleViewsPreserveCurrentState)
{
    QStandardItemModel model(1, 2);
    model.setHorizontalHeaderLabels({"A", "B"});
    DataGrid grid;
    grid.setModel(&model);
    DataGridToolBar bar;
    bar.setDataGrid(&grid);
    bar.addFilter("status", "Status", {"Active", "Review"});
    bar.setFilterValues("status", {"Review"});
    ASSERT_TRUE(bar.saveView("Review"));
    const auto bytes = bar.saveViews();
    bar.setSearchText("current");
    grid.setColumnVisible(1, false);
    const auto columns = grid.saveColumnState();
    QSignalSpy views(&bar, &DataGridToolBar::viewsChanged);
    EXPECT_FALSE(bar.restoreViews("not JSON"));
    EXPECT_FALSE(bar.restoreViews(bytes.left(bytes.size() - 1)));
    EXPECT_FALSE(bar.restoreViews(R"({"version":2,"views":{}})"));
    EXPECT_FALSE(bar.restoreViews(R"({"version":1,"views":{"Broken":{}}})"));
    auto malformed = bytes;
    malformed.replace("\"column\":1", "\"column\":0");
    ASSERT_NE(malformed, bytes);
    EXPECT_FALSE(bar.restoreViews(malformed));
    EXPECT_EQ(bar.saveViews(), bytes);
    EXPECT_EQ(views.count(), 0);
    bar.removeFilter("status");
    EXPECT_FALSE(bar.restoreView("Review"));
    bar.addFilter("status", "Status", {"Active"});
    EXPECT_FALSE(bar.restoreView("Review"));
    EXPECT_EQ(grid.saveColumnState(), columns);
    bar.removeFilter("status");
    bar.addFilter("status", "Status", {"Active", "Review"});
    bar.setFilterValues("status", {"Active"});
    model.setHorizontalHeaderLabels({"A", "Different"});
    EXPECT_FALSE(bar.restoreView("Review"));
    EXPECT_EQ(bar.searchText(), "current");
    EXPECT_EQ(bar.filters().value("status").toStringList(), QStringList{"Active"});
    EXPECT_FALSE(grid.isColumnVisible(1));
}

TEST(DataGridToolBarTest, Contract_ExcessiveColumnLayoutCannotReplaceSavedViews)
{
    QStandardItemModel model(1, 1);
    model.setHorizontalHeaderLabels({"Short header"});
    DataGrid grid;
    grid.setModel(&model);
    DataGridToolBar bar;
    bar.setDataGrid(&grid);
    ASSERT_TRUE(bar.saveView("Original"));
    const auto saved = bar.saveViews();
    QSignalSpy changes(&bar, &DataGridToolBar::viewsChanged);
    const QByteArray largeTitle(1024 * 1024, 'x');
    auto imported = saved;
    imported.replace("Short header", largeTitle);
    ASSERT_GT(imported.size(), largeTitle.size());
    EXPECT_FALSE(bar.restoreViews(imported));
    model.setHeaderData(0, Qt::Horizontal, QString::fromLatin1(largeTitle));
    EXPECT_FALSE(bar.saveView("Original"));
    EXPECT_EQ(changes.count(), 0);
    EXPECT_EQ(bar.saveViews(), saved);
}

TEST(DataGridToolBarTest, Contract_RestoreCallbacksMayDeleteSavedViewOrToolbar)
{
    QStandardItemModel model(1, 2);
    DataGrid grid;
    grid.setModel(&model);
    QPointer<DataGridToolBar> bar = new DataGridToolBar;
    bar->setDataGrid(&grid);
    bar->setSearchText("saved");
    ASSERT_TRUE(bar->saveView("One"));
    grid.setColumnVisible(1, false);
    bar->setSearchText("another");
    QObject::connect(&grid, &DataGrid::columnLayoutChanged, bar, [bar] {
        EXPECT_FALSE(bar->restoreView("One"));
        EXPECT_TRUE(bar->removeView("One"));
    });
    QObject::connect(bar, &DataGridToolBar::searchTextChanged, bar, [bar] {
        EXPECT_EQ(bar->searchText(), "saved");
        delete bar.data();
    });
    EXPECT_TRUE(bar->restoreView("One"));
    EXPECT_TRUE(bar.isNull());
}

TEST(DataGridToolBarTest, Contract_AccessibilityAndNarrowLayoutUseNativeControls)
{
    DataGridToolBar bar;
    bar.addFilter("status", "Status", {"Active", "Review"});
    bar.addFilter("owner", "Owner", {"Maya", "Noah"});
    bar.resize(320, bar.heightForWidth(320));
    bar.show();
    QApplication::processEvents();
    for (auto* child : bar.findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly)) {
        if (!child->isVisible() || child->isWindow())
            continue;
        EXPECT_GE(child->geometry().left(), 0);
        EXPECT_LE(child->geometry().right(), bar.width());
    }
    auto* text = QAccessible::queryAccessibleInterface(bar.searchField());
    ASSERT_NE(text, nullptr);
    EXPECT_EQ(text->role(), QAccessible::EditableText);
    EXPECT_FALSE(text->text(QAccessible::Name).isEmpty());
    bar.setLayoutDirection(Qt::RightToLeft);
    QApplication::processEvents();
    EXPECT_GE(bar.searchField()->x(), 0);
}

TEST(DataGridToolBarTest, Contract_ParentLayoutLeavesAllWrappedControlsVisible)
{
    QWidget host;
    auto* body = new QVBoxLayout(&host);
    body->setContentsMargins(24, 24, 24, 24);
    auto* bar = new DataGridToolBar(&host);
    auto* status = bar->addFilter("status", "Status", {"Active", "Review"});
    auto* owner = bar->addFilter("owner", "Owner", {"Maya", "Noah"});
    auto* grid = new DataGrid(&host);
    grid->setMinimumHeight(220);
    bar->setDataGrid(grid);
    body->addWidget(bar);
    body->addWidget(grid, 1);
    host.resize(806, 580);
    host.show();
    for (int width : {806, 399, 300, 806}) {
        SCOPED_TRACE(width);
        host.resize(width, host.height());
        QApplication::processEvents();
        EXPECT_GE(bar->height(), bar->heightForWidth(bar->width()));
        EXPECT_TRUE(host.rect().contains(bar->geometry()));
        EXPECT_FALSE(grid->geometry().intersects(bar->geometry()));
        const QList<QWidget*> controls{bar->searchField(), status, owner, bar->clearButton(), bar->columnsButton()};
        for (const auto* control : controls) {
            ASSERT_NE(control, nullptr);
            SCOPED_TRACE(control->objectName().toStdString());
            EXPECT_TRUE(control->isVisible());
            EXPECT_FALSE(control->geometry().isEmpty());
            EXPECT_TRUE(bar->rect().contains(control->geometry()));
        }
    }
}

TEST(DataGridToolBarTest, Contract_ControlEdgesAndWrapGapsStayAligned)
{
    DataGridToolBar bar;
    auto* status = bar.addFilter("status", "Status", {"Active", "Review"});
    auto* owner = bar.addFilter("owner", "Owner", {"Maya", "Noah"});
    auto* clear = bar.findChild<fluent::basicinput::Button*>("dataGridClearFilters");
    ASSERT_NE(clear, nullptr);
    const QList<QWidget*> controls{bar.searchField(), status, owner, clear, bar.columnsButton()};
    bar.resize(960, bar.heightForWidth(960));
    ASSERT_TRUE(tests::support::showAndFocusWidget(bar.searchField()));
    bar.searchField()->setText("unfinished search");
    bar.searchField()->setSelection(2, 6);
    bar.setFilterValues("status", {"Review"});

    for (int width : {960, 320, 180}) {
        bar.setLayoutDirection(Qt::LeftToRight);
        bar.resize(width, bar.heightForWidth(width));
        bar.layout()->activate();
        QApplication::processEvents();
        QList<QRect> positions;
        for (QWidget* control : controls) {
            SCOPED_TRACE(control->objectName().toStdString());
            positions.append(control->geometry());
            EXPECT_EQ(control->height(), Spacing::ControlHeight::Standard);
            EXPECT_TRUE(bar.rect().contains(control->geometry()));
            if (control == status || control == owner) {
                auto* trigger = control->findChild<QWidget*>("MultiSelectComboBox.Trigger");
                ASSERT_NE(trigger, nullptr);
                EXPECT_EQ(trigger->geometry(), control->rect());
            }
        }
        for (int i = 1; i < positions.size(); ++i) {
            const QRect previous = positions.at(i - 1), current = positions.at(i);
            if (current.top() == previous.top())
                EXPECT_EQ(current.left() - previous.right() - 1, Spacing::Gap::Normal);
            else {
                EXPECT_EQ(current.left(), 0);
                EXPECT_EQ(current.top() - previous.bottom() - 1, Spacing::Gap::Normal);
            }
        }
        EXPECT_EQ(positions.last().bottom() + 1, bar.heightForWidth(width));
        bar.setLayoutDirection(Qt::RightToLeft);
        bar.layout()->activate();
        QApplication::processEvents();
        for (int i = 0; i < controls.size(); ++i) {
            const QRect expected(width - positions.at(i).right() - 1, positions.at(i).top(), positions.at(i).width(),
                positions.at(i).height());
            EXPECT_EQ(controls.at(i)->geometry(), expected);
        }
    }
    EXPECT_EQ(bar.searchText(), QString("unfinished search"));
    EXPECT_EQ(bar.searchField()->selectedText(), QString("finish"));
    EXPECT_EQ(bar.filters().value("status").toStringList(), QStringList{"Review"});
}

TEST(DataGridToolBarTest, Contract_LargerTextGrowsAllControlsTogether)
{
    DataGridToolBar bar;
    auto* status = bar.addFilter("status", "Status", {"Active", "Review"});
    bar.resize(800, 64);
    bar.show();
    QApplication::processEvents();
    QFont larger = bar.searchField()->font();
    larger.setPixelSize(28);
    bar.searchField()->setFont(larger);
    bar.resize(800, bar.heightForWidth(800));
    bar.layout()->activate();
    QApplication::processEvents();

    const int height = bar.searchField()->height();
    EXPECT_GT(height, Spacing::ControlHeight::Standard);
    EXPECT_GE(height, bar.searchField()->fontMetrics().height() + 2 * Spacing::Padding::TextFieldVertical);
    for (int i = 0; i < bar.layout()->count(); ++i)
        EXPECT_EQ(bar.layout()->itemAt(i)->widget()->height(), height);
    auto* trigger = status->findChild<QWidget*>("MultiSelectComboBox.Trigger");
    ASSERT_NE(trigger, nullptr);
    EXPECT_EQ(trigger->height(), height);
}

TEST(DataGridToolBarTest, Contract_ColumnActionsRefreshAndExposeTheirResult)
{
    QStandardItemModel model(3, 3);
    model.setHorizontalHeaderLabels({"Project", "Owner", "Status"});
    DataGrid grid;
    grid.setModel(&model);
    DataGridToolBar bar;
    bar.setDataGrid(&grid);
    bar.resize(600, 40);
    bar.show();
    QApplication::processEvents();
    auto* menu = bar.columnsButton()->menu();
    const auto open = [&] {
        QTest::mouseClick(bar.columnsButton(), Qt::LeftButton);
        QApplication::processEvents();
    };
    open();
    ASSERT_TRUE(menu->isVisible());
    QPointer<QMenu> first = menu->findChild<QMenu*>("dataGridColumn_0");
    ASSERT_NE(first, nullptr);
    auto* pin = first->findChild<QAction*>("columnPinned");
    ASSERT_NE(pin, nullptr);
    pin->trigger();
    EXPECT_TRUE(grid.isColumnPinned(0));
    EXPECT_FALSE(menu->isVisible());
    open();
    EXPECT_EQ(first.data(), menu->findChild<QMenu*>("dataGridColumn_0"));
    EXPECT_EQ(menu->findChildren<QMenu*>(QString(), Qt::FindDirectChildrenOnly).size(), 3);
    auto* status = menu->findChild<QMenu*>("dataGridColumn_2");
    ASSERT_NE(status, nullptr);
    auto* visible = status->findChild<QAction*>("columnVisible");
    ASSERT_NE(visible, nullptr);
    visible->trigger();
    EXPECT_FALSE(grid.isColumnVisible(2));
    EXPECT_EQ(bar.columnsButton()->accessibleDescription(),
        QString("Visible columns: Project, Owner. Pinned columns: Project."));
    bar.setDataGrid(nullptr);
    grid.setColumnVisible(2, true);
    EXPECT_TRUE(bar.columnsButton()->accessibleDescription().isEmpty());
}

TEST(DataGridToolBarTest, Contract_CallerParentedGridCanTearDownWithToolbar)
{
    auto* bar = new DataGridToolBar;
    QPointer<DataGrid> grid = new DataGrid(bar);
    bar->setDataGrid(grid);
    delete bar;
    EXPECT_TRUE(grid.isNull());
}
