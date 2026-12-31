#include <gtest/gtest.h>
#include <QApplication>
#include <QClipboard>
#include <QPointer>
#include <QPainter>
#include <QScopeGuard>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTest>
#include <QTextDocument>
#include <QTextBlock>
#include <QTextCursor>
#include <QVBoxLayout>
#if defined(Q_OS_WIN)
#include <qt_windows.h>
#undef small
#include <chrono>
#include <future>
#include <thread>
#endif

#include <FluentQt/TextFields.h>
#include "components/textfields/private/CodeHighlighter_p.h"
#include "compatibility/private/ClipboardCompat_p.h"
#include "components/basicinput/Button.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/scrolling/ScrollView.h"
#include "design/Oklch.h"

using fluent::textfields::CodeBlock;
using fluent::textfields::Label;
using fluent::basicinput::Button;
using fluent::scrolling::ScrollView;

namespace {
class CodeBlockTest : public testing::Test {
protected:
    void SetUp() override
    {
        previousTheme = fluent::FluentElement::currentTheme();
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }
    void TearDown() override { fluent::FluentElement::setTheme(previousTheme); }
    fluent::FluentElement::Theme previousTheme;
};
} // namespace

TEST_F(CodeBlockTest, Contract_CodeFamilyAndScaleRefreshExistingBlocks)
{
    auto& registry = fluent::ThemeRegistry::instance();
    const auto saved = registry.extendedSnapshot();
    const auto savedCodeFont = registry.codeFontFamilyOverride();
    const auto restore = qScopeGuard([&] {
        registry.setCodeFontFamilyOverride(savedCodeFont);
        registry.applyExtendedSnapshot(saved);
    });
    registry.resetToDefaults();
    CodeBlock block(QStringLiteral("const int width = 4;"));
    block.setLanguage(QStringLiteral("cpp"));
    block.show();
    auto* body = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(body, nullptr);
    const auto initial = body->font();
    const auto initialHeight = body->heightForWidth(500);
    const auto markup = body->text();
    body->setSelection(0, 5);
    ASSERT_TRUE(body->hasSelectedText());
    const auto selected = body->selectedText();
    registry.setCodeFontFamilyOverride(QStringLiteral("Example Mono"));
    const auto revision = registry.revision();
    registry.setCodeFontFamilyOverride(QStringLiteral("  Example Mono  "));
    EXPECT_EQ(registry.revision(), revision);
    registry.setFontScale(1.5);
    QApplication::processEvents();
    EXPECT_EQ(body->font().family(), QStringLiteral("Example Mono"));
    EXPECT_EQ(body->font().pixelSize(), qRound(initial.pixelSize() * 1.5));
    EXPECT_GT(body->heightForWidth(500), initialHeight);
    EXPECT_EQ(body->text(), markup);
    EXPECT_EQ(body->selectedText(), selected);
    EXPECT_TRUE(registry.fontFamilyOverride().isEmpty());
    registry.applyExtendedSnapshot(saved);
    EXPECT_EQ(registry.codeFontFamilyOverride(), QStringLiteral("Example Mono"));
    registry.resetToDefaults();
    EXPECT_TRUE(registry.codeFontFamilyOverride().isEmpty());
    EXPECT_EQ(body->font().family(), initial.family());
    EXPECT_EQ(body->heightForWidth(500), initialHeight);
}

TEST_F(CodeBlockTest, Contract_HighlightColorsFollowContrastPaletteAndCollapsedThemeChanges)
{
    using fluent::FluentElement;
    auto& registry = fluent::ThemeRegistry::instance();
    const auto saved = registry.extendedSnapshot();
    const auto restore = qScopeGuard([&] { registry.applyExtendedSnapshot(saved); });
    CodeBlock block(QStringLiteral("int answer = 42;"));
    block.setLanguage(QStringLiteral("cpp"));
    block.show();
    auto* body = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(body, nullptr);
    const auto light = body->text();
    block.setExpandedAnimated(false, false);
    FluentElement::setTheme(FluentElement::Dark);
    block.setExpandedAnimated(true, false);
    EXPECT_NE(body->text(), light);

    FluentElement::setTheme(FluentElement::HighContrast);
    auto palette = registry.colors(FluentElement::HighContrast);
    palette.textPrimary = QColor(QStringLiteral("#abcdef"));
    registry.setColors(FluentElement::HighContrast, palette);
    EXPECT_TRUE(body->text().contains(palette.textPrimary.name()));
    FluentElement::setTheme(FluentElement::Light);
    EXPECT_EQ(body->text(), light);
}

TEST_F(CodeBlockTest, SmallPublicContractNormalizesValuesAndDoesNotRepeatSignals)
{
    CodeBlock block;
    EXPECT_TRUE(block.isExpanded());
    EXPECT_TRUE(block.isWordWrapEnabled());
    EXPECT_EQ(block.maxVisibleLines(), 16);
    EXPECT_EQ(block.language(), QStringLiteral("plain"));
    auto* copy = block.findChild<Button*>(QStringLiteral("fluentCodeBlockCopyButton"));
    ASSERT_NE(copy, nullptr);
    EXPECT_FALSE(copy->isEnabled());
    QSignalSpy languageChanged(&block, &CodeBlock::languageChanged);
    block.setLanguage(QStringLiteral(" C++ "));
    block.setLanguage(QStringLiteral("cpp"));
    EXPECT_EQ(languageChanged.count(), 1);
    EXPECT_EQ(block.headerText(), QStringLiteral("C++"));
    block.setLanguage(QStringLiteral("py"));
    EXPECT_EQ(block.language(), QStringLiteral("python"));
    block.setLanguage(QStringLiteral(" Patch "));
    block.setLanguage(QStringLiteral("patch"));
    EXPECT_EQ(block.language(), QStringLiteral("patch"));
    EXPECT_EQ(languageChanged.count(), 3);
    EXPECT_EQ(block.headerText(), QStringLiteral("Diff"));
    block.setLanguage(QStringLiteral("diff"));
    EXPECT_EQ(block.language(), QStringLiteral("diff"));
    EXPECT_EQ(languageChanged.count(), 4);
    EXPECT_EQ(block.headerText(), QStringLiteral("Diff"));
    block.setLanguage(QStringLiteral("JSON"));
    EXPECT_EQ(block.language(), QStringLiteral("json"));
    QSignalSpy limitChanged(&block, &CodeBlock::maxVisibleLinesChanged);
    block.setMaxVisibleLines(-1);
    block.setMaxVisibleLines(0);
    EXPECT_EQ(limitChanged.count(), 1);
    EXPECT_EQ(block.maxVisibleLines(), 0);
    QSignalSpy codeChanged(&block, &CodeBlock::codeChanged);
    block.setCode(QStringLiteral("{\"value\": 2}"));
    block.setCode(block.code());
    EXPECT_EQ(codeChanged.count(), 1);
    EXPECT_TRUE(copy->isEnabled());
}

TEST_F(CodeBlockTest, CopyAndSelectionPreserveSourceInHighlightedPlainAndHighContrastModes)
{
    const QString source = QStringLiteral("prefix\tType::Nested::Value, \"real\u200bvalue\";  \r\n\tsuffix");
    CodeBlock block(source);
    block.resize(420, block.sizeHint().height());
    block.show();
    auto* label = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(label, nullptr);
    QSignalSpy copied(&block, &CodeBlock::copyFinished);
    for (const QString& language : {QStringLiteral("cpp"), QStringLiteral("python"), QStringLiteral("qml"),
             QStringLiteral("html"), QStringLiteral("css"), QStringLiteral("js"), QStringLiteral("unknown")}) {
        SCOPED_TRACE(language.toStdString());
        block.setLanguage(language);
        for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::HighContrast}) {
            fluent::FluentElement::setTheme(theme);
            QApplication::processEvents();
            const auto previousCopies = copied.count();
            QApplication::clipboard()->setText(QStringLiteral("before button copy"));
            block.copy();
            ASSERT_EQ(copied.count(), previousCopies + 1);
            EXPECT_EQ(QApplication::clipboard()->text(), source);
            EXPECT_TRUE(copied.last().at(0).toBool());
            QApplication::clipboard()->setText(QStringLiteral("before keyboard copy"));
            QTest::keySequence(label, QKeySequence(QKeySequence::SelectAll));
            QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
            EXPECT_EQ(QApplication::clipboard()->text(), source);
            QTextDocument rendered;
            rendered.setHtml(label->text());
            const int end = rendered.toPlainText().indexOf(QStringLiteral("suffix"));
            label->setSelection(6, end - 6);
            QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
            EXPECT_EQ(QApplication::clipboard()->text(), source.mid(6, source.indexOf(QStringLiteral("suffix")) - 6));
        }
    }
}

TEST_F(CodeBlockTest, Contract_UnicodeWhitespacePreservesSelectionOffsetsAndKeyboardCopy)
{
    const QString source = QStringLiteral("+A\u3000\u3000B \u2003\u2003  \r\n-\t\"C\u202f\u2009D<&>\"\r\n\u3000\u3000");
    QString expected = source;
    expected.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\t'), QStringLiteral("    "));
    CodeBlock block(source);
    block.resize(420, block.sizeHint().height());
    block.show();
    auto* label = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(label, nullptr);
    for (const QString& language :
        {QStringLiteral("plain"), QStringLiteral("cpp"), QStringLiteral("python"), QStringLiteral("qml"),
            QStringLiteral("diff"), QStringLiteral("html"), QStringLiteral("css"), QStringLiteral("javascript")}) {
        SCOPED_TRACE(language.toStdString());
        block.setLanguage(language);
        QApplication::processEvents();
        QTextDocument rendered;
        rendered.setHtml(label->text());
        EXPECT_EQ(rendered.toPlainText(), expected);
        const int position = rendered.toPlainText().indexOf(QLatin1Char('B'));
        ASSERT_GE(position, 0);
        label->setSelection(position, 1);
        QApplication::clipboard()->setText(QStringLiteral("before selection copy"));
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("B"));
        QApplication::clipboard()->setText(QStringLiteral("before select all"));
        QTest::keySequence(label, QKeySequence(QKeySequence::SelectAll));
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_EQ(QApplication::clipboard()->text(), source);
    }
}

TEST_F(CodeBlockTest, Contract_PartialCopySkipsOnlySyntheticWrapPointsAtSelectionEdges)
{
    CodeBlock block(QStringLiteral("left,\tA\u200bB,right"));
    block.setLanguage(QStringLiteral("cpp"));
    block.resize(360, block.sizeHint().height());
    block.show();
    auto* label = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(label, nullptr);
    QTextDocument rendered;
    rendered.setHtml(label->text());
    const QString text = rendered.toPlainText();
    const int first = text.indexOf(QChar(0x200b));
    const int last = text.lastIndexOf(QChar(0x200b));
    ASSERT_EQ(text.count(QChar(0x200b)), 3);
    label->setSelection(first, last - first + 1);
    QApplication::clipboard()->setText(QStringLiteral("before partial copy"));
    QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
    EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("\tA\u200bB,"));
}

TEST_F(CodeBlockTest, CopyButtonIsKeyboardReachableAndDoesNotToggleFolding)
{
    CodeBlock block(QStringLiteral("answer = 42"));
    block.resize(400, block.sizeHint().height());
    block.show();
    QApplication::processEvents();
    auto* copy = block.findChild<Button*>(QStringLiteral("fluentCodeBlockCopyButton"));
    ASSERT_NE(copy, nullptr);
    EXPECT_NE(copy->focusPolicy(), Qt::NoFocus);
    EXPECT_FALSE(copy->accessibleName().isEmpty());
    QSignalSpy expanded(&block, &CodeBlock::expandedChanged);
    QTest::mouseClick(copy, Qt::LeftButton);
    EXPECT_TRUE(block.isExpanded());
    EXPECT_EQ(expanded.count(), 0);
    block.setExpandedAnimated(false, false);
    EXPECT_EQ(block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"))->focusPolicy(), Qt::NoFocus);
    copy->click();
    EXPECT_FALSE(block.isExpanded());
    EXPECT_EQ(QApplication::clipboard()->text(), block.code());
}

TEST_F(CodeBlockTest, CollapsedHeadersDoNotRetainAnOutlineAfterFocusMoves)
{
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    Button anchor(QStringLiteral("Outside source code"));
    CodeBlock first(QStringLiteral("first();"));
    CodeBlock second(QStringLiteral("second();"));
    layout->addWidget(&anchor);
    layout->addWidget(&first);
    layout->addWidget(&second);
    for (auto* block : {&first, &second}) {
        block->setAnimationEnabled(false);
        block->setExpanded(false);
        EXPECT_TRUE(block->headerButton()->hasFocusVisual());
    }
    window.resize(480, 200);
    window.show();
    window.activateWindow();
    ASSERT_TRUE(QTest::qWaitForWindowActive(&window));

    for (auto theme :
        {fluent::FluentElement::Light, fluent::FluentElement::Dark, fluent::FluentElement::HighContrast}) {
        SCOPED_TRACE(theme);
        fluent::FluentElement::setTheme(theme);
        anchor.setFocus(Qt::TabFocusReason);
        QApplication::processEvents();
        for (auto* block : {&first, &second}) {
            auto* header = block->headerButton();
            ASSERT_FALSE(header->hasFocus());
            const QImage idle = header->grab().toImage();
            header->setFocusVisual(false);
            EXPECT_EQ(header->grab().toImage(), idle);
            header->setFocusVisual(true);
        }
        const QImage idle = first.headerButton()->grab().toImage();
        first.headerButton()->setFocus(Qt::TabFocusReason);
        ASSERT_TRUE(first.headerButton()->hasFocus());
        EXPECT_NE(first.headerButton()->grab().toImage(), idle);
        QTest::keyClick(first.headerButton(), Qt::Key_Space);
        EXPECT_TRUE(first.isExpanded());
        QTest::keyClick(first.headerButton(), Qt::Key_Space);
        EXPECT_FALSE(first.isExpanded());
        second.headerButton()->setFocus(Qt::TabFocusReason);
        EXPECT_EQ(first.headerButton()->grab().toImage(), idle);
    }
}

TEST_F(CodeBlockTest, BoundedContentScrollsAndUnlimitedContentReflows)
{
    QWidget window;
    auto* layout = new QVBoxLayout(&window);
    layout->setAlignment(Qt::AlignTop);
    auto* block = new CodeBlock(QStringLiteral("result = fluentqt.Button.ButtonStyle.Accent\n").repeated(40), &window);
    block->setLanguage(QStringLiteral("python"));
    block->setLayoutDirection(Qt::RightToLeft);
    block->setMaxVisibleLines(5);
    layout->addWidget(block);
    window.resize(500, 800);
    window.show();
    QApplication::processEvents();
    auto* scroll = block->findChild<ScrollView*>(QStringLiteral("fluentCodeBlockScroll"));
    auto* label = block->findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(scroll, nullptr);
    ASSERT_NE(label, nullptr);
    EXPECT_EQ(scroll->layoutDirection(), Qt::LeftToRight);
    Label fiveLines;
    fiveLines.setFont(label->font());
    fiveLines.setTextFormat(Qt::RichText);
    fiveLines.setText(QStringLiteral("<span>x<br/>x<br/>x<br/>x<br/>x</span>"));
    const int fiveLineHeight = fiveLines.heightForWidth(label->width());
    EXPECT_GE(scroll->viewport()->height(), fiveLineHeight);
    EXPECT_LT(scroll->height(), label->height() / 2);
    EXPECT_GT(scroll->verticalScrollBar()->maximum(), 0);
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    EXPECT_GT(scroll->verticalScrollBar()->value(), 0);
    block->setCode(
        QStringLiteral("result = fluentqt.Button.ButtonStyle.Accent + fluentqt.Button.ButtonLayout.IconBefore\n")
            .repeated(3));
    EXPECT_EQ(scroll->verticalScrollBar()->value(), 0);
    block->setMaxVisibleLines(0);
    QApplication::processEvents();
    const int wideHeight = block->height();
    window.resize(280, 800);
    QApplication::processEvents();
    EXPECT_GT(block->height(), wideHeight);
    EXPECT_EQ(scroll->verticalScrollBar()->maximum(), 0);
    EXPECT_EQ(scroll->horizontalScrollBar()->maximum(), 0);
    block->setWordWrap(false);
    QApplication::processEvents();
    EXPECT_GT(scroll->horizontalScrollBar()->maximum(), 0);
    EXPECT_LT(block->height(), wideHeight);
}

TEST_F(CodeBlockTest, VisibleLineLimitFitsRowsWithFallbackFontsAndWrapOpportunities)
{
    const QString sixLines = QStringLiteral("// Example\nitems = [\n")
        + QStringLiteral("    {\"name\": \"中文\", \"path\": \"workspace/design\"},\n").repeated(3)
        + QStringLiteral("]");
    CodeBlock reference(sixLines);
    reference.setLanguage(QStringLiteral("python"));
    reference.setMaxVisibleLines(0);
    reference.setWordWrap(false);
    reference.resize(700, reference.height());
    reference.show();
    CodeBlock bounded(sixLines + QStringLiteral("\n") + sixLines);
    bounded.setLanguage(QStringLiteral("python"));
    bounded.setMaxVisibleLines(6);
    bounded.setWordWrap(false);
    bounded.resize(700, bounded.height());
    bounded.show();
    QApplication::processEvents();
    auto* fullText = reference.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    auto* scroll = bounded.findChild<ScrollView*>(QStringLiteral("fluentCodeBlockScroll"));
    ASSERT_NE(fullText, nullptr);
    ASSERT_NE(scroll, nullptr);
    EXPECT_GE(scroll->viewport()->height(), fullText->height());
    EXPECT_LE(scroll->viewport()->height(), fullText->height() + 1);
    EXPECT_GT(scroll->verticalScrollBar()->maximum(), 0);
}

TEST_F(CodeBlockTest, CollapsedUpdatesAreLazyAndExpansionUsesTheLatestCode)
{
    CodeBlock block(QStringLiteral("old"));
    block.setExpandedAnimated(false, false);
    auto* label = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(label, nullptr);
    block.setCode(QStringLiteral("new <b>source</b>"));
    EXPECT_TRUE(label->text().isEmpty());
    block.setExpandedAnimated(true, false);
    QTextDocument rendered;
    rendered.setHtml(label->text());
    EXPECT_EQ(rendered.toPlainText(), block.code());
}

TEST_F(CodeBlockTest, ClipboardObserverMayDestroyTheBlockDuringCopy)
{
    QPointer<CodeBlock> block = new CodeBlock(QStringLiteral("clipboard lifetime"));
    const auto cleanup = qScopeGuard([&] { delete block.data(); });
    int completions = 0;
    QObject::connect(block, &CodeBlock::copyFinished, qApp, [&](bool copied) {
        EXPECT_TRUE(block);
        EXPECT_TRUE(copied);
        ++completions;
    });
    QObject::connect(QApplication::clipboard(), &QClipboard::dataChanged, block, [block] { delete block.data(); });
    block->copy();
    // Some hosts notify after setText returns. Only synchronous destruction
    // cancels this completion; neither path may complete after destruction.
    if (block.isNull())
        EXPECT_EQ(completions, 0);
    else
        EXPECT_EQ(completions, 1);
    const int beforeNotification = completions;
    EXPECT_TRUE(QTest::qWaitFor([&] { return block.isNull(); }));
    QCoreApplication::processEvents();
    EXPECT_EQ(completions, beforeNotification);
}

enum class TestLanguage { Cpp, Python };

TEST_F(CodeBlockTest, Contract_ClipboardCompletionFollowsTheHostWrite)
{
    QObject context;
    const QString source = QStringLiteral("// 中文\nvalue = 1;\n");
    int completions = 0;
    ::compatibility::detail::copyText(&context, source, [&](bool copied) {
        ++completions;
        EXPECT_TRUE(copied);
        EXPECT_EQ(QApplication::clipboard()->text(), source);
    });
    EXPECT_EQ(completions, 1);
}

TEST_F(CodeBlockTest, Contract_ClipboardCompletionDoesNotOutliveItsContext)
{
    QApplication::clipboard()->setText(QStringLiteral("before context cancellation"));
    QPointer<QObject> context = new QObject;
    const auto cleanup = qScopeGuard([&] { delete context.data(); });
    int completions = 0;
    QObject::connect(QApplication::clipboard(), &QClipboard::dataChanged, context, [context] {
        delete context.data();
    });
    ::compatibility::detail::copyText(context, QStringLiteral("context cancellation payload"), [&](bool copied) {
        EXPECT_TRUE(context);
        EXPECT_TRUE(copied);
        ++completions;
    });
    // Native clipboard notifications can be queued after the successful write.
    // Preserve the immediate cancellation assertion on synchronous hosts.
    if (context.isNull())
        EXPECT_EQ(completions, 0);
    else
        EXPECT_EQ(completions, 1);
    const int beforeNotification = completions;
    EXPECT_TRUE(QTest::qWaitFor([&] { return context.isNull(); }));
    QCoreApplication::processEvents();
    EXPECT_EQ(completions, beforeNotification);
}

TEST_F(CodeBlockTest, Contract_WindowsClipboardLockReportsCopyFailure)
{
#if defined(Q_OS_WIN)
    if (QGuiApplication::platformName() != QStringLiteral("windows"))
        GTEST_SKIP() << "Requires the native Windows clipboard.";

    std::promise<bool> locked;
    std::promise<void> release;
    auto ready = locked.get_future();
    auto released = release.get_future();
    std::thread holder([&] {
        HWND window = CreateWindowExW(0, L"STATIC", L"FluentQt clipboard test", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
            nullptr, nullptr);
        bool acquired = false;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (window && std::chrono::steady_clock::now() < deadline) {
            if (OpenClipboard(window)) {
                acquired = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        locked.set_value(acquired);
        released.wait();
        if (acquired)
            CloseClipboard();
        if (window)
            DestroyWindow(window);
    });
    const auto cleanup = qScopeGuard([&] {
        release.set_value();
        holder.join();
    });
    ASSERT_TRUE(ready.get()) << "The controlled clipboard lock could not be acquired.";

    CodeBlock block(QStringLiteral("The clipboard is deliberately unavailable."));
    QSignalSpy copied(&block, &CodeBlock::copyFinished);
    block.copy();
    ASSERT_EQ(copied.count(), 1);
    EXPECT_FALSE(copied.first().at(0).toBool());
    EXPECT_FALSE(QApplication::clipboard()->ownsClipboard());
#else
    GTEST_SKIP() << "Requires the native Windows clipboard.";
#endif
}

TEST_F(CodeBlockTest, Contract_CodeHighlightingPreservesWhitespaceWhileWrapping)
{
    const QString source = QStringLiteral(
        "    value = Type::Nested::Value;\r\n"
        "\t// keep  two spaces & < >\r\n"
        "next();");
    const QString expected = QStringLiteral(
        "    value = Type::Nested::Value;\n"
        "    // keep  two spaces & < >\n"
        "next();");
    for (bool dark : {false, true}) {
        const QString cpp = fluent::textfields::detail::highlightCppToHtml(source, dark);
        const QString python = fluent::textfields::detail::highlightPythonToHtml(source, dark);
        for (const QString& html : {cpp, python}) {
            QTextDocument document;
            document.setHtml(html);
            QString plain = document.toPlainText();
            plain.remove(QChar(0x200b));
            EXPECT_EQ(plain, expected);
            EXPECT_TRUE(html.contains(QStringLiteral("&nbsp;&nbsp;&nbsp;&nbsp;")));
            EXPECT_TRUE(html.contains(QStringLiteral("keep&nbsp; two spaces")));
            EXPECT_FALSE(html.contains(QStringLiteral("keep&nbsp;&nbsp;two&nbsp;spaces")));
        }
        EXPECT_TRUE(cpp.contains(QStringLiteral("::&#8203;")));
        const QString dotted = fluent::textfields::detail::highlightPythonToHtml(
            QStringLiteral("fluentqt.Button.ButtonStyle.Accent, value"), dark);
        EXPECT_TRUE(dotted.contains(QStringLiteral(".&#8203;")));
        EXPECT_TRUE(dotted.contains(QStringLiteral(",&#8203;")));
        EXPECT_FALSE(dotted.contains(QStringLiteral("fluentqt.&#8203;")));
    }
}

TEST_F(CodeBlockTest, Contract_CodeHighlightingMapsRenderedCharactersToExactSource)
{
    const QString source = QStringLiteral(
        "\tType::Nested::Value, fluentqt.Button.Style.Accent;  \r\n"
        "    // keep  spaces\r\n\t\"real\u200bvalue\"\r\n");
    for (bool dark : {false, true}) {
        for (const auto language : {TestLanguage::Cpp, TestLanguage::Python}) {
            fluent::textfields::detail::CodeSourceMap map;
            const QString html = language == TestLanguage::Cpp
                ? fluent::textfields::detail::highlightCppToHtml(source, dark, &map)
                : fluent::textfields::detail::highlightPythonToHtml(source, dark, &map);
            QTextDocument document;
            document.setHtml(html);
            const QString rendered = document.toPlainText();
            ASSERT_EQ(map.size(), rendered.size());
            QString reconstructed;
            int sourceEnd = 0;
            int syntheticBreaks = 0;
            int originalBreaks = 0;
            for (int i = 0; i < map.size(); ++i) {
                const auto& span = map.at(i);
                ASSERT_GE(span.start, 0);
                ASSERT_GE(span.end, span.start);
                ASSERT_LE(span.end, source.size());
                if (span.start == span.end) {
                    EXPECT_EQ(rendered.at(i), QChar(0x200b));
                    ++syntheticBreaks;
                    continue;
                }
                if (source.at(span.start) == QChar(0x200b))
                    ++originalBreaks;
                if (span.end > sourceEnd) {
                    EXPECT_EQ(span.start, sourceEnd);
                    reconstructed += source.mid(span.start, span.end - span.start);
                    sourceEnd = span.end;
                }
            }
            EXPECT_GT(syntheticBreaks, 0);
            EXPECT_EQ(originalBreaks, 1);
            EXPECT_EQ(reconstructed, source);
        }
    }
}

TEST_F(CodeBlockTest, Contract_SourceLinesUseIndependentBlocksWithoutLosingBlankLinesOrTokenColors)
{
    for (const QString& language : {QStringLiteral("cpp"), QStringLiteral("python"), QStringLiteral("plain")}) {
        const QString source = language == QStringLiteral("python")
            ? QStringLiteral("\n\nvalue = \"\"\"first\r\nsecond\n\nlast\"\"\"\n\n")
            : QStringLiteral("\n\n/* first\r\nsecond\n\nlast */\n\n");
        QString expected = source;
        expected.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        fluent::textfields::detail::CodeSourceMap map;
        QTextDocument document;
        document.setHtml(fluent::textfields::detail::highlightCodeToHtml(source, language, true, &map));
        EXPECT_EQ(document.toPlainText(), expected);
        EXPECT_EQ(map.size(), expected.size());
        EXPECT_EQ(document.blockCount(), expected.count(QLatin1Char('\n')) + 1)
            << "Clipped code painting must be able to skip offscreen source lines";
        for (auto block = document.begin(); block.isValid(); block = block.next()) {
            EXPECT_EQ(block.blockFormat().topMargin(), 0);
            EXPECT_EQ(block.blockFormat().bottomMargin(), 0);
        }
        const auto colorAt = [&](const QString& text) {
            QTextCursor cursor(&document);
            cursor.setPosition(expected.indexOf(text));
            cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            return cursor.charFormat().foreground().color();
        };
        EXPECT_EQ(colorAt(QStringLiteral("first")), colorAt(QStringLiteral("second")));
        EXPECT_EQ(colorAt(QStringLiteral("first")), colorAt(QStringLiteral("last")));
    }
}

TEST_F(CodeBlockTest, Contract_WebLanguagesKeepTheirNamesAndFallBackToPlainForUnknownInput)
{
    struct Example {
        QString language;
        QString title;
        QString source;
    };
    const Example examples[] = {{"HTML", "HTML", "<p>hello</p>"}, {" hTm ", "HTML", "<b>hello</b>"},
        {"CSS", "CSS", "p { width: 2em; }"}, {"JavaScript", "JavaScript", "const x = 1;"},
        {" JS ", "JavaScript", "let a = true;"}};
    CodeBlock block;
    auto* label = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(label, nullptr);
    for (const auto& example : examples) {
        SCOPED_TRACE(example.language.toStdString());
        block.setCode(example.source);
        block.setLanguage(QStringLiteral("plain"));
        const auto plain = label->text();
        block.setLanguage(QStringLiteral("unknown"));
        EXPECT_EQ(label->text(), plain);
        block.setLanguage(example.language);
        EXPECT_EQ(block.language(), example.language.trimmed().toLower());
        EXPECT_EQ(block.headerText(), example.title);
        EXPECT_NE(label->text(), plain);
        QTextDocument document;
        document.setHtml(label->text());
        EXPECT_EQ(document.toPlainText(), example.source);
    }
}

TEST_F(CodeBlockTest, Contract_HtmlColorsEmbeddedStylesAndScriptsWithoutInterpretingMarkup)
{
    const QString source = QStringLiteral(
        "<!-- intro -->\r\n<STYLE>@media screen { #hero { --ink: #526365; padding: 12px; /* layout */ } }</style>\r\n"
        "\t<script type='module'>const count = 1 < 2; // script note\r\n</SCRIPT>\r\n"
        "<article title=\"a > b\" class=\"card\">Hello &amp; 世界</article>");
    QString expected = source;
    expected.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\t'), QStringLiteral("    "));
    for (bool dark : {false, true}) {
        SCOPED_TRACE(dark);
        fluent::textfields::detail::CodeSourceMap map;
        QTextDocument document;
        document.setHtml(fluent::textfields::detail::highlightCodeToHtml(source, QStringLiteral("html"), dark, &map));
        const auto rendered = document.toPlainText();
        ASSERT_EQ(rendered, expected);
        ASSERT_EQ(map.size(), rendered.size());
        const auto colorAt = [&](const QString& token) {
            const int position = rendered.indexOf(token);
            if (position < 0) {
                ADD_FAILURE() << token.toStdString();
                return QColor();
            }
            EXPECT_EQ(map.at(position).start, source.indexOf(token)) << token.toStdString();
            return document.find(token).charFormat().foreground().color();
        };
        const auto text = colorAt("Hello");
        EXPECT_NE(colorAt("article"), text);
        EXPECT_NE(colorAt("article"), colorAt("class"));
        EXPECT_NE(colorAt("class"), colorAt("card"));
        EXPECT_NE(colorAt("class"), text);
        EXPECT_NE(colorAt("card"), text);
        EXPECT_NE(colorAt("@media"), text);
        EXPECT_NE(colorAt("--ink"), colorAt("#526365"));
        EXPECT_NE(colorAt("padding"), text);
        EXPECT_NE(colorAt("12"), colorAt("padding"));
        EXPECT_NE(colorAt("const"), colorAt("count"));
        EXPECT_NE(colorAt("intro"), text);
        EXPECT_EQ(colorAt("intro"), colorAt("layout"));
        EXPECT_EQ(colorAt("intro"), colorAt("script note"));
        EXPECT_EQ(map.last().end, source.size());
    }
}

TEST_F(CodeBlockTest, Contract_WebTokensKeepSelectorsSignedValuesAndScriptLiteralsIntact)
{
    const QString source = QStringLiteral(
        "<style/>@media screen { a:hover, strong::before, p:not(#abc) {"
        " color: #def; margin: -1px; letter-spacing: -.035em; width: 25%;"
        " b:focus { content: '{'; } } }</style>\n"
        "<script src=https://example.invalid/>const pattern = /['/*]/gi; let ratio = total / 2 / n;\n"
        "function test() { return /\\/'/.test('ok'); } const after = 42;</script>");
    for (bool dark : {false, true}) {
        SCOPED_TRACE(dark);
        fluent::textfields::detail::CodeSourceMap map;
        QTextDocument document;
        document.setHtml(fluent::textfields::detail::highlightCodeToHtml(source, QStringLiteral("html"), dark, &map));
        ASSERT_EQ(document.toPlainText(), source);
        ASSERT_EQ(map.size(), source.size());
        const auto colorAt = [&](int offset) {
            QTextCursor cursor(&document);
            cursor.setPosition(offset);
            cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            return cursor.charFormat().foreground().color();
        };
        const auto expectSpan = [&](const QString& token, QColor color) {
            SCOPED_TRACE(token.toStdString());
            const int start = source.indexOf(token);
            ASSERT_GE(start, 0);
            for (int i = start; i < start + token.size(); ++i) {
                EXPECT_EQ(colorAt(i), color);
                EXPECT_EQ(map.at(i).start, i);
            }
        };
        const auto selector = colorAt(source.indexOf(QStringLiteral("a:hover")));
        const auto number = colorAt(source.indexOf(QStringLiteral("42")));
        const auto string = colorAt(source.indexOf(QStringLiteral("'ok'")));
        const auto plain = colorAt(source.indexOf(QStringLiteral("ratio")));
        const auto keyword = colorAt(source.indexOf(QStringLiteral("color")));
        EXPECT_NE(selector, keyword);
        EXPECT_NE(selector, plain);
        EXPECT_NE(number, plain);
        EXPECT_NE(string, plain);
        for (const auto* token : {"hover", "strong", "before", "#abc", "focus"})
            expectSpan(token, selector);
        for (const auto* token : {"#def", "-1px", "-.035em", "25%"})
            expectSpan(token, number);
        expectSpan("https://example.invalid/", string);
        expectSpan("/['/*]/gi", string);
        expectSpan("/\\/'/", string);
        expectSpan("const", keyword);
        expectSpan("let", keyword);
        expectSpan("after", plain);
        expectSpan("total / ", plain);
        expectSpan(" / n", plain);
    }
}

TEST_F(CodeBlockTest, Contract_InternalScrollSurfaceStaysTransparentAcrossThemes)
{
    CodeBlock block(QStringLiteral("int value = 1;\n\n// short source"));
    block.setLanguage(QStringLiteral("cpp"));
    block.resize(500, 240);
    block.show();
    auto* scroll = block.findChild<ScrollView*>(QStringLiteral("fluentCodeBlockScroll"));
    ASSERT_NE(scroll, nullptr);
    for (const auto theme : {fluent::FluentElement::Dark, fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        fluent::FluentElement::setTheme(theme);
        QApplication::processEvents();
        EXPECT_FALSE(scroll->viewport()->autoFillBackground());
        const QImage frame = block.grab().toImage();
        const qreal dpr = frame.devicePixelRatio();
        const QPoint inside = scroll->viewport()->mapTo(&block, QPoint(scroll->viewport()->width() - 12, 5));
        const QPoint outside = inside + QPoint(0, -10);
        EXPECT_EQ(frame.pixelColor(inside * dpr), frame.pixelColor(outside * dpr))
            << "The code viewport must share the surrounding CodeBlock surface";
    }
}

TEST_F(CodeBlockTest, Contract_ClippedCodeRenderingMatchesLabelSelectionAndWrapping)
{
    CodeBlock block(QStringLiteral("    // 项目名称\nvalue = \"a long quoted value\";\n\n").repeated(20));
    block.setLanguage(QStringLiteral("cpp"));
    block.setMaxVisibleLines(0);
    block.resize(380, block.sizeHint().height());
    block.show();
    QApplication::processEvents();
    auto* text = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(text, nullptr);
    Label reference;
    reference.setFont(text->font());
    reference.setTextFormat(Qt::RichText);
    reference.setTextInteractionFlags(text->textInteractionFlags());
    reference.setAlignment(text->alignment());
    reference.setWordWrap(true);
    reference.setTextColorRole(Label::TextColorRole::Primary);
    reference.setAutoFillBackground(false);
    const auto render = [](Label* label) {
        QImage frame(QSize(label->width(), 120), QImage::Format_ARGB32_Premultiplied);
        frame.fill(Qt::transparent);
        QPainter painter(&frame);
        label->render(&painter, QPoint(), QRect(QPoint(), frame.size()), QWidget::DrawChildren);
        return frame;
    };
    for (const auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        fluent::FluentElement::setTheme(theme);
        QApplication::processEvents();
        reference.setText(text->text());
        for (int width : {260, 340}) {
            text->resize(width, text->heightForWidth(width));
            reference.resize(width, reference.heightForWidth(width));
            EXPECT_EQ(text->heightForWidth(width), reference.heightForWidth(width));
            for (int selected : {0, 35}) {
                text->setSelection(4, selected);
                reference.setSelection(4, selected);
                EXPECT_EQ(render(text), render(&reference))
                    << "Clipped drawing must align with Label's native hit testing and selection";
            }
        }
        text->setWordWrap(false);
        reference.setWordWrap(false);
        EXPECT_EQ(text->sizeHint(), reference.sizeHint());
        text->setWordWrap(true);
        reference.setWordWrap(true);
    }
}

TEST_F(CodeBlockTest, Contract_LongLineRenderingIsStableAcrossFocusAndSelection)
{
    CodeBlock block;
    block.setCode(QString(140, QLatin1Char('a')) + "\n// second line\n// third line");
    block.setLanguage("cpp");
    block.resize(360, 260);
    block.show();
    QApplication::processEvents();
    auto* label = block.findChild<QLabel*>("fluentCodeBlockText");
    ASSERT_TRUE(label);
    block.headerButton()->setFocus();
    QApplication::processEvents();
    const auto before = label->grab().toImage();
    label->setFocus();
    QApplication::processEvents();
    EXPECT_EQ(before, label->grab().toImage());
    label->setSelection(0, 8);
    EXPECT_NE(before, label->grab().toImage());
    label->setSelection(0, 0);
    EXPECT_EQ(before, label->grab().toImage());
}

namespace {
QColor firstTextColor(const QTextBlock& block)
{
    QTextCursor cursor(block);
    cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
    return cursor.charFormat().foreground().color();
}
} // namespace

TEST_F(CodeBlockTest, Contract_DiffHeadersAndBodyUseHunkBoundaries)
{
    const QString source = QStringLiteral(
        "--- a/a.sql\n+++ b/a.sql\n@@ -1,3 +1,3 @@ queries\n"
        "--- old comment\n+-- new comment\n same\n---\told\n+++\tnew\n"
        "--- a/empty\n+++ b/empty\n@@ -1,2 +1,2 @@\n\n-old\n+new\n"
        "--- a/b.sql\n+++ b/b.sql\n@@ -4 +4 @@\n"
        "--- old\n\\ No newline at end of file\n+++ new\n"
        "@@ -5 +4,0 @@\n--- removed\n@@ -5,0 +5 @@\n+++ added\n"
        "diff --git a/c b/c\n--- a/c\n+++ b/c\n"
        "@@ -8,12 +8,12 @@\n-removed\ndiff --git a/d b/d\n--- a/d\n+++ b/d");
    QTextDocument doc;
    doc.setHtml(fluent::textfields::detail::highlightCodeToHtml(source, QStringLiteral("diff"), false));
    QString expected = source;
    expected.replace(QLatin1Char('\t'), QStringLiteral("    "));
    ASSERT_EQ(doc.toPlainText(), expected);
    const auto rows = source.split(QLatin1Char('\n'));
    const auto background = [&](int i) { return doc.findBlockByNumber(i).blockFormat().background(); };
    const auto removed = background(rows.indexOf(QStringLiteral("-removed")));
    const auto added = background(rows.indexOf(QStringLiteral("+-- new comment")));
    ASSERT_NE(removed.style(), Qt::NoBrush);
    ASSERT_NE(added.style(), Qt::NoBrush);
    EXPECT_GT(removed.color().red(), removed.color().green());
    EXPECT_GT(added.color().green(), added.color().red());
    for (int i = 0; i < rows.size(); ++i) {
        const auto& row = rows.at(i);
        SCOPED_TRACE(row.toStdString());
        if (row.startsWith(QStringLiteral("--- a/")) || row.startsWith(QStringLiteral("+++ b/")))
            EXPECT_EQ(background(i).style(), Qt::NoBrush);
        else if (row.startsWith(QLatin1Char('-')))
            EXPECT_EQ(background(i), removed);
        else if (row.startsWith(QLatin1Char('+')))
            EXPECT_EQ(background(i), added);
        else if (!row.startsWith(QStringLiteral("@@")))
            EXPECT_EQ(background(i).style(), Qt::NoBrush);
    }
}

TEST_F(CodeBlockTest, Contract_DiffHighlightingPreservesLinesSourceAndContrast)
{
    const QString source = QStringLiteral(
        "diff --git a/retry.cpp b/retry.cpp\r\n"
        "index 1111111..2222222 100644\r\n"
        "--- a/retry.cpp\r\n"
        "+++ b/retry.cpp\r\n"
        "@@ -1,3 +1,2 @@\r\n"
        " int ok = 1;\r\n"
        "---\r\n"
        "-\treturn attempt <= limit;\r\n"
        "+\treturn attempt < limit;\r\n"
        "\\ No newline at end of file\n");
    QString expected = source;
    expected.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    for (bool dark : {false, true}) {
        SCOPED_TRACE(dark ? "dark" : "light");
        fluent::textfields::detail::CodeSourceMap map;
        const QString html = fluent::textfields::detail::highlightCodeToHtml(source, QStringLiteral("diff"), dark,
            &map);
        QTextDocument document;
        document.setHtml(html);
        const QString rendered = document.toPlainText();
        QString expectedRendered = expected;
        expectedRendered.replace(QLatin1Char('\t'), QStringLiteral("    "));
        EXPECT_EQ(rendered, expectedRendered);
        ASSERT_EQ(map.size(), rendered.size());
        EXPECT_EQ(document.blockCount(), expected.count(QLatin1Char('\n')) + 1);

        QString reconstructed;
        int sourceEnd = 0;
        for (int i = 0; i < map.size(); ++i) {
            const auto& span = map.at(i);
            ASSERT_GE(span.start, 0);
            ASSERT_GE(span.end, span.start);
            ASSERT_LE(span.end, source.size());
            if (span.end > sourceEnd) {
                EXPECT_EQ(span.start, sourceEnd);
                reconstructed += source.mid(span.start, span.end - span.start);
                sourceEnd = span.end;
            }
        }
        EXPECT_EQ(reconstructed, source);

        const auto theme = dark ? fluent::FluentElement::Dark : fluent::FluentElement::Light;
        const auto& colors = fluent::ThemeRegistry::instance().colors(theme);
        const auto surface = Oklch::compositeOverOpaque(colors.bgLayer, colors.bgCanvas);
        const auto metadata = firstTextColor(document.firstBlock());
        for (int i = 0; i < 10; ++i) {
            SCOPED_TRACE(i);
            const auto line = document.findBlockByNumber(i);
            const auto format = line.blockFormat();
            const auto brush = format.background();
            const auto fg = firstTextColor(line);
            const bool tinted = i == 4 || (i >= 6 && i <= 8);
            EXPECT_EQ(brush.style() != Qt::NoBrush, tinted);
            if (tinted) {
                QTextCursor cursor(line);
                cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
                EXPECT_EQ(cursor.charFormat().background().style(), Qt::NoBrush)
                    << "A character brush would tint the row twice under the text";
                EXPECT_GT(brush.color().alpha(), 0);
                EXPECT_LT(brush.color().alpha(), 255);
                EXPECT_NE(fg, metadata);
            } else {
                EXPECT_EQ(fg == metadata, i != 5);
            }
            EXPECT_GE(Oklch::contrastRatio(fg, tinted ? Oklch::compositeOverOpaque(brush.color(), surface) : surface),
                4.5);
            EXPECT_EQ(format.topMargin(), 0);
            EXPECT_EQ(format.bottomMargin(), 0);
        }
    }

    CodeBlock block(source);
    block.setLanguage(QStringLiteral("patch"));
    EXPECT_EQ(block.language(), QStringLiteral("patch"));
    block.resize(520, block.sizeHint().height());
    block.show();
    auto* label = block.findChild<Label*>(QStringLiteral("fluentCodeBlockText"));
    ASSERT_NE(label, nullptr);
    QSignalSpy copied(&block, &CodeBlock::copyFinished);

    for (auto theme :
        {fluent::FluentElement::Light, fluent::FluentElement::Dark, fluent::FluentElement::HighContrast}) {
        fluent::FluentElement::setTheme(theme);
        QApplication::processEvents();
        QTextDocument doc;
        doc.setHtml(label->text());
        if (theme == fluent::FluentElement::HighContrast) {
            const auto primary = fluent::ThemeRegistry::instance().colors(theme).textPrimary;
            for (int row : {0, 4, 5, 7, 8}) {
                const auto line = doc.findBlockByNumber(row);
                EXPECT_EQ(line.blockFormat().background().style(), Qt::NoBrush);
                EXPECT_EQ(firstTextColor(line), primary);
            }
        } else {
            EXPECT_NE(doc.findBlockByNumber(7).blockFormat().background().style(), Qt::NoBrush);
            EXPECT_NE(doc.findBlockByNumber(8).blockFormat().background().style(), Qt::NoBrush);
        }
        const auto previousCopies = copied.count();
        QApplication::clipboard()->setText(QStringLiteral("before button copy"));
        block.copy();
        ASSERT_EQ(copied.count(), previousCopies + 1);
        EXPECT_EQ(QApplication::clipboard()->text(), source);
        EXPECT_TRUE(copied.last().at(0).toBool());
        QApplication::clipboard()->setText(QStringLiteral("before keyboard copy"));
        QTest::keySequence(label, QKeySequence(QKeySequence::SelectAll));
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_EQ(QApplication::clipboard()->text(), source);
        const int remStart = doc.toPlainText().indexOf(QStringLiteral("return attempt <= limit;"));
        const int addEnd = doc.toPlainText().indexOf(QStringLiteral("return attempt < limit;"))
            + QStringLiteral("return attempt < limit;").size();
        const int srcStart = source.indexOf(QStringLiteral("return attempt <= limit;"));
        const int srcEnd = source.indexOf(QStringLiteral("return attempt < limit;"))
            + QStringLiteral("return attempt < limit;").size();
        label->setSelection(remStart, addEnd - remStart);
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_EQ(QApplication::clipboard()->text(), source.mid(srcStart, srcEnd - srcStart));
    }
}
