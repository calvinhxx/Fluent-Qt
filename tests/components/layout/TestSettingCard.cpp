#include <gtest/gtest.h>

#include <QAccessible>
#include <QAccessibleWidget>
#include <QApplication>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QSignalSpy>
#include <QTest>
#include <QVBoxLayout>
#include <QWidget>

#include "components/basicinput/Button.h"
#include "components/basicinput/ComboBox.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/FontIcon.h"
#include "components/foundation/WidgetOwnership.h"
#include "components/layout/SettingCard.h"
#include "components/textfields/Label.h"
#include "design/Typography.h"

using fluent::WidgetOwnership;
using fluent::basicinput::Button;
using fluent::basicinput::ToggleSwitch;
using fluent::layout::SettingCard;
using fluent::textfields::Label;

namespace {

class FocusProxyHost final : public QWidget {
public:
    explicit FocusProxyHost(QWidget* parent = nullptr) : QWidget(parent)
    {
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        innerButton = new Button(QStringLiteral("Run"), this);
        layout->addWidget(innerButton);
        setFocusProxy(innerButton);
    }

    Button* innerButton = nullptr;
};

QImage renderCard(SettingCard& card, const QSize& size)
{
    card.resize(size);
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    card.render(&image);
    return image;
}

bool imagesDiffer(const QImage& left, const QImage& right)
{
    if (left.size() != right.size())
        return true;
    for (int y = 0; y < left.height(); ++y) {
        for (int x = 0; x < left.width(); ++x) {
            if (left.pixel(x, y) != right.pixel(x, y))
                return true;
        }
    }
    return false;
}

class SettingCardTest : public ::testing::Test {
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

TEST_F(SettingCardTest, Contract_DefaultsAndIdempotentSetters)
{
    SettingCard card;
    EXPECT_TRUE(card.iconGlyph().isEmpty());
    EXPECT_TRUE(card.iconFontFamily().isEmpty());
    EXPECT_TRUE(card.title().isEmpty());
    EXPECT_TRUE(card.description().isEmpty());
    EXPECT_FALSE(card.isClickable());
    EXPECT_EQ(card.actionIconGlyph(), Typography::Icons::ChevronRight);
    EXPECT_EQ(card.layoutMode(), SettingCard::LayoutMode::Automatic);
    EXPECT_EQ(card.stackThreshold(), 520);
    EXPECT_FALSE(card.isStacked());
    EXPECT_EQ(card.actionWidget(), nullptr);
    EXPECT_EQ(card.actionOwnership(), WidgetOwnership::Borrowed);

    QSignalSpy glyphSpy(&card, &SettingCard::iconGlyphChanged);
    QSignalSpy familySpy(&card, &SettingCard::iconFontFamilyChanged);
    QSignalSpy titleSpy(&card, &SettingCard::titleChanged);
    QSignalSpy descSpy(&card, &SettingCard::descriptionChanged);
    QSignalSpy thresholdSpy(&card, &SettingCard::stackThresholdChanged);
    QSignalSpy modeSpy(&card, &SettingCard::layoutModeChanged);
    QSignalSpy clickableSpy(&card, &SettingCard::clickableChanged);

    card.setIconGlyph(Typography::Icons::Settings);
    card.setIconGlyph(Typography::Icons::Settings);
    EXPECT_EQ(glyphSpy.count(), 1);

    card.setIconFontFamily(QStringLiteral("CustomIconFont"));
    card.setIconFontFamily(QStringLiteral("CustomIconFont"));
    EXPECT_EQ(familySpy.count(), 1);
    auto* icon = card.findChild<fluent::FontIcon*>(QStringLiteral("fluentSettingCardIcon"));
    ASSERT_NE(icon, nullptr);
    EXPECT_EQ(icon->fontFamily(), QStringLiteral("CustomIconFont"));

    card.setTitle(QStringLiteral("Theme mode"));
    card.setTitle(QStringLiteral("Theme mode"));
    EXPECT_EQ(titleSpy.count(), 1);

    card.setDescription(QStringLiteral("Choose how pages follow the system palette."));
    card.setDescription(QStringLiteral("Choose how pages follow the system palette."));
    EXPECT_EQ(descSpy.count(), 1);

    card.setStackThreshold(-50);
    EXPECT_EQ(card.stackThreshold(), 0);
    card.setStackThreshold(0);
    EXPECT_EQ(thresholdSpy.count(), 1);

    card.setLayoutMode(SettingCard::LayoutMode::Inline);
    card.setLayoutMode(SettingCard::LayoutMode::Inline);
    EXPECT_EQ(modeSpy.count(), 1);

    card.setClickable(true);
    card.setClickable(true);
    EXPECT_EQ(clickableSpy.count(), 1);
}

TEST_F(SettingCardTest, Contract_TextFormatAppliesToBothLabelsWithoutChangingTheSource)
{
    SettingCard card;
    auto* title = card.findChild<Label*>(QStringLiteral("fluentSettingCardTitle"));
    auto* description = card.findChild<Label*>(QStringLiteral("fluentSettingCardDescription"));
    ASSERT_NE(title, nullptr);
    ASSERT_NE(description, nullptr);
    EXPECT_EQ(card.textFormat(), Qt::AutoText);
    int changes = 0;
    QObject::connect(&card, &SettingCard::textFormatChanged, &card, [&](Qt::TextFormat format) {
        ++changes;
        EXPECT_EQ(title->textFormat(), format);
        EXPECT_EQ(description->textFormat(), format);
    });
    card.setTitle(QStringLiteral("<b>Title</b>"));
    card.setTextFormat(Qt::PlainText);
    card.setTextFormat(Qt::PlainText);
    card.setDescription(QStringLiteral("<i>Literal markup</i>"));
    EXPECT_EQ(changes, 1);
    EXPECT_EQ(card.textFormat(), Qt::PlainText);
    EXPECT_EQ(title->text(), card.title());
    EXPECT_EQ(description->text(), card.description());
    EXPECT_EQ(description->textFormat(), Qt::PlainText);
    card.setTextFormat(Qt::AutoText);
    EXPECT_EQ(changes, 2);
}

TEST_F(SettingCardTest, Contract_EmptyIconAndDescriptionAlignFlushLeft)
{
    SettingCard card(QString(), QStringLiteral("Title only"));
    card.resize(480, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    auto* icon = card.findChild<fluent::FontIcon*>(QStringLiteral("fluentSettingCardIcon"));
    auto* textColumn = card.findChild<QWidget*>(QStringLiteral("fluentSettingCardTextColumn"));
    auto* descLabel = card.findChild<QWidget*>(QStringLiteral("fluentSettingCardDescription"));
    ASSERT_NE(icon, nullptr);
    ASSERT_NE(textColumn, nullptr);
    ASSERT_NE(descLabel, nullptr);

    EXPECT_TRUE(icon->isHidden());
    EXPECT_TRUE(descLabel->isHidden());
    EXPECT_EQ(textColumn->geometry().x(), 20);
    const int compactMinHeight = card.minimumHeight();

    card.setIconGlyph(Typography::Icons::Settings);
    card.setDescription(QStringLiteral("Detailed caption"));
    QApplication::processEvents();
    EXPECT_TRUE(icon->isVisible());
    EXPECT_TRUE(descLabel->isVisible());
    EXPECT_GT(textColumn->geometry().x(), 20);
    EXPECT_GT(card.minimumHeight(), compactMinHeight);
}

TEST_F(SettingCardTest, Contract_ActionWidgetOwnershipAndSafety)
{
    QWidget originalParent;
    QPointer<ToggleSwitch> borrowed = new ToggleSwitch;
    QPointer<Button> owned = new Button(QStringLiteral("Owned"));
    QPointer<Button> reparented = new Button(QStringLiteral("Reparented"), &originalParent);

    {
        SettingCard card(Typography::Icons::Settings, QStringLiteral("Setting"));
        EXPECT_FALSE(card.setActionWidget(&card, WidgetOwnership::Borrowed));

        QWidget hostAncestor;
        SettingCard nested(&hostAncestor);
        EXPECT_FALSE(nested.setActionWidget(&hostAncestor, WidgetOwnership::Borrowed));

        QSignalSpy actionSpy(&card, &SettingCard::actionWidgetChanged);
        QSignalSpy ownerSpy(&card, &SettingCard::actionOwnershipChanged);

        EXPECT_TRUE(card.setActionWidget(borrowed.data(), WidgetOwnership::Borrowed));
        EXPECT_EQ(card.actionWidget(), borrowed.data());
        EXPECT_EQ(card.actionOwnership(), WidgetOwnership::Borrowed);
        EXPECT_EQ(actionSpy.count(), 1);

        EXPECT_TRUE(card.setActionWidget(borrowed.data(), WidgetOwnership::Reparented));
        EXPECT_EQ(card.actionOwnership(), WidgetOwnership::Reparented);
        EXPECT_EQ(ownerSpy.count(), 1);
        EXPECT_TRUE(card.setActionWidget(borrowed.data(), WidgetOwnership::Borrowed));

        card.releaseActionWidget();
        EXPECT_EQ(card.actionWidget(), nullptr);
        ASSERT_FALSE(borrowed.isNull());
        EXPECT_EQ(borrowed->parentWidget(), nullptr);

        EXPECT_TRUE(card.setActionWidget(owned.data(), WidgetOwnership::Owned));
        QWidget* taken = card.takeActionWidget();
        EXPECT_EQ(taken, owned.data());
        ASSERT_FALSE(owned.isNull());
        EXPECT_EQ(owned->parentWidget(), nullptr);
        EXPECT_EQ(card.actionOwnership(), WidgetOwnership::Borrowed);

        EXPECT_TRUE(card.setActionWidget(owned.data(), WidgetOwnership::Owned));
        card.releaseActionWidget();
        QApplication::processEvents();
        EXPECT_TRUE(owned.isNull());

        EXPECT_TRUE(card.setActionWidget(reparented.data(), WidgetOwnership::Reparented));
        card.releaseActionWidget();
        ASSERT_FALSE(reparented.isNull());
        EXPECT_EQ(reparented->parentWidget(), &originalParent);

        owned = new Button(QStringLiteral("DestroyedWithCard"));
        EXPECT_TRUE(card.setActionWidget(owned.data(), WidgetOwnership::Owned));
        EXPECT_TRUE(card.setActionWidget(reparented.data(), WidgetOwnership::Reparented));
        EXPECT_TRUE(owned.isNull());

        owned = new Button(QStringLiteral("DestroyedExternally"));
        EXPECT_TRUE(card.setActionWidget(owned.data(), WidgetOwnership::Borrowed));
        delete owned.data();
        EXPECT_EQ(card.actionWidget(), nullptr);

        owned = new Button(QStringLiteral("OwnedChild"));
        EXPECT_TRUE(card.setActionWidget(owned.data(), WidgetOwnership::Owned));
    }
    EXPECT_TRUE(owned.isNull());

    {
        SettingCard card;
        EXPECT_TRUE(card.setActionWidget(borrowed.data(), WidgetOwnership::Borrowed));
    }
    ASSERT_FALSE(borrowed.isNull());
    EXPECT_EQ(borrowed->parentWidget(), nullptr);
    delete borrowed.data();

    {
        SettingCard card;
        EXPECT_TRUE(card.setActionWidget(reparented.data(), WidgetOwnership::Reparented));
    }
    ASSERT_FALSE(reparented.isNull());
    EXPECT_EQ(reparented->parentWidget(), &originalParent);
}

TEST_F(SettingCardTest, Contract_ResponsiveStackingAndWrappedActionHeight)
{
    SettingCard emptyCard(Typography::Icons::Info, QStringLiteral("No action"));
    emptyCard.setLayoutMode(SettingCard::LayoutMode::Stacked);
    emptyCard.resize(320, 80);
    EXPECT_FALSE(emptyCard.isStacked());

    SettingCard card(Typography::Icons::Settings, QStringLiteral("Telemetry destination"),
        QStringLiteral("Long wrapped status note shown alongside the card."));
    auto* wrappedStatus = new Label(
        QStringLiteral(
            "Primary workspace telemetry pipeline synced across three regional collectors with automatic retry."),
        &card);
    wrappedStatus->setWordWrap(true);
    card.setActionWidget(wrappedStatus, WidgetOwnership::Owned);

    QSignalSpy stackedSpy(&card, &SettingCard::stackedChanged);
    card.resize(620, 88);
    card.show();
    QApplication::processEvents();
    EXPECT_FALSE(card.isStacked());

    card.resize(360, card.sizeHint().height());
    QApplication::processEvents();
    EXPECT_TRUE(card.isStacked());
    card.resize(360, qMax(card.heightForWidth(360), card.minimumHeight()));
    QApplication::processEvents();
    EXPECT_EQ(stackedSpy.count(), 1);
    EXPECT_GE(wrappedStatus->height(), wrappedStatus->heightForWidth(wrappedStatus->width()));

    card.setLayoutMode(SettingCard::LayoutMode::Inline);
    EXPECT_FALSE(card.isStacked());
    card.setLayoutMode(SettingCard::LayoutMode::Stacked);
    card.resize(700, card.sizeHint().height());
    QApplication::processEvents();
    EXPECT_TRUE(card.isStacked());
    card.setLayoutMode(SettingCard::LayoutMode::Automatic);
    EXPECT_FALSE(card.isStacked());
}

TEST_F(SettingCardTest, Contract_ClickableNavigationKeyboardFocusAndChildIsolation)
{
    SettingCard card(Typography::Icons::Link, QStringLiteral("Open workspace logs"));
    auto* summary = new Label(QStringLiteral("Ready"), &card);
    card.setActionWidget(summary, WidgetOwnership::Owned);
    card.resize(440, 68);
    card.show();
    QApplication::processEvents();

    auto* chevron = card.findChild<fluent::FontIcon*>(QStringLiteral("fluentSettingCardChevron"));
    ASSERT_NE(chevron, nullptr);
    EXPECT_TRUE(chevron->isHidden());
    EXPECT_EQ(card.focusPolicy(), Qt::NoFocus);

    QSignalSpy clickedSpy(&card, &SettingCard::clicked);
    QTest::mouseClick(&card, Qt::LeftButton, Qt::NoModifier, QPoint(12, 12));
    QTest::keyClick(&card, Qt::Key_Return);
    EXPECT_EQ(clickedSpy.count(), 0);

    card.setClickable(true);
    QApplication::processEvents();
    EXPECT_TRUE(chevron->isVisible());
    EXPECT_EQ(card.focusPolicy(), Qt::StrongFocus);
    EXPECT_EQ(card.cursor().shape(), Qt::PointingHandCursor);

    QTest::mouseClick(&card, Qt::LeftButton, Qt::NoModifier, QPoint(24, card.height() / 2));
    EXPECT_EQ(clickedSpy.count(), 1);

    // Non-interactive summary label passes click through to the clickable card.
    const QPoint summaryCenter = summary->mapTo(&card, summary->rect().center());
    QTest::mouseClick(&card, Qt::LeftButton, Qt::NoModifier, summaryCenter);
    EXPECT_EQ(clickedSpy.count(), 2);

    // Releasing outside or right-clicking must not fire clicked().
    QTest::mousePress(&card, Qt::LeftButton, Qt::NoModifier, QPoint(24, 24));
    QTest::mouseRelease(&card, Qt::LeftButton, Qt::NoModifier, QPoint(-20, -20));
    QTest::mouseClick(&card, Qt::RightButton, Qt::NoModifier, QPoint(24, 24));
    EXPECT_EQ(clickedSpy.count(), 2);

    // Keyboard activation.
    card.setFocus();
    QTest::keyClick(&card, Qt::Key_Return);
    QTest::keyClick(&card, Qt::Key_Enter);
    QTest::keyClick(&card, Qt::Key_Space);
    EXPECT_EQ(clickedSpy.count(), 5);

    card.setActionIconGlyph(QString());
    QApplication::processEvents();
    EXPECT_TRUE(chevron->isHidden());
    card.setActionIconGlyph(Typography::Icons::Forward);
    QApplication::processEvents();
    EXPECT_TRUE(chevron->isVisible());

    // Interactive child button must consume clicks instead of firing card clicked().
    auto* childButton = new Button(QStringLiteral("Action"));
    QSignalSpy childSpy(childButton, &Button::clicked);
    card.setActionWidget(childButton, WidgetOwnership::Owned);
    QApplication::processEvents();
    QTest::mouseClick(childButton, Qt::LeftButton, Qt::NoModifier, childButton->rect().center());
    EXPECT_EQ(childSpy.count(), 1);
    EXPECT_EQ(clickedSpy.count(), 5);

    card.setEnabled(false);
    card.click();
    EXPECT_EQ(clickedSpy.count(), 5);
    card.setEnabled(true);
    card.click();
    EXPECT_EQ(clickedSpy.count(), 6);

    // Slot destroying the card inside clicked() remains safe.
    QPointer<SettingCard> heapCard = new SettingCard(Typography::Icons::Info, QStringLiteral("Self delete"));
    heapCard->setClickable(true);
    heapCard->resize(320, 68);
    heapCard->show();
    QObject::connect(heapCard, &SettingCard::clicked, heapCard, [heapCard]() { delete heapCard; });
    QTest::mouseClick(heapCard, Qt::LeftButton, Qt::NoModifier, heapCard->rect().center());
    EXPECT_TRUE(heapCard.isNull());
}

TEST_F(SettingCardTest, Contract_ThemeRenderingDistinctAcrossAppearances)
{
    SettingCard card(Typography::Icons::Brush, QStringLiteral("Surface appearance"),
        QStringLiteral("Updates with Light, Dark, and High Contrast tokens."));
    card.setClickable(true);
    card.setAppearance(fluent::layout::Card::Layer);

    fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    card.onThemeUpdated();
    const QImage light = renderCard(card, QSize(420, 72));

    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    card.onThemeUpdated();
    const QImage dark = renderCard(card, QSize(420, 72));

    fluent::FluentElement::setTheme(fluent::FluentElement::HighContrast);
    card.onThemeUpdated();
    const QImage highContrast = renderCard(card, QSize(420, 72));

    EXPECT_TRUE(imagesDiffer(light, dark));
    EXPECT_TRUE(imagesDiffer(dark, highContrast));
}

TEST_F(SettingCardTest, Contract_AccessibilityRoleActionsAndMetadataSync)
{
    SettingCard card(Typography::Icons::Shield, QStringLiteral("Telemetry"),
        QStringLiteral("Send anonymous diagnostics"));
    auto* accessible = QAccessible::queryAccessibleInterface(&card);
    ASSERT_NE(accessible, nullptr);
    EXPECT_EQ(accessible->role(), QAccessible::Grouping);
    EXPECT_EQ(card.accessibleName(), QStringLiteral("Telemetry"));
    EXPECT_EQ(card.accessibleDescription(), QStringLiteral("Send anonymous diagnostics"));

    auto* proxyHost = new FocusProxyHost;
    card.setActionWidget(proxyHost, WidgetOwnership::Owned);
    EXPECT_EQ(proxyHost->accessibleName(), QStringLiteral("Telemetry"));
    EXPECT_EQ(proxyHost->innerButton->accessibleName(), QStringLiteral("Telemetry"));

    card.setClickable(true);
    EXPECT_EQ(accessible->role(), QAccessible::Button);
    EXPECT_TRUE(proxyHost->accessibleName().isEmpty());
    EXPECT_TRUE(proxyHost->innerButton->accessibleName().isEmpty());

    QSignalSpy clickSpy(&card, &SettingCard::clicked);
    ASSERT_NE(accessible->actionInterface(), nullptr);
    EXPECT_TRUE(accessible->actionInterface()->actionNames().contains(QAccessibleActionInterface::pressAction()));
    accessible->actionInterface()->doAction(QAccessibleActionInterface::pressAction());
    EXPECT_EQ(clickSpy.count(), 1);

    card.setClickable(false);
    EXPECT_EQ(accessible->role(), QAccessible::Grouping);
    EXPECT_EQ(proxyHost->accessibleName(), QStringLiteral("Telemetry"));

    card.setAccessibleName(QStringLiteral("Caller name"));
    card.setTitle(QStringLiteral("Updated title"));
    EXPECT_EQ(card.accessibleName(), QStringLiteral("Caller name"));
}

TEST_F(SettingCardTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Interactive visual review";

    QWidget window;
    window.setWindowTitle(QStringLiteral("SettingCard VisualCheck"));
    window.resize(720, 420);
    auto* layout = new QVBoxLayout(&window);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(8);

    auto* toggleCard = new SettingCard(Typography::Icons::Brush, QStringLiteral("Use compact spacing"),
        QStringLiteral("Fits more rows inside dense views."), &window);
    toggleCard->setActionWidget(new ToggleSwitch(toggleCard), WidgetOwnership::Owned);
    layout->addWidget(toggleCard);

    auto* navCard = new SettingCard(Typography::Icons::Accounts, QStringLiteral("Account details"),
        QStringLiteral("Manage profile, recovery keys, and active sessions."), &window);
    navCard->setClickable(true);
    layout->addWidget(navCard);
    layout->addStretch(1);

    window.show();
    qApp->exec();
}
