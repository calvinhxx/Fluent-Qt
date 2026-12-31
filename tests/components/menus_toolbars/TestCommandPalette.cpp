#include <gtest/gtest.h>

#include <QAccessible>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QKeySequence>
#include <QMenu>
#include <QPointer>
#include <QScrollBar>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QTest>
#include <QWidgetAction>

#include "components/collections/ListView.h"
#include "components/menus_toolbars/CommandBar.h"
#include "components/menus_toolbars/CommandPalette.h"
#include "components/textfields/EditingCommandRouter.h"
#include "components/textfields/LineEdit.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/overlay/OverlayScrim.h"
#include "components/textfields/Label.h"
#include "QtTestEnvironment.h"

using fluent::collections::ListView;
using fluent::menus_toolbars::CommandBar;
using fluent::menus_toolbars::CommandPalette;
using fluent::textfields::EditingCommandRouter;
using fluent::textfields::LineEdit;

TEST(CommandPaletteTest, BatchSkipsInvalidEntriesAndRefreshesOnceWithoutTakingOwnership)
{
    QAction first("First"), second("Second"), separator;
    separator.setSeparator(true);
    CommandPalette palette;
    auto* view = palette.findChild<ListView*>();
    ASSERT_NE(view, nullptr);
    QSignalSpy reset(view->model(), &QAbstractItemModel::modelReset);
    QSignalSpy counts(&palette, &CommandPalette::resultCountChanged);
    const QList<QAction*> actions{&first, nullptr, &second, &separator, &first};
    EXPECT_EQ(palette.addCommands(actions, "Tools", {"action"}), 2);
    EXPECT_EQ(palette.commands(), (QList<QAction*>{&first, &second}));
    EXPECT_EQ(first.parent(), nullptr);
    EXPECT_EQ(counts.count(), 1);
    EXPECT_EQ(reset.count(), 1);
    palette.setCurrentAction(&second);
    EXPECT_EQ(palette.addCommands(actions, "Tools", {"action"}), 2);
    EXPECT_EQ(reset.count(), 1);
    EXPECT_EQ(palette.addCommands(actions, "Edit", {"replace"}), 2);
    EXPECT_EQ(reset.count(), 2);
    EXPECT_EQ(palette.currentAction(), &second);
    palette.setQuery("edit replace");
    EXPECT_EQ(palette.filteredCommands(), palette.commands());
    palette.setQuery("tools");
    EXPECT_EQ(palette.resultCount(), 0);
}

TEST(CommandPaletteTest, Contract_ResultEndRequiresAnOpenScrollableListAndAChangedPosition)
{
    QWidget host;
    host.resize(800, 600);
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    QList<QAction*> actions;
    for (int i = 0; i < 48; ++i)
        actions.append(new QAction(QStringLiteral("Action %1").arg(i), &host));
    palette.addCommands(actions);
    auto* view = palette.findChild<ListView*>();
    ASSERT_NE(view, nullptr);
    auto* scroll = view->verticalScrollBar();
    QSignalSpy reached(&palette, &CommandPalette::resultEndReached);
    host.show();
    palette.open();
    ASSERT_TRUE(QTest::qWaitFor([&] { return scroll->maximum() > 1; }));
    scroll->setValue(scroll->maximum() - 1);
    EXPECT_EQ(reached.count(), 0);
    view->scrollToBottom();
    view->scrollToBottom();
    EXPECT_EQ(reached.count(), 1);
    view->scrollToTop();
    view->scrollToBottom();
    EXPECT_EQ(reached.count(), 2);
    palette.setQuery(QStringLiteral("Action 47"));
    ASSERT_TRUE(QTest::qWaitFor([&] { return scroll->maximum() == 0; }));
    view->scrollToBottom();
    EXPECT_EQ(reached.count(), 2);
    palette.setQuery(QString());
    ASSERT_TRUE(QTest::qWaitFor([&] { return scroll->maximum() > 1; }));
    palette.close();
    view->scrollToBottom();
    EXPECT_EQ(reached.count(), 2);
}

TEST(CommandPaletteTest, BatchReentrantClearDoesNotPublishStaleResultCounts)
{
    QAction first("First"), second("Second");
    CommandPalette palette;
    QSignalSpy counts(&palette, &CommandPalette::resultCountChanged);
    QObject::connect(&palette, &CommandPalette::currentActionChanged, [&](QAction* action) {
        if (action)
            palette.clearCommands();
    });
    palette.addCommands({&first, &second});
    EXPECT_TRUE(palette.commands().isEmpty());
    EXPECT_EQ(palette.resultCount(), 0);
    EXPECT_EQ(counts.count(), 0);
}

TEST(CommandPaletteTest, BatchCompletionCanDestroyPalette)
{
    QAction first("First"), second("Second");
    QPointer<CommandPalette> palette = new CommandPalette;
    QObject::connect(palette, &CommandPalette::resultCountChanged, [&] { delete palette.data(); });
    EXPECT_EQ(palette->addCommands({&first, &second}), 0);
    EXPECT_TRUE(palette.isNull());
}

TEST(CommandPaletteTest, RegistrationRebuildsOnceAndGroupsByFirstMatch)
{
    QAction a("Alpha"), b("Beta"), c("Gamma");
    CommandPalette palette;
    auto* view = palette.findChild<ListView*>();
    ASSERT_NE(view, nullptr);
    QSignalSpy reset(view->model(), &QAbstractItemModel::modelReset);
    ASSERT_TRUE(palette.addCommand(&a, "First"));
    ASSERT_TRUE(palette.addCommand(&b, "Second", {"shared"}));
    ASSERT_TRUE(palette.addCommand(&c, "First", {"shared"}));
    EXPECT_EQ(reset.count(), 3);
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&a, &c, &b}));
    palette.setQuery("shared");
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&b, &c}));
    palette.setCurrentAction(&c);
    ASSERT_TRUE(palette.addCommand(&a, "First", {"shared"}));
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&a, &c, &b}));
    EXPECT_EQ(palette.currentAction(), &c);
    ASSERT_TRUE(palette.removeCommand(&c));
    ASSERT_TRUE(palette.addCommand(&c));
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&a, &b}));
}

TEST(CommandPaletteTest, Contract_AnimatedDismissalPreservesImmediateCommandDispatch)
{
    auto& motion = fluent::MotionPolicy::instance();
    const auto oldMode = motion.mode();
    const auto restore = qScopeGuard([&] { motion.setMode(oldMode); });
    motion.setMode(fluent::MotionPolicy::Mode::Full);
    QWidget host;
    host.resize(800, 600);
    LineEdit editor(&host);
    CommandPalette palette(&host);
    QAction action(QStringLiteral("Run"), &host);
    palette.addCommand(&action);
    host.show();
    host.activateWindow();
    editor.setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&] { return editor.hasFocus(); }));
    ASSERT_TRUE(palette.isExitAnimationEnabled());
    palette.open();
    ASSERT_TRUE(QTest::qWaitFor([&] { return palette.popupProgress() == 1.0; }));
    QSignalSpy closed(&palette, &CommandPalette::closed);
    QTest::keyClick(palette.findChild<LineEdit*>(), Qt::Key_Escape);
    EXPECT_FALSE(palette.isOpen());
    EXPECT_TRUE(palette.isVisible());
    EXPECT_EQ(closed.count(), 0);
    ASSERT_NE(host.findChild<fluent::overlay::OverlayScrim*>(), nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&] { return closed.count() == 1; }));
    EXPECT_TRUE(editor.hasFocus());
    bool dispatchedWithFocus = false;
    QObject::connect(&action, &QAction::triggered, &host, [&] {
        dispatchedWithFocus = editor.hasFocus() && !palette.isVisible();
    });
    palette.open();
    EXPECT_TRUE(palette.triggerCurrent());
    EXPECT_TRUE(dispatchedWithFocus);
    EXPECT_EQ(closed.count(), 2);
    EXPECT_TRUE(palette.isExitAnimationEnabled());
}

TEST(CommandPaletteTest, Contract_SearchGroupsKeywordsAndLiveActionState)
{
    QWidget host;
    CommandPalette palette(&host);
    QAction save(QStringLiteral("&Save && close"), &host);
    QAction copy(QStringLiteral("Copy"), &host);
    QAction exportFile(QStringLiteral("Export"), &host);
    save.setShortcut(QKeySequence(QStringLiteral("Ctrl+S")));
    ASSERT_TRUE(palette.addCommand(&save, QStringLiteral("File"), {QStringLiteral("保存")}));
    ASSERT_TRUE(palette.addCommand(&copy, QStringLiteral("Edit")));
    ASSERT_TRUE(palette.addCommand(&exportFile, QStringLiteral("File")));
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&save, &exportFile, &copy}));
    palette.setQuery(QStringLiteral("  FILE 保存 "));
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&save}));
    palette.setQuery(QStringLiteral("SAVE &"));
    EXPECT_EQ(palette.currentAction(), &save);
    save.setEnabled(false);
    EXPECT_EQ(palette.resultCount(), 1);
    EXPECT_EQ(palette.currentAction(), nullptr);
    save.setEnabled(true);
    EXPECT_EQ(palette.currentAction(), &save);
    save.setVisible(false);
    EXPECT_EQ(palette.resultCount(), 0);
    save.setVisible(true);
    save.setText(QStringLiteral("Publish"));
    EXPECT_EQ(palette.resultCount(), 0);
    palette.setQuery(QStringLiteral("publish"));
    EXPECT_EQ(palette.currentAction(), &save);
    auto* view = palette.findChild<ListView*>();
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->model()->index(0, 0).data(Qt::UserRole).toString(),
        save.shortcut().toString(QKeySequence::NativeText));
}

TEST(CommandPaletteTest, CaptionsStripShortcutsBeforeFallingBackToIconText)
{
    QAction primary(QStringLiteral("  &Save && close  \tCtrl+S"));
    QAction fallback(QStringLiteral("\tCtrl+K"));
    fallback.setIconText(QStringLiteral("  Open && &edit\tfile  "));
    CommandPalette palette;
    ASSERT_EQ(palette.addCommands({&primary, &fallback}), 2);
    auto* view = palette.findChild<ListView*>();
    ASSERT_NE(view, nullptr);
    EXPECT_EQ(view->model()->index(0, 0).data().toString(), QStringLiteral("Save & close"));
    EXPECT_EQ(view->model()->index(1, 0).data().toString(), QStringLiteral("Open & edit\tfile"));
    palette.setQuery(QStringLiteral("file"));
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&fallback}));
}

TEST(CommandPaletteTest, Contract_BorrowingRemovalAndDestroyedActions)
{
    QWidget host;
    CommandPalette palette(&host);
    auto* action = new QAction(QStringLiteral("Open"), &host);
    ASSERT_TRUE(palette.addCommand(action));
    EXPECT_EQ(action->parent(), &host);
    EXPECT_TRUE(palette.addCommand(action, QStringLiteral("File")));
    EXPECT_EQ(palette.commands().size(), 1);
    palette.setQuery(QStringLiteral("file"));
    EXPECT_EQ(palette.resultCount(), 1);
    delete action;
    EXPECT_TRUE(palette.commands().isEmpty());
    EXPECT_EQ(palette.currentAction(), nullptr);
    ASSERT_TRUE(QTest::qWaitFor([&]() { return palette.resultCount() == 0; }));
    QAction retained(QStringLiteral("Retained"), &host);
    palette.addCommand(&retained);
    EXPECT_TRUE(palette.removeCommand(&retained));
    EXPECT_FALSE(palette.removeCommand(&retained));
    palette.addCommand(&retained);
    palette.clearCommands();
    EXPECT_EQ(retained.parent(), &host);
    EXPECT_TRUE(palette.actions().isEmpty());
}

TEST(CommandPaletteTest, Contract_RejectsNonLeafCommandsAndSuppressesMutatedBranches)
{
    CommandPalette palette;
    QAction separator;
    separator.setSeparator(true);
    QMenu menu;
    QWidgetAction custom(nullptr);
    EXPECT_FALSE(palette.addCommand(nullptr));
    EXPECT_FALSE(palette.addCommand(&separator));
    EXPECT_FALSE(palette.addCommand(menu.menuAction()));
    EXPECT_FALSE(palette.addCommand(&custom));
    QAction action(QStringLiteral("Open"), nullptr);
    palette.addCommand(&action);
    action.setMenu(&menu);
    EXPECT_EQ(palette.resultCount(), 0);
    action.setMenu(nullptr);
    EXPECT_EQ(palette.resultCount(), 1);
}

TEST(CommandPaletteTest, Contract_PropertiesDoNotEmitDuplicateChanges)
{
    CommandPalette palette;
    QSignalSpy query(&palette, &CommandPalette::queryChanged);
    QSignalSpy placeholder(&palette, &CommandPalette::placeholderTextChanged);
    QSignalSpy empty(&palette, &CommandPalette::emptyTextChanged);
    palette.setQuery(QStringLiteral("settings"));
    palette.setQuery(QStringLiteral("settings"));
    palette.setPlaceholderText(QStringLiteral("Search workspace commands"));
    palette.setPlaceholderText(QStringLiteral("Search workspace commands"));
    palette.setEmptyText(QStringLiteral("Nothing found"));
    palette.setEmptyText(QStringLiteral("Nothing found"));
    EXPECT_EQ(query.count(), 1);
    EXPECT_EQ(placeholder.count(), 1);
    EXPECT_EQ(empty.count(), 1);
    EXPECT_FALSE(palette.triggerCurrent());
}

TEST(CommandPaletteTest, ReentrantFilteringPublishesOnlyTheFinalQuery)
{
    QAction first("Export"), second("Import");
    CommandPalette palette;
    ASSERT_EQ(palette.addCommands({&first, &second}), 2);
    QObject::connect(&palette, &CommandPalette::currentActionChanged, &palette, [&](QAction* action) {
        if (action == &second)
            palette.setQuery("port");
    });
    QSignalSpy changes(&palette, &CommandPalette::queryChanged);
    palette.setQuery("Import");
    ASSERT_EQ(changes.count(), 1);
    EXPECT_EQ(changes.first().first().toString(), "port");
    EXPECT_EQ(palette.query(), "port");
    EXPECT_EQ(palette.resultCount(), 2);

    palette.setCurrentAction(&first);
    auto* search = palette.findChild<LineEdit*>();
    ASSERT_TRUE(search);
    changes.clear();
    search->setText("Import");
    EXPECT_EQ(palette.query(), "port");
    EXPECT_TRUE(changes.isEmpty());
}

TEST(CommandPaletteTest, Contract_SubcommandsPreserveEachQueryAndOnlyDispatchTheLeaf)
{
    QWidget host;
    host.resize(800, 600);
    LineEdit editor(&host);
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    QAction inspect("Inspect"), start("E&xport"), json("JSON"), csv("CSV"), selected("Selected rows");
    ASSERT_EQ(palette.addCommands({&inspect, &start}), 2);
    ASSERT_TRUE(palette.addSubcommand(&start, &json, "Format"));
    ASSERT_TRUE(palette.addSubcommand(&start, &csv, "Format", {"spreadsheet"}));
    ASSERT_TRUE(palette.addSubcommand(&csv, &selected, "Scope"));
    EXPECT_EQ(palette.commands(), QList<QAction*>({&inspect, &start, &json, &csv, &selected}));
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&inspect, &start}));
    auto* search = palette.findChild<LineEdit*>();
    auto* back = palette.findChild<QAbstractButton*>("FluentCommandPalette.Back");
    auto* label = palette.findChild<fluent::textfields::Label*>("FluentCommandPalette.Path");
    auto* view = palette.findChild<ListView*>();
    ASSERT_TRUE(search && back && label && view);
    const auto backShortcut = QKeySequence(QStringLiteral("Alt+Left")).toString(QKeySequence::NativeText);
    EXPECT_TRUE(back->toolTip().contains(backShortcut));
    EXPECT_TRUE(search->accessibleDescription().contains(backShortcut));
    EXPECT_FALSE(view->model()->index(1, 0).data(Qt::AccessibleDescriptionRole).toString().isEmpty());
    QSignalSpy parentTriggered(&start, &QAction::triggered);
    QSignalSpy formatTriggered(&csv, &QAction::triggered);
    QSignalSpy ran(&selected, &QAction::triggered);
    QSignalSpy pathChanged(&palette, &CommandPalette::currentPathChanged);
    QSignalSpy closed(&palette, &CommandPalette::closed);
    ASSERT_TRUE(tests::support::showAndFocusWidget(&editor));
    palette.open();
    EXPECT_FALSE(back->isVisible());
    EXPECT_FALSE(palette.goBack());
    auto* clear = search->findChild<QAbstractButton*>("fluentLineEditClearButton");
    ASSERT_NE(clear, nullptr);
    palette.setQuery("ex");
    ASSERT_TRUE(clear->isVisible());
    QTest::keyClick(search, Qt::Key_Return);
    ASSERT_EQ(palette.currentPath(), QList<QAction*>({&start}));
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&json, &csv}));
    EXPECT_TRUE(palette.query().isEmpty());
    EXPECT_FALSE(clear->isVisible());
    EXPECT_TRUE(back->isVisible());
    EXPECT_FALSE(back->accessibleName().isEmpty());
    palette.setQuery("form");
    palette.setCurrentAction(&csv);
    ASSERT_TRUE(palette.triggerCurrent());
    EXPECT_EQ(palette.currentPath(), QList<QAction*>({&start, &csv}));
    EXPECT_EQ(label->text(), "Export / CSV");
    EXPECT_EQ(palette.filteredCommands(), QList<QAction*>({&selected}));
    palette.setQuery("rows");
    QTest::keyClick(search, Qt::Key_Left, Qt::AltModifier);
    EXPECT_EQ(palette.query(), "form");
    EXPECT_TRUE(clear->isVisible());
    EXPECT_EQ(palette.currentAction(), &csv);
    EXPECT_EQ(palette.currentPath(), QList<QAction*>({&start}));
    EXPECT_TRUE(search->hasFocus());
    QTest::mouseClick(back, Qt::LeftButton);
    EXPECT_EQ(palette.query(), "ex");
    EXPECT_EQ(palette.currentAction(), &start);
    EXPECT_TRUE(palette.currentPath().isEmpty());
    EXPECT_FALSE(back->isVisible());
    EXPECT_EQ(pathChanged.count(), 4);
    EXPECT_EQ(closed.count(), 0);
    ASSERT_TRUE(palette.triggerCurrent());
    palette.setQuery("spreadsheet");
    ASSERT_EQ(palette.currentAction(), &csv);
    ASSERT_TRUE(palette.triggerCurrent());
    bool ranAfterClose = false;
    QObject::connect(&selected, &QAction::triggered, &host, [&] {
        ranAfterClose = editor.hasFocus() && !palette.isVisible() && palette.currentPath().isEmpty();
    });
    ASSERT_TRUE(palette.triggerCurrent());
    EXPECT_TRUE(ranAfterClose);
    EXPECT_EQ(ran.count(), 1);
    EXPECT_EQ(parentTriggered.count(), 0);
    EXPECT_EQ(formatTriggered.count(), 0);
    EXPECT_EQ(closed.count(), 1);
    EXPECT_EQ(palette.query(), "ex");
    EXPECT_EQ(palette.currentAction(), &start);
}

TEST(CommandPaletteTest, Contract_EscapeCancelsNestedSelectionAndRestoresRootOnReopen)
{
    QWidget host;
    host.resize(340, 480);
    host.setLayoutDirection(Qt::RightToLeft);
    LineEdit editor(&host);
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    QAction parentCommand("Export a long list of documents with embedded attachments");
    QAction child("Save a copy");
    QSignalSpy ran(&child, &QAction::triggered);
    palette.addCommand(&parentCommand);
    palette.addSubcommand(&parentCommand, &child);
    ASSERT_TRUE(tests::support::showAndFocusWidget(&editor));
    palette.open();
    auto* search = palette.findChild<LineEdit*>();
    auto* back = palette.findChild<QAbstractButton*>("FluentCommandPalette.Back");
    ASSERT_TRUE(search && back);
    palette.setQuery("Export");
    ASSERT_TRUE(palette.triggerCurrent());
    ASSERT_TRUE(QTest::qWaitFor([&] { return back->isVisible() && search->hasFocus(); }));
    EXPECT_FALSE(back->geometry().intersects(search->geometry()));
    QTest::keyClick(search, Qt::Key_Backtab, Qt::ShiftModifier);
    ASSERT_TRUE(back->hasFocus());
    QTest::keyClick(back, Qt::Key_Return);
    EXPECT_TRUE(palette.currentPath().isEmpty());
    ASSERT_TRUE(palette.triggerCurrent());
    palette.setQuery("Save");
    QTest::keyClick(search, Qt::Key_Escape);
    EXPECT_FALSE(palette.isOpen());
    EXPECT_TRUE(editor.hasFocus());
    EXPECT_EQ(ran.count(), 0);
    palette.open();
    EXPECT_TRUE(palette.currentPath().isEmpty());
    EXPECT_EQ(search->selectedText(), "Export");
    EXPECT_EQ(palette.currentAction(), &parentCommand);
    palette.close();
}

TEST(CommandPaletteTest, SubcommandsRejectCyclesAndUnregisterBorrowedDescendants)
{
    QWidget host;
    host.resize(640, 400);
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    QAction root("Export"), child("CSV"), leaf("All rows"), other("Open");
    EXPECT_FALSE(palette.addSubcommand(&root, &child));
    ASSERT_TRUE(palette.addCommand(&root));
    EXPECT_FALSE(palette.addSubcommand(&root, &root));
    EXPECT_FALSE(palette.addSubcommand(nullptr, &child));
    EXPECT_FALSE(palette.addSubcommand(&root, nullptr));
    ASSERT_TRUE(palette.addSubcommand(&root, &child));
    ASSERT_TRUE(palette.addSubcommand(&child, &leaf));
    ASSERT_TRUE(palette.addCommand(&other));
    EXPECT_FALSE(palette.addSubcommand(&other, &child));
    EXPECT_FALSE(palette.addSubcommand(&leaf, &root));
    EXPECT_FALSE(palette.addCommand(&child));
    host.show();
    palette.open();
    ASSERT_TRUE(palette.triggerCurrent());
    ASSERT_TRUE(palette.triggerCurrent());
    child.setEnabled(false);
    EXPECT_EQ(palette.currentPath(), QList<QAction*>({&root}));
    EXPECT_FALSE(palette.triggerCurrent());
    child.setEnabled(true);
    ASSERT_TRUE(palette.triggerCurrent());
    ASSERT_TRUE(palette.removeCommand(&root));
    EXPECT_TRUE(palette.currentPath().isEmpty());
    EXPECT_EQ(palette.commands(), QList<QAction*>({&other}));
    EXPECT_EQ(palette.filteredCommands(), palette.commands());
    EXPECT_EQ(leaf.parent(), nullptr);
    ASSERT_TRUE(palette.addCommand(&child));
    ASSERT_TRUE(palette.addSubcommand(&child, &leaf));
    palette.setCurrentAction(&child);
    ASSERT_TRUE(palette.triggerCurrent());
    palette.clearCommands();
    EXPECT_TRUE(palette.currentPath().isEmpty());
    EXPECT_TRUE(palette.commands().isEmpty());
    palette.close();
}

TEST(CommandPaletteTest, SubcommandDispatchRechecksAncestorsAndSurvivesDeletion)
{
    QWidget host;
    host.resize(640, 400);
    QPointer<CommandPalette> palette = new CommandPalette(&host);
    palette->setAnimationEnabled(false);
    auto* root = new QAction("Export", &host);
    QAction child("CSV"), leaf("All rows");
    QSignalSpy ran(&leaf, &QAction::triggered);
    palette->addCommand(root);
    palette->addSubcommand(root, &child);
    palette->addSubcommand(&child, &leaf);
    host.show();
    palette->open();
    ASSERT_TRUE(palette->triggerCurrent());
    ASSERT_TRUE(palette->triggerCurrent());
    QObject::connect(palette, &CommandPalette::closed, root, [root] { root->setEnabled(false); });
    EXPECT_FALSE(palette->triggerCurrent());
    EXPECT_EQ(ran.count(), 0);
    root->setEnabled(true);
    palette->open();
    ASSERT_TRUE(palette->triggerCurrent());
    delete root;
    palette->setQuery("CSV");
    EXPECT_TRUE(palette->filteredCommands().isEmpty());
    EXPECT_FALSE(palette->triggerCurrent());
    ASSERT_TRUE(QTest::qWaitFor([&] { return palette->commands().isEmpty(); }));
    EXPECT_TRUE(palette->currentPath().isEmpty());
    palette->setQuery({});
    ASSERT_TRUE(palette->addCommand(&child));
    ASSERT_TRUE(palette->addSubcommand(&child, &leaf));
    QObject::connect(palette, &CommandPalette::currentPathChanged, &host, [&] { delete palette.data(); });
    EXPECT_FALSE(palette->triggerCurrent());
    EXPECT_TRUE(palette.isNull());
}

TEST(CommandPaletteTest, Contract_KeyboardActivationSharesCheckStateAndRestoresFocus)
{
    QWidget host;
    host.resize(800, 600);
    LineEdit editor(&host);
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    QAction first(QStringLiteral("Unavailable"), &host);
    first.setEnabled(false);
    QAction second(QStringLiteral("Details"), &host);
    second.setCheckable(true);
    QAction third(QStringLiteral("Refresh"), &host);
    CommandBar bar(&host);
    bar.addPrimaryAction(&second);
    palette.addCommand(&first);
    palette.addCommand(&second);
    palette.addCommand(&third);
    QSignalSpy triggered(&second, &QAction::triggered);
    host.show();
    host.activateWindow();
    editor.setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&]() { return editor.hasFocus(); }));
    palette.open();
    auto* search = palette.findChild<LineEdit*>();
    ASSERT_NE(search, nullptr);
    EXPECT_TRUE(search->hasFocus());
    EXPECT_EQ(palette.currentAction(), &second);
    QTest::keyClick(search, Qt::Key_Down);
    EXPECT_EQ(palette.currentAction(), &third);
    QTest::keyClick(search, Qt::Key_Down);
    EXPECT_EQ(palette.currentAction(), &second);
    QTest::keyClick(search, Qt::Key_Return);
    EXPECT_EQ(triggered.count(), 1);
    EXPECT_TRUE(second.isChecked());
    EXPECT_FALSE(palette.isOpen());
    EXPECT_TRUE(editor.hasFocus());
    EXPECT_EQ(bar.primaryActions().first(), &second);
    palette.open();
    QTest::keyClick(search, Qt::Key_Escape);
    EXPECT_FALSE(palette.isOpen());
    EXPECT_EQ(triggered.count(), 1);
    EXPECT_TRUE(editor.hasFocus());
    palette.open();
    QTest::keyClick(search, Qt::Key_Tab);
    EXPECT_TRUE(palette.findChild<ListView*>()->hasFocus());
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Tab);
    EXPECT_TRUE(search->hasFocus());
    QTest::keyClick(search, Qt::Key_Backtab, Qt::ShiftModifier);
    EXPECT_TRUE(palette.findChild<ListView*>()->hasFocus());
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
    EXPECT_FALSE(palette.isOpen());
    EXPECT_EQ(triggered.count(), 1);
    EXPECT_TRUE(editor.hasFocus());
}

TEST(CommandPaletteTest, Contract_SearchDoesNotRetargetEditingCommands)
{
    QWidget host;
    host.resize(800, 600);
    LineEdit editor(&host);
    editor.setText(QStringLiteral("Original selection"));
    EditingCommandRouter router(&host);
    auto* copy = router.action(EditingCommandRouter::Command::Copy);
    copy->setText(QStringLiteral("Copy"));
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    palette.addCommand(copy, QStringLiteral("Edit"));
    host.show();
    host.activateWindow();
    editor.setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&]() { return editor.hasFocus(); }));
    editor.setSelection(0, 8);
    router.refresh();
    ASSERT_TRUE(copy->isEnabled());
    palette.open();
    auto* search = palette.findChild<LineEdit*>();
    ASSERT_TRUE(search->hasFocus());
    QTest::keyClicks(search, "copy");
    EXPECT_TRUE(copy->isEnabled());
    EXPECT_EQ(editor.selectedText(), QStringLiteral("Original"));
    QSignalSpy triggered(copy, &QAction::triggered);
    QTest::keyClick(search, Qt::Key_Return);
    EXPECT_EQ(triggered.count(), 1);
    EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("Original"));
    EXPECT_EQ(editor.selectedText(), QStringLiteral("Original"));
    EXPECT_TRUE(editor.hasFocus());
}

TEST(CommandPaletteTest, Contract_CloseHandlersCanInvalidateOrDestroyCommands)
{
    QWidget host;
    host.resize(800, 600);
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    QAction action(QStringLiteral("Save"), &host);
    palette.addCommand(&action);
    host.show();
    QSignalSpy triggered(&action, &QAction::triggered);
    auto connection = QObject::connect(&palette, &CommandPalette::closed, &host, [&]() { action.setEnabled(false); });
    palette.open();
    EXPECT_FALSE(palette.triggerCurrent());
    EXPECT_EQ(triggered.count(), 0);
    QObject::disconnect(connection);
    action.setEnabled(true);
    QPointer<CommandPalette> transient = new CommandPalette(&host);
    transient->setAnimationEnabled(false);
    transient->addCommand(&action);
    QObject::connect(transient, &CommandPalette::closed, &host, [&]() { delete transient.data(); });
    transient->open();
    EXPECT_FALSE(transient->triggerCurrent());
    EXPECT_TRUE(transient.isNull());
    EXPECT_EQ(triggered.count(), 0);
}

TEST(CommandPaletteTest, Contract_ObserversCanDestroyPaletteDuringRegistrationAndSearch)
{
    QWidget host;
    QAction action(QStringLiteral("Open"), &host);
    QPointer<CommandPalette> palette = new CommandPalette(&host);
    QObject::connect(palette, &CommandPalette::currentActionChanged, &host, [&]() { delete palette.data(); });
    EXPECT_FALSE(palette->addCommand(&action));
    EXPECT_TRUE(palette.isNull());
    palette = new CommandPalette(&host);
    palette->addCommand(&action);
    QObject::connect(palette, &CommandPalette::currentActionChanged, &host, [&]() { delete palette.data(); });
    palette->setQuery(QStringLiteral("No match"));
    EXPECT_TRUE(palette.isNull());
}

TEST(CommandPaletteTest, Contract_UnparentedPaletteCanBeDestroyedDuringCommandMutation)
{
    for (const QString operation : {QStringLiteral("add"), QStringLiteral("remove"), QStringLiteral("clear")}) {
        SCOPED_TRACE(operation.toStdString());
        QAction action(QStringLiteral("Search"), nullptr);
        QPointer<CommandPalette> palette = new CommandPalette;
        if (operation != QStringLiteral("add"))
            ASSERT_TRUE(palette->addCommand(&action));
        QObject::connect(palette, &CommandPalette::currentActionChanged, &action, [&] { delete palette.data(); });
        if (operation == QStringLiteral("add"))
            EXPECT_FALSE(palette->addCommand(&action));
        else if (operation == QStringLiteral("remove"))
            EXPECT_TRUE(palette->removeCommand(&action));
        else
            palette->clearCommands();
        EXPECT_TRUE(palette.isNull());
        EXPECT_EQ(action.text(), QStringLiteral("Search"));
    }
}

TEST(CommandPaletteTest, Contract_AccessibilityUsesNativeSearchAndModelRows)
{
    QWidget host;
    host.resize(800, 600);
    CommandPalette palette(&host);
    palette.setAccessibleName(QStringLiteral("Workspace commands"));
    palette.setAnimationEnabled(false);
    QAction action(QStringLiteral("Show details"), &host);
    action.setCheckable(true);
    action.setChecked(true);
    palette.addCommand(&action, QStringLiteral("View"));
    host.show();
    palette.open();
    auto* search = palette.findChild<LineEdit*>();
    auto* view = palette.findChild<ListView*>();
    ASSERT_NE(QAccessible::queryAccessibleInterface(search), nullptr);
    EXPECT_EQ(QAccessible::queryAccessibleInterface(search)->role(), QAccessible::EditableText);
    auto* list = QAccessible::queryAccessibleInterface(view);
    ASSERT_NE(list, nullptr);
    EXPECT_EQ(list->role(), QAccessible::List);
    ASSERT_NE(list->tableInterface(), nullptr);
    auto* row = list->tableInterface()->cellAt(0, 0);
    ASSERT_NE(row, nullptr);
    EXPECT_TRUE(row->text(QAccessible::Name).contains(QStringLiteral("Show details")));
    EXPECT_TRUE(row->state().checked);
    EXPECT_EQ(palette.accessibleName(), QStringLiteral("Workspace commands"));
}

TEST(CommandPaletteTest, Contract_LightDarkNarrowRtlAndHostResize)
{
    for (auto theme : {fluent::FluentElement::Theme::Light, fluent::FluentElement::Theme::Dark}) {
        QWidget host;
        host.resize(800, 600);
        CommandPalette palette(&host);
        palette.setTheme(theme);
        palette.setAnimationEnabled(false);
        QAction action(QStringLiteral("A long workspace command with a shortcut"), &host);
        action.setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+P")));
        palette.addCommand(&action, QStringLiteral("Workspace"));
        host.show();
        palette.open();
        EXPECT_EQ(palette.parentWidget(), &host);
        EXPECT_FALSE(palette.isWindow());
        EXPECT_TRUE(host.rect().contains(palette.geometry()));
        EXPECT_FALSE(palette.grab().isNull());
        host.setLayoutDirection(Qt::RightToLeft);
        host.resize(320, 280);
        QApplication::processEvents();
        EXPECT_TRUE(host.rect().contains(palette.geometry()));
        auto* search = palette.findChild<LineEdit*>();
        EXPECT_TRUE(palette.rect().contains(QRect(search->mapTo(&palette, QPoint()), search->size())));
        EXPECT_FALSE(palette.grab().isNull());
        palette.close();
    }
}

TEST(CommandPaletteTest, Contract_CompactFilteredHeightKeepsSearchPosition)
{
    QWidget host;
    host.resize(900, 700);
    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    for (int i = 0; i < 12; ++i)
        palette.addCommand(new QAction(QStringLiteral("Command %1").arg(i), &host), QStringLiteral("Actions"));
    host.show();
    palette.open();
    EXPECT_LE(palette.width(), 464);
    const int fullHeight = palette.height();
    const QPoint topLeft = palette.pos();
    palette.setQuery(QStringLiteral("Command 11"));
    EXPECT_EQ(palette.resultCount(), 1);
    EXPECT_LT(palette.height(), fullHeight);
    EXPECT_EQ(palette.pos(), topLeft);
    palette.setQuery(QStringLiteral("unknown"));
    EXPECT_EQ(palette.resultCount(), 0);
    EXPECT_GT(palette.height(), 90);
    palette.setQuery(QString());
    EXPECT_EQ(palette.height(), fullHeight);
    palette.close();
    host.resize(480, 500);
    palette.setQuery(QStringLiteral("Command 11"));
    palette.open();
    palette.setQuery(QString());
    EXPECT_TRUE(host.rect().contains(palette.geometry()));
}

TEST(CommandPaletteTest, Contract_OverlaySurfaceRectResizesAndKeepsPositionOnFilter)
{
    QWidget host;
    host.resize(640, 480);
    const QRect initialSurface(80, 56, 400, 320);
    host.setProperty("fluentOverlaySurfaceRect", initialSurface);

    CommandPalette palette(&host);
    palette.setAnimationEnabled(false);
    for (int i = 0; i < 10; ++i) {
        auto* action = new QAction(QStringLiteral("Workspace Command %1 with long description").arg(i + 1), &host);
        palette.addCommand(action, QStringLiteral("Workspace"));
    }

    host.show();
    palette.open();
    QApplication::processEvents();
    ASSERT_TRUE(palette.isVisible());
    EXPECT_LE(palette.width(), initialSurface.width());
    EXPECT_TRUE(initialSurface.contains(palette.geometry()));

    const QRect shiftedSurface(120, 40, 300, 260);
    host.setProperty("fluentOverlaySurfaceRect", shiftedSurface);
    QApplication::processEvents();
    EXPECT_LE(palette.width(), shiftedSurface.width());
    EXPECT_TRUE(shiftedSurface.contains(palette.geometry()));

    const QPoint openedPos = palette.pos();
    palette.setQuery(QStringLiteral("Command 1"));
    QApplication::processEvents();
    EXPECT_EQ(palette.pos(), openedPos);
    EXPECT_TRUE(shiftedSurface.contains(palette.geometry()));
}
