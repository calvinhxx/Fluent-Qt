#include <gtest/gtest.h>
#include <QApplication>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QVBoxLayout>
#include "QtTestEnvironment.h"
#include "components/navigation/AddressBar.h"
#include "components/navigation/Breadcrumb.h"
#include "components/layout/Field.h"
#include "components/menus_toolbars/Menu.h"
#include "components/textfields/LineEdit.h"

namespace {
using fluent::navigation::AddressBar;
using fluent::navigation::Breadcrumb;
using fluent::menus_toolbars::FluentMenu;
using fluent::textfields::LineEdit;

void showBar(QWidget& bar, int width = 500)
{
    bar.resize(width, bar.sizeHint().height());
    ASSERT_TRUE(tests::support::showAndFocusWidget(&bar));
}
} // namespace

TEST(AddressBarTest, ConfirmedLocationIsSeparateFromItsDisplayLabels)
{
    AddressBar bar;
    EXPECT_TRUE(bar.address().isEmpty());
    EXPECT_FALSE(bar.isEditing());
    EXPECT_TRUE(bar.areShortcutsEnabled());
    QSignalSpy addresses(&bar, &AddressBar::addressChanged);
    QSignalSpy labels(&bar, &AddressBar::segmentsChanged);
    QSignalSpy shortcuts(&bar, &AddressBar::shortcutsEnabledChanged);
    bar.setShortcutsEnabled(false);
    bar.setShortcutsEnabled(false);
    EXPECT_EQ(shortcuts.count(), 1);
    bar.setAddress("/a/b");
    bar.setAddress("/a/b");
    EXPECT_EQ(addresses.count(), 1);
    EXPECT_EQ(labels.count(), 1);
    EXPECT_EQ(bar.segments(), QStringList({"/", "a", "b"}));
    bar.setLocation("/a/b", {"Root", "目录", "文档"});
    EXPECT_EQ(addresses.count(), 1);
    EXPECT_EQ(labels.count(), 2);
    EXPECT_EQ(bar.segments().at(1), QStringLiteral("目录"));
    bar.setAddress(QStringLiteral("C:\\Projects\\Folder\\"));
    EXPECT_EQ(bar.segments(), QStringList({"C:", "Projects", "Folder"}));
    bar.setAddress(QStringLiteral("https://example.org/docs/api"));
    EXPECT_EQ(bar.segments(), QStringList({"https://example.org", "docs", "api"}));
    bar.setAddress(QStringLiteral("\\\\server\\share\\folder"));
    EXPECT_EQ(bar.segments(), QStringList({"\\\\server", "share", "folder"}));
    bar.setAddress({});
    EXPECT_TRUE(bar.segments().isEmpty());
}

TEST(AddressBarTest, FieldHostsEditSubmitCancelAndFocusLoss)
{
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    auto* field = new fluent::layout::Field(&window);
    auto* bar = new AddressBar(field);
    field->setLabelText("Location");
    field->setEditor(bar);
    layout->addWidget(field);
    auto* other = new LineEdit(&window);
    layout->addWidget(other);
    bar->setAddress("/home/demo");
    showBar(window);
    auto* edit = bar->findChild<LineEdit*>();
    ASSERT_NE(edit, nullptr);
    QSignalSpy submissions(bar, &AddressBar::addressSubmitted);
    QSignalSpy editing(bar, &AddressBar::editingChanged);
    QTest::mouseClick(bar, Qt::LeftButton, {}, QPoint(bar->width() - 9, bar->height() / 2));
    ASSERT_TRUE(bar->isEditing());
    EXPECT_EQ(edit->selectedText(), "/home/demo");
    edit->setText("draft");
    QTest::keyClick(edit, Qt::Key_Escape);
    EXPECT_FALSE(bar->isEditing());
    EXPECT_EQ(bar->address(), "/home/demo");
    EXPECT_TRUE(submissions.isEmpty());
    EXPECT_EQ(editing.size(), 2);

    bar->beginEditing();
    edit->setText("/not-confirmed");
    QTest::keyClick(edit, Qt::Key_Return);
    ASSERT_EQ(submissions.size(), 1);
    EXPECT_EQ(submissions.first().first().toString(), "/not-confirmed");
    EXPECT_EQ(bar->address(), "/home/demo");
    EXPECT_FALSE(bar->isEditing());
    QObject::connect(bar, &AddressBar::addressSubmitted, bar, &AddressBar::setAddress);
    bar->beginEditing();
    edit->setText("/accepted");
    QTest::keyClick(edit, Qt::Key_Return);
    EXPECT_EQ(bar->address(), "/accepted");
    bar->beginEditing();
    edit->setText("discard");
    other->setFocus();
    QApplication::processEvents();
    EXPECT_FALSE(bar->isEditing());
    EXPECT_EQ(bar->address(), "/accepted");
    EXPECT_EQ(submissions.size(), 2);
}

TEST(AddressBarTest, WindowShortcutsSelectAllAndCanBeDisabled)
{
    QWidget host;
    auto* layout = new QVBoxLayout(&host);
    auto* bar = new AddressBar(&host);
    auto* other = new LineEdit(&host);
    layout->addWidget(bar);
    layout->addWidget(other);
    bar->setAddress("/a/b");
    showBar(host);
    auto* editor = bar->findChild<LineEdit*>();
    ASSERT_NE(editor, nullptr);
    other->setFocus();
    QTest::keyClick(other, Qt::Key_L, Qt::ControlModifier);
    ASSERT_TRUE(bar->isEditing());
    EXPECT_EQ(editor->selectedText(), "/a/b");
    QTest::keyClick(editor, Qt::Key_Escape);
    other->setFocus();
    QTest::keyClick(other, Qt::Key_D, Qt::AltModifier);
    EXPECT_TRUE(bar->isEditing());
    bar->cancelEditing();
    bar->setShortcutsEnabled(false);
    other->setFocus();
    QTest::keyClick(other, Qt::Key_L, Qt::ControlModifier);
    EXPECT_FALSE(bar->isEditing());
    bar->setEnabled(false);
    bar->beginEditing();
    EXPECT_FALSE(bar->isEditing());
}

TEST(AddressBarTest, AncestorsChildrenAndOverflowPreserveOriginalIndexes)
{
    for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        QWidget host;
        AddressBar bar(&host);
        bar.setLayoutDirection(direction);
        bar.setAddress("Home/Projects/Fluent/Controls/Navigation");
        bar.resize(620, bar.sizeHint().height());
        host.setMinimumHeight(100);
        showBar(host, 650);
        auto* trail = bar.findChild<Breadcrumb*>();
        ASSERT_NE(trail, nullptr);
        QSignalSpy activated(&bar, &AddressBar::segmentActivated);
        QSignalSpy child(&bar, &AddressBar::childActivated);
        QObject::connect(&bar, &AddressBar::childrenRequested, &bar, [&bar](int index) {
            bar.setChildItems(index, {"Alpha", "Beta"});
        });
        QTest::mouseClick(trail, Qt::LeftButton, {}, trail->itemGeometry(1).center());
        ASSERT_EQ(activated.size(), 1);
        EXPECT_EQ(activated.first().first().toInt(), 1);
        QTest::mouseClick(trail, Qt::LeftButton, {}, trail->separatorGeometry(1).center());
        auto* menu = bar.findChild<FluentMenu*>();
        ASSERT_TRUE(menu && menu->isVisible());
        ASSERT_EQ(menu->actions().size(), 2);
        menu->actions().last()->trigger();
        menu->close();
        ASSERT_EQ(child.size(), 1);
        EXPECT_EQ(child.first().at(0).toInt(), 1);
        EXPECT_EQ(child.first().at(1).toString(), "Beta");
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        bar.resize(165, bar.height());
        QApplication::processEvents();
        const auto hidden = trail->hiddenItemIndexes();
        ASSERT_FALSE(hidden.isEmpty());
        QTest::mouseClick(trail, Qt::LeftButton, {}, trail->overflowGeometry().center());
        menu = bar.findChild<FluentMenu*>();
        ASSERT_TRUE(menu && menu->isVisible());
        ASSERT_EQ(menu->actions().size(), hidden.size());
        menu->actions().first()->trigger();
        EXPECT_EQ(activated.last().first().toInt(), hidden.front());
        bar.setAddress("Another");
        EXPECT_TRUE(bar.childItems(1).isEmpty());
        EXPECT_FALSE(menu->isVisible());
    }
}

TEST(AddressBarTest, ReplacingTheLocationOnEditCompletionCancelsTheOldRequest)
{
    AddressBar bar;
    bar.setAddress("Home");
    showBar(bar);
    QSignalSpy submissions(&bar, &AddressBar::addressSubmitted);
    QObject::connect(&bar, &AddressBar::editingChanged, &bar, [&](bool editing) {
        if (!editing)
            bar.setAddress("Replacement");
    });
    bar.beginEditing();
    auto* editor = bar.findChild<LineEdit*>();
    ASSERT_NE(editor, nullptr);
    editor->setText("Old draft");
    QTest::keyClick(editor, Qt::Key_Return);
    EXPECT_EQ(bar.address(), "Replacement");
    EXPECT_FALSE(bar.isEditing());
    EXPECT_TRUE(submissions.isEmpty());
}

TEST(AddressBarTest, RefreshingAnOpenChildListInvalidatesOnlyItsOwnMenu)
{
    AddressBar bar;
    bar.setAddress("Home/Projects");
    bar.setChildItems(0, {"Projects", "Old"});
    showBar(bar);
    auto* trail = bar.findChild<Breadcrumb*>();
    ASSERT_NE(trail, nullptr);
    QSignalSpy activated(&bar, &AddressBar::childActivated);
    QTest::mouseClick(trail, Qt::LeftButton, {}, trail->separatorGeometry(0).center());
    auto* menu = bar.findChild<FluentMenu*>();
    ASSERT_TRUE(menu && menu->isVisible());
    QPointer<QAction> stale = menu->actions().last();
    bar.setChildItems(1, {"Reports"});
    bar.setChildItems(0, {"Projects", "Old"});
    EXPECT_TRUE(menu->isVisible());
    bar.setChildItems(0, {"Projects", "New"});
    EXPECT_FALSE(menu->isVisible());
    if (stale)
        stale->trigger();
    EXPECT_TRUE(activated.isEmpty());
}

TEST(AddressBarTest, NavigationCallbacksMayReplaceOrDestroyTheBar)
{
    QPointer<AddressBar> bar = new AddressBar;
    bar->setAddress("Home/Projects");
    showBar(*bar);
    auto* trail = bar->findChild<Breadcrumb*>();
    ASSERT_NE(trail, nullptr);
    QObject::connect(bar, &AddressBar::childrenRequested, bar, [bar](int) { bar->setAddress("Next"); });
    QTest::mouseClick(trail, Qt::LeftButton, {}, trail->separatorGeometry(0).center());
    EXPECT_EQ(bar->address(), "Next");
    EXPECT_FALSE(bar->findChild<FluentMenu*>());
    QObject::connect(bar, &AddressBar::addressChanged, bar, [bar] { delete bar.data(); });
    bar->setAddress("/gone");
    EXPECT_TRUE(bar.isNull());
}
