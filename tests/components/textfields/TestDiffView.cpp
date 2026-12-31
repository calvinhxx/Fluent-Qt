#include <FluentQt/TextFields.h>
#include <gtest/gtest.h>

#include <QApplication>
#include <QClipboard>
#include <QImage>
#include <QKeyEvent>
#include <QPalette>
#include <QPointer>
#include <QScopeGuard>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>

#include "components/basicinput/Button.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/scrolling/ScrollView.h"
#include "QtTestEnvironment.h"

using fluent::textfields::DiffView;

TEST(DiffViewTest, Contract_ReviewRequestsDoNotApplyEditsAndStateSurvivesLayoutChanges)
{
    using State = DiffView::ReviewState;
    DiffView view;
    view.setOriginalText("old\nsame\nend\n");
    view.setModifiedText("new\nsame\nfinish\n");
    const auto patch = view.unifiedPatch();
    ASSERT_EQ(view.hunkCount(), 2);
    QSignalSpy requested(&view, &DiffView::hunkDecisionRequested);
    QSignalSpy notes(&view, &DiffView::lineAnnotationChanged);
    EXPECT_FALSE(view.requestHunkDecision(2, true));
    EXPECT_FALSE(view.setHunkReviewState(-1, State::Rejected));
    EXPECT_TRUE(view.requestHunkDecision(1, false));
    ASSERT_EQ(requested.size(), 1);
    EXPECT_EQ(requested.first().first().toInt(), 1);
    EXPECT_FALSE(requested.first().last().toBool());
    EXPECT_EQ(view.hunkReviewState(1), State::Unreviewed);
    EXPECT_TRUE(view.setHunkReviewState(0, State::Accepted));
    EXPECT_TRUE(view.setHunkReviewState(1, State::Rejected));
    EXPECT_FALSE(view.setLineAnnotation(0, "Invalid"));
    EXPECT_FALSE(view.setLineAnnotation(4, "Invalid", true));
    EXPECT_TRUE(view.setLineAnnotation(3, "Check this"));
    EXPECT_TRUE(view.setLineAnnotation(3, "Check this"));
    EXPECT_TRUE(view.setLineAnnotation(3, "Obsolete", true));
    EXPECT_EQ(notes.size(), 2);
    view.setViewMode(DiffView::ViewMode::Unified);
    view.setContextLines(1);
    EXPECT_EQ(view.hunkReviewState(0), State::Accepted);
    EXPECT_EQ(view.hunkReviewState(1), State::Rejected);
    EXPECT_EQ(view.lineAnnotation(3), "Check this");
    EXPECT_EQ(view.lineAnnotation(3, true), "Obsolete");
    EXPECT_TRUE(view.accessibleDescription().contains("Check this"));
    EXPECT_EQ(view.unifiedPatch(), patch);
    EXPECT_TRUE(view.setHunkReviewState(1, State::Reviewed));
    EXPECT_TRUE(view.setLineAnnotation(3, {}));
    EXPECT_TRUE(view.lineAnnotation(3).isEmpty());
    ASSERT_TRUE(view.setLineAnnotation(2, "Previous version"));
    QObject::connect(&view, &DiffView::modifiedTextChanged, &view, [&] {
        EXPECT_TRUE(view.hunkPatch(1).isEmpty());
        EXPECT_TRUE(view.unifiedPatch().isEmpty());
        EXPECT_FALSE(view.requestHunkDecision(1, true));
        EXPECT_EQ(view.hunkReviewState(0), State::Unreviewed);
        EXPECT_TRUE(view.lineAnnotation(2).isEmpty());
        EXPECT_TRUE(view.lineAnnotation(3, true).isEmpty());
    });
    view.setModifiedText("different");
    EXPECT_EQ(view.hunkReviewState(0), State::Unreviewed);
    EXPECT_TRUE(view.lineAnnotation(3, true).isEmpty());
}

TEST(DiffViewTest, Contract_CodeFontResizesRowsWithoutRecomputingOrLosingReview)
{
    auto& registry = fluent::ThemeRegistry::instance();
    const auto saved = registry.extendedSnapshot();
    const auto savedCodeFont = registry.codeFontFamilyOverride();
    const auto restore = qScopeGuard([&] {
        registry.setCodeFontFamilyOverride(savedCodeFont);
        registry.applyExtendedSnapshot(saved);
    });
    registry.resetToDefaults();
    DiffView view;
    view.setTexts("old", "new");
    view.show();
    ASSERT_TRUE(view.setHunkReviewState(0, DiffView::ReviewState::Reviewed));
    auto* canvas = view.findChild<QWidget*>(QStringLiteral("fluentDiffViewViewport"));
    ASSERT_NE(canvas, nullptr);
    const int initialHeight = canvas->height();
    const int initialSize = canvas->font().pixelSize();
    QSignalSpy computed(&view, &DiffView::diffComputed);
    registry.setCodeFontFamilyOverride(QStringLiteral("Example Mono"));
    registry.setFontScale(2.0);
    QApplication::processEvents();
    EXPECT_EQ(canvas->font().family(), QStringLiteral("Example Mono"));
    EXPECT_EQ(canvas->font().pixelSize(), 2 * initialSize);
    EXPECT_GT(canvas->height(), initialHeight);
    EXPECT_EQ(view.hunkReviewState(0), DiffView::ReviewState::Reviewed);
    EXPECT_TRUE(computed.isEmpty());
}

TEST(DiffViewTest, FileNamesArePlainText)
{
    DiffView view;
    view.setOriginalTitle(QStringLiteral("a/<b>name</b>"));
    auto* title = view.findChild<fluent::textfields::Label*>(QStringLiteral("fluentDiffViewTitleLabel"));
    ASSERT_NE(title, nullptr);
    EXPECT_EQ(title->textFormat(), Qt::PlainText);
    EXPECT_TRUE(title->text().contains(QStringLiteral("<b>name</b>")));
}

TEST(DiffViewTest, Contract_SetTextsPublishesBothInputsBeforeComputingOnce)
{
    DiffView view;
    QSignalSpy left(&view, &DiffView::originalTextChanged);
    QSignalSpy right(&view, &DiffView::modifiedTextChanged);
    QSignalSpy computed(&view, &DiffView::diffComputed);
    QObject::connect(&view, &DiffView::originalTextChanged, &view, [&] {
        EXPECT_EQ(view.modifiedText(), QStringLiteral("new"));
    });
    view.setTexts("old", "new");
    view.setTexts("old", "new");
    EXPECT_EQ(left.count(), 1);
    EXPECT_EQ(right.count(), 1);
    ASSERT_EQ(computed.count(), 1);
    EXPECT_EQ(view.hunkCount(), 1);
    view.setTexts("new", "new");
    EXPECT_EQ(left.count(), 2);
    EXPECT_EQ(right.count(), 1);
    EXPECT_EQ(computed.count(), 2);
    EXPECT_EQ(view.hunkCount(), 0);
}

TEST(DiffViewTest, SetTextsHandlesReplacementOrDestructionDuringTheFirstNotification)
{
    DiffView view;
    QSignalSpy right(&view, &DiffView::modifiedTextChanged);
    QSignalSpy computed(&view, &DiffView::diffComputed);
    QObject::connect(&view, &DiffView::originalTextChanged, &view, [&] { view.setModifiedText("replacement"); });
    view.setTexts("old", "superseded");
    ASSERT_EQ(right.count(), 1);
    EXPECT_EQ(right.first().first().toString(), QStringLiteral("replacement"));
    EXPECT_EQ(computed.count(), 1);

    QPointer<DiffView> temporary = new DiffView;
    QObject::connect(temporary.data(), &DiffView::originalTextChanged, &view, [&] { delete temporary.data(); });
    temporary->setTexts("old", "new");
    EXPECT_TRUE(temporary.isNull());
}

TEST(DiffViewTest, Contract_DiffComputedCanNavigateOrDestroyWithoutDuplicateHunkChanges)
{
    DiffView view;
    view.setOriginalText("old\nsame\nend");
    view.setModifiedText(view.originalText());
    QSignalSpy changes(&view, &DiffView::currentHunkChanged);
    QObject::connect(&view, &DiffView::diffComputed, &view, [&] { EXPECT_TRUE(view.jumpToHunk(1)); });
    view.setModifiedText("new\nsame\nfinish");
    ASSERT_EQ(changes.size(), 1);
    EXPECT_EQ(changes.first().first().toInt(), 1);

    QPointer<DiffView> temporary = new DiffView;
    QObject::connect(temporary.data(), &DiffView::diffComputed, &view, [&] { delete temporary.data(); });
    temporary->setModifiedText("anything");
    EXPECT_TRUE(temporary.isNull());
}

TEST(DiffViewTest, Contract_HunkPatchesApplyToTheOriginalWithoutEarlierInsertions)
{
    DiffView view;
    view.setOriginalText("a\r\nb\r\nend");
    view.setModifiedText("prefix\r\na\r\nb\r\nfinish");
    ASSERT_EQ(view.hunkCount(), 2);
    EXPECT_TRUE(view.hunkPatch(-1).isEmpty());
    EXPECT_FALSE(view.copyHunk(2));
    EXPECT_TRUE(view.hunkPatch(0).contains("+prefix\r\n"));
    EXPECT_FALSE(view.hunkPatch(0).contains("+finish"));
    EXPECT_FALSE(view.hunkPatch(1).contains("+prefix"));
    view.setContextLines(0);
    const auto second = view.hunkPatch(1);
    EXPECT_TRUE(second.contains("@@ -3,1 +3,1 @@"));
    EXPECT_TRUE(second.contains("-end\n\\ No newline at end of file"));
    EXPECT_TRUE(second.contains("+finish\n\\ No newline at end of file"));
    view.setOriginalText("a\rb\rc\r");
    view.setModifiedText("A\rb\rC\r");
    EXPECT_TRUE(view.hunkPatch(1).contains("+a\rb\rC\r"));
}

TEST(DiffViewTest, Contract_UnifiedNotesFillViewportOnFirstShow)
{
    QWidget host;
    DiffView view(&host);
    view.setOriginalText("old\nsame");
    view.setModifiedText("new\nsame");
    view.setViewMode(DiffView::ViewMode::Unified);
    ASSERT_TRUE(view.setLineAnnotation(2, "Original", true));
    ASSERT_TRUE(view.setLineAnnotation(2, "Modified"));
    host.resize(750, 300);
    view.setGeometry(host.rect());
    host.show();
    QApplication::processEvents();
    auto* scroll = view.findChild<fluent::scrolling::ScrollView*>();
    auto* canvas = view.findChild<QWidget*>("fluentDiffViewViewport");
    ASSERT_TRUE(scroll && canvas);
    EXPECT_EQ(canvas->width(), scroll->viewport()->width());
    ASSERT_TRUE(view.setLineAnnotation(2, QString(240, QChar('W')), true));
    EXPECT_GT(canvas->width(), scroll->viewport()->width());
    ASSERT_TRUE(view.setLineAnnotation(2, {}, true));
    EXPECT_EQ(canvas->width(), scroll->viewport()->width());
}

TEST(DiffViewTest, NarrowHeaderPreservesActionsAndRestoresSingleRow)
{
    QWidget host;
    host.resize(780, 240);
    DiffView view(&host);
    view.setOriginalText("rpm=900");
    view.setModifiedText("rpm=1200");
    view.setOriginalTitle(QString(250, QLatin1Char('a')));
    auto* header = view.findChild<QWidget*>("fluentDiffViewHeader");
    auto* title = view.findChild<QWidget*>("fluentDiffViewTitleLabel");
    auto* copy = view.findChild<fluent::basicinput::Button*>("fluentDiffViewCopyButton");
    ASSERT_TRUE(header && title && copy);
    host.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));
    for (int width : {780, 260, 300, 780}) {
        SCOPED_TRACE(width);
        view.resize(width, 240);
        ASSERT_TRUE(tests::support::waitForStableLayouts({&view, header}));
        EXPECT_EQ(view.width(), width);
        EXPECT_EQ(title->geometry().bottom() < copy->geometry().top(), width <= 300);
        for (auto* button : header->findChildren<fluent::basicinput::Button*>()) {
            EXPECT_TRUE(header->rect().contains(button->geometry()));
            EXPECT_GE(button->width(), button->minimumSizeHint().width());
        }
    }
}

TEST(DiffViewTest, Contract_HeaderReflowsWithoutAWindowResize)
{
    DiffView view;
    view.setOriginalText("a");
    view.setModifiedText("b");
    auto* title = view.findChild<QWidget*>("fluentDiffViewTitleLabel");
    auto* copy = view.findChild<QWidget*>("fluentDiffViewCopyButton");
    ASSERT_TRUE(title && copy);
    view.resize(490, 240);
    view.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&view));
    const auto stacked = [&] { return title->geometry().bottom() < copy->geometry().top(); };
    const bool initiallyStacked = stacked();
    view.setOriginalText(QStringLiteral("a\n").repeated(6000));
    view.setModifiedText(QStringLiteral("b\n").repeated(6000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return stacked() && title->width() > 90; }));
    EXPECT_EQ(view.width(), 490);
    view.setOriginalText("a");
    view.setModifiedText("b");
    ASSERT_TRUE(QTest::qWaitFor([&] { return stacked() == initiallyStacked; }));
}

TEST(DiffViewTest, Contract_DefaultsInheritanceAndNoOpSignals)
{
    static_assert(std::is_base_of<QWidget, DiffView>::value, "DiffView must inherit QWidget");
    static_assert(std::is_base_of<fluent::FluentElement, DiffView>::value, "DiffView must inherit FluentElement");
    static_assert(std::is_base_of<fluent::QMLPlus, DiffView>::value, "DiffView must inherit QMLPlus");

    DiffView view;
    EXPECT_EQ(view.viewMode(), DiffView::ViewMode::SideBySide);
    EXPECT_FALSE(view.isUnified());
    EXPECT_TRUE(view.isLineNumbersVisible());
    EXPECT_TRUE(view.isWordDiffEnabled());
    EXPECT_EQ(view.contextLines(), -1);
    EXPECT_EQ(view.language(), QStringLiteral("plain"));
    EXPECT_EQ(view.hunkCount(), 0);
    EXPECT_EQ(view.currentHunkIndex(), -1);

    QSignalSpy origSpy(&view, &DiffView::originalTextChanged);
    QSignalSpy modSpy(&view, &DiffView::modifiedTextChanged);
    QSignalSpy langSpy(&view, &DiffView::languageChanged);
    QSignalSpy modeSpy(&view, &DiffView::viewModeChanged);
    QSignalSpy lineSpy(&view, &DiffView::lineNumbersVisibleChanged);
    QSignalSpy wordSpy(&view, &DiffView::wordDiffEnabledChanged);
    QSignalSpy ctxSpy(&view, &DiffView::contextLinesChanged);

    view.setOriginalText(QStringLiteral("alpha\nbeta"));
    view.setOriginalText(QStringLiteral("alpha\nbeta"));
    EXPECT_EQ(origSpy.count(), 1);

    view.setModifiedText(QStringLiteral("alpha\ngamma"));
    view.setModifiedText(QStringLiteral("alpha\ngamma"));
    EXPECT_EQ(modSpy.count(), 1);

    view.setLanguage(QStringLiteral(" C++ "));
    view.setLanguage(QStringLiteral("cpp"));
    EXPECT_EQ(langSpy.count(), 1);
    EXPECT_EQ(view.language(), QStringLiteral("cpp"));

    view.setViewMode(DiffView::ViewMode::Unified);
    view.setViewMode(DiffView::ViewMode::Unified);
    EXPECT_EQ(modeSpy.count(), 1);
    EXPECT_TRUE(view.isUnified());

    view.setLineNumbersVisible(false);
    view.setLineNumbersVisible(false);
    EXPECT_EQ(lineSpy.count(), 1);

    view.setWordDiffEnabled(false);
    view.setWordDiffEnabled(false);
    EXPECT_EQ(wordSpy.count(), 1);

    view.setContextLines(-5);
    view.setContextLines(-1);
    EXPECT_EQ(ctxSpy.count(), 0);
    view.setContextLines(2);
    view.setContextLines(2);
    EXPECT_EQ(ctxSpy.count(), 1);
}

TEST(DiffViewTest, Contract_DiffComputationContextFoldingHunkJumpAndUnifiedPatch)
{
    DiffView view;
    view.resize(680, 220);

    QStringList before;
    QStringList after;
    for (int i = 1; i <= 20; ++i) {
        before << QStringLiteral("line %1").arg(i);
        after << QStringLiteral("line %1").arg(i);
    }
    before[1] = QStringLiteral("int count = 1;");
    after[1] = QStringLiteral("int count = 42;");
    after.insert(17, QStringLiteral("// added note"));

    view.setOriginalTitle(QStringLiteral("v1.cpp"));
    view.setModifiedTitle(QStringLiteral("v2.cpp"));
    view.setLanguage(QStringLiteral("cpp"));
    view.setOriginalText(before.join(QLatin1Char('\n')));
    view.setModifiedText(after.join(QLatin1Char('\n')));

    EXPECT_EQ(view.removedLineCount(), 1);
    EXPECT_EQ(view.addedLineCount(), 2);
    EXPECT_EQ(view.hunkCount(), 2);
    EXPECT_EQ(view.currentHunkIndex(), 0);

    // Full view has all lines; folded view reduces unchanged middle rows.
    const int fullRows = view.visibleRowCount();
    view.setContextLines(1);
    const int foldedRows = view.visibleRowCount();
    EXPECT_LT(foldedRows, fullRows);

    QSignalSpy hunkSpy(&view, &DiffView::currentHunkChanged);
    EXPECT_TRUE(view.jumpToNextHunk());
    EXPECT_EQ(view.currentHunkIndex(), 1);
    EXPECT_TRUE(view.jumpToNextHunk()); // wraps to 0
    EXPECT_EQ(view.currentHunkIndex(), 0);
    EXPECT_TRUE(view.jumpToPreviousHunk()); // wraps to 1
    EXPECT_EQ(view.currentHunkIndex(), 1);
    EXPECT_EQ(hunkSpy.count(), 3);

    const QString patch = view.unifiedPatch();
    EXPECT_TRUE(patch.contains(QStringLiteral("--- v1.cpp")));
    EXPECT_TRUE(patch.contains(QStringLiteral("+++ v2.cpp")));
    EXPECT_TRUE(patch.contains(QStringLiteral("-int count = 1;")));
    EXPECT_TRUE(patch.contains(QStringLiteral("+int count = 42;")));
    EXPECT_TRUE(patch.contains(QStringLiteral("+// added note")));

    QSignalSpy copySpy(&view, &DiffView::copyFinished);
    view.copyUnifiedPatch();
    EXPECT_EQ(copySpy.count(), 1);
    EXPECT_TRUE(copySpy.last().at(0).toBool());
    EXPECT_EQ(QApplication::clipboard()->text(), patch);
}

TEST(DiffViewTest, Contract_ThemeSwitchAndRendersAcrossModes)
{
    const auto previousTheme = fluent::FluentElement::currentTheme();
    DiffView view;
    view.resize(700, 320);
    view.setLanguage(QStringLiteral("python"));
    view.setOriginalText(QStringLiteral("def greet(name):\n    return f'hi {name}'\n"));
    view.setModifiedText(QStringLiteral("def greet(name, role='user'):\n    return f'hello {name} ({role})'\n"));
    view.show();
    QApplication::processEvents();

    auto* viewport = view.findChild<QWidget*>(QStringLiteral("fluentDiffViewViewport"));
    ASSERT_NE(viewport, nullptr);
    auto* scroll = view.findChild<fluent::scrolling::ScrollView*>(QStringLiteral("fluentDiffViewScrollView"));
    ASSERT_NE(scroll, nullptr);
    for (auto theme :
        {fluent::FluentElement::Light, fluent::FluentElement::Dark, fluent::FluentElement::HighContrast}) {
        fluent::FluentElement::setTheme(theme);
        QApplication::processEvents();
        EXPECT_FALSE(scroll->viewport()->autoFillBackground());
        EXPECT_EQ(scroll->viewport()->palette().brush(QPalette::Base).style(), Qt::NoBrush);
        view.setViewMode(DiffView::ViewMode::SideBySide);
        const QImage sideShot = viewport->grab().toImage();
        EXPECT_FALSE(sideShot.isNull());
        const QRgb marginPx = sideShot.pixel(8, 2);
        if (theme == fluent::FluentElement::Light) {
            EXPECT_GT(qGray(marginPx), 200);
        } else if (theme == fluent::FluentElement::Dark) {
            EXPECT_LT(qGray(marginPx), 80);
            EXPECT_GT(qGray(marginPx), 10);
        }
        view.setViewMode(DiffView::ViewMode::Unified);
        EXPECT_FALSE(view.grab().isNull());
    }

    // Verify F7 keyboard navigation advances active hunk.
    QKeyEvent f7(QEvent::KeyPress, Qt::Key_F7, Qt::NoModifier);
    QApplication::sendEvent(&view, &f7);
    EXPECT_EQ(view.currentHunkIndex(), 0);

    fluent::FluentElement::setTheme(previousTheme);
}

TEST(DiffViewTest, Contract_PatchPrefixesInSourceDoNotColorUnchangedLines)
{
    DiffView view;
    view.resize(640, 250);
    view.setOriginalText(QStringLiteral("+A\n-B\n@@ header\noriginal"));
    view.setModifiedText(QStringLiteral("+A\n-B\n@@ header\nmodified"));
    view.show();
    auto* canvas = view.findChild<QWidget*>(QStringLiteral("fluentDiffViewViewport"));
    ASSERT_NE(canvas, nullptr);
    const auto previousTheme = fluent::FluentElement::currentTheme();
    for (auto theme :
        {fluent::FluentElement::Light, fluent::FluentElement::Dark, fluent::FluentElement::HighContrast}) {
        SCOPED_TRACE(theme);
        fluent::FluentElement::setTheme(theme);
        for (auto mode : {DiffView::ViewMode::SideBySide, DiffView::ViewMode::Unified}) {
            SCOPED_TRACE(static_cast<int>(mode));
            view.setViewMode(mode);
            view.setLanguage(QStringLiteral("plain"));
            QApplication::processEvents();
            const auto plain = canvas->grab().toImage();
            EXPECT_FALSE(plain.isNull());
            for (const auto& language : {QStringLiteral("diff"), QStringLiteral("patch")}) {
                SCOPED_TRACE(language.toStdString());
                view.setLanguage(language);
                EXPECT_EQ(canvas->grab().toImage(), plain);
            }
        }
    }
    fluent::FluentElement::setTheme(previousTheme);
}

TEST(DiffViewTest, Contract_DistantEditsKeepSharedLinesAndRefreshWidthWhenFolded)
{
    QStringList lines;
    for (int i = 0; i < 600; ++i)
        lines.append(QStringLiteral("line %1").arg(i));
    lines[300] = QString(200, QLatin1Char('W'));
    DiffView view;
    view.resize(500, 240);
    view.setOriginalText(lines.join(QLatin1Char('\n')));
    lines.first() = QStringLiteral("first");
    lines.last() = QStringLiteral("last");
    view.setModifiedText(lines.join(QLatin1Char('\n')));
    EXPECT_EQ(view.addedLineCount(), 2);
    EXPECT_EQ(view.removedLineCount(), 2);
    ASSERT_EQ(view.hunkCount(), 2);
    view.show();
    QApplication::processEvents();
    EXPECT_TRUE(view.jumpToHunk(1));
    auto* scroll = view.findChild<fluent::scrolling::ScrollView*>();
    ASSERT_NE(scroll, nullptr);
    QSignalSpy recomputed(&view, &DiffView::diffComputed);
    for (auto mode : {DiffView::ViewMode::Unified, DiffView::ViewMode::SideBySide}) {
        view.setViewMode(mode);
        view.jumpToHunk(1);
        const int offset = scroll->verticalScrollBar()->value();
        ASSERT_GT(offset, 0);
        view.setLanguage(mode == DiffView::ViewMode::Unified ? QStringLiteral("cpp") : QStringLiteral("python"));
        EXPECT_EQ(view.currentHunkIndex(), 1);
        EXPECT_EQ(scroll->verticalScrollBar()->value(), offset);
    }
    EXPECT_TRUE(recomputed.isEmpty());
    auto* canvas = view.findChild<QWidget*>(QStringLiteral("fluentDiffViewViewport"));
    ASSERT_NE(canvas, nullptr);
    const int wide = canvas->width();
    view.setContextLines(1);
    EXPECT_LT(canvas->width(), wide);
    view.setContextLines(-1);
    EXPECT_EQ(canvas->width(), wide);
    view.setViewMode(DiffView::ViewMode::Unified);
    EXPECT_LT(canvas->width(), wide);
}
