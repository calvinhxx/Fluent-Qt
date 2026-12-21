#ifndef PASSWORDBOX_H
#define PASSWORDBOX_H

#include "../../compatibility/LibraryExport.h"
#include "../../compatibility/InputEventCompat.h"
#include "LineEdit.h"

class QContextMenuEvent;
class QFocusEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;
class QResizeEvent;

namespace fluent::basicinput {
class Button;
}

namespace fluent::textfields {

/**
 * @brief Password input based on LineEdit with optional header and reveal modes.
 * zh_CN: 基于 LineEdit 的密码输入框，支持标题与密码显示切换模式。
 *
 * Exposes the password text, header label, and reveal policy (peek, hidden, or visible).
 * zh_CN: 提供密码文本、顶部标题和显示策略（按住显示、始终隐藏或始终可见）。
 */
class FLUENT_QT_EXPORT PasswordBox : public LineEdit {
    Q_OBJECT
    /**
     * @brief Password text stored by the password box.
     * zh_CN: 密码输入框保存的密码文本。
     */
    Q_PROPERTY(QString password READ password WRITE setPassword NOTIFY passwordChanged)
    /**
     * @brief Optional label text displayed above the password input row.
     * zh_CN: 显示在密码输入行上方的可选标签文本。
     */
    Q_PROPERTY(QString header READ header WRITE setHeader NOTIFY headerChanged)
    /**
     * @brief Mode controlling whether password text can be revealed.
     * zh_CN: 控制密码文本是否可显示的模式。
     */
    Q_PROPERTY(PasswordRevealMode passwordRevealMode
        READ passwordRevealMode
        WRITE setPasswordRevealMode
        NOTIFY passwordRevealModeChanged)

public:
    enum class PasswordRevealMode { Peek, Hidden, Visible };
    Q_ENUM(PasswordRevealMode)

    explicit PasswordBox(QWidget* parent = nullptr);

    QString password() const { return text(); }
    QString header() const { return m_header; }
    PasswordRevealMode passwordRevealMode() const { return m_revealMode; }

    void setHeader(const QString& header);
    void setPasswordRevealMode(PasswordRevealMode mode);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    void onThemeUpdated() override;

public slots:
    void setPassword(const QString& password);

signals:
    void passwordChanged(const QString& password);
    void headerChanged();
    void passwordRevealModeChanged();

protected:
    QRect trailingContentBounds() const override;
    void trailingContentGeometryChanged() override;
    void paintEvent(QPaintEvent* event) override;
    void paintFrame(QPainter& painter) override;
    void resizeEvent(QResizeEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void enterEvent(FluentEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QRect inputRect() const;
    int inputTop() const;
    int totalPreferredHeight() const;

    void initializeRevealButton();
    void updateRevealButtonGeometry();
    void updateRevealButtonState();
    void updateTextMargins();
    void updateHeaderTextMargins();
    void updateEchoMode();
    void setPeekActive(bool active);
    void paintHeader(QPainter& painter);
    bool canPeekReveal() const;

    QString m_header;
    PasswordRevealMode m_revealMode = PasswordRevealMode::Peek;
    ::fluent::basicinput::Button* m_revealButton = nullptr;
    ::fluent::AnchorLayout* m_buttonLayout = nullptr;
    bool m_peekActive = false;
    bool m_hovered = false;
    bool m_focused = false;
    bool m_pressed = false;

    static constexpr int kInputHeight = 32;
    static constexpr int kHeaderHeight = 20;
    static constexpr int kHeaderGap = 8;
    static constexpr int kButtonWidth = 24;
    static constexpr int kButtonHeight = 24;
    static constexpr int kButtonRightMargin = 4;
    static constexpr int kTextButtonGap = 2;
};

} // namespace fluent::textfields

#endif // PASSWORDBOX_H
