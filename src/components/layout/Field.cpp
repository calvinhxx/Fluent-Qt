#include "components/layout/Field.h"

#include <QHBoxLayout>
#include <QGridLayout>
#include <QSizePolicy>
#include <QStringList>
#include <QVBoxLayout>

#include "components/foundation/FontIcon.h"
#include "components/textfields/Label.h"
#include "compatibility/AccessibilityCompat.h"
#include "design/Typography.h"

namespace fluent::layout {
namespace {

QWidget* resolveFocusTarget(QWidget* editor)
{
    QWidget* current = editor ? editor->focusProxy() : nullptr;
    QWidget* last = nullptr;
    for (int depth = 0; current && depth < 4 && current != editor; ++depth) {
        if (current == last)
            break;
        last = current;
        current = current->focusProxy();
    }
    return last && last != editor ? last : nullptr;
}

void syncManagedAccessibleProperty(QWidget* target,
    const QString& value,
    bool& managed,
    QString& originalValue,
    QString& managedValue,
    bool isDescription)
{
    if (!target || !managed)
        return;
    const QString current = isDescription ? target->accessibleDescription() : target->accessibleName();
    if (current != managedValue) {
        // Caller set an explicit accessible property on the widget; stop auto-syncing.
        managed = false;
        originalValue.clear();
        managedValue.clear();
        return;
    }
    if (current == value)
        return;
    if (isDescription) {
        target->setAccessibleDescription(value);
        fluentNotifyAccessibleDescriptionChanged(target);
    } else {
        target->setAccessibleName(value);
        fluentNotifyAccessibleNameChanged(target);
    }
    managedValue = value;
}

QString colorCss(const QColor& color)
{
    return QStringLiteral("color: rgba(%1, %2, %3, %4);")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(color.alpha());
}

} // namespace

Field::Field(QWidget* parent) : QWidget(parent)
{
    qRegisterMetaType<ValidationState>("fluent::layout::Field::ValidationState");

    setObjectName(QStringLiteral("fluentField"));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    // Non-interactive wrapper; Tab focus goes directly to the hosted editor via focusProxy.
    setFocusPolicy(Qt::NoFocus);

    auto* root = new QGridLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(themeSpacing().gap.normal);
    root->setAlignment(Qt::AlignTop);

    m_captionRow = new QWidget(this);
    m_captionRow->setObjectName(QStringLiteral("fluentFieldCaptionRow"));
    auto* captionLayout = new QHBoxLayout(m_captionRow);
    captionLayout->setContentsMargins(0, 0, 0, 0);
    captionLayout->setSpacing(themeSpacing().gap.tight);

    m_caption = new textfields::Label(m_captionRow);
    m_caption->setObjectName(QStringLiteral("fluentFieldCaption"));
    m_caption->setFluentTypography(Typography::FontRole::BodyStrong);
    m_caption->setTextColorRole(textfields::Label::TextColorRole::Primary);
    m_caption->setWordWrap(true);
    m_caption->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

    m_requiredMark = new textfields::Label(QStringLiteral("*"), m_captionRow);
    m_requiredMark->setObjectName(QStringLiteral("fluentFieldRequired"));
    m_requiredMark->setFluentTypography(Typography::FontRole::Caption);
    m_requiredMark->hide();

    captionLayout->addWidget(m_caption, 0, Qt::AlignBaseline);
    captionLayout->addWidget(m_requiredMark, 0, Qt::AlignBaseline);
    captionLayout->addStretch(1);

    m_editorHost = new QWidget(this);
    m_editorHost->setObjectName(QStringLiteral("fluentFieldEditorHost"));
    m_editorHost->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* hostLayout = new QVBoxLayout(m_editorHost);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    hostLayout->setSpacing(0);

    m_helper = new textfields::Label(this);
    m_helper->setObjectName(QStringLiteral("fluentFieldHelper"));
    m_helper->setFluentTypography(Typography::FontRole::Caption);
    m_helper->setTextColorRole(textfields::Label::TextColorRole::Secondary);
    m_helper->setWordWrap(true);
    m_helper->hide();

    m_statusRow = new QWidget(this);
    m_statusRow->setObjectName(QStringLiteral("fluentFieldStatusRow"));
    auto* statusLayout = new QHBoxLayout(m_statusRow);
    statusLayout->setContentsMargins(0, 0, 0, 0);
    statusLayout->setSpacing(themeSpacing().gap.tight);

    m_statusIcon = new FontIcon(m_statusRow);
    m_statusIcon->setObjectName(QStringLiteral("fluentFieldStatusIcon"));
    m_statusIcon->setIconSize(Typography::IconSize::Compact);
    m_statusIcon->setFixedSize(Typography::LineHeight::Caption, Typography::LineHeight::Caption);
    m_statusIcon->hide();

    m_status = new textfields::Label(m_statusRow);
    m_status->setObjectName(QStringLiteral("fluentFieldStatus"));
    m_status->setFluentTypography(Typography::FontRole::Caption);
    m_status->setWordWrap(true);
    statusLayout->addWidget(m_statusIcon, 0, Qt::AlignTop);
    statusLayout->addWidget(m_status, 1, Qt::AlignTop);
    m_statusRow->hide();

    updateLayout();

    updateCaption();
    updateHelperAndStatus();
    updateAccessible();
}

Field::~Field()
{
    releaseEditorInternal(false, true);
}

void Field::updateLayout()
{
    auto* grid = static_cast<QGridLayout*>(layout());
    for (auto* widget : {m_captionRow, m_editorHost, static_cast<QWidget*>(m_helper), m_statusRow})
        grid->removeWidget(widget);
    const bool leading = m_labelPosition == LabelPosition::Leading && !m_labelText.isEmpty();
    m_captionRow->setMinimumWidth(leading ? m_labelWidth : 0);
    m_captionRow->setMaximumWidth(leading ? m_labelWidth : QWIDGETSIZE_MAX);
    m_caption->setFluentTypography(leading ? Typography::FontRole::Body : Typography::FontRole::BodyStrong);
    grid->setColumnStretch(0, leading ? 0 : 1);
    grid->setColumnStretch(1, leading ? 1 : 0);
    grid->addWidget(m_captionRow, 0, 0, leading ? Qt::AlignVCenter : Qt::Alignment());
    grid->addWidget(m_editorHost, leading ? 0 : 1, leading ? 1 : 0);
    grid->addWidget(m_helper, leading ? 1 : 2, leading ? 1 : 0);
    grid->addWidget(m_statusRow, leading ? 2 : 3, leading ? 1 : 0);
    updateGeometry();
}

void Field::setLabelPosition(LabelPosition position)
{
    if ((position != LabelPosition::Top && position != LabelPosition::Leading) || position == m_labelPosition)
        return;
    m_labelPosition = position;
    updateLayout();
    emit labelPositionChanged(position);
}

void Field::setLabelWidth(int width)
{
    if (width < 32 || width == m_labelWidth)
        return;
    m_labelWidth = width;
    updateLayout();
    emit labelWidthChanged(width);
}

void Field::setLabelText(const QString& text)
{
    if (m_labelText == text)
        return;

    m_labelText = text;
    updateCaption();
    updateLayout();
    updateAccessible();
    emit labelTextChanged(m_labelText);
}

void Field::setRequired(bool required)
{
    if (m_required == required)
        return;

    m_required = required;
    updateCaption();
    updateAccessible();
    emit requiredChanged(m_required);
}

void Field::setHelperText(const QString& text)
{
    if (m_helperText == text)
        return;

    m_helperText = text;
    updateHelperAndStatus();
    updateAccessible();
    emit helperTextChanged(m_helperText);
}

void Field::setValidationMessage(const QString& text)
{
    if (m_validationMessage == text)
        return;

    m_validationMessage = text;
    updateHelperAndStatus();
    updateAccessible();
    emit validationMessageChanged(m_validationMessage);
}

void Field::setValidationState(ValidationState state)
{
    if (m_validationState == state)
        return;

    m_validationState = state;
    applyStatusColor();
    updateAccessible();
    emit validationStateChanged(m_validationState);
}

void Field::setEditor(QWidget* widget)
{
    setEditor(widget, WidgetOwnership::Borrowed);
}

bool Field::setEditor(QWidget* widget, WidgetOwnership ownership)
{
    if (widget == this || (widget && widget->isAncestorOf(this)))
        return false;

    if (m_editor == widget) {
        // Require takeEditor() before switching ownership policy so lifetime changes stay explicit.
        return !widget || m_editorOwnership == ownership;
    }

    releaseEditorInternal(true, true);
    m_editor = widget;
    m_editorOriginalParent = widget ? widget->parentWidget() : nullptr;
    m_editorOriginalAccessibleName = widget ? widget->accessibleName() : QString();
    m_editorManagedAccessibleName = m_editorOriginalAccessibleName;
    m_editorAccessibleNameManaged = widget && m_editorOriginalAccessibleName.isEmpty();
    m_editorOriginalAccessibleDescription = widget ? widget->accessibleDescription() : QString();
    m_editorManagedAccessibleDescription = m_editorOriginalAccessibleDescription;
    m_editorAccessibleDescriptionManaged = widget && m_editorOriginalAccessibleDescription.isEmpty();
    const WidgetOwnership previousOwnership = m_editorOwnership;
    m_editorOwnership = widget ? ownership : WidgetOwnership::Borrowed;

    if (widget) {
        widget->setParent(m_editorHost);
        if (auto* hostLayout = m_editorHost->layout())
            hostLayout->addWidget(widget);
        widget->show();
        m_editorDestroyedConnection = connect(widget, &QObject::destroyed, this, [this]() { handleEditorDestroyed(); });
        setFocusProxy(widget);
        m_caption->setBuddy(widget);
    } else {
        setFocusProxy(nullptr);
        m_caption->setBuddy(nullptr);
    }
    syncFocusTarget();

    updateAccessible();
    emit editorChanged(m_editor.data());
    if (previousOwnership != m_editorOwnership)
        emit editorOwnershipChanged(m_editorOwnership);
    return true;
}

QWidget* Field::takeEditor()
{
    QWidget* editor = m_editor.data();
    if (!editor)
        return nullptr;

    QObject::disconnect(m_editorDestroyedConnection);
    m_editorDestroyedConnection = QMetaObject::Connection();
    restoreFocusTargetAccessibleMetadata(m_editorFocusTarget.data());
    restoreEditorAccessibleMetadata(editor);
    m_editor = nullptr;
    m_editorOriginalParent = nullptr;
    const WidgetOwnership previousOwnership = m_editorOwnership;
    m_editorOwnership = WidgetOwnership::Borrowed;
    setFocusProxy(nullptr);
    m_caption->setBuddy(nullptr);
    editor->setParent(nullptr);
    updateAccessible();
    emit editorChanged(nullptr);
    if (previousOwnership != m_editorOwnership)
        emit editorOwnershipChanged(m_editorOwnership);
    return editor;
}

void Field::releaseEditor()
{
    if (!m_editor)
        return;

    const WidgetOwnership previousOwnership = m_editorOwnership;
    releaseEditorInternal(true, true);
    updateAccessible();
    emit editorChanged(nullptr);
    if (previousOwnership != m_editorOwnership)
        emit editorOwnershipChanged(m_editorOwnership);
}

void Field::onThemeUpdated()
{
    if (auto* root = layout())
        root->setSpacing(themeSpacing().gap.normal);
    if (m_captionRow) {
        if (auto* captionLayout = m_captionRow->layout())
            captionLayout->setSpacing(themeSpacing().gap.tight);
    }
    if (m_statusRow) {
        if (auto* statusLayout = m_statusRow->layout())
            statusLayout->setSpacing(themeSpacing().gap.tight);
    }
    applyStatusColor();
    update();
}

void Field::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::EnabledChange)
        applyStatusColor();
}

void Field::releaseEditorInternal(bool deleteOwned, bool restoreParent)
{
    QWidget* editor = m_editor.data();
    if (!editor) {
        restoreFocusTargetAccessibleMetadata(m_editorFocusTarget.data());
        return;
    }

    QObject::disconnect(m_editorDestroyedConnection);
    m_editorDestroyedConnection = QMetaObject::Connection();
    restoreFocusTargetAccessibleMetadata(m_editorFocusTarget.data());
    restoreEditorAccessibleMetadata(editor);
    m_editor = nullptr;
    QWidget* originalParent = m_editorOriginalParent.data();
    m_editorOriginalParent = nullptr;
    const WidgetOwnership ownership = m_editorOwnership;
    m_editorOwnership = WidgetOwnership::Borrowed;
    setFocusProxy(nullptr);
    m_caption->setBuddy(nullptr);

    if (ownership == WidgetOwnership::Owned) {
        if (deleteOwned)
            delete editor;
        return;
    }

    if (!restoreParent)
        return;

    if (ownership == WidgetOwnership::Reparented)
        editor->setParent(originalParent);
    else
        editor->setParent(nullptr);
}

void Field::handleEditorDestroyed()
{
    m_editorDestroyedConnection = QMetaObject::Connection();
    QObject::disconnect(m_focusTargetDestroyedConnection);
    m_focusTargetDestroyedConnection = QMetaObject::Connection();
    m_editor = nullptr;
    m_editorOriginalParent = nullptr;
    m_editorOriginalAccessibleName.clear();
    m_editorManagedAccessibleName.clear();
    m_editorAccessibleNameManaged = false;
    m_editorOriginalAccessibleDescription.clear();
    m_editorManagedAccessibleDescription.clear();
    m_editorAccessibleDescriptionManaged = false;
    m_editorFocusTarget = nullptr;
    m_focusTargetOriginalAccessibleName.clear();
    m_focusTargetManagedAccessibleName.clear();
    m_focusTargetAccessibleNameManaged = false;
    m_focusTargetOriginalAccessibleDescription.clear();
    m_focusTargetManagedAccessibleDescription.clear();
    m_focusTargetAccessibleDescriptionManaged = false;
    const WidgetOwnership previousOwnership = m_editorOwnership;
    m_editorOwnership = WidgetOwnership::Borrowed;
    setFocusProxy(nullptr);
    m_caption->setBuddy(nullptr);
    updateAccessible();
    emit editorChanged(nullptr);
    if (previousOwnership != m_editorOwnership)
        emit editorOwnershipChanged(m_editorOwnership);
}

void Field::updateCaption()
{
    m_caption->setText(m_labelText);
    m_caption->setVisible(!m_labelText.isEmpty());
    m_requiredMark->setVisible(m_required && !m_labelText.isEmpty());
    m_captionRow->setVisible(!m_labelText.isEmpty());
    applyStatusColor();
}

void Field::updateHelperAndStatus()
{
    m_helper->setText(m_helperText);
    m_helper->setVisible(!m_helperText.isEmpty() && m_validationMessage.isEmpty());
    m_status->setText(m_validationMessage);
    const bool hasStatus = !m_validationMessage.isEmpty();
    m_status->setVisible(hasStatus);
    m_statusRow->setVisible(hasStatus);
    applyStatusColor();
}

void Field::applyStatusColor()
{
    const Colors& colors = themeColorsRef();
    const bool enabled = isEnabled();
    m_requiredMark->setStyleSheet(colorCss(enabled ? colors.systemCritical : colors.textDisabled));
    const bool showIcon = !m_validationMessage.isEmpty() && m_validationState != ValidationState::None
        && m_validationState != ValidationState::Validating;
    const QColor effectiveStatusColor = enabled ? statusColor() : colors.textDisabled;
    m_statusIcon->setGlyph(showIcon ? statusGlyph() : QString());
    m_statusIcon->setColor(effectiveStatusColor);
    m_statusIcon->setVisible(showIcon);
    m_status->setStyleSheet(colorCss(effectiveStatusColor));
}

void Field::syncFocusTarget()
{
    QWidget* nextTarget = resolveFocusTarget(m_editor.data());
    if (nextTarget == m_editorFocusTarget.data())
        return;
    restoreFocusTargetAccessibleMetadata(m_editorFocusTarget.data());
    m_editorFocusTarget = nextTarget;
    if (!nextTarget)
        return;
    m_focusTargetOriginalAccessibleName = nextTarget->accessibleName();
    m_focusTargetManagedAccessibleName = m_focusTargetOriginalAccessibleName;
    m_focusTargetAccessibleNameManaged = m_focusTargetOriginalAccessibleName.isEmpty();
    m_focusTargetOriginalAccessibleDescription = nextTarget->accessibleDescription();
    m_focusTargetManagedAccessibleDescription = m_focusTargetOriginalAccessibleDescription;
    m_focusTargetAccessibleDescriptionManaged = m_focusTargetOriginalAccessibleDescription.isEmpty();
    m_focusTargetDestroyedConnection = connect(nextTarget, &QObject::destroyed, this, [this]() {
        m_focusTargetDestroyedConnection = QMetaObject::Connection();
        m_editorFocusTarget = nullptr;
        m_focusTargetOriginalAccessibleName.clear();
        m_focusTargetManagedAccessibleName.clear();
        m_focusTargetAccessibleNameManaged = false;
        m_focusTargetOriginalAccessibleDescription.clear();
        m_focusTargetManagedAccessibleDescription.clear();
        m_focusTargetAccessibleDescriptionManaged = false;
    });
}

void Field::updateAccessible()
{
    if (accessibleName() != m_labelText) {
        setAccessibleName(m_labelText);
        fluentNotifyAccessibleNameChanged(this);
    }
    QStringList parts;
    if (!m_helperText.isEmpty())
        parts.append(m_helperText);
    if (!m_validationMessage.isEmpty())
        parts.append(m_validationMessage);
    const QString description = parts.join(QLatin1Char('\n'));
    if (accessibleDescription() != description) {
        setAccessibleDescription(description);
        fluentNotifyAccessibleDescriptionChanged(this);
    }

    syncFocusTarget();
    syncManagedAccessibleProperty(m_editor.data(), m_labelText, m_editorAccessibleNameManaged,
        m_editorOriginalAccessibleName, m_editorManagedAccessibleName, false);
    syncManagedAccessibleProperty(m_editor.data(), description, m_editorAccessibleDescriptionManaged,
        m_editorOriginalAccessibleDescription, m_editorManagedAccessibleDescription, true);
    syncManagedAccessibleProperty(m_editorFocusTarget.data(), m_labelText, m_focusTargetAccessibleNameManaged,
        m_focusTargetOriginalAccessibleName, m_focusTargetManagedAccessibleName, false);
    syncManagedAccessibleProperty(m_editorFocusTarget.data(), description, m_focusTargetAccessibleDescriptionManaged,
        m_focusTargetOriginalAccessibleDescription, m_focusTargetManagedAccessibleDescription, true);
}

void Field::restoreEditorAccessibleMetadata(QWidget* editor)
{
    if (editor && m_editorAccessibleNameManaged && editor->accessibleName() == m_editorManagedAccessibleName)
        editor->setAccessibleName(m_editorOriginalAccessibleName);
    if (editor && m_editorAccessibleDescriptionManaged
        && editor->accessibleDescription() == m_editorManagedAccessibleDescription) {
        editor->setAccessibleDescription(m_editorOriginalAccessibleDescription);
    }
    m_editorOriginalAccessibleName.clear();
    m_editorManagedAccessibleName.clear();
    m_editorAccessibleNameManaged = false;
    m_editorOriginalAccessibleDescription.clear();
    m_editorManagedAccessibleDescription.clear();
    m_editorAccessibleDescriptionManaged = false;
}

void Field::restoreFocusTargetAccessibleMetadata(QWidget* target)
{
    QObject::disconnect(m_focusTargetDestroyedConnection);
    m_focusTargetDestroyedConnection = QMetaObject::Connection();
    if (target && m_focusTargetAccessibleNameManaged && target->accessibleName() == m_focusTargetManagedAccessibleName)
        target->setAccessibleName(m_focusTargetOriginalAccessibleName);
    if (target && m_focusTargetAccessibleDescriptionManaged
        && target->accessibleDescription() == m_focusTargetManagedAccessibleDescription) {
        target->setAccessibleDescription(m_focusTargetOriginalAccessibleDescription);
    }
    m_editorFocusTarget = nullptr;
    m_focusTargetOriginalAccessibleName.clear();
    m_focusTargetManagedAccessibleName.clear();
    m_focusTargetAccessibleNameManaged = false;
    m_focusTargetOriginalAccessibleDescription.clear();
    m_focusTargetManagedAccessibleDescription.clear();
    m_focusTargetAccessibleDescriptionManaged = false;
}

QColor Field::statusColor() const
{
    const Colors& colors = themeColorsRef();
    switch (m_validationState) {
    case ValidationState::Error:
        return colors.systemCritical;
    case ValidationState::Warning:
        return colors.systemCaution;
    case ValidationState::Success:
        return colors.systemSuccess;
    case ValidationState::Validating:
        return colors.systemInfo;
    case ValidationState::None:
        break;
    }
    return colors.textSecondary;
}

QString Field::statusGlyph() const
{
    switch (m_validationState) {
    case ValidationState::Error:
        return Typography::Icons::ErrorBadge12;
    case ValidationState::Warning:
        return Typography::Icons::ImportantBadge12;
    case ValidationState::Success:
        return Typography::Icons::CheckmarkBadge12;
    case ValidationState::None:
    case ValidationState::Validating:
        break;
    }
    return QString();
}

} // namespace fluent::layout
