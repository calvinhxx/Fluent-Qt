#include "compatibility/InputEventCompat.h"
#include "DataGrid.h"

#include "private/DataGridAccessibility_p.h"

#include <QAbstractItemModel>
#include <QAccessible>
#include <QApplication>
#include <QBrush>
#include <QClipboard>
#include <QCursor>
#include <QRegularExpressionValidator>
#include <QFocusEvent>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPointer>
#include <QResizeEvent>
#include <QScrollBar>
#include <QShowEvent>
#include <QStyleOptionHeader>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVariantAnimation>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopedValueRollback>
#include <QSignalBlocker>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <limits>

#include "components/collections/CollectionViewBackdrop_p.h"
#include "components/collections/private/CollectionItemState_p.h"
#include "components/scrolling/OverlayScrollChrome.h"
#include "components/scrolling/ScrollBar.h"
#include "design/CornerRadius.h"
#include "design/Spacing.h"
#include "design/IconCatalog.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/private/DpiPaintMetrics_p.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "components/foundation/private/SelectionCheckIndicator_p.h"
#include "components/textfields/LineEdit.h"
#include "components/textfields/NumberBox.h"
#include "compatibility/private/VariantCompat_p.h"
#include "compatibility/private/AccessibleTableCompat_p.h"
#include "compatibility/private/ItemViewSelectionCompat_p.h"
#include "compatibility/private/ForwardingItemDelegate_p.h"

namespace fluent::collections {

namespace {

constexpr int kScrollBarInset = ::Spacing::XSmall / 2;
constexpr int kHeaderHeight = ::Spacing::ControlHeight::Standard + ::Spacing::XSmall;
constexpr int kRowHeight = ::Spacing::ControlHeight::Standard + ::Spacing::XSmall;
constexpr int kCellHorizontalInset = ::Spacing::Medium;

QColor blendOpaque(const QColor& a, const QColor& b, qreal weightB)
{
    const qreal w = std::clamp(weightB, 0.0, 1.0);
    return QColor(qRound((a.redF() + (b.redF() - a.redF()) * w) * 255.0),
        qRound((a.greenF() + (b.greenF() - a.greenF()) * w) * 255.0),
        qRound((a.blueF() + (b.blueF() - a.blueF()) * w) * 255.0));
}

QColor alternateRowBackground(const FluentElement::Colors& colors)
{
    if (colors.bgLayer == colors.bgLayerAlt)
        return colors.bgLayer;
    // Light mode stripes softly toward bgCanvas; dark mode steps subtly above bgLayer without reaching selection tint.
    if (colors.bgLayer.lightness() > colors.bgLayerAlt.lightness())
        return blendOpaque(colors.bgLayerAlt, colors.bgCanvas, 0.4);
    return blendOpaque(colors.bgLayer, colors.bgLayerAlt, 0.35);
}

QRect clearOfVerticalScrollBar(const DataGrid* grid, const QWidget* viewport, QRect rect)
{
    const auto* bar = grid->verticalFluentScrollBar();
    if (!viewport || !bar || grid->verticalScrollBar()->maximum() <= grid->verticalScrollBar()->minimum())
        return rect;
    const QRect barRect = bar->geometry().translated(-viewport->mapTo(grid, QPoint()));
    if (!barRect.intersects(rect))
        return rect;
    // Reserve space by scroll range, so text does not move as the thumb fades.
    // zh_CN: 按滚动范围预留空间，避免滑块淡入淡出时文字跳动。
    if (grid->layoutDirection() == Qt::RightToLeft)
        rect.setLeft(qMin(rect.right(), qMax(rect.left(), barRect.right() + ::Spacing::Gap::Normal + 1)));
    else
        rect.setRight(qMax(rect.left(), qMin(rect.right(), barRect.left() - ::Spacing::Gap::Normal - 1)));
    return rect;
}

void paintViewportBackground(DataGrid* grid, QWidget* viewport)
{
    QPainter painter(viewport);
    if (grid->isBackgroundVisible()) {
        painter.fillRect(viewport->rect(), grid->themeColorsRef().bgLayer);
    } else if (detail::shouldClearCompositedViewport(grid)) {
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(viewport->rect(), Qt::transparent);
    }
}

// The view owns dividers, including cells painted by a caller's delegate.
void paintViewportGridLines(const DataGrid& grid, QTableView& view, const QRect& damage)
{
    using Lines = DataGrid::GridLinesVisibility;
    const auto mode = grid.gridLinesVisibility();
    if (mode == Lines::None || view.showGrid() || !view.model())
        return;

    const QRect dirty = damage.intersected(view.viewport()->rect());
    const bool rtl = view.layoutDirection() == Qt::RightToLeft;
    const int step = rtl ? -1 : 1;
    QPainter painter(view.viewport());
    painter.setPen(QPen(grid.themeColorsRef().strokeDivider, 1));
    const auto* columns = grid.horizontalHeader();
    for (int y = dirty.top(); y <= dirty.bottom();) {
        const int row = view.rowAt(y);
        if (row < 0)
            break;
        const int bottom = view.rowViewportPosition(row) + view.rowHeight(row) - 1;
        for (int x = rtl ? dirty.right() : dirty.left(); x >= dirty.left() && x <= dirty.right();) {
            const QModelIndex index = view.indexAt(QPoint(x, y));
            if (!index.isValid())
                break;
            const QRect cell = view.visualRect(index); // Includes spans whose anchor is outside the damage.
            if (!cell.contains(x, y))
                break;
            const int edge = rtl ? cell.left() : cell.right();
            if (mode != Lines::Vertical && bottom == cell.bottom() && view.rowAt(bottom + 1) >= 0)
                painter.drawLine(cell.left(), bottom, cell.right(), bottom);
            if (mode != Lines::Horizontal) {
                const int column = view.columnAt(edge);
                // The main header also knows about the scrolling neighbour of the last pinned column.
                if (column >= 0 && columns->sectionPosition(column) + columns->sectionSize(column) < columns->length())
                    painter.drawLine(edge, y, edge, qMin(bottom, dirty.bottom()));
            }
            x = edge + step;
        }
        y = bottom + 1;
    }
}

QList<int> visibleRows(const QTableView& view)
{
    QList<int> rows;
    for (int y = 0; y < view.viewport()->height();) {
        const int row = view.rowAt(y);
        if (row < 0)
            break;
        rows.append(row);
        y = qMax(y + 1, view.rowViewportPosition(row) + view.rowHeight(row));
    }
    return rows;
}

QChar clipboardDelimiter(const QString& text)
{
    bool quoted = false;
    bool fieldStart = true;
    for (const QChar ch : text) {
        if (ch == QLatin1Char('"') && (quoted || fieldStart)) {
            // A doubled quote leaves the scanner inside the quoted field.
            quoted = !quoted;
            fieldStart = !quoted;
        } else if (!quoted) {
            if (ch == QLatin1Char('\t'))
                return ch;
            fieldStart = ch == QLatin1Char(',') || ch == QLatin1Char('\n');
        }
    }
    return QLatin1Char(',');
}

QVector<QStringList> parseTabularClipboardText(const QString& rawText)
{
    if (rawText.isEmpty())
        return {};
    QString normalized = rawText;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    if (normalized.endsWith(QLatin1Char('\n')))
        normalized.chop(1);
    if (normalized.isEmpty())
        return {};

    const QChar delimiter = clipboardDelimiter(normalized);
    QVector<QStringList> rows;
    QStringList currentRow;
    QString cell;
    bool inQuotes = false;
    for (int i = 0; i < normalized.size(); ++i) {
        const QChar ch = normalized.at(i);
        if (inQuotes) {
            if (ch == QLatin1Char('"')) {
                if (i + 1 < normalized.size() && normalized.at(i + 1) == QLatin1Char('"')) {
                    cell.append(QLatin1Char('"'));
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                cell.append(ch);
            }
            continue;
        }
        if (ch == QLatin1Char('"') && cell.isEmpty()) {
            inQuotes = true;
        } else if (ch == delimiter) {
            currentRow.append(cell);
            cell.clear();
        } else if (ch == QLatin1Char('\n')) {
            currentRow.append(cell);
            rows.append(currentRow);
            currentRow.clear();
            cell.clear();
        } else {
            cell.append(ch);
        }
    }
    currentRow.append(cell);
    rows.append(currentRow);
    return rows;
}

QVariant coerceClipboardCellValue(const QVariant& existingEditValue, const QString& rawText, bool* ok)
{
    *ok = true;
    const QString trimmed = rawText.trimmed();
    switch (existingEditValue.userType()) {
    case QMetaType::Int: {
        bool parsed = false;
        const int value = trimmed.toInt(&parsed);
        *ok = parsed;
        return parsed ? QVariant(value) : QVariant();
    }
    case QMetaType::UInt: {
        bool parsed = false;
        const uint value = trimmed.toUInt(&parsed);
        *ok = parsed;
        return parsed ? QVariant(value) : QVariant();
    }
    case QMetaType::LongLong: {
        bool parsed = false;
        const qlonglong value = trimmed.toLongLong(&parsed);
        *ok = parsed;
        return parsed ? QVariant(value) : QVariant();
    }
    case QMetaType::ULongLong: {
        bool parsed = false;
        const qulonglong value = trimmed.toULongLong(&parsed);
        *ok = parsed;
        return parsed ? QVariant(value) : QVariant();
    }
    case QMetaType::Float: {
        bool parsed = false;
        const float value = trimmed.toFloat(&parsed);
        *ok = parsed && std::isfinite(value);
        return *ok ? QVariant::fromValue(value) : QVariant();
    }
    case QMetaType::Double: {
        bool parsed = false;
        const double value = trimmed.toDouble(&parsed);
        *ok = parsed && std::isfinite(value);
        return *ok ? QVariant(value) : QVariant();
    }
    case QMetaType::Bool: {
        const QString lower = trimmed.toLower();
        if (lower == QLatin1String("true") || lower == QLatin1String("1") || lower == QLatin1String("yes"))
            return QVariant(true);
        if (lower == QLatin1String("false") || lower == QLatin1String("0") || lower == QLatin1String("no"))
            return QVariant(false);
        *ok = false;
        return QVariant();
    }
    default:
        return QVariant(rawText);
    }
}

} // namespace

namespace detail {

class DataGridPinnedView final : public QTableView {
public:
    explicit DataGridPinnedView(DataGrid* grid) : QTableView(grid), m_grid(grid)
    {
        viewport()->setAutoFillBackground(false);
    }
    bool editCell(const QModelIndex& index, EditTrigger trigger, QEvent* event)
    {
        return QTableView::edit(index, trigger, event);
    }
    void setSelectionModel(QItemSelectionModel* selection) override
    {
        ::compatibility::detail::setPassiveTableSelectionModel(this, selection);
    }

protected:
    QModelIndex moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override
    {
        return m_grid->moveCursor(action, modifiers);
    }
    bool edit(const QModelIndex& index, EditTrigger trigger, QEvent* event) override
    {
        return m_grid->edit(index, trigger, event);
    }
    void paintEvent(QPaintEvent* event) override
    {
        // Match the main viewport, including empty rows and transparent composition.
        // zh_CN: 与主视口共用背景绘制，覆盖空行区域和透明合成。
        paintViewportBackground(m_grid, viewport());
        QTableView::paintEvent(event);
        paintViewportGridLines(*m_grid, *this, event->rect());
    }

private:
    DataGrid* m_grid;
};

class DataGridHeaderView final : public QHeaderView {
public:
    DataGridHeaderView(Qt::Orientation orientation, DataGrid* grid) : QHeaderView(orientation, grid), m_grid(grid)
    {
        setMouseTracking(true);
        viewport()->setMouseTracking(true);
        viewport()->setAutoFillBackground(false);
        setSectionsClickable(true);
        setHighlightSections(false);
        m_sortAngle = sortIndicatorOrder() == Qt::AscendingOrder ? 0.0 : 180.0;
        m_sortedSection = sortIndicatorSection();
        m_sortAnimation = new QVariantAnimation(this);
        connect(m_sortAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
            m_sortAngle = value.toReal();
            viewport()->update();
        });
        connect(this, &QHeaderView::sortIndicatorChanged, this, [this](int section, Qt::SortOrder order) {
            const qreal target = order == Qt::AscendingOrder ? 0.0 : 180.0;
            m_sortAnimation->stop();
            m_sortAnimation->setStartValue(section == m_sortedSection ? m_sortAngle : target);
            m_sortAnimation->setEndValue(target);
            m_sortAnimation->setEasingCurve(m_grid->themeAnimation().decelerate);
            m_sortedSection = section;
            ::fluent::detail::startMotionTransition(m_sortAnimation, m_grid->themeAnimation().fast,
                m_grid->isAnimationEnabled() && m_grid->isVisible());
        });
        const auto settleMotion = [this] {
            if (!m_grid->isAnimationEnabled() || MotionPolicy::instance().mode() == MotionPolicy::Mode::Disabled) {
                m_sortAnimation->stop();
                m_sortAngle = sortIndicatorOrder() == Qt::AscendingOrder ? 0.0 : 180.0;
                viewport()->update();
            }
        };
        connect(grid, &DataGrid::animationEnabledChanged, this, settleMotion);
        connect(&MotionPolicy::instance(), &MotionPolicy::modeChanged, this, settleMotion);
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QHeaderView::paintEvent(event);
        // Native styles can paint their own color beyond the last section.
        const bool horizontal = orientation() == Qt::Horizontal;
        const QRect bounds = viewport()->rect();
        const int used = qMax(0, length() - offset());
        if (used >= (horizontal ? bounds.width() : bounds.height()))
            return;
        QRect empty = bounds;
        if (horizontal) {
            empty.setLeft(used);
            empty = QStyle::visualRect(layoutDirection(), bounds, empty);
        } else {
            empty.setTop(used);
        }
        empty = empty.intersected(event->rect());
        if (!empty.isEmpty()) {
            QPainter painter(viewport());
            painter.fillRect(empty, palette().brush(QPalette::Button));
        }
    }

    void paintSection(QPainter* painter, const QRect& rect, int logicalIndex) const override
    {
        if (!painter || !rect.isValid() || !m_grid || !model())
            return;

        const auto& colors = m_grid->themeColorsRef();
        const QPoint pointer = viewport()->mapFromGlobal(QCursor::pos());
        const bool hovered = isEnabled() && underMouse() && rect.contains(pointer);
        const bool pressed = hovered && QApplication::mouseButtons().testFlag(Qt::LeftButton);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->fillRect(rect, palette().brush(QPalette::Button));
        if (pressed)
            painter->fillRect(rect, colors.subtleTertiary);
        else if (hovered)
            painter->fillRect(rect, colors.subtleSecondary);

        const bool horizontal = orientation() == Qt::Horizontal;
        painter->setPen(QPen(colors.strokeDivider, 1.0));
        if (horizontal) {
            painter->drawLine(rect.bottomLeft(), rect.bottomRight());
            const bool rtl = layoutDirection() == Qt::RightToLeft;
            const int edge = sectionViewportPosition(logicalIndex) + (rtl ? 0 : sectionSize(logicalIndex) - 1);
            const int adjacent = logicalIndexAt(edge + (rtl ? -1 : 1));
            if (adjacent >= 0 && adjacent != logicalIndex) {
                const qreal x = rtl ? rect.left() + 0.5 : rect.right() - 0.5;
                painter->drawLine(QPointF(x, rect.top() + ::Spacing::Small),
                    QPointF(x, rect.bottom() - ::Spacing::Small));
            }
        } else {
            painter->drawLine(rect.topRight(), rect.bottomRight());
            painter->drawLine(rect.bottomLeft(), rect.bottomRight());
        }

        QColor foreground = isEnabled() ? colors.textSecondary : colors.textDisabled;
        const QVariant foregroundRole = model()->headerData(logicalIndex, orientation(), Qt::ForegroundRole);
        if (foregroundRole.canConvert<QBrush>()) {
            const QBrush brush = qvariant_cast<QBrush>(foregroundRole);
            if (brush.style() != Qt::NoBrush)
                foreground = brush.color();
        }
        painter->setPen(foreground);

        QFont headerFont = font();
        const QVariant fontRole = model()->headerData(logicalIndex, orientation(), Qt::FontRole);
        if (fontRole.canConvert<QFont>())
            headerFont = qvariant_cast<QFont>(fontRole);
        painter->setFont(headerFont);

        Qt::Alignment alignment = horizontal ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter;
        const QVariant alignmentRole = model()->headerData(logicalIndex, orientation(), Qt::TextAlignmentRole);
        if (alignmentRole.isValid())
            alignment = static_cast<Qt::Alignment>(alignmentRole.toInt());

        const bool sorted = horizontal && isSortIndicatorShown() && sortIndicatorSection() == logicalIndex;
        if (sorted && isEnabled())
            painter->setPen(colors.textPrimary);
        const QRect contentRect = horizontal ? clearOfVerticalScrollBar(m_grid, viewport(), rect) : rect;
        QRect textRect = contentRect.adjusted(horizontal ? kCellHorizontalInset : ::Spacing::XSmall, 0,
            horizontal ? -(sorted ? ::Spacing::XLarge : kCellHorizontalInset) : -::Spacing::XSmall, 0);
        const QString text = model()->headerData(logicalIndex, orientation(), Qt::DisplayRole).toString();
        const QFontMetrics metrics(headerFont);
        painter->drawText(textRect, alignment, metrics.elidedText(text, Qt::ElideRight, textRect.width()));

        if (sorted) {
            const bool rtl = layoutDirection() == Qt::RightToLeft;
            const int textWidth = qMin(metrics.horizontalAdvance(text), textRect.width());
            const qreal centerX = rtl
                ? textRect.right() - textWidth - ::Spacing::Standard
                : (alignment.testFlag(Qt::AlignRight)
                          ? contentRect.right() - ::Spacing::Medium
                          : textRect.left() + textWidth + ::Spacing::Standard);
            const qreal centerY = rect.center().y() + 0.5;
            painter->translate(centerX, centerY);
            painter->rotate(m_sortAngle);
            Typography::Icons::paintGlyph(*painter, QRectF(-8, -8, 16, 16),
                QStringLiteral("ic_fluent_arrow_up_16_regular"), 16);
        }
        painter->restore();
    }

private:
    DataGrid* m_grid = nullptr;
    QVariantAnimation* m_sortAnimation = nullptr;
    int m_sortedSection = -1;
    qreal m_sortAngle = 0;
};

class DataGridFrameOverlay final : public QWidget {
public:
    explicit DataGridFrameOverlay(DataGrid* grid) : QWidget(grid), m_grid(grid)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);
        setFocusPolicy(Qt::NoFocus);
    }

    void setPinnedView(QTableView* view) { m_pinnedView = view; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (!m_grid || !m_grid->isBorderVisible())
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::NoBrush);
        if (m_pinnedView && m_pinnedView->isVisible()) {
            // Mark the boundary where scrolling columns pass behind the fixed pane.
            // zh_CN: 标明滚动列从固定区域下方经过的边界。
            const QRect pane = m_pinnedView->geometry();
            const qreal edge = layoutDirection() == Qt::RightToLeft ? pane.left() : pane.right() + 1;
            painter.setPen(QPen(m_grid->themeColorsRef().strokeDivider, 1.0));
            painter.drawLine(QPointF(edge, pane.top() + 1), QPointF(edge, pane.bottom()));
        }
        painter.setPen(QPen(m_grid->themeColorsRef().strokeCard, 1.0));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), m_grid->themeRadius().control,
            m_grid->themeRadius().control);
    }

private:
    DataGrid* m_grid = nullptr;
    QTableView* m_pinnedView = nullptr;
};

class DataGridCellDelegate final : public QStyledItemDelegate {
public:
    explicit DataGridCellDelegate(DataGrid* grid) : QStyledItemDelegate(grid), m_grid(grid) {}

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const int type = index.data(Qt::EditRole).userType();
        QWidget* editor = nullptr;
        if (type == QMetaType::Int || type == QMetaType::UInt || type == QMetaType::Double
            || type == QMetaType::Float) {
            auto* number = new fluent::textfields::NumberBox(parent);
            number->setObjectName(QStringLiteral("fluentDataGridNumberEditor"));
            number->setSpinButtonPlacementMode(fluent::textfields::NumberBox::SpinButtonPlacementMode::Compact);
            number->setAcceptsExpression(false);
            const bool integer = type == QMetaType::Int || type == QMetaType::UInt;
            const double minimum = type == QMetaType::UInt ? 0.0
                : type == QMetaType::Int                   ? std::numeric_limits<int>::lowest()
                : type == QMetaType::Float
                ? std::numeric_limits<float>::lowest()
                : std::numeric_limits<double>::lowest();
            const double maximum = type == QMetaType::UInt ? std::numeric_limits<unsigned int>::max()
                : type == QMetaType::Int                   ? std::numeric_limits<int>::max()
                : type == QMetaType::Float
                ? std::numeric_limits<float>::max()
                : std::numeric_limits<double>::max();
            number->setRange(minimum, maximum);
            if (integer)
                number->setDisplayPrecision(0);
            // Validate syntax here; NumberBox owns numeric parsing and bounds.
            // zh_CN: 此处只验证语法，数值解析和范围约束由 NumberBox 统一负责。
            const QString pattern = integer
                ? QStringLiteral("[+-]?[0-9]+")
                : QStringLiteral("[+-]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?");
            number->setValidator(new QRegularExpressionValidator(QRegularExpression(pattern), number));
            number->setProperty("fluentDataGridValueType", type);
            editor = number;
        } else if (type == QMetaType::QString || type == QMetaType::LongLong || type == QMetaType::ULongLong) {
            editor = new fluent::textfields::LineEdit(parent);
            editor->setProperty("fluentDataGridValueType", type);
        } else {
            editor = QStyledItemDelegate::createEditor(parent, option, index);
        }
        if (!editor)
            return nullptr;
        const QString columnName = index.model()->headerData(index.column(), Qt::Horizontal).toString();
        editor->setAccessibleName(columnName.isEmpty() ? tr("Cell value") : columnName);
        if (auto* text = qobject_cast<fluent::textfields::LineEdit*>(editor)) {
            const bool isNumber = qobject_cast<fluent::textfields::NumberBox*>(text) != nullptr;
            text->setClearButtonEnabled(!isNumber);
            text->setFrameVisible(true);
            text->setMinimumHeight(0);
            const int padding = kCellHorizontalInset - ::Spacing::XSmall;
            QMargins margins = text->contentMargins();
            margins.setLeft(padding);
            if (!isNumber)
                margins.setRight(padding);
            margins.setTop(0);
            margins.setBottom(0);
            text->setContentMargins(margins);
        }
        const QPersistentModelIndex persistent(index);
        m_editors.insert(persistent, editor);
        connect(editor, &QObject::destroyed, this, [this, persistent, editor] {
            if (!m_editors.value(persistent) || m_editors.value(persistent) == editor)
                m_editors.remove(persistent);
        });
        connect(editor, &QObject::destroyed, parent, [parent] { parent->update(); });
        return editor;
    }

    void setEditorData(QWidget* editor, const QModelIndex& index) const override
    {
        const QPointer<fluent::textfields::LineEdit> text = qobject_cast<fluent::textfields::LineEdit*>(editor);
        if (!text) {
            QStyledItemDelegate::setEditorData(editor, index);
            return;
        }
        auto* number = qobject_cast<fluent::textfields::NumberBox*>(editor);
        const QVariant editValue = index.data(Qt::EditRole);
        const QVariant value = number ? QVariant(editValue.toDouble()) : QVariant(editValue.toString());
        // Qt also refreshes open editors for changes to presentation roles.
        const QVariant previous = editor->property("fluentDataGridLoadedValue");
        if (previous == value && previous.isValid())
            return;
        editor->setProperty("fluentDataGridLoadedValue", value);
        if (number)
            number->setValue(value.toDouble());
        else
            text->setText(value.toString());
        if (text && !previous.isValid())
            text->selectAll();
    }

    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override
    {
        if (auto* number = qobject_cast<fluent::textfields::NumberBox*>(editor)) {
            // Tab and focus-out reach the delegate before the editor's handlers.
            // zh_CN: Tab 和失焦先进入委托，必须先提交输入文本再读取数值。
            const QPointer<fluent::textfields::NumberBox> guard(number);
            const QPointer<QAbstractItemModel> modelGuard(model);
            const QPersistentModelIndex persistent(index);
            number->commitInput();
            if (!guard || !modelGuard || !persistent.isValid() || !std::isfinite(number->value()))
                return;
            const int type = number->property("fluentDataGridValueType").toInt();
            if ((type == QMetaType::Int || type == QMetaType::UInt) && std::trunc(number->value()) != number->value())
                return;
            QVariant value(number->value());
            if (::compatibility::detail::convertVariantToType(value, type))
                modelGuard->setData(persistent, value, Qt::EditRole);
            return;
        }
        const int type = editor->property("fluentDataGridValueType").toInt();
        if (type == QMetaType::LongLong || type == QMetaType::ULongLong) {
            const auto* text = qobject_cast<QLineEdit*>(editor);
            bool valid = false;
            const QVariant value = type == QMetaType::LongLong
                ? QVariant::fromValue(text->text().toLongLong(&valid))
                : QVariant::fromValue(text->text().toULongLong(&valid));
            if (valid)
                model->setData(index, value, Qt::EditRole);
            return;
        }
        QStyledItemDelegate::setModelData(editor, model, index);
    }

    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index)
        const override
    {
        QStyledItemDelegate::updateEditorGeometry(editor, option, index);
        if (qobject_cast<fluent::textfields::LineEdit*>(editor)) {
            const int horizontal = ::Spacing::XSmall;
            const int vertical = option.rect.height() <= 30 ? 1 : ::Spacing::XSmall / 2;
            editor->setGeometry(clearOfVerticalScrollBar(m_grid, editor->parentWidget(), option.rect)
                    .adjusted(horizontal, vertical, -horizontal, -vertical));
        }
    }

    bool editorEvent(QEvent* event,
        QAbstractItemModel* model,
        const QStyleOptionViewItem& option,
        const QModelIndex& index) override
    {
        if (m_grid && model && index.isValid() && index.flags().testFlag(Qt::ItemIsEnabled)
            && index.flags().testFlag(Qt::ItemIsUserCheckable)) {
            QStyleOptionViewItem adjusted = option;
            initStyleOption(&adjusted, index);
            adjusted.rect = cellContentRect(option);
            QRect rawCheck, checkRect;
            if (checkIndicatorMetrics(adjusted, &rawCheck, &checkRect) && event
                && (event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonDblClick)) {
                const auto* mouse = static_cast<const QMouseEvent*>(event);
                const QPoint pos = fluentMousePos(mouse);
                if (mouse->button() == Qt::LeftButton && checkRect.contains(pos) && !rawCheck.contains(pos)) {
                    const QVariant value = index.data(Qt::CheckStateRole);
                    if (!value.isValid())
                        return false;
                    if (event->type() == QEvent::MouseButtonDblClick)
                        return true;
                    const int cur = value.toInt();
                    const Qt::CheckState next = index.flags().testFlag(Qt::ItemIsUserTristate)
                        ? static_cast<Qt::CheckState>((cur + 1) % 3)
                        : (cur == Qt::Checked ? Qt::Unchecked : Qt::Checked);
                    return model->setData(index, static_cast<int>(next), Qt::CheckStateRole);
                }
            }
            return QStyledItemDelegate::editorEvent(event, model, adjusted, index);
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (!painter || !m_grid || !index.isValid())
            return;

        const auto& colors = m_grid->themeColorsRef();
        const bool enabled = option.state & QStyle::State_Enabled;
        const bool selected = option.state & QStyle::State_Selected;
        const bool rowSelected = m_grid->selectionModel()
            && m_grid->selectionBehavior() == QAbstractItemView::SelectRows
            && m_grid->selectionModel()->isRowSelected(index.row(), index.parent());
        qreal hoverOpacity = enabled && m_grid->m_hoveredRow == index.row() ? m_grid->m_hoverProgress : 0.0;
        if (enabled && m_grid->m_previousHoveredRow == index.row())
            hoverOpacity = m_grid->m_previousHoverOpacity * (1.0 - m_grid->m_hoverProgress);
        const bool current = index == m_grid->currentIndex();

        QStyleOptionViewItem content = option;
        initStyleOption(&content, index);
        const bool alternate = m_grid->alternatingRowColors()
            && content.features.testFlag(QStyleOptionViewItem::Alternate);
        QBrush background = content.backgroundBrush;
        if (background.style() == Qt::NoBrush) {
            background = m_grid->isBackgroundVisible()
                ? content.palette.brush(alternate ? QPalette::AlternateBase : QPalette::Base)
                : QBrush(alternate ? colors.subtleTertiary : QColor(Qt::transparent));
        }

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->fillRect(option.rect, background);
        auto editor = m_editors.isEmpty() ? QPointer<QWidget>() : m_editors.value(index);
        if (editor) {
            const auto* view = qobject_cast<const QAbstractItemView*>(option.widget);
            if (!editor->isVisible() || (view && editor->parentWidget() != view->viewport()))
                editor.clear();
        }
        const auto* field = editor ? qobject_cast<fluent::textfields::LineEdit*>(editor.data()) : nullptr;
        const qreal selectionOpacity = enabled ? m_grid->selectionOpacity(index, selected || rowSelected) : 0.0;
        const bool showSelection = selectionOpacity > 0.0;
        const qreal opacity = showSelection ? selectionOpacity : hoverOpacity;
        if (opacity > 0.0) {
            if (editor) {
                // Leave the editor interior clean, including on fractional-scale viewports.
                // zh_CN: 保留输入框内部的底色，圆角与输入框边框按同一设备像素位置对齐。
                QPainterPath margin;
                margin.addRect(option.rect);
                if (field && field->isFrameVisible()) {
                    const auto frame = fluent::painting::DpiPaintMetrics(*painter).alignedStroke(editor->geometry(), 1);
                    const qreal radius = field->themeRadius().control;
                    margin.addRoundedRect(frame.rect, radius, radius);
                } else {
                    margin.addRect(editor->geometry());
                }
                painter->save();
                painter->setClipPath(margin, Qt::IntersectClip);
            }
            QColor tint = showSelection
                ? collectionItemVisualStyle(QStyle::State_Enabled | QStyle::State_Selected, colors).background
                : colors.subtleTertiary;
            tint.setAlphaF(tint.alphaF() * opacity);
            painter->fillRect(option.rect, tint);

            if (showSelection && m_grid->selectionBehavior() == QAbstractItemView::SelectRows
                && isFirstVisibleColumn(index.column())) {
                const bool rtl = option.direction == Qt::RightToLeft;
                const qreal inset = editor ? 1.0 : 4.0;
                const qreal x = rtl ? option.rect.right() - inset - 2.0 : option.rect.left() + inset;
                QColor accent = colors.accentDefault;
                accent.setAlphaF(accent.alphaF() * selectionOpacity);
                QPainterPath marker;
                marker.addRoundedRect(QRectF(x, option.rect.center().y() - 8.0, 3.0, 16.0), ::CornerRadius::Indicator,
                    ::CornerRadius::Indicator);
                painter->fillPath(marker, accent);
            }
            if (editor)
                painter->restore();
        }
        if (editor) {
            if (editor->hasFocus() && !field) {
                painter->setPen(QPen(colors.accentDefault, 2.0));
                const QRect inset = editor->geometry();
                painter->drawLine(QPointF(inset.left(), inset.bottom()), QPointF(inset.right(), inset.bottom()));
            }
            painter->restore();
            return;
        }

        content.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_HasFocus);
        content.features &= ~QStyleOptionViewItem::Alternate;
        content.backgroundBrush = Qt::NoBrush;
        content.rect = cellContentRect(content);
        if (content.features.testFlag(QStyleOptionViewItem::HasCheckIndicator)) {
            QRect rawCheck, checkRect;
            if (checkIndicatorMetrics(content, &rawCheck, &checkRect)) {
                QColor idleStroke = colors.strokeStrong;
                if (idleStroke.alpha() < 255)
                    idleStroke.setAlphaF(idleStroke.alphaF() * 0.65);
                ::fluent::detail::paintSelectionCheckIndicator(*painter, checkRect, colors,
                    m_grid->themeRadius().control, content.checkState, hoverOpacity > 0.0, enabled, idleStroke);
                const QRect occupied = checkRect.united(rawCheck);
                const int nativeTextMargin =
                    m_grid->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, &content, m_grid) + 1;
                const int checkTextGap = qMax(0, ::Spacing::Gap::Normal - nativeTextMargin);
                if (content.direction == Qt::RightToLeft)
                    content.rect.setRight(qMax(content.rect.left(), occupied.left() - checkTextGap));
                else
                    content.rect.setLeft(qMin(content.rect.right(), occupied.right() + checkTextGap));
            }
            content.features &= ~QStyleOptionViewItem::HasCheckIndicator;
            content.checkState = Qt::Unchecked;
        }
        const QWidget* widget = content.widget;
        QStyle* style = (widget && widget->style()) ? widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &content, painter, widget);

        const bool rowFocus = m_grid->selectionBehavior() == QAbstractItemView::SelectRows
            && index.row() == m_grid->currentIndex().row();
        if ((current || rowFocus) && m_grid->hasFocus() && m_grid->m_keyboardFocusVisible && enabled) {
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(colors.accentDefault, 1.5));
            QRectF focusRect = QRectF(option.rect).adjusted(1.5, 1.5, -1.5, -1.5);
            if (rowFocus) {
                const auto* owner = qobject_cast<const QAbstractItemView*>(option.widget);
                const auto* header = m_grid->horizontalHeader();
                QRect columns;
                for (int column = 0; column < header->count(); ++column) {
                    if (!m_grid->isColumnHidden(column))
                        columns = columns.united(
                            QRect(header->sectionViewportPosition(column), 0, header->sectionSize(column), 1));
                }
                columns = columns.intersected(QRect(0, 0, m_grid->viewport()->width(), 1));
                const int offset = owner
                    ? m_grid->viewport()->mapTo(m_grid, QPoint()).x() - owner->viewport()->mapTo(m_grid, QPoint()).x()
                    : 0;
                // One row outline ends at the visible columns, including across
                // the pinned pane. Each cell paints only its part of that outline.
                // zh_CN: 整行焦点框截止于可见列边缘，固定列也绘制同一外框的对应部分。
                focusRect.setLeft(columns.left() + offset + 1.5);
                focusRect.setRight(columns.right() + 1 + offset - 1.5);
                painter->setClipRect(option.rect, Qt::IntersectClip);
            }
            painter->drawRoundedRect(focusRect, qMax<qreal>(2.0, m_grid->themeRadius().control - 1.0),
                qMax<qreal>(2.0, m_grid->themeRadius().control - 1.0));
        }
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize hint = QStyledItemDelegate::sizeHint(option, index);
        const int rowHeight = (m_grid && m_grid->verticalHeader() && m_grid->verticalHeader()->defaultSectionSize() > 0)
            ? m_grid->verticalHeader()->defaultSectionSize()
            : kRowHeight;
        hint.setHeight(qMax(hint.height(), rowHeight));
        return hint;
    }

private:
    mutable QHash<QPersistentModelIndex, QPointer<QWidget>> m_editors;

    QRect cellContentRect(const QStyleOptionViewItem& option) const
    {
        const int nativeTextMargin = m_grid->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, &option, m_grid) + 1;
        const int inset = qMax(0, kCellHorizontalInset - nativeTextMargin);
        const auto* view = qobject_cast<const QAbstractItemView*>(option.widget);
        QRect rect = clearOfVerticalScrollBar(m_grid, view ? view->viewport() : m_grid->viewport(), option.rect);
        rect.adjust(inset, 0, -inset, 0);
        return rect;
    }

    bool checkIndicatorMetrics(const QStyleOptionViewItem& content, QRect* rawOut, QRect* boxOut) const
    {
        const auto* view = qobject_cast<const QAbstractItemView*>(content.widget);
        const QStyle* style = (view && view->style()) ? view->style() : m_grid->style();
        const QRect raw = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &content, view ? view : m_grid);
        if (!raw.isValid() || raw.isEmpty())
            return false;
        const int boxSize = qBound(14, qMin(18, content.rect.height() - 8), 18);
        QRect box(0, 0, boxSize, boxSize);
        box.moveCenter(raw.center());
        if (box.top() < content.rect.top())
            box.moveTop(content.rect.top());
        if (box.bottom() > content.rect.bottom())
            box.moveBottom(content.rect.bottom());
        if (box.left() < content.rect.left())
            box.moveLeft(content.rect.left());
        if (box.right() > content.rect.right())
            box.moveRight(content.rect.right());
        if (rawOut)
            *rawOut = raw;
        if (boxOut)
            *boxOut = box;
        return true;
    }

    bool isFirstVisibleColumn(int logicalIndex) const
    {
        if (!m_grid || !m_grid->horizontalHeader())
            return false;
        const QHeaderView* header = m_grid->horizontalHeader();
        for (int visualIndex = 0; visualIndex < header->count(); ++visualIndex) {
            const int candidate = header->logicalIndex(visualIndex);
            if (!m_grid->isColumnHidden(candidate))
                return candidate == logicalIndex;
        }
        return false;
    }

    DataGrid* m_grid = nullptr;
};

} // namespace detail

DataGrid::DataGrid(QWidget* parent) : QTableView(parent)
{
    detail::ensureDataGridAccessibilityFactory();
    setObjectName(QStringLiteral("FluentQtDataGrid"));
    setHorizontalHeader(new detail::DataGridHeaderView(Qt::Horizontal, this));
    setVerticalHeader(new detail::DataGridHeaderView(Qt::Vertical, this));
    setFrameStyle(QFrame::NoFrame);
    setAlternatingRowColors(false);
    setCornerButtonEnabled(false);
    m_headerCorner = compatibility::detail::tableSelectAllButton(*this);
    if (m_headerCorner)
        m_headerCorner->installEventFilter(this);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setSelectionBehavior(QAbstractItemView::SelectItems);
    QTableView::setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setMouseTracking(true);
    viewport()->setMouseTracking(true);
    viewport()->setAutoFillBackground(false);
    setShowGrid(false);
    setWordWrap(false);

    horizontalHeader()->setDefaultSectionSize(120);
    horizontalHeader()->setMinimumSectionSize(56);
    horizontalHeader()->setFixedHeight(kHeaderHeight);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    horizontalHeader()->setSectionsMovable(true);

    verticalHeader()->setDefaultSectionSize(kRowHeight);
    verticalHeader()->setMinimumSectionSize(::Spacing::ControlHeight::Small);
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    verticalHeader()->setFixedWidth(::Spacing::ControlHeight::Large);
    verticalHeader()->hide();

    QTableView::setItemDelegate(new detail::DataGridCellDelegate(this));

    m_verticalFluentScrollBar = fluent::scrolling::createOverlayScrollBar(Qt::Vertical, this, verticalScrollBar(),
        QStringLiteral("fluentDataGridVerticalScrollBar"));
    m_horizontalFluentScrollBar = fluent::scrolling::createOverlayScrollBar(Qt::Horizontal, this, horizontalScrollBar(),
        QStringLiteral("fluentDataGridHorizontalScrollBar"));
    connect(verticalScrollBar(), &QScrollBar::rangeChanged, this, [this] { syncFluentScrollBars(); });
    connect(horizontalScrollBar(), &QScrollBar::rangeChanged, this, [this] { syncFluentScrollBars(); });

    m_borderOverlay = new detail::DataGridFrameOverlay(this);

    m_hoverAnimation = new QVariantAnimation(this);
    m_selectionAnimation = new QVariantAnimation(this);
    for (auto* animation : {m_hoverAnimation, m_selectionAnimation}) {
        animation->setStartValue(0.0);
        animation->setEndValue(1.0);
        animation->setEasingCurve(themeAnimation().decelerate);
    }
    connect(m_hoverAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_hoverProgress = value.toReal();
        viewport()->update();
        if (m_pinnedView)
            m_pinnedView->viewport()->update();
    });
    connect(m_selectionAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_selectionProgress = value.toReal();
        viewport()->update();
        if (m_pinnedView)
            m_pinnedView->viewport()->update();
    });
    connect(m_selectionAnimation, &QVariantAnimation::finished, this, [this] { m_selectionTransitions.clear(); });
    const auto layoutChanged = [this] {
        if (m_syncingColumns)
            return;
        m_pinnedStructureDirty = true;
        syncFluentScrollBars();
        emit columnLayoutChanged();
    };
    connect(horizontalHeader(), &QHeaderView::sectionMoved, this, layoutChanged);
    connect(horizontalHeader(), &QHeaderView::geometriesChanged, this, layoutChanged);
    connect(horizontalHeader(), &QHeaderView::sectionResized, this,
        [this, layoutChanged](int c, int before, int width) {
            if (m_changingColumns || m_clampingColumnWidth)
                return;
            if (width > 0) {
                const int clamped = clampedColumnWidth(c, width);
                if (clamped != width) {
                    QScopedValueRollback<bool> clamping(m_clampingColumnWidth, true);
                    setColumnWidth(c, clamped);
                    width = clamped;
                }
                m_columnWidths.insert(c, width);
                if (m_pinnedView && isColumnPinned(c) && m_pinnedView->columnWidth(c) != width)
                    m_pinnedView->setColumnWidth(c, width);
            } else if (!m_columnWidths.contains(c) && before > 0) {
                m_columnWidths.insert(c, clampedColumnWidth(c, before));
            }
            layoutChanged();
        });
    connect(horizontalHeader(), &QHeaderView::sortIndicatorChanged, this, layoutChanged);
    connect(verticalHeader(), &QHeaderView::sectionResized, this, [this](int row, int, int height) {
        if (m_pinnedView) {
            // Qt emits the zero-size change before updating the hidden flag.
            m_pinnedView->setRowHidden(row, height == 0);
            if (height > 0)
                m_pinnedView->setRowHeight(row, height);
        }
    });
    connect(&MotionPolicy::instance(), &MotionPolicy::modeChanged, this, [this] {
        if (MotionPolicy::instance().mode() == MotionPolicy::Mode::Disabled) {
            m_hoverAnimation->stop();
            m_selectionAnimation->stop();
            m_hoverProgress = m_selectionProgress = 1.0;
            m_selectionTransitions.clear();
            viewport()->update();
            if (m_pinnedView)
                m_pinnedView->viewport()->update();
        }
    });

    applyThemePalette();
    syncFluentScrollBars();
}

DataGrid::~DataGrid()
{
    for (const QMetaObject::Connection& connection : m_modelConnections)
        disconnect(connection);
    // Disconnect child headers before member teardown so teardown geometry signals don't access destroyed maps.
    for (auto* child : findChildren<QObject*>())
        QObject::disconnect(child, nullptr, this, nullptr);
    QObject::disconnect(&MotionPolicy::instance(), nullptr, this, nullptr);
    m_syncingColumns = true;
    auto* pinned = m_pinnedView;
    m_pinnedView = nullptr;
    delete pinned;
}

void DataGrid::setModel(QAbstractItemModel* model)
{
    if (QTableView::model() == model)
        return;

    for (const QMetaObject::Connection& connection : m_modelConnections)
        disconnect(connection);
    m_modelConnections.clear();
    m_pinnedColumns.clear();
    m_columnWidths.clear();
    m_columnWidthsBeforeChange.clear();
    m_columnMinWidths.clear();
    m_columnMaxWidths.clear();
    m_columnMinWidthsBeforeChange.clear();
    m_columnMaxWidthsBeforeChange.clear();
    m_changingColumns = false;
    m_clampingColumnWidth = false;
    m_pinnedStructureDirty = true;
    m_selectionTransitions.clear();
    if (m_pinnedView)
        m_pinnedView->setModel(nullptr);

    const bool notifyVisibleReset = isVisible();
    QTableView::setModel(model);
    setHoveredRow(-1);
    if (notifyVisibleReset) {
        const QPointer<QAbstractItemModel> expectedModel(model);
        QTimer::singleShot(0, this, [this, expectedModel] {
            if (this->model() == expectedModel.data())
                compatibility::detail::resetAccessibleTableIfInactive(this);
        });
    }
    connectModelSignals(model);
    refreshModelPresentation();
    syncPinnedColumns();
    emit modelChanged(model);
}

void DataGrid::setSelectionModel(QItemSelectionModel* selectionModel)
{
    QTableView::setSelectionModel(selectionModel);
    m_selectionTransitions.clear();
    if (m_pinnedView && selectionModel && m_pinnedView->model() == model())
        m_pinnedView->setSelectionModel(selectionModel);
    if (viewport())
        viewport()->update();
}

void DataGrid::keyPressEvent(QKeyEvent* event)
{
    m_keyboardFocusVisible = true;
    updateFocusPresentation();
    if (m_clipboardPasteEnabled && event && event->matches(QKeySequence::Paste)
        && QTableView::state() != QAbstractItemView::EditingState && model()) {
        pasteFromClipboard();
        event->accept();
        return;
    }
    if (event && event->key() == Qt::Key_F2 && editTriggers().testFlag(QAbstractItemView::EditKeyPressed)
        && currentIndex().isValid() && edit(currentIndex(), QAbstractItemView::EditKeyPressed, event)) {
        event->accept();
        return;
    }

    QTableView::keyPressEvent(event);
}

void DataGrid::leaveEvent(QEvent* event)
{
    setHoveredRow(-1);
    QTableView::leaveEvent(event);
}

void DataGrid::mouseMoveEvent(QMouseEvent* event)
{
    if (event)
        setHoveredRow(indexAt(fluentMousePos(event)).row());
    QTableView::mouseMoveEvent(event);
}

void DataGrid::setSelectionMode(fluent::collections::SelectionMode mode)
{
    if (m_selectionMode == mode)
        return;
    m_selectionMode = mode;
    switch (mode) {
    case fluent::collections::SelectionMode::None:
        QTableView::setSelectionMode(QAbstractItemView::NoSelection);
        break;
    case fluent::collections::SelectionMode::Single:
        QTableView::setSelectionMode(QAbstractItemView::SingleSelection);
        break;
    case fluent::collections::SelectionMode::Multiple:
        QTableView::setSelectionMode(QAbstractItemView::MultiSelection);
        break;
    case fluent::collections::SelectionMode::Extended:
        QTableView::setSelectionMode(QAbstractItemView::ExtendedSelection);
        break;
    }
    emit selectionModeChanged();
}

void DataGrid::setPlaceholderText(const QString& text)
{
    if (m_placeholderText == text)
        return;
    m_placeholderText = text;
    updateAutomaticAccessibleDescription();
    viewport()->update();
    emit placeholderTextChanged();
}

bool DataGrid::isShowingPlaceholder() const
{
    return !m_placeholderText.isEmpty() && (!model() || model()->rowCount() == 0 || model()->columnCount() == 0);
}

void DataGrid::setBorderVisible(bool visible)
{
    if (m_borderVisible == visible)
        return;
    m_borderVisible = visible;
    updateSurfaceMask();
    if (m_borderOverlay) {
        m_borderOverlay->setVisible(visible);
        m_borderOverlay->update();
    }
    emit borderVisibleChanged();
}

void DataGrid::setBackgroundVisible(bool visible)
{
    if (m_backgroundVisible == visible)
        return;
    m_backgroundVisible = visible;
    updateSurfaceMask();
    applyThemePalette();
    viewport()->update();
    emit backgroundVisibleChanged();
}

void DataGrid::setScrollChainingEnabled(bool enabled)
{
    if (m_scrollChainingEnabled == enabled)
        return;
    m_scrollChainingEnabled = enabled;
    emit scrollChainingEnabledChanged();
}

QColor DataGrid::effectiveHeaderBackground() const
{
    QColor color = m_headerBackground.isValid() ? m_headerBackground : themeColorsRef().bgLayer;
    color.setAlpha(255);
    return color;
}

void DataGrid::setHeaderBackground(const QColor& color)
{
    QColor solid = color;
    if (solid.isValid())
        solid.setAlpha(255);
    if (m_headerBackground == solid)
        return;
    m_headerBackground = solid;
    updateHeaderSurfaces();
    emit headerBackgroundChanged();
}

void DataGrid::onThemeUpdated()
{
    applyThemePalette();
    updateSurfaceMask();
    if (viewport())
        viewport()->update();
    if (horizontalHeader())
        horizontalHeader()->viewport()->update();
    if (verticalHeader())
        verticalHeader()->viewport()->update();
    if (m_borderOverlay)
        m_borderOverlay->update();
}

void DataGrid::updateSurfaceMask()
{
    // Clip headers, frozen panes and editors together, only when geometry or
    // presentation changes. A border alone cannot hide their square backgrounds.
    // zh_CN: 在几何或外观变化时统一裁剪表头、固定列和编辑器，避免方形背景盖住圆角。
    const QRegion surface = (m_borderVisible || m_backgroundVisible)
        ? fluent::overlay::roundedRectRegion(rect(), themeRadius().control)
        : QRegion();
    if (mask() != surface)
        setMask(surface);
}

void DataGrid::paintEvent(QPaintEvent* event)
{
    syncPinnedColumns();
    const auto& colors = themeColorsRef();
    paintViewportBackground(this, viewport());
    QTableView::paintEvent(event);
    paintViewportGridLines(*this, *this, event->rect());

    if (isShowingPlaceholder()) {
        QPainter placeholder(viewport());
        placeholder.setRenderHint(QPainter::Antialiasing);
        placeholder.setPen(colors.textTertiary);
        placeholder.setFont(themeFont(Typography::FontRole::Body).toQFont());
        placeholder.drawText(viewport()->rect().adjusted(32, 32, -32, -32), Qt::AlignCenter | Qt::TextWordWrap,
            m_placeholderText);
    }
}

bool DataGrid::event(QEvent* event)
{
    const bool handled = QTableView::event(event);
    if (event->type() == QEvent::Paint) {
        // A replacement header may only draw labels or controls. Supply its
        // backdrop on the frame without changing the caller's paint or palette.
        for (const auto* header : {horizontalHeader(), verticalHeader()}) {
            if (header && header->isVisible() && !dynamic_cast<const detail::DataGridHeaderView*>(header)) {
                QPainter painter(this);
                painter.fillRect(header->geometry(), effectiveHeaderBackground());
            }
        }
    }
    return handled;
}

void DataGrid::resizeEvent(QResizeEvent* event)
{
    QTableView::resizeEvent(event);
    updateSurfaceMask();
    if (m_borderOverlay) {
        m_borderOverlay->setGeometry(rect());
        m_borderOverlay->raise();
    }
    syncFluentScrollBars();
}

void DataGrid::showEvent(QShowEvent* event)
{
    QTableView::showEvent(event);
    syncFluentScrollBars();
    QTimer::singleShot(0, this, [this] { syncFluentScrollBars(); });
}

void DataGrid::wheelEvent(QWheelEvent* event)
{
    QTableView::wheelEvent(event);
    const bool scrollable = verticalScrollBar()->maximum() > verticalScrollBar()->minimum()
        || horizontalScrollBar()->maximum() > horizontalScrollBar()->minimum();
    // Consume boundary wheel events when scrollable unless scrollChainingEnabled is set.
    if (!m_scrollChainingEnabled && scrollable)
        event->accept();
    syncFluentScrollBars();
}

void DataGrid::updateFocusPresentation()
{
    viewport()->update();
    if (m_pinnedView)
        m_pinnedView->viewport()->update();
}

void DataGrid::focusInEvent(QFocusEvent* event)
{
    QTableView::focusInEvent(event);
    if (event->reason() == Qt::MouseFocusReason)
        m_keyboardFocusVisible = false;
    else if (event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason
        || event->reason() == Qt::ShortcutFocusReason)
        m_keyboardFocusVisible = true;
    updateFocusPresentation();
}

void DataGrid::focusOutEvent(QFocusEvent* event)
{
    QTableView::focusOutEvent(event);
    updateFocusPresentation();
}

void DataGrid::mousePressEvent(QMouseEvent* event)
{
    m_keyboardFocusVisible = false;
    updateFocusPresentation();
    QTableView::mousePressEvent(event);
}

void DataGrid::scrollContentsBy(int dx, int dy)
{
    QTableView::scrollContentsBy(dx, dy);
    syncFluentScrollBars();
}

void DataGrid::setHoveredRow(int row)
{
    if (m_hoveredRow == row)
        return;

    const int previous = m_hoveredRow;
    m_previousHoverOpacity = m_hoverProgress;
    m_previousHoveredRow = previous;
    m_hoveredRow = row;
    if (!viewport())
        return;

    QRect dirty;
    const auto includeRow = [this, &dirty](int candidate) {
        if (!model() || candidate < 0 || candidate >= model()->rowCount())
            return;
        const QRect rowRect(0, rowViewportPosition(candidate), viewport()->width(), rowHeight(candidate));
        dirty = dirty.isNull() ? rowRect : dirty.united(rowRect);
    };
    includeRow(previous);
    includeRow(m_hoveredRow);
    if (!dirty.isNull())
        viewport()->update(dirty.adjusted(0, -1, 0, 1));
    if (m_hoverAnimation) {
        m_hoverAnimation->stop();
        ::fluent::detail::startMotionTransition(m_hoverAnimation, themeAnimation().fast,
            m_animationEnabled && isVisible());
    }
}

void DataGrid::applyThemePalette()
{
    const auto& colors = themeColorsRef();
    const QColor transparent = Qt::transparent;
    const QColor base = m_backgroundVisible ? colors.bgLayer : transparent;
    const QColor alternate = m_backgroundVisible ? alternateRowBackground(colors) : transparent;

    QPalette viewPalette = palette();
    viewPalette.setColor(QPalette::Base, base);
    viewPalette.setColor(QPalette::AlternateBase, alternate);
    viewPalette.setColor(QPalette::Window, base);
    viewPalette.setColor(QPalette::Text, colors.textPrimary);
    viewPalette.setColor(QPalette::WindowText, colors.textPrimary);
    viewPalette.setColor(QPalette::Highlight, colors.subtleSecondary);
    viewPalette.setColor(QPalette::HighlightedText, colors.textPrimary);
    viewPalette.setColor(QPalette::Disabled, QPalette::Text, colors.textDisabled);
    viewPalette.setColor(QPalette::Disabled, QPalette::WindowText, colors.textDisabled);
    viewPalette.setColor(QPalette::Disabled, QPalette::Highlight, colors.accentDisabled);
    setPalette(viewPalette);
    viewport()->setPalette(viewPalette);

    updateHeaderSurfaces();

    setFont(themeFont(Typography::FontRole::Body).toQFont());
    QFont headerFont = themeFont(Typography::FontRole::Caption).toQFont();
    headerFont.setStyleName(QString());
    headerFont.setWeight(QFont::DemiBold);
    horizontalHeader()->setFont(headerFont);
    verticalHeader()->setFont(headerFont);
    if (m_borderOverlay)
        m_borderOverlay->update();
    if (m_pinnedView) {
        m_pinnedView->setPalette(viewPalette);
        m_pinnedView->viewport()->setPalette(viewPalette);
        m_pinnedView->viewport()->update();
        m_pinnedView->setFont(font());
        m_pinnedView->horizontalHeader()->setFont(headerFont);
    }
}

void DataGrid::updateHeaderSurfaces()
{
    if (m_headerCorner)
        m_headerCorner->update();
    QPalette headerPalette = palette();
    headerPalette.setColor(QPalette::Button, effectiveHeaderBackground());
    headerPalette.setColor(QPalette::ButtonText, themeColorsRef().textSecondary);
    for (auto* header :
        {horizontalHeader(), verticalHeader(), m_pinnedView ? m_pinnedView->horizontalHeader() : nullptr}) {
        if (dynamic_cast<detail::DataGridHeaderView*>(header))
            header->setPalette(headerPalette);
        else if (header)
            update(header->geometry());
    }
}

void DataGrid::connectModelSignals(QAbstractItemModel* model)
{
    if (!model)
        return;

    const auto refresh = [this] { refreshModelPresentation(); };
    const auto beforeColumns = [this](const QModelIndex& parent, int, int) {
        if (parent == rootIndex()) {
            m_changingColumns = true;
            m_columnWidthsBeforeChange = m_columnWidths;
            m_columnMinWidthsBeforeChange = m_columnMinWidths;
            m_columnMaxWidthsBeforeChange = m_columnMaxWidths;
        }
    };
    m_modelConnections.append(connect(model, &QAbstractItemModel::columnsAboutToBeInserted, this, beforeColumns));
    m_modelConnections.append(connect(model, &QAbstractItemModel::columnsAboutToBeRemoved, this, beforeColumns));
    m_modelConnections.append(connect(model, &QAbstractItemModel::modelReset, this, [this, refresh] {
        m_pinnedColumns.clear();
        m_columnWidths.clear();
        m_columnWidthsBeforeChange.clear();
        m_columnMinWidths.clear();
        m_columnMaxWidths.clear();
        m_columnMinWidthsBeforeChange.clear();
        m_columnMaxWidthsBeforeChange.clear();
        m_changingColumns = false;
        m_pinnedStructureDirty = true;
        m_selectionTransitions.clear();
        refresh();
        emit columnLayoutChanged();
    }));
    m_modelConnections.append(connect(model, &QAbstractItemModel::layoutChanged, this, [this, refresh] {
        refresh();
        if (isVisible())
            compatibility::detail::resetAccessibleTableIfInactive(this);
    }));
    m_modelConnections.append(connect(model, &QAbstractItemModel::rowsInserted, this, refresh));
    m_modelConnections.append(connect(model, &QAbstractItemModel::rowsRemoved, this, refresh));
    m_modelConnections.append(connect(model, &QAbstractItemModel::columnsInserted, this,
        [this, refresh](const QModelIndex& parent, int first, int last) {
            if (parent == rootIndex()) {
                QSet<int> pins;
                for (int c : m_pinnedColumns)
                    pins.insert(c >= first ? c + last - first + 1 : c);
                m_pinnedColumns = pins;
                m_columnWidths.clear();
                for (auto it = m_columnWidthsBeforeChange.cbegin(); it != m_columnWidthsBeforeChange.cend(); ++it)
                    m_columnWidths.insert(it.key() >= first ? it.key() + last - first + 1 : it.key(), it.value());
                m_columnMinWidths.clear();
                for (auto it = m_columnMinWidthsBeforeChange.cbegin(); it != m_columnMinWidthsBeforeChange.cend(); ++it)
                    m_columnMinWidths.insert(it.key() >= first ? it.key() + last - first + 1 : it.key(), it.value());
                m_columnMaxWidths.clear();
                for (auto it = m_columnMaxWidthsBeforeChange.cbegin(); it != m_columnMaxWidthsBeforeChange.cend(); ++it)
                    m_columnMaxWidths.insert(it.key() >= first ? it.key() + last - first + 1 : it.key(), it.value());
                m_columnWidthsBeforeChange.clear();
                m_columnMinWidthsBeforeChange.clear();
                m_columnMaxWidthsBeforeChange.clear();
                m_changingColumns = false;
                m_pinnedStructureDirty = true;
            }
            refresh();
            emit columnLayoutChanged();
        }));
    m_modelConnections.append(connect(model, &QAbstractItemModel::columnsRemoved, this,
        [this, refresh](const QModelIndex& parent, int first, int last) {
            if (parent == rootIndex()) {
                QSet<int> pins;
                for (int c : m_pinnedColumns)
                    if (c < first || c > last)
                        pins.insert(c > last ? c - (last - first + 1) : c);
                m_pinnedColumns = pins;
                m_columnWidths.clear();
                for (auto it = m_columnWidthsBeforeChange.cbegin(); it != m_columnWidthsBeforeChange.cend(); ++it)
                    if (it.key() < first || it.key() > last)
                        m_columnWidths.insert(it.key() > last ? it.key() - (last - first + 1) : it.key(), it.value());
                m_columnMinWidths.clear();
                for (auto it = m_columnMinWidthsBeforeChange.cbegin(); it != m_columnMinWidthsBeforeChange.cend(); ++it)
                    if (it.key() < first || it.key() > last)
                        m_columnMinWidths.insert(it.key() > last ? it.key() - (last - first + 1) : it.key(),
                            it.value());
                m_columnMaxWidths.clear();
                for (auto it = m_columnMaxWidthsBeforeChange.cbegin(); it != m_columnMaxWidthsBeforeChange.cend(); ++it)
                    if (it.key() < first || it.key() > last)
                        m_columnMaxWidths.insert(it.key() > last ? it.key() - (last - first + 1) : it.key(),
                            it.value());
                m_columnWidthsBeforeChange.clear();
                m_columnMinWidthsBeforeChange.clear();
                m_columnMaxWidthsBeforeChange.clear();
                m_changingColumns = false;
                m_pinnedStructureDirty = true;
            }
            refresh();
            emit columnLayoutChanged();
        }));
    m_modelConnections.append(connect(model, &QAbstractItemModel::dataChanged, this,
        [this, refresh](const QModelIndex& first, const QModelIndex& last) {
            refresh();
            if (isVisible() && first.parent() == rootIndex())
                ::compatibility::detail::refreshAccessibleTableData(this, first, last);
        }));
    m_modelConnections.append(connect(model, &QAbstractItemModel::headerDataChanged, this, refresh));
    m_modelConnections.append(connect(model, &QObject::destroyed, this, refresh));
}

void DataGrid::refreshModelPresentation()
{
    updateAutomaticAccessibleDescription();
    if (viewport())
        viewport()->update();
    if (horizontalHeader())
        horizontalHeader()->viewport()->update();
    if (verticalHeader())
        verticalHeader()->viewport()->update();
    QTimer::singleShot(0, this, [this] { syncFluentScrollBars(); });
    syncPinnedColumns();
}

void DataGrid::updateAutomaticAccessibleDescription()
{
    const QString current = accessibleDescription();
    if (!current.isEmpty() && current != m_automaticAccessibleDescription)
        return;

    const QString automatic = isShowingPlaceholder() ? m_placeholderText : QString();
    if (current == automatic) {
        m_automaticAccessibleDescription = automatic;
        return;
    }

    setAccessibleDescription(automatic);
    m_automaticAccessibleDescription = automatic;
    QAccessibleEvent event(this, QAccessible::DescriptionChanged);
    QAccessible::updateAccessibility(&event);
}

void DataGrid::syncFluentScrollBars()
{
    if (!m_verticalFluentScrollBar || !m_horizontalFluentScrollBar)
        return;
    syncPinnedColumns();

    if (m_borderOverlay)
        m_borderOverlay->raise();

    fluent::scrolling::suppressNativeScrollBars(verticalScrollBar(), horizontalScrollBar());
    const QRect viewportRect = viewport()->geometry();
    if (fluent::scrolling::mirrorNativeScrollBar(m_verticalFluentScrollBar, verticalScrollBar())) {
        fluent::scrolling::placeVerticalScrollBar(m_verticalFluentScrollBar, rect(),
            viewportRect.top() + kScrollBarInset, kScrollBarInset, kScrollBarInset);
        m_verticalFluentScrollBar->setGeometry(
            QStyle::visualRect(layoutDirection(), rect(), m_verticalFluentScrollBar->geometry()));
    }
    if (fluent::scrolling::mirrorNativeScrollBar(m_horizontalFluentScrollBar, horizontalScrollBar())) {
        const int pinnedWidth = m_pinnedView && m_pinnedView->isVisible() ? m_pinnedView->width() : 0;
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        if (horizontalScrollMode() == QAbstractItemView::ScrollPerPixel)
            m_horizontalFluentScrollBar->setPageStep(qMax(1, horizontalScrollBar()->pageStep() - pinnedWidth));
        fluent::scrolling::placeHorizontalScrollBar(m_horizontalFluentScrollBar, rect(),
            viewportRect.left() + kScrollBarInset + (rtl ? 0 : pinnedWidth),
            width() - viewportRect.right() - 1 + kScrollBarInset + (rtl ? pinnedWidth : 0), kScrollBarInset);
    }
    m_verticalFluentScrollBar->raise();
    m_horizontalFluentScrollBar->raise();
}

void DataGrid::setGridLinesVisibility(GridLinesVisibility visibility)
{
    if (m_gridLinesVisibility == visibility)
        return;
    m_gridLinesVisibility = visibility;
    if (viewport())
        viewport()->update();
    if (m_pinnedView && m_pinnedView->viewport())
        m_pinnedView->viewport()->update();
    emit gridLinesVisibilityChanged();
}

void DataGrid::setAnimationEnabled(bool enabled)
{
    if (m_animationEnabled == enabled)
        return;
    m_animationEnabled = enabled;
    if (!enabled) {
        m_hoverAnimation->stop();
        m_selectionAnimation->stop();
        m_hoverProgress = m_selectionProgress = 1.0;
        m_selectionTransitions.clear();
        viewport()->update();
        if (m_pinnedView)
            m_pinnedView->viewport()->update();
    }
    emit animationEnabledChanged();
}

qreal DataGrid::selectionOpacity(const QModelIndex& index, bool selected) const
{
    if (m_selectionTransitions.isEmpty())
        return selected ? 1.0 : 0.0;
    const QModelIndex key = selectionBehavior() == SelectRows ? index.sibling(index.row(), 0) : index;
    const auto it = m_selectionTransitions.constFind(QPersistentModelIndex(key));
    if (it == m_selectionTransitions.cend())
        return selected ? 1.0 : 0.0;
    return it->first + (it->second - it->first) * m_selectionProgress;
}

void DataGrid::selectionChanged(const QItemSelection& selected, const QItemSelection& deselected)
{
    QTableView::selectionChanged(selected, deselected);
    if (!m_selectionAnimation || !model() || !isVisible())
        return;
    QHash<QPersistentModelIndex, QPair<qreal, qreal>> changes;
    for (int row : visibleRows(*this)) {
        if (changes.size() >= 256)
            break;
        const int columns = selectionBehavior() == SelectRows ? 1 : horizontalHeader()->count();
        for (int c = 0; c < columns && changes.size() < 256; ++c) {
            const int column = selectionBehavior() == SelectRows ? 0 : horizontalHeader()->logicalIndex(c);
            if (selectionBehavior() != SelectRows
                && (isColumnHidden(column) || columnViewportPosition(column) + columnWidth(column) < 0
                    || columnViewportPosition(column) > viewport()->width()))
                continue;
            const QModelIndex index = model()->index(row, column, rootIndex());
            if (!selected.contains(index) && !deselected.contains(index))
                continue;
            const qreal from = selectionOpacity(index, deselected.contains(index));
            changes.insert(QPersistentModelIndex(index), qMakePair(from, selected.contains(index) ? 1.0 : 0.0));
        }
    }
    m_selectionAnimation->stop();
    m_selectionTransitions = changes;
    ::fluent::detail::startMotionTransition(m_selectionAnimation, themeAnimation().fast, m_animationEnabled);
}

bool DataGrid::isColumnPinned(int column) const
{
    return m_pinnedColumns.contains(column);
}

QList<int> DataGrid::pinnedColumns() const
{
    QList<int> result;
    for (int visual = 0; visual < horizontalHeader()->count(); ++visual) {
        const int logical = horizontalHeader()->logicalIndex(visual);
        if (m_pinnedColumns.contains(logical))
            result.append(logical);
    }
    return result;
}

void DataGrid::setColumnPinned(int column, bool pinned)
{
    if (!model() || column < 0 || column >= model()->columnCount(rootIndex()) || isColumnPinned(column) == pinned)
        return;
    if (pinned)
        m_pinnedColumns.insert(column);
    else
        m_pinnedColumns.remove(column);
    m_pinnedStructureDirty = true;
    syncFluentScrollBars();
    emit columnLayoutChanged();
}

bool DataGrid::isColumnVisible(int column) const
{
    return model() && column >= 0 && column < model()->columnCount(rootIndex()) && !isColumnHidden(column);
}

void DataGrid::setColumnVisible(int column, bool visible)
{
    if (!model() || column < 0 || column >= model()->columnCount(rootIndex()) || isColumnVisible(column) == visible)
        return;
    setColumnHidden(column, !visible);
    if (visible)
        applyColumnWidthBounds(column);
    m_pinnedStructureDirty = true;
    syncFluentScrollBars();
    emit columnLayoutChanged();
}

int DataGrid::clampedColumnWidth(int column, int width) const
{
    int minWidth = horizontalHeader() ? horizontalHeader()->minimumSectionSize() : 0;
    if (m_columnMinWidths.contains(column))
        minWidth = std::max(minWidth, m_columnMinWidths.value(column));
    int maxWidth = QWIDGETSIZE_MAX;
    if (m_columnMaxWidths.contains(column))
        maxWidth = std::max(minWidth, m_columnMaxWidths.value(column));
    return std::clamp(width, minWidth, maxWidth);
}

void DataGrid::applyColumnWidthBounds(int column)
{
    if (!model() || column < 0 || column >= model()->columnCount(rootIndex()))
        return;
    if (isColumnHidden(column)) {
        if (m_columnWidths.contains(column))
            m_columnWidths[column] = clampedColumnWidth(column, m_columnWidths.value(column));
        return;
    }
    const int current = columnWidth(column);
    const int clamped = clampedColumnWidth(column, current);
    if (clamped != current) {
        QScopedValueRollback<bool> clamping(m_clampingColumnWidth, true);
        setColumnWidth(column, clamped);
        m_columnWidths.insert(column, clamped);
        if (m_pinnedView && isColumnPinned(column))
            m_pinnedView->setColumnWidth(column, clamped);
        m_pinnedStructureDirty = true;
        syncFluentScrollBars();
        emit columnLayoutChanged();
    }
}

void DataGrid::setColumnMinimumWidth(int column, int width)
{
    if (!model() || column < 0 || column >= model()->columnCount(rootIndex()))
        return;
    const int normalized = width > 0 ? width : 0;
    if (m_columnMinWidths.value(column, 0) == normalized)
        return;
    if (normalized == 0)
        m_columnMinWidths.remove(column);
    else
        m_columnMinWidths.insert(column, normalized);
    if (normalized > 0 && m_columnMaxWidths.contains(column) && m_columnMaxWidths.value(column) < normalized)
        m_columnMaxWidths.insert(column, normalized);
    emit columnWidthBoundsChanged(column);
    applyColumnWidthBounds(column);
}

int DataGrid::columnMinimumWidth(int column) const
{
    return m_columnMinWidths.value(column, 0);
}

void DataGrid::setColumnMaximumWidth(int column, int width)
{
    if (!model() || column < 0 || column >= model()->columnCount(rootIndex()))
        return;
    int normalized = width > 0 ? width : 0;
    if (normalized > 0 && m_columnMinWidths.contains(column))
        normalized = std::max(normalized, m_columnMinWidths.value(column));
    if (m_columnMaxWidths.value(column, 0) == normalized)
        return;
    if (normalized == 0)
        m_columnMaxWidths.remove(column);
    else
        m_columnMaxWidths.insert(column, normalized);
    emit columnWidthBoundsChanged(column);
    applyColumnWidthBounds(column);
}

int DataGrid::columnMaximumWidth(int column) const
{
    return m_columnMaxWidths.value(column, 0);
}

void DataGrid::setColumnWidthBounds(int column, int minimumWidth, int maximumWidth)
{
    if (!model() || column < 0 || column >= model()->columnCount(rootIndex()))
        return;
    const int normalizedMin = minimumWidth > 0 ? minimumWidth : 0;
    const int normalizedMax = maximumWidth > 0 ? std::max(normalizedMin, maximumWidth) : 0;
    if (m_columnMinWidths.value(column, 0) == normalizedMin && m_columnMaxWidths.value(column, 0) == normalizedMax) {
        return;
    }
    if (normalizedMin == 0)
        m_columnMinWidths.remove(column);
    else
        m_columnMinWidths.insert(column, normalizedMin);
    if (normalizedMax == 0)
        m_columnMaxWidths.remove(column);
    else
        m_columnMaxWidths.insert(column, normalizedMax);
    emit columnWidthBoundsChanged(column);
    applyColumnWidthBounds(column);
}

void DataGrid::clearColumnWidthBounds(int column)
{
    if (column < 0) {
        const auto keys = (m_columnMinWidths.keys() + m_columnMaxWidths.keys());
        QSet<int> unique(keys.cbegin(), keys.cend());
        if (unique.isEmpty())
            return;
        m_columnMinWidths.clear();
        m_columnMaxWidths.clear();
        for (int c : unique)
            emit columnWidthBoundsChanged(c);
        return;
    }
    const bool hadMin = m_columnMinWidths.remove(column) > 0;
    const bool hadMax = m_columnMaxWidths.remove(column) > 0;
    if (hadMin || hadMax)
        emit columnWidthBoundsChanged(column);
}

void DataGrid::setClipboardPasteEnabled(bool enabled)
{
    if (m_clipboardPasteEnabled == enabled)
        return;
    m_clipboardPasteEnabled = enabled;
    emit clipboardPasteEnabledChanged(m_clipboardPasteEnabled);
}

int DataGrid::pasteFromClipboard()
{
    const QClipboard* clipboard = QApplication::clipboard();
    if (!clipboard)
        return 0;
    return pasteText(clipboard->text());
}

int DataGrid::pasteText(const QString& text, const QModelIndex& anchor)
{
    if (!model() || !isEnabled())
        return 0;
    const QVector<QStringList> parsedRows = parseTabularClipboardText(text);
    if (parsedRows.isEmpty())
        return 0;

    QModelIndex base = anchor;
    if (!base.isValid() || base.model() != model() || base.parent() != rootIndex())
        base = currentIndex();
    if (!base.isValid() || base.model() != model() || base.parent() != rootIndex()) {
        for (int v = 0; v < horizontalHeader()->count(); ++v) {
            const int c = horizontalHeader()->logicalIndex(v);
            if (!isColumnHidden(c)) {
                base = model()->index(verticalHeader()->logicalIndex(0), c, rootIndex());
                break;
            }
        }
    }
    if (!base.isValid())
        return 0;

    const int startVisualCol = horizontalHeader()->visualIndex(base.column());
    const int startVisualRow = verticalHeader()->visualIndex(base.row());
    if (startVisualCol < 0 || startVisualRow < 0)
        return 0;
    QVector<int> targetColumns;
    for (int v = startVisualCol; v < horizontalHeader()->count(); ++v) {
        const int logical = horizontalHeader()->logicalIndex(v);
        if (!isColumnHidden(logical))
            targetColumns.append(logical);
    }
    if (targetColumns.isEmpty())
        return 0;

    QPointer<DataGrid> selfGuard(this);
    QPointer<QAbstractItemModel> modelGuard(model());
    const QPersistentModelIndex parentIndex(rootIndex());
    struct Cell {
        QPersistentModelIndex index;
        QString text;
    };
    QVector<Cell> targets;
    int nextRow = 0;
    auto captureRow = [&](int row) {
        const auto& values = parsedRows.at(nextRow++);
        const int count = std::min(values.size(), targetColumns.size());
        for (int column = 0; column < count; ++column)
            targets.append({modelGuard->index(row, targetColumns.at(column), parentIndex), values.at(column)});
    };

    const int currentRows = modelGuard->rowCount(parentIndex);
    for (int visual = startVisualRow; visual < verticalHeader()->count() && nextRow < parsedRows.size(); ++visual) {
        const int row = verticalHeader()->logicalIndex(visual);
        if (!isRowHidden(row))
            captureRow(row);
    }
    if (nextRow < parsedRows.size()) {
        // Appended records may appear anywhere in a sorted proxy. Capture their identities at insertion.
        const auto inserted = connect(modelGuard.data(), &QAbstractItemModel::rowsInserted, this,
            [&](const QModelIndex& parent, int first, int last) {
                if (parent == parentIndex) {
                    for (int row = first; row <= last && nextRow < parsedRows.size(); ++row)
                        captureRow(row);
                }
            });
        emit pasteRowsAppendRequested(currentRows + (parsedRows.size() - nextRow), currentRows);
        disconnect(inserted);
        if (!selfGuard || !modelGuard || model() != modelGuard.data())
            return 0;
    }

    int appliedCells = 0;
    int skippedCells = 0;
    int rejectedCells = 0;
    QVector<QPersistentModelIndex> appliedIndices;
    for (const Cell& target : targets) {
        const auto& index = target.index;
        const auto flags = index.flags();
        if (!flags.testFlag(Qt::ItemIsEnabled) || !flags.testFlag(Qt::ItemIsEditable)) {
            ++skippedCells;
            continue;
        }
        bool ok = true;
        const QVariant value = coerceClipboardCellValue(index.data(Qt::EditRole), target.text, &ok);
        if (ok && modelGuard->setData(index, value, Qt::EditRole)) {
            ++appliedCells;
            appliedIndices.append(index);
        } else {
            ++rejectedCells;
        }
        if (!selfGuard || !modelGuard || model() != modelGuard.data())
            return appliedCells;
    }

    if (appliedCells > 0 && selectionModel() && QTableView::selectionMode() != QAbstractItemView::NoSelection) {
        QItemSelection selection;
        for (const auto& index : appliedIndices) {
            if (index.isValid())
                selection.select(index, index);
        }
        QItemSelectionModel::SelectionFlags flags = QItemSelectionModel::ClearAndSelect;
        if (selectionBehavior() == SelectRows)
            flags |= QItemSelectionModel::Rows;
        else if (selectionBehavior() == SelectColumns)
            flags |= QItemSelectionModel::Columns;
        selectionModel()->select(selection, flags);
    }

    if (selfGuard)
        emit pasteCompleted(appliedCells, skippedCells, rejectedCells);
    return appliedCells;
}

QByteArray DataGrid::saveColumnState() const
{
    if (!model())
        return {};
    QJsonArray columns;
    for (int visual = 0; visual < horizontalHeader()->count(); ++visual) {
        const int c = horizontalHeader()->logicalIndex(visual);
        columns.append(QJsonObject{{"column", c}, {"title", model()->headerData(c, Qt::Horizontal).toString()},
            {"width",
                isColumnHidden(c) ? m_columnWidths.value(c, horizontalHeader()->defaultSectionSize()) : columnWidth(c)},
            {"visible", !isColumnHidden(c)}, {"pinned", isColumnPinned(c)}});
    }
    return QJsonDocument(
        QJsonObject{{"version", 1}, {"columns", columns}, {"sortColumn", horizontalHeader()->sortIndicatorSection()},
            {"sortOrder", int(horizontalHeader()->sortIndicatorOrder())}, {"sorting", isSortingEnabled()}})
        .toJson(QJsonDocument::Compact);
}

bool DataGrid::restoreColumnState(const QByteArray& state)
{
    if (!model() || state.size() > 1024 * 1024)
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(state);
    const QJsonObject root = doc.object();
    const QJsonArray columns = root.value("columns").toArray();
    const int count = model()->columnCount(rootIndex());
    const int sort = root.value("sortColumn").toInt(-2);
    const int order = root.value("sortOrder").toInt(-1);
    if (!doc.isObject() || root.value("version").toInt() != 1 || columns.size() != count || sort < -1 || sort >= count
        || (order != 0 && order != 1) || !root.value("sorting").isBool())
        return false;
    QSet<int> seen;
    bool sawUnpinned = false;
    for (const auto& value : columns) {
        const auto item = value.toObject();
        const int c = item.value("column").toInt(-1);
        const int width = item.value("width").toInt(-1);
        if (c < 0 || c >= count || seen.contains(c) || width < 0 || width > 16777215 || !item.value("visible").isBool()
            || !item.value("pinned").isBool()
            || item.value("title").toString() != model()->headerData(c, Qt::Horizontal).toString()
            || (sawUnpinned && item.value("pinned").toBool()))
            return false;
        sawUnpinned |= !item.value("pinned").toBool();
        seen.insert(c);
    }
    if (saveColumnState() == state)
        return true;
    {
        QScopedValueRollback<bool> syncing(m_syncingColumns, true);
        const QSignalBlocker blocker(this);
        m_pinnedColumns.clear();
        for (int visual = 0; visual < columns.size(); ++visual) {
            const auto item = columns.at(visual).toObject();
            const int c = item.value("column").toInt();
            horizontalHeader()->moveSection(horizontalHeader()->visualIndex(c), visual);
            if (item.value("width").toInt() > 0) {
                const int width = clampedColumnWidth(c, item.value("width").toInt());
                setColumnWidth(c, width);
                m_columnWidths.insert(c, width);
            }
            setColumnHidden(c, !item.value("visible").toBool());
            if (item.value("pinned").toBool())
                m_pinnedColumns.insert(c);
        }
        // A saved disabled-sort layout must not sort the caller's model.
        // zh_CN: 恢复已关闭排序的布局时，不应触发调用方模型的排序。
        setSortingEnabled(false);
        horizontalHeader()->setSortIndicator(sort, static_cast<Qt::SortOrder>(order));
        setSortingEnabled(root.value("sorting").toBool());
    }
    m_pinnedStructureDirty = true;
    syncFluentScrollBars();
    emit columnLayoutChanged();
    return true;
}

void DataGrid::ensurePinnedView()
{
    if (m_pinnedView)
        return;
    m_pinnedView = new detail::DataGridPinnedView(this);
    m_pinnedView->setObjectName(QStringLiteral("fluentDataGridPinnedColumns"));
    m_pinnedView->setAccessibleName(tr("Pinned columns"));
    m_pinnedView->setFocusPolicy(Qt::NoFocus);
    m_pinnedView->setFocusProxy(this);
    m_pinnedView->setFrameStyle(QFrame::NoFrame);
    m_pinnedView->setShowGrid(false);
    m_pinnedView->setHorizontalHeader(new detail::DataGridHeaderView(Qt::Horizontal, this));
    m_pinnedView->horizontalHeader()->setParent(m_pinnedView);
    updateHeaderSurfaces();
    m_pinnedView->horizontalHeader()->setFixedHeight(kHeaderHeight);
    m_pinnedView->horizontalHeader()->setSectionsClickable(true);
    m_pinnedView->horizontalHeader()->setMinimumSectionSize(horizontalHeader()->minimumSectionSize());
    m_pinnedView->verticalHeader()->hide();
    m_pinnedView->verticalHeader()->setDefaultSectionSize(kRowHeight);
    m_pinnedView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_pinnedView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_pinnedView->setVerticalScrollMode(ScrollPerPixel);
    m_pinnedView->setHorizontalScrollMode(ScrollPerPixel);
    m_pinnedView->setMouseTracking(true);
    m_pinnedView->viewport()->setMouseTracking(true);
    m_pinnedView->viewport()->installEventFilter(this);
    m_pinnedDefaultDelegate = new detail::DataGridCellDelegate(this);
    m_pinnedView->setItemDelegate(new ::compatibility::detail::ForwardingItemDelegate(
        [this](const QModelIndex& index) -> QAbstractItemDelegate* {
            auto* delegate = itemDelegateForRow(index.row());
            if (!delegate)
                delegate = itemDelegateForColumn(index.column());
            if (!delegate)
                delegate = itemDelegate();
            return dynamic_cast<detail::DataGridCellDelegate*>(delegate) ? m_pinnedDefaultDelegate : delegate;
        },
        m_pinnedView));
    connect(verticalScrollBar(), &QScrollBar::valueChanged, m_pinnedView->verticalScrollBar(), &QScrollBar::setValue);
    connect(m_pinnedView->verticalScrollBar(), &QScrollBar::valueChanged, verticalScrollBar(), &QScrollBar::setValue);
    connect(m_pinnedView, &QTableView::pressed, this, &DataGrid::pressed);
    connect(m_pinnedView, &QTableView::clicked, this, &DataGrid::clicked);
    connect(m_pinnedView, &QTableView::doubleClicked, this, &DataGrid::doubleClicked);
    connect(m_pinnedView, &QTableView::activated, this, &DataGrid::activated);
    connect(m_pinnedView->horizontalHeader(), &QHeaderView::sectionClicked, this, [this](int column) {
        if (isSortingEnabled())
            sortByColumn(column,
                horizontalHeader()->sortIndicatorSection() == column
                        && horizontalHeader()->sortIndicatorOrder() == Qt::AscendingOrder
                    ? Qt::DescendingOrder
                    : Qt::AscendingOrder);
    });
    connect(m_pinnedView->horizontalHeader(), &QHeaderView::sectionResized, this, [this](int c, int, int width) {
        if (!m_syncingColumns && !m_clampingColumnWidth) {
            const int clamped = clampedColumnWidth(c, width);
            setColumnWidth(c, clamped);
            if (m_pinnedView->columnWidth(c) != clamped) {
                QScopedValueRollback<bool> clamping(m_clampingColumnWidth, true);
                m_pinnedView->setColumnWidth(c, clamped);
            }
        }
    });
    // Fix the stacking order once. Raising this pane during painting hides the
    // border/scrollbars and invalidates the ancestor's composition again.
    // zh_CN: 仅在创建时确定层级，绘制时提层会遮住边框和滚动条并再次触发上层合成。
    if (m_borderOverlay) {
        static_cast<detail::DataGridFrameOverlay*>(m_borderOverlay)->setPinnedView(m_pinnedView);
        m_pinnedView->stackUnder(m_borderOverlay);
    }
    m_verticalFluentScrollBar->raise();
    m_horizontalFluentScrollBar->raise();
}

void DataGrid::syncPinnedColumns()
{
    if (m_syncingColumns || m_changingColumns)
        return;
    QScopedValueRollback<bool> syncing(m_syncingColumns, true);
    if (!model() || m_pinnedColumns.isEmpty()) {
        if (m_pinnedView)
            m_pinnedView->hide();
        return;
    }
    ensurePinnedView();
    if (m_pinnedView->model() != model()) {
        m_pinnedView->setModel(model());
        m_pinnedView->verticalHeader()->restoreState(verticalHeader()->saveState());
        m_pinnedView->verticalHeader()->hide();
        m_pinnedStructureDirty = true;
    }
    if (m_pinnedView->verticalHeader()->minimumSectionSize() != verticalHeader()->minimumSectionSize())
        m_pinnedView->verticalHeader()->setMinimumSectionSize(verticalHeader()->minimumSectionSize());
    if (m_pinnedView->verticalHeader()->defaultSectionSize() != verticalHeader()->defaultSectionSize())
        m_pinnedView->verticalHeader()->setDefaultSectionSize(verticalHeader()->defaultSectionSize());
    if (m_pinnedView->selectionModel() != selectionModel()) {
        auto* previous = m_pinnedView->selectionModel();
        m_pinnedView->setSelectionModel(selectionModel());
        if (previous && previous->parent() == m_pinnedView)
            delete previous;
    }
    if (m_pinnedView->rootIndex() != rootIndex()) {
        m_pinnedView->setRootIndex(rootIndex());
        m_pinnedStructureDirty = true;
    }
    if (m_pinnedView->selectionBehavior() != selectionBehavior())
        m_pinnedView->setSelectionBehavior(selectionBehavior());
    if (m_pinnedView->selectionMode() != QTableView::selectionMode())
        m_pinnedView->setSelectionMode(QTableView::selectionMode());
    if (m_pinnedView->editTriggers() != editTriggers())
        m_pinnedView->setEditTriggers(editTriggers());
    if (m_pinnedView->alternatingRowColors() != alternatingRowColors())
        m_pinnedView->setAlternatingRowColors(alternatingRowColors());
    if (m_pinnedView->palette() != palette())
        m_pinnedView->setPalette(palette());
    if (m_pinnedView->font() != font())
        m_pinnedView->setFont(font());
    auto* pinnedHeader = m_pinnedView->horizontalHeader();
    if (pinnedHeader->font() != horizontalHeader()->font())
        pinnedHeader->setFont(horizontalHeader()->font());
    if (pinnedHeader->isSortIndicatorShown() != isSortingEnabled())
        pinnedHeader->setSortIndicatorShown(isSortingEnabled());
    if (pinnedHeader->sortIndicatorSection() != horizontalHeader()->sortIndicatorSection()
        || pinnedHeader->sortIndicatorOrder() != horizontalHeader()->sortIndicatorOrder())
        pinnedHeader->setSortIndicator(horizontalHeader()->sortIndicatorSection(),
            horizontalHeader()->sortIndicatorOrder());
    // Sync only scalar state during paint/scroll; ForwardingItemDelegate resolves row/column delegates directly.
    if (m_pinnedHiddenCount != horizontalHeader()->hiddenSectionCount())
        m_pinnedStructureDirty = true;
    if (m_pinnedStructureDirty) {
        const int count = horizontalHeader()->count();
        for (auto it = m_pinnedColumns.begin(); it != m_pinnedColumns.end();) {
            if (*it >= count)
                it = m_pinnedColumns.erase(it);
            else
                ++it;
        }
        const auto pinned = pinnedColumns();
        for (int i = 0; i < pinned.size(); ++i) {
            const int from = horizontalHeader()->visualIndex(pinned.at(i));
            if (from != i)
                horizontalHeader()->moveSection(from, i);
        }
        m_pinnedWidth = 0;
        for (int visual = 0; visual < count; ++visual) {
            const int column = horizontalHeader()->logicalIndex(visual);
            const int from = pinnedHeader->visualIndex(column);
            if (from != visual)
                pinnedHeader->moveSection(from, visual);
            const bool hidden = !m_pinnedColumns.contains(column) || isColumnHidden(column);
            if (m_pinnedView->isColumnHidden(column) != hidden)
                m_pinnedView->setColumnHidden(column, hidden);
            if (!hidden) {
                if (m_pinnedView->columnWidth(column) != columnWidth(column))
                    m_pinnedView->setColumnWidth(column, columnWidth(column));
                m_pinnedWidth += columnWidth(column);
            }
        }
        m_pinnedHiddenCount = horizontalHeader()->hiddenSectionCount();
        m_pinnedStructureDirty = false;
    }
    const QRect area = viewport()->geometry();
    const int width = qMin(m_pinnedWidth, qMax(0, area.width() - ::Spacing::ControlHeight::Large));
    const int x = layoutDirection() == Qt::RightToLeft ? area.right() - width + 1 : area.left();
    const int headerHeight = horizontalHeader()->isVisible() ? horizontalHeader()->height() : 0;
    const int height = headerHeight + (model()->rowCount(rootIndex()) > 0 ? area.height() : 0);
    const QRect geometry(x, horizontalHeader()->isVisible() ? horizontalHeader()->y() : area.y(), width, height);
    const bool visible = width > 0 && height > 0;
    const bool geometryChanged = m_pinnedView->geometry() != geometry;
    const bool visibilityChanged = m_pinnedView->isHidden() == visible;
    if (geometryChanged)
        m_pinnedView->setGeometry(geometry);
    if (pinnedHeader->isHidden() == horizontalHeader()->isVisible())
        pinnedHeader->setVisible(horizontalHeader()->isVisible());
    if (m_pinnedView->verticalScrollBar()->value() != verticalScrollBar()->value())
        m_pinnedView->verticalScrollBar()->setValue(verticalScrollBar()->value());
    if (visibilityChanged)
        m_pinnedView->setVisible(visible);
    if ((geometryChanged || visibilityChanged) && m_borderOverlay)
        m_borderOverlay->update();
}

bool DataGrid::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_headerCorner && event->type() == QEvent::Paint) {
        QPainter painter(m_headerCorner);
        painter.fillRect(m_headerCorner->rect(), effectiveHeaderBackground());
        if (m_headerCorner->isDown())
            painter.fillRect(m_headerCorner->rect(), themeColorsRef().subtleTertiary);
        return true;
    }
    if (m_pinnedView && watched == m_pinnedView->viewport()) {
        if (event->type() == QEvent::Wheel) {
            wheelEvent(static_cast<QWheelEvent*>(event));
            return true;
        }
        if (event->type() == QEvent::MouseButtonPress) {
            m_keyboardFocusVisible = false;
            updateFocusPresentation();
        } else if (event->type() == QEvent::MouseMove)
            setHoveredRow(m_pinnedView->indexAt(fluentMousePos(static_cast<QMouseEvent*>(event))).row());
        else if (event->type() == QEvent::Leave)
            setHoveredRow(-1);
    }
    return QTableView::eventFilter(watched, event);
}

void DataGrid::scrollTo(const QModelIndex& index, ScrollHint hint)
{
    const int previous = horizontalScrollBar()->value();
    QTableView::scrollTo(index, hint);
    if (!m_pinnedView || !m_pinnedView->isVisible())
        return;
    if (isColumnPinned(index.column())) {
        horizontalScrollBar()->setValue(previous);
        m_pinnedView->scrollTo(index, hint);
    } else {
        const QRect cell = QTableView::visualRect(index);
        if (layoutDirection() == Qt::LeftToRight && cell.left() < m_pinnedView->width())
            horizontalScrollBar()->setValue(horizontalScrollBar()->value() + cell.left() - m_pinnedView->width());
        else if (layoutDirection() == Qt::RightToLeft && cell.right() > viewport()->width() - m_pinnedView->width())
            horizontalScrollBar()->setValue(
                horizontalScrollBar()->value() + viewport()->width() - m_pinnedView->width() - cell.right());
    }
}

QRect DataGrid::visualRect(const QModelIndex& index) const
{
    if (m_pinnedView && m_pinnedView->isVisible() && isColumnPinned(index.column())) {
        return m_pinnedView->visualRect(index).translated(
            m_pinnedView->viewport()->mapTo(this, QPoint()) - viewport()->pos());
    }
    return QTableView::visualRect(index);
}

QModelIndex DataGrid::indexAt(const QPoint& point) const
{
    if (m_pinnedView && m_pinnedView->isVisible()) {
        const QPoint mapped = point + viewport()->pos() - m_pinnedView->viewport()->mapTo(this, QPoint());
        if (m_pinnedView->viewport()->rect().contains(mapped))
            return m_pinnedView->indexAt(mapped);
    }
    return QTableView::indexAt(point);
}

void DataGrid::setRootIndex(const QModelIndex& index)
{
    QTableView::setRootIndex(index);
    m_pinnedStructureDirty = true;
    syncPinnedColumns();
}

void DataGrid::setItemDelegate(QAbstractItemDelegate* delegate)
{
    QTableView::setItemDelegate(delegate);
    syncPinnedColumns();
}

bool DataGrid::edit(const QModelIndex& index, EditTrigger trigger, QEvent* event)
{
    if (m_pinnedView && m_pinnedView->isVisible() && isColumnPinned(index.column())) {
        // Forward explicit edit() triggers and initiating key events to the visible pinned view.
        m_pinnedView->setEditTriggers(editTriggers());
        return static_cast<detail::DataGridPinnedView*>(m_pinnedView)->editCell(index, trigger, event);
    }
    return QTableView::edit(index, trigger, event);
}

} // namespace fluent::collections
