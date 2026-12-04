#include "compatibility/private/WidgetCursorCompat_p.h"
#include "components/foundation/private/ControlMetrics_p.h"
#include "compatibility/InputEventCompat.h"
#include "NumberBox.h"

#include <QEvent>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPointer>
#include <QSignalBlocker>
#include <QStyle>
#include <QValidator>

#include <cmath>
#include <limits>

#include "components/basicinput/RepeatButton.h"
#include "components/foundation/private/ValueAccessibility_p.h"
#include "components/textfields/private/NumberBoxAccessibility_p.h"
#include "design/IconCatalog.h"
#include "design/Spacing.h"
#include "design/Typography.h"

namespace fluent::textfields {

namespace {

constexpr double kNumberEpsilon = 1e-12;

bool isNan(double value)
{
    return std::isnan(value);
}

bool isFiniteNumber(double value)
{
    return std::isfinite(value);
}

bool numbersEqual(double left, double right)
{
    if (isNan(left) && isNan(right))
        return true;
    if (left == right)
        return true;
    if (!isFiniteNumber(left) || !isFiniteNumber(right))
        return false;
    // Keep roundoff tolerance small even when adjacent representable values are large.
    // zh_CN: 限制容差上限，避免大数值的相邻可表示变化漏发通知。
    const double scale = qMin(1.0, qMax(std::abs(left), std::abs(right)));
    return std::abs(left - right) <= 4 * std::numeric_limits<double>::epsilon() * scale;
}

class ExpressionParser {
public:
    explicit ExpressionParser(const QString& text) : m_text(text) {}

    bool parse(double* result)
    {
        if (!result)
            return false;
        m_pos = 0;
        double value = 0.0;
        if (!parseAddSub(value))
            return false;
        skipSpaces();
        if (m_pos != m_text.size() || !isFiniteNumber(value))
            return false;
        *result = value;
        return true;
    }

private:
    // Bound nested parentheses and right-associative powers independently of input length.
    // zh_CN: 限制括号和右结合幂运算的嵌套深度，避免长输入耗尽调用栈。
    static constexpr int kMaximumDepth = 128;

    bool parseAddSub(double& value, int depth = 0)
    {
        if (depth > kMaximumDepth || !parseMulDiv(value, depth))
            return false;
        while (true) {
            skipSpaces();
            if (match('+')) {
                double rhs = 0.0;
                if (!parseMulDiv(rhs, depth))
                    return false;
                value += rhs;
            } else if (match('-')) {
                double rhs = 0.0;
                if (!parseMulDiv(rhs, depth))
                    return false;
                value -= rhs;
            } else {
                return true;
            }
        }
    }

    bool parseMulDiv(double& value, int depth)
    {
        if (!parsePower(value, depth))
            return false;
        while (true) {
            skipSpaces();
            if (match('*')) {
                double rhs = 0.0;
                if (!parsePower(rhs, depth))
                    return false;
                value *= rhs;
            } else if (match('/')) {
                double rhs = 0.0;
                if (!parsePower(rhs, depth) || std::abs(rhs) <= kNumberEpsilon)
                    return false;
                value /= rhs;
            } else {
                return true;
            }
        }
    }

    bool parsePower(double& value, int depth)
    {
        if (depth > kMaximumDepth || !parseUnary(value, depth))
            return false;
        skipSpaces();
        if (!match('^'))
            return true;

        double exponent = 0.0;
        if (!parsePower(exponent, depth + 1))
            return false;
        value = std::pow(value, exponent);
        return isFiniteNumber(value);
    }

    bool parseUnary(double& value, int depth)
    {
        bool negative = false;
        while (true) {
            skipSpaces();
            if (match('+'))
                continue;
            if (match('-'))
                negative = !negative;
            else
                break;
        }
        if (!parsePrimary(value, depth))
            return false;
        if (negative)
            value = -value;
        return true;
    }

    bool parsePrimary(double& value, int depth)
    {
        skipSpaces();
        if (match('(')) {
            if (!parseAddSub(value, depth + 1))
                return false;
            skipSpaces();
            return match(')');
        }
        return parseNumber(value);
    }

    bool parseNumber(double& value)
    {
        skipSpaces();
        const int start = m_pos;
        bool sawDigit = false;

        while (m_pos < m_text.size() && m_text.at(m_pos).isDigit()) {
            sawDigit = true;
            ++m_pos;
        }
        if (m_pos < m_text.size() && m_text.at(m_pos) == '.') {
            ++m_pos;
            while (m_pos < m_text.size() && m_text.at(m_pos).isDigit()) {
                sawDigit = true;
                ++m_pos;
            }
        }
        if (!sawDigit)
            return false;

        if (m_pos < m_text.size() && (m_text.at(m_pos) == 'e' || m_text.at(m_pos) == 'E')) {
            const int exponentStart = m_pos;
            ++m_pos;
            if (m_pos < m_text.size() && (m_text.at(m_pos) == '+' || m_text.at(m_pos) == '-'))
                ++m_pos;
            bool sawExponentDigit = false;
            while (m_pos < m_text.size() && m_text.at(m_pos).isDigit()) {
                sawExponentDigit = true;
                ++m_pos;
            }
            if (!sawExponentDigit)
                m_pos = exponentStart;
        }

        bool ok = false;
        value = QLocale::c().toDouble(m_text.mid(start, m_pos - start), &ok);
        return ok && isFiniteNumber(value);
    }

    void skipSpaces()
    {
        while (m_pos < m_text.size() && m_text.at(m_pos).isSpace())
            ++m_pos;
    }

    bool match(QChar value)
    {
        if (m_pos >= m_text.size() || m_text.at(m_pos) != value)
            return false;
        ++m_pos;
        return true;
    }

    QString m_text;
    int m_pos = 0;
};

class NumberBoxInputValidator final : public QValidator {
public:
    explicit NumberBoxInputValidator(const NumberBox* owner) : m_owner(owner) {}

    State validate(QString& input, int& pos) const override
    {
        Q_UNUSED(pos);
        if (input.isEmpty())
            return Acceptable;

        const auto isAsciiDigit = [](QChar c) { return c >= QLatin1Char('0') && c <= QLatin1Char('9'); };
        if (m_owner && m_owner->acceptsExpression()) {
            for (const QChar c : input) {
                const bool allowed = isAsciiDigit(c) || c == QLatin1Char('.') || c == QLatin1Char('e')
                    || c == QLatin1Char('E') || c == QLatin1Char('+') || c == QLatin1Char('-') || c == QLatin1Char('*')
                    || c == QLatin1Char('/') || c == QLatin1Char('^') || c == QLatin1Char('(') || c == QLatin1Char(')')
                    || c == QLatin1Char(' ');
                if (!allowed)
                    return Invalid;
            }
            return Acceptable;
        }

        int i = 0;
        const int n = input.size();
        if (i < n && (input.at(i) == QLatin1Char('+') || input.at(i) == QLatin1Char('-')))
            ++i;

        bool sawDigit = false;
        while (i < n && isAsciiDigit(input.at(i))) {
            sawDigit = true;
            ++i;
        }
        if (i < n && input.at(i) == QLatin1Char('.')) {
            ++i;
            while (i < n && isAsciiDigit(input.at(i))) {
                sawDigit = true;
                ++i;
            }
        }

        if (i < n) {
            if (!sawDigit || (input.at(i) != QLatin1Char('e') && input.at(i) != QLatin1Char('E')))
                return Invalid;
            ++i;
            if (i < n && (input.at(i) == QLatin1Char('+') || input.at(i) == QLatin1Char('-')))
                ++i;
            const int exponentStart = i;
            while (i < n && isAsciiDigit(input.at(i)))
                ++i;
            if (i != n)
                return Invalid;
            if (i == exponentStart)
                return Intermediate;
        }
        if (!sawDigit)
            return Intermediate;
        bool ok = false;
        const double parsed = QLocale::c().toDouble(input, &ok);
        return ok && isFiniteNumber(parsed) ? Acceptable : Intermediate;
    }

private:
    const NumberBox* m_owner = nullptr;
};

} // namespace

NumberBox::~NumberBox()
{
    disconnect(m_validatorDestroyed);
    if (m_numericValidator && validator() == m_numericValidator.get())
        QLineEdit::setValidator(nullptr);
}

NumberBox::NumberBox(QWidget* parent)
    : LineEdit(parent), m_value(std::numeric_limits<double>::quiet_NaN()),
      m_minimum(-std::numeric_limits<double>::infinity()), m_maximum(std::numeric_limits<double>::infinity())
{
    detail::ensureNumberBoxAccessibilityFactory();
    setAttribute(Qt::WA_Hover);
    syncAutoHeight();

    initializeSpinnerButtons();
    updateTextMarginsForChrome();
    updateSpinnerState();

    connect(this, &QLineEdit::editingFinished, this, [this]() { commitInput(); });
}

void NumberBox::setValue(double value)
{
    const QPointer<NumberBox> guard(this);
    cancelScrub();
    if (!guard)
        return;
    setValueInternal(value, true, false);
}

void NumberBox::setEmptyAllowed(bool allowed)
{
    if (m_emptyAllowed == allowed || (!allowed && !isFiniteNumber(normalizedStepStart())))
        return;
    m_emptyAllowed = allowed;
    const QPointer<NumberBox> guard(this);
    if (!allowed && !isFiniteNumber(m_value))
        setValueInternal(0.0, true, false);
    if (guard && m_emptyAllowed == allowed)
        emit emptyAllowedChanged(allowed);
}

void NumberBox::setMinimum(double minimum)
{
    if (isNan(minimum) || numbersEqual(m_minimum, minimum))
        return;
    setRange(minimum, m_maximum);
}

void NumberBox::setMaximum(double maximum)
{
    if (isNan(maximum) || numbersEqual(m_maximum, maximum))
        return;
    setRange(m_minimum, maximum);
}

void NumberBox::setRange(double minimum, double maximum)
{
    if (isNan(minimum) || isNan(maximum))
        return;
    if (maximum < minimum)
        maximum = minimum;

    if (!m_emptyAllowed
        && (minimum == std::numeric_limits<double>::infinity() || maximum == -std::numeric_limits<double>::infinity()))
        return;

    const double oldMinimum = m_minimum;
    const double oldMaximum = m_maximum;
    m_minimum = minimum;
    m_maximum = maximum;

    const QPointer<NumberBox> guard(this);
    const bool valueChangedNow = !isNan(m_value) && setValueInternal(m_value, true, false);
    if (!guard || !numbersEqual(m_minimum, minimum) || !numbersEqual(m_maximum, maximum))
        return;
    const bool minimumChangedNow = !numbersEqual(oldMinimum, m_minimum);
    const bool maximumChangedNow = !numbersEqual(oldMaximum, m_maximum);

    if (!minimumChangedNow && !maximumChangedNow && !valueChangedNow)
        return;
    updateSpinnerState();
    if (!guard)
        return;
    if (!valueChangedNow) {
        accessibility::detail::notifyValueAccessibilityValue(this, isNan(m_value) ? QVariant() : QVariant(m_value));
        if (!guard)
            return;
    }
    if (minimumChangedNow)
        emit minimumChanged(m_minimum);
    if (!guard || !numbersEqual(m_minimum, minimum) || !numbersEqual(m_maximum, maximum))
        return;
    if (maximumChangedNow)
        emit maximumChanged(m_maximum);
}

void NumberBox::setSmallChange(double change)
{
    if (!(change > 0.0) || !isFiniteNumber(change) || numbersEqual(m_smallChange, change))
        return;
    m_smallChange = change;
    const QPointer<NumberBox> guard(this);
    accessibility::detail::notifyValueAccessibilityValue(this, isNan(m_value) ? QVariant() : QVariant(m_value));
    if (!guard || !numbersEqual(m_smallChange, change))
        return;
    emit smallChangeChanged(m_smallChange);
}

void NumberBox::setLargeChange(double change)
{
    if (!(change > 0.0) || !isFiniteNumber(change) || numbersEqual(m_largeChange, change))
        return;
    m_largeChange = change;
    emit largeChangeChanged(m_largeChange);
}

void NumberBox::setHeader(const QString& header)
{
    if (m_header == header)
        return;
    m_header = header;
    syncAutoHeight();
    updateTrailingContentGeometry();
    update();
    const QPointer<NumberBox> guard(this);
    accessibility::detail::notifyValueAccessibilityText(this, QAccessible::NameChanged);
    if (guard)
        emit headerChanged();
}

void NumberBox::setAcceptsExpression(bool accepts)
{
    if (m_acceptsExpression == accepts)
        return;
    m_acceptsExpression = accepts;
    emit acceptsExpressionChanged(m_acceptsExpression);
}

void NumberBox::setNumericInputOnly(bool numericOnly)
{
    const bool changed = m_numericInputOnly != numericOnly;
    m_numericInputOnly = numericOnly;
    const QValidator* current = validator();
    setValidator(current == m_numericValidator.get() ? nullptr : current);
    if (changed)
        emit numericInputOnlyChanged(numericOnly);
}

void NumberBox::setValidator(const QValidator* custom)
{
    disconnect(m_validatorDestroyed);
    if (m_numericInputOnly && !custom) {
        if (!m_numericValidator)
            m_numericValidator = std::make_unique<NumberBoxInputValidator>(this);
        custom = m_numericValidator.get();
    } else if (m_numericInputOnly && custom != m_numericValidator.get()) {
        m_validatorDestroyed = connect(custom, &QObject::destroyed, this, [this]() {
            if (!validator())
                setValidator(nullptr);
        });
    }
    QLineEdit::setValidator(custom);
}

void NumberBox::setSpinButtonPlacementMode(SpinButtonPlacementMode mode)
{
    if (m_spinButtonPlacementMode == mode)
        return;
    if (mode == SpinButtonPlacementMode::Split) {
        m_alignmentBeforeSplit = alignment();
        setAlignment(Qt::AlignCenter);
    } else if (m_spinButtonPlacementMode == SpinButtonPlacementMode::Split && alignment() == Qt::AlignCenter) {
        setAlignment(m_alignmentBeforeSplit);
    }
    m_spinButtonPlacementMode = mode;
    updateSpinButtonIcons();
    updateSpinnerState();
    updateTextMarginsForChrome();
    update();
    emit spinButtonPlacementModeChanged(m_spinButtonPlacementMode);
}

void NumberBox::setSpinButtonSize(const QSize& size)
{
    if (size.width() <= 0 || size.height() <= 0 || m_spinButtonSize == size)
        return;
    m_spinButtonSize = size;
    updateTextMarginsForChrome();
    updateChildGeometry();
    update();
    emit spinButtonSizeChanged(m_spinButtonSize);
}

void NumberBox::setInlineSpinButtonSize(const QSize& size)
{
    if (size.width() <= 0 || size.height() <= 0 || m_inlineSpinButtonSize == size)
        return;
    m_inlineSpinButtonSize = size;
    updateTextMarginsForChrome();
    updateChildGeometry();
    update();
    emit inlineSpinButtonSizeChanged(m_inlineSpinButtonSize);
}

void NumberBox::setSpinButtonRightMargin(int margin)
{
    const int normalized = qMax(0, margin);
    if (m_spinButtonRightMargin == normalized)
        return;
    m_spinButtonRightMargin = normalized;
    updateTextMarginsForChrome();
    updateChildGeometry();
    update();
    emit spinButtonRightMarginChanged(m_spinButtonRightMargin);
}

void NumberBox::setCompactSpinButtonReservedWidth(int width)
{
    const int normalized = qMax(0, width);
    if (m_compactSpinButtonReservedWidth == normalized)
        return;
    m_compactSpinButtonReservedWidth = normalized;
    updateTextMarginsForChrome();
    update();
    emit compactSpinButtonReservedWidthChanged(m_compactSpinButtonReservedWidth);
}

void NumberBox::setSpinButtonSpacing(int spacing)
{
    const int normalized = qMax(0, spacing);
    if (m_spinButtonSpacing == normalized)
        return;
    m_spinButtonSpacing = normalized;
    updateTextMarginsForChrome();
    updateChildGeometry();
    update();
    emit spinButtonSpacingChanged(m_spinButtonSpacing);
}

void NumberBox::setSpinButtonTextGap(int gap)
{
    const int normalized = qMax(0, gap);
    if (m_spinButtonTextGap == normalized)
        return;
    m_spinButtonTextGap = normalized;
    updateTextMarginsForChrome();
    update();
    emit spinButtonTextGapChanged(m_spinButtonTextGap);
}

void NumberBox::setSpinButtonIconSize(int size)
{
    if (size <= 0 || m_spinButtonIconSize == size)
        return;
    m_spinButtonIconSize = size;
    updateSpinButtonIcons();
    update();
    emit spinButtonIconSizeChanged(m_spinButtonIconSize);
}

void NumberBox::setDisplayPrecision(int precision)
{
    const int normalized = qMax(-1, precision);
    if (m_displayPrecision == normalized)
        return;
    m_displayPrecision = normalized;
    const QPointer<NumberBox> guard(this);
    if (!isNan(m_value))
        setFormattedText(formatValue(m_value));
    if (guard && m_displayPrecision == normalized)
        emit displayPrecisionChanged(m_displayPrecision);
}

void NumberBox::setFormatStep(double step)
{
    const double normalized = (step > 0.0 && isFiniteNumber(step)) ? step : 0.0;
    if (numbersEqual(m_formatStep, normalized))
        return;
    m_formatStep = normalized;
    const QPointer<NumberBox> guard(this);
    if (!isNan(m_value))
        setValueInternal(m_value, true, false);
    if (guard && numbersEqual(m_formatStep, normalized))
        emit formatStepChanged(m_formatStep);
}

void NumberBox::setScrubbingEnabled(bool enabled)
{
    if (m_scrubbingEnabled == enabled)
        return;
    m_scrubbingEnabled = enabled;
    const QPointer<NumberBox> guard(this);
    if (!enabled)
        cancelScrub();
    if (!guard)
        return;
    setMouseTracking(enabled);
    updateTextMarginsForChrome();
    if (underMouse())
        updatePointerCursor(mapFromGlobal(QCursor::pos()));
    else
        updateWidgetCursor(m_pointerCursor, this);
    update();
    emit scrubbingEnabledChanged(enabled);
}

void NumberBox::setScrubSensitivity(double sensitivity)
{
    if (!std::isfinite(sensitivity) || sensitivity <= 0 || numbersEqual(m_scrubSensitivity, sensitivity))
        return;
    m_scrubSensitivity = sensitivity;
    emit scrubSensitivityChanged(sensitivity);
}

QRect NumberBox::scrubHandleRect() const
{
    if (!m_scrubbingEnabled)
        return {};
    const QRect input = inputRect();
    const int margin = qMin(4, qMax(0, (input.height() - 1) / 2));
    QRect handle(4, input.top() + margin, 24, qMax(0, input.height() - 2 * margin));
    if (m_spinButtonPlacementMode == SpinButtonPlacementMode::Split) {
        handle.translate(m_spinButtonRightMargin + m_inlineSpinButtonSize.width(), 0);
        return QStyle::visualRect(layoutDirection(), input, handle);
    }
    return handle;
}

void NumberBox::cancelScrub()
{
    finishScrub(true);
}

void NumberBox::finishScrub(bool canceled, bool overHandle)
{
    if (!m_scrubbing)
        return;
    m_scrubbing = false;
    const double initial = m_scrubInitialValue;
    const QString initialText = m_scrubInitialText;
    const QPointer<NumberBox> guard(this);
    if (canceled) {
        if (!m_emptyAllowed && !isFiniteNumber(initial))
            setValueInternal(0.0, true, false);
        else
            setValueInternal(initial, false, true);
        if (!guard)
            return;
        if (numbersEqual(m_value, normalizeValue(initial)))
            setFormattedText(initialText);
        if (!guard)
            return;
    }
    if (!overHandle)
        updateWidgetCursor(m_pointerCursor, this);
    update();
    const double finalValue = m_value;
    emit scrubbingChanged(false);
    if (guard)
        emit scrubFinished(initial, finalValue, canceled);
}

void NumberBox::updatePointerCursor(const QPoint& position)
{
    if (m_scrubbing || (isEnabled() && !isReadOnly() && scrubHandleRect().contains(position))) {
        updateWidgetCursor(m_pointerCursor, this, Qt::SizeHorCursor);
        return;
    }
    // Qt resolves the native cursor on the nearest enabled ancestor of a disabled button.
    for (const auto* button : {m_spinUpButton, m_spinDownButton}) {
        if (button && !button->isHidden() && !button->isEnabled() && button->geometry().contains(position)
            && isEnabled()) {
            updateWidgetCursor(m_pointerCursor, this, Qt::ArrowCursor);
            return;
        }
    }
    updateWidgetCursor(m_pointerCursor, this);
}

bool NumberBox::event(QEvent* event)
{
    // QLineEdit's nonvirtual setter can also be called through a base pointer.
    // zh_CN: 通过基类指针也可调用 QLineEdit 的非虚 setter，在处理下一次输入前恢复过滤。
    if (m_numericInputOnly && !validator())
        setValidator(nullptr);
    if (event && ::compatibility::detail::interruptsPointerGesture(event->type())) {
        const QPointer<NumberBox> guard(this);
        cancelScrub();
        if (!guard)
            return true;
        updateWidgetCursor(m_pointerCursor, this);
    }
    if (event && (event->type() == QEvent::HoverMove || event->type() == QEvent::HoverEnter))
        updatePointerCursor(fluentHoverPos(static_cast<QHoverEvent*>(event)));
    return LineEdit::event(event);
}

QSize NumberBox::sizeHint() const
{
    QSize hint = LineEdit::sizeHint();
    hint.setHeight(totalPreferredHeight());
    hint.setWidth(qMax(hint.width(), kMinimumWidth));
    return hint;
}

QSize NumberBox::minimumSizeHint() const
{
    QSize hint = sizeHint();
    hint.setWidth(qMax(hint.width(), kMinimumWidth));
    return hint;
}

void NumberBox::onThemeUpdated()
{
    LineEdit::onThemeUpdated();
    if (m_spinUpButton)
        m_spinUpButton->onThemeUpdated();
    if (m_spinDownButton)
        m_spinDownButton->onThemeUpdated();
    update();
}

void NumberBox::paintEvent(QPaintEvent* event)
{
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (inputTop() > 0)
            paintHeader(painter);
    }
    LineEdit::paintEvent(event);
    const QRect handle = scrubHandleRect();
    if (!handle.isEmpty()) {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto& colors = themeColorsRef();
        painter.setPen(QPen(isEnabled() && !isReadOnly() ? colors.textSecondary : colors.textDisabled, 1.5));
        // Center on the full extent; QRect's integer center biases even-sized handles up/left.
        // zh_CN: 按完整尺寸居中，避免 QRect 整数中心使偶数尺寸的手柄偏向左上。
        painter.setClipRect(handle);
        const QPointF center = QRectF(handle).center();
        painter.drawLine(center + QPointF(-6, 0), center + QPointF(6, 0));
        painter.drawLine(center + QPointF(-6, 0), center + QPointF(-3, -3));
        painter.drawLine(center + QPointF(-6, 0), center + QPointF(-3, 3));
        painter.drawLine(center + QPointF(6, 0), center + QPointF(3, -3));
        painter.drawLine(center + QPointF(6, 0), center + QPointF(3, 3));
    }
}

void NumberBox::paintFrame(QPainter& painter)
{
    LineEdit::paintInputFrame(painter, QRectF(inputRect()), m_focused, m_hovered || m_spinnerHovered,
        m_pressed || m_spinnerPressed);
}

void NumberBox::focusInEvent(QFocusEvent* event)
{
    m_focused = true;
    LineEdit::focusInEvent(event);
    update();
}

void NumberBox::focusOutEvent(QFocusEvent* event)
{
    const QPointer<NumberBox> guard(this);
    const bool canceled = m_scrubbing;
    cancelScrub();
    if (!guard)
        return;
    if (!canceled)
        commitInput();
    else if (!m_emptyAllowed && text() != formatValue(m_value))
        setFormattedText(formatValue(m_value));
    if (!guard)
        return;
    m_focused = false;
    LineEdit::focusOutEvent(event);
    if (guard)
        update();
}

void NumberBox::enterEvent(FluentEnterEvent* event)
{
    m_hovered = true;
    LineEdit::enterEvent(event);
    update();
}

void NumberBox::leaveEvent(QEvent* event)
{
    m_hovered = false;
    if (!m_scrubbing)
        updateWidgetCursor(m_pointerCursor, this);
    LineEdit::leaveEvent(event);
    update();
}

bool NumberBox::tryBeginScrub(QMouseEvent* event)
{
    if (!event || event->button() != Qt::LeftButton || !isEnabled() || isReadOnly()
        || !scrubHandleRect().contains(event->pos()))
        return false;
    const QPointer<NumberBox> guard(this);
    setFocus(Qt::MouseFocusReason);
    if (!guard)
        return true;
    m_scrubInitialValue = m_value;
    m_scrubInitialText = text();
    m_scrubBase = std::isfinite(m_value) ? m_value : normalizedStepStart();
    m_scrubStart = fluentMouseGlobalPos(event);
    m_scrubbing = true;
    event->accept();
    updateWidgetCursor(m_pointerCursor, this, Qt::SizeHorCursor);
    if (!guard || !m_scrubbing)
        return true;
    emit scrubbingChanged(true);
    if (guard && m_scrubbing)
        emit scrubStarted(m_scrubInitialValue);
    return true;
}

void NumberBox::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (!tryBeginScrub(event))
        LineEdit::mouseDoubleClickEvent(event);
}

void NumberBox::mousePressEvent(QMouseEvent* event)
{
    if (tryBeginScrub(event))
        return;
    if (event && event->button() == Qt::LeftButton && isEnabled() && !isReadOnly()) {
        m_pressed = inputRect().contains(event->pos());
        update();
    }
    LineEdit::mousePressEvent(event);
}

void NumberBox::mouseMoveEvent(QMouseEvent* event)
{
    if (m_scrubbing) {
        const QPoint position = fluentMouseGlobalPos(event);
        double factor = event->modifiers().testFlag(Qt::ShiftModifier) ? 0.1 : 1.0;
        if (event->modifiers().testFlag(Qt::ControlModifier))
            factor *= 10.0;
        const double limit = std::numeric_limits<double>::max();
        const double lower = qMax(-limit, m_minimum), upper = qMin(limit, m_maximum);
        const double distance = double(position.x()) - double(m_scrubStart.x());
        m_scrubBase = qBound(lower, m_scrubBase + distance * m_scrubSensitivity * factor, upper);
        m_scrubStart = position;
        event->accept();
        setValueInternal(m_scrubBase, true, false);
        return;
    }
    updatePointerCursor(event->pos());
    LineEdit::mouseMoveEvent(event);
}

void NumberBox::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_scrubbing && event->button() == Qt::LeftButton) {
        event->accept();
        finishScrub(false, scrubHandleRect().contains(event->pos()));
        return;
    }
    if (m_pressed) {
        m_pressed = false;
        update();
    }
    LineEdit::mouseReleaseEvent(event);
}

void NumberBox::keyPressEvent(QKeyEvent* event)
{
    if (!event) {
        LineEdit::keyPressEvent(event);
        return;
    }

    switch (event->key()) {
    case Qt::Key_Escape:
        if (m_scrubbing) {
            event->accept();
            cancelScrub();
            return;
        }
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        commitInput();
        event->accept();
        return;
    case Qt::Key_Up:
        stepBy(m_smallChange);
        event->accept();
        return;
    case Qt::Key_Down:
        stepBy(-m_smallChange);
        event->accept();
        return;
    case Qt::Key_PageUp:
        stepBy(m_largeChange);
        event->accept();
        return;
    case Qt::Key_PageDown:
        stepBy(-m_largeChange);
        event->accept();
        return;
    default:
        break;
    }
    LineEdit::keyPressEvent(event);
}

void NumberBox::changeEvent(QEvent* event)
{
    LineEdit::changeEvent(event);
    if (!event)
        return;
    if (event->type() == QEvent::LayoutDirectionChange)
        updateTextMarginsForChrome();
    if (event->type() == QEvent::EnabledChange || event->type() == QEvent::ReadOnlyChange) {
        const QPointer<NumberBox> guard(this);
        if (!isEnabled() || isReadOnly())
            cancelScrub();
        if (!guard)
            return;
        updateSpinnerState();
        update();
        QAccessible::State changed;
        changed.disabled = true;
        changed.readOnly = true;
        changed.editable = true;
        accessibility::detail::notifyValueAccessibilityState(this, changed);
    }
}

bool NumberBox::eventFilter(QObject* watched, QEvent* event)
{
    if ((watched == m_spinUpButton || watched == m_spinDownButton) && event) {
        switch (event->type()) {
        case QEvent::Enter:
            m_spinnerHovered = true;
            break;
        case QEvent::Leave:
            m_spinnerHovered = (m_spinUpButton && m_spinUpButton->underMouse())
                || (m_spinDownButton && m_spinDownButton->underMouse());
            break;
        case QEvent::MouseButtonPress:
            m_spinnerPressed = true;
            break;
        case QEvent::MouseButtonRelease:
            m_spinnerPressed = false;
            setFocus(Qt::MouseFocusReason);
            break;
        default:
            return LineEdit::eventFilter(watched, event);
        }
        update();
    }
    return LineEdit::eventFilter(watched, event);
}

QRect NumberBox::inputRect() const
{
    const int top = inputTop();
    return QRect(0, top, width(), height() - top);
}

QRect NumberBox::trailingContentBounds() const
{
    return inputRect();
}

void NumberBox::trailingContentGeometryChanged()
{
    syncAutoHeight();
    updateChildGeometry();
}

void NumberBox::syncAutoHeight()
{
    const int preferred = totalPreferredHeight();
    if (m_preferredHeight == preferred)
        return;
    const bool followedHint = !m_preferredHeight
        || height() == qBound(minimumHeight(), m_preferredHeight, maximumHeight());
    m_preferredHeight = preferred;
    const int target = qBound(minimumHeight(), preferred, maximumHeight());
    if (followedHint && height() != target) {
        // Keep Qt's first-show width calculation when only the preferred height changed.
        // zh_CN: 仅调整首选高度时，保留 Qt 首次显示时的自动宽度计算。
        const bool explicitlyResized = testAttribute(Qt::WA_Resized);
        resize(width(), target);
        if (!explicitlyResized)
            setAttribute(Qt::WA_Resized, false);
    }
}

QMargins NumberBox::effectiveContentMargins(const QRect& bounds) const
{
    const QRect input = inputRect();
    QMargins margins = contentMargins();
    const int available = qMax(0,
        input.height() - ::compatibility::detail::singleLineEditMinimumTextHeight(fontMetrics()));
    const qint64 requested = qint64(margins.top()) + margins.bottom();
    if (requested > available) {
        margins.setTop(int(qint64(margins.top()) * available / requested));
        margins.setBottom(available - margins.top());
    }
    // The editor spans the widget; the suffix is laid out inside the input row.
    // zh_CN: 编辑器覆盖整个控件，后缀仅在输入行内布局。
    margins.setTop(margins.top() + input.top() - bounds.top());
    return margins;
}

int NumberBox::inputTop() const
{
    const int header = kHeaderHeight + kHeaderGap;
    return !m_header.isEmpty()
            && height() - header >= ::compatibility::detail::singleLineEditMinimumTextHeight(fontMetrics())
        ? header
        : 0;
}

int NumberBox::totalPreferredHeight() const
{
    return (m_header.isEmpty() ? 0 : kHeaderHeight + kHeaderGap)
        + qMax(::fluent::detail::standardControlHeight(fontMetrics()),
            trailingContentSizeHint().height() + 2 * ::Spacing::Padding::TextFieldVertical);
}

void NumberBox::initializeSpinnerButtons()
{
    m_spinUpButton = new ::fluent::basicinput::RepeatButton(this);
    m_spinDownButton = new ::fluent::basicinput::RepeatButton(this);

    auto configureButton = [this](::fluent::basicinput::RepeatButton* button, const QString& objectName) {
        button->setObjectName(objectName);
        button->setCursor(Qt::ArrowCursor);
        button->setFluentLayout(::fluent::basicinput::Button::IconOnly);
        button->setFluentSize(::fluent::basicinput::Button::Small);
        button->setFocusPolicy(Qt::NoFocus);
        button->setFixedSize(m_spinButtonSize);
        button->installEventFilter(this);
        button->hide();
    };

    configureButton(m_spinUpButton, QStringLiteral("NumberBoxSpinUpButton"));
    configureButton(m_spinDownButton, QStringLiteral("NumberBoxSpinDownButton"));
    updateSpinButtonIcons();
    m_spinUpButton->setAccessibleName(tr("Increase value"));
    m_spinDownButton->setAccessibleName(tr("Decrease value"));

    connect(m_spinUpButton, &::fluent::basicinput::RepeatButton::clicked, this, [this]() {
        setFocus(Qt::MouseFocusReason);
        stepBy(m_smallChange);
    });
    connect(m_spinDownButton, &::fluent::basicinput::RepeatButton::clicked, this, [this]() {
        setFocus(Qt::MouseFocusReason);
        stepBy(-m_smallChange);
    });

    updateChildGeometry();
}

void NumberBox::updateSpinButtonIcons()
{
    const bool split = m_spinButtonPlacementMode == SpinButtonPlacementMode::Split;
    const auto style = split ? ::fluent::basicinput::Button::Subtle : ::fluent::basicinput::Button::Standard;
    m_spinUpButton->setFluentStyle(style);
    m_spinDownButton->setFluentStyle(style);
    m_spinUpButton->setIconGlyph(
        split ? Typography::Icons::glyph(QStringLiteral("ic_fluent_add_20_regular")) : Typography::Icons::ChevronUp,
        m_spinButtonIconSize, Typography::FontFamily::FluentIcons);
    m_spinDownButton->setIconGlyph(split
            ? Typography::Icons::glyph(QStringLiteral("ic_fluent_subtract_20_regular"))
            : Typography::Icons::ChevronDown,
        m_spinButtonIconSize, Typography::FontFamily::FluentIcons);
}

void NumberBox::updateChildGeometry()
{
    if (!m_spinUpButton || !m_spinDownButton)
        return;
    const QRect input = inputRect();

    const bool split = m_spinButtonPlacementMode == SpinButtonPlacementMode::Split;
    if (split || m_spinButtonPlacementMode == SpinButtonPlacementMode::Inline) {
        const QSize buttonSize(m_inlineSpinButtonSize.width(),
            qMin(m_inlineSpinButtonSize.height(), qMax(0, input.height() - 2)));
        const int y = input.top() + qMax(0, (input.height() - buttonSize.height()) / 2);
        const int upX = input.right() - m_spinButtonRightMargin - buttonSize.width() + 1;
        const int downX =
            split ? input.left() + m_spinButtonRightMargin : upX - m_spinButtonSpacing - buttonSize.width();
        const QRect up(QPoint(upX, y), buttonSize);
        const QRect down(QPoint(downX, y), buttonSize);
        m_spinUpButton->setFixedSize(up.size());
        m_spinDownButton->setFixedSize(down.size());
        m_spinUpButton->move(split ? QStyle::visualRect(layoutDirection(), input, up).topLeft() : up.topLeft());
        m_spinDownButton->move(split ? QStyle::visualRect(layoutDirection(), input, down).topLeft() : down.topLeft());
    } else {
        const QSize buttonSize(m_spinButtonSize.width(),
            qMin(m_spinButtonSize.height(), qMax(0, (input.height() - 2) / 2)));
        m_spinUpButton->setFixedSize(buttonSize);
        m_spinDownButton->setFixedSize(buttonSize);
        const int stackHeight = buttonSize.height() * 2;
        const int y = input.top() + qMax(0, (input.height() - stackHeight) / 2);
        const int x = input.right() - m_spinButtonRightMargin - compactExpandedSpinnerWidth() + 1;
        m_spinUpButton->move(x, y);
        m_spinDownButton->move(x, y + buttonSize.height());
    }

    if (underMouse())
        updatePointerCursor(mapFromGlobal(QCursor::pos()));
}

void NumberBox::updateSpinnerState()
{
    const bool spinnerMode = m_spinButtonPlacementMode != SpinButtonPlacementMode::Hidden;
    setClearButtonEnabled(!spinnerMode);

    const bool visible = hasSpinnerButtonsVisible();
    const bool enabled = visible && isEnabled() && !isReadOnly();
    const bool atMinimum = !isNan(m_value) && (m_value <= m_minimum || numbersEqual(m_value, m_minimum));
    const bool atMaximum = !isNan(m_value) && (m_value >= m_maximum || numbersEqual(m_value, m_maximum));
    if (m_spinUpButton) {
        m_spinUpButton->setVisible(visible);
        m_spinUpButton->setEnabled(enabled && !atMaximum);
    }
    if (m_spinDownButton) {
        m_spinDownButton->setVisible(visible);
        m_spinDownButton->setEnabled(enabled && !atMinimum);
    }
    updateChildGeometry();
}

void NumberBox::updateTextMarginsForChrome()
{
    int leftMargin = m_scrubbingEnabled ? 24 : 0;
    int rightMargin = 0;
    const bool split = m_spinButtonPlacementMode == SpinButtonPlacementMode::Split;
    if (split) {
        const int reserved = m_spinButtonRightMargin + m_inlineSpinButtonSize.width() + m_spinButtonTextGap;
        leftMargin += reserved;
        rightMargin += reserved;
    } else if (m_spinButtonPlacementMode == SpinButtonPlacementMode::Inline) {
        rightMargin += m_spinButtonRightMargin + inlineSpinnerWidth() + m_spinButtonTextGap;
    } else if (m_spinButtonPlacementMode == SpinButtonPlacementMode::Compact) {
        rightMargin += m_spinButtonRightMargin + compactExpandedSpinnerWidth() + m_spinButtonTextGap;
    }

    if (!split && layoutDirection() == Qt::RightToLeft)
        qSwap(leftMargin, rightMargin);
    const QMargins reserved(leftMargin, 0, rightMargin, 0);
    const QMargins margins = contentMargins() + (reserved - m_spinAndScrubMargins);
    m_spinAndScrubMargins = reserved;
    setContentMargins(margins);
}

void NumberBox::commitInput()
{
    if (!isModified() && text() == formatValue(m_value))
        return;
    const QString trimmed = text().trimmed();
    if (trimmed.isEmpty()) {
        setInvalidValueFromText();
        return;
    }

    double parsed = 0.0;
    if (!parseInputText(trimmed, &parsed)) {
        setInvalidValueFromText();
        return;
    }

    setValueInternal(parsed, true, false);
}

void NumberBox::setInvalidValueFromText()
{
    setValueInternal(std::numeric_limits<double>::quiet_NaN(), false, true);
}

void NumberBox::stepBy(double delta)
{
    if (!isEnabled() || isReadOnly())
        return;
    const double base = isNan(m_value) ? normalizedStepStart() : m_value;
    setValueInternal(base + delta, true, false);
}

double NumberBox::normalizedStepStart() const
{
    if (m_minimum <= 0.0 && m_maximum >= 0.0)
        return 0.0;
    if (m_minimum > 0.0)
        return m_minimum;
    if (m_maximum < 0.0)
        return m_maximum;
    return 0.0;
}

double NumberBox::normalizeValue(double value) const
{
    if (isNan(value) || !isFiniteNumber(value))
        return std::numeric_limits<double>::quiet_NaN();
    value = applyFormatStep(value);
    if (value < m_minimum)
        value = m_minimum;
    if (value > m_maximum)
        value = m_maximum;
    return value;
}

double NumberBox::applyFormatStep(double value) const
{
    if (!(m_formatStep > 0.0) || !isFiniteNumber(m_formatStep))
        return value;
    return std::floor(value / m_formatStep + 0.5 + kNumberEpsilon) * m_formatStep;
}

QString NumberBox::formatValue(double value) const
{
    if (isNan(value))
        return QString();
    if (m_displayPrecision >= 0)
        return QLocale::c().toString(value, 'f', m_displayPrecision);
    return QString::number(value, 'g', 15);
}

bool NumberBox::parseInputText(const QString& input, double* result) const
{
    if (!result)
        return false;
    if (m_acceptsExpression) {
        ExpressionParser parser(input);
        return parser.parse(result);
    }

    bool ok = false;
    const double parsed = QLocale::c().toDouble(input, &ok);
    if (!ok || !isFiniteNumber(parsed))
        return false;
    *result = parsed;
    return true;
}

void NumberBox::setFormattedText(const QString& value)
{
    const QString oldText = text();
    const int oldCursor = cursorPosition();
    const bool hadSelection = hasSelectedText();
    const bool blocked = signalsBlocked();
    // Finish Qt's text mutation before user callbacks can destroy its line control.
    // zh_CN: 先完成 Qt 文本赋值，再通知外部回调，避免回调销毁仍在执行的 line control。
    {
        const QSignalBlocker blocker(this);
        QLineEdit::setText(value);
    }
    if (blocked)
        return;

    const QPointer<NumberBox> guard(this);
    const QString updatedText = text();
    const int updatedCursor = cursorPosition();
    if (const QValidator* inputValidator = oldText != updatedText ? validator() : nullptr) {
        QString validatedText = updatedText;
        int validatedCursor = updatedCursor;
        if (inputValidator->validate(validatedText, validatedCursor) == QValidator::Invalid)
            emit inputRejected();
        if (!guard || text() != updatedText)
            return;
    }
    if (oldText != updatedText)
        emit textChanged(updatedText);
    if (!guard || text() != updatedText)
        return;
    if (hadSelection && !hasSelectedText())
        emit selectionChanged();
    if (!guard || text() != updatedText || cursorPosition() != updatedCursor)
        return;
    if (oldCursor != updatedCursor)
        emit cursorPositionChanged(oldCursor, updatedCursor);
}

bool NumberBox::setValueInternal(double value, bool updateText, bool keepUserTextWhenNaN)
{
    double normalized = normalizeValue(value);
    if (!m_emptyAllowed && !isFiniteNumber(normalized)) {
        normalized = qBound(m_minimum, isFiniteNumber(m_value) ? m_value : 0.0, m_maximum);
        updateText = true;
    }
    const bool wasInvalid = isNan(m_value);
    const bool changed = !numbersEqual(m_value, normalized);
    m_value = normalized;

    const QPointer<NumberBox> guard(this);
    const auto isCurrent = [&]() { return guard && numbersEqual(m_value, normalized); };
    if (updateText && !(keepUserTextWhenNaN && isNan(m_value)))
        setFormattedText(formatValue(m_value));
    // textChanged can destroy this control or commit another value synchronously.
    // zh_CN: textChanged 回调可能同步销毁控件或提交新值。
    if (!isCurrent())
        return changed;
    if (changed) {
        updateSpinnerState();
        if (!isCurrent())
            return changed;
        accessibility::detail::notifyValueAccessibilityValue(this, isNan(m_value) ? QVariant() : QVariant(m_value));
        if (!isCurrent())
            return changed;
        if (wasInvalid != isNan(m_value)) {
            QAccessible::State changedState;
            changedState.invalid = true;
            accessibility::detail::notifyValueAccessibilityState(this, changedState);
            if (!isCurrent())
                return changed;
        }
        emit valueChanged(m_value);
    }
    return changed;
}

void NumberBox::paintHeader(QPainter& painter)
{
    painter.setFont(themeFont(Typography::FontRole::Body).toQFont());
    const auto& colors = themeColorsRef();
    painter.setPen(isEnabled() ? colors.textPrimary : colors.textDisabled);
    const QRect headerRect(0, 0, width(), kHeaderHeight);
    painter.drawText(headerRect, Qt::AlignLeft | Qt::AlignVCenter,
        painter.fontMetrics().elidedText(m_header, Qt::ElideRight, headerRect.width()));
}

bool NumberBox::hasSpinnerButtonsVisible() const
{
    return m_spinButtonPlacementMode != SpinButtonPlacementMode::Hidden;
}

int NumberBox::inlineSpinnerWidth() const
{
    return m_inlineSpinButtonSize.width() * 2 + m_spinButtonSpacing;
}

int NumberBox::compactExpandedSpinnerWidth() const
{
    return m_spinButtonSize.width();
}

} // namespace fluent::textfields
