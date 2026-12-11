#include <FluentQt/StatusInfo.h>
#include <gtest/gtest.h>
#include <algorithm>

#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QPointer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTest>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QtGlobal>

#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/textfields/CodeBlock.h"
#include "components/textfields/Label.h"
#include "components/textfields/MarkdownView.h"
#include "design/Typography.h"

using fluent::FluentElement;
using fluent::status_info::ThoughtChain;
using fluent::status_info::ThoughtStep;
using fluent::textfields::CodeBlock;
using fluent::textfields::Label;
using fluent::textfields::MarkdownView;

namespace {

class ThoughtChainTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        m_prevTheme = FluentElement::currentTheme();
        FluentElement::setTheme(FluentElement::Light);
        fluent::ThemeRegistry::instance().resetToDefaults();
    }

    void TearDown() override
    {
        fluent::ThemeRegistry::instance().resetToDefaults();
        FluentElement::setTheme(m_prevTheme);
    }

    FluentElement::Theme m_prevTheme = FluentElement::Light;
};

} // namespace

TEST_F(ThoughtChainTest, Contract_DefaultsInheritanceAndNoOpSignals)
{
    ThoughtChain chain;
    EXPECT_NE(dynamic_cast<FluentElement*>(&chain), nullptr);
    EXPECT_NE(dynamic_cast<fluent::QMLPlus*>(&chain), nullptr);
    EXPECT_EQ(chain.title(), QStringLiteral("Thought process"));
    EXPECT_TRUE(chain.subtitle().isEmpty());
    EXPECT_TRUE(chain.isExpanded());
    EXPECT_TRUE(chain.isCollapsible());
    EXPECT_FALSE(chain.isCompact());
    EXPECT_TRUE(chain.isFrameVisible());
    EXPECT_TRUE(chain.isConnectorLinesVisible());
    EXPECT_FALSE(chain.isAutoExpandRunning());
    EXPECT_EQ(chain.stepCount(), 0);
    EXPECT_EQ(chain.completedStepCount(), 0);
    EXPECT_FALSE(chain.isRunning());
    EXPECT_EQ(chain.totalDurationMs(), 0);
    EXPECT_FALSE(chain.hasHeightForWidth());
    EXPECT_GT(chain.heightForWidth(420), 0);

    EXPECT_TRUE(ThoughtChain::formatDuration(-1).isEmpty());
    EXPECT_EQ(ThoughtChain::formatDuration(0), QStringLiteral("0 ms"));
    EXPECT_EQ(ThoughtChain::formatDuration(180), QStringLiteral("180 ms"));
    EXPECT_EQ(ThoughtChain::formatDuration(2400), QStringLiteral("2.4 s"));
    EXPECT_EQ(ThoughtChain::formatDuration(72000), QStringLiteral("1m 12s"));

    QSignalSpy titleSpy(&chain, &ThoughtChain::titleChanged);
    QSignalSpy subtitleSpy(&chain, &ThoughtChain::subtitleChanged);
    QSignalSpy expandedSpy(&chain, &ThoughtChain::expandedChanged);
    QSignalSpy collapsibleSpy(&chain, &ThoughtChain::collapsibleChanged);
    QSignalSpy compactSpy(&chain, &ThoughtChain::compactChanged);
    QSignalSpy frameSpy(&chain, &ThoughtChain::frameVisibleChanged);
    QSignalSpy connectorSpy(&chain, &ThoughtChain::connectorLinesVisibleChanged);
    QSignalSpy autoExpandSpy(&chain, &ThoughtChain::autoExpandRunningChanged);
    QSignalSpy stepsSpy(&chain, &ThoughtChain::stepsChanged);

    chain.setTitle(QStringLiteral("Thought process"));
    chain.setSubtitle(QString());
    chain.setExpanded(true);
    chain.setCollapsible(true);
    chain.setCompact(false);
    chain.setFrameVisible(true);
    chain.setConnectorLinesVisible(true);
    chain.setAutoExpandRunning(false);
    chain.setSteps({});
    chain.clearSteps();

    EXPECT_EQ(titleSpy.count(), 0);
    EXPECT_EQ(subtitleSpy.count(), 0);
    EXPECT_EQ(expandedSpy.count(), 0);
    EXPECT_EQ(collapsibleSpy.count(), 0);
    EXPECT_EQ(compactSpy.count(), 0);
    EXPECT_EQ(frameSpy.count(), 0);
    EXPECT_EQ(connectorSpy.count(), 0);
    EXPECT_EQ(autoExpandSpy.count(), 0);
    EXPECT_EQ(stepsSpy.count(), 0);

    chain.setTitle(QStringLiteral("Reasoning trace"));
    chain.setSubtitle(QStringLiteral("Custom summary"));
    chain.setExpanded(false);
    chain.setCollapsible(false);
    chain.setCompact(true);
    chain.setFrameVisible(false);
    chain.setConnectorLinesVisible(false);
    chain.setAutoExpandRunning(true);

    EXPECT_EQ(titleSpy.count(), 1);
    EXPECT_EQ(subtitleSpy.count(), 1);
    EXPECT_EQ(expandedSpy.count(), 1);
    EXPECT_EQ(collapsibleSpy.count(), 1);
    EXPECT_EQ(compactSpy.count(), 1);
    EXPECT_EQ(frameSpy.count(), 1);
    EXPECT_EQ(connectorSpy.count(), 1);
    EXPECT_EQ(autoExpandSpy.count(), 1);
}

TEST_F(ThoughtChainTest, Contract_StepCrudByIndexAndIdPreservesSiblings)
{
    ThoughtChain chain;
    QSignalSpy countSpy(&chain, &ThoughtChain::stepCountChanged);
    QSignalSpy stepsSpy(&chain, &ThoughtChain::stepsChanged);
    QSignalSpy runningSpy(&chain, &ThoughtChain::runningChanged);

    ThoughtStep s1(QStringLiteral("Plan workspace"), ThoughtChain::StepStatus::Completed,
        QStringLiteral("Inspect design tokens"));
    s1.id = QStringLiteral("plan");
    s1.durationMs = 180;
    s1.badgeText = QStringLiteral("Plan");

    ThoughtStep s2(QStringLiteral("Search symbols"), ThoughtChain::StepStatus::Running,
        QStringLiteral("Locate owning component headers"));
    s2.id = QStringLiteral("search");
    s2.badgeText = QStringLiteral("Tool");
    s2.detail = QStringLiteral("Found 3 files.");

    EXPECT_EQ(chain.addStep(s1), 0);
    EXPECT_EQ(chain.addStep(s2), 1);
    EXPECT_EQ(chain.stepCount(), 2);
    EXPECT_EQ(chain.completedStepCount(), 1);
    EXPECT_TRUE(chain.isRunning());
    EXPECT_EQ(chain.totalDurationMs(), 180);
    EXPECT_EQ(countSpy.count(), 2);
    EXPECT_EQ(runningSpy.count(), 1);
    EXPECT_TRUE(runningSpy.takeFirst().at(0).toBool());

    EXPECT_EQ(chain.indexOfStepId(QString()), -1);
    EXPECT_EQ(chain.indexOfStepId(QStringLiteral("missing")), -1);
    EXPECT_EQ(chain.indexOfStepId(QStringLiteral("search")), 1);
    EXPECT_EQ(chain.stepAt(99), ThoughtStep());

    const auto rowsBefore = chain.findChildren<MarkdownView*>();
    Q_UNUSED(rowsBefore);
    const auto buttonsBefore = chain.findChildren<QAbstractButton*>();
    ASSERT_GE(buttonsBefore.size(), 3);
    const QPointer<QAbstractButton> step0Btn(buttonsBefore.at(1));

    // Preserve durationMs when passed -1; update when >= 0.
    EXPECT_TRUE(chain.setStepStatus(0, ThoughtChain::StepStatus::Warning, -1));
    EXPECT_EQ(chain.stepAt(0).durationMs, 180);
    EXPECT_EQ(step0Btn.data(), buttonsBefore.at(1));

    ThoughtStep inserted(QStringLiteral("Pre-check"), ThoughtChain::StepStatus::Completed);
    inserted.id = QStringLiteral("pre");
    inserted.durationMs = 45;
    EXPECT_TRUE(chain.insertStep(1, inserted));
    EXPECT_FALSE(chain.insertStep(99, inserted));
    EXPECT_EQ(chain.stepCount(), 3);
    EXPECT_EQ(chain.indexOfStepId(QStringLiteral("search")), 2);

    ThoughtStep updatedSearch = chain.stepAt(2);
    updatedSearch.status = ThoughtChain::StepStatus::Completed;
    updatedSearch.durationMs = 340;
    EXPECT_TRUE(chain.updateStepById(QStringLiteral("search"), updatedSearch));
    EXPECT_FALSE(chain.updateStepById(QString(), updatedSearch));
    EXPECT_FALSE(chain.updateStepById(QStringLiteral("unknown"), updatedSearch));
    EXPECT_FALSE(chain.isRunning());
    EXPECT_EQ(chain.totalDurationMs(), 180 + 45 + 340);
    EXPECT_EQ(runningSpy.count(), 1);
    EXPECT_FALSE(runningSpy.takeFirst().at(0).toBool());

    EXPECT_TRUE(chain.removeStep(1));
    EXPECT_FALSE(chain.removeStep(-1));
    EXPECT_EQ(chain.stepCount(), 2);

    chain.clearSteps();
    EXPECT_EQ(chain.stepCount(), 0);
    EXPECT_FALSE(stepsSpy.isEmpty());
}

TEST_F(ThoughtChainTest, Contract_StreamingDetailExpandCollapseAndSignals)
{
    ThoughtChain chain;
    chain.resize(520, 420);
    chain.setAutoExpandRunning(true);

    QSignalSpy expandedStepSpy(&chain, &ThoughtChain::stepExpandedChanged);
    QSignalSpy stepClickedSpy(&chain, &ThoughtChain::stepClicked);
    QSignalSpy linkSpy(&chain, &ThoughtChain::stepLinkActivated);
    QSignalSpy codeSpy(&chain, &ThoughtChain::stepCodeCopied);
    QSignalSpy outerExpandedSpy(&chain, &ThoughtChain::expandedChanged);

    ThoughtStep mdStep(QStringLiteral("Analyze repository"), ThoughtChain::StepStatus::Running);
    mdStep.detailMarkdown = true;
    mdStep.detail = QStringLiteral("Inspecting [FluentQt](https://github.com/calvinhxx/Fluent-Qt)\n\n```cpp\nint x = ");
    mdStep.codeLanguage = QStringLiteral("cpp");
    mdStep.code = QStringLiteral("auto* c = new ThoughtChain(this);");

    const int idx = chain.addStep(mdStep);
    EXPECT_EQ(idx, 0);
    EXPECT_TRUE(chain.stepAt(0).expanded);
    ASSERT_EQ(expandedStepSpy.count(), 1);
    EXPECT_EQ(expandedStepSpy.at(0).at(0).toInt(), 0);
    EXPECT_TRUE(expandedStepSpy.at(0).at(1).toBool());

    MarkdownView* mdView = chain.findChild<MarkdownView*>();
    ASSERT_NE(mdView, nullptr);
    EXPECT_TRUE(mdView->isStreaming());
    EXPECT_FALSE(mdView->isFrameVisible());
    EXPECT_FALSE(mdView->isScrollable());

    CodeBlock* mdInlineCode = mdView->findChild<CodeBlock*>();
    ASSERT_NE(mdInlineCode, nullptr);
    const QPointer<CodeBlock> guardInlineCode(mdInlineCode);

    EXPECT_TRUE(chain.appendStepDetail(0, QStringLiteral("1;\n```")));
    EXPECT_EQ(chain.findChild<MarkdownView*>(), mdView);
    EXPECT_EQ(guardInlineCode.data(), mdInlineCode);
    EXPECT_TRUE(chain.stepAt(0).detail.endsWith(QStringLiteral("1;\n```")));
    EXPECT_FALSE(chain.appendStepDetail(5, QStringLiteral("ignored")));

    // Link & code copy forwarding from nested MarkdownView and step CodeBlock.
    emit mdView->linkActivated(QUrl(QStringLiteral("https://github.com/calvinhxx/Fluent-Qt")));
    ASSERT_EQ(linkSpy.count(), 1);
    EXPECT_EQ(linkSpy.at(0).at(0).toInt(), 0);
    EXPECT_EQ(linkSpy.at(0).at(1).toUrl(), QUrl(QStringLiteral("https://github.com/calvinhxx/Fluent-Qt")));

    emit mdView->codeCopied(QStringLiteral("cpp"), QStringLiteral("int x = 1;"));
    ASSERT_EQ(codeSpy.count(), 1);
    EXPECT_EQ(codeSpy.at(0).at(0).toInt(), 0);
    EXPECT_EQ(codeSpy.at(0).at(1).toString(), QStringLiteral("cpp"));

    CodeBlock* directCodeBlock = nullptr;
    for (CodeBlock* cb : chain.findChildren<CodeBlock*>()) {
        if (cb->code().contains(QStringLiteral("ThoughtChain(this)"))) {
            directCodeBlock = cb;
            break;
        }
    }
    ASSERT_NE(directCodeBlock, nullptr);
    emit directCodeBlock->copyFinished(true);
    EXPECT_EQ(codeSpy.count(), 2);
    EXPECT_EQ(codeSpy.at(1).at(2).toString(), QStringLiteral("auto* c = new ThoughtChain(this);"));

    // Clicking step row toggles step expanded state and emits stepClicked.
    const auto buttons = chain.findChildren<QAbstractButton*>();
    ASSERT_GE(buttons.size(), 2);
    QAbstractButton* headerBtn = buttons.at(0);
    QAbstractButton* stepBtn = nullptr;
    for (QAbstractButton* btn : buttons) {
        if (btn != headerBtn && btn->accessibleName().contains(QStringLiteral("Analyze repository"))) {
            stepBtn = btn;
            break;
        }
    }
    ASSERT_NE(stepBtn, nullptr);
    stepBtn->click();
    EXPECT_EQ(stepClickedSpy.count(), 1);
    EXPECT_FALSE(chain.stepAt(0).expanded);

    chain.expandAllSteps();
    EXPECT_TRUE(chain.stepAt(0).expanded);
    chain.collapseAllSteps();
    EXPECT_FALSE(chain.stepAt(0).expanded);

    // Outer collapse respects collapsible flag.
    chain.setCollapsible(false);
    headerBtn->click();
    EXPECT_TRUE(chain.isExpanded());
    EXPECT_EQ(outerExpandedSpy.count(), 0);
    chain.setCollapsible(true);
    headerBtn->click();
    EXPECT_FALSE(chain.isExpanded());
    EXPECT_EQ(outerExpandedSpy.count(), 1);
}

TEST_F(ThoughtChainTest, Contract_ThemesHighContrastAndAccessibility)
{
    ThoughtChain chain(QStringLiteral("Agent reasoning"));
    ThoughtStep s1(QStringLiteral("Step 1"), ThoughtChain::StepStatus::Completed, QStringLiteral("Loaded config"));
    s1.badgeText = QStringLiteral("Tool");
    s1.durationMs = 120;
    s1.detail = QStringLiteral("Ready");
    s1.expanded = true;
    ThoughtStep s2(QStringLiteral("Step 2"), ThoughtChain::StepStatus::Warning, QStringLiteral("Fallback mode"));
    ThoughtStep s3(QStringLiteral("Step 3"), ThoughtChain::StepStatus::Error, QStringLiteral("Timed out"));
    ThoughtStep s4(QStringLiteral("Step 4"), ThoughtChain::StepStatus::Skipped);
    chain.setSteps({s1, s2, s3, s4});

    EXPECT_EQ(chain.accessibleName(), QStringLiteral("Agent reasoning"));
    EXPECT_TRUE(chain.accessibleDescription().contains(QStringLiteral("1 of 4 completed")));

    auto* iface = QAccessible::queryAccessibleInterface(&chain);
    ASSERT_NE(iface, nullptr);
    EXPECT_EQ(iface->text(QAccessible::Name), QStringLiteral("Agent reasoning"));

    QAbstractButton* step1Btn = nullptr;
    for (QAbstractButton* btn : chain.findChildren<QAbstractButton*>()) {
        if (btn->accessibleName().contains(QStringLiteral("[Tool] Step 1"))) {
            step1Btn = btn;
            break;
        }
    }
    ASSERT_NE(step1Btn, nullptr);
    EXPECT_TRUE(step1Btn->accessibleDescription().contains(QStringLiteral("Completed")));
    EXPECT_TRUE(step1Btn->accessibleDescription().contains(QStringLiteral("120 ms")));
    EXPECT_TRUE(step1Btn->accessibleDescription().contains(QStringLiteral("expanded")));

    chain.resize(440, chain.heightForWidth(440));
    for (FluentElement::Theme theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
        FluentElement::setTheme(theme);
        QApplication::processEvents();
        QImage image(chain.size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        chain.render(&image);

        bool hasInk = false;
        const QRgb first = image.pixel(16, 16);
        for (int y = 0; y < image.height() && !hasInk; ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (image.pixel(x, y) != first) {
                    hasInk = true;
                    break;
                }
            }
        }
        EXPECT_TRUE(hasInk) << "theme=" << theme;
    }
}

TEST_F(ThoughtChainTest, DisclosureFocusRingFollowsKeyboardAndPointerInput)
{
    auto& motion = fluent::MotionPolicy::instance();
    const auto restore = qScopeGuard([previous = motion.mode(), &motion] { motion.setMode(previous); });
    motion.setMode(fluent::MotionPolicy::Mode::Disabled);
    QWidget host;
    QVBoxLayout layout(&host);
    ThoughtChain chain(QStringLiteral("Agent trace"));
    ThoughtStep step(QStringLiteral("Inspect"));
    step.detail = QStringLiteral("Details");
    chain.setSteps({step});
    layout.addWidget(&chain);
    host.resize(360, 320);
    host.show();
    QApplication::setActiveWindow(&host);
    const auto buttons = chain.findChildren<QAbstractButton*>();
    ASSERT_EQ(buttons.size(), 2);
    auto* header = buttons.front();
    auto* row = buttons.back();
    ASSERT_EQ(header->accessibleName(), chain.title());

    // In Light the focus stroke crosses the otherwise empty top edge of either button.
    const auto hasRing = [](QAbstractButton* button) {
        const auto edge = button->grab(QRect(button->width() / 2, 0, 1, 6)).toImage();
        for (int y = 0; y < edge.height(); ++y) {
            if (qGray(edge.pixel(0, y)) < 80)
                return true;
        }
        return false;
    };
    header->setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(header->hasFocus());
    EXPECT_FALSE(hasRing(header));
    QTest::mouseClick(header, Qt::LeftButton);
    ASSERT_FALSE(chain.isExpanded());
    EXPECT_FALSE(hasRing(header));
    QTest::keyClick(header, Qt::Key_Space);
    ASSERT_TRUE(chain.isExpanded());
    EXPECT_TRUE(hasRing(header));

    QTest::keyClick(header, Qt::Key_Tab);
    ASSERT_TRUE(row->hasFocus());
    EXPECT_TRUE(hasRing(row));
    chain.setExpanded(false);
    ASSERT_TRUE(header->hasFocus());
    EXPECT_TRUE(hasRing(header));

    QTest::keyClick(header, Qt::Key_Space);
    QTest::keyClick(header, Qt::Key_Tab);
    ASSERT_TRUE(row->hasFocus());
    QTest::mouseClick(row, Qt::LeftButton);
    EXPECT_TRUE(chain.stepAt(0).expanded);
    EXPECT_FALSE(hasRing(row));
    chain.setExpanded(false);
    ASSERT_TRUE(header->hasFocus());
    EXPECT_FALSE(hasRing(header));
}

TEST_F(ThoughtChainTest, ReversingDisclosureKeepsVisibleHeightAndReducedMotionSettles)
{
    auto& policy = fluent::MotionPolicy::instance();
    const auto restore = qScopeGuard([previous = policy.mode(), &policy] { policy.setMode(previous); });
    policy.setMode(fluent::MotionPolicy::Mode::Full);

    QWidget host;
    QVBoxLayout layout(&host);
    ThoughtChain chain;
    ThoughtStep step(QStringLiteral("Inspect"));
    step.detail = QStringLiteral("One paragraph.\n\nSecond paragraph.");
    step.detailMarkdown = true;
    step.expanded = true;
    chain.setSteps({step, ThoughtStep(QStringLiteral("Verify"))});
    layout.addWidget(&chain);
    layout.addStretch(1);
    host.resize(360, 440);
    host.show();
    QApplication::processEvents();

    auto* detail = chain.findChild<MarkdownView*>();
    ASSERT_NE(detail, nullptr);
    const int openHeight = chain.height();
    const int detailHeight = detail->height();
    const auto activeMotion = [&chain]() -> QVariantAnimation* {
        for (auto* animation : chain.findChildren<QVariantAnimation*>()) {
            if (animation->state() == QAbstractAnimation::Running)
                return animation;
        }
        return nullptr;
    };
    QSignalSpy rowSignals(&chain, &ThoughtChain::stepExpandedChanged);
    chain.setStepExpanded(0, false);
    auto* rowMotion = activeMotion();
    ASSERT_NE(rowMotion, nullptr);
    const int fullDuration = rowMotion->duration();
    rowMotion->setCurrentTime(fullDuration / 2);
    QApplication::processEvents();
    const int halfway = chain.height();
    EXPECT_LT(halfway, openHeight);
    EXPECT_TRUE(detail->isVisible());
    EXPECT_EQ(detail->height(), detailHeight);
    chain.setStepExpanded(0, true);
    EXPECT_NEAR(chain.height(), halfway, 1);
    EXPECT_LT(rowMotion->duration(), fullDuration);
    policy.setMode(fluent::MotionPolicy::Mode::Disabled);
    QApplication::processEvents();
    EXPECT_EQ(chain.height(), openHeight);
    EXPECT_EQ(rowSignals.count(), 2);

    policy.setMode(fluent::MotionPolicy::Mode::Reduced);
    QSignalSpy outerSignals(&chain, &ThoughtChain::expandedChanged);
    chain.setExpanded(false);
    auto* outerMotion = activeMotion();
    ASSERT_NE(outerMotion, nullptr);
    EXPECT_LE(outerMotion->duration(), policy.resolvedDuration(chain.themeAnimation().normal));
    outerMotion->setCurrentTime(outerMotion->duration() / 2);
    QApplication::processEvents();
    const int outerHalfway = chain.height();
    EXPECT_LT(outerHalfway, openHeight);
    policy.setMode(fluent::MotionPolicy::Mode::Disabled);
    QApplication::processEvents();
    const int closedHeight = chain.height();
    EXPECT_LT(closedHeight, outerHalfway);
    EXPECT_FALSE(detail->isVisible());
    policy.setMode(fluent::MotionPolicy::Mode::Full);
    chain.setExpanded(true);
    QApplication::processEvents();
    EXPECT_GE(chain.height(), closedHeight);
    policy.setMode(fluent::MotionPolicy::Mode::Disabled);
    QApplication::processEvents();
    EXPECT_EQ(chain.height(), openHeight);
    EXPECT_EQ(outerSignals.count(), 2);
}

TEST_F(ThoughtChainTest, ExtraHeightKeepsCompactStepsTogether)
{
    QWidget host;
    QVBoxLayout layout(&host);
    ThoughtChain chain;
    ThoughtChain empty(QStringLiteral("Empty"));
    chain.setCompact(true);
    chain.setSteps({ThoughtStep(QStringLiteral("Read")), ThoughtStep(QStringLiteral("Check"))});
    layout.addWidget(&chain);
    layout.addWidget(&empty);
    host.resize(480, 420);
    host.show();
    QApplication::processEvents();
    EXPECT_TRUE(chain.hasHeightForWidth());
    EXPECT_GE(empty.height(), empty.minimumSizeHint().height());
    QVector<int> centers;
    for (auto* button : chain.findChildren<QAbstractButton*>()) {
        if (button->accessibleName() == QStringLiteral("Read") || button->accessibleName() == QStringLiteral("Check"))
            centers.append(button->mapTo(&chain, button->rect().center()).y());
    }
    ASSERT_EQ(centers.size(), 2);
    const int distance = qAbs(centers.first() - centers.last());
    EXPECT_GT(distance, 0);
    EXPECT_LT(distance, chain.fontMetrics().height() * 3);
    chain.setExpanded(false);
    QApplication::processEvents();
    EXPECT_FALSE(chain.hasHeightForWidth());
    EXPECT_GE(chain.height(), chain.minimumSizeHint().height());
}

TEST_F(ThoughtChainTest, FirstStreamedDetailRebindsReusedRowAndForwardsItsLink)
{
    ThoughtChain chain;
    chain.setAutoExpandRunning(true);
    ThoughtStep previous(QStringLiteral("Previous"), ThoughtChain::StepStatus::Completed);
    previous.detail = QStringLiteral("Earlier paragraph.");
    previous.detailMarkdown = true;
    previous.code = QStringLiteral("earlier code");
    previous.expanded = true;
    chain.setSteps({previous});
    ThoughtStep next(QStringLiteral("Current"), ThoughtChain::StepStatus::Running);
    next.detailMarkdown = true;
    chain.setSteps({next});
    ASSERT_TRUE(chain.appendStepDetail(0, QStringLiteral("Current paragraph.")));
    auto* detail = chain.findChild<MarkdownView*>();
    auto* code = chain.findChild<CodeBlock*>();
    ASSERT_NE(detail, nullptr);
    ASSERT_NE(code, nullptr);
    EXPECT_EQ(detail->markdown(), chain.stepAt(0).detail);
    EXPECT_TRUE(code->isHidden());
    const auto buttons = chain.findChildren<QAbstractButton*>();
    EXPECT_TRUE(std::any_of(buttons.cbegin(), buttons.cend(), [](const auto* button) {
        return button->accessibleName() == QStringLiteral("Current")
            && button->accessibleDescription().contains(QStringLiteral("expanded"));
    }));
    QSignalSpy links(&chain, &ThoughtChain::stepLinkActivated);
    const QUrl url(QStringLiteral("https://example.com/docs"));
    detail->linkActivated(url);
    ASSERT_EQ(links.count(), 1);
    EXPECT_EQ(links.first().at(0).toInt(), 0);
    EXPECT_EQ(links.first().at(1).toUrl(), url);
}

TEST_F(ThoughtChainTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";

    struct MotionRestore {
        fluent::MotionPolicy::Mode prevMotion;
        ~MotionRestore() { fluent::MotionPolicy::instance().setMode(prevMotion); }
    } restore{fluent::MotionPolicy::instance().mode()};
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);

    const QString captureDir = qEnvironmentVariable("FLUENT_QT_VISUAL_CAPTURE_DIR");

    ThoughtStep s1(QStringLiteral("Analyze workspace tokens"), ThoughtChain::StepStatus::Completed,
        QStringLiteral("Inspected semantic theme palette and font metrics"));
    s1.id = QStringLiteral("plan");
    s1.badgeText = QStringLiteral("Plan");
    s1.durationMs = 180;

    ThoughtStep s2(QStringLiteral("Search codebase symbols"), ThoughtChain::StepStatus::Completed,
        QStringLiteral("Scanned MarkdownView and ProgressRing integration points"));
    s2.id = QStringLiteral("search");
    s2.badgeText = QStringLiteral("Tool");
    s2.durationMs = 340;
    s2.expanded = true;
    s2.detailMarkdown = true;
    s2.detail = QStringLiteral(
        "Matched 2 owning surfaces:\n\n"
        "- `MarkdownView` renders streaming CommonMark inside expanded steps\n"
        "- `ProgressRing` drives non-blocking **Running** node state");
    s2.codeLanguage = QStringLiteral("cpp");
    s2.code = QStringLiteral(
        "chain->setStepStatus(1, ThoughtChain::StepStatus::Completed, 340);\n"
        "chain->appendStepDetail(2, deltaChunk);");

    ThoughtStep s3(QStringLiteral("Synthesize Fluent patch"), ThoughtChain::StepStatus::Running,
        QStringLiteral("Streaming component implementation and PySide6 manifest"));
    s3.id = QStringLiteral("code");
    s3.badgeText = QStringLiteral("Code");

    ThoughtStep s4(QStringLiteral("Run verification gates"), ThoughtChain::StepStatus::Pending,
        QStringLiteral("Check C++ boundaries, PySide6 policy, and Studio codegen"));
    s4.id = QStringLiteral("verify");
    s4.badgeText = QStringLiteral("Verify");

    const QVector<ThoughtStep> steps = {s1, s2, s3, s4};

    auto renderPair = [&](FluentElement::Theme theme, const QString& themeTitle) -> QImage {
        FluentElement::setTheme(theme);
        const bool isDark = theme == FluentElement::Dark;
        const QColor bg = isDark ? QColor(QStringLiteral("#202020")) : QColor(QStringLiteral("#F3F3F3"));
        const QColor fg = isDark ? QColor(Qt::white) : QColor(QStringLiteral("#1A1A1A"));

        auto makeCard = [&](const QString& label, bool useThoughtChain) -> QImage {
            QWidget host;
            host.setFixedSize(500, 760);
            host.setFocusPolicy(Qt::StrongFocus);
            host.setAutoFillBackground(true);
            QPalette p = host.palette();
            p.setColor(QPalette::Window, bg);
            host.setPalette(p);

            auto* layout = new QVBoxLayout(&host);
            layout->setContentsMargins(14, 12, 14, 14);
            layout->setSpacing(8);

            auto* title = new Label(label, &host);
            title->setFluentTypography(Typography::FontRole::BodyStrong);
            layout->addWidget(title);

            if (useThoughtChain) {
                auto* chain = new ThoughtChain(QStringLiteral("Reasoning chain"), &host);
                chain->setSteps(steps);
                layout->addWidget(chain);

                auto* compactChain = new ThoughtChain(QStringLiteral("Compact & diagnostic states"), &host);
                compactChain->setCompact(true);
                ThoughtStep w1(QStringLiteral("Retry with cached schema"), ThoughtChain::StepStatus::Warning);
                w1.durationMs = 95;
                w1.badgeText = QStringLiteral("Retry");
                ThoughtStep e1(QStringLiteral("Remote lint server unreachable"), ThoughtChain::StepStatus::Error);
                e1.durationMs = 420;
                e1.badgeText = QStringLiteral("Net");
                ThoughtStep k1(QStringLiteral("Optional upload skipped"), ThoughtChain::StepStatus::Skipped);
                compactChain->setSteps({w1, e1, k1});
                layout->addWidget(compactChain);
                layout->addStretch(1);
            } else {
                auto* tree = new QTreeWidget(&host);
                tree->setHeaderHidden(true);
                QPalette tp = tree->palette();
                tp.setColor(QPalette::Base, isDark ? QColor(QStringLiteral("#2D2D2D")) : QColor(Qt::white));
                tp.setColor(QPalette::Text, fg);
                tree->setPalette(tp);

                auto* root = new QTreeWidgetItem(tree, QStringList{QStringLiteral("Thought process (1/4 steps)")});
                new QTreeWidgetItem(root, QStringList{QStringLiteral("[DONE] Analyze workspace tokens (180 ms)")});
                auto* n2 = new QTreeWidgetItem(root,
                    QStringList{QStringLiteral("[DONE] Search codebase symbols (340 ms)")});
                new QTreeWidgetItem(n2,
                    QStringList{QStringLiteral("Matched MarkdownView and ProgressRing; raw plain text only")});
                new QTreeWidgetItem(root, QStringList{QStringLiteral("[...] Synthesize Fluent patch")});
                new QTreeWidgetItem(root, QStringList{QStringLiteral("[ ] Run verification gates")});
                root->setExpanded(true);
                n2->setExpanded(true);
                layout->addWidget(tree, 1);
            }

            host.show();
            host.setFocus(Qt::OtherFocusReason);
            QApplication::processEvents();
            QTest::qWait(20);
            QImage img = host.grab().toImage();
            host.hide();
            QApplication::processEvents();
            img.setDevicePixelRatio(1.0);
            return img;
        };

        const QImage before = makeCard(QStringLiteral("BEFORE: Raw QTreeWidget (%1)").arg(themeTitle), false);
        const QImage after = makeCard(QStringLiteral("AFTER: Fluent ThoughtChain (%1)").arg(themeTitle), true);
        const int gap = 20;
        QImage row(before.width() + gap + after.width(), qMax(before.height(), after.height()),
            QImage::Format_ARGB32_Premultiplied);
        row.fill(bg);
        QPainter painter(&row);
        painter.drawImage(0, 0, before);
        painter.drawImage(before.width() + gap, 0, after);
        return row;
    };

    const QImage lightRow = renderPair(FluentElement::Light, QStringLiteral("Light"));
    const QImage darkRow = renderPair(FluentElement::Dark, QStringLiteral("Dark"));
    fluent::MotionPolicy::instance().setMode(restore.prevMotion);
    FluentElement::setTheme(FluentElement::Light);

    const int rowGap = 20;
    QImage combined(qMax(lightRow.width(), darkRow.width()), lightRow.height() + rowGap + darkRow.height(),
        QImage::Format_ARGB32_Premultiplied);
    combined.fill(QColor(QStringLiteral("#181818")));
    {
        QPainter p(&combined);
        p.drawImage(0, 0, lightRow);
        p.drawImage(0, lightRow.height() + rowGap, darkRow);
    }

    if (!captureDir.isEmpty()) {
        ASSERT_TRUE(QDir().mkpath(captureDir));
        EXPECT_TRUE(combined.save(captureDir + QStringLiteral("/p1-thought-chain-compare.png")));
        return;
    }
    EXPECT_FALSE(combined.isNull());

    QWidget previewWindow;
    previewWindow.setWindowTitle(QStringLiteral("ThoughtChain VisualCheck"));
    previewWindow.resize(540, 620);
    auto* previewLayout = new QVBoxLayout(&previewWindow);
    previewLayout->setContentsMargins(16, 16, 16, 16);
    auto* previewChain = new ThoughtChain(QStringLiteral("Reasoning chain"), &previewWindow);
    previewChain->setSteps(steps);
    previewLayout->addWidget(previewChain);
    previewLayout->addStretch(1);
    previewWindow.show();
    qApp->exec();
}
