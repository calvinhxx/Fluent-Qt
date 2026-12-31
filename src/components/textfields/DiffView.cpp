#include "components/textfields/DiffView.h"

#include "compatibility/AccessibilityCompat.h"
#include "compatibility/private/ClipboardCompat_p.h"
#include "components/basicinput/Button.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/scrolling/ScrollView.h"
#include "components/textfields/Label.h"
#include "components/textfields/private/CodeHighlighter_p.h"
#include "design/CornerRadius.h"
#include "design/Typography.h"

#include <QColor>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHash>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QResizeEvent>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QVBoxLayout>
#include <algorithm>
#include <utility>

namespace fluent::textfields {

namespace {

enum class RawOp { Equal, Remove, Add };

struct WordSpan {
    int start = 0;
    int length = 0;
};

struct RawDiffLine {
    RawOp op = RawOp::Equal;
    int origLine = -1; // 1-based line number, or -1 if absent
    int modLine = -1;  // 1-based line number, or -1 if absent
    QString text;
    int hunkIndex = -1;
};

struct DisplayCell {
    int lineNumber = -1;
    QString text;
    DiffView::LineKind kind = DiffView::LineKind::Empty;
    QVector<WordSpan> wordSpans;
    int originalContextLine = -1;
};

struct DisplayRow {
    bool isFoldMarker = false;
    int foldedCount = 0;
    int hunkIndex = -1;
    DisplayCell left;  // Unified mode stores the single stream entry here
    DisplayCell right; // Unused in Unified mode
};

struct RawHunk {
    int rawStart = 0;
    int rawEnd = 0; // exclusive
    int sideRowIndex = 0;
    int unifiedRowIndex = 0;
    DiffView::ReviewState review = DiffView::ReviewState::Unreviewed;
};

QString normalizeDiffLanguage(const QString& language)
{
    const QString trimmed = language.trimmed().toLower();
    if (trimmed.isEmpty())
        return QStringLiteral("plain");
    if (trimmed == QStringLiteral("c++") || trimmed == QStringLiteral("cxx") || trimmed == QStringLiteral("cc")
        || trimmed == QStringLiteral("hpp") || trimmed == QStringLiteral("hh") || trimmed == QStringLiteral("h")) {
        return QStringLiteral("cpp");
    }
    if (trimmed == QStringLiteral("py"))
        return QStringLiteral("python");
    return trimmed;
}

QStringList fileRecords(const QString& text, bool splitBareCR)
{
    QStringList records;
    int start = 0;
    for (int i = 0; i < text.size(); ++i) {
        if (text.at(i) != QLatin1Char('\n')
            && !(splitBareCR && text.at(i) == QLatin1Char('\r')
                && (i + 1 == text.size() || text.at(i + 1) != QLatin1Char('\n'))))
            continue;
        records.append(text.mid(start, i - start + 1));
        start = i + 1;
    }
    if (start < text.size())
        records.append(text.mid(start));
    return records;
}

QVector<QVector<QTextLayout::FormatRange>>
extractSyntaxFormats(const QString& text, const QString& normalizedLang, bool dark)
{
    if (text.isEmpty())
        return {};

    QTextDocument doc;
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    doc.setHtml(detail::highlightSourceToHtml(normalized, normalizedLang, dark));
    QVector<QVector<QTextLayout::FormatRange>> perLine;
    perLine.reserve(doc.blockCount());
    for (auto block = doc.begin(); block.isValid(); block = block.next())
        perLine.append(block.textFormats());
    return perLine;
}

struct TokenSlice {
    int start = 0;
    int length = 0;
    QString text;
};

QVector<TokenSlice> tokenizeLineForWordDiff(const QString& line)
{
    QVector<TokenSlice> tokens;
    const int n = line.size();
    int i = 0;
    while (i < n) {
        const QChar c = line.at(i);
        int j = i + 1;
        if (c.isLetterOrNumber() || c == QLatin1Char('_')) {
            while (j < n && (line.at(j).isLetterOrNumber() || line.at(j) == QLatin1Char('_')))
                ++j;
        } else if (c.isSpace()) {
            while (j < n && line.at(j).isSpace())
                ++j;
        }
        tokens.append({i, j - i, line.mid(i, j - i)});
        i = j;
    }
    return tokens;
}

void computeWordDiffSpans(const QString& leftText,
    const QString& rightText,
    QVector<WordSpan>& outLeft,
    QVector<WordSpan>& outRight)
{
    outLeft.clear();
    outRight.clear();
    if (leftText == rightText)
        return;

    const QVector<TokenSlice> a = tokenizeLineForWordDiff(leftText);
    const QVector<TokenSlice> b = tokenizeLineForWordDiff(rightText);
    const int m = a.size();
    const int n = b.size();
    if (m == 0) {
        if (!rightText.isEmpty())
            outRight.append({0, static_cast<int>(rightText.size())});
        return;
    }
    if (n == 0) {
        if (!leftText.isEmpty())
            outLeft.append({0, static_cast<int>(leftText.size())});
        return;
    }
    if (static_cast<qint64>(m) * n > 16384) {
        outLeft.append({0, static_cast<int>(leftText.size())});
        outRight.append({0, static_cast<int>(rightText.size())});
        return;
    }

    QVector<int> dp((m + 1) * (n + 1), 0);
    const auto at = [n](int r, int c) -> int { return r * (n + 1) + c; };
    for (int i = m - 1; i >= 0; --i) {
        for (int j = n - 1; j >= 0; --j) {
            if (a[i].text == b[j].text)
                dp[at(i, j)] = dp[at(i + 1, j + 1)] + 1;
            else
                dp[at(i, j)] = std::max(dp[at(i + 1, j)], dp[at(i, j + 1)]);
        }
    }

    QVector<bool> matchedA(m, false);
    QVector<bool> matchedB(n, false);
    int i = 0;
    int j = 0;
    while (i < m && j < n) {
        if (a[i].text == b[j].text) {
            matchedA[i] = true;
            matchedB[j] = true;
            ++i;
            ++j;
        } else if (dp[at(i + 1, j)] >= dp[at(i, j + 1)]) {
            ++i;
        } else {
            ++j;
        }
    }

    const auto mergeSpans =
        [](const QVector<TokenSlice>& tokens, const QVector<bool>& matched, QVector<WordSpan>& out) {
            for (int idx = 0; idx < tokens.size(); ++idx) {
                if (matched[idx])
                    continue;
                const int start = tokens[idx].start;
                int end = start + tokens[idx].length;
                while (idx + 1 < tokens.size() && !matched[idx + 1]) {
                    ++idx;
                    end = tokens[idx].start + tokens[idx].length;
                }
                out.append({start, end - start});
            }
        };
    mergeSpans(a, matchedA, outLeft);
    mergeSpans(b, matchedB, outRight);
}

// Use unique common records as anchors, keeping the longest subsequence in file order.
using LinePair = std::pair<int, int>;

QVector<LinePair> commonAnchors(const QStringList& left, const QStringList& right, int start, int leftEnd, int rightEnd)
{
    const auto uniquePositions = [start](const QStringList& lines, int end) {
        QHash<QString, int> positions;
        for (int i = start; i < end; ++i) {
            auto it = positions.find(lines.at(i));
            if (it == positions.end())
                positions.insert(lines.at(i), i);
            else
                it.value() = -1;
        }
        return positions;
    };
    const auto leftPositions = uniquePositions(left, leftEnd);
    const auto rightPositions = uniquePositions(right, rightEnd);
    QVector<LinePair> candidates;
    QVector<int> tails;
    QVector<int> previous;
    for (int i = start; i < leftEnd; ++i) {
        const auto& line = left.at(i);
        const int j = rightPositions.value(line, -1);
        if (j < 0 || leftPositions.value(line) != i)
            continue;
        const auto pos = std::lower_bound(tails.begin(), tails.end(), j, [&](int index, int column) {
            return candidates.at(index).second < column;
        });
        previous.append(pos == tails.begin() ? -1 : *(pos - 1));
        const int index = candidates.size();
        candidates.append({i, j});
        if (pos == tails.end())
            tails.append(index);
        else
            *pos = index;
    }
    QVector<LinePair> anchors(tails.size());
    if (!tails.isEmpty()) {
        int i = tails.last();
        for (int k = anchors.size(); k-- > 0; i = previous.at(i))
            anchors[k] = candidates.at(i);
    }
    return anchors;
}

QVector<RawDiffLine> computeRawLineDiff(const QStringList& orig, const QStringList& mod, bool& coarse)
{
    QVector<RawDiffLine> out;
    int a = 0;
    int b = 0;
    const auto equal = [&]() {
        out.append({RawOp::Equal, a + 1, b + 1, orig.at(a)});
        ++a;
        ++b;
    };
    const auto remove = [&]() {
        out.append({RawOp::Remove, a + 1, -1, orig.at(a)});
        ++a;
    };
    const auto add = [&]() {
        out.append({RawOp::Add, -1, b + 1, mod.at(b)});
        ++b;
    };
    qint64 budget = 250000;
    const auto diffGap = [&](int endA, int endB) {
        while (a < endA && b < endB && orig.at(a) == mod.at(b))
            equal();
        int stopA = endA;
        int stopB = endB;
        while (a < stopA && b < stopB && orig.at(stopA - 1) == mod.at(stopB - 1)) {
            --stopA;
            --stopB;
        }
        const int m = stopA - a;
        const int n = stopB - b;
        const qint64 cells = static_cast<qint64>(m) * n;
        if (cells > 0 && cells <= budget) {
            budget -= cells;
            const int stride = n + 1;
            QVector<int> dp((m + 1) * stride, 0);
            for (int i = m; i-- > 0;) {
                for (int j = n; j-- > 0;) {
                    const int k = i * stride + j;
                    dp[k] =
                        orig.at(a + i) == mod.at(b + j) ? 1 + dp[k + stride + 1] : std::max(dp[k + stride], dp[k + 1]);
                }
            }
            const int baseA = a;
            const int baseB = b;
            while (a < stopA && b < stopB) {
                const int k = (a - baseA) * stride + b - baseB;
                if (orig.at(a) == mod.at(b))
                    equal();
                else if (dp[k + stride] >= dp[k + 1])
                    remove();
                else
                    add();
            }
        } else if (cells > budget) {
            // Unanchored, repetitive regions can still contain long aligned runs.
            // Keep them, and label the comparison as coarse if the exact search was bounded.
            coarse = true;
            if (m == n) {
                const int offset = b - a;
                while (a < stopA) {
                    if (orig.at(a) == mod.at(b)) {
                        equal();
                    } else {
                        while (a < stopA && orig.at(a) != mod.at(a + offset))
                            remove();
                        while (b < a + offset)
                            add();
                    }
                }
            }
        }
        while (a < stopA)
            remove();
        while (b < stopB)
            add();
        while (a < endA)
            equal();
    };
    while (a < orig.size() && b < mod.size() && orig.at(a) == mod.at(b))
        equal();
    int endA = orig.size();
    int endB = mod.size();
    while (a < endA && b < endB && orig.at(endA - 1) == mod.at(endB - 1)) {
        --endA;
        --endB;
    }
    if (static_cast<qint64>(endA - a) * (endB - b) > budget) {
        const auto anchors = commonAnchors(orig, mod, a, endA, endB);
        for (const auto& anchor : anchors) {
            diffGap(anchor.first, anchor.second);
            equal();
        }
    }
    diffGap(endA, endB);
    while (a < orig.size())
        equal();
    return out;
}

// Re-evaluate on every layout request, including content and font changes at a fixed width.
class DiffHeaderLayout final : public QBoxLayout {
public:
    DiffHeaderLayout(Label* title, Label* stats, QWidget* parent)
        : QBoxLayout(LeftToRight, parent), m_title(title), m_stats(stats)
    {
        setContentsMargins(8, 8, 8, 8);
        setSpacing(8);
        auto* labels = new QHBoxLayout;
        labels->addWidget(title, 1);
        labels->addWidget(stats);
        addLayout(labels, 1);
        m_actions->setSpacing(4);
        m_actions->addLayout(navigation);
        m_actions->addLayout(commands);
        addLayout(m_actions);
    }

    void setGeometry(const QRect& rect) override
    {
        const int available = rect.width() - contentsMargins().left() - contentsMargins().right();
        const int buttons = navigation->minimumSize().width() + commands->minimumSize().width() + m_actions->spacing();
        const auto font = m_title->fontMetrics();
        const int titleWidth = qMin(font.horizontalAdvance(m_title->text()), 12 * font.averageCharWidth());
        const bool stack = available < buttons + m_stats->sizeHint().width() + 2 * spacing() + titleWidth;
        const Direction bar = stack ? TopToBottom : LeftToRight;
        const Direction actions = available < buttons ? TopToBottom : LeftToRight;
        if (direction() != bar || m_actions->direction() != actions) {
            setDirection(bar);
            setStretch(0, stack ? 0 : 1);
            m_actions->setDirection(actions);
            parentWidget()->updateGeometry();
        }
        QBoxLayout::setGeometry(rect);
    }

    QHBoxLayout* const navigation = new QHBoxLayout;
    QHBoxLayout* const commands = new QHBoxLayout;

private:
    Label* m_title;
    Label* m_stats;
    QBoxLayout* m_actions = new QHBoxLayout;
};

} // namespace

class DiffView::ViewportWidget final : public QWidget {
public:
    explicit ViewportWidget(DiffView* owner) : QWidget(owner), m_owner(owner) { setAutoFillBackground(false); }

    QVector<RawDiffLine> rawLines;
    QVector<RawHunk> hunks;
    QVector<DisplayRow> sideRows;
    QVector<DisplayRow> unifiedRows;
    QVector<QVector<QTextLayout::FormatRange>> origFormats;
    QVector<QVector<QTextLayout::FormatRange>> modFormats;
    bool darkSyntax = false;
    bool coarse = false;
    bool hasBareCR = false;
    int maxLineNumber = 1;
    int sourceTextWidth = 0;
    int maxTextWidth = 0;
    bool unified = false;
    bool showLineNumbers = true;
    int currentHunk = -1;
    quint64 hunkRevision = 0;
    int originalLines = 0;
    int modifiedLines = 0;
    bool pendingDiff = false;
    QHash<int, QString> originalNotes;
    QHash<int, QString> modifiedNotes;

    QString annotation(const DisplayCell& cell, bool original) const
    {
        if (originalNotes.isEmpty() && modifiedNotes.isEmpty())
            return {};
        if (original)
            return originalNotes.value(cell.lineNumber);
        const auto note = modifiedNotes.value(cell.lineNumber);
        if (cell.originalContextLine <= 0)
            return note;
        const auto old = originalNotes.value(cell.originalContextLine);
        if (old.isEmpty() || old == note)
            return note;
        return note.isEmpty() ? old : old + QStringLiteral(" · ") + note;
    }

    const QVector<DisplayRow>& activeRows() const { return unified ? unifiedRows : sideRows; }

    int rowHeight() const
    {
        const QFontMetrics fm{font()};
        return std::max(22, fm.height() + 6);
    }

    int gutterWidth() const
    {
        if (!showLineNumbers)
            return 22;
        const int digits = std::max(2, static_cast<int>(QString::number(maxLineNumber).size()));
        const QFontMetrics fm{font()};
        return fm.horizontalAdvance(QString(digits, QLatin1Char('9'))) + 26;
    }

    void measureVisibleRows()
    {
        // Both presentations contain the same unfolded text, paired or stacked.
        const QFontMetrics fm{font()};
        sourceTextWidth = 0;
        for (const auto& row : unifiedRows) {
            if (!row.isFoldMarker)
                sourceTextWidth = std::max(sourceTextWidth, fm.horizontalAdvance(row.left.text));
        }
        measureAnnotations();
    }

    void measureAnnotations()
    {
        // Keep typing a comment independent of font shaping for unannotated source lines.
        maxTextWidth = sourceTextWidth;
        if (originalNotes.isEmpty() && modifiedNotes.isEmpty())
            return;
        const QFontMetrics fm{font()};
        for (const auto& row : unifiedRows) {
            if (row.isFoldMarker)
                continue;
            const auto note = annotation(row.left, row.left.kind == LineKind::Removed);
            if (!note.isEmpty())
                maxTextWidth = std::max(maxTextWidth,
                    fm.horizontalAdvance(row.left.text) + fm.horizontalAdvance(note) + 24);
        }
    }

    void updateCanvasSize(int minViewportWidth)
    {
        const int gw = gutterWidth();
        const int minPaneWidth = std::max(220, (minViewportWidth - 2) / (unified ? 1 : 2));
        const int neededWidth = unified
            ? std::max(minViewportWidth, gw + 18 + maxTextWidth + 24)
            : std::max(minViewportWidth, 2 * std::max(minPaneWidth, gw + 18 + maxTextWidth + 20) + 1);
        const int totalHeight = std::max(1, static_cast<int>(activeRows().size()) * rowHeight() + 8);
        if (size() != QSize(neededWidth, totalHeight))
            setFixedSize(neededWidth, totalHeight);
        update();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        // The scroll viewport gets its first usable width after the outer widget resizes.
        if (event->type() == QEvent::Resize)
            updateCanvasSize(static_cast<QResizeEvent*>(event)->size().width());
        return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent* event) override
    {
        if (!m_owner)
            return;
        QPainter painter(this);
        const QRect dirty = event->rect();
        const bool dark = m_owner->effectiveThemeUsesDarkAppearance();
        const auto& colors = m_owner->themeColorsRef();
        painter.fillRect(dirty, colors.bgLayer);
        const QFont mono = font();
        const QFontMetrics fm(mono);
        const int rh = rowHeight();
        const int gw = unified ? (showLineNumbers ? gutterWidth() * 2 - 14 : 26) : gutterWidth();

        const QColor addedBg = dark ? QColor(35, 134, 54, 62) : QColor(46, 160, 67, 42);
        const QColor addedWordBg = dark ? QColor(46, 160, 67, 130) : QColor(46, 160, 67, 92);
        const QColor removedBg = dark ? QColor(248, 81, 73, 62) : QColor(248, 81, 73, 42);
        const QColor removedWordBg = dark ? QColor(248, 81, 73, 132) : QColor(248, 81, 73, 94);
        const QColor emptyBg = dark ? QColor(255, 255, 255, 10) : QColor(0, 0, 0, 9);
        const QColor foldBg = dark ? QColor(56, 139, 253, 34) : QColor(56, 139, 253, 24);
        const QColor lineNoColor = colors.textTertiary;
        const QColor markerAddColor = dark ? QColor(126, 231, 135) : QColor(26, 127, 55);
        const QColor markerDelColor = dark ? QColor(255, 161, 152) : QColor(207, 34, 46);

        const auto cellFill = [&](DiffView::LineKind kind) -> QColor {
            switch (kind) {
            case DiffView::LineKind::Added:
                return addedBg;
            case DiffView::LineKind::Removed:
                return removedBg;
            case DiffView::LineKind::Modified:
                return QColor(); // determined per side below
            case DiffView::LineKind::Empty:
                return emptyBg;
            case DiffView::LineKind::Context:
                break;
            }
            return QColor();
        };

        const auto drawCell = [&](const QRect& cellRect, const DisplayCell& cell, bool isOriginal,
                                  bool isActiveHunkRow) {
            QColor bg = cellFill(cell.kind);
            if (cell.kind == DiffView::LineKind::Modified)
                bg = isOriginal ? removedBg : addedBg;
            if (bg.isValid() && bg.alpha() > 0)
                painter.fillRect(cellRect, bg);

            if (isActiveHunkRow && cell.kind != DiffView::LineKind::Context && cell.kind != DiffView::LineKind::Empty) {
                painter.fillRect(QRect(cellRect.left(), cellRect.top(), 3, cellRect.height()), colors.accentDefault);
            }

            if (cell.kind == DiffView::LineKind::Empty)
                return;

            // Gutter: line number + +/- marker
            painter.setFont(mono);
            painter.setPen(lineNoColor);
            if (showLineNumbers && cell.lineNumber > 0) {
                const QRect numRect(cellRect.left() + 6, cellRect.top(), gw - 24, cellRect.height());
                painter.drawText(numRect, Qt::AlignRight | Qt::AlignVCenter, QString::number(cell.lineNumber));
            }
            const bool isRemove = cell.kind == DiffView::LineKind::Removed
                || (cell.kind == DiffView::LineKind::Modified && isOriginal);
            const bool isAdd = cell.kind == DiffView::LineKind::Added
                || (cell.kind == DiffView::LineKind::Modified && !isOriginal);
            if (isRemove || isAdd) {
                painter.setPen(isRemove ? markerDelColor : markerAddColor);
                const QRect markRect(cellRect.left() + gw - 16, cellRect.top(), 14, cellRect.height());
                painter.drawText(markRect, Qt::AlignCenter, isRemove ? QStringLiteral("-") : QStringLiteral("+"));
            }

            // Text content + syntax highlighting + inline word-diff highlight
            const int textX = cellRect.left() + gw + 8;
            const auto note = annotation(cell, isOriginal);
            if (!note.isEmpty()) {
                const int x = textX + fm.horizontalAdvance(cell.text) + 12;
                painter.setPen(colors.accentDefault);
                painter.drawLine(x, cellRect.top() + 4, x, cellRect.bottom() - 4);
                painter.setPen(colors.textPrimary);
                painter.drawText(QRect(x + 8, cellRect.top(), qMax(0, cellRect.right() - x - 12), cellRect.height()),
                    Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, note);
            }
            if (cell.text.isEmpty())
                return;
            QTextLayout textLayout(cell.text, mono);
            QVector<QTextLayout::FormatRange> formats;
            const QColor wordBg = (isRemove ? removedWordBg : addedWordBg);
            for (const WordSpan& span : cell.wordSpans) {
                QTextLayout::FormatRange wr;
                wr.start = span.start;
                wr.length = span.length;
                wr.format.setBackground(wordBg);
                formats.append(wr);
            }
            const auto& syntax = isOriginal ? origFormats : modFormats;
            if (cell.lineNumber > 0 && cell.lineNumber <= syntax.size())
                formats += syntax.at(cell.lineNumber - 1);
            textLayout.setFormats(formats);
            textLayout.beginLayout();
            QTextLine line = textLayout.createLine();
            if (line.isValid()) {
                line.setLineWidth(std::max(100, cellRect.width() - gw - 16));
                painter.save();
                painter.setClipRect(cellRect.adjusted(0, 0, -4, 0), Qt::IntersectClip);
                painter.setPen(colors.textPrimary);
                line.draw(&painter, QPointF(textX, cellRect.top() + (cellRect.height() - fm.height()) / 2.0));
                painter.restore();
            }
            textLayout.endLayout();
        };

        const QVector<DisplayRow>& rows = activeRows();
        const int firstRow = std::max(0, (dirty.top() - 4) / rh);
        const int lastRow = std::min(static_cast<int>(rows.size()) - 1, dirty.bottom() / rh + 1);
        const int splitX = width() / 2;

        if (!unified) {
            painter.setPen(colors.strokeDivider);
            painter.drawLine(splitX, dirty.top(), splitX, dirty.bottom());
        }

        for (int r = firstRow; r <= lastRow; ++r) {
            const DisplayRow& row = rows.at(r);
            const QRect rowRect(0, 4 + r * rh, width(), rh);
            if (row.isFoldMarker) {
                painter.fillRect(rowRect, foldBg);
                painter.setFont(mono);
                painter.setPen(colors.textSecondary);
                painter.drawText(rowRect, Qt::AlignCenter,
                    QStringLiteral("··· %1 unchanged lines ···").arg(row.foldedCount));
                continue;
            }
            const bool activeHunk = currentHunk >= 0 && row.hunkIndex == currentHunk;
            if (unified) {
                drawCell(rowRect, row.left, row.left.kind == DiffView::LineKind::Removed, activeHunk);
            } else {
                const QRect leftRect(0, rowRect.top(), splitX, rh);
                const QRect rightRect(splitX + 1, rowRect.top(), width() - splitX - 1, rh);
                drawCell(leftRect, row.left, true, activeHunk);
                drawCell(rightRect, row.right, false, activeHunk);
            }
        }
    }

private:
    DiffView* m_owner = nullptr;
};

DiffView::DiffView(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("fluentDiffView"));
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(1, 1, 1, 1);
    root->setSpacing(0);

    m_headerBar = new QWidget(this);
    m_headerBar->setObjectName(QStringLiteral("fluentDiffViewHeader"));
    // Let the header shrink enough to wrap, even as a top-level window.
    m_headerBar->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_titleLabel = new Label(m_headerBar);
    m_titleLabel->setObjectName(QStringLiteral("fluentDiffViewTitleLabel"));
    m_titleLabel->setTextFormat(Qt::PlainText);
    m_titleLabel->setFluentTypography(Typography::FontRole::BodyStrong);
    m_titleLabel->setTextElideMode(Qt::ElideMiddle);
    m_titleLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_titleLabel->setTextColorRole(Label::TextColorRole::Primary);

    m_statsLabel = new Label(m_headerBar);
    m_statsLabel->setObjectName(QStringLiteral("fluentDiffViewStatsLabel"));
    m_statsLabel->setFluentTypography(Typography::FontRole::Caption);
    m_statsLabel->setTextColorRole(Label::TextColorRole::Secondary);

    m_prevHunkButton = new basicinput::Button(m_headerBar);
    m_prevHunkButton->setObjectName(QStringLiteral("fluentDiffViewPrevButton"));
    m_prevHunkButton->setFluentStyle(basicinput::Button::Subtle);
    m_prevHunkButton->setFluentSize(basicinput::Button::Small);
    m_prevHunkButton->setFluentLayout(basicinput::Button::IconOnly);
    m_prevHunkButton->setIconGlyph(Typography::Icons::ChevronUp, Typography::IconSize::Compact);
    m_prevHunkButton->setAccessibleName(QStringLiteral("Previous change hunk"));

    m_nextHunkButton = new basicinput::Button(m_headerBar);
    m_nextHunkButton->setObjectName(QStringLiteral("fluentDiffViewNextButton"));
    m_nextHunkButton->setFluentStyle(basicinput::Button::Subtle);
    m_nextHunkButton->setFluentSize(basicinput::Button::Small);
    m_nextHunkButton->setFluentLayout(basicinput::Button::IconOnly);
    m_nextHunkButton->setIconGlyph(Typography::Icons::ChevronDown, Typography::IconSize::Compact);
    m_nextHunkButton->setAccessibleName(QStringLiteral("Next change hunk"));

    m_modeToggleButton = new basicinput::Button(QStringLiteral("Unified"), m_headerBar);
    m_modeToggleButton->setObjectName(QStringLiteral("fluentDiffViewModeButton"));
    m_modeToggleButton->setFluentStyle(basicinput::Button::Subtle);
    m_modeToggleButton->setFluentSize(basicinput::Button::Small);
    m_modeToggleButton->setAccessibleName(QStringLiteral("Switch diff view mode"));

    m_copyButton = new basicinput::Button(QStringLiteral("Copy patch"), m_headerBar);
    m_copyButton->setObjectName(QStringLiteral("fluentDiffViewCopyButton"));
    m_copyButton->setFluentStyle(basicinput::Button::Subtle);
    m_copyButton->setFluentSize(basicinput::Button::Small);
    m_copyButton->setFluentLayout(basicinput::Button::IconBefore);
    m_copyButton->setIconGlyph(Typography::Icons::Copy, Typography::IconSize::Compact);
    m_copyButton->setAccessibleName(QStringLiteral("Copy unified patch"));

    auto* header = new DiffHeaderLayout(m_titleLabel, m_statsLabel, m_headerBar);
    header->navigation->setSpacing(4);
    header->navigation->addStretch();
    header->navigation->addWidget(m_prevHunkButton);
    header->navigation->addWidget(m_nextHunkButton);
    header->commands->setSpacing(4);
    header->commands->addWidget(m_modeToggleButton);
    header->commands->addWidget(m_copyButton);
    root->addWidget(m_headerBar);

    m_scrollView = new scrolling::ScrollView(this);
    m_scrollView->setObjectName(QStringLiteral("fluentDiffViewScrollView"));
    m_scrollView->setFocusPolicy(Qt::NoFocus);
    m_scrollView->setProperty("fluentPreserveParentSurface", true);
    m_viewport = new ViewportWidget(this);
    m_viewport->setObjectName(QStringLiteral("fluentDiffViewViewport"));
    m_scrollView->setContentWidget(m_viewport, WidgetOwnership::Owned);
    m_scrollView->viewport()->installEventFilter(m_viewport);
    root->addWidget(m_scrollView, 1);

    connect(m_prevHunkButton, &basicinput::Button::clicked, this, &DiffView::jumpToPreviousHunk);
    connect(m_nextHunkButton, &basicinput::Button::clicked, this, &DiffView::jumpToNextHunk);
    connect(m_modeToggleButton, &basicinput::Button::clicked, this, [this]() {
        setViewMode(m_viewMode == ViewMode::SideBySide ? ViewMode::Unified : ViewMode::SideBySide);
    });
    connect(m_copyButton, &basicinput::Button::clicked, this, &DiffView::copyUnifiedPatch);

    onThemeUpdated();
    rebuildDiff();
}

DiffView::~DiffView() = default;

void DiffView::setOriginalText(const QString& text)
{
    setTexts(text, m_modifiedText);
}

void DiffView::setModifiedText(const QString& text)
{
    setTexts(m_originalText, text);
}

void DiffView::setTexts(const QString& original, const QString& modified)
{
    const bool leftChanged = m_originalText != original;
    const bool rightChanged = m_modifiedText != modified;
    if (!leftChanged && !rightChanged)
        return;
    const QString nextModified = modified;
    m_originalText = original;
    m_modifiedText = nextModified;
    m_viewport->pendingDiff = true;
    QPointer<DiffView> guard(this);
    if (leftChanged)
        emit originalTextChanged(m_originalText);
    if (guard && rightChanged && m_modifiedText == nextModified)
        emit modifiedTextChanged(nextModified);
    if (guard && m_viewport->pendingDiff)
        rebuildDiff();
}

void DiffView::setOriginalTitle(const QString& title)
{
    if (m_originalTitle == title)
        return;
    m_originalTitle = title;
    updateHeaderPresentation();
    emit originalTitleChanged(m_originalTitle);
}

void DiffView::setModifiedTitle(const QString& title)
{
    if (m_modifiedTitle == title)
        return;
    m_modifiedTitle = title;
    updateHeaderPresentation();
    emit modifiedTitleChanged(m_modifiedTitle);
}

void DiffView::setLanguage(const QString& language)
{
    const QString normalized = normalizeDiffLanguage(language);
    if (m_language == normalized)
        return;
    m_language = normalized;
    refreshSyntaxHighlighting();
    emit languageChanged(m_language);
}

void DiffView::setViewMode(ViewMode mode)
{
    if (m_viewMode == mode)
        return;
    m_viewMode = mode;
    if (m_viewport) {
        m_viewport->unified = (m_viewMode == ViewMode::Unified);
        m_viewport->updateCanvasSize(m_scrollView ? m_scrollView->viewport()->width() : width());
    }
    updateHeaderPresentation();
    emit viewModeChanged(m_viewMode);
}

void DiffView::setLineNumbersVisible(bool visible)
{
    if (m_lineNumbersVisible == visible)
        return;
    m_lineNumbersVisible = visible;
    if (m_viewport) {
        m_viewport->showLineNumbers = visible;
        m_viewport->updateCanvasSize(m_scrollView ? m_scrollView->viewport()->width() : width());
    }
    emit lineNumbersVisibleChanged(m_lineNumbersVisible);
}

void DiffView::setWordDiffEnabled(bool enabled)
{
    if (m_wordDiffEnabled == enabled)
        return;
    m_wordDiffEnabled = enabled;
    rebuildVisibleRows();
    emit wordDiffEnabledChanged(m_wordDiffEnabled);
}

void DiffView::setContextLines(int lines)
{
    const int normalized = lines < 0 ? -1 : lines;
    if (m_contextLines == normalized)
        return;
    m_contextLines = normalized;
    rebuildVisibleRows();
    emit contextLinesChanged(m_contextLines);
}

bool DiffView::jumpToNextHunk()
{
    if (m_hunkCount <= 0)
        return false;
    const int next = (m_currentHunkIndex < 0 || m_currentHunkIndex + 1 >= m_hunkCount) ? 0 : (m_currentHunkIndex + 1);
    return jumpToHunk(next);
}

bool DiffView::jumpToPreviousHunk()
{
    if (m_hunkCount <= 0)
        return false;
    const int prev = (m_currentHunkIndex <= 0) ? (m_hunkCount - 1) : (m_currentHunkIndex - 1);
    return jumpToHunk(prev);
}

bool DiffView::jumpToHunk(int index)
{
    if (m_hunkCount <= 0 || !m_viewport || m_viewport->pendingDiff || index < 0 || index >= m_viewport->hunks.size())
        return false;
    const int targetRow = m_viewMode == ViewMode::Unified
        ? m_viewport->hunks.at(index).unifiedRowIndex
        : m_viewport->hunks.at(index).sideRowIndex;
    const bool changed = m_currentHunkIndex != index;
    m_currentHunkIndex = index;
    m_viewport->currentHunk = index;
    if (changed)
        ++m_viewport->hunkRevision;
    const auto revision = m_viewport->hunkRevision;
    QPointer<DiffView> guard(this);
    scrollToDisplayRow(targetRow);
    if (!guard || m_viewport->hunkRevision != revision)
        return false;
    m_viewport->update();
    updateHeaderPresentation();
    if (changed)
        emit currentHunkChanged(m_currentHunkIndex);
    return true;
}

void DiffView::copyUnifiedPatch()
{
    const QString patch = unifiedPatch();
    if (patch.isEmpty())
        return;
    ::compatibility::detail::copyText(this, patch, [this](bool ok) { emit copyFinished(ok); });
}

namespace {
QString
formatPatch(const DiffView& view, const QStringList& before, const QStringList& after, const QVector<RawDiffLine>& raw)
{
    const QString leftName = view.originalTitle().isEmpty() ? QStringLiteral("a/original") : view.originalTitle();
    const QString rightName = view.modifiedTitle().isEmpty() ? QStringLiteral("b/modified") : view.modifiedTitle();
    const int ctx = view.contextLines() >= 0 ? view.contextLines() : 3;
    QString patch = QStringLiteral("--- %1\n+++ %2\n").arg(leftName, rightName);
    const int count = raw.size();
    int cursor = 0;
    int oldPos = 0;
    int newPos = 0;
    while (cursor < count) {
        int changed = cursor;
        while (changed < count && raw.at(changed).op == RawOp::Equal)
            ++changed;
        if (changed == count)
            break;
        const int start = std::max(cursor, changed - ctx);
        oldPos += start - cursor;
        newPos += start - cursor;

        int end = changed;
        for (;;) {
            while (end < count && raw.at(end).op != RawOp::Equal)
                ++end;
            int next = end;
            while (next < count && raw.at(next).op == RawOp::Equal)
                ++next;
            if (next == count || next - end > 2LL * ctx) {
                end += std::min(ctx, next - end);
                break;
            }
            end = next;
        }

        const int oldBefore = oldPos;
        const int newBefore = newPos;
        QString body;
        for (int i = start; i < end; ++i) {
            const auto& line = raw.at(i);
            const bool added = line.op == RawOp::Add;
            const bool removed = line.op == RawOp::Remove;
            const QString& record = added ? after.at(newPos) : before.at(oldPos);
            body += added ? QLatin1Char('+') : removed ? QLatin1Char('-') : QLatin1Char(' ');
            body += record;
            if (!record.endsWith(QLatin1Char('\n')))
                body += QStringLiteral("\n\\ No newline at end of file\n");
            if (!added)
                ++oldPos;
            if (!removed)
                ++newPos;
        }
        // An empty range refers to the preceding line, including line zero at the beginning.
        patch +=
            QStringLiteral("@@ -%1,%2 +%3,%4 @@\n")
                .arg(oldBefore + (oldPos > oldBefore))
                .arg(oldPos - oldBefore)
                .arg(newBefore + (newPos > newBefore))
                .arg(newPos - newBefore);
        patch += body;
        cursor = end;
    }
    return patch;
}

} // namespace

QString DiffView::unifiedPatch() const
{
    if (!m_viewport || m_viewport->pendingDiff)
        return {};
    const auto before = fileRecords(m_originalText, false);
    const auto after = fileRecords(m_modifiedText, false);
    // The UI also recognizes legacy CR separators. A patch always counts LF-delimited records.
    bool coarse = false;
    if (m_viewport->hasBareCR)
        return formatPatch(*this, before, after, computeRawLineDiff(before, after, coarse));
    return formatPatch(*this, before, after, m_viewport->rawLines);
}

QString DiffView::hunkPatch(int index) const
{
    if (!m_viewport || m_viewport->pendingDiff || index < 0 || index >= m_viewport->hunks.size())
        return {};
    // Replay just the selected edits against the baseline, including original line endings.
    // zh_CN: 只把所选块的修改应用于原文副本，同时保留原始行结束符。
    const auto before = fileRecords(m_originalText, true);
    const auto modified = fileRecords(m_modifiedText, true);
    QStringList after;
    QVector<RawDiffLine> isolated;
    for (const auto& line : std::as_const(m_viewport->rawLines)) {
        if (line.hunkIndex == index) {
            if (line.op == RawOp::Add)
                after.append(modified.at(line.modLine - 1));
            isolated.append(line);
        } else if (line.op != RawOp::Add) {
            after.append(before.at(line.origLine - 1));
            isolated.append(RawDiffLine{});
        }
    }
    if (!m_viewport->hasBareCR)
        return formatPatch(*this, before, after, isolated);
    const auto oldRecords = fileRecords(m_originalText, false);
    const auto newRecords = fileRecords(after.join(QString()), false);
    bool coarse = false;
    return formatPatch(*this, oldRecords, newRecords, computeRawLineDiff(oldRecords, newRecords, coarse));
}

bool DiffView::copyHunk(int index)
{
    const auto patch = hunkPatch(index);
    if (patch.isEmpty())
        return false;
    ::compatibility::detail::copyText(this, patch, [this](bool ok) { emit copyFinished(ok); });
    return true;
}

bool DiffView::requestHunkDecision(int index, bool accept)
{
    if (m_viewport->pendingDiff || index < 0 || index >= m_hunkCount)
        return false;
    emit hunkDecisionRequested(index, accept);
    return true;
}

DiffView::ReviewState DiffView::hunkReviewState(int index) const
{
    if (m_viewport->pendingDiff || index < 0 || index >= m_hunkCount)
        return ReviewState::Unreviewed;
    return m_viewport->hunks.at(index).review;
}

bool DiffView::setHunkReviewState(int index, ReviewState state)
{
    if (m_viewport->pendingDiff || index < 0 || index >= m_hunkCount || state < ReviewState::Unreviewed
        || state > ReviewState::Rejected)
        return false;
    if (hunkReviewState(index) == state)
        return true;
    m_viewport->hunks[index].review = state;
    if (index == m_currentHunkIndex)
        updateHeaderPresentation();
    emit hunkReviewStateChanged(index, state);
    return true;
}

QString DiffView::lineAnnotation(int line, bool original) const
{
    if (m_viewport->pendingDiff)
        return {};
    return (original ? m_viewport->originalNotes : m_viewport->modifiedNotes).value(line);
}

bool DiffView::setLineAnnotation(int line, const QString& text, bool original)
{
    if (m_viewport->pendingDiff || line < 1
        || line > (original ? m_viewport->originalLines : m_viewport->modifiedLines))
        return false;
    auto& notes = original ? m_viewport->originalNotes : m_viewport->modifiedNotes;
    const auto note = text.simplified();
    if (notes.value(line) == note)
        return true;
    if (note.isEmpty())
        notes.remove(line);
    else
        notes.insert(line, note);
    m_viewport->measureAnnotations();
    m_viewport->updateCanvasSize(m_scrollView->viewport()->width());
    updateAccessibleSummary();
    emit lineAnnotationChanged(line, original);
    return true;
}

int DiffView::visibleRowCount() const
{
    return m_viewport ? static_cast<int>(m_viewport->activeRows().size()) : 0;
}

QSize DiffView::sizeHint() const
{
    return QSize(680, 320);
}

QSize DiffView::minimumSizeHint() const
{
    return QSize(260, 160);
}

void DiffView::refreshSyntaxHighlighting()
{
    if (!m_viewport)
        return;
    const bool dark = effectiveThemeUsesDarkAppearance();
    m_viewport->darkSyntax = dark;
    m_viewport->origFormats = extractSyntaxFormats(m_originalText, m_language, dark);
    m_viewport->modFormats = extractSyntaxFormats(m_modifiedText, m_language, dark);
    m_viewport->update();
}

void DiffView::onThemeUpdated()
{
    const auto codeFont = ThemeRegistry::instance().resolvedCodeFont(13);
    if (m_viewport && m_viewport->font() != codeFont) {
        m_viewport->setFont(codeFont);
        m_viewport->measureVisibleRows();
        m_viewport->updateCanvasSize(m_scrollView->viewport()->width());
    }
    if (m_viewport && m_viewport->darkSyntax != effectiveThemeUsesDarkAppearance())
        refreshSyntaxHighlighting();
    else if (m_viewport)
        m_viewport->update();
    updateHeaderPresentation();
    update();
}

void DiffView::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const auto& colors = themeColorsRef();

    QRectF outer = rect();
    outer.adjust(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(outer, CornerRadius::Overlay, CornerRadius::Overlay);
    painter.fillPath(path, colors.bgLayer);
    painter.setPen(colors.strokeCard);
    painter.drawPath(path);

    if (m_headerBar) {
        const int y = m_headerBar->geometry().bottom() + 1;
        painter.setPen(colors.strokeDivider);
        painter.drawLine(1, y, width() - 1, y);
    }
}

void DiffView::keyPressEvent(QKeyEvent* event)
{
    if (event) {
        if (event->key() == Qt::Key_F7 && (event->modifiers() & Qt::ShiftModifier)) {
            jumpToPreviousHunk();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_F7) {
            jumpToNextHunk();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Down && (event->modifiers() & Qt::AltModifier)) {
            jumpToNextHunk();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Up && (event->modifiers() & Qt::AltModifier)) {
            jumpToPreviousHunk();
            event->accept();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

void DiffView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_viewport && m_scrollView)
        m_viewport->updateCanvasSize(m_scrollView->viewport()->width());
}

void DiffView::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (m_viewport && event
        && (event->type() == QEvent::FontChange || event->type() == QEvent::ApplicationFontChange)) {
        m_viewport->measureVisibleRows();
        m_viewport->updateCanvasSize(m_scrollView->viewport()->width());
    }
    if (event && event->type() == QEvent::EnabledChange)
        updateHeaderPresentation();
}

void DiffView::rebuildDiff()
{
    if (!m_viewport)
        return;

    const QStringList origLines = fileRecords(m_originalText, true);
    const QStringList modLines = fileRecords(m_modifiedText, true);
    m_viewport->coarse = false;
    m_viewport->rawLines = computeRawLineDiff(origLines, modLines, m_viewport->coarse);
    m_viewport->maxLineNumber = std::max(origLines.size(), modLines.size());
    m_viewport->originalLines = origLines.size();
    m_viewport->modifiedLines = modLines.size();
    m_viewport->originalNotes.clear();
    m_viewport->modifiedNotes.clear();
    m_viewport->hasBareCR = false;
    for (auto& line : m_viewport->rawLines) {
        if (line.text.endsWith(QLatin1Char('\n'))) {
            line.text.chop(1);
            if (line.text.endsWith(QLatin1Char('\r')))
                line.text.chop(1);
        } else if (line.text.endsWith(QLatin1Char('\r'))) {
            m_viewport->hasBareCR = true;
            line.text.chop(1);
        }
    }

    refreshSyntaxHighlighting();

    m_addedCount = 0;
    m_removedCount = 0;
    m_viewport->hunks.clear();

    QVector<RawDiffLine>& raw = m_viewport->rawLines;
    int i = 0;
    while (i < raw.size()) {
        if (raw[i].op == RawOp::Equal) {
            ++i;
            continue;
        }
        const int hunkIdx = m_viewport->hunks.size();
        const int start = i;
        while (i < raw.size() && raw[i].op != RawOp::Equal) {
            raw[i].hunkIndex = hunkIdx;
            if (raw[i].op == RawOp::Add)
                ++m_addedCount;
            else
                ++m_removedCount;
            ++i;
        }
        m_viewport->hunks.append({start, i});
    }

    const int previousHunk = m_currentHunkIndex;
    m_hunkCount = m_viewport->hunks.size();
    m_currentHunkIndex = m_hunkCount > 0 ? 0 : -1;
    m_viewport->currentHunk = m_currentHunkIndex;
    m_viewport->pendingDiff = false;
    const auto revision = ++m_viewport->hunkRevision;
    QPointer<DiffView> guard(this);

    rebuildVisibleRows();
    updateAccessibleSummary();

    emit diffComputed(m_addedCount, m_removedCount, m_hunkCount);
    // A direct slot can replace the diff, navigate (already notified), or destroy the view.
    if (guard && m_viewport->hunkRevision == revision && previousHunk != m_currentHunkIndex)
        emit currentHunkChanged(m_currentHunkIndex);
}

void DiffView::rebuildVisibleRows()
{
    if (!m_viewport)
        return;

    const QVector<RawDiffLine>& raw = m_viewport->rawLines;
    const int n = raw.size();
    QVector<bool> includeRaw(n, m_contextLines < 0);
    if (m_contextLines >= 0) {
        int filled = 0;
        for (const auto& hunk : m_viewport->hunks) {
            const int first = std::max(filled, hunk.rawStart - m_contextLines);
            filled = hunk.rawEnd + std::min(n - hunk.rawEnd, m_contextLines);
            std::fill(includeRaw.begin() + first, includeRaw.begin() + filled, true);
        }
    }

    m_viewport->sideRows.clear();
    m_viewport->unifiedRows.clear();
    for (RawHunk& h : m_viewport->hunks) {
        h.sideRowIndex = 0;
        h.unifiedRowIndex = 0;
    }

    int i = 0;
    while (i < n) {
        if (!includeRaw[i]) {
            int j = i;
            while (j < n && !includeRaw[j])
                ++j;
            DisplayRow foldRow;
            foldRow.isFoldMarker = true;
            foldRow.foldedCount = j - i;
            m_viewport->sideRows.append(foldRow);
            m_viewport->unifiedRows.append(foldRow);
            i = j;
            continue;
        }

        if (raw[i].op == RawOp::Equal) {
            DisplayRow sRow;
            sRow.left = {raw[i].origLine, raw[i].text, LineKind::Context, {}};
            sRow.right = {raw[i].modLine, raw[i].text, LineKind::Context, {}};
            m_viewport->sideRows.append(sRow);

            DisplayRow uRow;
            uRow.left = {raw[i].modLine, raw[i].text, LineKind::Context, {}, raw[i].origLine};
            m_viewport->unifiedRows.append(uRow);
            ++i;
            continue;
        }

        const int hunkIndex = raw[i].hunkIndex;
        if (hunkIndex >= 0 && hunkIndex < m_viewport->hunks.size()) {
            m_viewport->hunks[hunkIndex].sideRowIndex = m_viewport->sideRows.size();
            m_viewport->hunks[hunkIndex].unifiedRowIndex = m_viewport->unifiedRows.size();
        }

        QVector<RawDiffLine> removals;
        QVector<RawDiffLine> additions;
        while (i < n && raw[i].op != RawOp::Equal && raw[i].hunkIndex == hunkIndex) {
            if (raw[i].op == RawOp::Remove)
                removals.append(raw[i]);
            else
                additions.append(raw[i]);
            ++i;
        }

        const int paired = std::min(removals.size(), additions.size());
        QVector<QVector<WordSpan>> leftWordSpans(removals.size());
        QVector<QVector<WordSpan>> rightWordSpans(additions.size());
        if (m_wordDiffEnabled) {
            for (int k = 0; k < paired; ++k) {
                computeWordDiffSpans(removals[k].text, additions[k].text, leftWordSpans[k], rightWordSpans[k]);
            }
        }

        // Unified: removals then additions
        for (int k = 0; k < removals.size(); ++k) {
            DisplayRow uRow;
            uRow.hunkIndex = hunkIndex;
            uRow.left = {removals[k].origLine, removals[k].text, LineKind::Removed, leftWordSpans[k]};
            m_viewport->unifiedRows.append(uRow);
        }
        for (int k = 0; k < additions.size(); ++k) {
            DisplayRow uRow;
            uRow.hunkIndex = hunkIndex;
            uRow.left = {additions[k].modLine, additions[k].text, LineKind::Added, rightWordSpans[k]};
            m_viewport->unifiedRows.append(uRow);
        }

        // Side-by-Side: aligned pairs + padding empty cells
        const int sideCount = std::max(removals.size(), additions.size());
        for (int k = 0; k < sideCount; ++k) {
            DisplayRow sRow;
            sRow.hunkIndex = hunkIndex;
            const bool hasLeft = k < removals.size();
            const bool hasRight = k < additions.size();
            if (hasLeft) {
                sRow.left = {removals[k].origLine, removals[k].text, hasRight ? LineKind::Modified : LineKind::Removed,
                    leftWordSpans[k]};
            } else {
                sRow.left = {-1, QString(), LineKind::Empty, {}};
            }
            if (hasRight) {
                sRow.right = {additions[k].modLine, additions[k].text, hasLeft ? LineKind::Modified : LineKind::Added,
                    rightWordSpans[k]};
            } else {
                sRow.right = {-1, QString(), LineKind::Empty, {}};
            }
            m_viewport->sideRows.append(sRow);
        }
    }

    m_viewport->unified = (m_viewMode == ViewMode::Unified);
    m_viewport->showLineNumbers = m_lineNumbersVisible;
    m_viewport->measureVisibleRows();
    m_viewport->updateCanvasSize(m_scrollView ? m_scrollView->viewport()->width() : width());
    updateHeaderPresentation();
}

void DiffView::updateHeaderPresentation()
{
    if (m_titleLabel) {
        if (m_viewMode == ViewMode::Unified) {
            m_titleLabel->setText(QStringLiteral("%1 → %2").arg(m_originalTitle, m_modifiedTitle));
        } else {
            m_titleLabel->setText(QStringLiteral("%1 | %2").arg(m_originalTitle, m_modifiedTitle));
        }
    }
    if (m_statsLabel) {
        const QString hunkPart = m_hunkCount > 0 && m_currentHunkIndex >= 0
            ? QStringLiteral(" · %1/%2").arg(m_currentHunkIndex + 1).arg(m_hunkCount)
            : QString();
        QString counts = QStringLiteral("+%1 -%2%3").arg(m_addedCount).arg(m_removedCount).arg(hunkPart);
        switch (hunkReviewState(m_currentHunkIndex)) {
        case ReviewState::Accepted:
            counts += tr(" · Accepted");
            break;
        case ReviewState::Rejected:
            counts += tr(" · Rejected");
            break;
        case ReviewState::Reviewed:
            counts += tr(" · Reviewed");
            break;
        case ReviewState::Unreviewed:
            break;
        }
        m_statsLabel->setText(m_viewport && m_viewport->coarse ? tr("Approximate · %1").arg(counts) : counts);
    }
    if (m_prevHunkButton)
        m_prevHunkButton->setEnabled(isEnabled() && m_hunkCount > 0);
    if (m_nextHunkButton)
        m_nextHunkButton->setEnabled(isEnabled() && m_hunkCount > 0);
    if (m_modeToggleButton)
        m_modeToggleButton->setText(
            m_viewMode == ViewMode::SideBySide ? QStringLiteral("Unified") : QStringLiteral("Split"));
    if (m_copyButton)
        m_copyButton->setEnabled(isEnabled() && (!m_originalText.isEmpty() || !m_modifiedText.isEmpty()));
}

void DiffView::updateAccessibleSummary()
{
    QString summary =
        QStringLiteral("%1 added, %2 removed lines across %3 change hunks")
            .arg(m_addedCount)
            .arg(m_removedCount)
            .arg(m_hunkCount);
    const auto appendNotes = [&](const QHash<int, QString>& notes, const QString& side) {
        auto lines = notes.keys();
        std::sort(lines.begin(), lines.end());
        for (const auto line : lines)
            summary += tr(". %1 line %2: %3").arg(side).arg(line).arg(notes.value(line));
    };
    if (m_viewport) {
        appendNotes(m_viewport->originalNotes, tr("Original"));
        appendNotes(m_viewport->modifiedNotes, tr("Modified"));
    }
    setAccessibleDescription(
        m_viewport && m_viewport->coarse ? tr("Approximate comparison. %1").arg(summary) : summary);
    fluentNotifyAccessibleDescriptionChanged(this);
}

void DiffView::scrollToDisplayRow(int row)
{
    if (!m_scrollView || !m_viewport)
        return;
    const int targetY = std::max(0, 4 + row * m_viewport->rowHeight() - m_viewport->rowHeight());
    if (QScrollBar* vbar = m_scrollView->verticalScrollBar())
        vbar->setValue(targetY);
}

} // namespace fluent::textfields
