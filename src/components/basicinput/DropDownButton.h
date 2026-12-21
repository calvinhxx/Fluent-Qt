#ifndef DROPDOWNBUTTON_H
#define DROPDOWNBUTTON_H

#include "../../compatibility/LibraryExport.h"
#include "Button.h"
#include <QMenu>
#include <QPointer>
#include "../../design/Typography.h"
#include "../../design/Spacing.h"

class QPropertyAnimation;
class QKeyEvent;

namespace fluent::basicinput {

/**
 * @brief Fluent button with a trailing chevron that opens an attached menu or flyout.
 * zh_CN: 带右侧下拉箭头、可关联打开菜单或浮层的 Fluent 按钮。
 */
class FLUENT_QT_EXPORT DropDownButton : public Button {
    Q_OBJECT
    /**
     * @brief Menu opened when clicking the button.
     * zh_CN: 点击按钮时打开的下拉菜单。
     */
    Q_PROPERTY(QMenu* menu READ menu WRITE setMenu NOTIFY menuChanged)
    /**
     * @brief Menu-open state for appearance and accessibility; setting it does not show or hide the menu.
     * zh_CN: 用于外观和无障碍信息的菜单打开状态；设置它不会显示或隐藏菜单。
     */
    Q_PROPERTY(bool isOpen READ isOpen WRITE setIsOpen NOTIFY openChanged)
    /**
     * @brief Iconfont glyph used for the chevron affordance.
     * zh_CN: 下拉箭头使用的 iconfont 字符。
     */
    Q_PROPERTY(QString chevronGlyph READ chevronGlyph WRITE setChevronGlyph NOTIFY chevronChanged)
    /**
     * @brief Iconfont family used for glyph rendering.
     * zh_CN: 图标字符绘制使用的 iconfont 字体族。
     */
    Q_PROPERTY(QString iconFontFamily READ iconFontFamily WRITE setIconFontFamily NOTIFY chevronChanged)
    /**
     * @brief Chevron glyph pixel size.
     * zh_CN: 下拉箭头图标像素尺寸。
     */
    Q_PROPERTY(int chevronSize READ chevronSize WRITE setChevronSize NOTIFY chevronChanged)
    /**
     * @brief Pixel offset applied to chevron drawing.
     * zh_CN: 下拉箭头绘制时应用的像素偏移。
     */
    Q_PROPERTY(QPoint chevronOffset READ chevronOffset WRITE setChevronOffset NOTIFY chevronChanged)
    /**
     * @brief Animated press progress for chevron click feedback.
     * zh_CN: 按压下拉箭头时的动画进度。
     */
    Q_PROPERTY(qreal pressProgress READ pressProgress WRITE setPressProgress)

public:
    explicit DropDownButton(const QString& text, QWidget* parent = nullptr);
    explicit DropDownButton(QWidget* parent = nullptr);
    ~DropDownButton() override;

    /** @brief Sets the dropdown menu (not deleted by this button).
     * zh_CN: 设置下拉菜单（不会自动销毁菜单）。 */
    void setMenu(QMenu* menu);
    QMenu* menu() const { return m_menu.data(); }

    bool isOpen() const { return m_isOpen; }
    void setOpen(bool open);
    void setIsOpen(bool open) { setOpen(open); }

    QString chevronGlyph() const { return m_chevronGlyph; }
    void setChevronGlyph(const QString& glyph);

    QString iconFontFamily() const { return m_iconFontFamily; }
    void setIconFontFamily(const QString& family);

    int chevronSize() const { return m_chevronSize; }
    void setChevronSize(int size);

    QPoint chevronOffset() const { return m_chevronOffset; }
    void setChevronOffset(const QPoint& offset);

    qreal pressProgress() const { return m_pressProgress; }
    void setPressProgress(qreal value);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void menuChanged();
    void openChanged();
    void chevronChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    QRectF contentPaintRect(const QRectF& surfaceRect) const override;

private:
    void initAnimation();
    int chevronReserveWidth() const;

    QPointer<QMenu> m_menu;
    bool m_isOpen = false;
    QString m_chevronGlyph = Typography::Icons::ChevronDown;
    QString m_iconFontFamily = Typography::FontFamily::FluentIcons;
    int m_chevronSize = Typography::IconSize::Compact;
    QPoint m_chevronOffset{::Spacing::Padding::ControlHorizontal, 0}; // x: 尾缘间距, y: 垂直偏移
    qreal m_pressProgress = 0.0;                                      // 0 = 静止, 1 = 点击/展开高亮
    QPropertyAnimation* m_pressAnimation = nullptr;
};

} // namespace fluent::basicinput

#endif // DROPDOWNBUTTON_H
