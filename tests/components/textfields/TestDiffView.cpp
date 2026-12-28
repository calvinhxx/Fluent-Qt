#include <FluentQt/TextFields.h>
#include <gtest/gtest.h>

#include <QApplication>
#include <QClipboard>
#include <QImage>
#include <QKeyEvent>
#include <QPalette>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>

#include "components/basicinput/Button.h"
#include "components/foundation/FluentElement.h"
#include "components/scrolling/ScrollView.h"
#include "QtTestEnvironment.h"

using fluent::textfields::DiffView;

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
