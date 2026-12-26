#pragma once

#include "../../compatibility/LibraryExport.h"
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"
#include <QStringList>
#include <QWidget>
#include <memory>

namespace fluent::navigation {

/**
 * @brief Displays a confirmed location as a breadcrumb and accepts navigation requests through a line editor.
 * zh_CN: 以面包屑显示已确认的位置，通过单行编辑器接收导航请求。
 */
class FLUENT_QT_EXPORT AddressBar : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    Q_PROPERTY(QString address READ address WRITE setAddress NOTIFY addressChanged)
    Q_PROPERTY(QStringList segments READ segments NOTIFY segmentsChanged)
    Q_PROPERTY(bool editing READ isEditing NOTIFY editingChanged)
    Q_PROPERTY(bool shortcutsEnabled READ areShortcutsEnabled WRITE setShortcutsEnabled NOTIFY shortcutsEnabledChanged)

public:
    explicit AddressBar(QWidget* parent = nullptr);
    ~AddressBar() override;

    QString address() const;
    /** @brief Confirms an address and derives labels from slash or backslash separated text.
     * zh_CN: 确认地址，以斜杠或反斜杠分隔的文本生成标签。 */
    void setAddress(const QString& address);
    QStringList segments() const;
    /** @brief Confirms the exact editable address and custom display labels, clearing previous child lists.
     * zh_CN: 确认原样可编辑的地址和自定义显示标签，位置变化时清空原有子项列表。 */
    void setLocation(const QString& address, const QStringList& segments);

    bool isEditing() const;
    /** @brief Selects the address for editing. Enter requests navigation without committing the draft.
     * zh_CN: 进入编辑并选中地址。回车仅请求导航，不直接提交草稿。 */
    void beginEditing();
    /** @brief Discards the draft and returns to the breadcrumb.
     * zh_CN: 放弃草稿并返回面包屑。 */
    void cancelEditing();
    bool areShortcutsEnabled() const;
    /** @brief Enables Ctrl+L and Alt+D by default (Command+L and Option+D on macOS).
     * zh_CN: 默认启用窗口快捷键 Ctrl+L 和 Alt+D，在 macOS 上为 Command+L 和 Option+D。 */
    void setShortcutsEnabled(bool enabled);

    /** @brief Supplies child labels for a segment, optionally in response to childrenRequested().
     * zh_CN: 为指定路径段提供子项标签，也可在 childrenRequested() 回调中设置。 */
    void setChildItems(int index, const QStringList& items);
    QStringList childItems(int index) const;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    void onThemeUpdated() override;

signals:
    void addressChanged(const QString& address);
    void segmentsChanged(const QStringList& segments);
    void editingChanged(bool editing);
    void shortcutsEnabledChanged(bool enabled);
    /** @brief Requests the typed address. Call setAddress() or setLocation() to accept it.
     * zh_CN: 请求前往输入的地址。调用 setAddress() 或 setLocation() 确认。 */
    void addressSubmitted(const QString& address);
    void segmentActivated(int index);
    void childrenRequested(int index);
    void childActivated(int index, const QString& child);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    void finishEditing(bool restoreFocus);
    void showMenu(int index, const QRect& anchor, bool fromMoreButton = false);
    struct Private;
    std::unique_ptr<Private> d;
};
} // namespace fluent::navigation
