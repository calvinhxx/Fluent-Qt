#ifndef FLUENTQT_COMPONENTS_LAYOUT_SETTINGCARD_H
#define FLUENTQT_COMPONENTS_LAYOUT_SETTINGCARD_H

#include "../../compatibility/LibraryExport.h"
#include <QMetaObject>
#include <QMetaType>
#include <QPointer>
#include <QString>

#include "../foundation/WidgetOwnership.h"
#include "Card.h"
#include "../../compatibility/InputEventCompat.h"

class QFocusEvent;
class QGridLayout;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QResizeEvent;
class QVBoxLayout;

namespace fluent {
class FontIcon;
}

namespace fluent::textfields {
class Label;
}

namespace fluent::layout {

/**
 * @brief Windows 11-style single-row settings card with optional leading icon, description,
 * trailing action widget, navigation chevron, and responsive narrow stacking.
 * zh_CN: Win11 风格单行设置项卡片，支持前置图标、标题与说明、尾随操作控件、可点击导航态及窄屏自动换行。
 *
 * Trailing action widgets follow WidgetOwnership: Borrowed detaches on release/destruction,
 * Reparented restores the original parent, and Owned destroys the widget with the card.
 * zh_CN: 尾随控件的生命周期遵循 WidgetOwnership：Borrowed 在释放或销毁时解除挂载，
 * Reparented 恢复原父级，Owned 随卡片一起销毁。
 */
class FLUENT_QT_EXPORT SettingCard : public Card {
    Q_OBJECT
    Q_PROPERTY(QString iconGlyph READ iconGlyph WRITE setIconGlyph NOTIFY iconGlyphChanged)
    Q_PROPERTY(QString iconFontFamily READ iconFontFamily WRITE setIconFontFamily NOTIFY iconFontFamilyChanged)
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString description READ description WRITE setDescription NOTIFY descriptionChanged)
    Q_PROPERTY(Qt::TextFormat textFormat READ textFormat WRITE setTextFormat NOTIFY textFormatChanged)
    Q_PROPERTY(bool clickable READ isClickable WRITE setClickable NOTIFY clickableChanged)
    Q_PROPERTY(QString actionIconGlyph READ actionIconGlyph WRITE setActionIconGlyph NOTIFY actionIconGlyphChanged)
    Q_PROPERTY(LayoutMode layoutMode READ layoutMode WRITE setLayoutMode NOTIFY layoutModeChanged)
    Q_PROPERTY(int stackThreshold READ stackThreshold WRITE setStackThreshold NOTIFY stackThresholdChanged)
    Q_PROPERTY(bool stacked READ isStacked NOTIFY stackedChanged)
    Q_PROPERTY(QWidget* actionWidget READ actionWidget WRITE setActionWidget NOTIFY actionWidgetChanged)

public:
    /**
     * @brief Controls when the trailing action widget moves to a second row below the description.
     * zh_CN: 控制尾随操作控件何时从右侧折行至说明文字下方。
     */
    enum class LayoutMode { Automatic, Inline, Stacked };
    Q_ENUM(LayoutMode)

    explicit SettingCard(QWidget* parent = nullptr);

    /**
     * @brief Constructs a SettingCard with an icon glyph/name, title, and optional description.
     * zh_CN: 使用图标、标题和可选说明文字构造 SettingCard。
     */
    SettingCard(const QString& iconGlyph,
        const QString& title,
        const QString& description = QString(),
        QWidget* parent = nullptr);

    ~SettingCard() override;

    QString iconGlyph() const { return m_iconGlyph; }
    void setIconGlyph(const QString& glyph);

    /**
     * @brief Sets a custom icon font family for the leading icon; empty restores bundled Fluent icons.
     * zh_CN: 为前置图标设置自定义字体族；传空字符串恢复内置 Fluent 图标。
     */
    QString iconFontFamily() const { return m_iconFontFamily; }
    void setIconFontFamily(const QString& family);

    QString title() const { return m_title; }
    void setTitle(const QString& title);

    /** @brief Text format of both labels. Use Qt::PlainText for untrusted input.
     * zh_CN: 标题和描述共同使用的文本格式。外部输入应使用 Qt::PlainText。 */
    Qt::TextFormat textFormat() const;
    void setTextFormat(Qt::TextFormat format);

    QString description() const { return m_description; }
    void setDescription(const QString& description);

    /**
     * @brief Enables full-card hover/pressed feedback, keyboard focus/activation, trailing chevron, and clicked().
     * zh_CN: 开启整卡悬浮/按压反馈、键盘聚焦与激活、右侧导航图标以及 clicked() 信号。
     */
    bool isClickable() const { return m_clickable; }
    void setClickable(bool clickable);

    /**
     * @brief Glyph/name shown on the trailing indicator when clickable is true; empty hides the indicator.
     * zh_CN: clickable 为 true 时右侧显示的指示图标；传空字符串可隐藏。
     */
    QString actionIconGlyph() const { return m_actionIconGlyph; }
    void setActionIconGlyph(const QString& glyph);

    LayoutMode layoutMode() const { return m_layoutMode; }
    void setLayoutMode(LayoutMode mode);

    /**
     * @brief Width threshold (px) below which Automatic mode stacks actionWidget onto a second row.
     * zh_CN: Automatic 模式下卡片宽度小于该阈值（像素）时，将 actionWidget 折行显示。
     */
    int stackThreshold() const { return m_stackThreshold; }
    void setStackThreshold(int threshold);

    /**
     * @brief Reports whether actionWidget is currently placed on the stacked second row.
     * zh_CN: 返回当前是否处于窄屏折行布局（无 actionWidget 时恒为 false）。
     */
    bool isStacked() const { return m_stacked; }

    QWidget* actionWidget() const { return m_actionWidget.data(); }

    /**
     * @brief Attaches a trailing action widget using WidgetOwnership::Borrowed.
     * zh_CN: 以 WidgetOwnership::Borrowed 挂载尾随控件。
     */
    void setActionWidget(QWidget* widget);

    /**
     * @brief Attaches a trailing action widget. Moving it to a different parent releases this card's ownership.
     * zh_CN: 按指定所有权挂载尾随控件。更换父控件会解除本卡片的所有权。
     */
    bool setActionWidget(QWidget* widget, WidgetOwnership ownership);

    /**
     * @brief Detaches and returns the current action widget without applying its recorded WidgetOwnership cleanup.
     * zh_CN: 解除并返回当前尾随控件，且不触发原有 WidgetOwnership 的清理策略。
     */
    QWidget* takeActionWidget();

    /**
     * @brief Removes the current action widget and applies its recorded WidgetOwnership cleanup policy.
     * zh_CN: 移除当前尾随控件并按其记录的 WidgetOwnership 策略执行清理。
     */
    void releaseActionWidget();

    WidgetOwnership actionOwnership() const { return m_actionOwnership; }

    /**
     * @brief Programmatically activates the card when clickable and enabled.
     * zh_CN: 在 clickable 且启用时以编程方式触发 clicked() 信号。
     */
    Q_INVOKABLE void click();

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    void onThemeUpdated() override;

signals:
    void iconGlyphChanged(const QString& glyph);
    void iconFontFamilyChanged(const QString& family);
    void titleChanged(const QString& title);
    void textFormatChanged(Qt::TextFormat format);
    void descriptionChanged(const QString& description);
    void clickableChanged(bool clickable);
    void actionIconGlyphChanged(const QString& glyph);
    void layoutModeChanged(LayoutMode mode);
    void stackThresholdChanged(int threshold);
    void stackedChanged(bool stacked);
    void actionWidgetChanged(QWidget* widget);
    void actionOwnershipChanged(WidgetOwnership ownership);
    void clicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void enterEvent(FluentEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    friend class SettingCardAccessible;

    QColor resolveBaseSurfaceColor() const;
    void updateVisualAppearance();
    void updateResponsiveLayout(bool actionChanged = false);
    void rebuildGridLayout();
    void updateMinimumHeightFloor();
    void updateAccessible();
    void syncActionAccessibleMetadata();
    void restoreActionAccessibleMetadata(QWidget* widget);
    void restoreFocusTargetAccessibleMetadata(QWidget* target);
    void releaseActionWidgetInternal(bool deleteOwned, bool restoreParent);
    void handleActionWidgetDestroyed();
    bool isInteractiveChildAt(const QPoint& pos) const;

    static constexpr int kDefaultStackThreshold = 520;
    static constexpr int kCompactMinHeight = 56;
    static constexpr int kDetailedMinHeight = 68;
    static constexpr int kLeadingIconExtent = 24;
    static constexpr int kActionIconExtent = 20;

    QString m_iconGlyph;
    QString m_iconFontFamily;
    QString m_title;
    QString m_description;
    QString m_actionIconGlyph;
    LayoutMode m_layoutMode = LayoutMode::Automatic;
    int m_stackThreshold = kDefaultStackThreshold;

    bool m_clickable = false;
    bool m_stacked = false;
    bool m_hovered = false;
    bool m_pressed = false;
    bool m_keyboardFocusVisible = false;

    QGridLayout* m_gridLayout = nullptr;
    FontIcon* m_iconView = nullptr;
    QWidget* m_textColumn = nullptr;
    QVBoxLayout* m_textLayout = nullptr;
    textfields::Label* m_titleLabel = nullptr;
    textfields::Label* m_descriptionLabel = nullptr;
    FontIcon* m_actionIconView = nullptr;

    QPointer<QWidget> m_actionWidget;
    QPointer<QWidget> m_actionOriginalParent;
    WidgetOwnership m_actionOwnership = WidgetOwnership::Borrowed;
    QMetaObject::Connection m_actionDestroyedConnection;

    QString m_cardOriginalAccessibleName;
    QString m_cardManagedAccessibleName;
    bool m_cardAccessibleNameManaged = true;
    QString m_cardOriginalAccessibleDescription;
    QString m_cardManagedAccessibleDescription;
    bool m_cardAccessibleDescriptionManaged = true;

    QString m_actionOriginalAccessibleName;
    QString m_actionManagedAccessibleName;
    bool m_actionAccessibleNameManaged = false;
    QString m_actionOriginalAccessibleDescription;
    QString m_actionManagedAccessibleDescription;
    bool m_actionAccessibleDescriptionManaged = false;

    QPointer<QWidget> m_actionFocusTarget;
    QMetaObject::Connection m_focusTargetDestroyedConnection;
    QString m_focusTargetOriginalAccessibleName;
    QString m_focusTargetManagedAccessibleName;
    bool m_focusTargetAccessibleNameManaged = false;
    QString m_focusTargetOriginalAccessibleDescription;
    QString m_focusTargetManagedAccessibleDescription;
    bool m_focusTargetAccessibleDescriptionManaged = false;
};

} // namespace fluent::layout

Q_DECLARE_METATYPE(fluent::layout::SettingCard::LayoutMode)

#endif // FLUENTQT_COMPONENTS_LAYOUT_SETTINGCARD_H
