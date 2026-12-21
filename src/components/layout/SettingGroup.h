#ifndef FLUENTQT_COMPONENTS_LAYOUT_SETTINGGROUP_H
#define FLUENTQT_COMPONENTS_LAYOUT_SETTINGGROUP_H

#include "../../compatibility/LibraryExport.h"
#include <QMetaObject>
#include <QPointer>
#include <QString>
#include <QVector>
#include <QWidget>

#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"
#include "../foundation/WidgetOwnership.h"

class QEvent;
class QVBoxLayout;

namespace fluent::textfields {
class Label;
}

namespace fluent::layout {

/**
 * @brief Windows 11-style vertical settings section with header text and separated rounded cards.
 * zh_CN: Win11 风格垂直设置分组容器，上方显示分组标题与说明，下方按固定间距堆叠独立圆角卡片。
 *
 * Cards default to WidgetOwnership::Borrowed; pass WidgetOwnership::Owned or Reparented to
 * control cleanup on releaseCard(), clearCards(), or group destruction. Moving a card to
 * another parent removes it from this group and transfers responsibility to its new host.
 * zh_CN: 卡片默认借用，也可指定 Owned 或 Reparented。更换父控件会解除旧分组的记录和清理责任。
 */
class FLUENT_QT_EXPORT SettingGroup : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged)
    Q_PROPERTY(int cardSpacing READ cardSpacing WRITE setCardSpacing NOTIFY cardSpacingChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit SettingGroup(QWidget* parent = nullptr);

    /**
     * @brief Constructs a SettingGroup with a section title and optional description.
     * zh_CN: 使用分组标题和可选说明文字构造 SettingGroup。
     */
    explicit SettingGroup(const QString& title, const QString& description = QString(), QWidget* parent = nullptr);

    ~SettingGroup() override;

    QString title() const { return m_title; }
    void setTitle(const QString& title);

    QString description() const { return m_description; }
    void setDescription(const QString& description);

    /**
     * @brief Vertical spacing in pixels between stacked cards (default 4px; clamped >= 0).
     * zh_CN: 堆叠卡片之间的垂直间距（像素，默认 4px，最小为 0）。
     */
    int cardSpacing() const { return m_cardSpacing; }
    void setCardSpacing(int spacing);

    int count() const { return m_cards.size(); }
    QWidget* cardAt(int index) const;
    int indexOf(const QWidget* card) const;
    WidgetOwnership cardOwnershipAt(int index) const;

    /**
     * @brief Appends a card widget using WidgetOwnership::Borrowed (caller retains ownership).
     * zh_CN: 追加一张卡片控件（默认按 WidgetOwnership::Borrowed 管理）。
     */
    bool addCard(QWidget* card);

    /**
     * @brief Appends a card widget with an explicit WidgetOwnership cleanup policy.
     * zh_CN: 追加一张卡片控件并指定其 WidgetOwnership 清理策略。
     */
    bool addCard(QWidget* card, WidgetOwnership ownership);

    /**
     * @brief Inserts a card widget at index using WidgetOwnership::Borrowed.
     * zh_CN: 在指定索引处插入卡片控件（默认按 WidgetOwnership::Borrowed 管理）。
     */
    bool insertCard(int index, QWidget* card);

    /**
     * @brief Inserts a card widget at index with an explicit WidgetOwnership cleanup policy.
     * zh_CN: 在指定索引处插入卡片控件并指定其 WidgetOwnership 清理策略。
     */
    bool insertCard(int index, QWidget* card, WidgetOwnership ownership);

    /**
     * @brief Detaches and returns the card at index without applying its recorded WidgetOwnership cleanup.
     * zh_CN: 移出并返回指定索引处的卡片控件，且不触发原有 WidgetOwnership 的清理策略。
     */
    QWidget* takeCard(int index);

    /**
     * @brief Removes the card at index and applies its recorded WidgetOwnership cleanup policy.
     * zh_CN: 移除指定索引处的卡片控件，并按其记录的 WidgetOwnership 策略解除、归还或销毁。
     */
    bool releaseCard(int index);

    /**
     * @brief Removes all cards and cleans up each according to its recorded WidgetOwnership policy.
     * zh_CN: 移除全部分组卡片，并按各自记录的 WidgetOwnership 策略执行清理。
     */
    void clearCards();

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    void onThemeUpdated() override;

signals:
    void titleChanged(const QString& title);
    void descriptionChanged(const QString& description);
    void cardSpacingChanged(int spacing);
    void countChanged(int count);
    void cardAdded(int index, QWidget* card);
    void cardRemoved(int index, QWidget* card);

protected:
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct CardRecord {
        QWidget* identity = nullptr;
        QPointer<QWidget> card;
        QPointer<QWidget> originalParent;
        WidgetOwnership ownership = WidgetOwnership::Borrowed;
        QMetaObject::Connection destroyedConnection;
    };

    void updateHeaderAppearance();
    void updateHeaderVisibility();
    void updateAccessible();
    void handleCardDestroyed(QWidget* identity);
    QWidget* releaseCardInternal(int index, bool deleteOwned, bool restoreParent, bool emitSignals);

    QString m_title;
    QString m_description;
    int m_cardSpacing = 0;

    QVBoxLayout* m_outerLayout = nullptr;
    QWidget* m_headerWidget = nullptr;
    QVBoxLayout* m_headerLayout = nullptr;
    textfields::Label* m_titleLabel = nullptr;
    textfields::Label* m_descriptionLabel = nullptr;
    QVBoxLayout* m_itemsLayout = nullptr;
    QVector<CardRecord> m_cards;

    QString m_originalAccessibleName;
    QString m_managedAccessibleName;
    bool m_accessibleNameManaged = true;
    QString m_originalAccessibleDescription;
    QString m_managedAccessibleDescription;
    bool m_accessibleDescriptionManaged = true;
};

} // namespace fluent::layout

#endif // FLUENTQT_COMPONENTS_LAYOUT_SETTINGGROUP_H
