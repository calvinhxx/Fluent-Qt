#ifndef DIFFVIEW_H
#define DIFFVIEW_H

#include "../../compatibility/LibraryExport.h"
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

#include <QPointer>
#include <QWidget>

namespace fluent::basicinput {
class Button;
}
namespace fluent::scrolling {
class ScrollView;
}

namespace fluent::textfields {

class Label;

/**
 * @brief Fluent syntax-highlighted text diff viewer supporting Side-by-Side and Unified views with inline word diffs and hunk navigation.
 * zh_CN: 支持并排与统一视图、词级行内高亮、语法着色、上下文折叠与变更块跳转的 Fluent 文本差异对比组件。
 */
class FLUENT_QT_EXPORT DiffView : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT

    /**
     * @brief Original (baseline) text displayed for comparison.
     * zh_CN: 用于对比的原始（基线）文本内容。
     */
    Q_PROPERTY(QString originalText READ originalText WRITE setOriginalText NOTIFY originalTextChanged)
    /**
     * @brief Modified (updated) text displayed for comparison.
     * zh_CN: 用于对比的修改后文本内容。
     */
    Q_PROPERTY(QString modifiedText READ modifiedText WRITE setModifiedText NOTIFY modifiedTextChanged)
    /**
     * @brief Header title identifying the original pane.
     * zh_CN: 原始文本侧的标题文字。
     */
    Q_PROPERTY(QString originalTitle READ originalTitle WRITE setOriginalTitle NOTIFY originalTitleChanged)
    /**
     * @brief Header title identifying the modified pane.
     * zh_CN: 修改后文本侧的标题文字。
     */
    Q_PROPERTY(QString modifiedTitle READ modifiedTitle WRITE setModifiedTitle NOTIFY modifiedTitleChanged)
    /**
     * @brief Syntax highlighting language. Changing it preserves the current hunk and scroll position.
     * zh_CN: 语法高亮语言。切换语言时保留当前差异块和滚动位置。
     *
     * Both panes support C++, Python, QML, HTML, CSS and JavaScript. Other languages use plain text.
     * zh_CN: 两侧均支持 C++、Python、QML、HTML、CSS 和 JavaScript 高亮，其他语言以纯文本显示。
     */
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    /**
     * @brief Presentation mode selecting side-by-side split panes or a unified stream.
     * zh_CN: 差异展示模式（并排对比或单栏统一视图）。
     */
    Q_PROPERTY(ViewMode viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    /**
     * @brief Whether line-number gutters are shown next to diff lines.
     * zh_CN: 是否在差异行旁显示行号槽。
     */
    Q_PROPERTY(bool lineNumbersVisible
        READ isLineNumbersVisible
        WRITE setLineNumbersVisible
        NOTIFY lineNumbersVisibleChanged)
    /**
     * @brief Whether changed word/token spans inside modified lines are emphasized inline.
     * zh_CN: 是否在变更行内高亮词级差异片段。
     */
    Q_PROPERTY(bool wordDiffEnabled READ isWordDiffEnabled WRITE setWordDiffEnabled NOTIFY wordDiffEnabledChanged)
    /**
     * @brief Number of unchanged context lines kept around each change hunk (-1 shows all lines).
     * zh_CN: 每个变更块上下保留的上下文行数（-1 表示显示全部未变更行）。
     */
    Q_PROPERTY(int contextLines READ contextLines WRITE setContextLines NOTIFY contextLinesChanged)
    /**
     * @brief Total added line count in the current diff.
     * zh_CN: 当前差异中新增的总行数。
     */
    Q_PROPERTY(int addedLineCount READ addedLineCount NOTIFY diffComputed)
    /**
     * @brief Total removed line count in the current diff.
     * zh_CN: 当前差异中删除的总行数。
     */
    Q_PROPERTY(int removedLineCount READ removedLineCount NOTIFY diffComputed)
    /**
     * @brief Total contiguous change hunk count.
     * zh_CN: 当前差异中的连续变更块总数。
     */
    Q_PROPERTY(int hunkCount READ hunkCount NOTIFY diffComputed)
    /**
     * @brief Zero-based index of the currently focused hunk, or -1 when no hunks exist.
     * zh_CN: 当前聚焦变更块的索引（从 0 开始，无变更时为 -1）。
     */
    Q_PROPERTY(int currentHunkIndex READ currentHunkIndex NOTIFY currentHunkChanged)

public:
    /**
     * @brief Diff presentation layout mode.
     * zh_CN: 差异视图排列模式。
     */
    enum class ViewMode { SideBySide = 0, Unified = 1 };
    Q_ENUM(ViewMode)

    /**
     * @brief Semantic role of an individual diff line slot.
     * zh_CN: 单行差异槽位的语义类型。
     */
    enum class LineKind { Context = 0, Added = 1, Removed = 2, Modified = 3, Empty = 4 };
    Q_ENUM(LineKind)

    /** @brief Application-confirmed decision for one visible change block.
     * zh_CN: 应用已确认的单个变更块审核状态。 */
    enum class ReviewState { Unreviewed, Reviewed, Accepted, Rejected };
    Q_ENUM(ReviewState)

    explicit DiffView(QWidget* parent = nullptr);
    ~DiffView() override;

    QString originalText() const { return m_originalText; }
    void setOriginalText(const QString& text);

    QString modifiedText() const { return m_modifiedText; }
    void setModifiedText(const QString& text);

    /** @brief Replaces both sides together and computes the diff once if either text changed.
     * zh_CN: 同时替换两侧文本，任一文本变化时只计算一次差异。 */
    void setTexts(const QString& original, const QString& modified);

    QString originalTitle() const { return m_originalTitle; }
    void setOriginalTitle(const QString& title);

    QString modifiedTitle() const { return m_modifiedTitle; }
    void setModifiedTitle(const QString& title);

    QString language() const { return m_language; }
    void setLanguage(const QString& language);

    ViewMode viewMode() const { return m_viewMode; }
    void setViewMode(ViewMode mode);

    bool isLineNumbersVisible() const { return m_lineNumbersVisible; }
    void setLineNumbersVisible(bool visible);

    bool isWordDiffEnabled() const { return m_wordDiffEnabled; }
    void setWordDiffEnabled(bool enabled);

    int contextLines() const { return m_contextLines; }
    void setContextLines(int lines);

    int addedLineCount() const { return m_addedCount; }
    int removedLineCount() const { return m_removedCount; }
    int hunkCount() const { return m_hunkCount; }
    int currentHunkIndex() const { return m_currentHunkIndex; }

    /**
     * @brief Returns true when viewMode is ViewMode::Unified.
     * zh_CN: 当视图处于 Unified 统一模式时返回 true。
     */
    bool isUnified() const { return m_viewMode == ViewMode::Unified; }

    /**
     * @brief Scrolls to and activates the next change hunk (wrapping around).
     * zh_CN: 滚动并定位到下一个变更块（到达末尾后循环至首个）。
     */
    Q_INVOKABLE bool jumpToNextHunk();

    /**
     * @brief Scrolls to and activates the previous change hunk (wrapping around).
     * zh_CN: 滚动并定位到上一个变更块（到达开头后循环至最后一个）。
     */
    Q_INVOKABLE bool jumpToPreviousHunk();

    /**
     * @brief Scrolls to and activates the change hunk at @p index.
     * zh_CN: 滚动并定位到指定索引 @p index 处的变更块。
     */
    Q_INVOKABLE bool jumpToHunk(int index);

    /**
     * @brief Copies a standard unified diff patch representation to the system clipboard.
     * zh_CN: 将标准统一 diff 补丁文本复制到系统剪贴板。
     */
    Q_INVOKABLE void copyUnifiedPatch();

    /**
     * @brief Formats the current diff as a unified diff patch string.
     * zh_CN: 生成并返回标准 unified diff 格式的补丁字符串。
     */
    QString unifiedPatch() const;

    /** @brief Build a patch containing only this zero-based hunk, relative to the original text.
     * zh_CN: 仅针对指定变更块（从零计数）生成相对原文的补丁。 */
    QString hunkPatch(int index) const;
    /** @brief Copy a single hunk. Invalid indices leave the clipboard untouched.
     * zh_CN: 复制单个变更块，索引无效时不修改剪贴板。 */
    Q_INVOKABLE bool copyHunk(int index);
    /** @brief Request acceptance or rejection without changing the texts or review state.
     * zh_CN: 请求接受或拒绝变更，不自动修改文本或审核状态。 */
    Q_INVOKABLE bool requestHunkDecision(int index, bool accept);
    ReviewState hunkReviewState(int index) const;
    /** @brief Set confirmed review state. Replacing either text clears all review state and notes.
     * zh_CN: 设置已确认的审核状态。更换任一侧文本时清除审核状态与标注。 */
    bool setHunkReviewState(int index, ReviewState state);
    /** @brief Set a plain-text note or diagnostic on a one-based line. Empty text removes it.
     * zh_CN: 为指定行（从一计数）添加纯文本评论或诊断。空文本移除标注，默认标注修改侧。 */
    bool setLineAnnotation(int line, const QString& text, bool original = false);
    QString lineAnnotation(int line, bool original = false) const;

    /**
     * @brief Returns the number of rendered rows in the active presentation mode (excluding folded filler details).
     * zh_CN: 返回当前显示模式下的可绘制行数量（含折叠提示行）。
     */
    int visibleRowCount() const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void onThemeUpdated() override;

signals:
    void originalTextChanged(const QString& text);
    void modifiedTextChanged(const QString& text);
    void originalTitleChanged(const QString& title);
    void modifiedTitleChanged(const QString& title);
    void languageChanged(const QString& language);
    void viewModeChanged(ViewMode viewMode);
    void lineNumbersVisibleChanged(bool visible);
    void wordDiffEnabledChanged(bool enabled);
    void contextLinesChanged(int contextLines);
    void diffComputed(int addedLines, int removedLines, int hunks);
    void currentHunkChanged(int currentHunkIndex);
    void hunkDecisionRequested(int index, bool accept);
    void hunkReviewStateChanged(int index, ReviewState state);
    void lineAnnotationChanged(int line, bool original);
    void copyFinished(bool ok);

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    class ViewportWidget;

    void refreshSyntaxHighlighting();
    void rebuildDiff();
    void rebuildVisibleRows();
    void updateHeaderPresentation();
    void updateAccessibleSummary();
    void scrollToDisplayRow(int row);

    QString m_originalText;
    QString m_modifiedText;
    QString m_originalTitle = QStringLiteral("Original");
    QString m_modifiedTitle = QStringLiteral("Modified");
    QString m_language = QStringLiteral("plain");
    ViewMode m_viewMode = ViewMode::SideBySide;
    bool m_lineNumbersVisible = true;
    bool m_wordDiffEnabled = true;
    int m_contextLines = -1;
    int m_addedCount = 0;
    int m_removedCount = 0;
    int m_hunkCount = 0;
    int m_currentHunkIndex = -1;

    QPointer<QWidget> m_headerBar;
    QPointer<Label> m_titleLabel;
    QPointer<Label> m_statsLabel;
    QPointer<basicinput::Button> m_prevHunkButton;
    QPointer<basicinput::Button> m_nextHunkButton;
    QPointer<basicinput::Button> m_modeToggleButton;
    QPointer<basicinput::Button> m_copyButton;
    QPointer<scrolling::ScrollView> m_scrollView;
    ViewportWidget* m_viewport = nullptr;
};

} // namespace fluent::textfields

#endif // DIFFVIEW_H
