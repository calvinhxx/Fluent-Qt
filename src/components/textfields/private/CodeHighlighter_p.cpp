#include "CodeHighlighter_p.h"
#include "design/CodeTokens_p.h"

#include <QChar>
#include <QRegularExpression>
#include <QSet>
#include <QStringView>

namespace fluent::textfields::detail {
namespace {

using code_tokens::paletteFor;
using code_tokens::Palette;

// Keep Unicode spaces as separate selectable characters, even across syntax spans.
// zh_CN: 保留每个 Unicode 空白字符，避免富文本折叠空白后选区与源码错位。
const QString kCodeBody = QStringLiteral("<body style=\"color:%1; white-space:pre-wrap;\">");
const QString kParagraph = QStringLiteral("<p style=\"margin:0;\">");
const QString kEmptyParagraph = QStringLiteral("<p style=\"margin:0; -qt-paragraph-type:empty;\"></p>");
const QString kLineBreak = QStringLiteral("</p>") + kParagraph;

QString codeDocument(const QString& html, const QString& color)
{
    // Separate source lines let Qt skip offscreen blocks instead of shaping a
    // whole file for each clipped paint. Zero margins retain snippet spacing.
    // zh_CN: 按源码行分段，让 Qt 跳过屏外文本块；零段距保持代码行间距。
    QString document = QStringLiteral("%1%2%3</p></body>").arg(kCodeBody.arg(color), kParagraph, html);
    document.replace(kParagraph + QStringLiteral("</p>"), kEmptyParagraph);
    return document;
}

const QSet<QString>& cppKeywords()
{
    static const QSet<QString> keywords{QStringLiteral("alignas"), QStringLiteral("alignof"), QStringLiteral("auto"),
        QStringLiteral("bool"), QStringLiteral("break"), QStringLiteral("case"), QStringLiteral("catch"),
        QStringLiteral("char"), QStringLiteral("class"), QStringLiteral("const"), QStringLiteral("constexpr"),
        QStringLiteral("const_cast"), QStringLiteral("continue"), QStringLiteral("decltype"), QStringLiteral("default"),
        QStringLiteral("delete"), QStringLiteral("do"), QStringLiteral("double"), QStringLiteral("dynamic_cast"),
        QStringLiteral("else"), QStringLiteral("enum"), QStringLiteral("explicit"), QStringLiteral("export"),
        QStringLiteral("extern"), QStringLiteral("false"), QStringLiteral("final"), QStringLiteral("float"),
        QStringLiteral("for"), QStringLiteral("friend"), QStringLiteral("goto"), QStringLiteral("if"),
        QStringLiteral("inline"), QStringLiteral("int"), QStringLiteral("long"), QStringLiteral("mutable"),
        QStringLiteral("namespace"), QStringLiteral("new"), QStringLiteral("noexcept"), QStringLiteral("nullptr"),
        QStringLiteral("operator"), QStringLiteral("override"), QStringLiteral("private"), QStringLiteral("protected"),
        QStringLiteral("public"), QStringLiteral("register"), QStringLiteral("reinterpret_cast"),
        QStringLiteral("return"), QStringLiteral("short"), QStringLiteral("signed"), QStringLiteral("sizeof"),
        QStringLiteral("static"), QStringLiteral("static_assert"), QStringLiteral("static_cast"),
        QStringLiteral("struct"), QStringLiteral("switch"), QStringLiteral("template"), QStringLiteral("this"),
        QStringLiteral("throw"), QStringLiteral("true"), QStringLiteral("try"), QStringLiteral("typedef"),
        QStringLiteral("typeid"), QStringLiteral("typename"), QStringLiteral("union"), QStringLiteral("unsigned"),
        QStringLiteral("using"), QStringLiteral("virtual"), QStringLiteral("void"), QStringLiteral("volatile"),
        QStringLiteral("wchar_t"), QStringLiteral("while")};
    return keywords;
}

const QSet<QString>& pythonKeywords()
{
    static const QSet<QString> keywords{QStringLiteral("and"), QStringLiteral("as"), QStringLiteral("assert"),
        QStringLiteral("async"), QStringLiteral("await"), QStringLiteral("break"), QStringLiteral("class"),
        QStringLiteral("continue"), QStringLiteral("def"), QStringLiteral("del"), QStringLiteral("elif"),
        QStringLiteral("else"), QStringLiteral("except"), QStringLiteral("False"), QStringLiteral("finally"),
        QStringLiteral("for"), QStringLiteral("from"), QStringLiteral("global"), QStringLiteral("if"),
        QStringLiteral("import"), QStringLiteral("in"), QStringLiteral("is"), QStringLiteral("lambda"),
        QStringLiteral("None"), QStringLiteral("nonlocal"), QStringLiteral("not"), QStringLiteral("or"),
        QStringLiteral("pass"), QStringLiteral("raise"), QStringLiteral("return"), QStringLiteral("True"),
        QStringLiteral("try"), QStringLiteral("while"), QStringLiteral("with"), QStringLiteral("yield")};
    return keywords;
}

void appendEscapedChar(QString& out, QChar c)
{
    switch (c.unicode()) {
    case '&':
        out += QStringLiteral("&amp;");
        break;
    case '<':
        out += QStringLiteral("&lt;");
        break;
    case '>':
        out += QStringLiteral("&gt;");
        break;
    case '"':
        out += QStringLiteral("&quot;");
        break;
    default:
        out += c;
    }
}

// Preserve indentation and repeated spaces without making entire source lines
// unbreakable. State spans token boundaries, including CRLF split by a comment.
class CodeEscaper {
public:
    explicit CodeEscaper(CodeSourceMap* sourceMap) : m_sourceMap(sourceMap)
    {
        if (m_sourceMap)
            m_sourceMap->clear();
    }

    QString escape(QStringView text)
    {
        QString out;
        out.reserve(text.size());
        for (int i = 0; i < text.size(); ++i) {
            const QChar c = text.at(i);
            if (c == QLatin1Char('\n') && m_previousWasCarriageReturn) {
                m_previousWasCarriageReturn = false;
                ++m_sourceOffset;
                if (m_sourceMap && !m_sourceMap->isEmpty())
                    m_sourceMap->last().end = m_sourceOffset;
                continue;
            }
            m_previousWasCarriageReturn = c == QLatin1Char('\r');
            if (c == QLatin1Char('\r') || c == QLatin1Char('\n')) {
                recordSourceCharacter();
                out += kLineBreak;
                m_lineStart = true;
            } else if (c == QLatin1Char(' ') || c == QLatin1Char('\t')) {
                int width = c == QLatin1Char('\t') ? 4 : 1;
                recordSourceCharacter(width);
                while (i + 1 < text.size()
                    && (text.at(i + 1) == QLatin1Char(' ') || text.at(i + 1) == QLatin1Char('\t'))) {
                    const int nextWidth = text.at(++i) == QLatin1Char('\t') ? 4 : 1;
                    recordSourceCharacter(nextWidth);
                    width += nextWidth;
                }
                out += QStringLiteral("&nbsp;").repeated(m_lineStart ? width : width - 1);
                if (!m_lineStart)
                    out += QLatin1Char(' ');
            } else {
                recordSourceCharacter();
                appendEscapedChar(out, c);
                m_lineStart = false;
            }
        }
        return out;
    }

    QString span(const QString& color, const QString& text)
    {
        const QString start = QStringLiteral("<span style=\"color:%1;\">").arg(color);
        auto lines = escape(text).split(kLineBreak);
        for (auto& line : lines) {
            if (!line.isEmpty())
                line = start + line + QStringLiteral("</span>");
        }
        return lines.join(kLineBreak);
    }

    QString wrapOpportunity()
    {
        if (m_sourceMap)
            m_sourceMap->append({m_sourceOffset, m_sourceOffset});
        return QStringLiteral("&#8203;");
    }

    void recordLineBreak(int length)
    {
        if (m_sourceMap)
            m_sourceMap->append({m_sourceOffset, m_sourceOffset + length});
        m_sourceOffset += length;
        m_lineStart = true;
        m_previousWasCarriageReturn = false;
    }

private:
    void recordSourceCharacter(int renderedWidth = 1)
    {
        if (m_sourceMap) {
            for (int i = 0; i < renderedWidth; ++i)
                m_sourceMap->append({m_sourceOffset, m_sourceOffset + 1});
        }
        ++m_sourceOffset;
    }

    CodeSourceMap* m_sourceMap;
    int m_sourceOffset = 0;
    bool m_lineStart = true;
    bool m_previousWasCarriageReturn = false;
};

int appendSeparator(const QString& code, int offset, bool cpp, CodeEscaper& escaper, QString& html, int& qualifiedDepth)
{
    const QChar c = code.at(offset);
    if (c.isSpace()) {
        int end = offset + 1;
        while (end < code.size() && code.at(end).isSpace())
            ++end;
        html += escaper.escape(code.mid(offset, end - offset));
        qualifiedDepth = 0;
        return end;
    }

    const bool qualifier = cpp
        ? c == QLatin1Char(':') && offset + 1 < code.size() && code.at(offset + 1) == QLatin1Char(':')
        : c == QLatin1Char('.');
    const int length = qualifier && cpp ? 2 : 1;
    html += escaper.escape(code.mid(offset, length));
    // Keep the root/type pair together, but allow nested names and argument
    // boundaries to wrap in compact windows. The copied source is unchanged.
    if (qualifier) {
        if (++qualifiedDepth >= 2)
            html += escaper.wrapOpportunity();
    } else {
        qualifiedDepth = 0;
        if (c == QLatin1Char(','))
            html += escaper.wrapOpportunity();
    }
    return offset + length;
}

bool isIdentStart(QChar c)
{
    return c.isLetter() || c == QLatin1Char('_');
}
bool isIdentPart(QChar c)
{
    return c.isLetterOrNumber() || c == QLatin1Char('_');
}

} // namespace

static QString
highlightCLike(const QString& code, bool darkTheme, CodeSourceMap* sourceMap, const QSet<QString>& keywords)
{
    const Palette& pal = paletteFor(darkTheme);

    QString html;
    html.reserve(code.size() * 2);
    CodeEscaper escaper(sourceMap);
    int qualifiedDepth = 0;

    const int n = code.size();
    int i = 0;
    while (i < n) {
        const QChar c = code.at(i);

        // Line comment.
        if (c == QLatin1Char('/') && i + 1 < n && code.at(i + 1) == QLatin1Char('/')) {
            int j = i;
            while (j < n && code.at(j) != QLatin1Char('\n'))
                ++j;
            html += escaper.span(pal.comment, code.mid(i, j - i));
            i = j;
            continue;
        }
        // Block comment.
        if (c == QLatin1Char('/') && i + 1 < n && code.at(i + 1) == QLatin1Char('*')) {
            int j = i + 2;
            while (j + 1 < n && !(code.at(j) == QLatin1Char('*') && code.at(j + 1) == QLatin1Char('/')))
                ++j;
            j = qMin(n, j + 2);
            html += escaper.span(pal.comment, code.mid(i, j - i));
            i = j;
            continue;
        }
        // Preprocessor directive (to end of line).
        if (c == QLatin1Char('#')) {
            int j = i;
            while (j < n && code.at(j) != QLatin1Char('\n'))
                ++j;
            html += escaper.span(pal.preprocessor, code.mid(i, j - i));
            i = j;
            continue;
        }
        // String / char literal (with escape handling).
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            const QChar quote = c;
            int j = i + 1;
            while (j < n) {
                if (code.at(j) == QLatin1Char('\\') && j + 1 < n) {
                    j += 2;
                    continue;
                }
                if (code.at(j) == quote) {
                    ++j;
                    break;
                }
                if (code.at(j) == QLatin1Char('\n'))
                    break;
                ++j;
            }
            html += escaper.span(pal.string, code.mid(i, j - i));
            i = j;
            continue;
        }
        // Number.
        if (c.isDigit()) {
            int j = i;
            while (j < n && (isIdentPart(code.at(j)) || code.at(j) == QLatin1Char('.')))
                ++j;
            html += escaper.span(pal.number, code.mid(i, j - i));
            i = j;
            continue;
        }
        // Identifier / keyword / type / function.
        if (isIdentStart(c)) {
            int j = i;
            while (j < n && isIdentPart(code.at(j)))
                ++j;
            const QString word = code.mid(i, j - i);
            int k = j;
            while (k < n && code.at(k).isSpace())
                ++k;
            const bool isCall = k < n && code.at(k) == QLatin1Char('(');
            if (keywords.contains(word))
                html += escaper.span(pal.keyword, word);
            else if (isCall)
                html += escaper.span(pal.function, word);
            else if (word.at(0).isUpper())
                html += escaper.span(pal.type, word);
            else
                html += escaper.escape(word); // plain identifier uses the base text color
            i = j;
            continue;
        }
        // Whitespace and operators/punctuation: base text color.
        i = appendSeparator(code, i, true, escaper, html, qualifiedDepth);
    }

    // Wrap in the default color so unspanned text (plain identifiers, operators) is themed too,
    // independent of the hosting label's own color.
    // zh_CN: 用默认色整体包一层，让未上 span 的文本（普通标识符、运算符）也随主题着色，
    // 与宿主 label 自身的颜色无关。
    return codeDocument(html, pal.text);
}

QString highlightCppToHtml(const QString& code, bool darkTheme, CodeSourceMap* sourceMap)
{
    return highlightCLike(code, darkTheme, sourceMap, cppKeywords());
}

QString highlightQmlToHtml(const QString& code, bool darkTheme, CodeSourceMap* sourceMap)
{
    static const QSet<QString> keywords{QStringLiteral("import"), QStringLiteral("property"),
        QStringLiteral("readonly"), QStringLiteral("required"), QStringLiteral("signal"), QStringLiteral("function"),
        QStringLiteral("var"), QStringLiteral("let"), QStringLiteral("const"), QStringLiteral("if"),
        QStringLiteral("else"), QStringLiteral("return"), QStringLiteral("true"), QStringLiteral("false"),
        QStringLiteral("null"), QStringLiteral("int"), QStringLiteral("real"), QStringLiteral("bool"),
        QStringLiteral("string"), QStringLiteral("color"), QStringLiteral("id")};
    return highlightCLike(code, darkTheme, sourceMap, keywords);
}

QString highlightPythonToHtml(const QString& code, bool darkTheme, CodeSourceMap* sourceMap)
{
    const Palette& pal = paletteFor(darkTheme);
    const QSet<QString>& keywords = pythonKeywords();

    QString html;
    html.reserve(code.size() * 2);
    CodeEscaper escaper(sourceMap);
    int qualifiedDepth = 0;

    const int n = code.size();
    int i = 0;
    while (i < n) {
        const QChar c = code.at(i);

        if (c == QLatin1Char('#')) {
            int j = i;
            while (j < n && code.at(j) != QLatin1Char('\n'))
                ++j;
            html += escaper.span(pal.comment, code.mid(i, j - i));
            i = j;
            continue;
        }

        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            const QChar quote = c;
            const bool triple = i + 2 < n && code.at(i + 1) == quote && code.at(i + 2) == quote;
            int j = i + (triple ? 3 : 1);
            while (j < n) {
                if (code.at(j) == QLatin1Char('\\') && j + 1 < n) {
                    j += 2;
                    continue;
                }
                if (triple) {
                    if (j + 2 < n && code.at(j) == quote && code.at(j + 1) == quote && code.at(j + 2) == quote) {
                        j += 3;
                        break;
                    }
                } else if (code.at(j) == quote) {
                    ++j;
                    break;
                } else if (code.at(j) == QLatin1Char('\n')) {
                    break;
                }
                ++j;
            }
            html += escaper.span(pal.string, code.mid(i, j - i));
            i = j;
            continue;
        }

        if (c.isDigit()) {
            int j = i;
            while (j < n && (isIdentPart(code.at(j)) || code.at(j) == QLatin1Char('.')))
                ++j;
            html += escaper.span(pal.number, code.mid(i, j - i));
            i = j;
            continue;
        }

        if (c == QLatin1Char('@')) {
            int j = i + 1;
            while (j < n && (isIdentPart(code.at(j)) || code.at(j) == QLatin1Char('.')))
                ++j;
            html += escaper.span(pal.preprocessor, code.mid(i, j - i));
            i = j;
            continue;
        }

        if (isIdentStart(c)) {
            int j = i;
            while (j < n && isIdentPart(code.at(j)))
                ++j;
            const QString word = code.mid(i, j - i);
            int k = j;
            while (k < n && code.at(k).isSpace())
                ++k;
            const bool isCall = k < n && code.at(k) == QLatin1Char('(');
            if (keywords.contains(word))
                html += escaper.span(pal.keyword, word);
            else if (isCall)
                html += escaper.span(pal.function, word);
            else if (word.at(0).isUpper())
                html += escaper.span(pal.type, word);
            else
                html += escaper.escape(word);
            i = j;
            continue;
        }

        i = appendSeparator(code, i, false, escaper, html, qualifiedDepth);
    }

    return codeDocument(html, pal.text);
}

namespace {

// Inside a hunk, "--- comment" can be the deletion of a SQL comment.
// zh_CN: 在补丁区间内，"--- comment" 可能是被删除的 SQL 注释。
struct DiffHunk {
    int oldLines = 0;
    int newLines = 0;

    void start(QStringView line)
    {
        static const QRegularExpression header(
            QStringLiteral(R"(^@@ -[0-9]+(?:,([0-9]+))? \+[0-9]+(?:,([0-9]+))? @@)"));
        const auto match = header.match(line.toString());
        const auto count = [&](int group) {
            return match.capturedStart(group) < 0 ? 1 : match.captured(group).toInt();
        };
        oldLines = match.hasMatch() ? count(1) : 0;
        newLines = match.hasMatch() ? count(2) : 0;
    }

    bool consume(QChar prefix)
    {
        if (oldLines > 0 && prefix == QLatin1Char('-')) {
            --oldLines;
        } else if (newLines > 0 && prefix == QLatin1Char('+')) {
            --newLines;
        } else if (oldLines > 0 && newLines > 0 && prefix == QLatin1Char(' ')) {
            --oldLines;
            --newLines;
        } else {
            // The missing-newline marker does not consume either side.
            if (prefix != QLatin1Char('\\'))
                oldLines = newLines = 0;
            return false;
        }
        return true;
    }
};

bool isDiffMetaLine(QStringView line)
{
    return line.startsWith(u"diff --git ") || line.startsWith(u"index ") || line.startsWith(u"--- ")
        || line.startsWith(u"---\t") || line.startsWith(u"+++ ") || line.startsWith(u"+++\t")
        || line.startsWith(u"new file mode ") || line.startsWith(u"deleted file mode ") || line.startsWith(u"old mode ")
        || line.startsWith(u"new mode ") || line.startsWith(u"rename from ") || line.startsWith(u"rename to ")
        || line.startsWith(u"Binary files ") || line.startsWith(u"\\ No newline at end of file");
}

QString highlightDiffToHtml(const QString& code, bool darkTheme, CodeSourceMap* sourceMap)
{
    // A nested span keeps Qt from painting the translucent paragraph brush twice under text.
    // zh_CN: 文字单独放入 span，避免 Qt 在字形下方重复绘制半透明行底色。
    struct Paragraph {
        QString opening;
        QString closing = QStringLiteral("</p>");
    };
    const auto tinted = [](const code_tokens::DiffLineColors& colors) {
        return Paragraph{
            QStringLiteral("<p style=\"margin:0;background-color:%1;\"><span style=\"color:%2;\">")
                .arg(colors.background, colors.text),
            QStringLiteral("</span></p>")};
    };
    const auto& pal = code_tokens::diffPaletteFor(darkTheme);
    const Paragraph added = tinted(pal.added);
    const Paragraph removed = tinted(pal.removed);
    const Paragraph header = tinted(pal.hunk);
    const Paragraph meta{QStringLiteral("<p style=\"margin:0;color:%1;\">").arg(pal.metadata)};
    const Paragraph context{kParagraph};
    DiffHunk hunk;
    const auto paragraphFor = [&](QStringView line) -> const Paragraph& {
        if (line.startsWith(u"@@")) {
            hunk.start(line);
            return header;
        }
        if (!hunk.consume(line.front()) && isDiffMetaLine(line))
            return meta;
        if (line.front() == QLatin1Char('+'))
            return added;
        if (line.front() == QLatin1Char('-'))
            return removed;
        return context;
    };

    CodeEscaper escaper(sourceMap);
    QString html = kCodeBody.arg(paletteFor(darkTheme).text);
    html.reserve(code.size() * 2 + 64);
    const QStringView source(code);
    const int n = code.size();
    int pos = 0;
    while (true) {
        int end = pos;
        while (end < n && source.at(end) != QLatin1Char('\n') && source.at(end) != QLatin1Char('\r'))
            ++end;
        const auto line = source.mid(pos, end - pos);
        if (line.isEmpty()) {
            // Git can omit the context prefix on blank lines (diff.suppressBlankEmpty).
            hunk.consume(QLatin1Char(' '));
            html += kEmptyParagraph;
        } else {
            const auto& paragraph = paragraphFor(line);
            html += paragraph.opening;
            html += escaper.escape(line);
            html += paragraph.closing;
        }
        if (end == n)
            break;
        const bool crlf = source.at(end) == QLatin1Char('\r') && end + 1 < n && source.at(end + 1) == QLatin1Char('\n');
        pos = end + (crlf ? 2 : 1);
        escaper.recordLineBreak(pos - end);
    }
    html += QStringLiteral("</body>");
    return html;
}

} // namespace

QString highlightPlainToHtml(const QString& code, const QString& color, CodeSourceMap* sourceMap)
{
    CodeEscaper escaper(sourceMap);
    return codeDocument(escaper.escape(code), color);
}

QString highlightSourceToHtml(const QString& code, const QString& language, bool dark, CodeSourceMap* sourceMap)
{
    if (language == QStringLiteral("cpp"))
        return highlightCppToHtml(code, dark, sourceMap);
    if (language == QStringLiteral("python"))
        return highlightPythonToHtml(code, dark, sourceMap);
    if (language == QStringLiteral("qml"))
        return highlightQmlToHtml(code, dark, sourceMap);
    return highlightPlainToHtml(code, paletteFor(dark).text, sourceMap);
}

QString highlightCodeToHtml(const QString& code, const QString& language, bool dark, CodeSourceMap* sourceMap)
{
    if (isDiffLanguage(language))
        return highlightDiffToHtml(code, dark, sourceMap);
    return highlightSourceToHtml(code, language, dark, sourceMap);
}

} // namespace fluent::textfields::detail
