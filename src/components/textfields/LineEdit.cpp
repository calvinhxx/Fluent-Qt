#include "components/foundation/private/TextInputFrame_p.h"
#include "components/foundation/private/ControlMetrics_p.h"
#include "components/foundation/private/FieldTrailingContent_p.h"
#include "components/foundation/private/FieldTextGeometry_p.h"
#include "compatibility/InputEventCompat.h"
#include "compatibility/private/LineEditMetricsCompat_p.h"
#include "LineEdit.h"
#include "components/basicinput/Button.h"
#include "components/menus_toolbars/private/TextEditingMenu_p.h"
#include "design/Typography.h"
#include <QContextMenuEvent>
#include <QFocusEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QValidator>

namespace fluent::textfields {

namespace {

QColor opaqueTextColor(const QColor& foreground, const QColor& background)
{
    const qreal alpha = foreground.alphaF();
    return QColor::fromRgbF(foreground.redF() * alpha + background.redF() * (1.0 - alpha),
        foreground.greenF() * alpha + background.greenF() * (1.0 - alpha),
        foreground.blueF() * alpha + background.blueF() * (1.0 - alpha), 1.0);
}

} // namespace

LineEdit::LineEdit(QWidget* parent) : QLineEdit(parent)
{
    setFrame(false);
    setAttribute(Qt::WA_Hover);
    setAutoFillBackground(false);

    m_clearButton = new ::fluent::basicinput::Button(this);
    m_clearButton->setObjectName(QStringLiteral("fluentLineEditClearButton"));
    m_clearButton->setCursor(Qt::ArrowCursor);
    m_clearButton->setAccessibleName(tr("Clear text"));
    m_clearButton->setFluentStyle(::fluent::basicinput::Button::Subtle);
    m_clearButton->setFluentSize(::fluent::basicinput::Button::Small);
    m_clearButton->setTextColorRole(::fluent::basicinput::Button::TextColorRole::Secondary);
    m_clearButton->setFocusPolicy(Qt::NoFocus);
    m_clearButton->setIconGlyph(::Typography::Icons::Dismiss, ::Typography::IconSize::Compact,
        ::Typography::FontFamily::FluentIcons);
    m_clearButton->setFixedSize(m_clearButtonSize, m_clearButtonSize);
    m_clearButton->hide();

    connect(m_clearButton, &::fluent::basicinput::Button::clicked, this, [this]() {
        clear();
        setFocus();
    });
    connect(this, &QLineEdit::textChanged, this, [this]() { updateClearButtonVisibility(); });

    m_trailingContent = std::make_unique<::fluent::detail::FieldTrailingContent>(this);
    connect(m_trailingContent.get(), &::fluent::detail::FieldTrailingContent::geometryChanged, this,
        &LineEdit::updateTrailingContentGeometry);
    connect(m_trailingContent.get(), &::fluent::detail::FieldTrailingContent::textChanged, this,
        &LineEdit::trailingTextChanged);
    connect(m_trailingContent.get(), &::fluent::detail::FieldTrailingContent::widgetChanged, this,
        &LineEdit::trailingWidgetChanged);
    connect(m_trailingContent.get(), &::fluent::detail::FieldTrailingContent::ownershipChanged, this,
        &LineEdit::trailingWidgetOwnershipChanged);

    applyThemeStyle();
}

LineEdit::~LineEdit() = default;

QString LineEdit::trailingText() const
{
    return m_trailingContent->text();
}
void LineEdit::setTrailingText(const QString& text)
{
    m_trailingContent->setText(text);
}
QWidget* LineEdit::trailingWidget() const
{
    return m_trailingContent->widget();
}
WidgetOwnership LineEdit::trailingWidgetOwnership() const
{
    return m_trailingContent->ownership();
}
bool LineEdit::setTrailingWidget(QWidget* widget, WidgetOwnership ownership)
{
    return m_trailingContent->setWidget(widget, ownership);
}
QWidget* LineEdit::takeTrailingWidget()
{
    return m_trailingContent->takeWidget();
}
void LineEdit::releaseTrailingWidget()
{
    m_trailingContent->releaseWidget();
}

QString LineEdit::clearButtonAccessibleName() const
{
    const auto* button = clearActionButton();
    return button ? button->accessibleName() : QString();
}

void LineEdit::setClearButtonAccessibleName(const QString& name)
{
    auto* button = clearActionButton();
    if (!button || button->accessibleName() == name)
        return;
    button->setAccessibleName(name);
    emit clearButtonAccessibleNameChanged();
}

Qt::FocusPolicy LineEdit::clearButtonFocusPolicy() const
{
    const auto* button = clearActionButton();
    return button ? button->focusPolicy() : Qt::NoFocus;
}

void LineEdit::setClearButtonFocusPolicy(Qt::FocusPolicy policy)
{
    auto* button = clearActionButton();
    if (!button || button->focusPolicy() == policy)
        return;
    button->setFocusPolicy(policy);
    updateClearButtonVisibility();
    emit clearButtonFocusPolicyChanged();
}

QSize LineEdit::trailingContentSizeHint() const
{
    return m_trailingContent ? m_trailingContent->sizeHint() : QSize(0, 0);
}

QSize LineEdit::sizeHint() const
{
    QSize hint = QLineEdit::sizeHint();
    hint.setHeight(qMax(hint.height(), ::fluent::detail::standardControlHeight(fontMetrics())));
    const QSize trailing = trailingContentSizeHint();
    if (trailing.width() > 0) {
        hint.rwidth() += qMax(0, trailing.width() + ::Spacing::XSmall - m_trailingContentWidth);
        hint.setHeight(qMax(hint.height(), trailing.height() + m_contentMargins.top() + m_contentMargins.bottom()));
    }
    return hint;
}

QSize LineEdit::minimumSizeHint() const
{
    QSize hint = QLineEdit::minimumSizeHint();
    hint.setHeight(qMax(hint.height(), ::fluent::detail::standardControlHeight(fontMetrics())));
    const QSize trailing = trailingContentSizeHint();
    if (trailing.width() > 0) {
        const QMargins margins = chromeContentMargins(trailingContentBounds()) + textMargins()
            + compatibility::detail::lineEditSideActionMargins(*this);
        const int trailingWidth = trailingWidget() ? trailing.width() : qMin(trailing.width(), 24);
        hint.setWidth(qMax(hint.width(),
            margins.left() + margins.right() + trailingWidth + ::Spacing::XSmall
                + fontMetrics().horizontalAdvance(QLatin1Char('M')) * 4));
        hint.setHeight(qMax(hint.height(), trailing.height() + m_contentMargins.top() + m_contentMargins.bottom()));
    }
    return hint;
}

bool LineEdit::event(QEvent* event)
{
    const QPointer<LineEdit> guard(this);
    const bool handled = QLineEdit::event(event);
    if (guard && event
        && (event->type() == QEvent::ActionAdded || event->type() == QEvent::ActionRemoved
            || event->type() == QEvent::ActionChanged || event->type() == QEvent::ContentsRectChange))
        updateTrailingContentGeometry();
    return handled;
}

void LineEdit::changeEvent(QEvent* event)
{
    QLineEdit::changeEvent(event);
    // An ancestor repolish after theme updates can restore Qt's cached palette; re-apply colors only.
    if (event->type() == QEvent::StyleChange)
        applyThemePalette();
    if (event->type() == QEvent::LayoutDirectionChange || event->type() == QEvent::FontChange)
        updateTrailingContentGeometry();
    if (event->type() == QEvent::ReadOnlyChange || event->type() == QEvent::EnabledChange)
        updateClearButtonVisibility();
}

void LineEdit::paintEvent(QPaintEvent* event)
{
    // Finish the frame painter before QLineEdit paints text (shared QWidget::render painter breaks on overlap).
    if (m_frameVisible) {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        paintFrame(p);
    }
    QLineEdit::paintEvent(event);
}

void LineEdit::resizeEvent(QResizeEvent* event)
{
    QLineEdit::resizeEvent(event);
    updateTrailingContentGeometry();
}

void LineEdit::contextMenuEvent(QContextMenuEvent* event)
{
    if (!event)
        return;

    auto* standardMenu = createStandardContextMenu();
    if (!::fluent::menus_toolbars::detail::showTextEditingContextMenu(this, standardMenu, event->globalPos(),
            QStringLiteral("FluentLineEdit.ContextMenu"))) {
        event->ignore();
        return;
    }
    event->accept();
}

int LineEdit::effectiveClearButtonSize() const
{
    return qBound(0, m_clearButtonSize, qMax(0, trailingContentBounds().height() - 2));
}

void LineEdit::updateClearButtonGeometry()
{
    if (!m_clearButton)
        return;
    const QRect bounds = trailingContentBounds();
    const int effectiveSize = effectiveClearButtonSize();
    m_clearButton->setFixedSize(effectiveSize, effectiveSize);
    const QMargins native = compatibility::detail::lineEditSideActionMargins(*this);
    const int actionWidth = layoutDirection() == Qt::RightToLeft ? native.left() : native.right();
    const int x = bounds.right() + 1 - effectiveSize - m_clearButtonOffset.x() - actionWidth;
    const int y = bounds.top() + (bounds.height() - effectiveSize) / 2 + m_clearButtonOffset.y();
    m_clearButton->move(
        QStyle::visualRect(layoutDirection(), bounds, QRect(x, y, effectiveSize, effectiveSize)).topLeft());
}

QMargins LineEdit::chromeContentMargins(const QRect& bounds) const
{
    QMargins padding = effectiveContentMargins(bounds);
    if (m_clearButtonEnabled)
        padding.setRight(padding.right() + effectiveClearButtonSize() + m_clearButtonOffset.x());
    return padding;
}

void LineEdit::updateTrailingContentGeometry()
{
    if (!m_trailingContent || m_updatingTrailingContent)
        return;
    const QPointer<LineEdit> guard(this);
    m_updatingTrailingContent = true;
    m_trailingContent->refreshFont();
    const QRect bounds = trailingContentBounds();
    const QRect available =
        ::fluent::detail::fieldTextRect(bounds, layoutDirection(), chromeContentMargins(bounds))
            .marginsRemoved(compatibility::detail::lineEditSideActionMargins(*this));
    const int reserved = m_trailingContent->layout(available, layoutDirection(),
        fontMetrics().horizontalAdvance(QLatin1Char('M')) * 4);
    if (!guard)
        return;
    m_trailingContentWidth = reserved;
    updateClearButtonGeometry();
    updateClearButtonVisibility();
    applyTextPadding();
    if (!guard)
        return;
    trailingContentGeometryChanged();
    if (guard) {
        m_updatingTrailingContent = false;
        updateGeometry();
    }
}

void LineEdit::trailingContentGeometryChanged() {}

void LineEdit::paintFrame(QPainter& painter)
{
    paintInputFrame(painter, QRectF(rect()), m_isFocused, m_isHovered);
}

void LineEdit::
    paintInputFrame(QPainter& painter, const QRectF& bounds, bool focused, bool hovered, bool pressed, bool invalid)
{
    ::fluent::detail::TextInputFrameState state;
    state.enabled = isEnabled();
    state.readOnly = isReadOnly();
    state.focused = focused;
    state.hovered = hovered;
    state.pressed = pressed;
    state.invalid = invalid;
    state.normalWidth = m_unfocusedBorderWidth;
    state.focusedWidth = m_focusedBorderWidth;
    ::fluent::detail::paintTextInputFrame(painter, bounds, themeColorsRef(), themeRadius().control, state);
}

void LineEdit::enterEvent(FluentEnterEvent* event)
{
    m_isHovered = true;
    update();
    updateClearButtonVisibility();
    QLineEdit::enterEvent(event);
}

void LineEdit::leaveEvent(QEvent* event)
{
    m_isHovered = false;
    update();
    updateClearButtonVisibility();
    QLineEdit::leaveEvent(event);
}

void LineEdit::focusInEvent(QFocusEvent* event)
{
    m_isFocused = true;
    update();
    updateClearButtonVisibility();
    QLineEdit::focusInEvent(event);
}

void LineEdit::focusOutEvent(QFocusEvent* event)
{
    m_isFocused = false;
    update();
    updateClearButtonVisibility();
    QLineEdit::focusOutEvent(event);
}

void LineEdit::setContentMargins(const QMargins& margins)
{
    if (m_contentMargins == margins)
        return;
    m_contentMargins = margins;
    updateTrailingContentGeometry();
    emit contentMarginsChanged();
}

void LineEdit::setFontRole(Typography::FontRole role)
{
    if (m_fontRole == role)
        return;
    m_fontRole = role;
    applyThemeStyle();
    emit fontRoleChanged();
}

void LineEdit::setClearButtonEnabled(bool enabled)
{
    if (m_clearButtonEnabled == enabled)
        return;
    m_clearButtonEnabled = enabled;
    updateTrailingContentGeometry();
    emit clearButtonEnabledChanged();
}

void LineEdit::setClearButtonSize(int size)
{
    if (m_clearButtonSize == size)
        return;
    m_clearButtonSize = size;
    updateTrailingContentGeometry();
    emit clearButtonSizeChanged();
}

void LineEdit::setClearButtonOffset(const QPoint& offset)
{
    if (m_clearButtonOffset == offset)
        return;
    m_clearButtonOffset = offset;
    updateTrailingContentGeometry();
    emit clearButtonOffsetChanged();
}

void LineEdit::setFocusedBorderWidth(int width)
{
    if (m_focusedBorderWidth == width)
        return;
    m_focusedBorderWidth = width;
    update();
    emit focusedBorderWidthChanged();
}

void LineEdit::setUnfocusedBorderWidth(int width)
{
    if (m_unfocusedBorderWidth == width)
        return;
    m_unfocusedBorderWidth = width;
    update();
    emit unfocusedBorderWidthChanged();
}

void LineEdit::setFrameVisible(bool visible)
{
    if (m_frameVisible == visible)
        return;
    m_frameVisible = visible;
    update();
    emit frameVisibleChanged();
}

void LineEdit::onThemeUpdated()
{
    applyThemeStyle();
}

void LineEdit::applyThemePalette()
{
    const auto& c = themeColorsRef();
    QPalette pal = palette();
    pal.setColor(QPalette::Base, Qt::transparent);
    pal.setColor(QPalette::Window, Qt::transparent);
    pal.setColor(QPalette::Text, opaqueTextColor(c.textPrimary, c.bgLayerAlt));
    // Blend PlaceholderText over the field fill because some Linux Qt styles discard its alpha channel.
    pal.setColor(QPalette::PlaceholderText, opaqueTextColor(c.textTertiary, c.bgLayerAlt));
    pal.setColor(QPalette::Highlight, c.accentDefault);
    pal.setColor(QPalette::HighlightedText, c.textOnAccent);
    pal.setColor(QPalette::Inactive, QPalette::Highlight, c.accentDefault);
    pal.setColor(QPalette::Inactive, QPalette::HighlightedText, c.textOnAccent);
    pal.setColor(QPalette::Disabled, QPalette::Text, c.textDisabled);
    pal.setColor(QPalette::Disabled, QPalette::PlaceholderText, opaqueTextColor(c.textDisabled, c.bgLayerAlt));
    if (pal != palette())
        setPalette(pal);
}

void LineEdit::applyThemeStyle()
{
    setFont(themeFont(m_fontRole).toQFont());
    updateTrailingContentGeometry();
}

void LineEdit::applyTextPadding()
{
    const auto& c = themeColorsRef();
    QMargins padding = chromeContentMargins(rect());
    // QSS mirrors logical padding; caller-set textMargins remain untouched.
    padding.setRight(padding.right() + m_trailingContentWidth);
    padding = compatibility::detail::lineEditStylePadding(padding);

    // Avoid setting generic QSS `color`: Qt 5 / Qt 6.2 applies it to placeholder text too,
    // bypassing QPalette::PlaceholderText (`placeholder-text-color` requires Qt 6.5+).
    QString qss =
        QString(
            "QLineEdit { background: transparent; "
            "selection-background-color: %5; "
            "selection-color: %6; "
            "padding-left: %1px; padding-right: %2px; "
            "padding-top: %3px; padding-bottom: %4px; "
            "border: none; }")
            .arg(padding.left())
            .arg(padding.right())
            .arg(padding.top())
            .arg(padding.bottom())
            .arg(c.accentDefault.name(QColor::HexArgb))
            .arg(c.textOnAccent.name(QColor::HexArgb));
    // setStyleSheet() repolishes the widget and lets ancestor QStyleSheetStyle overwrite palette colors,
    // so apply the geometry sheet first and then restore our theme palette.
    if (styleSheet() != qss)
        setStyleSheet(qss);
    applyThemePalette();
}

void LineEdit::updateClearButtonVisibility()
{
    if (!m_clearButton)
        return;
    bool hasText = !text().isEmpty();
    bool visible = m_clearButtonEnabled && hasText && !isReadOnly() && isEnabled() && !m_clearButton->size().isEmpty()
        && (m_isFocused || m_isHovered || m_clearButton->focusPolicy() != Qt::NoFocus);
    m_clearButton->setVisible(visible);
}

} // namespace fluent::textfields
