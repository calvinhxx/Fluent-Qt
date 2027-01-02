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
const QString kParagraphEnd = QStringLiteral("</p>");
const QString kEmptyParagraph = QStringLiteral("<p style=\"margin:0; -qt-paragraph-type:empty;\"></p>");
const QString kLineBreak = kParagraphEnd + kParagraph;

QString codeDocument(const QString& html, const QString& color)
{
    // Separate source lines let Qt skip offscreen blocks instead of shaping a
    // whole file for each clipped paint. Zero margins retain snippet spacing.
    // zh_CN: 按源码行分段，让 Qt 跳过屏外文本块；零段距保持代码行间距。
    QString document = QStringLiteral("%1%2%3</p></body>").arg(kCodeBody.arg(color), kParagraph, html);
    document.replace(kParagraph + kParagraphEnd, kEmptyParagraph);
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

enum class Syntax { Cpp, Qml, JavaScript, Css, Html };

const QSet<QString>& keywordsFor(Syntax syntax)
{
    if (syntax == Syntax::Qml) {
        static const QSet<QString> keywords{QStringLiteral("import"), QStringLiteral("property"),
            QStringLiteral("readonly"), QStringLiteral("required"), QStringLiteral("signal"),
            QStringLiteral("function"), QStringLiteral("var"), QStringLiteral("let"), QStringLiteral("const"),
            QStringLiteral("if"), QStringLiteral("else"), QStringLiteral("return"), QStringLiteral("true"),
            QStringLiteral("false"), QStringLiteral("null"), QStringLiteral("int"), QStringLiteral("real"),
            QStringLiteral("bool"), QStringLiteral("string"), QStringLiteral("color"), QStringLiteral("id")};
        return keywords;
    }
    if (syntax == Syntax::JavaScript) {
        static const QSet<QString> words{QStringLiteral("as"), QStringLiteral("async"), QStringLiteral("await"),
            QStringLiteral("break"), QStringLiteral("case"), QStringLiteral("catch"), QStringLiteral("class"),
            QStringLiteral("const"), QStringLiteral("continue"), QStringLiteral("debugger"), QStringLiteral("default"),
            QStringLiteral("delete"), QStringLiteral("do"), QStringLiteral("else"), QStringLiteral("export"),
            QStringLiteral("extends"), QStringLiteral("false"), QStringLiteral("finally"), QStringLiteral("for"),
            QStringLiteral("from"), QStringLiteral("function"), QStringLiteral("get"), QStringLiteral("if"),
            QStringLiteral("import"), QStringLiteral("in"), QStringLiteral("instanceof"), QStringLiteral("let"),
            QStringLiteral("new"), QStringLiteral("null"), QStringLiteral("of"), QStringLiteral("return"),
            QStringLiteral("set"), QStringLiteral("static"), QStringLiteral("super"), QStringLiteral("switch"),
            QStringLiteral("this"), QStringLiteral("throw"), QStringLiteral("true"), QStringLiteral("try"),
            QStringLiteral("typeof"), QStringLiteral("undefined"), QStringLiteral("var"), QStringLiteral("void"),
            QStringLiteral("while"), QStringLiteral("with"), QStringLiteral("yield")};
        return words;
    }
    return cppKeywords();
}

// A group rule can contain selectors, and a style rule can contain nested rules.
// Look ahead only for a candidate property at the start of each statement.
bool isCssDeclaration(const QString& code, int colon)
{
    const int n = code.size();
    if (colon == n || code.at(colon) != QLatin1Char(':'))
        return false;
    for (int i = colon + 1; i < n; ++i) {
        const QChar c = code.at(i);
        if (c == QLatin1Char('{'))
            return false;
        if (c == QLatin1Char(';') || c == QLatin1Char('}'))
            break;
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            while (++i < n && code.at(i) != c)
                if (code.at(i) == QLatin1Char('\\'))
                    ++i;
        } else if (c == QLatin1Char('/') && i + 1 < n && code.at(i + 1) == QLatin1Char('*')) {
            const int end = code.indexOf(QStringLiteral("*/"), i + 2);
            if (end < 0)
                break;
            i = end + 1;
        }
    }
    return true;
}

bool startsCssNumber(const QString& code, int i)
{
    if (code.at(i) == QLatin1Char('-') || code.at(i) == QLatin1Char('+'))
        ++i;
    if (i < code.size() && code.at(i) == QLatin1Char('.'))
        ++i;
    return i < code.size() && code.at(i).isDigit();
}

// A slash can start a literal only where an operand is expected. Keep character
// classes and escapes inside it so quotes and comment markers cannot leak out.
int scriptRegexEnd(const QString& code, int start)
{
    bool inClass = false;
    int i = start + 1;
    for (; i < code.size(); ++i) {
        const QChar c = code.at(i);
        if (c == QLatin1Char('\r') || c == QLatin1Char('\n'))
            break;
        if (c == QLatin1Char('\\')) {
            if (i + 1 >= code.size() || code.at(i + 1) == QLatin1Char('\n') || code.at(i + 1) == QLatin1Char('\r'))
                return i + 1;
            ++i;
        } else if (c == QLatin1Char('[')) {
            inClass = true;
        } else if (c == QLatin1Char(']')) {
            inClass = false;
        } else if (c == QLatin1Char('/') && !inClass) {
            ++i;
            while (i < code.size() && code.at(i).isLetter())
                ++i;
            return i;
        }
    }
    // Bound incomplete literals to one line, just like unfinished quoted strings.
    return i;
}

// Share the escaper across nested languages so selections still refer to one source document.
void appendCLike(const QString& code, Syntax syntax, const Palette& pal, CodeEscaper& escaper, QString& html)
{
    const bool script = syntax == Syntax::JavaScript;
    const bool css = syntax == Syntax::Css;
    const auto* keywords = css ? nullptr : &keywordsFor(syntax);
    int cssDepth = 0;
    bool cssStatementStart = false;
    bool cssValue = false;
    bool expectOperand = true;
    int qualifiedDepth = 0;

    const int n = code.size();
    int i = 0;
    while (i < n) {
        const QChar c = code.at(i);

        // Line comment.
        if (!css && c == QLatin1Char('/') && i + 1 < n && code.at(i + 1) == QLatin1Char('/')) {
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
        if (script && expectOperand && c == QLatin1Char('/')) {
            const int end = scriptRegexEnd(code, i);
            html += escaper.span(pal.string, code.mid(i, end - i));
            expectOperand = false;
            i = end;
            continue;
        }
        const bool cssPropertyCandidate = cssStatementStart;
        if (css && !c.isSpace()) {
            if (c == QLatin1Char('{'))
                ++cssDepth;
            else if (c == QLatin1Char('}'))
                cssDepth = qMax(0, cssDepth - 1);
            const bool boundary = c == QLatin1Char(';') || c == QLatin1Char('{') || c == QLatin1Char('}');
            cssStatementStart = boundary && cssDepth > 0;
            if (boundary)
                cssValue = false;
        }
        if (script && !c.isSpace()) {
            if ((c == QLatin1Char('+') || c == QLatin1Char('-')) && i + 1 < n && code.at(i + 1) == c) {
                html += escaper.escape(QStringView(code).mid(i, 2));
                i += 2;
                continue;
            }
            expectOperand = QStringLiteral("([{=,:;!~?&|+-*/%^<>").contains(c);
        }
        // Preprocessor directive (to end of line).
        if (!css && !script && c == QLatin1Char('#')) {
            int j = i;
            while (j < n && code.at(j) != QLatin1Char('\n'))
                ++j;
            html += escaper.span(pal.preprocessor, code.mid(i, j - i));
            i = j;
            continue;
        }
        // String / char literal (with escape handling).
        if (c == QLatin1Char('"') || c == QLatin1Char('\'') || (script && c == QLatin1Char('`'))) {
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
                if (code.at(j) == QLatin1Char('\n') && quote != QLatin1Char('`'))
                    break;
                ++j;
            }
            html += escaper.span(pal.string, code.mid(i, j - i));
            i = j;
            continue;
        }
        // Number.
        if (c.isDigit() || (css && (startsCssNumber(code, i) || (cssValue && c == QLatin1Char('#'))))) {
            int j = i + 1;
            while (j < n && (isIdentPart(code.at(j)) || code.at(j) == QLatin1Char('.')))
                ++j;
            if (css && j < n && code.at(j) == QLatin1Char('%'))
                ++j;
            html += escaper.span(pal.number, code.mid(i, j - i));
            i = j;
            continue;
        }
        // Identifier / keyword / type / function.
        if (isIdentStart(c) || (script && c == QLatin1Char('$'))
            || (css && (c == QLatin1Char('-') || c == QLatin1Char('@') || c == QLatin1Char('#')))) {
            int j = i + 1;
            while (j < n
                && (isIdentPart(code.at(j)) || (css && code.at(j) == QLatin1Char('-'))
                    || (script && code.at(j) == QLatin1Char('$'))))
                ++j;
            const QString word = code.mid(i, j - i);
            int k = j;
            while (k < n && code.at(k).isSpace())
                ++k;
            const bool isCall = k < n && code.at(k) == QLatin1Char('(');
            if (script) {
                static const QSet<QString> beforeOperand{QStringLiteral("return"), QStringLiteral("throw"),
                    QStringLiteral("case"), QStringLiteral("typeof"), QStringLiteral("void"), QStringLiteral("delete"),
                    QStringLiteral("yield"), QStringLiteral("await"), QStringLiteral("in"), QStringLiteral("of"),
                    QStringLiteral("instanceof")};
                expectOperand = beforeOperand.contains(word);
            }
            if (css && c == QLatin1Char('@'))
                html += escaper.span(pal.preprocessor, word);
            else if (cssPropertyCandidate && (isIdentStart(c) || c == QLatin1Char('-')) && isCssDeclaration(code, k)) {
                cssValue = true;
                html += escaper.span(pal.keyword, word);
            } else if (keywords && keywords->contains(word))
                html += escaper.span(pal.keyword, word);
            else if (isCall)
                html += escaper.span(pal.function, word);
            else if (css ? !cssValue || word.startsWith(QStringLiteral("--")) : word.at(0).isUpper())
                html += escaper.span(pal.type, word);
            else
                html += escaper.escape(word); // plain identifier uses the base text color
            i = j;
            continue;
        }
        // Whitespace and operators/punctuation: base text color.
        if ((css || script) && !c.isSpace())
            html += escaper.escape(QStringView(code).mid(i++, 1));
        else
            i = appendSeparator(code, i, true, escaper, html, qualifiedDepth);
    }
}

void appendHtml(const QString& code, const Palette& pal, CodeEscaper& escaper, QString& html)
{
    const int n = code.size();
    int pos = 0;
    // Only generated spans reach QTextDocument. Even malformed tags are escaped as source text.
    const auto take = [&](int end, const QString& color = {}) {
        if (end > pos) {
            const auto part = QStringView(code).mid(pos, end - pos);
            html += color.isEmpty() ? escaper.escape(part) : escaper.span(color, part.toString());
            pos = end;
        }
    };
    while (pos < n) {
        const int start = code.indexOf(QLatin1Char('<'), pos);
        if (start < 0) {
            take(n);
            break;
        }
        take(start);
        if (QStringView(code).mid(pos, 4) == QStringLiteral("<!--")) {
            const int end = code.indexOf(QStringLiteral("-->"), pos + 4);
            take(end < 0 ? n : end + 3, pal.comment);
            continue;
        }

        const bool closing = pos + 1 < n && code.at(pos + 1) == QLatin1Char('/');
        take(pos + (closing ? 2 : 1));
        if (pos == n || (!code.at(pos).isLetter() && code.at(pos) != QLatin1Char('!')))
            continue;
        const bool declaration = code.at(pos) == QLatin1Char('!');
        int end = pos + 1;
        while (end < n && !code.at(end).isSpace() && code.at(end) != QLatin1Char('>')
            && code.at(end) != QLatin1Char('/') && code.at(end) != QLatin1Char('<'))
            ++end;
        const QString tag = code.mid(pos, end - pos).toLower();
        take(end, declaration ? pal.preprocessor : pal.keyword);

        bool value = false;
        while (pos < n && code.at(pos) != QLatin1Char('>') && code.at(pos) != QLatin1Char('<')) {
            const QChar c = code.at(pos);
            end = pos + 1;
            if (c.isSpace()) {
                while (end < n && code.at(end).isSpace())
                    ++end;
                take(end);
            } else if (c == QLatin1Char('=') || (c == QLatin1Char('/') && !value)) {
                value = c == QLatin1Char('=');
                take(end);
            } else if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
                end = code.indexOf(c, end);
                take(end < 0 ? n : end + 1, pal.string);
                value = false;
            } else {
                while (end < n && !code.at(end).isSpace() && code.at(end) != QLatin1Char('>')
                    && code.at(end) != QLatin1Char('<') && (value || code.at(end) != QLatin1Char('=')))
                    ++end;
                take(end, value ? pal.string : pal.type);
                value = false;
            }
        }
        if (pos == n || code.at(pos) != QLatin1Char('>'))
            continue;
        take(pos + 1);
        // HTML script/style elements require an end tag even with a trailing slash.
        if (closing || (tag != QStringLiteral("style") && tag != QStringLiteral("script")))
            continue;

        // Raw text in these elements can contain operators such as < and >.
        static const QRegularExpression styleEnd(QStringLiteral(R"(</style\s*>)"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression scriptEnd(QStringLiteral(R"(</script\s*>)"),
            QRegularExpression::CaseInsensitiveOption);
        const bool css = tag == QStringLiteral("style");
        const auto match = (css ? styleEnd : scriptEnd).match(code, pos);
        const int limit = match.hasMatch() ? match.capturedStart() : n;
        appendCLike(code.mid(pos, limit - pos), css ? Syntax::Css : Syntax::JavaScript, pal, escaper, html);
        pos = limit;
    }
}

QString highlightSyntax(const QString& code, bool dark, CodeSourceMap* sourceMap, Syntax syntax)
{
    const auto& pal = paletteFor(dark);
    QString html;
    html.reserve(code.size() * 2);
    CodeEscaper escaper(sourceMap);
    if (syntax == Syntax::Html)
        appendHtml(code, pal, escaper, html);
    else
        appendCLike(code, syntax, pal, escaper, html);
    return codeDocument(html, pal.text);
}
} // namespace

QString highlightCppToHtml(const QString& code, bool darkTheme, CodeSourceMap* sourceMap)
{
    return highlightSyntax(code, darkTheme, sourceMap, Syntax::Cpp);
}

QString highlightQmlToHtml(const QString& code, bool darkTheme, CodeSourceMap* sourceMap)
{
    return highlightSyntax(code, darkTheme, sourceMap, Syntax::Qml);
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
        // Keep QStringLiteral out of local class initializers for MSVC 16.7 (#200).
        // zh_CN: 避免在局部类的成员初始化器中展开 QStringLiteral，兼容 MSVC 16.7。
        QString closing;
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
    const Paragraph meta{QStringLiteral("<p style=\"margin:0;color:%1;\">").arg(pal.metadata), kParagraphEnd};
    const Paragraph context{kParagraph, kParagraphEnd};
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
    if (isHtmlLanguage(language))
        return highlightSyntax(code, dark, sourceMap, Syntax::Html);
    if (language == QStringLiteral("css"))
        return highlightSyntax(code, dark, sourceMap, Syntax::Css);
    if (isJavaScriptLanguage(language))
        return highlightSyntax(code, dark, sourceMap, Syntax::JavaScript);
    return highlightPlainToHtml(code, paletteFor(dark).text, sourceMap);
}

QString highlightCodeToHtml(const QString& code, const QString& language, bool dark, CodeSourceMap* sourceMap)
{
    if (isDiffLanguage(language))
        return highlightDiffToHtml(code, dark, sourceMap);
    return highlightSourceToHtml(code, language, dark, sourceMap);
}

} // namespace fluent::textfields::detail
