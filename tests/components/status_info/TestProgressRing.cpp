#include "components/basicinput/RepeatButton.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/status_info/ProgressRing.h"
#include "components/textfields/NumberBox.h"
#include <QApplication>
#include <QAccessible>
#include <QEvent>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QSizePolicy>
#include <QTest>
#include <QVBoxLayout>
#include <gtest/gtest.h>

using namespace fluent::status_info;
using fluent::basicinput::RepeatButton;
using fluent::textfields::NumberBox;

namespace {

struct RestoreApplicationState {
    Qt::ApplicationState previous = qGuiApp ? qGuiApp->applicationState() : Qt::ApplicationActive;
    ~RestoreApplicationState()
    {
        if (qGuiApp)
            emit qGuiApp->applicationStateChanged(previous);
    }
};

struct RestoreMinimizedState {
    QPointer<QWidget> window;
    ~RestoreMinimizedState()
    {
        if (window && (window->isMinimized() || (window->windowState() & Qt::WindowMinimized))) {
            window->setWindowState(window->windowState() & ~Qt::WindowMinimized);
            QApplication::processEvents();
        }
    }
};

} // namespace

class ProgressRingTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;
    void onThemeUpdated() override
    {
        const auto& c = themeColors();
        QPalette pal = palette();
        pal.setColor(QPalette::Window, c.bgCanvas);
        setPalette(pal);
        setAutoFillBackground(true);
    }
};

class ProgressRingTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
        window = new ProgressRingTestWindow();
        window->setWindowTitle("ProgressRing Visual Test");
        window->resize(720, 520);
        window->onThemeUpdated();
    }

    void TearDown() override
    {
        delete window;
        window = nullptr;
        fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }

    ProgressRingTestWindow* window = nullptr;
};

TEST_F(ProgressRingTest, DefaultPropertyValues)
{
    ProgressRing ring;
    EXPECT_FALSE(ring.isActive());
    EXPECT_TRUE(ring.isAnimationEnabled());
    EXPECT_TRUE(ring.isIndeterminate());
    EXPECT_EQ(ring.minimum(), 0);
    EXPECT_EQ(ring.maximum(), 100);
    EXPECT_EQ(ring.value(), 0);
    EXPECT_EQ(ring.ringSize(), ProgressRing::ProgressRingSize::Medium);
    EXPECT_DOUBLE_EQ(ring.strokeWidth(), 3.0);
    EXPECT_EQ(ring.status(), ProgressRing::ProgressRingStatus::Running);
    EXPECT_FALSE(ring.backgroundVisible());
    EXPECT_FALSE(ring.isBackgroundVisible());
    EXPECT_FALSE(ring.isAnimationRunning());
}

TEST_F(ProgressRingTest, PropertySignalsAndSameValueNoSignal)
{
    ProgressRing ring;

    QSignalSpy activeSpy(&ring, &ProgressRing::isActiveChanged);
    ring.setIsActive(true);
    EXPECT_EQ(activeSpy.count(), 1);

    QSignalSpy animationSpy(&ring, &ProgressRing::animationEnabledChanged);
    ring.setAnimationEnabled(false);
    EXPECT_FALSE(ring.isAnimationEnabled());
    EXPECT_EQ(animationSpy.count(), 1);
    ring.setAnimationEnabled(false);
    EXPECT_EQ(animationSpy.count(), 1);
    ring.setAnimationEnabled(true);
    EXPECT_EQ(animationSpy.count(), 2);
    ring.setIsActive(true);
    EXPECT_EQ(activeSpy.count(), 1);

    QSignalSpy indeterminateSpy(&ring, &ProgressRing::isIndeterminateChanged);
    ring.setIsIndeterminate(false);
    EXPECT_EQ(indeterminateSpy.count(), 1);
    ring.setIsIndeterminate(false);
    EXPECT_EQ(indeterminateSpy.count(), 1);

    QSignalSpy sizeSpy(&ring, &ProgressRing::ringSizeChanged);
    ring.setRingSize(ProgressRing::ProgressRingSize::Large);
    EXPECT_EQ(sizeSpy.count(), 1);
    ring.setRingSize(ProgressRing::ProgressRingSize::Large);
    EXPECT_EQ(sizeSpy.count(), 1);

    QSignalSpy statusSpy(&ring, &ProgressRing::statusChanged);
    ring.setStatus(ProgressRing::ProgressRingStatus::Paused);
    EXPECT_EQ(statusSpy.count(), 1);
    ring.setStatus(ProgressRing::ProgressRingStatus::Paused);
    EXPECT_EQ(statusSpy.count(), 1);
}

TEST_F(ProgressRingTest, RangeAndValueClamp)
{
    ProgressRing ring;
    QSignalSpy valueSpy(&ring, &ProgressRing::valueChanged);

    ring.setValue(140);
    EXPECT_EQ(ring.value(), 100);
    EXPECT_EQ(valueSpy.count(), 1);

    ring.setValue(-20);
    EXPECT_EQ(ring.value(), 0);
    EXPECT_EQ(valueSpy.count(), 2);

    QSignalSpy minSpy(&ring, &ProgressRing::minimumChanged);
    QSignalSpy maxSpy(&ring, &ProgressRing::maximumChanged);
    ring.setRange(20, 10);
    EXPECT_EQ(ring.minimum(), 20);
    EXPECT_EQ(ring.maximum(), 21);
    EXPECT_EQ(ring.value(), 20);
    EXPECT_EQ(minSpy.count(), 1);
    EXPECT_EQ(maxSpy.count(), 1);
    EXPECT_EQ(valueSpy.count(), 3);
}

TEST_F(ProgressRingTest, DeterminateProgressRatio)
{
    ProgressRing ring;
    ring.setIsIndeterminate(false);
    ring.setValue(40);

    EXPECT_FALSE(ring.isIndeterminate());
    EXPECT_DOUBLE_EQ(ring.progressRatio(), 0.4);
}

TEST_F(ProgressRingTest, SizeHintsReflectRingSize)
{
    ProgressRing ring;

    ring.setRingSize(ProgressRing::ProgressRingSize::Small);
    EXPECT_EQ(ring.sizeHint(), QSize(16, 16));
    EXPECT_EQ(ring.minimumSizeHint(), QSize(16, 16));

    ring.setRingSize(ProgressRing::ProgressRingSize::Medium);
    EXPECT_EQ(ring.sizeHint(), QSize(32, 32));

    ring.setRingSize(ProgressRing::ProgressRingSize::Large);
    EXPECT_EQ(ring.sizeHint(), QSize(64, 64));
}

TEST_F(ProgressRingTest, StrokeWidthValidation)
{
    ProgressRing ring;
    QSignalSpy spy(&ring, &ProgressRing::strokeWidthChanged);

    ring.setStrokeWidth(4.5);
    EXPECT_DOUBLE_EQ(ring.strokeWidth(), 4.5);
    EXPECT_EQ(spy.count(), 1);

    ring.setStrokeWidth(0.0);
    ring.setStrokeWidth(-1.0);
    EXPECT_DOUBLE_EQ(ring.strokeWidth(), 4.5);
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ProgressRingTest, BackgroundVisibleSignal)
{
    ProgressRing ring;
    QSignalSpy spy(&ring, &ProgressRing::backgroundVisibleChanged);

    ring.setBackgroundVisible(true);
    EXPECT_TRUE(ring.backgroundVisible());
    EXPECT_TRUE(ring.isBackgroundVisible());
    EXPECT_EQ(spy.count(), 1);

    ring.setBackgroundVisible(true);
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ProgressRingTest, AnimationLifecycle)
{
    ProgressRing ring;
    ring.show();
    QApplication::processEvents();

    ring.setIsActive(true);
    EXPECT_TRUE(ring.isAnimationRunning());

    ring.setAnimationEnabled(false);
    EXPECT_FALSE(ring.isAnimationRunning());

    ring.setAnimationEnabled(true);
    EXPECT_TRUE(ring.isAnimationRunning());

    ring.setStatus(ProgressRing::ProgressRingStatus::Paused);
    EXPECT_FALSE(ring.isAnimationRunning());

    ring.setStatus(ProgressRing::ProgressRingStatus::Running);
    EXPECT_TRUE(ring.isAnimationRunning());

    ring.setIsIndeterminate(false);
    EXPECT_FALSE(ring.isAnimationRunning());

    ring.setIsIndeterminate(true);
    EXPECT_TRUE(ring.isAnimationRunning());

    ring.setEnabled(false);
    QApplication::processEvents();
    EXPECT_FALSE(ring.isAnimationRunning());

    ring.setEnabled(true);
    QApplication::processEvents();
    EXPECT_TRUE(ring.isAnimationRunning());

    ring.hide();
    QApplication::processEvents();
    EXPECT_FALSE(ring.isAnimationRunning());

    ring.show();
    QApplication::processEvents();
    EXPECT_TRUE(ring.isAnimationRunning());

    ring.setIsActive(false);
    EXPECT_FALSE(ring.isAnimationRunning());
}

TEST_F(ProgressRingTest, Contract_GlobalMotionStopsVisibleContinuousAnimation)
{
    ProgressRing ring;
    ring.show();
    QApplication::processEvents();
    ring.setIsActive(true);
    ASSERT_TRUE(ring.isAnimationRunning());

    auto* accessible = QAccessible::queryAccessibleInterface(&ring);
    ASSERT_NE(accessible, nullptr);
    EXPECT_TRUE(accessible->state().busy);
    EXPECT_TRUE(accessible->state().animated);

    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Reduced);
    EXPECT_FALSE(ring.isAnimationRunning());
    EXPECT_TRUE(ring.isActive());
    EXPECT_TRUE(accessible->state().busy);
    EXPECT_FALSE(accessible->state().animated);

    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    EXPECT_FALSE(ring.isAnimationRunning());
    EXPECT_TRUE(accessible->state().busy);

    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    EXPECT_TRUE(ring.isAnimationRunning());

    ring.setAnimationEnabled(false);
    EXPECT_FALSE(ring.isAnimationRunning());
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Reduced);
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    EXPECT_FALSE(ring.isAnimationRunning());
}

TEST_F(ProgressRingTest, Contract_MultiWindowDeactivateAndMinimizePauseIndeterminate)
{
    RestoreApplicationState restoreAppState;
    QWidget winA;
    QWidget winB;
    RestoreMinimizedState restoreA{&winA};
    RestoreMinimizedState restoreB{&winB};
    winA.resize(240, 120);
    winB.resize(240, 120);

    auto* ringA = new ProgressRing(&winA);
    ringA->setIsIndeterminate(true);
    ringA->setIsActive(true);
    auto* ringB = new ProgressRing(&winB);
    ringB->setIsIndeterminate(true);
    ringB->setIsActive(true);

    winA.show();
    winB.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&winA));
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&winB));
    QApplication::processEvents();
    if (qGuiApp)
        emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
    QEvent activateA(QEvent::WindowActivate);
    QEvent activateB(QEvent::WindowActivate);
    QApplication::sendEvent(&winA, &activateA);
    QApplication::sendEvent(&winB, &activateB);
    ASSERT_TRUE(ringA->isAnimationRunning());
    ASSERT_TRUE(ringB->isAnimationRunning());

    auto* accessibleA = QAccessible::queryAccessibleInterface(ringA);
    ASSERT_NE(accessibleA, nullptr);
    EXPECT_TRUE(accessibleA->state().busy);
    EXPECT_TRUE(accessibleA->state().animated);

    QEvent deactivateA(QEvent::WindowDeactivate);
    QApplication::sendEvent(&winA, &deactivateA);
    EXPECT_FALSE(ringA->isAnimationRunning());
    EXPECT_TRUE(accessibleA->state().busy);
    EXPECT_FALSE(accessibleA->state().animated);
    EXPECT_TRUE(ringB->isAnimationRunning());

    QApplication::sendEvent(&winA, &activateA);
    EXPECT_TRUE(ringA->isAnimationRunning());
    EXPECT_TRUE(accessibleA->state().animated);

    ringA->setAnimationEnabled(false);
    QApplication::sendEvent(&winA, &deactivateA);
    QApplication::sendEvent(&winA, &activateA);
    EXPECT_FALSE(ringA->isAnimationRunning());
    ringA->setAnimationEnabled(true);
    EXPECT_TRUE(ringA->isAnimationRunning());

    winA.setWindowState(winA.windowState() | Qt::WindowMinimized);
    QTest::qWait(25);
    QApplication::processEvents();
    QApplication::sendEvent(&winA, &activateA);
    EXPECT_FALSE(ringA->isAnimationRunning());
    EXPECT_TRUE(accessibleA->state().busy);
    EXPECT_FALSE(accessibleA->state().animated);

    winA.setWindowState(winA.windowState() & ~Qt::WindowMinimized);
    QTest::qWait(25);
    QApplication::processEvents();
    QApplication::sendEvent(&winA, &activateA);
    EXPECT_TRUE(ringA->isAnimationRunning());
    EXPECT_TRUE(accessibleA->state().animated);

    if (qGuiApp) {
        emit qGuiApp->applicationStateChanged(Qt::ApplicationInactive);
        EXPECT_FALSE(ringA->isAnimationRunning());
        EXPECT_FALSE(ringB->isAnimationRunning());

        QApplication::sendEvent(&winA, &deactivateA);
        emit qGuiApp->applicationStateChanged(Qt::ApplicationActive);
        EXPECT_FALSE(ringA->isAnimationRunning());
        EXPECT_TRUE(ringB->isAnimationRunning());
    }

    ringA->setParent(&winB);
    ringA->show();
    QApplication::sendEvent(&winB, &activateB);
    QApplication::processEvents();
    EXPECT_TRUE(ringA->isAnimationRunning());

    QApplication::sendEvent(&winA, &deactivateA);
    EXPECT_TRUE(ringA->isAnimationRunning());

    QEvent deactivateB(QEvent::WindowDeactivate);
    QApplication::sendEvent(&winB, &deactivateB);
    EXPECT_FALSE(ringA->isAnimationRunning());
    EXPECT_FALSE(ringB->isAnimationRunning());
}

TEST_F(ProgressRingTest, NumberBoxValueDrivesDeterminateRing)
{
    window->resize(360, 120);

    auto* root = new QHBoxLayout(window);
    root->setContentsMargins(24, 24, 24, 24);
    root->setSpacing(28);

    auto* ring = new ProgressRing(window);
    ring->setRingSize(ProgressRing::ProgressRingSize::Medium);
    ring->setIsIndeterminate(false);
    ring->setIsActive(true);
    ring->setBackgroundVisible(true);

    auto* progressBox = new NumberBox(window);
    progressBox->setFixedWidth(150);
    progressBox->setRange(0, 100);
    progressBox->setSmallChange(1);
    progressBox->setLargeChange(10);
    progressBox->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);

    QObject::connect(progressBox, &NumberBox::valueChanged, ring, [ring](double value) {
        ring->setValue(static_cast<int>(value));
    });

    progressBox->setValue(32);
    EXPECT_EQ(ring->value(), 32);
    EXPECT_DOUBLE_EQ(ring->progressRatio(), 0.32);

    root->addWidget(ring, 0, Qt::AlignVCenter);
    root->addWidget(progressBox, 0, Qt::AlignVCenter);
    root->addStretch();

    window->show();
    QApplication::processEvents();

    auto* upButton = progressBox->findChild<RepeatButton*>("NumberBoxSpinUpButton");
    ASSERT_NE(upButton, nullptr);
    ASSERT_FALSE(upButton->isHidden());

    QSignalSpy ringValueSpy(ring, &ProgressRing::valueChanged);
    upButton->click();
    QApplication::processEvents();
    EXPECT_DOUBLE_EQ(progressBox->value(), 33);
    EXPECT_EQ(ring->value(), 33);
    EXPECT_DOUBLE_EQ(ring->progressRatio(), 0.33);
    EXPECT_EQ(ringValueSpy.count(), 1);

    progressBox->setValue(150);
    EXPECT_DOUBLE_EQ(progressBox->value(), 100);
    EXPECT_EQ(ring->value(), 100);
    EXPECT_DOUBLE_EQ(ring->progressRatio(), 1.0);

    progressBox->setValue(-10);
    EXPECT_DOUBLE_EQ(progressBox->value(), 0);
    EXPECT_EQ(ring->value(), 0);
    EXPECT_DOUBLE_EQ(ring->progressRatio(), 0.0);
}

TEST_F(ProgressRingTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }
    if (qEnvironmentVariableIsSet("QT_QPA_PLATFORM") && qEnvironmentVariable("QT_QPA_PLATFORM") == "offscreen") {
        GTEST_SKIP() << "Skipping visual test in offscreen mode";
    }

    window->resize(900, 820);

    auto* root = new QVBoxLayout(window);
    root->setContentsMargins(24, 22, 24, 24);
    root->setSpacing(14);

    auto* header = new QHBoxLayout();
    auto* title = new QLabel("ProgressRing", window);
    QFont titleFont = title->font();
    titleFont.setPointSize(24);
    titleFont.setBold(true);
    title->setFont(titleFont);
    auto* themeButton = new QPushButton("Toggle Light/Dark", window);
    header->addWidget(title);
    header->addStretch();
    header->addWidget(themeButton);
    root->addLayout(header);

    auto* actions = new QHBoxLayout();
    actions->setSpacing(8);
    actions->addWidget(new QPushButton("Documentation", window));
    actions->addWidget(new QPushButton("Source", window));
    actions->addStretch();
    root->addLayout(actions);

    auto* description = new QLabel(
        "The ProgressRing has two different visual representations:\n"
        "Indeterminate - shows that a task is ongoing, but blocks "
        "user interaction.\n"
        "Determinate - shows how much progress has been made on a "
        "known amount of work.",
        window);
    description->setWordWrap(true);
    root->addWidget(description);

    QObject::connect(themeButton, &QPushButton::clicked, []() {
        fluent::FluentElement::setTheme(fluent::FluentElement::currentTheme() == fluent::FluentElement::Light
                ? fluent::FluentElement::Dark
                : fluent::FluentElement::Light);
    });

    auto makeSectionLabel = [this](const QString& text) {
        auto* label = new QLabel(text, window);
        QFont font = label->font();
        font.setBold(true);
        label->setFont(font);
        return label;
    };

    auto makePanel = [this](int minimumHeight) {
        auto* panel = new QFrame(window);
        panel->setFrameShape(QFrame::StyledPanel);
        panel->setMinimumHeight(minimumHeight);
        panel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        return panel;
    };

    root->addWidget(makeSectionLabel("An indeterminate progress ring."));

    auto* indeterminatePanel = makePanel(150);
    auto* indeterminateLayout = new QHBoxLayout(indeterminatePanel);
    indeterminateLayout->setContentsMargins(32, 20, 32, 20);
    indeterminateLayout->setSpacing(28);
    auto* indeterminateRing = new ProgressRing(indeterminatePanel);
    indeterminateRing->setRingSize(ProgressRing::ProgressRingSize::Large);
    indeterminateRing->setIsActive(true);
    indeterminateRing->setIsIndeterminate(true);
    indeterminateLayout->addWidget(indeterminateRing, 0, Qt::AlignLeft | Qt::AlignVCenter);
    indeterminateLayout->addStretch();
    root->addWidget(indeterminatePanel);

    root->addWidget(makeSectionLabel("A determinate progress ring."));

    auto* determinatePanel = makePanel(126);
    auto* determinateLayout = new QHBoxLayout(determinatePanel);
    determinateLayout->setContentsMargins(34, 18, 34, 18);
    determinateLayout->setSpacing(58);
    auto* determinateRing = new ProgressRing(determinatePanel);
    determinateRing->setRingSize(ProgressRing::ProgressRingSize::Large);
    determinateRing->setIsIndeterminate(false);
    determinateRing->setIsActive(true);
    determinateRing->setBackgroundVisible(false);

    auto* progressBox = new NumberBox(determinatePanel);
    progressBox->setHeader("Progress");
    progressBox->setFixedWidth(156);
    progressBox->setRange(0, 100);
    progressBox->setSmallChange(1);
    progressBox->setLargeChange(10);
    progressBox->setDisplayPrecision(0);
    progressBox->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    QObject::connect(progressBox, &NumberBox::valueChanged, determinateRing, [determinateRing](double value) {
        determinateRing->setValue(static_cast<int>(value));
    });
    progressBox->setValue(32);

    determinateLayout->addWidget(determinateRing, 0, Qt::AlignLeft | Qt::AlignVCenter);
    determinateLayout->addWidget(progressBox, 0, Qt::AlignVCenter);
    determinateLayout->addStretch();
    root->addWidget(determinatePanel);

    root->addWidget(makeSectionLabel("Representative states."));

    auto* variantsPanel = makePanel(176);
    auto* grid = new QGridLayout(variantsPanel);
    grid->setContentsMargins(26, 20, 26, 20);
    grid->setHorizontalSpacing(34);
    grid->setVerticalSpacing(16);
    root->addWidget(variantsPanel);

    auto addExample =
        [grid, variantsPanel](int row, int column, const QString& labelText, ProgressRing::ProgressRingSize size,
            bool indeterminate, ProgressRing::ProgressRingStatus status, int value, bool backgroundVisible) {
            auto* cell = new QWidget(variantsPanel);
            auto* cellLayout = new QVBoxLayout(cell);
            cellLayout->setContentsMargins(0, 0, 0, 0);
            cellLayout->setSpacing(8);
            cellLayout->setAlignment(Qt::AlignHCenter);

            auto* ring = new ProgressRing(cell);
            ring->setRingSize(size);
            ring->setIsIndeterminate(indeterminate);
            ring->setStatus(status);
            ring->setValue(value);
            ring->setBackgroundVisible(backgroundVisible);
            ring->setIsActive(true);

            auto* label = new QLabel(labelText, cell);
            label->setAlignment(Qt::AlignCenter);
            cellLayout->addWidget(ring, 0, Qt::AlignHCenter);
            cellLayout->addWidget(label, 0, Qt::AlignHCenter);
            grid->addWidget(cell, row, column);
        };

    addExample(0, 0, "Small Indeterminate", ProgressRing::ProgressRingSize::Small, true,
        ProgressRing::ProgressRingStatus::Running, 0, false);
    addExample(0, 1, "Medium Indeterminate", ProgressRing::ProgressRingSize::Medium, true,
        ProgressRing::ProgressRingStatus::Running, 0, true);
    addExample(0, 2, "Large Indeterminate", ProgressRing::ProgressRingSize::Large, true,
        ProgressRing::ProgressRingStatus::Running, 0, true);
    addExample(1, 0, "Determinate 40%", ProgressRing::ProgressRingSize::Medium, false,
        ProgressRing::ProgressRingStatus::Running, 40, true);
    addExample(1, 1, "Paused", ProgressRing::ProgressRingSize::Medium, false, ProgressRing::ProgressRingStatus::Paused,
        68, true);
    addExample(1, 2, "Error", ProgressRing::ProgressRingSize::Medium, false, ProgressRing::ProgressRingStatus::Error,
        68, true);

    window->show();
    qApp->exec();
}

TEST_F(ProgressRingTest, Contract_AncestorClippingSuspendsAndResumesIndeterminateMotion)
{
    QWidget viewport;
    viewport.resize(200, 120);
    QWidget content(&viewport);
    content.resize(180, 480);
    ProgressRing ring(&content);
    ring.setGeometry(10, 240, 32, 32);
    ring.setIsIndeterminate(true);
    ring.setIsActive(true);
    viewport.show();
    QApplication::processEvents();
    ASSERT_TRUE(ring.isVisible());
    EXPECT_FALSE(ring.isAnimationRunning());
    content.move(0, -200);
    ASSERT_TRUE(QTest::qWaitFor([&] { return ring.isAnimationRunning(); }, 1000));
    content.move(0, -330);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !ring.isAnimationRunning(); }, 1000));
    EXPECT_TRUE(ring.isActive());
    ring.setAnimationEnabled(false);
    content.move(0, -200);
    QApplication::processEvents();
    EXPECT_FALSE(ring.isAnimationRunning());
    ring.setAnimationEnabled(true);
    EXPECT_TRUE(ring.isAnimationRunning());
}
