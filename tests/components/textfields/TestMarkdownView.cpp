#include <FluentQt/TextFields.h>
#include <gtest/gtest.h>

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QPalette>
#include <QPointer>
#include <QScrollBar>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QVariantAnimation>
#include <QTest>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>

#include "QtTestEnvironment.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/layout/Divider.h"
#include "components/scrolling/ScrollView.h"
#include "components/textfields/CodeBlock.h"
#include "components/textfields/Label.h"
#include "design/Typography.h"

using fluent::FluentElement;
using fluent::textfields::CodeBlock;
using fluent::textfields::Label;
using fluent::textfields::MarkdownView;

namespace {

class MarkdownViewTest : public ::testing::Test {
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

TEST_F(MarkdownViewTest, Contract_WrappedProseTracksWidthTextAndFontChanges)
{
    MarkdownView view;
    view.setScrollable(false);
    view.setFrameVisible(false);
    const auto line = QStringLiteral("**Review** [docs](https://example.org) and verify the result. ");
    view.setMarkdown(line.repeated(14));
    auto* label = view.findChild<Label*>("fluentMarkdownParagraphBlock");
    ASSERT_NE(label, nullptr);
    const int narrow = label->heightForWidth(180);
    EXPECT_LT(label->heightForWidth(490), narrow);
    EXPECT_EQ(label->heightForWidth(180), narrow);
    view.setMarkdown(line.repeated(2));
    ASSERT_EQ(view.findChild<Label*>("fluentMarkdownParagraphBlock"), label);
    const int shorter = label->heightForWidth(180);
    EXPECT_LT(shorter, narrow);
    auto font = label->font();
    font.setPixelSize(label->fontMetrics().height() * 2);
    label->setFont(font);
    EXPECT_GT(label->heightForWidth(180), shorter);
    EXPECT_EQ(label->heightForWidth(490), label->QLabel::heightForWidth(490));
}

TEST_F(MarkdownViewTest, Contract_InlineAndFencedCodeShareTheRuntimeCodeFont)
{
    MarkdownView view(QStringLiteral("Read `answer` first.\n\n```cpp\nint answer = 42;\n```"));
    view.show();
    auto* paragraph = view.findChild<Label*>("fluentMarkdownParagraphBlock");
    auto* body = view.findChild<Label*>("fluentCodeBlockText");
    ASSERT_NE(paragraph, nullptr);
    ASSERT_NE(body, nullptr);
    const auto source = view.plainText();
    const auto prose = paragraph->font();
    const auto original = body->font().family();
    const auto inlineFamily = [paragraph] {
        QTextDocument document;
        document.setHtml(paragraph->text());
        return document.find(QStringLiteral("answer")).charFormat().font().family();
    };
    auto& registry = fluent::ThemeRegistry::instance();
    const auto custom = QStringLiteral("Example Mono");
    registry.setCodeFontFamilyOverride(custom);
    EXPECT_EQ(inlineFamily(), custom);
    EXPECT_EQ(body->font().family(), custom);
    EXPECT_EQ(paragraph->font(), prose);
    EXPECT_EQ(view.plainText(), source);
    registry.setCodeFontFamilyOverride(QString());
    EXPECT_EQ(body->font().family(), original);
    EXPECT_EQ(inlineFamily(), original);
}

TEST_F(MarkdownViewTest, Contract_DefaultsInheritanceAndNoOpSignals)
{
    static_assert(std::is_base_of<QWidget, MarkdownView>::value, "MarkdownView must inherit QWidget");
    static_assert(std::is_base_of<fluent::FluentElement, MarkdownView>::value,
        "MarkdownView must inherit FluentElement");
    static_assert(std::is_base_of<fluent::QMLPlus, MarkdownView>::value, "MarkdownView must inherit QMLPlus");

    MarkdownView view;
    EXPECT_TRUE(view.markdown().isEmpty());
    EXPECT_FALSE(view.isStreaming());
    EXPECT_TRUE(view.isScrollable());
    EXPECT_TRUE(view.isAutoScrollOnStream());
    EXPECT_FALSE(view.isOpenExternalLinks());
    EXPECT_TRUE(view.isTextSelectable());
    EXPECT_TRUE(view.isCodeBlockWordWrapEnabled());
    EXPECT_EQ(view.codeBlockMaxVisibleLines(), 16);
    EXPECT_TRUE(view.isFrameVisible());
    EXPECT_EQ(view.blockCount(), 0);
    EXPECT_EQ(view.codeBlockCount(), 0);

    QSignalSpy mdSpy(&view, &MarkdownView::markdownChanged);
    QSignalSpy streamSpy(&view, &MarkdownView::streamingChanged);
    QSignalSpy scrollSpy(&view, &MarkdownView::scrollableChanged);
    QSignalSpy autoScrollSpy(&view, &MarkdownView::autoScrollOnStreamChanged);
    QSignalSpy linksSpy(&view, &MarkdownView::openExternalLinksChanged);
    QSignalSpy selectSpy(&view, &MarkdownView::textSelectableChanged);
    QSignalSpy wrapSpy(&view, &MarkdownView::codeBlockWordWrapChanged);
    QSignalSpy linesSpy(&view, &MarkdownView::codeBlockMaxVisibleLinesChanged);
    QSignalSpy frameSpy(&view, &MarkdownView::frameVisibleChanged);

    view.setMarkdown(QStringLiteral("# Hello"));
    view.setMarkdown(QStringLiteral("# Hello"));
    EXPECT_EQ(mdSpy.count(), 1);

    view.setStreaming(true);
    view.setStreaming(true);
    EXPECT_EQ(streamSpy.count(), 1);

    view.setScrollable(false);
    view.setScrollable(false);
    EXPECT_EQ(scrollSpy.count(), 1);
    EXPECT_TRUE(view.hasHeightForWidth());
    EXPECT_GT(view.heightForWidth(420), 48);

    view.setAutoScrollOnStream(false);
    view.setAutoScrollOnStream(false);
    EXPECT_EQ(autoScrollSpy.count(), 1);

    view.setOpenExternalLinks(true);
    view.setOpenExternalLinks(true);
    EXPECT_EQ(linksSpy.count(), 1);

    view.setTextSelectable(false);
    view.setTextSelectable(false);
    EXPECT_EQ(selectSpy.count(), 1);

    view.setCodeBlockWordWrap(false);
    view.setCodeBlockWordWrap(false);
    EXPECT_EQ(wrapSpy.count(), 1);

    view.setCodeBlockMaxVisibleLines(-5);
    EXPECT_EQ(view.codeBlockMaxVisibleLines(), 0);
    view.setCodeBlockMaxVisibleLines(0);
    EXPECT_EQ(linesSpy.count(), 1);

    view.setFrameVisible(false);
    view.setFrameVisible(false);
    EXPECT_EQ(frameSpy.count(), 1);

    view.clear();
    EXPECT_TRUE(view.markdown().isEmpty());
    EXPECT_FALSE(view.isStreaming());
    EXPECT_EQ(view.blockCount(), 0);
}

TEST_F(MarkdownViewTest, Contract_ParsesHeadingsQuotesListsTablesDividersAndCodeBlocks)
{
    const QString doc = QStringLiteral(
        "# Architecture Overview\n\n"
        "> Quoted note with **bold** and `inline()`.\n\n"
        "- [x] OKLCH token engine\n"
        "- [ ] Prompt composer\n\n"
        "| Module | Status | Latency |\n"
        "| :--- | :---: | ---: |\n"
        "| Oklch | Ready | 0.2ms |\n"
        "| MarkdownView | Live | 1.1ms |\n\n"
        "---\n\n"
        "```c++\n"
        "int answer() { return 42; }\n"
        "```\n");

    MarkdownView view(doc);
    view.resize(560, 480);
    view.show();
    QApplication::processEvents();

    EXPECT_EQ(view.blockCount(), 6);
    EXPECT_EQ(view.codeBlockCount(), 1);

    const QString plain = view.plainText();
    EXPECT_TRUE(plain.contains(QStringLiteral("Architecture Overview")));
    EXPECT_TRUE(plain.contains(QStringLiteral("[x] OKLCH token engine")));
    EXPECT_TRUE(plain.contains(QStringLiteral("Oklch | Ready | 0.2ms")));
    EXPECT_TRUE(plain.contains(QStringLiteral("int answer() { return 42; }")));

    auto* code = view.findChild<CodeBlock*>(QStringLiteral("fluentMarkdownCodeBlock"));
    ASSERT_NE(code, nullptr);
    EXPECT_EQ(code->language(), QStringLiteral("cpp"));
    EXPECT_EQ(code->code(), QStringLiteral("int answer() { return 42; }"));
    EXPECT_NE(view.findChild<fluent::layout::Divider*>(QStringLiteral("fluentMarkdownDividerBlock")), nullptr);

    view.setCodeBlockWordWrap(false);
    view.setCodeBlockMaxVisibleLines(8);
    EXPECT_FALSE(code->isWordWrapEnabled());
    EXPECT_EQ(code->maxVisibleLines(), 8);

    view.hide();
}

TEST_F(MarkdownViewTest, Contract_CodeCopiedPreservesPatchAndExistingLanguageAliases)
{
    MarkdownView view;
    QSignalSpy copied(&view, &MarkdownView::codeCopied);
    for (const auto& language : {QStringLiteral("patch"), QStringLiteral("diff"), QStringLiteral("py")}) {
        SCOPED_TRACE(language.toStdString());
        view.setMarkdown(QStringLiteral("```%1\n-old\n+new\n```").arg(language));
        auto* block = view.findChild<CodeBlock*>(QStringLiteral("fluentMarkdownCodeBlock"));
        ASSERT_NE(block, nullptr);
        block->copy();
        ASSERT_EQ(copied.count(), 1);
        const auto args = copied.takeFirst();
        EXPECT_EQ(args.at(0).toString(), language == QStringLiteral("py") ? QStringLiteral("python") : language);
        EXPECT_EQ(args.at(1).toString(), QStringLiteral("-old\n+new"));
    }
}

TEST_F(MarkdownViewTest, Contract_IncrementalStreamingReusesPrefixAndUpdatesLiveCodeFence)
{
    MarkdownView view;
    view.resize(520, 220);
    view.show();
    QApplication::processEvents();

    view.setStreaming(true);
    view.appendMarkdownChunk(QStringLiteral("## Streaming Plan\n\n"));
    auto* heading = view.findChild<QWidget*>(QStringLiteral("fluentMarkdownHeadingBlock"));
    ASSERT_NE(heading, nullptr);

    view.appendMarkdownChunk(QStringLiteral("```python\nstep = 1\n"));
    EXPECT_EQ(view.codeBlockCount(), 1);
    EXPECT_EQ(view.findChild<QWidget*>(QStringLiteral("fluentMarkdownHeadingBlock")), heading);

    auto* liveCode = view.findChild<CodeBlock*>(QStringLiteral("fluentMarkdownCodeBlock"));
    ASSERT_NE(liveCode, nullptr);
    EXPECT_EQ(liveCode->language(), QStringLiteral("python"));
    EXPECT_EQ(liveCode->code(), QStringLiteral("step = 1"));

    view.appendMarkdownChunk(QStringLiteral("print(step)\n```\n\nDone."));
    EXPECT_EQ(view.findChild<QWidget*>(QStringLiteral("fluentMarkdownHeadingBlock")), heading);
    EXPECT_EQ(view.findChild<CodeBlock*>(QStringLiteral("fluentMarkdownCodeBlock")), liveCode);
    EXPECT_EQ(liveCode->code(), QStringLiteral("step = 1\nprint(step)"));

    view.finishStreaming();
    EXPECT_FALSE(view.isStreaming());

    for (int i = 1; i <= 24; ++i)
        view.appendMarkdownChunk(QStringLiteral("\n\nParagraph line %1 with streaming token details.").arg(i));
    QApplication::processEvents();

    auto* scroller = view.findChild<fluent::scrolling::ScrollView*>(QStringLiteral("fluentMarkdownScrollView"));
    ASSERT_NE(scroller, nullptr);
    auto* vbar = scroller->verticalScrollBar();
    ASSERT_NE(vbar, nullptr);
    if (vbar->maximum() > 0) {
        EXPECT_GE(vbar->value(), vbar->maximum() - 24);
        vbar->setValue(0);
        QApplication::processEvents();
        view.appendMarkdownChunk(QStringLiteral("\n\nUser scrolled up check."));
        QApplication::processEvents();
        EXPECT_LT(vbar->value(), vbar->maximum());
        vbar->setValue(vbar->maximum());
        view.appendMarkdownChunk(QStringLiteral("\n\nAnother paragraph."));
        vbar->setValue(0);
        QApplication::processEvents();
        EXPECT_EQ(vbar->value(), 0);
    }

    view.hide();
}

TEST_F(MarkdownViewTest, StreamChunksMatchWholeDocumentsAtBlockAndLineBoundaries)
{
    const QString document = QStringLiteral(
        "# Title\r\n\r\nBefore\n| A | B |\n| :--- | ---: |\n| left | right |\n\n"
        "> Quote\n- [x] Done\ncontinued\n\n````cpp\n  int x;\n```\n````\n\n**bold** and [Docs](https://example.com) with `inline`");
    MarkdownView streamed;
    MarkdownView whole;
    QSignalSpy blockSignals(&streamed, &MarkdownView::blockCountChanged);
    QSignalSpy codeSignals(&streamed, &MarkdownView::codeBlockCountChanged);
    for (int size = 1; size <= document.size(); ++size) {
        SCOPED_TRACE(size);
        const int oldBlocks = streamed.blockCount();
        const int oldCode = streamed.codeBlockCount();
        streamed.appendMarkdownChunk(document.mid(size - 1, 1));
        whole.setMarkdown(document.left(size));
        EXPECT_EQ(streamed.blockCount(), whole.blockCount());
        EXPECT_EQ(streamed.codeBlockCount(), whole.codeBlockCount());
        EXPECT_EQ(streamed.plainText(), whole.plainText());
        EXPECT_EQ(blockSignals.count(), int(streamed.blockCount() != oldBlocks));
        EXPECT_EQ(codeSignals.count(), int(streamed.codeBlockCount() != oldCode));
        blockSignals.clear();
        codeSignals.clear();
    }
    EXPECT_TRUE(streamed.plainText().contains(QStringLiteral("  int x;\n```")));
    EXPECT_TRUE(streamed.plainText().endsWith(QStringLiteral("bold and Docs with inline")));
}

TEST_F(MarkdownViewTest, ShortCodeFenceFoldsAndReversesFromItsVisibleHeight)
{
    auto& policy = fluent::MotionPolicy::instance();
    const auto restore = qScopeGuard([previous = policy.mode(), &policy] { policy.setMode(previous); });
    policy.setMode(fluent::MotionPolicy::Mode::Full);
    MarkdownView view(QStringLiteral("Start\n\n```json\n{}\n```\n\nEnd"));
    view.resize(320, 240);
    view.show();
    QApplication::processEvents();
    auto* code = view.findChild<CodeBlock*>();
    ASSERT_NE(code, nullptr);
    const int expandedHeight = code->height();
    code->setExpanded(false);
    auto* motion = code->findChild<QVariantAnimation*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_NE(motion, nullptr);
    ASSERT_EQ(motion->state(), QAbstractAnimation::Running);
    EXPECT_EQ(motion->duration(), code->themeAnimation().fast);
    motion->setCurrentTime(motion->duration() / 2);
    const int halfway = code->height();
    EXPECT_LT(halfway, expandedHeight);
    code->setExpanded(true);
    EXPECT_EQ(code->height(), halfway);
    EXPECT_LT(motion->duration(), code->themeAnimation().fast);
    policy.setMode(fluent::MotionPolicy::Mode::Disabled);
    EXPECT_EQ(code->height(), expandedHeight);
}

TEST_F(MarkdownViewTest, Contract_LinksSanitizeUnsafeSchemesAndEmitActivatedUrl)
{
    MarkdownView view(QStringLiteral(
        "Read [Docs](https://github.com/calvinhxx/Fluent-Qt) and ignore [XSS](javascript:alert(1)) or <script>alert(2)</script>."));
    view.resize(520, 180);
    view.show();
    QApplication::processEvents();

    auto* para = view.findChild<Label*>(QStringLiteral("fluentMarkdownParagraphBlock"));
    ASSERT_NE(para, nullptr);
    EXPECT_TRUE(para->text().contains(QStringLiteral("https://github.com/calvinhxx/Fluent-Qt")));
    EXPECT_FALSE(para->text().contains(QStringLiteral("javascript:")));
    EXPECT_TRUE(para->text().contains(QStringLiteral("&lt;script&gt;")));

    QSignalSpy linkSpy(&view, &MarkdownView::linkActivated);
    emit para->linkActivated(QStringLiteral("https://github.com/calvinhxx/Fluent-Qt"));
    ASSERT_EQ(linkSpy.count(), 1);
    EXPECT_EQ(linkSpy.at(0).at(0).toUrl(), QUrl(QStringLiteral("https://github.com/calvinhxx/Fluent-Qt")));

    view.hide();
}

TEST_F(MarkdownViewTest, Contract_AccessibilityCitationsStayLocalWhileStreaming)
{
    MarkdownView view;
    view.setOpenExternalLinks(true);
    QSignalSpy activated(&view, &MarkdownView::citationActivated);
    QSignalSpy links(&view, &MarkdownView::linkActivated);
    QSignalSpy changed(&view, &MarkdownView::citationsChanged);
    view.appendMarkdownChunk("Trace [1](cite:cfg.");
    view.appendMarkdownChunk("fan) [2](cite:missing) [3](file:///x)");
    auto* para = view.findChild<Label*>("fluentMarkdownParagraphBlock");
    ASSERT_NE(para, nullptr);
    EXPECT_FALSE(para->text().contains("href="));
    EXPECT_FALSE(view.setCitation("bad/path", "bad"));
    EXPECT_TRUE(view.setCitation("cfg.fan", "Fan <source>"));
    EXPECT_TRUE(view.setCitation("cfg.fan", "Fan <source>"));
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(para->text().count("href="), 1);
    EXPECT_TRUE(para->text().contains("Fan &lt;source&gt;"));
    EXPECT_TRUE(para->textInteractionFlags().testFlag(Qt::LinksAccessibleByKeyboard));
    emit para->linkActivated("cite:cfg.fan");
    ASSERT_EQ(activated.count(), 1);
    EXPECT_EQ(activated.first().first().toString(), "cfg.fan");
    view.clearCitations();
    EXPECT_FALSE(para->text().contains("href="));
    emit para->linkActivated("cite:cfg.fan");
    EXPECT_EQ(activated.count(), 1);
    EXPECT_EQ(links.count(), 0);
    view.setCitation("cfg.fan", "Fan");
    EXPECT_TRUE(view.plainText().contains("[1]"));
    view.setMarkdown("See [](cite:cfg.fan)");
    EXPECT_EQ(view.plainText(), QStringLiteral("See [Fan]"));
    view.clear();
    EXPECT_TRUE(view.citationTitle("cfg.fan").isEmpty());
}

TEST_F(MarkdownViewTest, Contract_ClearPreservesCitationsRegisteredByNextDocument)
{
    MarkdownView view;
    view.setCitation("old", "Previous");
    view.setMarkdown("[old](cite:old)");
    QObject::connect(&view, &MarkdownView::markdownChanged, &view, [&](const QString& text) {
        if (text.isEmpty()) {
            EXPECT_TRUE(view.citationTitle("old").isEmpty());
            view.setCitation("new", "Next");
            view.setMarkdown("[](cite:new)");
        }
    });
    QSignalSpy changes(&view, &MarkdownView::citationsChanged);
    view.clear();
    EXPECT_EQ(view.citationTitle("new"), QStringLiteral("Next"));
    EXPECT_EQ(view.plainText(), QStringLiteral("[Next]"));
    EXPECT_EQ(changes.count(), 1);
}

TEST_F(MarkdownViewTest, Contract_CitationDependenciesFollowReusedBlocksAndStreamedTables)
{
    MarkdownView view;
    view.setMarkdown("Introduction\n\n[a](cite:old)");
    auto labels = view.findChildren<Label*>("fluentMarkdownParagraphBlock");
    ASSERT_EQ(labels.size(), 2);
    labels.first()->setSelection(0, 5);
    view.setCitation("old", "Old");
    EXPECT_EQ(labels.first()->selectedText(), QStringLiteral("Intro"));
    EXPECT_TRUE(labels.last()->text().contains("href="));
    view.setMarkdown(
        "Introduction\n\n[b](<cite:replacement>)\n\n- [](cite:replacement)\n\n"
        "| Source |\n| --- |\n| [](cite:repl");
    view.appendMarkdownChunk("acement) |");
    view.setCitation("replacement", "Updated");
    EXPECT_TRUE(labels.last()->text().contains("cite:replacement"));
    EXPECT_EQ(view.plainText().count("[Updated]"), 2);
    view.setCitation("old", {});
    EXPECT_TRUE(labels.last()->text().contains("href="));
    view.clearCitations();
    EXPECT_FALSE(labels.last()->text().contains("href="));
    EXPECT_FALSE(view.plainText().contains("[Updated]"));
    view.setMarkdown("Plain");
    view.setCitation("replacement", "No stale indices");
    EXPECT_EQ(view.plainText(), QStringLiteral("Plain"));
}

TEST_F(MarkdownViewTest, StreamingTableReusesCellsAndTracksLateReferencesAcrossEdits)
{
    MarkdownView view;
    view.setStreaming(true);
    view.setMarkdown("| Name | Value |\n| --- | --- |\n| stable | [](cite:first) |\n");
    const auto cells = [&] { return view.findChildren<Label*>("fluentMarkdownTableCell"); };
    ASSERT_EQ(cells().size(), 2);
    QPointer<Label> stable = cells().at(0);
    QPointer<Label> first = cells().at(1);
    stable->setSelection(0, 3);
    for (int i = 0; i < 60; ++i)
        view.appendMarkdownChunk(QStringLiteral("| %1 | row |\n").arg(i));
    // No event pump: even a burst should only allocate cells for the final table.
    ASSERT_EQ(cells().size(), 122);
    ASSERT_EQ(cells().first(), stable.data());
    ASSERT_EQ(cells().at(1), first.data());
    view.appendMarkdownChunk("| next | [](cite:sec");
    view.appendMarkdownChunk("ond) |");
    view.setCitation("second", "Two");
    view.setCitation("first", "One");
    EXPECT_TRUE(first->text().contains("[One]"));
    EXPECT_TRUE(cells().last()->text().contains("[Two]"));
    EXPECT_EQ(stable->selectedText(), "sta");
    view.setMarkdown("| Name | Value |\n| --- | --- |\n| stable | [](cite:second) |");
    ASSERT_EQ(cells().size(), 2);
    view.setCitation("first", "Obsolete");
    view.setCitation("second", "New");
    ASSERT_TRUE(first);
    EXPECT_TRUE(first->text().contains("[New]"));
    view.setMarkdown("| X |\n| ---: |\n| [](cite:first) |");
    EXPECT_FALSE(stable);
    EXPECT_FALSE(first);
    ASSERT_EQ(cells().size(), 1);
    EXPECT_TRUE(cells().first()->alignment().testFlag(Qt::AlignRight));
    view.setCitation("second", "Removed");
    view.setCitation("first", "Current");
    EXPECT_TRUE(cells().first()->text().contains("[Current]"));
    view.clearCitations();
    EXPECT_FALSE(cells().first()->text().contains("href="));
}

TEST_F(MarkdownViewTest, StreamingListRetainsUnaffectedRowsAndUpdatesChangedTasks)
{
    MarkdownView view;
    view.setMarkdown("- first\n- [ ] second");
    auto* list = view.findChild<QWidget*>("fluentMarkdownListBlock");
    ASSERT_TRUE(list);
    QPointer<Label> first;
    for (auto* label : list->findChildren<Label*>())
        if (label->text().contains("first"))
            first = label;
    ASSERT_TRUE(first);
    first->setSelection(0, 3);
    view.appendMarkdownChunk(" continued\n- [](cite:item)");
    view.setCitation("item", "Three");
    ASSERT_TRUE(first);
    EXPECT_EQ(first->selectedText(), "fir");
    EXPECT_TRUE(view.plainText().contains("[Three]"));
    view.setMarkdown("- first\n- [x] second\n- text");
    view.setCitation("item", "Removed");
    EXPECT_FALSE(view.plainText().contains("[Removed]"));
    EXPECT_EQ(list->layout()->count(), 3);
    view.setMarkdown("1. new\n2. [](cite:item)");
    EXPECT_EQ(list->layout()->count(), 2);
    EXPECT_TRUE(view.plainText().contains("[Removed]"));
}

TEST_F(MarkdownViewTest, Contract_LightDarkAndHighContrastRenderCleanly)
{
    const QString doc = QStringLiteral("# Contrast Check\n\nBody with `inline` code and **emphasis**.\n");
    for (const auto theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
        FluentElement::setTheme(theme);
        MarkdownView view(doc);
        view.resize(440, 200);
        view.show();
        QApplication::processEvents();
        const auto* heading = view.findChild<QWidget*>(QStringLiteral("fluentMarkdownHeadingBlock"));
        const auto* content = view.findChild<QWidget*>(QStringLiteral("fluentMarkdownContent"));
        ASSERT_NE(heading, nullptr);
        ASSERT_NE(content, nullptr);
        EXPECT_FALSE(content->autoFillBackground());
        const auto* scroll = view.findChild<fluent::scrolling::ScrollView*>(QStringLiteral("fluentMarkdownScrollView"));
        ASSERT_NE(scroll, nullptr);
        EXPECT_FALSE(scroll->viewport()->autoFillBackground());
        EXPECT_EQ(scroll->viewport()->palette().brush(QPalette::Base).style(), Qt::NoBrush);
        const QImage img = view.grab(QRect(heading->mapTo(&view, QPoint()), heading->size())).toImage();
        ASSERT_FALSE(img.isNull());
        int darkest = 255;
        int lightest = 0;
        for (int y = 0; y < img.height(); ++y) {
            for (int x = 0; x < img.width(); ++x) {
                const int value = qGray(img.pixel(x, y));
                darkest = qMin(darkest, value);
                lightest = qMax(lightest, value);
            }
        }
        EXPECT_GT(lightest - darkest, 110) << "Unreadable heading in theme " << theme;
    }
}

TEST_F(MarkdownViewTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";

    struct MotionRestore {
        fluent::MotionPolicy::Mode prevMotion;
        ~MotionRestore() { fluent::MotionPolicy::instance().setMode(prevMotion); }
    } restore{fluent::MotionPolicy::instance().mode()};
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);
    const QString captureDir = qEnvironmentVariable("FLUENT_QT_VISUAL_CAPTURE_DIR");

    const QString sampleMarkdown = QStringLiteral(
        "## Streaming AI Analysis\n\n"
        "> **Tip:** Unclosed fences stay syntax-highlighted during [token streaming](https://github.com/calvinhxx/Fluent-Qt).\n\n"
        "- [x] Derive OKLCH ramp with **AA** link contrast\n"
        "- [ ] Connect `MarkdownView` inside chat turn cards\n\n"
        "| Metric | Value | State |\n"
        "| :--- | :---: | ---: |\n"
        "| Tokens/s | 142 | Live |\n"
        "| Blocks | 6 | Reused |\n\n"
        "```cpp\n"
        "auto* md = new MarkdownView(this);\n"
        "md->appendMarkdownChunk(delta);\n"
        "```\n\n"
        "```python\n"
        "def stream_delta(chunk: str) -> None:\n"
        "    view.appendMarkdownChunk(chunk)");

    auto renderPair = [&](FluentElement::Theme theme, const QString& themeTitle) -> QImage {
        FluentElement::setTheme(theme);
        const bool isDark = theme == FluentElement::Dark;
        const QColor bg = isDark ? QColor(QStringLiteral("#202020")) : QColor(QStringLiteral("#F3F3F3"));
        const QColor fg = isDark ? QColor(Qt::white) : QColor(QStringLiteral("#1A1A1A"));

        auto makeCard = [&](const QString& label, bool useMarkdownView) -> QImage {
            QWidget host;
            host.setFixedSize(480, 630);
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

            if (useMarkdownView) {
                auto* md = new MarkdownView(&host);
                md->setStreaming(true);
                md->setMarkdown(sampleMarkdown);
                md->setCodeBlockMaxVisibleLines(6);
                layout->addWidget(md, 1);
            } else {
                auto* raw = new QTextBrowser(&host);
                raw->setMarkdown(sampleMarkdown);
                QPalette rp = raw->palette();
                rp.setColor(QPalette::Base, isDark ? QColor(QStringLiteral("#2D2D2D")) : QColor(Qt::white));
                rp.setColor(QPalette::Text, fg);
                raw->setPalette(rp);
                layout->addWidget(raw, 1);
            }

            host.show();
            QApplication::processEvents();
            QTest::qWait(20);
            QImage img = host.grab().toImage();
            host.hide();
            QApplication::processEvents();
            img.setDevicePixelRatio(1.0);
            return img;
        };

        const QImage before = makeCard(QStringLiteral("BEFORE: Raw QTextBrowser (%1)").arg(themeTitle), false);
        const QImage after = makeCard(QStringLiteral("AFTER: Fluent MarkdownView (%1)").arg(themeTitle), true);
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
        EXPECT_TRUE(combined.save(captureDir + QStringLiteral("/p1-markdown-compare.png")));
        return;
    }
    EXPECT_FALSE(combined.isNull());

    QWidget previewWindow;
    previewWindow.setWindowTitle(QStringLiteral("MarkdownView VisualCheck"));
    previewWindow.resize(560, 620);
    auto* previewLayout = new QVBoxLayout(&previewWindow);
    previewLayout->setContentsMargins(16, 16, 16, 16);
    auto* previewView = new MarkdownView(&previewWindow);
    previewView->setStreaming(true);
    previewView->setMarkdown(sampleMarkdown);
    previewLayout->addWidget(previewView);
    if (tests::support::isVisualSnapshotMode()) {
        tests::support::VisualSnapshotOptions options;
        options.windowSize = previewWindow.size();
        options.variant = QStringLiteral("streaming");
        EXPECT_TRUE(tests::support::captureVisualSnapshot(&previewWindow, options));
        return;
    }
    previewWindow.show();
    qApp->exec();
}
