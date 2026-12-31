#include "components/layout/SettingCard.h"
#include "components/foundation/private/FocusCue_p.h"

#include <QAbstractButton>
#include <QAccessible>
#include <QAccessibleWidget>
#include <QFocusEvent>
#include <QGridLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "compatibility/AccessibilityCompat.h"
#include "components/layout/SettingAccessibility_p.h"
#include "components/foundation/FontIcon.h"
#include "components/foundation/private/SurfacePainter_p.h"
#include "components/textfields/Label.h"
#include "design/Spacing.h"
#include "design/Typography.h"

namespace fluent::layout {

#if QT_CONFIG(accessibility)
class SettingCardAccessible final : public QAccessibleWidget {
public:
    explicit SettingCardAccessible(SettingCard* card)
        : QAccessibleWidget(card, card && card->isClickable() ? QAccessible::Button : QAccessible::Grouping)
    {}

    QAccessible::Role role() const override
    {
        const auto* card = qobject_cast<const SettingCard*>(object());
        return (card && card->isClickable()) ? QAccessible::Button : QAccessible::Grouping;
    }

    QAccessible::State state() const override
    {
        QAccessible::State result = QAccessibleWidget::state();
        const auto* card = qobject_cast<const SettingCard*>(object());
        if (!card)
            return result;
        result.disabled = !card->isEnabled();
        result.focusable = card->isClickable() && card->isEnabled();
        result.focused = card->hasFocus();
        result.pressed = card->isClickable() && card->m_pressed;
        return result;
    }

    QStringList actionNames() const override
    {
        const auto* card = qobject_cast<const SettingCard*>(object());
        if (card && card->isClickable() && card->isEnabled())
            return {QAccessibleActionInterface::pressAction()};
        return {};
    }

    void doAction(const QString& actionName) override
    {
        auto* card = qobject_cast<SettingCard*>(object());
        if (card && card->isClickable() && card->isEnabled()
            && actionName == QAccessibleActionInterface::pressAction()) {
            card->click();
        }
    }
};
#endif

namespace {

#if QT_CONFIG(accessibility)
QAccessibleInterface* settingCardAccessibilityFactory(const QString&, QObject* object)
{
    if (auto* card = qobject_cast<SettingCard*>(object))
        return new SettingCardAccessible(card);
    return nullptr;
}

void ensureSettingCardAccessibilityFactory()
{
    static const bool installed = []() {
        QAccessible::installFactory(settingCardAccessibilityFactory);
        return true;
    }();
    Q_UNUSED(installed)
}
#else
void ensureSettingCardAccessibilityFactory() {}
#endif

QWidget* resolveFocusTarget(QWidget* widget)
{
    QWidget* current = widget ? widget->focusProxy() : nullptr;
    QWidget* last = nullptr;
    for (int depth = 0; current && depth < 4 && current != widget; ++depth) {
        if (current == last)
            break;
        last = current;
        current = current->focusProxy();
    }
    return last && last != widget ? last : nullptr;
}

} // namespace

SettingCard::SettingCard(QWidget* parent) : Card(parent), m_actionIconGlyph(Typography::Icons::ChevronRight)
{
    ensureSettingCardAccessibilityFactory();
    setObjectName(QStringLiteral("fluentSettingCard"));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    setFocusPolicy(Qt::NoFocus);

    m_gridLayout = new QGridLayout(this);
    m_gridLayout->setContentsMargins(20, 12, 20, 12);
    m_gridLayout->setHorizontalSpacing(::Spacing::Standard);
    m_gridLayout->setVerticalSpacing(::Spacing::Small);

    m_iconView = new FontIcon(this);
    m_iconView->setObjectName(QStringLiteral("fluentSettingCardIcon"));
    m_iconView->setIconSize(Typography::IconSize::Standard);
    m_iconView->setFixedSize(kLeadingIconExtent, kLeadingIconExtent);
    m_iconView->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_iconView->hide();

    m_textColumn = new QWidget(this);
    m_textColumn->setObjectName(QStringLiteral("fluentSettingCardTextColumn"));
    m_textColumn->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_textLayout = new QVBoxLayout(m_textColumn);
    m_textLayout->setContentsMargins(0, 0, 0, 0);
    m_textLayout->setSpacing(2);

    m_titleLabel = new textfields::Label(m_textColumn);
    m_titleLabel->setObjectName(QStringLiteral("fluentSettingCardTitle"));
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_titleLabel->setFluentTypography(Typography::FontRole::BodyStrong);
    m_titleLabel->setWordWrap(true);

    m_descriptionLabel = new textfields::Label(m_textColumn);
    m_descriptionLabel->setObjectName(QStringLiteral("fluentSettingCardDescription"));
    m_descriptionLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_descriptionLabel->setFluentTypography(Typography::FontRole::Caption);
    m_descriptionLabel->setWordWrap(true);
    m_descriptionLabel->hide();

    m_textLayout->addStretch(1);
    m_textLayout->addWidget(m_titleLabel);
    m_textLayout->addWidget(m_descriptionLabel);
    m_textLayout->addStretch(1);

    m_actionIconView = new FontIcon(m_actionIconGlyph, this);
    m_actionIconView->setObjectName(QStringLiteral("fluentSettingCardChevron"));
    m_actionIconView->setIconSize(Typography::IconSize::Compact);
    m_actionIconView->setFixedSize(kActionIconExtent, kActionIconExtent);
    m_actionIconView->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_actionIconView->hide();

    updateVisualAppearance();
    rebuildGridLayout();
    updateMinimumHeightFloor();
    updateAccessible();
}

SettingCard::SettingCard(const QString& iconGlyph, const QString& title, const QString& description, QWidget* parent)
    : SettingCard(parent)
{
    setIconGlyph(iconGlyph);
    setTitle(title);
    setDescription(description);
}

SettingCard::~SettingCard()
{
    releaseActionWidgetInternal(false, true);
}

void SettingCard::setIconGlyph(const QString& glyph)
{
    if (m_iconGlyph == glyph)
        return;

    const bool visibilityChanged = m_iconGlyph.isEmpty() != glyph.isEmpty();
    m_iconGlyph = glyph;
    m_iconView->setGlyph(m_iconGlyph);
    if (visibilityChanged) {
        rebuildGridLayout();
        updateGeometry();
    } else {
        m_iconView->update();
    }
    emit iconGlyphChanged(m_iconGlyph);
}

void SettingCard::setIconFontFamily(const QString& family)
{
    if (m_iconFontFamily == family)
        return;

    m_iconFontFamily = family;
    m_iconView->setFontFamily(m_iconFontFamily);
    m_iconView->update();
    emit iconFontFamilyChanged(m_iconFontFamily);
}

Qt::TextFormat SettingCard::textFormat() const
{
    return m_titleLabel->textFormat();
}

void SettingCard::setTextFormat(Qt::TextFormat format)
{
    if (format == textFormat())
        return;
    m_titleLabel->setTextFormat(format);
    m_descriptionLabel->setTextFormat(format);
    updateMinimumHeightFloor();
    updateGeometry();
    emit textFormatChanged(format);
}

void SettingCard::setTitle(const QString& title)
{
    if (m_title == title)
        return;

    m_title = title;
    m_titleLabel->setText(m_title);
    updateAccessible();
    updateGeometry();
    emit titleChanged(m_title);
}

void SettingCard::setDescription(const QString& description)
{
    if (m_description == description)
        return;

    const bool wasEmpty = m_description.isEmpty();
    m_description = description;
    m_descriptionLabel->setText(m_description);
    if (wasEmpty != m_description.isEmpty()) {
        m_descriptionLabel->setVisible(!m_description.isEmpty());
        updateMinimumHeightFloor();
    }
    updateAccessible();
    updateGeometry();
    emit descriptionChanged(m_description);
}

void SettingCard::setClickable(bool clickable)
{
    if (m_clickable == clickable)
        return;

    m_clickable = clickable;
    if (!m_clickable) {
        m_hovered = false;
        m_pressed = false;
        m_keyboardFocusVisible = false;
    }
    setFocusPolicy(m_clickable ? Qt::StrongFocus : Qt::NoFocus);
    if (m_clickable)
        setCursor(isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
    else
        unsetCursor();

    rebuildGridLayout();
    updateAccessible();
    updateVisualAppearance();
    updateGeometry();
    emit clickableChanged(m_clickable);
}

void SettingCard::setActionIconGlyph(const QString& glyph)
{
    if (m_actionIconGlyph == glyph)
        return;

    const bool visibilityChanged = m_actionIconGlyph.isEmpty() != glyph.isEmpty();
    m_actionIconGlyph = glyph;
    m_actionIconView->setGlyph(m_actionIconGlyph);
    if (visibilityChanged && m_clickable) {
        rebuildGridLayout();
        updateGeometry();
    } else {
        m_actionIconView->update();
    }
    emit actionIconGlyphChanged(m_actionIconGlyph);
}

void SettingCard::setLayoutMode(LayoutMode mode)
{
    if (m_layoutMode == mode)
        return;

    m_layoutMode = mode;
    updateResponsiveLayout();
    emit layoutModeChanged(m_layoutMode);
}

void SettingCard::setStackThreshold(int threshold)
{
    const int normalized = qMax(0, threshold);
    if (m_stackThreshold == normalized)
        return;

    m_stackThreshold = normalized;
    updateResponsiveLayout();
    emit stackThresholdChanged(m_stackThreshold);
}

void SettingCard::setActionWidget(QWidget* widget)
{
    (void)setActionWidget(widget, WidgetOwnership::Borrowed);
}

bool SettingCard::setActionWidget(QWidget* widget, WidgetOwnership ownership)
{
    if (widget == this || (widget && widget->isAncestorOf(this)))
        return false;

    if (m_actionWidget == widget) {
        if (m_actionOwnership == ownership)
            return true;
        m_actionOwnership = widget ? ownership : WidgetOwnership::Borrowed;
        emit actionOwnershipChanged(m_actionOwnership);
        return true;
    }

    QPointer<SettingCard> selfGuard(this);
    QPointer<QWidget> next(widget);
    const WidgetOwnership previousOwnership = m_actionOwnership;
    releaseActionWidgetInternal(true, true);
    if (!selfGuard || (widget && !next))
        return false;

    QPointer<QWidget> originalParent = widget ? widget->parentWidget() : nullptr;
    if (widget) {
        widget->setParent(this);
        if (!selfGuard || !next || widget->parentWidget() != this)
            return false;
        widget->installEventFilter(this);
    }
    m_actionWidget = widget;
    m_actionOriginalParent = originalParent;
    m_actionOriginalAccessibleName = widget ? widget->accessibleName() : QString();
    m_actionManagedAccessibleName = m_actionOriginalAccessibleName;
    m_actionAccessibleNameManaged = widget && m_actionOriginalAccessibleName.isEmpty();
    m_actionOriginalAccessibleDescription = widget ? widget->accessibleDescription() : QString();
    m_actionManagedAccessibleDescription = m_actionOriginalAccessibleDescription;
    m_actionAccessibleDescriptionManaged = widget && m_actionOriginalAccessibleDescription.isEmpty();
    m_actionOwnership = widget ? ownership : WidgetOwnership::Borrowed;

    if (widget) {
        widget->show();
        m_actionDestroyedConnection = connect(widget, &QObject::destroyed, this, [this]() {
            handleActionWidgetDestroyed();
        });
    }

    syncActionAccessibleMetadata();
    updateAccessible();
    updateResponsiveLayout(true);
    if (!selfGuard)
        return false;
    emit actionWidgetChanged(m_actionWidget.data());
    if (selfGuard && previousOwnership != m_actionOwnership)
        emit actionOwnershipChanged(m_actionOwnership);
    return true;
}

QWidget* SettingCard::takeActionWidget()
{
    QWidget* widget = m_actionWidget.data();
    if (!widget)
        return nullptr;

    widget->removeEventFilter(this);
    QObject::disconnect(m_actionDestroyedConnection);
    m_actionDestroyedConnection = QMetaObject::Connection();
    restoreFocusTargetAccessibleMetadata(m_actionFocusTarget.data());
    restoreActionAccessibleMetadata(widget);
    m_gridLayout->removeWidget(widget);
    m_actionWidget = nullptr;
    m_actionOriginalParent = nullptr;
    const WidgetOwnership previousOwnership = m_actionOwnership;
    m_actionOwnership = WidgetOwnership::Borrowed;
    widget->setParent(nullptr);

    updateResponsiveLayout(true);
    updateAccessible();
    QPointer<SettingCard> guard(this);
    emit actionWidgetChanged(nullptr);
    if (guard && previousOwnership != m_actionOwnership)
        emit actionOwnershipChanged(m_actionOwnership);
    return widget;
}

void SettingCard::releaseActionWidget()
{
    if (!m_actionWidget)
        return;

    const WidgetOwnership previousOwnership = m_actionOwnership;
    releaseActionWidgetInternal(true, true);
    updateResponsiveLayout(true);
    updateAccessible();
    QPointer<SettingCard> guard(this);
    emit actionWidgetChanged(nullptr);
    if (guard && previousOwnership != m_actionOwnership)
        emit actionOwnershipChanged(m_actionOwnership);
}

void SettingCard::click()
{
    if (!m_clickable || !isEnabled())
        return;
    emit clicked();
}

QSize SettingCard::sizeHint() const
{
    return Card::sizeHint();
}

QSize SettingCard::minimumSizeHint() const
{
    return Card::minimumSizeHint();
}

bool SettingCard::hasHeightForWidth() const
{
    return true;
}

int SettingCard::heightForWidth(int width) const
{
    const int gridHeight = m_gridLayout && m_gridLayout->hasHeightForWidth()
        ? m_gridLayout->heightForWidth(width)
        : Card::heightForWidth(width);
    if (!m_stacked)
        return qMax(gridHeight, m_description.isEmpty() ? kCompactMinHeight : kDetailedMinHeight);
    return gridHeight;
}

void SettingCard::onThemeUpdated()
{
    Card::onThemeUpdated();
    updateVisualAppearance();
}

void SettingCard::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    const auto& colors = themeColorsRef();
    const qreal radius = themeRadius().control;
    const bool highContrast = effectiveTheme() == FluentElement::HighContrast;
    const bool hoverBorder = highContrast && m_clickable && isEnabled() && (m_hovered || m_pressed);

    painting::RoundedSurfacePaint surface;
    surface.fill = resolveBaseSurfaceColor();
    surface.border = isBorderVisible() ? (hoverBorder ? colors.strokeStrong : colors.strokeCard) : QColor();
    surface.borderWidth = hoverBorder ? 1.5 : 1.0;
    surface.radius = radius;

    QPainter painter(this);
    painting::paintRoundedSurface(painter, QRectF(rect()), surface);

    if (m_clickable && isEnabled() && (m_pressed || m_hovered)) {
        painting::RoundedSurfacePaint overlay;
        overlay.fill = m_pressed ? colors.subtleTertiary : colors.subtleSecondary;
        overlay.radius = radius;
        painting::paintRoundedSurface(painter, QRectF(rect()).adjusted(1, 1, -1, -1), overlay);
    }

    if (m_clickable && isEnabled() && m_keyboardFocusVisible && hasFocus()) {
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(colors.strokeFocusOuter, 2.0));
        const qreal outerRadius = qMax<qreal>(0.0, radius - 1.0);
        painter.drawRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), outerRadius, outerRadius);
        painter.setPen(QPen(colors.strokeFocusInner, 1.0));
        const qreal innerRadius = qMax<qreal>(0.0, radius - 2.0);
        painter.drawRoundedRect(QRectF(rect()).adjusted(2.5, 2.5, -2.5, -2.5), innerRadius, innerRadius);
        painter.restore();
    }
}

void SettingCard::resizeEvent(QResizeEvent* event)
{
    Card::resizeEvent(event);
    updateResponsiveLayout();
}

bool SettingCard::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::ParentChange && watched == m_actionWidget && watched->parent() != this) {
        QPointer<QObject> guard(watched);
        releaseActionWidget();
        return guard.isNull();
    }
    return Card::eventFilter(watched, event);
}

void SettingCard::changeEvent(QEvent* event)
{
    Card::changeEvent(event);
    if (event->type() == QEvent::EnabledChange) {
        if (!isEnabled()) {
            m_hovered = false;
            m_pressed = false;
            m_keyboardFocusVisible = false;
        }
        if (m_clickable)
            setCursor(isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
        updateVisualAppearance();
    }
}

void SettingCard::enterEvent(FluentEnterEvent* event)
{
    Card::enterEvent(event);
    if (m_clickable && isEnabled() && !m_hovered) {
        m_hovered = true;
        update();
    }
}

void SettingCard::leaveEvent(QEvent* event)
{
    Card::leaveEvent(event);
    if (m_hovered || m_pressed) {
        m_hovered = false;
        m_pressed = false;
        update();
    }
}

void SettingCard::mousePressEvent(QMouseEvent* event)
{
    if (m_clickable && isEnabled() && event->button() == Qt::LeftButton) {
        const QPoint pos = fluentMousePos(event);
        if (!isInteractiveChildAt(pos)) {
            m_pressed = true;
            m_keyboardFocusVisible = false;
            update();
            event->accept();
            return;
        }
    }
    Card::mousePressEvent(event);
}

void SettingCard::mouseMoveEvent(QMouseEvent* event)
{
    if (m_clickable && isEnabled()) {
        const QPoint pos = fluentMousePos(event);
        const bool inside = rect().contains(pos) && !isInteractiveChildAt(pos);
        if (m_hovered != inside) {
            m_hovered = inside;
            update();
        }
    }
    Card::mouseMoveEvent(event);
}

void SettingCard::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_pressed && event->button() == Qt::LeftButton) {
        const bool wasPressed = m_pressed;
        m_pressed = false;
        const QPoint pos = fluentMousePos(event);
        const bool trigger = wasPressed && m_clickable && isEnabled() && rect().contains(pos)
            && !isInteractiveChildAt(pos);
        update();
        if (trigger) {
            QPointer<SettingCard> guard(this);
            emit clicked();
            if (!guard)
                return;
        }
        event->accept();
        return;
    }
    Card::mouseReleaseEvent(event);
}

void SettingCard::keyPressEvent(QKeyEvent* event)
{
    if (m_clickable && isEnabled() && !event->isAutoRepeat()) {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            m_keyboardFocusVisible = true;
            QPointer<SettingCard> guard(this);
            emit clicked();
            if (guard)
                event->accept();
            return;
        }
        if (event->key() == Qt::Key_Space) {
            m_keyboardFocusVisible = true;
            m_pressed = true;
            update();
            event->accept();
            return;
        }
    }
    Card::keyPressEvent(event);
}

void SettingCard::keyReleaseEvent(QKeyEvent* event)
{
    if (m_clickable && m_pressed && !event->isAutoRepeat() && event->key() == Qt::Key_Space) {
        m_pressed = false;
        update();
        if (isEnabled()) {
            QPointer<SettingCard> guard(this);
            emit clicked();
            if (!guard)
                return;
        }
        event->accept();
        return;
    }
    Card::keyReleaseEvent(event);
}

void SettingCard::focusInEvent(QFocusEvent* event)
{
    Card::focusInEvent(event);
    const Qt::FocusReason reason = event->reason();
    m_keyboardFocusVisible = ::fluent::detail::keyboardFocusReason(reason);
    update();
}

void SettingCard::focusOutEvent(QFocusEvent* event)
{
    Card::focusOutEvent(event);
    m_keyboardFocusVisible = false;
    m_pressed = false;
    update();
}

QColor SettingCard::resolveBaseSurfaceColor() const
{
    const auto& colors = themeColorsRef();
    switch (appearance()) {
    case LayerAlt:
        return colors.bgLayerAlt;
    case Canvas:
        return colors.bgCanvas;
    case Layer:
    default:
        return colors.bgLayer;
    }
}

void SettingCard::updateVisualAppearance()
{
    const auto& colors = themeColorsRef();
    const bool enabled = isEnabled();
    m_titleLabel->setTextColorRole(
        enabled ? textfields::Label::TextColorRole::Primary : textfields::Label::TextColorRole::Disabled);
    m_descriptionLabel->setTextColorRole(
        enabled ? textfields::Label::TextColorRole::Secondary : textfields::Label::TextColorRole::Disabled);
    m_iconView->setColor(enabled ? colors.textPrimary : colors.textDisabled);
    m_actionIconView->setColor(enabled ? colors.textSecondary : colors.textDisabled);
    update();
}

void SettingCard::updateResponsiveLayout(bool actionChanged)
{
    bool nextStacked = false;
    if (m_actionWidget) {
        if (m_layoutMode == LayoutMode::Stacked)
            nextStacked = true;
        else if (m_layoutMode == LayoutMode::Automatic)
            nextStacked = width() > 0 && width() < m_stackThreshold;
    }

    const bool changed = (m_stacked != nextStacked);
    if (!changed && !actionChanged)
        return;
    m_stacked = nextStacked;
    rebuildGridLayout();
    updateMinimumHeightFloor();
    m_gridLayout->activate();
    updateGeometry();
    if (changed)
        emit stackedChanged(m_stacked);
}

void SettingCard::rebuildGridLayout()
{
    for (int col = 0; col < 4; ++col)
        m_gridLayout->setColumnStretch(col, 0);

    m_gridLayout->removeWidget(m_iconView);
    m_gridLayout->removeWidget(m_textColumn);
    m_gridLayout->removeWidget(m_actionIconView);
    if (m_actionWidget)
        m_gridLayout->removeWidget(m_actionWidget.data());

    const bool hasIcon = !m_iconGlyph.isEmpty();
    const bool hasChevron = m_clickable && !m_actionIconGlyph.isEmpty();
    const int textCol = hasIcon ? 1 : 0;

    m_iconView->setVisible(hasIcon);
    if (hasIcon)
        m_gridLayout->addWidget(m_iconView, 0, 0, Qt::AlignVCenter);

    m_gridLayout->addWidget(m_textColumn, 0, textCol);
    m_gridLayout->setColumnStretch(textCol, 1);

    int nextCol = textCol + 1;
    if (m_actionWidget) {
        QWidget* widget = m_actionWidget.data();
        if (m_stacked) {
            const Qt::Alignment align =
                widget->hasHeightForWidth() ? Qt::Alignment{} : (Qt::AlignLeft | Qt::AlignVCenter);
            const int colSpan = hasChevron ? 2 : 1;
            m_gridLayout->addWidget(widget, 1, textCol, 1, colSpan, align);
        } else {
            const Qt::Alignment align =
                widget->hasHeightForWidth() ? Qt::Alignment{} : (Qt::AlignRight | Qt::AlignVCenter);
            m_gridLayout->addWidget(widget, 0, nextCol, align);
            ++nextCol;
        }
    }

    m_actionIconView->setVisible(hasChevron);
    if (hasChevron)
        m_gridLayout->addWidget(m_actionIconView, 0, nextCol, Qt::AlignRight | Qt::AlignVCenter);
}

void SettingCard::updateMinimumHeightFloor()
{
    if (m_stacked) {
        setMinimumHeight(0);
    } else {
        setMinimumHeight(m_description.isEmpty() ? kCompactMinHeight : kDetailedMinHeight);
    }
}

void SettingCard::updateAccessible()
{
    detail::syncManagedAccessibleProperty(this, m_title, m_cardAccessibleNameManaged, m_cardOriginalAccessibleName,
        m_cardManagedAccessibleName, false);
    detail::syncManagedAccessibleProperty(this, m_description, m_cardAccessibleDescriptionManaged,
        m_cardOriginalAccessibleDescription, m_cardManagedAccessibleDescription, true);

    if (m_clickable) {
        restoreFocusTargetAccessibleMetadata(m_actionFocusTarget.data());
        restoreActionAccessibleMetadata(m_actionWidget.data());
        return;
    }

    syncActionAccessibleMetadata();
    detail::syncManagedAccessibleProperty(m_actionWidget.data(), m_title, m_actionAccessibleNameManaged,
        m_actionOriginalAccessibleName, m_actionManagedAccessibleName, false);
    detail::syncManagedAccessibleProperty(m_actionWidget.data(), m_description, m_actionAccessibleDescriptionManaged,
        m_actionOriginalAccessibleDescription, m_actionManagedAccessibleDescription, true);
    detail::syncManagedAccessibleProperty(m_actionFocusTarget.data(), m_title, m_focusTargetAccessibleNameManaged,
        m_focusTargetOriginalAccessibleName, m_focusTargetManagedAccessibleName, false);
    detail::syncManagedAccessibleProperty(m_actionFocusTarget.data(), m_description,
        m_focusTargetAccessibleDescriptionManaged, m_focusTargetOriginalAccessibleDescription,
        m_focusTargetManagedAccessibleDescription, true);
}

void SettingCard::syncActionAccessibleMetadata()
{
    if (m_clickable || !m_actionWidget) {
        restoreFocusTargetAccessibleMetadata(m_actionFocusTarget.data());
        return;
    }

    if (!m_actionAccessibleNameManaged && m_actionWidget->accessibleName().isEmpty()
        && m_actionOriginalAccessibleName.isEmpty()) {
        m_actionManagedAccessibleName.clear();
        m_actionAccessibleNameManaged = true;
    }
    if (!m_actionAccessibleDescriptionManaged && m_actionWidget->accessibleDescription().isEmpty()
        && m_actionOriginalAccessibleDescription.isEmpty()) {
        m_actionManagedAccessibleDescription.clear();
        m_actionAccessibleDescriptionManaged = true;
    }

    QWidget* nextFocusTarget = resolveFocusTarget(m_actionWidget.data());
    if (nextFocusTarget == m_actionFocusTarget.data())
        return;

    restoreFocusTargetAccessibleMetadata(m_actionFocusTarget.data());
    if (!nextFocusTarget)
        return;

    m_actionFocusTarget = nextFocusTarget;
    m_focusTargetOriginalAccessibleName = nextFocusTarget->accessibleName();
    m_focusTargetManagedAccessibleName = m_focusTargetOriginalAccessibleName;
    m_focusTargetAccessibleNameManaged = m_focusTargetOriginalAccessibleName.isEmpty();
    m_focusTargetOriginalAccessibleDescription = nextFocusTarget->accessibleDescription();
    m_focusTargetManagedAccessibleDescription = m_focusTargetOriginalAccessibleDescription;
    m_focusTargetAccessibleDescriptionManaged = m_focusTargetOriginalAccessibleDescription.isEmpty();
    m_focusTargetDestroyedConnection = connect(nextFocusTarget, &QObject::destroyed, this, [this]() {
        m_focusTargetDestroyedConnection = QMetaObject::Connection();
        m_actionFocusTarget = nullptr;
        m_focusTargetOriginalAccessibleName.clear();
        m_focusTargetManagedAccessibleName.clear();
        m_focusTargetAccessibleNameManaged = false;
        m_focusTargetOriginalAccessibleDescription.clear();
        m_focusTargetManagedAccessibleDescription.clear();
        m_focusTargetAccessibleDescriptionManaged = false;
    });
}

void SettingCard::restoreActionAccessibleMetadata(QWidget* widget)
{
    if (widget && m_actionAccessibleNameManaged && widget->accessibleName() == m_actionManagedAccessibleName) {
        widget->setAccessibleName(m_actionOriginalAccessibleName);
        fluentNotifyAccessibleNameChanged(widget);
    }
    if (widget && m_actionAccessibleDescriptionManaged
        && widget->accessibleDescription() == m_actionManagedAccessibleDescription) {
        widget->setAccessibleDescription(m_actionOriginalAccessibleDescription);
        fluentNotifyAccessibleDescriptionChanged(widget);
    }
    m_actionOriginalAccessibleName.clear();
    m_actionManagedAccessibleName.clear();
    m_actionAccessibleNameManaged = false;
    m_actionOriginalAccessibleDescription.clear();
    m_actionManagedAccessibleDescription.clear();
    m_actionAccessibleDescriptionManaged = false;
}

void SettingCard::restoreFocusTargetAccessibleMetadata(QWidget* target)
{
    QObject::disconnect(m_focusTargetDestroyedConnection);
    m_focusTargetDestroyedConnection = QMetaObject::Connection();
    if (target && m_focusTargetAccessibleNameManaged
        && target->accessibleName() == m_focusTargetManagedAccessibleName) {
        target->setAccessibleName(m_focusTargetOriginalAccessibleName);
        fluentNotifyAccessibleNameChanged(target);
    }
    if (target && m_focusTargetAccessibleDescriptionManaged
        && target->accessibleDescription() == m_focusTargetManagedAccessibleDescription) {
        target->setAccessibleDescription(m_focusTargetOriginalAccessibleDescription);
        fluentNotifyAccessibleDescriptionChanged(target);
    }
    m_actionFocusTarget = nullptr;
    m_focusTargetOriginalAccessibleName.clear();
    m_focusTargetManagedAccessibleName.clear();
    m_focusTargetAccessibleNameManaged = false;
    m_focusTargetOriginalAccessibleDescription.clear();
    m_focusTargetManagedAccessibleDescription.clear();
    m_focusTargetAccessibleDescriptionManaged = false;
}

void SettingCard::releaseActionWidgetInternal(bool deleteOwned, bool restoreParent)
{
    QWidget* widget = m_actionWidget.data();
    if (!widget) {
        restoreFocusTargetAccessibleMetadata(m_actionFocusTarget.data());
        return;
    }

    widget->removeEventFilter(this);
    QObject::disconnect(m_actionDestroyedConnection);
    m_actionDestroyedConnection = QMetaObject::Connection();
    restoreFocusTargetAccessibleMetadata(m_actionFocusTarget.data());
    restoreActionAccessibleMetadata(widget);
    m_gridLayout->removeWidget(widget);
    m_actionWidget = nullptr;
    QWidget* originalParent = m_actionOriginalParent.data();
    m_actionOriginalParent = nullptr;
    const WidgetOwnership ownership = m_actionOwnership;
    m_actionOwnership = WidgetOwnership::Borrowed;

    if (widget->parentWidget() != this)
        return;
    if (ownership == WidgetOwnership::Owned) {
        if (deleteOwned)
            delete widget;
        return;
    }

    if (!restoreParent)
        return;

    if (ownership == WidgetOwnership::Reparented)
        widget->setParent(originalParent);
    else
        widget->setParent(nullptr);
}

void SettingCard::handleActionWidgetDestroyed()
{
    m_actionDestroyedConnection = QMetaObject::Connection();
    QObject::disconnect(m_focusTargetDestroyedConnection);
    m_focusTargetDestroyedConnection = QMetaObject::Connection();
    m_actionWidget = nullptr;
    m_actionOriginalParent = nullptr;
    m_actionOriginalAccessibleName.clear();
    m_actionManagedAccessibleName.clear();
    m_actionAccessibleNameManaged = false;
    m_actionOriginalAccessibleDescription.clear();
    m_actionManagedAccessibleDescription.clear();
    m_actionAccessibleDescriptionManaged = false;
    m_actionFocusTarget = nullptr;
    m_focusTargetOriginalAccessibleName.clear();
    m_focusTargetManagedAccessibleName.clear();
    m_focusTargetAccessibleNameManaged = false;
    m_focusTargetOriginalAccessibleDescription.clear();
    m_focusTargetManagedAccessibleDescription.clear();
    m_focusTargetAccessibleDescriptionManaged = false;

    const WidgetOwnership previousOwnership = m_actionOwnership;
    m_actionOwnership = WidgetOwnership::Borrowed;

    updateResponsiveLayout(true);
    updateAccessible();
    QPointer<SettingCard> guard(this);
    emit actionWidgetChanged(nullptr);
    if (guard && previousOwnership != m_actionOwnership)
        emit actionOwnershipChanged(m_actionOwnership);
}

bool SettingCard::isInteractiveChildAt(const QPoint& pos) const
{
    if (!m_actionWidget)
        return false;
    QWidget* hit = childAt(pos);
    if (!hit)
        return false;
    if (hit != m_actionWidget && !m_actionWidget->isAncestorOf(hit))
        return false;
    for (QWidget* w = hit; w && w != this; w = w->parentWidget()) {
        if (qobject_cast<QAbstractButton*>(w) != nullptr || w->focusPolicy() != Qt::NoFocus)
            return true;
        if (w == m_actionWidget)
            break;
    }
    return false;
}

} // namespace fluent::layout
