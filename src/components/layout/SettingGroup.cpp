#include "components/layout/SettingGroup.h"

#include <QAccessible>
#include <QAccessibleWidget>
#include <QEvent>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "compatibility/AccessibilityCompat.h"
#include "components/layout/SettingAccessibility_p.h"
#include "components/textfields/Label.h"
#include "design/Spacing.h"
#include "design/Typography.h"

namespace fluent::layout {

#if QT_CONFIG(accessibility)
class SettingGroupAccessible final : public QAccessibleWidget {
public:
    explicit SettingGroupAccessible(SettingGroup* group) : QAccessibleWidget(group, QAccessible::Grouping) {}
};
#endif

namespace {

#if QT_CONFIG(accessibility)
QAccessibleInterface* settingGroupAccessibilityFactory(const QString&, QObject* object)
{
    if (auto* group = qobject_cast<SettingGroup*>(object))
        return new SettingGroupAccessible(group);
    return nullptr;
}

void ensureSettingGroupAccessibilityFactory()
{
    static const bool installed = []() {
        QAccessible::installFactory(settingGroupAccessibilityFactory);
        return true;
    }();
    Q_UNUSED(installed)
}
#else
void ensureSettingGroupAccessibilityFactory() {}
#endif

} // namespace

SettingGroup::SettingGroup(QWidget* parent) : QWidget(parent), m_cardSpacing(::Spacing::XSmall)
{
    ensureSettingGroupAccessibilityFactory();
    setObjectName(QStringLiteral("fluentSettingGroup"));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    m_outerLayout = new QVBoxLayout(this);
    m_outerLayout->setContentsMargins(0, 0, 0, 0);
    m_outerLayout->setSpacing(0);
    m_outerLayout->setSizeConstraint(QLayout::SetMinimumSize);

    m_headerWidget = new QWidget(this);
    m_headerWidget->setObjectName(QStringLiteral("fluentSettingGroupHeader"));
    m_headerLayout = new QVBoxLayout(m_headerWidget);
    m_headerLayout->setContentsMargins(0, 0, 0, 0);
    m_headerLayout->setSpacing(2);

    m_titleLabel = new textfields::Label(m_headerWidget);
    m_titleLabel->setObjectName(QStringLiteral("fluentSettingGroupTitle"));
    m_titleLabel->setFluentTypography(Typography::FontRole::BodyStrong);
    m_titleLabel->setWordWrap(true);
    m_titleLabel->hide();

    m_descriptionLabel = new textfields::Label(m_headerWidget);
    m_descriptionLabel->setObjectName(QStringLiteral("fluentSettingGroupDescription"));
    m_descriptionLabel->setFluentTypography(Typography::FontRole::Caption);
    m_descriptionLabel->setWordWrap(true);
    m_descriptionLabel->hide();

    m_headerLayout->addWidget(m_titleLabel);
    m_headerLayout->addWidget(m_descriptionLabel);
    m_headerWidget->hide();

    m_itemsLayout = new QVBoxLayout();
    m_itemsLayout->setContentsMargins(0, 0, 0, 0);
    m_itemsLayout->setSpacing(m_cardSpacing);

    m_outerLayout->addWidget(m_headerWidget);
    m_outerLayout->addLayout(m_itemsLayout);

    updateHeaderAppearance();
    updateHeaderVisibility();
    updateAccessible();
}

SettingGroup::SettingGroup(const QString& title, const QString& description, QWidget* parent) : SettingGroup(parent)
{
    setTitle(title);
    setDescription(description);
}

SettingGroup::~SettingGroup()
{
    for (int index = m_cards.size() - 1; index >= 0; --index)
        releaseCardInternal(index, false, true, false);
}

void SettingGroup::setTitle(const QString& title)
{
    if (m_title == title)
        return;

    m_title = title;
    m_titleLabel->setText(m_title);
    updateHeaderVisibility();
    updateAccessible();
    updateGeometry();
    emit titleChanged(m_title);
}

void SettingGroup::setDescription(const QString& description)
{
    if (m_description == description)
        return;

    m_description = description;
    m_descriptionLabel->setText(m_description);
    updateHeaderVisibility();
    updateAccessible();
    updateGeometry();
    emit descriptionChanged(m_description);
}

void SettingGroup::setCardSpacing(int spacing)
{
    const int normalized = qMax(0, spacing);
    if (m_cardSpacing == normalized)
        return;

    m_cardSpacing = normalized;
    m_itemsLayout->setSpacing(m_cardSpacing);
    m_itemsLayout->activate();
    updateGeometry();
    emit cardSpacingChanged(m_cardSpacing);
}

QWidget* SettingGroup::cardAt(int index) const
{
    if (index < 0 || index >= m_cards.size())
        return nullptr;
    return m_cards.at(index).card.data();
}

int SettingGroup::indexOf(const QWidget* card) const
{
    if (!card)
        return -1;
    for (int index = 0; index < m_cards.size(); ++index) {
        if (m_cards.at(index).identity == card)
            return index;
    }
    return -1;
}

WidgetOwnership SettingGroup::cardOwnershipAt(int index) const
{
    if (index < 0 || index >= m_cards.size())
        return WidgetOwnership::Borrowed;
    return m_cards.at(index).ownership;
}

bool SettingGroup::addCard(QWidget* card)
{
    return addCard(card, WidgetOwnership::Borrowed);
}

bool SettingGroup::addCard(QWidget* card, WidgetOwnership ownership)
{
    return insertCard(m_cards.size(), card, ownership);
}

bool SettingGroup::insertCard(int index, QWidget* card)
{
    return insertCard(index, card, WidgetOwnership::Borrowed);
}

bool SettingGroup::insertCard(int index, QWidget* card, WidgetOwnership ownership)
{
    if (!card || card == this || card->isAncestorOf(this) || indexOf(card) >= 0)
        return false;

    QPointer<SettingGroup> selfGuard(this);
    QPointer<QWidget> cardGuard(card);
    CardRecord record;
    record.identity = card;
    record.card = card;
    record.originalParent = card->parentWidget();
    record.ownership = ownership;
    card->setParent(this);
    if (!selfGuard || !cardGuard || card->parentWidget() != this || indexOf(card) >= 0)
        return false;
    const int normalizedIndex = qBound(0, index, m_cards.size());
    record.destroyedConnection = connect(card, &QObject::destroyed, this, [this, card]() {
        handleCardDestroyed(card);
    });

    card->installEventFilter(this);
    m_itemsLayout->insertWidget(normalizedIndex, card);
    m_cards.insert(normalizedIndex, record);
    card->show();

    updateHeaderVisibility();
    updateGeometry();
    emit countChanged(m_cards.size());
    if (selfGuard && cardGuard && indexOf(card) >= 0)
        emit cardAdded(indexOf(card), card);
    return true;
}

QWidget* SettingGroup::takeCard(int index)
{
    if (index < 0 || index >= m_cards.size())
        return nullptr;
    m_cards[index].ownership = WidgetOwnership::Borrowed;
    return releaseCardInternal(index, false, false, true);
}

bool SettingGroup::releaseCard(int index)
{
    if (index < 0 || index >= m_cards.size())
        return false;
    releaseCardInternal(index, true, true, true);
    return true;
}

void SettingGroup::clearCards()
{
    while (!m_cards.isEmpty())
        releaseCard(m_cards.size() - 1);
}

QSize SettingGroup::sizeHint() const
{
    return m_outerLayout ? m_outerLayout->sizeHint() : QWidget::sizeHint();
}

QSize SettingGroup::minimumSizeHint() const
{
    return m_outerLayout ? m_outerLayout->minimumSize() : QWidget::minimumSizeHint();
}

bool SettingGroup::hasHeightForWidth() const
{
    return m_outerLayout ? m_outerLayout->hasHeightForWidth() : QWidget::hasHeightForWidth();
}

int SettingGroup::heightForWidth(int width) const
{
    return m_outerLayout && m_outerLayout->hasHeightForWidth()
        ? m_outerLayout->heightForWidth(width)
        : QWidget::heightForWidth(width);
}

void SettingGroup::onThemeUpdated()
{
    updateHeaderAppearance();
    update();
}

bool SettingGroup::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::ParentChange && watched->parent() != this) {
        auto* card = qobject_cast<QWidget*>(watched);
        const int index = indexOf(card);
        if (index >= 0) {
            QPointer<QObject> guard(watched);
            releaseCardInternal(index, false, false, true);
            return guard.isNull();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SettingGroup::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::EnabledChange)
        updateHeaderAppearance();
}

void SettingGroup::updateHeaderAppearance()
{
    const bool enabled = isEnabled();
    m_titleLabel->setTextColorRole(
        enabled ? textfields::Label::TextColorRole::Primary : textfields::Label::TextColorRole::Disabled);
    m_descriptionLabel->setTextColorRole(
        enabled ? textfields::Label::TextColorRole::Secondary : textfields::Label::TextColorRole::Disabled);
}

void SettingGroup::updateHeaderVisibility()
{
    const bool hasTitle = !m_title.isEmpty();
    const bool hasDescription = !m_description.isEmpty();
    const bool hasHeader = hasTitle || hasDescription;
    m_titleLabel->setVisible(hasTitle);
    m_descriptionLabel->setVisible(hasDescription);
    m_headerWidget->setVisible(hasHeader);
    m_headerLayout->setContentsMargins(0, 0, 0, (hasHeader && !m_cards.isEmpty()) ? ::Spacing::Small : 0);
}

void SettingGroup::updateAccessible()
{
    detail::syncManagedAccessibleProperty(this, m_title, m_accessibleNameManaged, m_originalAccessibleName,
        m_managedAccessibleName, false);
    detail::syncManagedAccessibleProperty(this, m_description, m_accessibleDescriptionManaged,
        m_originalAccessibleDescription, m_managedAccessibleDescription, true);
}

void SettingGroup::handleCardDestroyed(QWidget* identity)
{
    const int index = indexOf(identity);
    if (index < 0)
        return;
    CardRecord record = m_cards.takeAt(index);
    QObject::disconnect(record.destroyedConnection);
    updateHeaderVisibility();
    updateGeometry();
    QPointer<SettingGroup> selfGuard(this);
    emit countChanged(m_cards.size());
    if (selfGuard)
        emit cardRemoved(index, nullptr);
}

QWidget* SettingGroup::releaseCardInternal(int index, bool deleteOwned, bool restoreParent, bool emitSignals)
{
    CardRecord record = m_cards.takeAt(index);
    QWidget* card = record.card.data();
    QObject::disconnect(record.destroyedConnection);

    if (card) {
        card->removeEventFilter(this);
        m_itemsLayout->removeWidget(card);
        if (card->parentWidget() == this)
            card->hide();
    }

    updateHeaderVisibility();
    updateGeometry();

    QPointer<QWidget> cardGuard(card);
    QPointer<SettingGroup> selfGuard(this);
    if (emitSignals) {
        emit countChanged(m_cards.size());
        if (selfGuard)
            emit cardRemoved(index, cardGuard.data());
        card = cardGuard.data();
    }

    if (card && selfGuard && card->parentWidget() == selfGuard && selfGuard->indexOf(card) < 0) {
        if (record.ownership == WidgetOwnership::Owned) {
            if (deleteOwned) {
                delete card;
                card = nullptr;
            }
        } else if (restoreParent && record.ownership == WidgetOwnership::Reparented) {
            card->setParent(record.originalParent.data());
        } else {
            card->setParent(nullptr);
        }
    }
    return card;
}

} // namespace fluent::layout
