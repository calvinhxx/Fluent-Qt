#ifndef GALLERYUSERTHEME_H
#define GALLERYUSERTHEME_H

#include <QColor>
#include <QString>
#include "components/foundation/private/ThemeAccentPreference_p.h"

namespace fluent::gallery {

/**
 * @brief Gallery-facing adapter for Fluent token and accent customization.
 * zh_CN: 面向 Gallery 的 Fluent token 与强调色定制适配器。
 *
 * Bridges desktop and sandboxed persistence backends while delegating token
 * management to fluent::UserTheme.
 * zh_CN: 桥接桌面与沙箱持久化后端，具体 token 管理委托给 fluent::UserTheme。
 */
namespace GalleryUserTheme {

fluent::detail::AccentPreference apply();
bool saveAccent(const fluent::detail::AccentPreference& preference, bool editColors);

/** @brief Absolute override path when the runtime supports theme files.
 * zh_CN: 运行时支持主题文件时的覆盖文件绝对路径。 */
QString filePath();

/** @brief Override directory when supported by the runtime.
 * zh_CN: 运行时支持时的主题覆盖目录。 */
QString directory();

/** @brief Exports an editable theme template without replacing an existing override.
 * zh_CN: 导出可编辑主题模板，不覆盖已有文件。 */
bool exportTemplate(bool overwrite = false);

/** @brief Returns the fluent-dtcg.json path when theme files are supported.
 * zh_CN: 运行时支持主题文件时返回 fluent-dtcg.json 路径。 */
QString dtcgFilePath();

/** @brief Exports active theme tokens as DTCG 2025.10 JSON into the themes directory.
 * zh_CN: 将当前生效的主题 token 以 DTCG 2025.10 JSON 格式导出到主题目录。 */
bool exportDtcgTokens(bool overwrite = true);

/** @brief Returns the built-in Fluent accent for light or dark mode.
 * zh_CN: 返回明暗模式下的内置 Fluent 强调色。 */
QColor defaultAccent(bool dark);

} // namespace GalleryUserTheme

} // namespace fluent::gallery

#endif // GALLERYUSERTHEME_H
