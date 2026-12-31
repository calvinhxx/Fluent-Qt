#ifndef FLUENTQT_GALLERY_PLATFORM_H
#define FLUENTQT_GALLERY_PLATFORM_H

#include <functional>

#include <QString>
#include <QUrl>
#include <QVariantMap>

class QObject;
class QSettings;
class QRect;
class QWidget;

namespace fluent::gallery::platform {

enum class HostTheme { System, Light, Dark, HighContrast };

using HostThemeChangedHandler = std::function<void(HostTheme)>;

/**
 * @brief Capabilities supplied by the selected Gallery runtime adapter.
 * zh_CN: 由所选 Gallery 运行时适配器提供的能力集合。
 */
struct Capabilities {
    bool persistsWindowPlacement = true;
    bool exposesCloseBehavior = true;
    bool checksForUpdates = true;
    bool editsThemeFiles = true;
    bool prewarmsRoutes = true;
    bool usesClientSideTitleBar = false;
    bool hostControlsTheme = false;
    // WebGL shares the browser canvas context; validate the real viewport instead.
    // zh_CN: WebGL 共用浏览器画布上下文，应检测真实视口而非创建离屏探针。

    // Browser component pages can be cross-language documentation surfaces
    // even though their live previews run as native C++ WebAssembly. Installed
    // C++ and PySide6 Galleries keep their source presentation runtime-native.
    // zh_CN: 浏览器组件页可以作为跨语言文档入口，但实时预览仍运行原生 C++
    // WebAssembly；安装版 C++ 与 PySide6 Gallery 保持各自运行时原生展示。
    bool showsBilingualDocumentation = false;

    // Browser visitors enter through an explanatory website and should land
    // directly in the catalog; desktop packages keep the first-run tour.
    // zh_CN: 浏览器访客已由官网引导，应直接进入目录；桌面安装包保留首启引导。
    bool showsIntroTour = true;

    // Zero uses desktop passive-page recycling. A positive limit applies to all routes.
    // zh_CN: 0 使用桌面端未操作示例回收策略。正数限制全部常驻路由。
    int maxResidentRoutes = 0;

    QString applicationName;
    QString windowTitle;
    QString distributionSectionTitle;
    QString distributionTitle;
    QString distributionDescription;
    QString runtimeLabel;
    QString distributionActionText;
    QUrl distributionActionUrl;
};

/**
 * @brief Opens the host file picker and reports each chosen name and size.
 * zh_CN: 打开宿主文件选择器，逐个报告所选文件名称和大小。
 *
 * This Gallery adapter owns no transfer. Browser content is released after
 * metadata is reported. Destroying context cancels callback delivery.
 * zh_CN: 此 Gallery 适配器不执行传输；浏览器内容在报告元数据后释放，context
 * 销毁后不再发送回调。
 */
void chooseFiles(QWidget* context, const QString& filter, std::function<void(const QString&, qint64)> selected);

// Prepares a persistent local ZIP and copies its file URL, or hands a ZIP to the browser.
// zh_CN: 桌面保存持久的本地 ZIP 并复制文件，浏览器交由下载处理。
void prepareDiagnosticFeedback(QWidget* context,
    const QVariantMap& report,
    const QVariantMap& attachments,
    const QVariantList& identities,
    const QString& directory,
    std::function<void(bool, const QString&)> finished);
QString diagnosticStorageDirectory();
QVariantMap diagnosticProcessIdentity();
QVariantMap existingCrashAttachments(const QVariantList& identities, const QString& directory);

const Capabilities& capabilities();
bool persistenceAvailable();
QSettings createSettings();
// Optional host renderer detail while a graphics context is current.
// zh_CN: 图形上下文有效时，宿主可补充实际渲染设备名称。
QString graphicsRendererOverride();
HostTheme hostTheme();
void setHostThemeChangedHandler(QObject* context, HostThemeChangedHandler handler);
void showTopLevelWindow(QWidget* window, const QRect& normalGeometry, bool maximized = false);

/**
 * @brief Reports whether Gallery offers interface zoom commands.
 * zh_CN: 报告画廊是否提供界面缩放命令。
 *
 * Browser hosts keep their own page zoom, so their adapter reports false.
 * zh_CN: 浏览器宿主保留自身的页面缩放，因此其适配层返回 false。
 */
bool supportsInterfaceZoom();
/** @brief Reports whether zoom applies without restarting.
 * zh_CN: 报告缩放是否无需重启即可生效。 */
bool supportsLiveInterfaceZoom();
/** @brief Returns the multiplier currently used by window geometry.
 * zh_CN: 返回窗口几何当前使用的倍率。 */
qreal appliedInterfaceZoom();
/** @brief Applies the saved multiplier before QApplication construction.
 * zh_CN: 在构造 QApplication 前应用保存的倍率。 */
bool prepareInterfaceZoom(qreal zoom);

/**
 * @brief Rescales every window by @p zoom while keeping each native window size.
 * zh_CN: 按 @p zoom 缩放所有窗口，同时保持各原生窗口尺寸不变。
 *
 * Widgets receive the smaller or larger logical size and relayout, as a web
 * page does under browser zoom. Returns false when the runtime cannot zoom.
 * zh_CN: 控件获得更小或更大的逻辑尺寸并重新布局，与网页在浏览器缩放下的表现一致；
 * 运行时不支持缩放时返回 false。
 */
bool applyInterfaceZoom(qreal zoom);
/** @brief Keep the window zoom responsive while combining overlapping steps.
 * zh_CN: 连续缩放时合并重叠的档位更新，保持窗口及时响应。 */
void queueInterfaceZoom(QWidget* window, int percent, std::function<void(int)> commit);
int runApplication(int argc, char** argv);

} // namespace fluent::gallery::platform

#endif // FLUENTQT_GALLERY_PLATFORM_H
