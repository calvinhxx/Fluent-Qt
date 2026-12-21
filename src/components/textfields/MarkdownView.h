#ifndef FLUENTQT_COMPONENTS_TEXTFIELDS_MARKDOWNVIEW_H
#define FLUENTQT_COMPONENTS_TEXTFIELDS_MARKDOWNVIEW_H

#include "../../compatibility/LibraryExport.h"
#include <memory>
#include <QString>
#include <QUrl>
#include <QWidget>

#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

namespace fluent::textfields {

/**
 * @brief Native Fluent Markdown viewer supporting streaming chunks, GFM tables/tasks, and embedded CodeBlocks.
 * zh_CN: 支持流式增量追加、GFM 表格/任务列表与内置语法高亮代码块的原生 Fluent Markdown 视图组件。
 *
 * Parses headings, paragraphs, blockquotes, bullet/ordered/task lists, tables,
 * thematic breaks, and fenced code blocks (including unclosed fences while
 * streaming) into native Fluent widgets without WebEngine.
 * zh_CN: 无需 WebEngine，即可将标题、段落、引用、无序/有序/任务列表、表格、分割线与围栏代码块（含流式未闭合代码块）渲染为原生 Fluent 控件。
 */
class FLUENT_QT_EXPORT MarkdownView : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    /**
     * @brief Raw Markdown source displayed by the view.
     * zh_CN: 视图当前展示的 Markdown 原文内容。
     */
    Q_PROPERTY(QString markdown READ markdown WRITE setMarkdown NOTIFY markdownChanged)
    /**
     * @brief Whether the view is actively receiving streaming Markdown chunks.
     * zh_CN: 是否处于流式接收 Markdown 增量片段的状态。
     */
    Q_PROPERTY(bool streaming READ isStreaming WRITE setStreaming NOTIFY streamingChanged)
    /**
     * @brief Whether the internal scroll container handles vertical overflow.
     * zh_CN: 是否启用内部滚动容器处理纵向溢出；嵌入外部聊天列表时可关闭。
     */
    Q_PROPERTY(bool scrollable READ isScrollable WRITE setScrollable NOTIFY scrollableChanged)
    /**
     * @brief Whether streaming chunks keep the viewport pinned to the bottom when already near the end.
     * zh_CN: 流式追加内容且滚动条位于底部附近时是否自动滚动到底部。
     */
    Q_PROPERTY(bool autoScrollOnStream
        READ isAutoScrollOnStream
        WRITE setAutoScrollOnStream
        NOTIFY autoScrollOnStreamChanged)
    /**
     * @brief Whether activating a safe HTTP(S)/mailto link opens the system handler automatically.
     * zh_CN: 点击安全的 HTTP(S)/mailto 链接时是否自动调用系统默认程序打开。
     */
    Q_PROPERTY(bool openExternalLinks
        READ isOpenExternalLinks
        WRITE setOpenExternalLinks
        NOTIFY openExternalLinksChanged)
    /**
     * @brief Whether prose and table cells allow mouse/keyboard text selection.
     * zh_CN: 正文与表格单元格文本是否允许鼠标或键盘选择。
     */
    Q_PROPERTY(bool textSelectable READ isTextSelectable WRITE setTextSelectable NOTIFY textSelectableChanged)
    /**
     * @brief Whether embedded CodeBlock instances wrap long lines.
     * zh_CN: 内嵌 CodeBlock 代码块是否启用自动换行。
     */
    Q_PROPERTY(bool codeBlockWordWrap
        READ isCodeBlockWordWrapEnabled
        WRITE setCodeBlockWordWrap
        NOTIFY codeBlockWordWrapChanged)
    /**
     * @brief Maximum visible line count before scrolling inside embedded CodeBlocks (0 fits all lines).
     * zh_CN: 内嵌 CodeBlock 折叠前最多显示的行数（0 表示完整展开）。
     */
    Q_PROPERTY(int codeBlockMaxVisibleLines
        READ codeBlockMaxVisibleLines
        WRITE setCodeBlockMaxVisibleLines
        NOTIFY codeBlockMaxVisibleLinesChanged)
    /**
     * @brief Whether the outer Fluent card background and border are painted.
     * zh_CN: 是否绘制外层 Fluent 卡片背景与边框。
     */
    Q_PROPERTY(bool frameVisible READ isFrameVisible WRITE setFrameVisible NOTIFY frameVisibleChanged)
    /**
     * @brief Number of parsed top-level Markdown blocks currently displayed.
     * zh_CN: 当前解析并渲染的顶层 Markdown 块数量。
     */
    Q_PROPERTY(int blockCount READ blockCount NOTIFY blockCountChanged)
    /**
     * @brief Number of fenced code blocks currently rendered inside the view.
     * zh_CN: 当前视图内渲染的围栏代码块数量。
     */
    Q_PROPERTY(int codeBlockCount READ codeBlockCount NOTIFY codeBlockCountChanged)

public:
    explicit MarkdownView(QWidget* parent = nullptr);
    explicit MarkdownView(const QString& markdown, QWidget* parent = nullptr);
    ~MarkdownView() override;

    QString markdown() const { return m_markdown; }
    void setMarkdown(const QString& markdown);

    bool isStreaming() const { return m_streaming; }
    void setStreaming(bool streaming);

    bool isScrollable() const { return m_scrollable; }
    void setScrollable(bool scrollable);

    bool isAutoScrollOnStream() const { return m_autoScrollOnStream; }
    void setAutoScrollOnStream(bool enabled);

    bool isOpenExternalLinks() const { return m_openExternalLinks; }
    void setOpenExternalLinks(bool enabled);

    bool isTextSelectable() const { return m_textSelectable; }
    void setTextSelectable(bool selectable);

    bool isCodeBlockWordWrapEnabled() const { return m_codeBlockWordWrap; }
    void setCodeBlockWordWrap(bool enabled);

    int codeBlockMaxVisibleLines() const { return m_codeBlockMaxVisibleLines; }
    void setCodeBlockMaxVisibleLines(int lines);

    bool isFrameVisible() const { return m_frameVisible; }
    void setFrameVisible(bool visible);

    int blockCount() const;
    int codeBlockCount() const;

    /**
     * @brief Returns readable plain text extracted across all rendered blocks.
     * zh_CN: 返回从全部 Markdown 块中提取的可读纯文本。
     */
    QString plainText() const;

    /**
     * @brief Registers a local [label](cite:id) target and plain-text source title. Empty title removes the id.
     * IDs contain only ASCII letters, digits, dots, underscores or hyphens. Targets live until removed or cleared.
     * zh_CN: 注册行内引用及纯文本来源标题。空标题移除引用，标识仅允许英文字母、数字、点、下划线和连字符。
     */
    bool setCitation(const QString& id, const QString& title);
    QString citationTitle(const QString& id) const;
    void clearCitations();

    void onThemeUpdated() override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;

public slots:
    /**
     * @brief Appends a streaming Markdown chunk and updates changed tail blocks incrementally.
     * zh_CN: 追加流式 Markdown 片段，并仅增量更新尾部变化块以减少闪烁。
     */
    void appendMarkdownChunk(const QString& chunk);
    /**
     * @brief Marks the current stream complete and hides the streaming indicator.
     * zh_CN: 结束流式输出状态并隐藏流式提示。
     */
    void finishStreaming();
    /**
     * @brief Clears all Markdown content and resets streaming to false.
     * zh_CN: 清空全部 Markdown 内容并将流式状态重置为 false。
     */
    void clear();
    /**
     * @brief Copies the raw Markdown source to the clipboard and emits copyFinished().
     * zh_CN: 将 Markdown 原文复制到剪贴板，并在完成后发出 copyFinished()。
     */
    void copyAll();

signals:
    void markdownChanged(const QString& markdown);
    void blockCountChanged(int count);
    void codeBlockCountChanged(int count);
    void streamingChanged(bool streaming);
    void scrollableChanged(bool scrollable);
    void autoScrollOnStreamChanged(bool enabled);
    void openExternalLinksChanged(bool enabled);
    void textSelectableChanged(bool selectable);
    void codeBlockWordWrapChanged(bool enabled);
    void codeBlockMaxVisibleLinesChanged(int lines);
    void frameVisibleChanged(bool visible);
    void linkActivated(const QUrl& url);
    void citationsChanged();
    /** @brief A registered reference was activated. The application resolves the id locally.
     * zh_CN: 已注册的引用被激活，由应用根据标识定位数据。 */
    void citationActivated(const QString& id);
    void codeCopied(const QString& language, const QString& code);
    void copyFinished(bool success);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;

    void applyMarkdown(const QString& text, bool append);
    void reconcileBlocks(int firstBlock);
    void updateThemeForTree();
    void updateAccessibilitySummary();

    QString m_markdown;
    bool m_streaming = false;
    bool m_scrollable = true;
    bool m_autoScrollOnStream = true;
    bool m_openExternalLinks = false;
    bool m_textSelectable = true;
    bool m_codeBlockWordWrap = true;
    int m_codeBlockMaxVisibleLines = 16;
    bool m_frameVisible = true;
};

} // namespace fluent::textfields

#endif // FLUENTQT_COMPONENTS_TEXTFIELDS_MARKDOWNVIEW_H
