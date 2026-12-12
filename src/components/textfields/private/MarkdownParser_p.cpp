#include "MarkdownParser_p.h"

#include <QRegularExpression>
#include <QTextDocumentFragment>
#include <utility>

namespace fluent::textfields::detail {
namespace {

bool isAsciiAlphaNum(QChar ch)
{
    return (ch >= QLatin1Char('a') && ch <= QLatin1Char('z')) || (ch >= QLatin1Char('A') && ch <= QLatin1Char('Z'))
        || (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'));
}

struct FenceStart {
    QChar marker;
    int length = 0;
    QString language;
};

bool parseFenceStart(const QString& line, FenceStart* out)
{
    int i = 0;
    while (i < line.size() && line.at(i) == QLatin1Char(' ') && i < 3)
        ++i;
    if (i >= line.size())
        return false;
    const QChar ch = line.at(i);
    if (ch != QLatin1Char('`') && ch != QLatin1Char('~'))
        return false;
    int len = 0;
    while (i + len < line.size() && line.at(i + len) == ch)
        ++len;
    if (len < 3)
        return false;
    const QString info = line.mid(i + len).trimmed();
    // CommonMark info strings for backtick fences cannot contain backticks.
    if (ch == QLatin1Char('`') && info.contains(QLatin1Char('`')))
        return false;
    if (out) {
        out->marker = ch;
        out->length = len;
        const QString firstToken = info.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).value(0);
        out->language = firstToken;
    }
    return true;
}

bool isFenceEnd(const QString& line, QChar marker, int minLength)
{
    int i = 0;
    while (i < line.size() && line.at(i) == QLatin1Char(' ') && i < 3)
        ++i;
    int len = 0;
    while (i + len < line.size() && line.at(i + len) == marker)
        ++len;
    if (len < minLength)
        return false;
    for (int j = i + len; j < line.size(); ++j) {
        if (!line.at(j).isSpace())
            return false;
    }
    return true;
}

bool parseAtxHeading(const QString& line, int* level, QString* text)
{
    const QString trimmed = line.trimmed();
    int hashes = 0;
    while (hashes < trimmed.size() && trimmed.at(hashes) == QLatin1Char('#') && hashes < 7)
        ++hashes;
    if (hashes < 1 || hashes > 6)
        return false;
    if (hashes < trimmed.size() && !trimmed.at(hashes).isSpace())
        return false;
    QString content = trimmed.mid(hashes).trimmed();
    // Strip optional closing ATX hashes preceded by whitespace.
    int end = content.size();
    while (end > 0 && content.at(end - 1) == QLatin1Char('#'))
        --end;
    if (end < content.size() && (end == 0 || content.at(end - 1).isSpace()))
        content = content.left(end).trimmed();
    if (level)
        *level = hashes;
    if (text)
        *text = content;
    return true;
}

bool isThematicBreak(const QString& line)
{
    const QString trimmed = line.trimmed();
    if (trimmed.isEmpty())
        return false;
    QChar target;
    int count = 0;
    for (const QChar ch : trimmed) {
        if (ch.isSpace())
            continue;
        if (ch != QLatin1Char('-') && ch != QLatin1Char('*') && ch != QLatin1Char('_'))
            return false;
        if (target.isNull())
            target = ch;
        else if (ch != target)
            return false;
        ++count;
    }
    return count >= 3;
}

bool isBlockQuoteLine(const QString& line, QString* stripped)
{
    int i = 0;
    while (i < line.size() && line.at(i) == QLatin1Char(' ') && i < 3)
        ++i;
    if (i >= line.size() || line.at(i) != QLatin1Char('>'))
        return false;
    int start = i + 1;
    if (start < line.size() && (line.at(start) == QLatin1Char(' ') || line.at(start) == QLatin1Char('\t')))
        ++start;
    if (stripped)
        *stripped = line.mid(start);
    return true;
}

bool parseListLine(const QString& line, bool* ordered, int* number, MarkdownListItem* item)
{
    static const QRegularExpression unorderedRe(QStringLiteral("^\\s{0,3}([-*+])\\s+(.*)$"));
    static const QRegularExpression orderedRe(QStringLiteral("^\\s{0,3}(\\d{1,4})[.)]\\s+(.*)$"));

    QRegularExpressionMatch match = unorderedRe.match(line);
    if (match.hasMatch()) {
        QString body = match.captured(2);
        MarkdownListItem parsedItem;
        if (body.size() >= 4 && body.at(0) == QLatin1Char('[') && body.at(2) == QLatin1Char(']')
            && body.at(3).isSpace()) {
            const QChar mark = body.at(1);
            if (mark == QLatin1Char(' ') || mark == QLatin1Char('x') || mark == QLatin1Char('X')) {
                parsedItem.isTask = true;
                parsedItem.checked = (mark == QLatin1Char('x') || mark == QLatin1Char('X'));
                body = body.mid(4).trimmed();
            }
        }
        parsedItem.text = body;
        if (ordered)
            *ordered = false;
        if (number)
            *number = 1;
        if (item)
            *item = parsedItem;
        return true;
    }

    match = orderedRe.match(line);
    if (match.hasMatch()) {
        if (ordered)
            *ordered = true;
        if (number)
            *number = match.captured(1).toInt();
        if (item) {
            item->isTask = false;
            item->checked = false;
            item->text = match.captured(2);
        }
        return true;
    }
    return false;
}

QStringList splitTableRow(const QString& line)
{
    QString work = line.trimmed();
    if (work.startsWith(QLatin1Char('|')))
        work.remove(0, 1);
    if (work.endsWith(QLatin1Char('|')) && (work.size() < 2 || work.at(work.size() - 2) != QLatin1Char('\\')))
        work.chop(1);

    QStringList cells;
    QString current;
    bool escaped = false;
    for (int i = 0; i < work.size(); ++i) {
        const QChar ch = work.at(i);
        if (escaped) {
            if (ch != QLatin1Char('|'))
                current.append(QLatin1Char('\\'));
            current.append(ch);
            escaped = false;
        } else if (ch == QLatin1Char('\\')) {
            escaped = true;
        } else if (ch == QLatin1Char('|')) {
            cells.append(current.trimmed());
            current.clear();
        } else {
            current.append(ch);
        }
    }
    if (escaped)
        current.append(QLatin1Char('\\'));
    cells.append(current.trimmed());
    return cells;
}

bool parseTableSeparator(const QString& line, QVector<Qt::Alignment>* alignments)
{
    if (!line.contains(QLatin1Char('-')))
        return false;
    const QString trimmed = line.trimmed();
    if (!trimmed.contains(QLatin1Char('|')))
        return false;
    const QStringList parts = splitTableRow(trimmed);
    if (parts.isEmpty())
        return false;

    QVector<Qt::Alignment> result;
    result.reserve(parts.size());
    for (const QString& raw : parts) {
        const QString cell = raw.trimmed();
        if (cell.isEmpty())
            return false;
        const bool leftColon = cell.startsWith(QLatin1Char(':'));
        const bool rightColon = cell.endsWith(QLatin1Char(':')) && cell.size() > 1;
        const int start = leftColon ? 1 : 0;
        const int end = rightColon ? cell.size() - 1 : cell.size();
        if (end <= start)
            return false;
        int hyphens = 0;
        for (int i = start; i < end; ++i) {
            if (cell.at(i) != QLatin1Char('-'))
                return false;
            ++hyphens;
        }
        if (hyphens < 1)
            return false;
        if (leftColon && rightColon)
            result.append(Qt::AlignHCenter);
        else if (rightColon)
            result.append(Qt::AlignRight);
        else
            result.append(Qt::AlignLeft);
    }
    if (alignments)
        *alignments = result;
    return true;
}

bool startsBlockConstruct(const QStringList& lines, int index)
{
    const QString& line = lines.at(index);
    if (line.trimmed().isEmpty())
        return true;
    if (parseFenceStart(line, nullptr) || parseAtxHeading(line, nullptr, nullptr) || isThematicBreak(line)
        || isBlockQuoteLine(line, nullptr) || parseListLine(line, nullptr, nullptr, nullptr)) {
        return true;
    }
    if (line.contains(QLatin1Char('|')) && index + 1 < lines.size()) {
        QVector<Qt::Alignment> align;
        if (parseTableSeparator(lines.at(index + 1), &align)) {
            const QStringList headers = splitTableRow(line);
            if (!headers.isEmpty() && headers.size() == align.size())
                return true;
        }
    }
    return false;
}

QString formatEmphasis(QString escaped)
{
    static const QRegularExpression boldItalicStarRe(QStringLiteral("\\*\\*\\*(.+?)\\*\\*\\*"));
    static const QRegularExpression boldStarRe(QStringLiteral("\\*\\*(.+?)\\*\\*"));
    static const QRegularExpression strikeRe(QStringLiteral("~~(.+?)~~"));

    escaped.replace(boldItalicStarRe, QStringLiteral("<b><i>\\1</i></b>"));
    escaped.replace(boldStarRe, QStringLiteral("<b>\\1</b>"));
    escaped.replace(strikeRe, QStringLiteral("<s>\\1</s>"));

    // Parse __bold__ when surrounded by non-alphanumeric boundaries so C++ identifiers like foo__bar stay intact.
    QString afterDoubleUnderscore;
    afterDoubleUnderscore.reserve(escaped.size());
    int pos = 0;
    while (pos < escaped.size()) {
        const int open = escaped.indexOf(QStringLiteral("__"), pos);
        if (open < 0) {
            afterDoubleUnderscore.append(escaped.mid(pos));
            break;
        }
        const bool leftBoundary = (open == 0) || !isAsciiAlphaNum(escaped.at(open - 1));
        const int close = leftBoundary ? escaped.indexOf(QStringLiteral("__"), open + 2) : -1;
        const bool rightBoundary = (close > open + 2)
            && (close + 2 == escaped.size() || !isAsciiAlphaNum(escaped.at(close + 2)));
        if (leftBoundary && rightBoundary) {
            afterDoubleUnderscore.append(escaped.mid(pos, open - pos));
            afterDoubleUnderscore.append(QStringLiteral("<b>"));
            afterDoubleUnderscore.append(escaped.mid(open + 2, close - (open + 2)));
            afterDoubleUnderscore.append(QStringLiteral("</b>"));
            pos = close + 2;
        } else {
            afterDoubleUnderscore.append(escaped.mid(pos, open - pos + 2));
            pos = open + 2;
        }
    }

    // Single *italic* pass (ignoring escaped \* or empty pairs).
    QString afterItalicStar;
    afterItalicStar.reserve(afterDoubleUnderscore.size());
    pos = 0;
    while (pos < afterDoubleUnderscore.size()) {
        const int open = afterDoubleUnderscore.indexOf(QLatin1Char('*'), pos);
        if (open < 0) {
            afterItalicStar.append(afterDoubleUnderscore.mid(pos));
            break;
        }
        const int close = afterDoubleUnderscore.indexOf(QLatin1Char('*'), open + 1);
        if (close > open + 1 && afterDoubleUnderscore.at(open + 1) != QLatin1Char(' ')
            && afterDoubleUnderscore.at(close - 1) != QLatin1Char(' ')) {
            afterItalicStar.append(afterDoubleUnderscore.mid(pos, open - pos));
            afterItalicStar.append(QStringLiteral("<i>"));
            afterItalicStar.append(afterDoubleUnderscore.mid(open + 1, close - (open + 1)));
            afterItalicStar.append(QStringLiteral("</i>"));
            pos = close + 1;
        } else {
            afterItalicStar.append(afterDoubleUnderscore.mid(pos, open - pos + 1));
            pos = open + 1;
        }
    }

    // Single _italic_ pass respecting identifier boundaries.
    QString afterItalicUnder;
    afterItalicUnder.reserve(afterItalicStar.size());
    pos = 0;
    while (pos < afterItalicStar.size()) {
        const int open = afterItalicStar.indexOf(QLatin1Char('_'), pos);
        if (open < 0) {
            afterItalicUnder.append(afterItalicStar.mid(pos));
            break;
        }
        const bool leftBoundary = (open == 0) || !isAsciiAlphaNum(afterItalicStar.at(open - 1));
        const int close = leftBoundary ? afterItalicStar.indexOf(QLatin1Char('_'), open + 1) : -1;
        const bool rightBoundary = (close > open + 1)
            && (close + 1 == afterItalicStar.size() || !isAsciiAlphaNum(afterItalicStar.at(close + 1)))
            && afterItalicStar.at(open + 1) != QLatin1Char(' ') && afterItalicStar.at(close - 1) != QLatin1Char(' ');
        if (leftBoundary && rightBoundary) {
            afterItalicUnder.append(afterItalicStar.mid(pos, open - pos));
            afterItalicUnder.append(QStringLiteral("<i>"));
            afterItalicUnder.append(afterItalicStar.mid(open + 1, close - (open + 1)));
            afterItalicUnder.append(QStringLiteral("</i>"));
            pos = close + 1;
        } else {
            afterItalicUnder.append(afterItalicStar.mid(pos, open - pos + 1));
            pos = open + 1;
        }
    }

    afterItalicUnder.replace(QLatin1Char('\n'), QStringLiteral("<br/>"));
    return afterItalicUnder;
}

QString formatPlainInlineSegment(const QString& segment, const MarkdownInlineStyle& style)
{
    const QString linkHex =
        (style.linkColor.isValid() ? style.linkColor : QColor(QStringLiteral("#005FB8"))).name(QColor::HexRgb);
    QString out;
    out.reserve(segment.size() + 32);

    int pos = 0;
    while (pos < segment.size()) {
        const int openBracket = segment.indexOf(QLatin1Char('['), pos);
        if (openBracket < 0) {
            out.append(formatEmphasis(segment.mid(pos).toHtmlEscaped()));
            break;
        }
        const int closeBracket = segment.indexOf(QLatin1Char(']'), openBracket + 1);
        if (closeBracket < 0 || closeBracket + 1 >= segment.size()
            || segment.at(closeBracket + 1) != QLatin1Char('(')) {
            out.append(formatEmphasis(segment.mid(pos, openBracket - pos + 1).toHtmlEscaped()));
            pos = openBracket + 1;
            continue;
        }
        const int closeParen = segment.indexOf(QLatin1Char(')'), closeBracket + 2);
        if (closeParen < 0) {
            out.append(formatEmphasis(segment.mid(pos, openBracket - pos + 1).toHtmlEscaped()));
            pos = openBracket + 1;
            continue;
        }

        out.append(formatEmphasis(segment.mid(pos, openBracket - pos).toHtmlEscaped()));

        const QString rawLabel = segment.mid(openBracket + 1, closeBracket - (openBracket + 1));
        QString rawUrl = segment.mid(closeBracket + 2, closeParen - (closeBracket + 2)).trimmed();
        if (rawUrl.startsWith(QLatin1Char('<')) && rawUrl.endsWith(QLatin1Char('>')) && rawUrl.size() >= 2)
            rawUrl = rawUrl.mid(1, rawUrl.size() - 2).trimmed();

        const QUrl parsed = QUrl(rawUrl, QUrl::TolerantMode);
        const QString formattedLabel = formatEmphasis(rawLabel.toHtmlEscaped());
        const bool safeLink = parsed.isValid() && !rawUrl.isEmpty() && isSafeExternalUrl(parsed);
        auto citation = style.citations.constEnd();
        if (rawUrl.startsWith(QStringLiteral("cite:"))) {
            const auto id = rawUrl.mid(5);
            if (style.referencedIds)
                style.referencedIds->insert(id);
            citation = style.citations.constFind(id);
        }
        if (citation != style.citations.constEnd()) {
            const QString caption = rawLabel.isEmpty() ? citation.value().toHtmlEscaped() : formattedLabel;
            out.append(
                QStringLiteral("<a href=\"%1\" title=\"%2\" style=\"color:%3;text-decoration:underline;\">[%4]</a>")
                    .arg(rawUrl.toHtmlEscaped(), citation.value().toHtmlEscaped(), linkHex, caption));
        } else if (safeLink) {
            out.append(QStringLiteral("<a href=\"%1\" style=\"color:%2;text-decoration:underline;\">%3</a>")
                    .arg(rawUrl.toHtmlEscaped(), linkHex, formattedLabel));
        } else {
            out.append(formattedLabel);
        }
        pos = closeParen + 1;
    }
    return out;
}

} // namespace

QVector<MarkdownBlock> parseMarkdownBlocks(const QString& source)
{
    QStringList lines;
    QVector<qsizetype> offsets;
    qsizetype start = 0;
    for (qsizetype pos = 0; pos < source.size(); ++pos) {
        const QChar ch = source.at(pos);
        if (ch != QLatin1Char('\n') && ch != QLatin1Char('\r'))
            continue;
        offsets.append(start);
        lines.append(source.mid(start, pos - start));
        if (ch == QLatin1Char('\r') && pos + 1 < source.size() && source.at(pos + 1) == QLatin1Char('\n'))
            ++pos;
        start = pos + 1;
    }
    offsets.append(start);
    lines.append(source.mid(start));
    QVector<MarkdownBlock> blocks;
    const int n = lines.size();
    int i = 0;

    while (i < n) {
        const QString& line = lines.at(i);
        if (line.trimmed().isEmpty()) {
            ++i;
            continue;
        }

        MarkdownBlock block;
        block.sourceStart = offsets.at(i);
        FenceStart fence;
        if (parseFenceStart(line, &fence)) {
            QStringList codeLines;
            bool closed = false;
            ++i;
            while (i < n) {
                if (isFenceEnd(lines.at(i), fence.marker, fence.length)) {
                    closed = true;
                    ++i;
                    break;
                }
                codeLines.append(lines.at(i));
                ++i;
            }
            if (!closed && !codeLines.isEmpty() && codeLines.last().isEmpty())
                codeLines.removeLast();
            block.kind = MarkdownBlock::Kind::CodeFence;
            block.language = normalizeCodeLanguage(fence.language);
            block.text = codeLines.join(QLatin1Char('\n'));
            block.fenceClosed = closed;
            blocks.append(block);
            continue;
        }

        int headingLevel = 0;
        QString headingText;
        if (parseAtxHeading(line, &headingLevel, &headingText)) {
            block.kind = MarkdownBlock::Kind::Heading;
            block.headingLevel = headingLevel;
            block.text = headingText;
            blocks.append(block);
            ++i;
            continue;
        }

        if (line.contains(QLatin1Char('|')) && i + 1 < n) {
            QVector<Qt::Alignment> alignments;
            if (parseTableSeparator(lines.at(i + 1), &alignments)) {
                const QStringList headers = splitTableRow(line);
                if (!headers.isEmpty() && headers.size() == alignments.size()) {
                    const int colCount = headers.size();
                    QVector<QStringList> rows;
                    i += 2;
                    while (i < n) {
                        const QString& rowLine = lines.at(i);
                        if (rowLine.trimmed().isEmpty() || !rowLine.contains(QLatin1Char('|')))
                            break;
                        if (parseFenceStart(rowLine, nullptr) || parseAtxHeading(rowLine, nullptr, nullptr)
                            || isBlockQuoteLine(rowLine, nullptr)) {
                            break;
                        }
                        QStringList cells = splitTableRow(rowLine);
                        while (cells.size() < colCount)
                            cells.append(QString());
                        if (cells.size() > colCount)
                            cells = cells.mid(0, colCount);
                        rows.append(cells);
                        ++i;
                    }
                    block.kind = MarkdownBlock::Kind::Table;
                    block.tableHeaders = headers;
                    block.tableAlignments = alignments;
                    block.tableRows = rows;
                    blocks.append(block);
                    continue;
                }
            }
        }

        if (isThematicBreak(line)) {
            block.kind = MarkdownBlock::Kind::ThematicBreak;
            blocks.append(block);
            ++i;
            continue;
        }

        QString quoteText;
        if (isBlockQuoteLine(line, &quoteText)) {
            QStringList quoteLines;
            quoteLines.append(quoteText);
            ++i;
            while (i < n && isBlockQuoteLine(lines.at(i), &quoteText)) {
                quoteLines.append(quoteText);
                ++i;
            }
            block.kind = MarkdownBlock::Kind::BlockQuote;
            block.text = quoteLines.join(QLatin1Char('\n')).trimmed();
            blocks.append(block);
            continue;
        }

        bool listOrdered = false;
        int firstNum = 1;
        MarkdownListItem firstItem;
        if (parseListLine(line, &listOrdered, &firstNum, &firstItem)) {
            QVector<MarkdownListItem> items;
            items.append(firstItem);
            ++i;
            while (i < n) {
                const QString& nextLine = lines.at(i);
                if (nextLine.trimmed().isEmpty())
                    break;
                bool nextOrdered = false;
                int nextNum = 1;
                MarkdownListItem nextItem;
                if (parseListLine(nextLine, &nextOrdered, &nextNum, &nextItem)) {
                    if (nextOrdered != listOrdered)
                        break;
                    items.append(nextItem);
                    ++i;
                    continue;
                }
                if (startsBlockConstruct(lines, i))
                    break;
                items.last().text.append(QLatin1Char(' ') + nextLine.trimmed());
                ++i;
            }
            block.kind = MarkdownBlock::Kind::List;
            block.ordered = listOrdered;
            block.startNumber = firstNum;
            block.listItems = items;
            blocks.append(block);
            continue;
        }

        QStringList paraLines;
        paraLines.append(line.trimmed());
        ++i;
        while (i < n && !startsBlockConstruct(lines, i)) {
            paraLines.append(lines.at(i).trimmed());
            ++i;
        }
        block.kind = MarkdownBlock::Kind::Paragraph;
        block.text = paraLines.join(QLatin1Char('\n'));
        blocks.append(block);
    }

    return blocks;
}

QString normalizeCodeLanguage(const QString& rawLanguage)
{
    QString value = rawLanguage.trimmed().toLower();
    if (value == QStringLiteral("c++") || value == QStringLiteral("cxx") || value == QStringLiteral("cc")
        || value == QStringLiteral("hpp") || value == QStringLiteral("h")) {
        return QStringLiteral("cpp");
    }
    if (value == QStringLiteral("py") || value == QStringLiteral("py3"))
        return QStringLiteral("python");
    if (value.isEmpty() || value == QStringLiteral("text") || value == QStringLiteral("plaintext")
        || value == QStringLiteral("txt")) {
        return QStringLiteral("plain");
    }
    return value;
}

bool isSafeExternalUrl(const QUrl& url)
{
    if (!url.isValid())
        return false;
    const QString scheme = url.scheme().toLower();
    return scheme == QStringLiteral("http") || scheme == QStringLiteral("https") || scheme == QStringLiteral("mailto");
}

static QString inlineHtml(const QString& text, const MarkdownInlineStyle& style, bool padCode)
{
    if (text.isEmpty())
        return QString();

    struct Segment {
        bool isCode = false;
        QString text;
    };

    QVector<Segment> segments;
    int pos = 0;
    while (pos < text.size()) {
        const int open = text.indexOf(QLatin1Char('`'), pos);
        if (open < 0) {
            segments.append({false, text.mid(pos)});
            break;
        }
        int tickCount = 0;
        while (open + tickCount < text.size() && text.at(open + tickCount) == QLatin1Char('`'))
            ++tickCount;

        int searchFrom = open + tickCount;
        int close = -1;
        while (searchFrom < text.size()) {
            const int candidate = text.indexOf(QLatin1Char('`'), searchFrom);
            if (candidate < 0)
                break;
            int candCount = 0;
            while (candidate + candCount < text.size() && text.at(candidate + candCount) == QLatin1Char('`'))
                ++candCount;
            if (candCount == tickCount) {
                close = candidate;
                break;
            }
            searchFrom = candidate + candCount;
        }

        if (close < 0) {
            segments.append({false, text.mid(pos)});
            break;
        }
        if (open > pos)
            segments.append({false, text.mid(pos, open - pos)});
        segments.append({true, text.mid(open + tickCount, close - (open + tickCount))});
        pos = close + tickCount;
    }

    const QString codeBg =
        (style.inlineCodeBg.isValid() ? style.inlineCodeBg : QColor(QStringLiteral("#EFEFEF"))).name(QColor::HexRgb);
    const QString codeFg =
        (style.inlineCodeFg.isValid() ? style.inlineCodeFg : QColor(QStringLiteral("#1F1F1F"))).name(QColor::HexRgb);
    const QString monoFamily =
        (style.monoFontFamily.isEmpty() ? QStringLiteral("monospace") : style.monoFontFamily).toHtmlEscaped();

    QString html;
    html.reserve(text.size() + 64);
    for (const Segment& seg : std::as_const(segments)) {
        if (!seg.isCode) {
            html.append(formatPlainInlineSegment(seg.text, style));
            continue;
        }
        QString codeText = seg.text;
        if (codeText.size() >= 2 && codeText.startsWith(QLatin1Char(' ')) && codeText.endsWith(QLatin1Char(' '))
            && !codeText.trimmed().isEmpty()) {
            codeText = codeText.mid(1, codeText.size() - 2);
        }
        html.append(QStringLiteral("<span style=\"font-family:'%1';background-color:%2;color:%3;\">%4</span>")
                .arg(monoFamily, codeBg, codeFg,
                    padCode ? QStringLiteral("&nbsp;%1&nbsp;").arg(codeText.toHtmlEscaped())
                            : codeText.toHtmlEscaped()));
    }
    return html;
}

QString formatInlineMarkdownToHtml(const QString& text, const MarkdownInlineStyle& style)
{
    return inlineHtml(text, style, true);
}

QString extractPlainText(const QVector<MarkdownBlock>& blocks, const MarkdownInlineStyle& style)
{
    const auto inlinePlainText = [&style](const QString& text) {
        return QTextDocumentFragment::fromHtml(inlineHtml(text, style, false)).toPlainText();
    };
    QStringList chunks;
    chunks.reserve(blocks.size());
    for (const MarkdownBlock& block : blocks) {
        switch (block.kind) {
        case MarkdownBlock::Kind::Heading:
        case MarkdownBlock::Kind::Paragraph:
        case MarkdownBlock::Kind::BlockQuote:
            chunks.append(inlinePlainText(block.text));
            break;
        case MarkdownBlock::Kind::CodeFence:
            chunks.append(block.text);
            break;
        case MarkdownBlock::Kind::List: {
            QStringList itemLines;
            for (int idx = 0; idx < block.listItems.size(); ++idx) {
                const MarkdownListItem& item = block.listItems.at(idx);
                const QString text = inlinePlainText(item.text);
                if (item.isTask) {
                    itemLines.append(
                        QStringLiteral("[%1] %2").arg(item.checked ? QStringLiteral("x") : QStringLiteral(" "), text));
                } else if (block.ordered) {
                    itemLines.append(QStringLiteral("%1. %2").arg(block.startNumber + idx).arg(text));
                } else {
                    itemLines.append(text);
                }
            }
            if (!itemLines.isEmpty())
                chunks.append(itemLines.join(QLatin1Char('\n')));
            break;
        }
        case MarkdownBlock::Kind::Table: {
            QStringList lines;
            auto rowText = [&inlinePlainText](const QStringList& row) {
                QStringList cells;
                for (const QString& cell : row)
                    cells.append(inlinePlainText(cell));
                return cells.join(QStringLiteral(" | "));
            };
            if (!block.tableHeaders.isEmpty())
                lines.append(rowText(block.tableHeaders));
            for (const QStringList& row : block.tableRows)
                lines.append(rowText(row));
            if (!lines.isEmpty())
                chunks.append(lines.join(QLatin1Char('\n')));
            break;
        }
        case MarkdownBlock::Kind::ThematicBreak:
            break;
        }
    }
    return chunks.join(QStringLiteral("\n\n"));
}

} // namespace fluent::textfields::detail
