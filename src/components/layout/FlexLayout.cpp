#include "components/layout/FlexLayout.h"

#include <QApplication>
#include <QMargins>
#include <QStyle>
#include <QVector>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace fluent::layout {

namespace {

constexpr int kUnbounded = QWIDGETSIZE_MAX;

struct LineItem {
    QLayoutItem* item = nullptr;
    FlexItemOptions options;
    int minMain = 0;
    int maxMain = kUnbounded;
    int minCross = 0;
    int maxCross = kUnbounded;
    int baseMain = 0;
    int resolvedMain = 0;
    int baseCross = 0;
    FlexLayout::AlignItems align = FlexLayout::AlignItems::Stretch;
    int insertionIndex = 0;

    int crossSize(int lineSize) const
    {
        const int preferred = align == FlexLayout::AlignItems::Stretch ? lineSize : std::min(lineSize, baseCross);
        return std::clamp(preferred, minCross, maxCross);
    }
};

struct FlexLine {
    QVector<LineItem> items;
    int lineCross = 0;
    int resolvedCross = 0;
};

bool participatesInLayout(QLayoutItem* item)
{
    // QSpacerItem::isEmpty() is true even for a fixed, nonzero spacer.
    return item && (!item->isEmpty() || item->spacerItem());
}

void distributeLineMain(QVector<LineItem>& items, int availMain, int mainGap)
{
    if (items.isEmpty() || availMain < 0)
        return;

    qint64 free = availMain - static_cast<qint64>(mainGap) * (items.size() - 1);
    for (auto& item : items) {
        item.resolvedMain = std::clamp(item.baseMain, item.minMain, item.maxMain);
        free -= item.resolvedMain;
    }
    const bool growing = free > 0;
    const int sign = growing ? 1 : -1;
    qint64 remaining = std::abs(free);
    const auto capacity = [growing](const LineItem& item) {
        return growing ? item.maxMain - item.resolvedMain : item.resolvedMain - item.minMain;
    };
    const auto weight = [growing, &capacity](const LineItem& item) {
        const qreal factor = growing ? item.options.flexGrow : item.options.flexShrink * std::max(1, item.baseMain);
        return capacity(item) > 0 && std::isfinite(factor) && factor > 0 ? factor : 0.0;
    };

    while (remaining > 0) {
        qreal total = 0;
        for (const auto& item : items)
            total += weight(item);
        if (total == 0)
            break;

        // Freeze constrained items before assigning any of the other shares.
        qint64 frozen = 0;
        for (auto& item : items) {
            const int room = capacity(item);
            if (room > 0 && remaining * (weight(item) / total) >= room) {
                item.resolvedMain += sign * room;
                frozen += room;
            }
        }
        if (frozen) {
            remaining -= frozen;
            continue;
        }

        qreal cumulativeWeight = 0;
        qint64 allocated = 0;
        for (auto& item : items) {
            cumulativeWeight += weight(item);
            const qint64 throughItem = qRound64(remaining * (cumulativeWeight / total));
            item.resolvedMain += sign * static_cast<int>(throughItem - allocated);
            allocated = throughItem;
        }
        break;
    }
}

void computeMainOffsets(int availMain,
    int contentMain,
    int itemCount,
    int baseGap,
    FlexLayout::JustifyContent justify,
    int& startOffset,
    int& stepGap)
{
    startOffset = 0;
    stepGap = baseGap;
    if (itemCount <= 0 || availMain < 0)
        return;

    const int freeSpace = availMain - contentMain;
    switch (justify) {
    case FlexLayout::JustifyContent::FlexStart:
        break;
    case FlexLayout::JustifyContent::FlexEnd:
        startOffset = std::max(0, freeSpace);
        break;
    case FlexLayout::JustifyContent::Center:
        startOffset = std::max(0, freeSpace) / 2;
        break;
    case FlexLayout::JustifyContent::SpaceBetween:
        if (itemCount > 1 && freeSpace > 0)
            stepGap = baseGap + freeSpace / (itemCount - 1);
        else if (freeSpace > 0)
            startOffset = 0;
        break;
    case FlexLayout::JustifyContent::SpaceAround:
        if (freeSpace > 0) {
            const int extra = freeSpace / itemCount;
            startOffset = extra / 2;
            stepGap = baseGap + extra;
        }
        break;
    case FlexLayout::JustifyContent::SpaceEvenly:
        if (freeSpace > 0) {
            const int slot = freeSpace / (itemCount + 1);
            startOffset = slot;
            stepGap = baseGap + slot;
        }
        break;
    }
}

void computeContentLineOffsets(int availCross,
    QVector<FlexLine>& lines,
    int crossGap,
    FlexLayout::AlignContent alignContent,
    QVector<int>& lineStarts,
    int& totalCross)
{
    lineStarts.resize(lines.size());
    if (lines.isEmpty()) {
        totalCross = 0;
        return;
    }

    int sumCross = crossGap * (lines.size() - 1);
    for (FlexLine& line : lines) {
        line.resolvedCross = line.lineCross;
        sumCross += line.resolvedCross;
    }

    if (availCross < 0) {
        int cursor = 0;
        for (int i = 0; i < lines.size(); ++i) {
            lineStarts[i] = cursor;
            cursor += lines[i].resolvedCross + crossGap;
        }
        totalCross = sumCross;
        return;
    }

    if (lines.size() == 1 && availCross > sumCross) {
        // Single-line flex containers expand their single line to container cross extent unless overflowed.
        lines[0].resolvedCross = availCross;
        lineStarts[0] = 0;
        totalCross = availCross;
        return;
    }

    const int freeCross = availCross - sumCross;
    int start = 0;
    int gap = crossGap;

    if (freeCross > 0) {
        switch (alignContent) {
        case FlexLayout::AlignContent::Stretch: {
            const int extraEach = freeCross / lines.size();
            const int rem = freeCross % lines.size();
            for (int i = 0; i < lines.size(); ++i)
                lines[i].resolvedCross += extraEach + (i < rem ? 1 : 0);
            break;
        }
        case FlexLayout::AlignContent::FlexStart:
            break;
        case FlexLayout::AlignContent::FlexEnd:
            start = freeCross;
            break;
        case FlexLayout::AlignContent::Center:
            start = freeCross / 2;
            break;
        case FlexLayout::AlignContent::SpaceBetween:
            if (lines.size() > 1)
                gap = crossGap + freeCross / (lines.size() - 1);
            break;
        case FlexLayout::AlignContent::SpaceAround:
            if (lines.size() > 0) {
                const int slot = freeCross / lines.size();
                start = slot / 2;
                gap = crossGap + slot;
            }
            break;
        }
    }

    int cursor = start;
    for (int i = 0; i < lines.size(); ++i) {
        lineStarts[i] = cursor;
        cursor += lines[i].resolvedCross + gap;
    }
    totalCross = sumCross;
}

} // namespace

FlexLayout::FlexLayout(QWidget* parent) : QLayout(parent) {}

FlexLayout::~FlexLayout()
{
    while (QLayoutItem* item = takeAt(0))
        delete item;
}

void FlexLayout::setDirection(Direction direction)
{
    if (m_direction == direction)
        return;
    m_direction = direction;
    invalidate();
    emit directionChanged(m_direction);
}

void FlexLayout::setWrap(Wrap wrap)
{
    if (m_wrap == wrap)
        return;
    m_wrap = wrap;
    invalidate();
    emit wrapChanged(m_wrap);
}

void FlexLayout::setJustifyContent(JustifyContent justify)
{
    if (m_justifyContent == justify)
        return;
    m_justifyContent = justify;
    invalidate();
    emit justifyContentChanged(m_justifyContent);
}

void FlexLayout::setAlignItems(AlignItems align)
{
    if (m_alignItems == align)
        return;
    m_alignItems = align;
    invalidate();
    emit alignItemsChanged(m_alignItems);
}

void FlexLayout::setAlignContent(AlignContent align)
{
    if (m_alignContent == align)
        return;
    m_alignContent = align;
    invalidate();
    emit alignContentChanged(m_alignContent);
}

void FlexLayout::setRowGap(int gap)
{
    const int clamped = std::max(0, gap);
    if (m_rowGap == clamped)
        return;
    m_rowGap = clamped;
    invalidate();
    emit rowGapChanged(m_rowGap);
}

void FlexLayout::setColumnGap(int gap)
{
    const int clamped = std::max(0, gap);
    if (m_columnGap == clamped)
        return;
    m_columnGap = clamped;
    invalidate();
    emit columnGapChanged(m_columnGap);
}

void FlexLayout::setGap(int gap)
{
    setRowGap(gap);
    setColumnGap(gap);
}

void FlexLayout::addWidget(QWidget* widget, const FlexItemOptions& options)
{
    if (!widget)
        return;
    const int before = m_entries.size();
    QLayout::addWidget(widget);
    if (m_entries.size() > before) {
        m_entries.last().options = options;
        invalidate();
    } else {
        setItemOptions(widget, options);
    }
}

void FlexLayout::setItemOptions(QWidget* widget, const FlexItemOptions& options)
{
    const int index = findIndex(widget);
    if (index < 0)
        return;
    setItemOptionsAt(index, options);
}

FlexItemOptions FlexLayout::itemOptions(const QWidget* widget) const
{
    const int index = findIndex(widget);
    return index >= 0 ? m_entries.at(index).options : FlexItemOptions{};
}

void FlexLayout::setItemOptionsAt(int index, const FlexItemOptions& options)
{
    if (index < 0 || index >= m_entries.size())
        return;
    if (m_entries[index].options == options)
        return;
    m_entries[index].options = options;
    invalidate();
}

FlexItemOptions FlexLayout::itemOptionsAt(int index) const
{
    if (index < 0 || index >= m_entries.size())
        return FlexItemOptions{};
    return m_entries.at(index).options;
}

int FlexLayout::findIndex(const QWidget* widget) const
{
    if (!widget)
        return -1;
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).item && m_entries.at(i).item->widget() == widget)
            return i;
    }
    return -1;
}

bool FlexLayout::hasHeightForWidth() const
{
    const bool horizontal = isHorizontal();
    if (m_wrap != Wrap::NoWrap)
        return horizontal;
    return std::any_of(m_entries.cbegin(), m_entries.cend(), [horizontal](const Entry& entry) {
        return (horizontal || entry.options.flexBasis < 0) && participatesInLayout(entry.item)
            && entry.item->hasHeightForWidth();
    });
}

int FlexLayout::heightForWidth(int width) const
{
    if (width < 0 || (!isHorizontal() && m_wrap != Wrap::NoWrap))
        return -1;
    return computeLayout(QRect(0, 0, width, 0), false);
}

void FlexLayout::addItem(QLayoutItem* item)
{
    if (!item)
        return;
    m_entries.append({item, FlexItemOptions{}});
    invalidate();
}

int FlexLayout::count() const
{
    return m_entries.size();
}

QLayoutItem* FlexLayout::itemAt(int index) const
{
    if (index < 0 || index >= m_entries.size())
        return nullptr;
    return m_entries.at(index).item;
}

QLayoutItem* FlexLayout::takeAt(int index)
{
    if (index < 0 || index >= m_entries.size())
        return nullptr;
    QLayoutItem* item = m_entries.at(index).item;
    m_entries.removeAt(index);
    invalidate();
    return item;
}

Qt::Orientations FlexLayout::expandingDirections() const
{
    if (isHorizontal() && m_wrap != Wrap::NoWrap)
        return Qt::Horizontal;
    return Qt::Horizontal | Qt::Vertical;
}

QSize FlexLayout::sizeHint() const
{
    const QMargins m = contentsMargins();
    const bool horizontal = isHorizontal();
    const int mainGap = horizontal ? m_columnGap : m_rowGap;
    int mainTotal = 0;
    int crossMax = 0;
    int visibleCount = 0;

    for (const Entry& entry : m_entries) {
        if (!participatesInLayout(entry.item))
            continue;
        const QSize hint = entry.item->sizeHint();
        const int itemMain =
            entry.options.flexBasis >= 0 ? entry.options.flexBasis : (horizontal ? hint.width() : hint.height());
        const int itemCross = horizontal ? hint.height() : hint.width();
        mainTotal += itemMain;
        crossMax = std::max(crossMax, itemCross);
        ++visibleCount;
    }
    if (visibleCount > 1)
        mainTotal += mainGap * (visibleCount - 1);

    const QSize inner = horizontal ? QSize(mainTotal, crossMax) : QSize(crossMax, mainTotal);
    return inner + QSize(m.left() + m.right(), m.top() + m.bottom());
}

QSize FlexLayout::minimumSize() const
{
    const QMargins m = contentsMargins();
    const bool horizontal = isHorizontal();
    const int mainGap = horizontal ? m_columnGap : m_rowGap;
    int mainTotal = 0;
    int maxSingleMain = 0;
    int crossMax = 0;
    int visibleCount = 0;

    for (const Entry& entry : m_entries) {
        if (!participatesInLayout(entry.item))
            continue;
        const QSize minSz = entry.item->minimumSize();
        const int itemMain = horizontal ? minSz.width() : minSz.height();
        const int itemCross = horizontal ? minSz.height() : minSz.width();
        mainTotal += itemMain;
        maxSingleMain = std::max(maxSingleMain, itemMain);
        crossMax = std::max(crossMax, itemCross);
        ++visibleCount;
    }
    if (visibleCount > 1 && m_wrap == Wrap::NoWrap)
        mainTotal += mainGap * (visibleCount - 1);

    const int finalMain = m_wrap == Wrap::NoWrap ? mainTotal : maxSingleMain;
    const QSize inner = horizontal ? QSize(finalMain, crossMax) : QSize(crossMax, finalMain);
    return inner + QSize(m.left() + m.right(), m.top() + m.bottom());
}

void FlexLayout::setGeometry(const QRect& rect)
{
    QLayout::setGeometry(rect);
    computeLayout(rect, true);
}

int FlexLayout::computeLayout(const QRect& rect, bool applyGeometry) const
{
    const QMargins margins = contentsMargins();
    const QRect inner = rect.adjusted(margins.left(), margins.top(), -margins.right(), -margins.bottom());
    const bool horizontal = isHorizontal();
    const bool singleColumn = !horizontal && m_wrap == Wrap::NoWrap;
    const bool mainReversed = isMainReversed();
    const int availMain = horizontal ? inner.width() : inner.height();
    const int availCross = applyGeometry ? (horizontal ? inner.height() : inner.width()) : -1;
    const int mainGap = horizontal ? m_columnGap : m_rowGap;
    const int crossGap = horizontal ? m_rowGap : m_columnGap;

    QVector<LineItem> ordered;
    ordered.reserve(m_entries.size());
    for (int i = 0; i < m_entries.size(); ++i) {
        const Entry& entry = m_entries.at(i);
        if (!participatesInLayout(entry.item))
            continue;
        const QSize hint = entry.item->sizeHint();
        const QSize minSz = entry.item->minimumSize();
        const QSize maxSz = entry.item->maximumSize();
        LineItem li;
        li.item = entry.item;
        li.options = entry.options;
        li.insertionIndex = i;
        li.minMain = std::max(0, horizontal ? minSz.width() : minSz.height());
        li.maxMain = std::max(li.minMain, horizontal ? maxSz.width() : maxSz.height());
        li.minCross = std::max(0, horizontal ? minSz.height() : minSz.width());
        li.maxCross = std::max(li.minCross, horizontal ? maxSz.height() : maxSz.width());
        li.align = (li.options.alignSelf >= static_cast<int>(AlignItems::Stretch)
                       && li.options.alignSelf <= static_cast<int>(AlignItems::Center))
            ? static_cast<AlignItems>(li.options.alignSelf)
            : m_alignItems;
        li.baseCross = std::clamp(horizontal ? hint.height() : hint.width(), li.minCross, li.maxCross);
        int naturalMain = horizontal ? hint.width() : hint.height();
        if (singleColumn && li.options.flexBasis < 0 && li.item->hasHeightForWidth()) {
            const int height = li.item->heightForWidth(li.crossSize(inner.width()));
            if (height >= 0)
                naturalMain = height;
        }
        li.baseMain = std::clamp(li.options.flexBasis >= 0 ? li.options.flexBasis : naturalMain, li.minMain,
            li.maxMain);
        li.resolvedMain = li.baseMain;
        ordered.append(li);
    }

    if (singleColumn && !applyGeometry) {
        int height = margins.top() + margins.bottom();
        if (!ordered.isEmpty())
            height += mainGap * (ordered.size() - 1);
        for (const auto& item : ordered)
            height += item.baseMain;
        return height;
    }

    std::stable_sort(ordered.begin(), ordered.end(), [](const LineItem& a, const LineItem& b) {
        if (a.options.order != b.options.order)
            return a.options.order < b.options.order;
        return a.insertionIndex < b.insertionIndex;
    });

    QVector<FlexLine> lines;
    if (!ordered.isEmpty()) {
        const bool shouldWrap = m_wrap != Wrap::NoWrap && availMain > 0;
        FlexLine current;
        int currentMain = 0;
        for (const LineItem& li : ordered) {
            const int gapBefore = current.items.isEmpty() ? 0 : mainGap;
            if (shouldWrap && !current.items.isEmpty() && currentMain + gapBefore + li.baseMain > availMain) {
                lines.append(std::move(current));
                current = FlexLine{};
                currentMain = 0;
            }
            currentMain += (current.items.isEmpty() ? 0 : mainGap) + li.baseMain;
            current.items.append(li);
        }
        if (!current.items.isEmpty())
            lines.append(std::move(current));
    }

    if (m_wrap == Wrap::WrapReverse && lines.size() > 1)
        std::reverse(lines.begin(), lines.end());

    for (FlexLine& line : lines) {
        distributeLineMain(line.items, availMain, mainGap);
        int lineMaxCross = 0;
        for (LineItem& li : line.items) {
            if (horizontal && li.item->hasHeightForWidth())
                li.baseCross = std::clamp(li.item->heightForWidth(li.resolvedMain), li.minCross, li.maxCross);
            lineMaxCross = std::max(lineMaxCross, li.baseCross);
        }
        line.lineCross = singleColumn ? std::max(0, inner.width()) : lineMaxCross;
    }

    QVector<int> lineStarts;
    int totalCross = 0;
    computeContentLineOffsets(availCross, lines, crossGap, m_alignContent, lineStarts, totalCross);

    if (!applyGeometry)
        return totalCross + margins.top() + margins.bottom();

    const auto layoutDirection = parentWidget() ? parentWidget()->layoutDirection() : QApplication::layoutDirection();
    for (int lineIdx = 0; lineIdx < lines.size(); ++lineIdx) {
        FlexLine& line = lines[lineIdx];
        const int lineCrossStart = lineStarts[lineIdx];
        const int lineCross = line.resolvedCross;

        int usedMain = line.items.size() > 1 ? mainGap * (line.items.size() - 1) : 0;
        for (const LineItem& li : line.items)
            usedMain += li.resolvedMain;

        int startMain = 0;
        int stepGap = mainGap;
        computeMainOffsets(availMain, usedMain, line.items.size(), mainGap, m_justifyContent, startMain, stepGap);

        int cursorMain = startMain;
        for (const LineItem& li : line.items) {
            const int itemCross = li.crossSize(lineCross);
            int crossPos = lineCrossStart;
            switch (li.align) {
            case AlignItems::Stretch:
            case AlignItems::FlexStart:
                break;
            case AlignItems::FlexEnd:
                crossPos = lineCrossStart + (lineCross - itemCross);
                break;
            case AlignItems::Center:
                crossPos = lineCrossStart + (lineCross - itemCross) / 2;
                break;
            }

            const int mainCoord = mainReversed ? (availMain - cursorMain - li.resolvedMain) : cursorMain;
            const QRect targetRect = horizontal
                ? QRect(inner.x() + mainCoord, inner.y() + crossPos, li.resolvedMain, itemCross)
                : QRect(inner.x() + crossPos, inner.y() + mainCoord, itemCross, li.resolvedMain);
            li.item->setGeometry(QStyle::visualRect(layoutDirection, inner, targetRect));
            cursorMain += li.resolvedMain + stepGap;
        }
    }
    return totalCross;
}

} // namespace fluent::layout
