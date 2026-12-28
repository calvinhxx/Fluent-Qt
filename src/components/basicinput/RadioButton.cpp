#include "compatibility/InputEventCompat.h"
#include "components/foundation/private/FocusCue_p.h"
#include "RadioButton.h"
#include "private/SelectionButtonGeometry_p.h"
#include "compatibility/private/WidgetPlatformCompat_p.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "design/Typography.h"
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QStyle>

namespace fluent::basicinput {

RadioButton::RadioButton(const QString& text, QWidget* parent) : QRadioButton(text, parent)
{
    setAttribute(Qt::WA_LayoutUsesWidgetRect);
    setAttribute(Qt::WA_Hover);
    setCursor(Qt::ArrowCursor);
    ::compatibility::detail::disableNativeFocusRing(this);

    m_textFont = themeFont(Typography::FontRole::Body).toQFont();
    setFont(m_textFont);
    initAnimation();
}

RadioButton::RadioButton(QWidget* parent) : RadioButton("", parent) {}

void RadioButton::initAnimation()
{
    m_checkAnimation = new QPropertyAnimation(this, "checkProgress", this);
    m_checkAnimation->setDuration(themeAnimation().fast);
    m_checkAnimation->setEasingCurve(themeAnimation().decelerate);

    m_dotScaleAnimation = new QPropertyAnimation(this, "dotScale", this);
    m_dotScaleAnimation->setDuration(themeAnimation().fast);
    m_dotScaleAnimation->setEasingCurve(themeAnimation().decelerate);
}

void RadioButton::setCheckProgress(qreal progress)
{
    m_checkProgress = progress;
    update();
}

void RadioButton::setDotScale(qreal scale)
{
    if (!qFuzzyCompare(m_dotScale, scale)) {
        m_dotScale = scale;
        update();
    }
}

void RadioButton::setCircleSize(int size)
{
    if (m_circleSize != size) {
        m_circleSize = size;
        updateGeometry();
        update();
        emit circleSizeChanged();
    }
}

void RadioButton::setTextGap(int gap)
{
    if (m_textGap != gap) {
        m_textGap = gap;
        updateGeometry();
        update();
        emit textGapChanged();
    }
}

void RadioButton::setTextFont(const QFont& font)
{
    if (m_textFont != font) {
        m_textFont = font;
        setFont(m_textFont);
        updateGeometry();
        update();
        emit textFontChanged();
    }
}

void RadioButton::nextCheckState()
{
    QRadioButton::nextCheckState();
    m_dotScale = 1.0;
    if (m_checkAnimation) {
        m_checkAnimation->stop();
        m_checkAnimation->setStartValue(0.0);
        m_checkAnimation->setEndValue(1.0);
        ::fluent::detail::startMotionTransition(m_checkAnimation, themeAnimation().fast);
    }
}

void RadioButton::onThemeUpdated()
{
    updateGeometry();
    update();
}

QSize RadioButton::sizeHint() const
{
    QFontMetrics fm(m_textFont);
    const int inset = themeSpacing().gap.tight;
    int w = m_circleSize;
    if (!text().isEmpty()) {
        w += m_textGap + fm.horizontalAdvance(text());
    }
    int h = qMax(m_circleSize, fm.height());
    return QSize(w + inset * 2, h + inset * 2);
}

QSize RadioButton::minimumSizeHint() const
{
    return sizeHint();
}

bool RadioButton::hitButton(const QPoint& pos) const
{
    return detail::hitSelectionButton(*this, pos);
}

void RadioButton::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);

    const auto& colors = themeColorsRef();

    bool isHover = underMouse();
    bool isPressed = isDown();
    bool enabled = isEnabled();
    bool checked = isChecked();

    // Collapse outer margin when caller enforces a tight fixed size so ring and text keep room.
    const int desiredInset = themeSpacing().gap.tight;
    const QSize contentSize = sizeHint() - QSize(desiredInset * 2, desiredInset * 2);
    const int inset = qBound(0, (width() - contentSize.width()) / 2, desiredInset);
    const bool compactFocus = inset < desiredInset || height() < contentSize.height() + desiredInset * 2;
    const bool keyboardFocused = enabled && hasFocus() && m_keyboardFocusVisible;
    const QRect logicalCircleRect(inset, (height() - m_circleSize) / 2, m_circleSize, m_circleSize);
    const QRectF circleRect = QStyle::visualRect(layoutDirection(), rect(), logicalCircleRect);
    QColor outerBg, outerBorder;

    if (!enabled) {
        outerBg = colors.controlDisabled;
        outerBorder = colors.strokeDivider;
    } else if (checked) {
        outerBg = isPressed ? colors.accentTertiary : (isHover ? colors.accentSecondary : colors.accentDefault);
        outerBorder = Qt::transparent;
    } else {
        outerBg = isPressed ? colors.controlTertiary : (isHover ? colors.controlSecondary : colors.controlDefault);
        outerBorder = colors.strokeStrong;
        if (!isHover && effectiveTheme() != FluentElement::HighContrast)
            outerBorder.setAlphaF(outerBorder.alphaF() * 0.65);
    }
    if (keyboardFocused && compactFocus)
        outerBorder = colors.textPrimary;

    painter.setPen(Qt::NoPen);
    painter.setBrush(outerBg);
    painter.drawEllipse(circleRect);

    if (outerBorder != Qt::transparent) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(outerBorder, 1.0));
        painter.drawEllipse(circleRect.adjusted(0.5, 0.5, -0.5, -0.5));
    }

    if (checked || m_checkProgress < 1.0) {
        QColor dotColor = enabled ? colors.textOnAccent : colors.textDisabled;

        // WinUI 3 inner dot diameter is ~50% of the outer ring.
        const qreal dotDiameter = m_circleSize * 0.5;

        qreal scale = checked ? m_checkProgress : (1.0 - m_checkProgress);
        scale *= m_dotScale;
        if (scale > 0.0) {
            qreal d = dotDiameter * scale;
            QRectF dotRect(circleRect.center().x() - d / 2, circleRect.center().y() - d / 2, d, d);
            painter.setPen(Qt::NoPen);
            painter.setBrush(dotColor);
            painter.drawEllipse(dotRect);
        }
    }

    if (!text().isEmpty()) {
        painter.setFont(m_textFont);
        painter.setPen(enabled ? colors.textPrimary : colors.textDisabled);
        const QRect logicalTextRect = rect().adjusted(inset + m_circleSize + m_textGap, 0, -inset, 0);
        const QRect textRect = QStyle::visualRect(layoutDirection(), rect(), logicalTextRect);
        painter.drawText(textRect, QStyle::visualAlignment(layoutDirection(), Qt::AlignVCenter | Qt::AlignLeft),
            text());
    }

    if (keyboardFocused && !compactFocus) {
        QColor focusColor = colors.textSecondary;
        focusColor.setAlpha(120);
        painter.setPen(QPen(focusColor, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), themeRadius().control, themeRadius().control);
    }
}

void RadioButton::enterEvent(FluentEnterEvent* event)
{
    QRadioButton::enterEvent(event);
    if (isChecked() && isEnabled()) {
        m_dotScaleAnimation->stop();
        m_dotScaleAnimation->setStartValue(m_dotScale);
        m_dotScaleAnimation->setEndValue(1.2);
        ::fluent::detail::startMotionTransition(m_dotScaleAnimation, themeAnimation().fast);
    }
}

void RadioButton::leaveEvent(QEvent* event)
{
    QRadioButton::leaveEvent(event);
    if (isEnabled()) {
        m_dotScaleAnimation->stop();
        m_dotScaleAnimation->setStartValue(m_dotScale);
        m_dotScaleAnimation->setEndValue(1.0);
        ::fluent::detail::startMotionTransition(m_dotScaleAnimation, themeAnimation().fast);
    }
}

void RadioButton::focusInEvent(QFocusEvent* event)
{
    QRadioButton::focusInEvent(event);
    m_keyboardFocusVisible = ::fluent::detail::focusCueOnEntry(event->reason(), m_keyboardFocusVisible);
    update();
}

void RadioButton::focusOutEvent(QFocusEvent* event)
{
    QRadioButton::focusOutEvent(event);
    update();
}

void RadioButton::keyPressEvent(QKeyEvent* event)
{
    m_keyboardFocusVisible = true;
    update();
    QRadioButton::keyPressEvent(event);
}

void RadioButton::mousePressEvent(QMouseEvent* event)
{
    m_keyboardFocusVisible = false;
    update();
    QRadioButton::mousePressEvent(event);
}

} // namespace fluent::basicinput
