#include <gtest/gtest.h>
#include <QApplication>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QVBoxLayout>
#include "QtTestEnvironment.h"
#include "components/basicinput/Button.h"
#include "components/navigation/AddressBar.h"
#include "components/navigation/Breadcrumb.h"
#include "components/collections/ListView.h"
#include "components/layout/Field.h"
#include "components/textfields/LineEdit.h"
#include <QEvent>
#include <QScrollBar>

namespace {
using fluent::navigation::AddressBar;
using fluent::navigation::Breadcrumb;
using fluent::collections::ListView;
using fluent::textfields::LineEdit;

QWidget* findAddressBarPopup(const AddressBar& bar)
{
    return bar.findChild<QWidget*>(QStringLiteral("fluentAddressBarPopup"));
}

ListView* findAddressBarPopupList(const AddressBar& bar)
{
    return bar.findChild<ListView*>(QStringLiteral("fluentAddressBarPopupList"));
}

void triggerPopupRow(ListView* list, int row)
{
    ASSERT_NE(list, nullptr);
    ASSERT_NE(list->model(), nullptr);
    ASSERT_GE(row, 0);
    ASSERT_LT(row, list->model()->rowCount());
    const QModelIndex idx = list->model()->index(row, 0);
    list->scrollTo(idx);
    QApplication::processEvents();
    const QRect rect = static_cast<const QAbstractItemView*>(list)->visualRect(idx);
    ASSERT_FALSE(rect.isEmpty());
    QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, rect.center());
}

void showBar(QWidget& bar, int width = 500)
{
    bar.resize(width, bar.sizeHint().height());
    ASSERT_TRUE(tests::support::showAndFocusWidget(&bar));
}

class RefreshOnHide final : public QObject {
public:
    RefreshOnHide(AddressBar& bar, int segment) : m_bar(bar), m_segment(segment) {}

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Hide)
            m_bar.setChildItems(m_segment, {"Projects", "New"});
        return false;
    }

private:
    AddressBar& m_bar;
    const int m_segment;
};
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
        auto* popup = findAddressBarPopup(bar);
        auto* list = findAddressBarPopupList(bar);
        ASSERT_TRUE(popup && popup->isVisible() && list && list->model());
        ASSERT_EQ(list->model()->rowCount(), 2);
        triggerPopupRow(list, 1);
        ASSERT_EQ(child.size(), 1);
        EXPECT_EQ(child.first().at(0).toInt(), 1);
        EXPECT_EQ(child.first().at(1).toString(), "Beta");
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        bar.resize(165, bar.height());
        QApplication::processEvents();
        const auto hidden = trail->hiddenItemIndexes();
        ASSERT_FALSE(hidden.isEmpty());
        QTest::mouseClick(trail, Qt::LeftButton, {}, trail->overflowGeometry().center());
        popup = findAddressBarPopup(bar);
        list = findAddressBarPopupList(bar);
        ASSERT_TRUE(popup && popup->isVisible() && list && list->model());
        ASSERT_EQ(list->model()->rowCount(), hidden.size());
        QPointer<QWidget> popupGuard(popup);
        triggerPopupRow(list, 0);
        EXPECT_EQ(activated.last().first().toInt(), hidden.front());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        bar.setAddress("Another");
        EXPECT_TRUE(bar.childItems(1).isEmpty());
        EXPECT_FALSE(popupGuard && popupGuard->isVisible());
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
    auto* popup = findAddressBarPopup(bar);
    auto* list = findAddressBarPopupList(bar);
    ASSERT_TRUE(popup && popup->isVisible() && list && list->model());
    QPointer<QWidget> popupGuard(popup);
    QPointer<ListView> staleList(list);
    const auto staleItem = list->model()->index(1, 0);
    ASSERT_EQ(staleItem.data().toString(), "Old");
    bar.setChildItems(1, {"Reports"});
    bar.setChildItems(0, {"Projects", "Old"});
    EXPECT_TRUE(popupGuard && popupGuard->isVisible());
    bar.setChildItems(0, {"Projects", "New"});
    EXPECT_FALSE(popupGuard && popupGuard->isVisible());
    if (staleList)
        emit staleList->clicked(staleItem);
    EXPECT_TRUE(activated.isEmpty());
}

TEST(AddressBarTest, RefreshDuringClickDismissalRejectsOnlyReplacedChoices)
{
    for (int refreshedSegment : {0, 1}) {
        SCOPED_TRACE(refreshedSegment);
        AddressBar bar;
        bar.setAddress("Home/Projects");
        bar.setChildItems(0, {"Projects", "Old"});
        showBar(bar);
        auto* trail = bar.findChild<Breadcrumb*>();
        ASSERT_NE(trail, nullptr);
        QSignalSpy activated(&bar, &AddressBar::childActivated);
        QTest::mouseClick(trail, Qt::LeftButton, {}, trail->separatorGeometry(0).center());
        auto* popup = findAddressBarPopup(bar);
        ASSERT_TRUE(popup && popup->isVisible());
        RefreshOnHide refresh(bar, refreshedSegment);
        popup->installEventFilter(&refresh);
        triggerPopupRow(findAddressBarPopupList(bar), 1);
        ASSERT_EQ(bar.childItems(refreshedSegment).last(), "New");
        ASSERT_EQ(activated.size(), refreshedSegment == 0 ? 0 : 1);
        if (refreshedSegment == 1)
            EXPECT_EQ(activated.first().at(1).toString(), "Old");

        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QTest::mouseClick(trail, Qt::LeftButton, {}, trail->separatorGeometry(0).center());
        triggerPopupRow(findAddressBarPopupList(bar), 1);
        ASSERT_EQ(activated.size(), refreshedSegment == 0 ? 1 : 2);
        EXPECT_EQ(activated.last().at(1).toString(), bar.childItems(0).last());
    }
}

TEST(AddressBarTest, HidingOrDisablingOwnerDismissesChoicesWithoutNavigating)
{
    for (bool hide : {true, false}) {
        SCOPED_TRACE(hide);
        AddressBar bar;
        bar.setAddress("Home/Projects");
        bar.setChildItems(0, {"Projects", "Recent"});
        showBar(bar);
        auto* trail = bar.findChild<Breadcrumb*>();
        ASSERT_NE(trail, nullptr);
        QSignalSpy activated(&bar, &AddressBar::childActivated);
        QTest::mouseClick(trail, Qt::LeftButton, {}, trail->separatorGeometry(0).center());
        QPointer<QWidget> popup(findAddressBarPopup(bar));
        ASSERT_TRUE(popup && popup->isVisible());
        if (hide)
            bar.hide();
        else
            bar.setEnabled(false);
        EXPECT_FALSE(popup && popup->isVisible());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        EXPECT_FALSE(popup);
        EXPECT_TRUE(activated.isEmpty());
    }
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
    EXPECT_FALSE(findAddressBarPopup(*bar));
    QObject::connect(bar, &AddressBar::addressChanged, bar, [bar] { delete bar.data(); });
    bar->setAddress("/gone");
    EXPECT_TRUE(bar.isNull());
}

TEST(AddressBarTest, LeadingOverflowHoverFeedbackAndScrollableBoundedPopup)
{
    QWidget host;
    AddressBar bar(&host);
    bar.setAddress("Workspace/Documents/Reports/2026/Quarterly/Q4");
    bar.resize(210, bar.sizeHint().height());
    host.setMinimumHeight(100);
    host.resize(240, 100);
    showBar(host, 240);
    auto* trail = bar.findChild<Breadcrumb*>();
    ASSERT_NE(trail, nullptr);
    EXPECT_EQ(trail->overflowMode(), Breadcrumb::OverflowMode::Beginning);
    EXPECT_FALSE(trail->hiddenItemIndexes().isEmpty());
    EXPECT_TRUE(trail->hiddenItemIndexes().contains(0));

    // Clicking the '>' immediately after '...' opens the hidden-segments popup and clears on Escape.
    const QRect afterOverflowSep = trail->separatorGeometry(0);
    ASSERT_FALSE(afterOverflowSep.isEmpty());
    QTest::mouseClick(trail, Qt::LeftButton, {}, afterOverflowSep.center());
    auto* overflowPopup = findAddressBarPopup(bar);
    auto* overflowList = findAddressBarPopupList(bar);
    ASSERT_TRUE(overflowPopup && overflowPopup->isVisible() && overflowList && overflowList->model());
    EXPECT_EQ(overflowList->model()->rowCount(), trail->hiddenItemIndexes().size());
    QTest::keyClick(overflowList, Qt::Key_Escape);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_FALSE(findAddressBarPopup(bar));

    bar.resize(620, bar.sizeHint().height());
    host.resize(650, 100);
    QApplication::processEvents();
    EXPECT_TRUE(trail->hiddenItemIndexes().isEmpty());

    // Route moves through Qt without waiting for asynchronous system cursor warps.
    // zh_CN: 经窗口分发移动事件，避免系统光标异步移动时截图早于悬停反馈。
    ASSERT_NE(host.windowHandle(), nullptr);
    const auto hoverAt = [&](const QPoint& point) {
        QTest::mouseMove(host.windowHandle(), trail->mapTo(&host, point));
        return trail->grab().toImage();
    };
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        SCOPED_TRACE(theme);
        bar.setProperty("fluentThemeOverride", static_cast<int>(theme));
        bar.onThemeUpdated();
        trail->onThemeUpdated();
        QApplication::processEvents();
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(trail, &leave);
        const QImage idle = trail->grab().toImage();
        const QPoint segPoint = trail->itemGeometry(1).center();
        const QPoint sepPoint = trail->separatorGeometry(1).center();
        const QPoint lastSegPoint = trail->itemGeometry(5).center();
        const QImage hoverSeg = hoverAt(segPoint);
        EXPECT_NE(hoverSeg, idle);
        const QImage hoverSep = hoverAt(sepPoint);
        EXPECT_NE(hoverSep, idle);
        EXPECT_NE(hoverSep, hoverSeg);
        const QImage hoverLast = hoverAt(lastSegPoint);
        EXPECT_NE(hoverLast, idle);
        EXPECT_NE(hoverLast, hoverSep);
    }

    QStringList many;
    many.append(QString(120, QLatin1Char('A')));
    for (int i = 1; i < 30; ++i)
        many.append(QStringLiteral("Folder_%1").arg(i));
    bar.setChildItems(1, many);
    QSignalSpy child(&bar, &AddressBar::childActivated);
    QTest::mouseClick(trail, Qt::LeftButton, {}, trail->separatorGeometry(1).center());
    auto* popup = findAddressBarPopup(bar);
    auto* list = findAddressBarPopupList(bar);
    ASSERT_TRUE(popup && popup->isVisible() && list);
    QApplication::processEvents();
    const int shadow = popup->layout() ? popup->layout()->contentsMargins().left() - 4 : 0;
    EXPECT_LE(popup->width(), 280 + shadow * 2 + 2);
    EXPECT_LE(popup->height(), 340 + shadow * 2 + 2);
    EXPECT_GT(list->verticalScrollBar()->maximum(), 0);
    QTest::keyClick(list, Qt::Key_Down);
    QTest::keyClick(list, Qt::Key_Return);
    ASSERT_EQ(child.size(), 1);
    EXPECT_EQ(child.first().at(1).toString(), many.first());
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    // Trailing more button opens the last segment's children and resets its pressed state on close.
    bar.setChildItems(5, {QStringLiteral("SubA"), QStringLiteral("SubB")});
    fluent::basicinput::Button* moreButton = nullptr;
    for (auto* candidate : bar.findChildren<fluent::basicinput::Button*>()) {
        if (candidate->objectName() != QStringLiteral("fluentLineEditClearButton")) {
            moreButton = candidate;
            break;
        }
    }
    ASSERT_TRUE(moreButton && moreButton->isVisible());
    QTest::mouseClick(moreButton, Qt::LeftButton);
    auto* morePopup = findAddressBarPopup(bar);
    auto* moreList = findAddressBarPopupList(bar);
    ASSERT_TRUE(morePopup && morePopup->isVisible() && moreList && moreList->model());
    EXPECT_EQ(moreList->model()->rowCount(), 2);
    EXPECT_EQ(moreList->verticalScrollBar()->maximum(), 0);
    EXPECT_EQ(moreButton->interactionState(), fluent::basicinput::Button::Pressed);
    QTest::keyClick(moreList, Qt::Key_Escape);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_EQ(moreButton->interactionState(), fluent::basicinput::Button::Rest);
}
