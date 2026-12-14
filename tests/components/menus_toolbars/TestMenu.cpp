#include <gtest/gtest.h>

#include <QAccessible>
#include <QRegion>
#include <QApplication>
#include <QCursor>
#include <QEnterEvent>
#include <QImage>
#include <QPainter>
#include <QtMath>
#include <QStyle>
#include <QProxyStyle>
#include <QScopeGuard>
#include <QScreen>
#include <QVariantAnimation>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "components/foundation/ThemeRegistry.h"
#include "components/foundation/MotionPolicy.h"
#include "components/menus_toolbars/Menu.h"
#include "compatibility/private/RuntimePlatformCapabilities_p.h"
#include "design/Spacing.h"
#include "design/Typography.h"
#include "QtFontComparison.h"
#include "QtTestEnvironment.h"
#include "compatibility/QtCompat.h"

using fluent::ThemeRegistry;
using fluent::menus_toolbars::FluentMenu;
using fluent::menus_toolbars::FluentMenuItem;

namespace {

class ResetSubmenuOnEnterStyle final : public QProxyStyle {
public:
    explicit ResetSubmenuOnEnterStyle(bool resetOnEnter = true, int closeTimeout = 1000)
        : QProxyStyle(QStringLiteral("Fusion")), m_resetOnEnter(resetOnEnter), m_closeTimeout(closeTimeout)
    {}

    int styleHint(StyleHint hint,
        const QStyleOption* option = nullptr,
        const QWidget* widget = nullptr,
        QStyleHintReturn* data = nullptr) const override
    {
        if (hint == SH_Menu_SubMenuResetWhenReenteringParent)
            return m_resetOnEnter;
        if (hint == SH_Menu_SubMenuSloppyCloseTimeout)
            return m_closeTimeout;
        return QProxyStyle::styleHint(hint, option, widget, data);
    }

private:
    bool m_resetOnEnter;
    int m_closeTimeout;
};

class MenuStyleScope final {
public:
    explicit MenuStyleScope(bool resetOnEnter, int closeTimeout = 1000) : m_previous(QApplication::style())
    {
        // QMenu caches these style hints in its constructor. Keep the original
        // style alive and restore the exact object, including unnamed styles.
        m_previous->setParent(nullptr);
        QApplication::setStyle(new ResetSubmenuOnEnterStyle(resetOnEnter, closeTimeout));
    }

    ~MenuStyleScope() { QApplication::setStyle(m_previous); }

private:
    QStyle* m_previous;
};

class RuntimeCapabilitiesScope final {
public:
    explicit RuntimeCapabilitiesScope(const compatibility::detail::RuntimePlatformCapabilities& capabilities)
        : m_previous(compatibility::detail::runtimePlatformCapabilities())
    {
        compatibility::detail::setRuntimePlatformCapabilities(capabilities);
    }

    ~RuntimeCapabilitiesScope() { compatibility::detail::setRuntimePlatformCapabilities(m_previous); }

private:
    compatibility::detail::RuntimePlatformCapabilities m_previous;
};

QImage renderMenu(FluentMenu& menu, qreal dpr)
{
    QImage image(QSize(qCeil(menu.width() * dpr), qCeil(menu.height() * dpr)), QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    menu.render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
    return image;
}

QRect colorBounds(const QImage& image, const QColor& color)
{
    QRect bounds;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y) == color)
                bounds |= QRect(x, y, 1, 1);
        }
    }
    return bounds;
}

QRect differenceBounds(const QImage& first, const QImage& second)
{
    QRect bounds;
    for (int y = 0; y < first.height(); ++y) {
        for (int x = 0; x < first.width(); ++x) {
            if (first.pixel(x, y) != second.pixel(x, y))
                bounds |= QRect(x, y, 1, 1);
        }
    }
    return bounds;
}

QIcon solidMenuIcon()
{
    QIcon icon;
    for (auto mode : {QIcon::Normal, QIcon::Active, QIcon::Disabled}) {
        QPixmap pixmap(64, 64);
        pixmap.fill(mode == QIcon::Active ? Qt::green : mode == QIcon::Disabled ? Qt::blue : Qt::magenta);
        icon.addPixmap(pixmap, mode);
    }
    return icon;
}

} // namespace

class MenuTest : public ::testing::Test {
protected:
    void TearDown() override
    {
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
        ThemeRegistry::instance().resetToDefaults();
    }
};

TEST_F(MenuTest, FontStylePropertiesNotifyOnlyOnChange)
{
    FluentMenu menu(QStringLiteral("Actions"));
    FluentMenuItem item(QStringLiteral("Open"), &menu);
    QSignalSpy menuSpy(&menu, &FluentMenu::fontStyleChanged);
    QSignalSpy itemSpy(&item, &FluentMenuItem::fontStyleChanged);

    EXPECT_EQ(menu.fontStyle(), Typography::FontRole::Body);
    EXPECT_EQ(item.fontStyle(), Typography::FontRole::Body);

    menu.setFontStyle(Typography::FontRole::BodyStrong);
    item.setFontStyle(Typography::FontRole::Caption);
    EXPECT_EQ(menu.fontStyle(), Typography::FontRole::BodyStrong);
    EXPECT_EQ(item.fontStyle(), Typography::FontRole::Caption);
    EXPECT_EQ(menuSpy.count(), 1);
    EXPECT_EQ(itemSpy.count(), 1);

    menu.setFontStyle(Typography::FontRole::BodyStrong);
    item.setFontStyle(Typography::FontRole::Caption);
    EXPECT_EQ(menuSpy.count(), 1);
    EXPECT_EQ(itemSpy.count(), 1);
    EXPECT_EQ(tests::support::normalizedFontFamilies(menu.font()),
        tests::support::normalizedFontFamilies(menu.themeFont(Typography::FontRole::BodyStrong).toQFont()));
    EXPECT_EQ(tests::support::normalizedFontFamilies(item.font()),
        tests::support::normalizedFontFamilies(item.themeFont(Typography::FontRole::Caption).toQFont()));
}

TEST_F(MenuTest, MenuItemRetainsQActionTriggerSemantics)
{
    FluentMenu menu(QStringLiteral("Actions"));
    auto* item = new FluentMenuItem(QStringLiteral("Open"), &menu);
    menu.addAction(item);
    QSignalSpy triggerSpy(item, &QAction::triggered);

    item->trigger();

    EXPECT_EQ(triggerSpy.count(), 1);
    ASSERT_EQ(menu.actions().size(), 1);
    EXPECT_EQ(menu.actions().constFirst(), item);
}

TEST_F(MenuTest, Contract_AccessibleItemsSurviveReopeningAndActionChanges)
{
#if QT_CONFIG(accessibility)
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    QWidget host;
    host.resize(480, 320);
    host.show();
    host.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));
    FluentMenu menu(QStringLiteral("Columns"), &host);
    QAction* visible = menu.addAction(QStringLiteral("&Visible"));
    visible->setCheckable(true);
    QAction* unavailable = menu.addAction(QStringLiteral("Move earlier"));
    unavailable->setEnabled(false);
    QAction* hidden = menu.addAction(QStringLiteral("Hidden"));
    hidden->setVisible(false);
    FluentMenu nested(QStringLiteral("Order"), &menu);
    menu.addMenu(&nested);
    QAction* leaf = nested.addAction(QStringLiteral("Ascending"));
    QSignalSpy triggered(leaf, &QAction::triggered);
    QAccessible::Id originalItemId = 0;

    for (int opening = 0; opening < 3; ++opening) {
        SCOPED_TRACE(opening);
        host.activateWindow();
        ASSERT_TRUE(QTest::qWaitForWindowActive(&host));
        visible->setChecked(opening % 2 == 0);
        leaf->setText(opening == 0 ? QStringLiteral("Ascending") : QStringLiteral("Descending"));
        menu.popup(QPoint(100, 100));
        ASSERT_TRUE(QTest::qWaitFor([&] { return menu.isVisible(); }));
        QApplication::processEvents();
        auto* root = QAccessible::queryAccessibleInterface(&menu);
        ASSERT_NE(root, nullptr);
        ASSERT_EQ(root->childCount(), 4);
        auto* item = root->child(0);
        ASSERT_NE(item, nullptr);
        EXPECT_EQ(item->role(), QAccessible::MenuItem);
        EXPECT_EQ(item->text(QAccessible::Name), QStringLiteral("Visible"));
        EXPECT_FALSE(item->state().invisible);
        EXPECT_TRUE(item->state().checkable);
        EXPECT_EQ(bool(item->state().checked), visible->isChecked());
        EXPECT_EQ(item->rect(),
            QRect(menu.mapToGlobal(menu.actionGeometry(visible).topLeft()), menu.actionGeometry(visible).size()));
        if (!originalItemId)
            originalItemId = QAccessible::uniqueId(item);
        EXPECT_EQ(QAccessible::uniqueId(item), originalItemId);
        EXPECT_TRUE(root->child(1)->state().disabled);
        EXPECT_TRUE(root->child(2)->state().invisible);

        menu.setActiveAction(nested.menuAction());
        QTest::keyClick(&menu, Qt::Key_Right);
        ASSERT_TRUE(QTest::qWaitFor([&] { return nested.isVisible(); }));
        auto* branch = root->child(3)->child(0);
        ASSERT_NE(branch, nullptr);
        ASSERT_EQ(branch->childCount(), 1);
        EXPECT_EQ(branch->child(0)->text(QAccessible::Name), leaf->text());
        EXPECT_FALSE(branch->child(0)->state().invisible);
        QTest::keyClick(&nested, Qt::Key_Escape);
        EXPECT_TRUE(branch->child(0)->state().invisible);
        EXPECT_TRUE(menu.isVisible());
        QTest::keyClick(&menu, Qt::Key_Right);
        ASSERT_TRUE(QTest::qWaitFor([&] { return nested.isVisible(); }));
        EXPECT_FALSE(branch->child(0)->state().invisible);
        nested.setActiveAction(leaf);
        QTest::keyClick(&nested, Qt::Key_Return);
        EXPECT_EQ(triggered.count(), opening + 1);
        EXPECT_FALSE(menu.isVisible());
        EXPECT_TRUE(item->state().invisible);
    }
#else
    GTEST_SKIP() << "Qt accessibility support is disabled";
#endif
}

TEST_F(MenuTest, MotionPolicyDisabledSettlesEntranceTransition)
{
    auto capabilities = compatibility::detail::runtimePlatformCapabilities();
    capabilities.translucentPopupSurfaces = true;
    RuntimeCapabilitiesScope capabilityScope(capabilities);
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);

    FluentMenu menu(QStringLiteral("Actions"));
    menu.addAction(QStringLiteral("Open"));
    menu.popup(QPoint(100, 100));

    auto* animation = menu.findChild<QVariantAnimation*>(QStringLiteral("fluentMenuEntranceAnimation"),
        Qt::FindDirectChildrenOnly);
    ASSERT_NE(animation, nullptr);
    EXPECT_EQ(animation->duration(), 0);
    EXPECT_EQ(animation->state(), QAbstractAnimation::Stopped);
    menu.hide();
}

TEST_F(MenuTest, MultipleVisibleActionsContributeIndependentRowsToSizeHint)
{
    FluentMenu menu(QStringLiteral("Actions"));
    menu.addAction(QStringLiteral("First action"));
    menu.addAction(QStringLiteral("Second action"));
    menu.addAction(QStringLiteral("Third action"));

    const QMargins margins = menu.contentsMargins();
    const int minimumRowsHeight = 3 * Spacing::ControlHeight::Small + margins.top() + margins.bottom();
    EXPECT_GE(menu.sizeHint().height(), minimumRowsHeight)
        << "A multi-action popup must never collapse to a single WASM row";
}

TEST_F(MenuTest, Contract_IconsKeepContentInsetAndCenterAcrossPaintScales)
{
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        SCOPED_TRACE(theme);
        fluent::FluentElement::setTheme(theme);
        for (auto role : {Typography::FontRole::Caption, Typography::FontRole::Body}) {
            SCOPED_TRACE(static_cast<int>(role));
            FluentMenu menu(QStringLiteral("Actions"));
            menu.setFontStyle(role);
            QAction* action = menu.addAction(solidMenuIcon(), QStringLiteral("Theme"));
            menu.addAction(QStringLiteral("Settings"));
            menu.ensurePolished();
            menu.resize(menu.sizeHint());

            for (auto mode : {QIcon::Normal, QIcon::Active, QIcon::Disabled}) {
                SCOPED_TRACE(mode);
                action->setEnabled(mode != QIcon::Disabled);
                menu.setActiveAction(mode == QIcon::Active ? action : nullptr);
                const QColor color = mode == QIcon::Active ? Qt::green
                    : mode == QIcon::Disabled
                    ? Qt::blue
                    : Qt::magenta;
                for (qreal dpr : {1.0, 1.25, 1.5, 2.0, 3.0}) {
                    SCOPED_TRACE(dpr);
                    const QImage image = renderMenu(menu, dpr);
                    const QRect pixels = colorBounds(image, color);
                    ASSERT_FALSE(pixels.isEmpty());
                    const QRectF ink(QPointF(pixels.topLeft()) / dpr, QSizeF(pixels.size()) / dpr);
                    const qreal pixelTolerance = 0.5 / dpr;
                    EXPECT_NEAR(ink.left() - menu.contentsMargins().left(), Spacing::Padding::ControlHorizontal,
                        pixelTolerance);
                    EXPECT_NEAR(pixels.width(), Typography::IconSize::Standard * dpr, 1.0);
                    EXPECT_NEAR(pixels.height(), Typography::IconSize::Standard * dpr, 1.0);
                    // Odd row heights permit half a logical pixel of rounding, plus raster rounding.
                    EXPECT_NEAR(ink.center().y(), QRectF(menu.actionGeometry(action)).center().y(),
                        0.5 + pixelTolerance);
                }
            }
        }
    }
}

TEST_F(MenuTest, Contract_CheckedGlyphSharesIconColumnWithoutMovingLabel)
{
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        SCOPED_TRACE(theme);
        fluent::FluentElement::setTheme(theme);
        FluentMenu menu(QStringLiteral("Actions"));
        QAction* action = menu.addAction(solidMenuIcon(), QStringLiteral("Show details"));
        action->setCheckable(true);
        menu.ensurePolished();
        menu.resize(menu.sizeHint());
        QPixmap transparent(64, 64);
        transparent.fill(Qt::transparent);
        for (qreal dpr : {1.0, 1.25, 1.5, 2.0, 3.0}) {
            SCOPED_TRACE(dpr);
            // Retain an icon while clearing its ink so Qt keeps the same native row height.
            action->setIcon(QIcon(transparent));
            action->setChecked(false);
            const QImage blank = renderMenu(menu, dpr);
            action->setIcon(solidMenuIcon());
            const QImage withIcon = renderMenu(menu, dpr);
            const QRect iconPixels = colorBounds(withIcon, Qt::magenta);
            ASSERT_FALSE(iconPixels.isEmpty());
            action->setChecked(true);
            const QImage checked = renderMenu(menu, dpr);
            EXPECT_TRUE(colorBounds(checked, Qt::magenta).isEmpty());
            ASSERT_EQ(blank.size(), checked.size());
            const QRect glyphPixels = differenceBounds(blank, checked);
            ASSERT_FALSE(glyphPixels.isEmpty());
            EXPECT_NEAR(QRectF(glyphPixels).center().x() / dpr, QRectF(iconPixels).center().x() / dpr, 1.0);
            EXPECT_NEAR(QRectF(glyphPixels).center().y() / dpr, QRectF(iconPixels).center().y() / dpr, 1.0);
            // Only the leading slot changes: the label, row surface and menu size stay fixed.
            EXPECT_TRUE(iconPixels.adjusted(-1, -1, 1, 1).contains(glyphPixels));
        }
    }
}

TEST_F(MenuTest, Contract_CascadeRowsAlignWithoutAccumulatingShadowOffsets)
{
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    const QRect screen = QApplication::primaryScreen()->availableGeometry();
    for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        QWidget host;
        FluentMenu root(QStringLiteral("View"), &host);
        FluentMenu second(QStringLiteral("Sort by"), &host);
        FluentMenu third(QStringLiteral("Order"), &host);
        root.setLayoutDirection(direction);
        root.addAction(QStringLiteral("First"));
        root.addMenu(&second);
        second.addMenu(&third);
        QAction* leaf = third.addAction(QStringLiteral("Ascending"));
        third.addAction(QStringLiteral("Descending"));
        const int forward = direction == Qt::RightToLeft ? Qt::Key_Left : Qt::Key_Right;
        const int x = direction == Qt::RightToLeft ? screen.right() - root.sizeHint().width() - 40 : screen.left() + 40;
        root.popup(QPoint(x, screen.top() + 100));
        root.setActiveAction(second.menuAction());
        QTest::keyClick(&root, static_cast<Qt::Key>(forward));
        ASSERT_TRUE(QTest::qWaitFor([&] { return second.isVisible(); }));
        second.setActiveAction(third.menuAction());
        QTest::keyClick(&second, static_cast<Qt::Key>(forward));
        ASSERT_TRUE(QTest::qWaitFor([&] { return third.isVisible(); }));
        QTest::qWait(20);
        const int rootCenter = root.mapToGlobal(root.actionGeometry(second.menuAction()).center()).y();
        const int secondCenter = second.mapToGlobal(second.actionGeometry(third.menuAction()).center()).y();
        const int thirdCenter = third.mapToGlobal(third.actionGeometry(leaf).center()).y();
        EXPECT_NEAR(rootCenter, secondCenter, 1);
        EXPECT_NEAR(secondCenter, thirdCenter, 1);
        EXPECT_EQ(second.layoutDirection(), direction);
        EXPECT_EQ(third.layoutDirection(), direction);
        EXPECT_GE(second.width() - second.contentsMargins().left() * 2, 160);
        EXPECT_GE(third.width() - third.contentsMargins().left() * 2, 160);
        root.hide();
        second.hide();
        third.hide();

        root.popup(screen.bottomRight() - QPoint(8, 8));
        root.setActiveAction(second.menuAction());
        QTest::keyClick(&root, static_cast<Qt::Key>(forward));
        ASSERT_TRUE(QTest::qWaitFor([&] { return second.isVisible(); }));
        QTest::qWait(20);
        const int shadow = second.contentsMargins().left();
        EXPECT_TRUE(screen.contains(second.geometry().adjusted(shadow, shadow, -shadow, -shadow)));
        root.hide();
        second.hide();
    }
}

TEST_F(MenuTest, Contract_CheckedItemKeepsSurfaceColorUntilHighlighted)
{
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        fluent::FluentElement::setTheme(theme);
        FluentMenu menu(QStringLiteral("Order"));
        QAction* checked = menu.addAction(QStringLiteral("Ascending"));
        checked->setCheckable(true);
        checked->setChecked(true);
        menu.addAction(QStringLiteral("Descending"));
        menu.popup(QPoint(100, 100));
        menu.setActiveAction(nullptr);
        QApplication::processEvents();
        const QPoint point(menu.width() - menu.contentsMargins().left() - 12,
            menu.actionGeometry(checked).center().y());
        const auto pixel = [&] {
            const QPixmap image = menu.grab();
            return image.toImage().pixelColor(point * image.devicePixelRatioF());
        };
        EXPECT_EQ(pixel(), menu.themeColorsRef().bgLayer);
        menu.setActiveAction(checked);
        EXPECT_NE(pixel(), menu.themeColorsRef().bgLayer);
        EXPECT_TRUE(checked->isChecked());
        menu.hide();
    }
}

TEST_F(MenuTest, OpaquePopupSurfaceUsesRoundedWindowMask)
{
    auto capabilities = compatibility::detail::runtimePlatformCapabilities();
    capabilities.translucentPopupSurfaces = false;
    RuntimeCapabilitiesScope capabilityScope(capabilities);

    FluentMenu menu(QStringLiteral("Actions"));
    menu.addAction(QStringLiteral("Confirm selection"));
    menu.addAction(QStringLiteral("Review changes"));
    menu.popup(QPoint(100, 100));
    ASSERT_TRUE(QTest::qWaitFor([&] { return menu.isVisible(); }, 5000));
    QTest::qWait(20);

    const QRegion surfaceMask = menu.mask();
    ASSERT_FALSE(surfaceMask.isEmpty());
    EXPECT_FALSE(surfaceMask.contains(menu.rect().topLeft()));
    EXPECT_FALSE(surfaceMask.contains(menu.rect().topRight()));
    EXPECT_FALSE(surfaceMask.contains(menu.rect().bottomRight()));
    EXPECT_FALSE(surfaceMask.contains(menu.rect().bottomLeft()));
    EXPECT_TRUE(surfaceMask.contains(menu.rect().center()));
    menu.hide();
}

TEST_F(MenuTest, RepeatedPopupKeepsStableHeight)
{
    FluentMenu menu(QStringLiteral("Actions"));
    menu.addAction(QStringLiteral("Confirm selection"));
    menu.addAction(QStringLiteral("Review changes"));

    menu.popup(QPoint(100, 100));
    ASSERT_TRUE(QTest::qWaitFor([&] { return menu.isVisible(); }, 5000));
    QTest::qWait(20);
    const int firstHeight = menu.height();
    const int firstHintHeight = menu.sizeHint().height();
    const QList<QAction*> firstActions = menu.actions();
    const int firstRowHeight = menu.actionGeometry(firstActions.constFirst()).height();

    menu.hide();
    ASSERT_TRUE(QTest::qWaitFor([&] { return !menu.isVisible(); }, 5000));

    menu.popup(QPoint(100, 100));
    ASSERT_TRUE(QTest::qWaitFor([&] { return menu.isVisible(); }, 5000));
    QTest::qWait(20);
    const int secondHeight = menu.height();
    const int secondHintHeight = menu.sizeHint().height();
    const QList<QAction*> secondActions = menu.actions();
    const int secondRowHeight = menu.actionGeometry(secondActions.constFirst()).height();
    menu.hide();

    EXPECT_EQ(firstHeight, firstHintHeight) << "The first popup must discard any transient platform-window excess";
    EXPECT_EQ(secondHeight, secondHintHeight) << "Later popups must continue to follow the settled size hint";
    EXPECT_EQ(firstRowHeight, secondRowHeight) << "Repeated popup must not change the action layout";
    EXPECT_EQ(firstHeight, secondHeight)
        << "The first popup must use the same settled geometry as later opens"
        << "; first hint=" << firstHintHeight << ", second hint=" << secondHintHeight
        << ", first row=" << firstRowHeight << ", second row=" << secondRowHeight;
}

TEST_F(MenuTest, PointerCanCrossIntoSubmenuAndActivateLeaf)
{
    if (tests::support::isHeadlessPlatform())
        GTEST_SKIP() << "Requires native popup mouse routing.";

    const QPoint previousCursor = QCursor::pos();
    const auto restoreCursor = qScopeGuard([previousCursor] { QCursor::setPos(previousCursor); });
    MenuStyleScope styleScope(true);

    QWidget host;
    host.resize(800, 600);
    host.show();
    host.raise();
    host.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));
    ASSERT_TRUE(QTest::qWaitForWindowActive(&host));

    FluentMenu menu(QStringLiteral("View options"), &host);
    auto* submenu = new FluentMenu(QStringLiteral("Sort by"), &menu);
    QAction* first = submenu->addAction(QStringLiteral("Name"));
    QAction* second = submenu->addAction(QStringLiteral("Date modified"));
    QAction* third = submenu->addAction(QStringLiteral("Type"));
    QAction* branch = menu.addMenu(submenu);
    menu.addSeparator();
    menu.addAction(QStringLiteral("Compact list"));
    menu.addAction(QStringLiteral("Comfortable list"));
    menu.addAction(QStringLiteral("Large icons"));
    menu.addAction(QStringLiteral("Show hidden files"));

    for (QAction* leaf : {first, second, third}) {
        SCOPED_TRACE(leaf->text().toStdString());
        QTest::mouseMove(&host, QPoint(5, 5));
        menu.popup(host.mapToGlobal(QPoint(40, 80)));
        ASSERT_TRUE(QTest::qWaitFor([&] { return menu.isVisible(); }));
        QTest::qWait(100);
        const QPoint source = menu.actionGeometry(branch).center();
        QTest::mouseMove(&menu, source - QPoint(24, 0));
        QTest::qWait(20);
        QTest::mouseMove(&menu, source);
        ASSERT_TRUE(QTest::qWaitFor([&] { return submenu->isVisible(); }, 2000));
        const QPoint start = menu.mapToGlobal(source);
        const QPoint finish = submenu->mapToGlobal(submenu->actionGeometry(leaf).center());
        for (int step = 1; step <= 60; ++step) {
            const QPoint point = start + (finish - start) * step / 60;
            QMenu* target = submenu->geometry().contains(point) ? submenu : &menu;
            QTest::mouseMove(target, target->mapFromGlobal(point), 0);
            QTest::qWait(10);
            ASSERT_TRUE(submenu->isVisible()) << "Pointer at " << point.x() << ',' << point.y();
        }
        QTest::qWait(1200);
        ASSERT_TRUE(submenu->isVisible());
        QSignalSpy activated(leaf, &QAction::triggered);
        QTest::mouseClick(submenu, Qt::LeftButton, Qt::NoModifier, submenu->actionGeometry(leaf).center());
        EXPECT_EQ(activated.count(), 1);
        EXPECT_FALSE(submenu->isVisible());
        EXPECT_FALSE(menu.isVisible());
    }
}

TEST_F(MenuTest, ParentEnterAtSubmenuOverlapPreservesCascade)
{
    for (bool resetOnEnter : {false, true}) {
        SCOPED_TRACE(resetOnEnter);
        MenuStyleScope styleScope(resetOnEnter, 80);
        auto capabilities = compatibility::detail::runtimePlatformCapabilities();
        capabilities.translucentPopupSurfaces = true;
        RuntimeCapabilitiesScope capabilityScope(capabilities);
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);

        QWidget host;
        host.resize(800, 600);
        host.show();
        if (!tests::support::isHeadlessPlatform()) {
            host.raise();
            host.activateWindow();
            ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));
            ASSERT_TRUE(QTest::qWaitForWindowActive(&host));
        }
        FluentMenu menu(QStringLiteral("View"), &host);
        FluentMenu submenu(QStringLiteral("Sort by"), &menu);
        submenu.addAction(QStringLiteral("Name"));
        QAction* leaf = submenu.addAction(QStringLiteral("Date modified"));
        QAction* branch = menu.addMenu(&submenu);
        QAction* sibling = menu.addAction(QStringLiteral("Compact list"));
        menu.popup(host.mapToGlobal(QPoint(40, 80)));
        menu.setActiveAction(branch);
        ASSERT_TRUE(QTest::qWaitFor([&] { return submenu.isVisible(); }));
        if (!tests::support::isHeadlessPlatform()) {
            // Drain native popup exposure events before injecting the overlap sequence.
            ASSERT_TRUE(QTest::qWaitForWindowExposed(&menu));
            ASSERT_TRUE(QTest::qWaitForWindowExposed(&submenu));
            QGuiApplication::sync();
        }
        const QPoint crossing = submenu.mapToGlobal(QPoint(1, submenu.actionGeometry(leaf).center().y()));
        ASSERT_TRUE(menu.frameGeometry().contains(crossing));
        const QPoint childLocal = submenu.mapFromGlobal(crossing);
        QSignalSpy hidden(&submenu, &QMenu::aboutToHide);
        QEnterEvent childEnter(childLocal, childLocal, crossing);
        QApplication::sendEvent(&submenu, &childEnter);
        QEvent childLeave(QEvent::Leave);
        QApplication::sendEvent(&submenu, &childLeave);
        const QPoint parentLocal = menu.mapFromGlobal(crossing);
        QEnterEvent parentEnter(parentLocal, parentLocal, crossing);
        QApplication::sendEvent(&menu, &parentEnter);
        EXPECT_TRUE(submenu.isVisible()) << "Crossing overlapping popup shadows must not close the child";
        EXPECT_EQ(menu.activeAction(), branch);

        for (int step = 0; step < 3; ++step) {
            const QPoint local = menu.mapFromGlobal(crossing + QPoint(0, step));
            FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, &menu, local, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(&menu, &move);
        }
        QTest::qWait(160);
        EXPECT_TRUE(submenu.isVisible()) << "Follow-up mouse moves and the close timer must keep the child open";
        EXPECT_EQ(menu.activeAction(), branch);
        EXPECT_EQ(hidden.count(), 0);

        const QPoint leafPosition = submenu.actionGeometry(leaf).center();
        for (int step = 0; step < 8; ++step) {
            const QPoint local = menu.mapFromGlobal(submenu.mapToGlobal(leafPosition));
            FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, &menu, local, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(&menu, &move);
        }
        EXPECT_EQ(submenu.activeAction(), leaf);

        const QPoint back = menu.mapToGlobal(menu.actionGeometry(sibling).center());
        ASSERT_FALSE(submenu.frameGeometry().contains(back));
        const QPoint backLocal = menu.mapFromGlobal(back);
        QEnterEvent backEnter(backLocal, backLocal, back);
        QApplication::sendEvent(&menu, &backEnter);
        EXPECT_EQ(submenu.isVisible(), !resetOnEnter) << "Real parent reentry must retain the native style policy";
        for (int step = 0; step < 8; ++step) {
            FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, &menu, backLocal, Qt::NoButton, Qt::NoButton,
                Qt::NoModifier);
            QApplication::sendEvent(&menu, &move);
        }
        QTest::qWait(160);
        EXPECT_FALSE(submenu.isVisible());
        EXPECT_EQ(menu.activeAction(), sibling);
        EXPECT_TRUE(menu.isVisible());
        menu.hide();
    }
}

TEST_F(MenuTest, DisabledMenuDimsEnabledActions)
{
    fluent::menus_toolbars::FluentMenu menu(QStringLiteral("Actions"));
    menu.addAction(QStringLiteral("Cut"));
    menu.addAction(QStringLiteral("Copy"));
    menu.ensurePolished();
    menu.resize(menu.sizeHint());

    auto renderMenu = [&menu]() {
        QImage img(menu.size(), QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        menu.render(&img);
        return img;
    };

    const QImage enabledImg = renderMenu();
    menu.setEnabled(false);
    const QImage disabledImg = renderMenu();
    EXPECT_NE(enabledImg, disabledImg);
}

TEST_F(MenuTest, FontStyleShrinkRestoresCompactMinimumWidth)
{
    QWidget host;
    FluentMenu menu(QStringLiteral("Edit"), &host);
    menu.addAction(QStringLiteral("Undo"));
    menu.addAction(QStringLiteral("Copy selection"));
    menu.addAction(QStringLiteral("Paste"));

    const int bodyMinWidth = menu.minimumWidth();
    const QSize bodyHint = menu.sizeHint();

    menu.setFontStyle(::Typography::FontRole::Display);
    QApplication::processEvents();
    EXPECT_GT(menu.sizeHint().width(), bodyHint.width());
    EXPECT_GT(menu.minimumWidth(), bodyMinWidth);

    menu.setFontStyle(::Typography::FontRole::Body);
    QApplication::processEvents();
    EXPECT_EQ(menu.minimumWidth(), bodyMinWidth);
    EXPECT_EQ(menu.sizeHint().width(), bodyHint.width());
}

TEST_F(MenuTest, EmbeddedWidgetModeStaysVisibleOnItemClickAndEnter)
{
    QWidget host;
    host.resize(320, 280);
    FluentMenu menu(QStringLiteral("Actions"), &host);
    menu.setWindowFlag(Qt::Window, false);
    QAction* copyAction = menu.addAction(QStringLiteral("Copy"));
    menu.addAction(QStringLiteral("Paste"));

    QSignalSpy triggeredSpy(copyAction, &QAction::triggered);
    menu.move(16, 16);
    menu.show();
    host.show();
    QApplication::processEvents();
    ASSERT_TRUE(menu.isVisible());

    const QPoint itemCenter = menu.actionGeometry(copyAction).center();
    QTest::mouseClick(&menu, Qt::LeftButton, Qt::NoModifier, itemCenter);
    QApplication::processEvents();
    EXPECT_EQ(triggeredSpy.count(), 1);
    EXPECT_TRUE(menu.isVisible());

    menu.setActiveAction(copyAction);
    QTest::keyClick(&menu, Qt::Key_Return);
    QApplication::processEvents();
    EXPECT_EQ(triggeredSpy.count(), 2);
    EXPECT_TRUE(menu.isVisible());

    QTest::keyClick(&menu, Qt::Key_Escape);
    QApplication::processEvents();
    EXPECT_TRUE(menu.isVisible());
}

TEST_F(MenuTest, EmbeddedActivationCanDestroyMenuOrOwner)
{
    for (const int key : QList<int>{Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space, 0}) {
        for (const bool deleteOwner : {false, true}) {
            QPointer<QWidget> host = new QWidget;
            QPointer<FluentMenu> menu = new FluentMenu(QStringLiteral("Actions"), host);
            menu->setWindowFlag(Qt::Window, false);
            auto* action = menu->addAction(QStringLiteral("Close"));
            host->resize(320, 280);
            host->show();
            menu->show();
            QApplication::processEvents();
            menu->setActiveAction(action);
            int triggered = 0;
            QObject::connect(action, &QAction::triggered, [&] {
                ++triggered;
                if (deleteOwner)
                    delete host.data();
                else
                    delete menu.data();
            });
            if (key) {
                QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
                QApplication::sendEvent(menu, &event);
            } else {
                const QPoint pos = menu->actionGeometry(action).center();
                FLUENT_MAKE_MOUSE_EVENT(event, QEvent::MouseButtonRelease, menu.data(), pos, Qt::LeftButton,
                    Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(menu, &event);
            }
            EXPECT_EQ(triggered, 1);
            EXPECT_TRUE(menu.isNull());
            delete host.data();
        }
    }
}

TEST_F(MenuTest, RemovedBorrowedActionDoesNotClosePreviousMenu)
{
    FluentMenu previous(QStringLiteral("Previous"));
    QAction action(QStringLiteral("Shared"), nullptr);
    for (int i = 0; i < 3; ++i) {
        previous.addAction(&action);
        previous.removeAction(&action);
    }
    previous.addAction(QStringLiteral("Remain"));
    previous.show();
    QApplication::processEvents();
    action.trigger();
    EXPECT_TRUE(previous.isVisible());
    previous.hide();
}

TEST_F(MenuTest, TriggerHideCallbackCanScheduleOwnerDeletion)
{
    QPointer<QWidget> host = new QWidget;
    auto* menu = new FluentMenu(QStringLiteral("Actions"), host);
    auto* action = menu->addAction(QStringLiteral("Close"));
    menu->show();
    QApplication::processEvents();
    // Qt continues its own hideEvent after aboutToHide, so defer deleting that receiver.
    QObject::connect(menu, &QMenu::aboutToHide, host, &QObject::deleteLater);
    action->trigger();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(host.isNull());
}

TEST_F(MenuTest, ShortcutColumnReflowsWhenLongestShortcutIsHidden)
{
    FluentMenu menu(QStringLiteral("Actions"));
    auto* shortKey = menu.addAction("First");
    auto* longKey = menu.addAction("Second");
    shortKey->setProperty("shortcutText", QStringLiteral("A"));
    longKey->setProperty("shortcutText", QStringLiteral("Shift+Ctrl+F12"));
    menu.ensurePolished();
    menu.resize(menu.sizeHint());
    const auto wide = menu.itemShortcutGeometry(shortKey);
    ASSERT_GT(wide.width(), 0);
    EXPECT_EQ(wide.width(), menu.itemShortcutGeometry(longKey).width());
    longKey->setVisible(false);
    menu.resize(menu.sizeHint());
    EXPECT_LT(menu.itemShortcutGeometry(shortKey).width(), wide.width());
    EXPECT_FALSE(renderMenu(menu, 1.0).isNull());
}

TEST_F(MenuTest, LabelsAndShortcutsKeepOneBaselineNextToCenteredIcons)
{
    fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    FluentMenu menu(QStringLiteral("Actions"));
    auto* action = menu.addAction(solidMenuIcon(), QStringLiteral("COPY"));
    action->setShortcut(QKeySequence(QStringLiteral("Ctrl+P")));
    menu.ensurePolished();
    menu.resize(menu.sizeHint());
    SCOPED_TRACE(menu.font().toString().toStdString());
    for (qreal dpr : {1.0, 1.25, 1.5, 2.0, 3.0}) {
        SCOPED_TRACE(dpr);
        const QImage painted = renderMenu(menu, dpr);
        const QRect icon = colorBounds(painted, Qt::magenta);
        ASSERT_FALSE(icon.isEmpty());
        QRect text;
        const QRect row = menu.actionGeometry(action);
        const int left = qCeil(
            (menu.contentsMargins().left() + Spacing::Padding::ControlHorizontal + Spacing::ControlHeight::Small)
            * dpr);
        const int right = left + qCeil(QFontMetrics(menu.font()).horizontalAdvance(QStringLiteral("COPY")) * dpr);
        for (int y = qCeil(row.top() * dpr); y < qFloor((row.y() + row.height()) * dpr); ++y) {
            for (int x = left; x < right; ++x) {
                const QColor pixel = painted.pixelColor(x, y);
                if (pixel.alpha() > 200 && pixel.lightness() < 100)
                    text |= QRect(x, y, 1, 1);
            }
        }
        ASSERT_FALSE(text.isEmpty());
        EXPECT_NEAR(QRectF(text).center().y() / dpr, QRectF(icon).center().y() / dpr, 1.0);
        // Compare the shortcut's final Latin capital independently of the
        // platform-specific Ctrl/Cmd symbol and its fallback font.
        // zh_CN: 单独比较快捷键末尾拉丁大写字母，避开 Ctrl/Cmd 符号的字体回退差异。
        const QRect shortcut = menu.itemShortcutGeometry(action);
        const int shortcutRight = qFloor((shortcut.right() + 1 - 6) * dpr);
        const int shortcutLeft = shortcutRight
            - qCeil(QFontMetrics(menu.font()).horizontalAdvance(QStringLiteral("P")) * dpr);
        QRect shortcutCapital;
        for (int y = qCeil(row.top() * dpr); y < qFloor((row.y() + row.height()) * dpr); ++y) {
            for (int x = shortcutLeft; x < shortcutRight; ++x) {
                const QColor pixel = painted.pixelColor(x, y);
                if (pixel.alpha() > 200 && pixel.lightness() < 140)
                    shortcutCapital |= QRect(x, y, 1, 1);
            }
        }
        ASSERT_FALSE(shortcutCapital.isEmpty());
        EXPECT_NEAR(QRectF(text).center().y() / dpr, QRectF(shortcutCapital).center().y() / dpr, 1.0);
    }
}
