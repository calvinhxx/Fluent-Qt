#ifndef FLUENTQT_WEBBRIDGE_WEBVIEW_H
#define FLUENTQT_WEBBRIDGE_WEBVIEW_H

#include "../../compatibility/LibraryExport.h"
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"
#include <QJsonObject>
#include <QPointer>
#include <QWidget>
#include <memory>

namespace fluent::webbridge {
class WebPlugin;

/**
 * @brief Desktop system web view. Attach to an active WebSession before loading content.
 * zh_CN: 嵌入桌面系统网页内核。加载内容前需关联已激活的 WebSession。
 */
class FLUENT_QT_WEB_BRIDGE_EXPORT WebView : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
    Q_PROPERTY(Status status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString backendName READ backendName CONSTANT)
    Q_PROPERTY(qreal zoomFactor READ zoomFactor WRITE setZoomFactor NOTIFY zoomFactorChanged)
public:
    enum class Status { Unloaded, Loading, Ready, Error };
    Q_ENUM(Status)

    explicit WebView(QWidget* parent = nullptr);
    ~WebView() override;
    bool isActive() const;
    Status status() const;
    QString lastError() const;
    QString backendName() const;
    QSize sizeHint() const override;
    qreal zoomFactor() const;
    /** @brief Sets the logical content scale (0.5 to 2.0) without reloading.
     * zh_CN: 设置内容缩放比例（0.5 至 2.0），无需重新加载。 */
    void setZoomFactor(qreal factor);
    /** @brief Queues a trusted application body fragment with inline scripts and JSON messaging.
     * New loads replace pending content. Wait for Ready before posting. Never pass user or model output directly.
     * zh_CN: 加载可信应用的 HTML 正文片段，允许内联脚本和 JSON 消息。新请求替换待加载内容。请在 Ready 后发送消息，切勿直接传入用户或模型输出。 */
    bool setHtml(const QString& body);
    /** @brief Previews text, lists and simple tables. Discards scripts, styles, links and attributes.
     * zh_CN: 预览文本、列表和简单表格，移除脚本、样式、链接和属性。 */
    bool setPreviewHtml(const QString& markup);
    /** @brief Sends a JSON object (up to 64 KiB) to a ready, trusted page as a fluentmessage event.
     * zh_CN: 将不超过 64 KiB 的 JSON 对象以 fluentmessage 事件发送给已就绪的可信页面。 */
    bool postMessage(const QJsonObject& message);
    /** @brief Releases the native engine and discards pending messages.
     * zh_CN: 释放原生内核并丢弃未送达的消息。 */
    void unload();
    void onThemeUpdated() override;

signals:
    void activeChanged(bool active);
    void statusChanged(Status status);
    void lastErrorChanged();
    /** @brief Reports a load failure while the failed document is still current.
     * zh_CN: 在加载失败的文档仍为当前文档时报告错误。 */
    void errorOccurred(const QString& message);
    void zoomFactorChanged(qreal factor);
    void messageReceived(const QJsonObject& message);

protected:
    bool event(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    friend class WebPlugin;
    struct Private;
    std::unique_ptr<Private> d;
    QPointer<QObject> m_plugin;
    void setActive(bool active);
    bool load(const QString& body, bool preview);
    void scheduleStart();
    void syncSurface();
    void start();
    void fail(const QString& error);
    void receive(const QByteArray& request);
};
} // namespace fluent::webbridge
#endif // FLUENTQT_WEBBRIDGE_WEBVIEW_H
