#ifndef FLUENTQT_COMPATIBILITY_INTERFACEZOOM_H
#define FLUENTQT_COMPATIBILITY_INTERFACEZOOM_H

#include <QtGlobal>

namespace fluent::interfacezoom {

/**
 * @brief Reports whether open windows can rescale at runtime.
 * zh_CN: 返回已打开的窗口能否在运行时缩放。
 */
bool isSupported();

/**
 * @brief Applies saved zoom through QT_SCALE_FACTOR before constructing the application.
 * zh_CN: 在创建应用对象前通过 QT_SCALE_FACTOR 应用已保存倍率。
 */
bool prepareStartup(qreal zoom);

/**
 * @brief Returns the applied zoom independently of pending settings.
 * zh_CN: 返回实际生效倍率，与待生效设置分开。
 */
qreal appliedZoom();

/**
 * @brief Rescales every window by @p zoom while keeping each native window size.
 * zh_CN: 按 @p zoom 缩放所有窗口，同时保持各原生窗口尺寸不变。
 *
 * QT_SCALE_FACTOR remains the base scale and @p zoom multiplies it. Widgets
 * receive the new logical size and relayout, as a web page does under browser
 * zoom. Returns false when unsupported or when @p zoom is not positive.
 * zh_CN: QT_SCALE_FACTOR 仍是基础倍率，@p zoom 在其上相乘。控件获得新的逻辑尺寸并
 * 重新布局，与网页在浏览器缩放下一致；不支持或 @p zoom 非正数时返回 false。
 */
bool apply(qreal zoom);

} // namespace fluent::interfacezoom

#endif // FLUENTQT_COMPATIBILITY_INTERFACEZOOM_H
