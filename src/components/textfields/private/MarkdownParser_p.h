#ifndef FLUENTQT_MARKDOWNPARSER_P_H
#define FLUENTQT_MARKDOWNPARSER_P_H

#include <QColor>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <Qt>

namespace fluent::textfields::detail {

struct MarkdownListItem {
    QString text;
    bool isTask = false;
    bool checked = false;

    bool operator==(const MarkdownListItem& other) const
    {
        return text == other.text && isTask == other.isTask && checked == other.checked;
    }

    bool operator!=(const MarkdownListItem& other) const { return !(*this == other); }
};

struct MarkdownBlock {
    enum class Kind { Heading, Paragraph, CodeFence, BlockQuote, List, Table, ThematicBreak };

    Kind kind = Kind::Paragraph;
    qsizetype sourceStart = 0;
    int headingLevel = 0;
    QString text;
    QString language;
    bool fenceClosed = true;
    bool ordered = false;
    int startNumber = 1;
    QVector<MarkdownListItem> listItems;
    QStringList tableHeaders;
    QVector<Qt::Alignment> tableAlignments;
    QVector<QStringList> tableRows;

    bool operator==(const MarkdownBlock& other) const
    {
        return kind == other.kind && headingLevel == other.headingLevel && text == other.text
            && language == other.language && fenceClosed == other.fenceClosed && ordered == other.ordered
            && startNumber == other.startNumber && listItems == other.listItems && tableHeaders == other.tableHeaders
            && tableAlignments == other.tableAlignments && tableRows == other.tableRows;
    }

    bool operator!=(const MarkdownBlock& other) const { return !(*this == other); }
};

struct MarkdownInlineStyle {
    QColor linkColor;
    QColor inlineCodeBg;
    QColor inlineCodeFg;
    QColor mutedColor;
    QString monoFontFamily;
    QHash<QString, QString> citations;
    // Optional sink during block reconciliation, including references that have not arrived yet.
    QSet<QString>* referencedIds = nullptr;
};

QVector<MarkdownBlock> parseMarkdownBlocks(const QString& source);
QString normalizeCodeLanguage(const QString& rawLanguage);
bool isSafeExternalUrl(const QUrl& url);
QString formatInlineMarkdownToHtml(const QString& text, const MarkdownInlineStyle& style);
QString extractPlainText(const QVector<MarkdownBlock>& blocks, const MarkdownInlineStyle& style = {});

} // namespace fluent::textfields::detail

#endif // FLUENTQT_MARKDOWNPARSER_P_H
