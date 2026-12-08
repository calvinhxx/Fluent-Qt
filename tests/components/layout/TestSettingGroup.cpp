#include <gtest/gtest.h>

#include <QAccessible>
#include <QApplication>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QVBoxLayout>
#include <QWidget>

#include "components/basicinput/ToggleSwitch.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/WidgetOwnership.h"
#include "components/layout/Expander.h"
#include "components/layout/SettingCard.h"
#include "components/layout/SettingGroup.h"
#include "components/textfields/Label.h"
#include "design/Typography.h"

using fluent::WidgetOwnership;
using fluent::basicinput::ToggleSwitch;
using fluent::layout::Expander;
using fluent::layout::SettingCard;
using fluent::layout::SettingGroup;
using fluent::textfields::Label;

namespace {

class SettingGroupTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        oldTheme = fluent::FluentElement::currentTheme();
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }

    void TearDown() override { fluent::FluentElement::setTheme(oldTheme); }

    fluent::FluentElement::Theme oldTheme = fluent::FluentElement::Light;
};

} // namespace

TEST_F(SettingGroupTest, Contract_DefaultsSpacingNormalizationAndHeaderVisibility)
{
    SettingGroup group;
    EXPECT_TRUE(group.title().isEmpty());
    EXPECT_TRUE(group.description().isEmpty());
    EXPECT_EQ(group.cardSpacing(), 4);
    EXPECT_EQ(group.count(), 0);
    EXPECT_EQ(group.cardAt(0), nullptr);

    auto* header = group.findChild<QWidget*>(QStringLiteral("fluentSettingGroupHeader"));
    auto* titleLabel = group.findChild<Label*>(QStringLiteral("fluentSettingGroupTitle"));
    auto* descLabel = group.findChild<Label*>(QStringLiteral("fluentSettingGroupDescription"));
    ASSERT_NE(header, nullptr);
    ASSERT_NE(titleLabel, nullptr);
    ASSERT_NE(descLabel, nullptr);
    EXPECT_TRUE(header->isHidden());

    QSignalSpy titleSpy(&group, &SettingGroup::titleChanged);
    QSignalSpy descSpy(&group, &SettingGroup::descriptionChanged);
    QSignalSpy spacingSpy(&group, &SettingGroup::cardSpacingChanged);

    group.setTitle(QStringLiteral("Appearance"));
    group.setTitle(QStringLiteral("Appearance"));
    EXPECT_EQ(titleSpy.count(), 1);
    EXPECT_FALSE(header->isHidden());
    EXPECT_FALSE(titleLabel->isHidden());
    EXPECT_TRUE(descLabel->isHidden());

    group.setDescription(QStringLiteral("Control theme and animation choices."));
    group.setDescription(QStringLiteral("Control theme and animation choices."));
    EXPECT_EQ(descSpy.count(), 1);
    EXPECT_FALSE(descLabel->isHidden());

    group.setTitle(QString());
    EXPECT_TRUE(titleLabel->isHidden());
    EXPECT_FALSE(header->isHidden());
    group.setDescription(QString());
    EXPECT_TRUE(header->isHidden());

    group.setCardSpacing(-12);
    EXPECT_EQ(group.cardSpacing(), 0);
    group.setCardSpacing(0);
    EXPECT_EQ(spacingSpy.count(), 1);
    group.setCardSpacing(8);
    EXPECT_EQ(group.cardSpacing(), 8);
}

TEST_F(SettingGroupTest, Contract_CardOwnershipLifecycleAndValidation)
{
    QWidget originalParent;
    QPointer<SettingCard> borrowed = new SettingCard(Typography::Icons::Brush, QStringLiteral("Borrowed"));
    QPointer<SettingCard> owned = new SettingCard(Typography::Icons::Settings, QStringLiteral("Owned"));
    QPointer<SettingCard> reparented = new SettingCard(Typography::Icons::Wifi, QStringLiteral("Reparented"), QString(),
        &originalParent);

    {
        SettingGroup group(QStringLiteral("General"));
        EXPECT_FALSE(group.addCard(nullptr));
        EXPECT_FALSE(group.addCard(&group));

        QWidget hostAncestor;
        SettingGroup nested(&hostAncestor);
        EXPECT_FALSE(nested.addCard(&hostAncestor));

        QSignalSpy countSpy(&group, &SettingGroup::countChanged);
        QSignalSpy addedSpy(&group, &SettingGroup::cardAdded);
        QSignalSpy removedSpy(&group, &SettingGroup::cardRemoved);

        EXPECT_TRUE(group.addCard(borrowed.data()));
        EXPECT_FALSE(group.addCard(borrowed.data()));
        EXPECT_TRUE(group.insertCard(99, owned.data(), WidgetOwnership::Owned));
        EXPECT_TRUE(group.insertCard(-5, reparented.data(), WidgetOwnership::Reparented));

        EXPECT_EQ(group.count(), 3);
        EXPECT_EQ(group.cardAt(0), reparented.data());
        EXPECT_EQ(group.cardAt(1), borrowed.data());
        EXPECT_EQ(group.cardAt(2), owned.data());
        EXPECT_EQ(group.indexOf(owned.data()), 2);
        EXPECT_EQ(group.cardOwnershipAt(2), WidgetOwnership::Owned);
        EXPECT_EQ(countSpy.count(), 3);
        EXPECT_EQ(addedSpy.count(), 3);

        QWidget* taken = group.takeCard(2);
        EXPECT_EQ(taken, owned.data());
        ASSERT_FALSE(owned.isNull());
        EXPECT_EQ(owned->parentWidget(), nullptr);
        EXPECT_EQ(group.count(), 2);
        EXPECT_EQ(removedSpy.count(), 1);

        EXPECT_TRUE(group.addCard(owned.data(), WidgetOwnership::Owned));
        EXPECT_TRUE(group.releaseCard(2));
        EXPECT_TRUE(owned.isNull());
        EXPECT_EQ(group.count(), 2);

        owned = new SettingCard(Typography::Icons::Shield, QStringLiteral("Deleted externally"));
        EXPECT_TRUE(group.addCard(owned.data(), WidgetOwnership::Borrowed));
        EXPECT_EQ(group.count(), 3);
        delete owned.data();
        EXPECT_EQ(group.count(), 2);

        group.clearCards();
        EXPECT_EQ(group.count(), 0);
        ASSERT_FALSE(borrowed.isNull());
        ASSERT_FALSE(reparented.isNull());
        EXPECT_EQ(borrowed->parentWidget(), nullptr);
        EXPECT_EQ(reparented->parentWidget(), &originalParent);

        owned = new SettingCard(Typography::Icons::Sync, QStringLiteral("Owned on destruction"));
        EXPECT_TRUE(group.addCard(borrowed.data(), WidgetOwnership::Borrowed));
        EXPECT_TRUE(group.addCard(reparented.data(), WidgetOwnership::Reparented));
        EXPECT_TRUE(group.addCard(owned.data(), WidgetOwnership::Owned));
    }

    EXPECT_TRUE(owned.isNull());
    ASSERT_FALSE(borrowed.isNull());
    EXPECT_EQ(borrowed->parentWidget(), nullptr);
    delete borrowed.data();

    ASSERT_FALSE(reparented.isNull());
    EXPECT_EQ(reparented->parentWidget(), &originalParent);
}

TEST_F(SettingGroupTest, MovingAChildRelinquishesPreviousOwnership)
{
    SettingGroup first;
    SettingGroup second;
    SettingCard actionHost;
    QWidget externalParent;
    QPointer<QWidget> child = new QWidget;
    ASSERT_TRUE(first.addCard(child, WidgetOwnership::Owned));
    ASSERT_TRUE(second.addCard(child, WidgetOwnership::Owned));
    EXPECT_EQ(first.count(), 0);
    EXPECT_FALSE(first.releaseCard(0));
    ASSERT_EQ(second.cardAt(0), child.data());
    ASSERT_TRUE(actionHost.setActionWidget(child, WidgetOwnership::Borrowed));
    EXPECT_EQ(second.count(), 0);
    EXPECT_EQ(actionHost.actionWidget(), child.data());

    SettingCard nextHost;
    ASSERT_TRUE(nextHost.setActionWidget(child, WidgetOwnership::Owned));
    EXPECT_EQ(actionHost.takeActionWidget(), nullptr);
    EXPECT_EQ(child->parentWidget(), &nextHost);
    child->setParent(&externalParent);
    EXPECT_EQ(nextHost.actionWidget(), nullptr);
    nextHost.releaseActionWidget();
    EXPECT_EQ(child->parentWidget(), &externalParent);
}

TEST_F(SettingGroupTest, Contract_MixedCardsExpanderAndSpacingLayout)
{
    QWidget host;
    host.resize(640, 480);
    auto* root = new QVBoxLayout(&host);
    root->setContentsMargins(16, 16, 16, 16);

    auto* group = new SettingGroup(QStringLiteral("Network & Updates"),
        QStringLiteral("Win11 separated cards spaced by 4px alongside Expander sections."), &host);
    root->addWidget(group);

    auto* wifiCard = new SettingCard(Typography::Icons::Wifi, QStringLiteral("Wi-Fi connection"));
    wifiCard->setActionWidget(new ToggleSwitch(wifiCard), WidgetOwnership::Owned);

    auto* proxyExpander = new Expander;
    proxyExpander->setHeaderText(QStringLiteral("Manual proxy setup"));
    auto* body = new QWidget;
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(16, 12, 16, 12);
    auto* note = new Label(QStringLiteral("Configure SOCKS or HTTP proxy addresses."), body);
    note->setFixedHeight(32);
    bodyLayout->addWidget(note);
    proxyExpander->setContentWidget(body, WidgetOwnership::Owned);

    auto* navCard = new SettingCard(Typography::Icons::Cloud, QStringLiteral("Check for updates"));
    navCard->setClickable(true);

    EXPECT_TRUE(group->addCard(wifiCard, WidgetOwnership::Owned));
    EXPECT_TRUE(group->addCard(proxyExpander, WidgetOwnership::Owned));
    EXPECT_TRUE(group->addCard(navCard, WidgetOwnership::Owned));

    host.show();
    QApplication::processEvents();

    const int gapBefore = proxyExpander->geometry().y() - (wifiCard->geometry().bottom() + 1);
    EXPECT_EQ(gapBefore, 4);

    group->setCardSpacing(8);
    QApplication::processEvents();
    const int gapAfter = proxyExpander->geometry().y() - (wifiCard->geometry().bottom() + 1);
    EXPECT_EQ(gapAfter, 8);

    const int collapsedHeight = group->height();
    proxyExpander->setExpandedAnimated(true, false);
    QApplication::processEvents();
    EXPECT_GT(group->height(), collapsedHeight);
}

TEST_F(SettingGroupTest, Contract_AccessibilityGroupingAndMetadataSync)
{
    SettingGroup group(QStringLiteral("Notifications"), QStringLiteral("Desktop alert preferences"));
    auto* accessible = QAccessible::queryAccessibleInterface(&group);
    ASSERT_NE(accessible, nullptr);
    EXPECT_EQ(accessible->role(), QAccessible::Grouping);
    EXPECT_EQ(group.accessibleName(), QStringLiteral("Notifications"));
    EXPECT_EQ(group.accessibleDescription(), QStringLiteral("Desktop alert preferences"));

    group.setAccessibleName(QStringLiteral("Custom section"));
    group.setTitle(QStringLiteral("Renamed section"));
    EXPECT_EQ(group.accessibleName(), QStringLiteral("Custom section"));
}

TEST_F(SettingGroupTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Interactive visual review";

    QWidget window;
    window.setWindowTitle(QStringLiteral("SettingGroup VisualCheck"));
    window.resize(720, 480);
    auto* layout = new QVBoxLayout(&window);
    layout->setContentsMargins(24, 24, 24, 24);

    auto* group = new SettingGroup(QStringLiteral("Appearance"),
        QStringLiteral("Configure visual density and feedback"), &window);
    auto* first = new SettingCard(Typography::Icons::Brush, QStringLiteral("Theme"),
        QStringLiteral("Select Light or Dark surfaces"));
    first->setActionWidget(new ToggleSwitch(first), WidgetOwnership::Owned);
    auto* second = new SettingCard(Typography::Icons::Settings, QStringLiteral("Advanced settings"));
    second->setClickable(true);
    group->addCard(first, WidgetOwnership::Owned);
    group->addCard(second, WidgetOwnership::Owned);
    layout->addWidget(group);
    layout->addStretch(1);

    window.show();
    qApp->exec();
}
