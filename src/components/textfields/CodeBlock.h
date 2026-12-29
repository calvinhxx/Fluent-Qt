#ifndef FLUENTQT_COMPONENTS_TEXTFIELDS_CODEBLOCK_H
#define FLUENTQT_COMPONENTS_TEXTFIELDS_CODEBLOCK_H

#include "../../compatibility/LibraryExport.h"
#include "../layout/Expander.h"

namespace fluent::basicinput {
class Button;
}
namespace fluent::textfields {
namespace detail {
class CodeText;
class CodeScroll;
} // namespace detail

/**
 * @brief Read-only, selectable code block with syntax highlighting, folding, and bounded scrolling.
 * zh_CN: 支持语法高亮、原始复制、折叠与限高滚动的只读代码块。
 *
 * Highlights C++, Python, QML, HTML (`html` or `htm`), CSS, JavaScript (`javascript` or `js`) and unified diffs
 * (`diff` or `patch`). HTML highlighting includes embedded style and script blocks. Unknown languages use plain text.
 * Starts expanded. Copying preserves source whitespace and line endings.
 * zh_CN: 支持 C++、Python、QML、HTML（`html` 或 `htm`）、CSS、JavaScript（`javascript` 或 `js`）和统一差异格式（`diff` 或 `patch`）高亮。
 * HTML 中的样式块和脚本块也会高亮。未知语言以纯文本显示。默认展开，复制时保留原始空白与换行。
 */
class FLUENT_QT_EXPORT CodeBlock : public layout::Expander {
    Q_OBJECT
    Q_PROPERTY(QString code READ code WRITE setCode NOTIFY codeChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool wordWrap READ isWordWrapEnabled WRITE setWordWrap NOTIFY wordWrapChanged)
    Q_PROPERTY(int maxVisibleLines READ maxVisibleLines WRITE setMaxVisibleLines NOTIFY maxVisibleLinesChanged)

public:
    explicit CodeBlock(QWidget* parent = nullptr);
    explicit CodeBlock(const QString& code, QWidget* parent = nullptr);
    QString code() const { return m_code; }
    void setCode(const QString& code);
    QString language() const { return m_language; }
    void setLanguage(const QString& language);
    bool isWordWrapEnabled() const;
    void setWordWrap(bool enabled);
    /** @brief Maximum visible rows; zero fits all content. Default: 16.
     * zh_CN: 最大可见行数，0 表示完整展开所有内容，默认 16。 */
    int maxVisibleLines() const;
    void setMaxVisibleLines(int lines);
    void onThemeUpdated() override;

public slots:
    /** @brief Copies the raw source text to the clipboard and emits copyFinished().
     * zh_CN: 将原始源码复制到剪贴板，并在完成后发出 copyFinished()。 */
    void copy();

signals:
    void codeChanged(const QString& code);
    void languageChanged(const QString& language);
    void wordWrapChanged(bool enabled);
    void maxVisibleLinesChanged(int lines);
    void copyFinished(bool success);

private:
    void refreshCode();
    void ensureHighlighted();
    QString m_code;
    QString m_language = QStringLiteral("plain");
    bool m_dirty = true;
    bool m_copying = false;
    detail::CodeText* m_text = nullptr;
    detail::CodeScroll* m_scroll = nullptr;
    basicinput::Button* m_copyButton = nullptr;
};
} // namespace fluent::textfields
#endif
