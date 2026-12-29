#ifndef FLUENTQT_WEBBRIDGE_WEBSESSION_H
#define FLUENTQT_WEBBRIDGE_WEBSESSION_H

#include "../../compatibility/LibraryExport.h"
#include <QObject>
#include <memory>

class QWidget;
namespace fluent::webbridge {
class WebView;

/**
 * @brief GUI-thread lifecycle for desktop web content. The host and all views are borrowed.
 * zh_CN: 在 GUI 线程管理桌面网页的生命周期。宿主和所有视图均由调用方持有。
 */
class FLUENT_QT_WEB_BRIDGE_EXPORT WebSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
public:
    explicit WebSession(QObject* host = nullptr, QObject* parent = nullptr);
    ~WebSession() override;

    /** @brief Activates the plugin. Native engines start on demand.
     * zh_CN: 激活插件，按需启动原生内核。 */
    bool activate(QString* error = nullptr);
    /** @brief Unloads documents without deleting attached widgets.
     * zh_CN: 卸载文档并保留已关联的控件。 */
    bool deactivate(QString* error = nullptr);
    bool isActive() const;
    /** @brief Creates an attached widget while active. The parent or caller owns it.
     * zh_CN: 激活后创建已关联的控件，交由父控件或调用方管理。 */
    WebView* createView(QWidget* parent = nullptr);
    /** @brief Borrows an existing view exclusively until this session is destroyed.
     * zh_CN: 独占关联已有视图，直到会话销毁。 */
    bool attachView(WebView* view);

signals:
    void activeChanged(bool active);

private:
    struct Private;
    std::shared_ptr<Private> d;
};
} // namespace fluent::webbridge
#endif // FLUENTQT_WEBBRIDGE_WEBSESSION_H
