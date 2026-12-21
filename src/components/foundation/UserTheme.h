#ifndef FLUENT_USER_THEME_H
#define FLUENT_USER_THEME_H

#include "../../compatibility/LibraryExport.h"
#include <QColor>
#include <QJsonObject>
#include <QString>

#include "FluentElement.h"

namespace fluent {

/**
 * @brief Loads Fluent token overrides and accent customization into ThemeRegistry.
 * zh_CN: 将 Fluent token 覆盖与强调色定制加载到 ThemeRegistry。
 */
namespace UserTheme {

/** @brief A saved accent choice. An invalid seed leaves the color unspecified.
 * zh_CN: 保存的强调色偏好；无效的种子色表示未指定颜色。
 */
struct FLUENT_QT_EXPORT AccentPreference {
    QColor seed;
    bool adaptive = true;

    /** @brief Encodes the color and mode for an application settings store.
     * zh_CN: 将颜色和模式编码为可存入应用设置的对象。
     */
    QJsonObject toJson() const;
    /** @brief Reads a stored choice, defaulting to adaptive mode when omitted.
     * zh_CN: 读取已存储的偏好，省略模式时默认使用自适应模式。
     */
    static AccentPreference fromJson(const QJsonObject& object);
};

/** @brief Applies the stored theme and returns the accent preference for a settings UI.
 * zh_CN: 应用已存储的主题，并返回设置界面所需的强调色偏好。
 */
FLUENT_QT_EXPORT AccentPreference applyStoredTheme();

/** @brief Saves the accent preference. Set editColors to update the stored Light and Dark accent overrides.
 * zh_CN: 保存强调色偏好；editColors 为真时同时更新已存储的明暗主题强调色覆盖。
 * @return True on success. Call apply() to reload the saved theme.
 * zh_CN: 保存成功时返回 true。调用 apply() 可重新加载已保存的主题。
 */
FLUENT_QT_EXPORT bool saveAccentPreference(const AccentPreference& preference, bool editColors);

/**
 * @brief Installs built-in Fluent tokens plus user JSON overrides into ThemeRegistry.
 * zh_CN: 将内置 Fluent token 与用户 JSON 覆盖加载到 ThemeRegistry。
 */
FLUENT_QT_EXPORT void apply();

/**
 * @brief Applies sparse in-memory overrides to the current global theme without writing files.
 * zh_CN: 将局部内存配置叠加到当前全局主题，不写入磁盘文件。
 *
 * Accepts light/dark/contrast color objects, radius, and font (family/scale).
 * Invalid keys or values reject the entire update; missing fields remain unchanged.
 * zh_CN: 支持 light/dark/contrast 颜色组、圆角及字体（family/scale）；无效键或值会拒绝整次更新，未指定字段保持不变。
 *
 * @return true if state changed; false for invalid or unchanged overrides.
 * zh_CN: 状态发生变化时返回 true；配置无效或与当前相同时返回 false。
 */
FLUENT_QT_EXPORT bool applyOverrides(const QJsonObject& overrides);

/**
 * @brief Applies an in-memory accent color override to ThemeRegistry.
 * zh_CN: 对当前 ThemeRegistry 颜色应用内存中的强调色覆盖。
 */
FLUENT_QT_EXPORT void applyAccentOverride(const QColor& accent);

/**
 * @brief Returns the absolute path of the user-editable Fluent override file.
 * zh_CN: 返回用户可编辑 Fluent 覆盖文件的绝对路径。
 */
FLUENT_QT_EXPORT QString filePath();

/**
 * @brief Returns the directory containing user-editable Fluent override files.
 * zh_CN: 返回保存用户可编辑 Fluent 覆盖文件的目录路径。
 */
FLUENT_QT_EXPORT QString directory();

/**
 * @brief Explicitly exports a schema-versioned editable theme template.
 * zh_CN: 显式导出带 schema 版本的可编辑主题模板。
 *
 * Applying a theme never writes to disk. By default this preserves an existing
 * override file; pass @p overwrite as true only when replacement is intended.
 * zh_CN: 应用主题本身不会写入磁盘。默认保留已有的覆盖文件；仅当明确需要替换时传入 overwrite=true。
 */
FLUENT_QT_EXPORT bool exportTemplate(bool overwrite = false);

/**
 * @brief Persists a custom accent color into the user Fluent override file.
 * zh_CN: 将自定义强调色持久化到用户 Fluent 覆盖文件中。
 */
FLUENT_QT_EXPORT void setAccent(const QColor& accent);

/**
 * @brief Removes the persisted custom accent override from the user file.
 * zh_CN: 移除用户覆盖文件中已持久化的自定义强调色。
 */
FLUENT_QT_EXPORT void clearAccent();

/**
 * @brief Returns the built-in Fluent accent color for light or dark mode.
 * zh_CN: 返回深色或浅色模式下的内置 Fluent 强调色。
 */
FLUENT_QT_EXPORT QColor defaultAccent(bool dark);

/**
 * @brief Derives Light and Dark accent token overrides from @p seed using OKLCH and WCAG contrast checks.
 * zh_CN: 使用 OKLCH 与 WCAG 对比度约束从单一品牌种子色推导 Light 和 Dark 强调色覆盖配置。
 */
FLUENT_QT_EXPORT QJsonObject deriveBrandOverrides(const QColor& seed);

/**
 * @brief Applies an in-memory OKLCH-derived brand accent ramp for both Light and Dark themes.
 * zh_CN: 根据品牌种子色推导并应用内存中的 Light/Dark 强调色阶，不写入磁盘文件。
 */
FLUENT_QT_EXPORT bool applyBrandSeed(const QColor& seed);

/**
 * @brief Persists an OKLCH-derived brand accent ramp into the user Fluent override file.
 * zh_CN: 将 OKLCH 推导的 Light/Dark 强调色阶持久化写入用户 Fluent 覆盖文件。
 */
FLUENT_QT_EXPORT bool setBrandSeed(const QColor& seed);

/**
 * @brief Exports active theme tokens as a DTCG 2025.10 JSON object with OKLCH metadata.
 * zh_CN: 将当前生效的主题 token 导出为包含 OKLCH 扩展信息的 DTCG 2025.10 JSON 对象。
 */
FLUENT_QT_EXPORT QJsonObject exportDtcgTokens();

/**
 * @brief Parses a DTCG 2025.10 document into a UserTheme overrides object.
 * Supports group $type inheritance, alias references ({group.token}), hex/oklch() strings,
 * DTCG color-space objects, pixel dimensions, font families, fontScale, and brand.seed.
 * zh_CN: 将 DTCG 2025.10 文档解析为可用于 applyOverrides() 的配置对象；无效或超范围条目返回空对象并填充错误信息。
 */
FLUENT_QT_EXPORT QJsonObject parseDtcgOverrides(const QJsonObject& dtcg, QString* errorMessage = nullptr);

/**
 * @brief Parses and atomically applies a DTCG 2025.10 JSON document in memory.
 * zh_CN: 解析并在内存中原子应用 DTCG 2025.10 文档；无效或未变化时返回 false。
 */
FLUENT_QT_EXPORT bool applyDtcgTokens(const QJsonObject& dtcg, QString* errorMessage = nullptr);

} // namespace UserTheme

} // namespace fluent

#endif // FLUENT_USER_THEME_H
