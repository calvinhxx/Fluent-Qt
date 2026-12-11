#include "components/foundation/UserTheme.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtGlobal>

#include "components/foundation/FluentElement.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/foundation/private/ThemeSpec_p.h"
#include "components/foundation/private/ThemeColorFields_p.h"
#include "design/Oklch.h"
#include "utils/private/FluentQtLogging_p.h"

namespace fluent {
namespace detail {

// Parse "#RRGGBB", "#RRGGBBAA", CSS "oklch(...)", or Qt color names; returns invalid QColor if invalid.
QColor parseColor(const QString& text)
{
    const QString s = text.trimmed();
    if (s.isEmpty())
        return {};
    if (s.length() == 9 && s.startsWith(QLatin1Char('#'))) {
        bool okR = false, okG = false, okB = false, okA = false;
        const int r = s.mid(1, 2).toInt(&okR, 16);
        const int g = s.mid(3, 2).toInt(&okG, 16);
        const int b = s.mid(5, 2).toInt(&okB, 16);
        const int a = s.mid(7, 2).toInt(&okA, 16);
        if (okR && okG && okB && okA)
            return QColor(r, g, b, a);
    }
    Oklch::Color oklchColor;
    if (Oklch::parseCssString(s, &oklchColor))
        return Oklch::toRgb(oklchColor);
    QColor color(s);
    return color;
}

QString colorToHex(const QColor& c)
{
    if (c.alpha() == 255)
        return QString::asprintf("#%02X%02X%02X", c.red(), c.green(), c.blue());
    return QString::asprintf("#%02X%02X%02X%02X", c.red(), c.green(), c.blue(), c.alpha());
}

QColor themeCanvas(const FluentElement::Colors& colors)
{
    return Oklch::compositeOverOpaque(colors.bgCanvas, colors.bgSolid);
}

QColor themeLayer(const FluentElement::Colors& colors)
{
    return Oklch::compositeOverOpaque(colors.bgLayer, themeCanvas(colors));
}
} // namespace detail

namespace {
using detail::colorToHex;
using detail::forEachColorField;
using detail::parseColor;

using fluent::FluentElement;
using fluent::ThemeRegistry;

const QString kThemeKey = QStringLiteral("fluent");

QString themesDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/themes");
}

constexpr int kThemeSchemaVersion = 1;
constexpr qint64 kMaxThemeFileBytes = 256 * 1024;

void logThemeInfo(const QString& message)
{
    qCInfo(fluent::logging::themeCategory, "%s", qUtf8Printable(message));
}

void logThemeWarning(const QString& message)
{
    qCWarning(fluent::logging::themeCategory, "%s", qUtf8Printable(message));
}

QColor withAlpha(QColor color, int alpha)
{
    color.setAlpha(alpha);
    return color;
}

// Emit every overridable key so exported templates round-trip losslessly.
QJsonObject colorsToJson(const FluentElement::Colors& colors)
{
    QJsonObject obj;
    forEachColorField(colors, [&](const char* key, const QColor& field) {
        obj.insert(QLatin1String(key), colorToHex(field));
    });
    return obj;
}

// Derive missing accent variants from accentDefault so sparse user files only need one key.
void applyColorSpec(FluentElement::Colors& c, const QJsonObject& obj, bool keepAccentVariantsOpaque = false)
{
    forEachColorField(c, [&](const char* key, QColor& field) {
        const QJsonValue v = obj.value(QLatin1String(key));
        if (v.isString()) {
            const QColor parsed = parseColor(v.toString());
            if (parsed.isValid())
                field = parsed;
        }
    });

    if (obj.contains(QLatin1String("accentDefault"))) {
        if (!obj.contains(QLatin1String("accentSecondary"))) {
            c.accentSecondary = keepAccentVariantsOpaque ? c.accentDefault : withAlpha(c.accentDefault, 230);
        }
        if (!obj.contains(QLatin1String("accentTertiary"))) {
            c.accentTertiary = keepAccentVariantsOpaque ? c.accentDefault : withAlpha(c.accentDefault, 204);
        }
        if (!obj.contains(QLatin1String("textAccentPrimary")))
            c.textAccentPrimary = c.accentDefault;
        if (!obj.contains(QLatin1String("textOnAccent"))) {
            c.textOnAccent = Oklch::accessibleForeground(
                Oklch::compositeOverOpaque(c.accentDefault, detail::themeLayer(c)));
        }
    }
}

void applySpec(ThemeRegistry::ExtendedSnapshot& snapshot, const QJsonObject& spec)
{
    if (spec.contains(QLatin1String("radius"))) {
        const QJsonObject r = spec.value(QLatin1String("radius")).toObject();
        const FluentElement::Radius base = snapshot.base.radius;
        // Clamp radii on load so malformed JSON cannot push extreme values into widget painting.
        constexpr int kMaxRadius = 64;
        snapshot.base.radius = {qBound(0, r.value(QLatin1String("none")).toInt(base.none), kMaxRadius),
            qBound(0, r.value(QLatin1String("control")).toInt(base.control), kMaxRadius),
            qBound(0, r.value(QLatin1String("overlay")).toInt(base.overlay), kMaxRadius)};
    }

    if (spec.contains(QLatin1String("font"))) {
        const QJsonObject f = spec.value(QLatin1String("font")).toObject();
        if (f.contains(QLatin1String("family")))
            snapshot.base.fontFamilyOverride = f.value(QLatin1String("family")).toString();
        if (f.contains(QLatin1String("scale"))) {
            // Clamp font scale to prevent extreme QFont sizes from malformed JSON.
            snapshot.base.fontScale = qBound(0.5, f.value(QLatin1String("scale")).toDouble(1.0), 4.0);
        }
    }

    if (spec.contains(QLatin1String("light"))) {
        applyColorSpec(snapshot.base.lightColors, spec.value(QLatin1String("light")).toObject());
    }
    if (spec.contains(QLatin1String("dark"))) {
        applyColorSpec(snapshot.base.darkColors, spec.value(QLatin1String("dark")).toObject());
    }
    if (spec.contains(QLatin1String("contrast"))) {
        applyColorSpec(snapshot.contrastColors, spec.value(QLatin1String("contrast")).toObject(), true);
    }
}

// Snapshot default tokens before user overrides so exportTemplate() writes a clean baseline.
QJsonObject resolvedPresetSpec()
{
    ThemeRegistry::ExtendedSnapshot snapshot = ThemeRegistry::defaultExtendedSnapshot();

    QJsonObject radius;
    radius.insert(QStringLiteral("none"), snapshot.base.radius.none);
    radius.insert(QStringLiteral("control"), snapshot.base.radius.control);
    radius.insert(QStringLiteral("overlay"), snapshot.base.radius.overlay);

    QJsonObject spec;
    spec.insert(QStringLiteral("radius"), radius);
    spec.insert(QStringLiteral("font"),
        QJsonObject{{QStringLiteral("family"), snapshot.base.fontFamilyOverride},
            {QStringLiteral("scale"), snapshot.base.fontScale}});
    spec.insert(QStringLiteral("light"), colorsToJson(snapshot.base.lightColors));
    spec.insert(QStringLiteral("dark"), colorsToJson(snapshot.base.darkColors));
    spec.insert(QStringLiteral("contrast"), colorsToJson(snapshot.contrastColors));
    return spec;
}

enum class UserSpecState { Missing, Current, Legacy, Rejected };

struct UserSpecResult {
    UserSpecState state = UserSpecState::Missing;
    QJsonObject spec;
    QJsonObject preference{};

    bool isUsable() const { return state == UserSpecState::Current || state == UserSpecState::Legacy; }

    bool canModify() const { return state != UserSpecState::Rejected; }
};

bool isLegacyFlatSpec(const QJsonObject& root)
{
    if (root.contains(QLatin1String("schemaVersion")) || root.contains(QLatin1String("theme"))
        || root.contains(QLatin1String("overrides"))) {
        return false;
    }

    bool containsSpecSection = false;
    for (const char* key : {"radius", "font", "light", "dark", "contrast"}) {
        const QLatin1String section(key);
        if (!root.contains(section))
            continue;
        if (!root.value(section).isObject())
            return false;
        containsSpecSection = true;
    }
    return containsSpecSection;
}

UserSpecResult readUserSpec()
{
    const QString path = themesDir() + QStringLiteral("/") + kThemeKey + QStringLiteral(".json");
    const bool exists = QFile::exists(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (!exists)
            return {};
        logThemeWarning(QStringLiteral("UserTheme preserving unreadable theme file %1").arg(path));
        return {UserSpecState::Rejected, {}};
    }
    if (file.size() > kMaxThemeFileBytes) {
        logThemeWarning(QStringLiteral("UserTheme ignoring oversized theme file %1").arg(path));
        return {UserSpecState::Rejected, {}};
    }

    QJsonParseError error{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        logThemeWarning(
            QStringLiteral("UserTheme ignoring malformed theme file %1: %2").arg(path, error.errorString()));
        return {UserSpecState::Rejected, {}};
    }

    const QJsonObject root = doc.object();
    if (isLegacyFlatSpec(root)) {
        logThemeInfo(QStringLiteral(
            "UserTheme loaded legacy flat theme file %1; "
            "the next explicit edit will migrate it")
                .arg(path));
        return {UserSpecState::Legacy, root};
    }

    if (root.value(QLatin1String("schemaVersion")).toInt(-1) != kThemeSchemaVersion) {
        logThemeWarning(QStringLiteral("UserTheme ignoring unsupported schema in %1").arg(path));
        return {UserSpecState::Rejected, {}};
    }
    if (root.value(QLatin1String("theme")).toString() != kThemeKey
        || !root.value(QLatin1String("overrides")).isObject()) {
        logThemeWarning(QStringLiteral("UserTheme ignoring invalid theme envelope %1").arg(path));
        return {UserSpecState::Rejected, {}};
    }
    return {UserSpecState::Current, root.value(QLatin1String("overrides")).toObject(),
        root.value(QLatin1String("accentPreference")).toObject()};
}

bool writeUserSpec(const QJsonObject& spec, const QJsonObject& preference = {})
{
    if (!QDir().mkpath(themesDir()))
        return false;
    const QString path = themesDir() + QStringLiteral("/") + kThemeKey + QStringLiteral(".json");

    QJsonObject root;
    root.insert(QLatin1String("schemaVersion"), kThemeSchemaVersion);
    root.insert(QLatin1String("theme"), kThemeKey);
    root.insert(QLatin1String("overrides"), spec);
    if (!preference.isEmpty())
        root.insert(QStringLiteral("accentPreference"), preference);
    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (payload.size() > kMaxThemeFileBytes)
        return false;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        logThemeWarning(QStringLiteral("UserTheme could not write theme file %1").arg(path));
        return false;
    }
    if (file.write(payload) != payload.size() || !file.commit()) {
        logThemeWarning(QStringLiteral("UserTheme could not atomically commit theme file %1").arg(path));
        return false;
    }
    return true;
}

QJsonObject brandModeObject(const QColor& seed, bool dark, const FluentElement::Colors& colors)
{
    const Oklch::AccentRamp ramp = Oklch::deriveAccentRamp(seed, dark, colors.bgLayer, detail::themeCanvas(colors));
    QJsonObject mode;
    mode.insert(QStringLiteral("accentDefault"), colorToHex(ramp.accentDefault));
    mode.insert(QStringLiteral("accentSecondary"), colorToHex(ramp.accentSecondary));
    mode.insert(QStringLiteral("accentTertiary"), colorToHex(ramp.accentTertiary));
    mode.insert(QStringLiteral("textAccentPrimary"), colorToHex(ramp.textAccentPrimary));
    mode.insert(QStringLiteral("textOnAccent"), colorToHex(ramp.textOnAccent));
    return mode;
}

} // namespace

namespace detail {

QJsonObject brandOverrides(const QColor& seed, const ThemeRegistry::Snapshot& base)
{
    if (!seed.isValid())
        return {};
    return {{QStringLiteral("light"), brandModeObject(seed, false, base.lightColors)},
        {QStringLiteral("dark"), brandModeObject(seed, true, base.darkColors)}};
}

} // namespace detail

namespace UserTheme {

QJsonObject AccentPreference::toJson() const
{
    QJsonObject object{{QStringLiteral("adaptive"), adaptive}};
    if (seed.isValid())
        object.insert(QStringLiteral("seed"), colorToHex(seed));
    return object;
}

AccentPreference AccentPreference::fromJson(const QJsonObject& object)
{
    return {parseColor(object.value(QLatin1String("seed")).toString()),
        object.value(QLatin1String("adaptive")).toBool(true)};
}

AccentPreference applyStoredTheme()
{
    const auto stored = readUserSpec();
    auto snapshot = ThemeRegistry::defaultExtendedSnapshot();
    if (stored.isUsable())
        applySpec(snapshot, stored.spec);
    auto& registry = ThemeRegistry::instance();
    registry.applyExtendedSnapshot(snapshot);
    logThemeInfo(QStringLiteral("UserTheme applied Fluent overrides key=%1 revision=%2")
            .arg(kThemeKey)
            .arg(registry.revision()));
    if (stored.preference.value(QLatin1String("adaptive")).isBool())
        return AccentPreference::fromJson(stored.preference);

    // Older files store the chosen color in both modes. Independently authored palettes have no single seed.
    const auto accent = [&](const char* mode) {
        return parseColor(
            stored.spec.value(QLatin1String(mode)).toObject().value(QLatin1String("accentDefault")).toString());
    };
    const QColor light = accent("light");
    const QColor dark = accent("dark");
    const bool builtin = light == UserTheme::defaultAccent(false) && dark == UserTheme::defaultAccent(true);
    return {light == dark ? light : QColor(), builtin || (!light.isValid() && !dark.isValid())};
}

bool saveAccentPreference(const AccentPreference& preference, bool editColors)
{
    const auto stored = readUserSpec();
    if (!stored.canModify())
        return false;
    QJsonObject spec = stored.spec;
    if (editColors) {
        QJsonObject derived;
        if (preference.seed.isValid() && preference.adaptive) {
            auto snapshot = ThemeRegistry::defaultExtendedSnapshot();
            applySpec(snapshot, spec);
            derived = detail::brandOverrides(preference.seed, snapshot.base);
        }
        for (const QString& mode : {QStringLiteral("light"), QStringLiteral("dark")}) {
            QJsonObject colors = spec.value(mode).toObject();
            for (const char* key :
                {"accentDefault", "accentSecondary", "accentTertiary", "textAccentPrimary", "textOnAccent"})
                colors.remove(QLatin1String(key));
            if (preference.seed.isValid()) {
                if (preference.adaptive) {
                    const QJsonObject ramp = derived.value(mode).toObject();
                    for (auto it = ramp.begin(); it != ramp.end(); ++it)
                        colors.insert(it.key(), it.value());
                } else {
                    colors.insert(QStringLiteral("accentDefault"), colorToHex(preference.seed));
                }
            }
            if (colors.isEmpty())
                spec.remove(mode);
            else
                spec.insert(mode, colors);
        }
    }
    if (stored.state == UserSpecState::Missing && spec.isEmpty() && preference.adaptive)
        return true;
    return writeUserSpec(spec, preference.toJson());
}

} // namespace UserTheme

namespace detail {

bool validateThemeSpec(const QJsonObject& spec)
{
    for (auto it = spec.begin(); it != spec.end(); ++it) {
        if (!it.value().isObject())
            return false;
        const QJsonObject section = it.value().toObject();
        if (it.key() == QLatin1String("light") || it.key() == QLatin1String("dark")
            || it.key() == QLatin1String("contrast")) {
            FluentElement::Colors colors{};
            for (auto field = section.begin(); field != section.end(); ++field) {
                bool known = false;
                forEachColorField(colors, [&](const char* name, QColor&) {
                    known |= field.key() == QLatin1String(name);
                });
                if (!known || !field.value().isString() || !parseColor(field.value().toString()).isValid())
                    return false;
            }
        } else if (it.key() == QLatin1String("radius")) {
            for (auto field = section.begin(); field != section.end(); ++field) {
                if (field.key() != QLatin1String("none") && field.key() != QLatin1String("control")
                    && field.key() != QLatin1String("overlay"))
                    return false;
                const double value = field.value().toDouble(-1);
                if (!field.value().isDouble() || value < 0 || value > 64 || value != static_cast<int>(value))
                    return false;
            }
        } else if (it.key() == QLatin1String("font")) {
            for (auto field = section.begin(); field != section.end(); ++field) {
                if (field.key() == QLatin1String("family")) {
                    if (!field.value().isString())
                        return false;
                } else if (field.key() == QLatin1String("scale")) {
                    const double value = field.value().toDouble(-1);
                    if (!field.value().isDouble() || value < 0.5 || value > 4.0)
                        return false;
                } else {
                    return false;
                }
            }
        } else {
            return false;
        }
    }
    return true;
}

void applyThemeSpec(ThemeRegistry::ExtendedSnapshot& snapshot, const QJsonObject& spec)
{
    applySpec(snapshot, spec);
}

} // namespace detail

namespace UserTheme {

bool applyOverrides(const QJsonObject& overrides)
{
    if (!detail::validateThemeSpec(overrides))
        return false;
    auto& registry = ThemeRegistry::instance();
    auto next = registry.extendedSnapshot();
    applySpec(next, overrides);
    return registry.applyExtendedSnapshot(next);
}

void apply()
{
    applyStoredTheme();
}

void applyAccentOverride(const QColor& accent)
{
    if (accent.isValid()) {
        const QJsonObject mode{{QStringLiteral("accentDefault"), colorToHex(accent)}};
        applyOverrides({{QStringLiteral("light"), mode}, {QStringLiteral("dark"), mode}});
    }
}

QString filePath()
{
    return themesDir() + QStringLiteral("/") + kThemeKey + QStringLiteral(".json");
}

QString directory()
{
    return themesDir();
}

bool exportTemplate(bool overwrite)
{
    const QString path = filePath();
    if (!overwrite && QFile::exists(path))
        return false;

    const bool written = writeUserSpec(resolvedPresetSpec());
    if (written) {
        logThemeInfo(QStringLiteral("UserTheme exported editable template %1").arg(path));
    }
    return written;
}

void setAccent(const QColor& accent)
{
    if (accent.isValid())
        saveAccentPreference({accent, false}, true);
}

void clearAccent()
{
    saveAccentPreference({}, true);
}

QColor defaultAccent(bool dark)
{
    // Built-in seed accent, unaffected by user overrides.
    return dark ? QColor(QStringLiteral("#60CDFF")) : QColor(QStringLiteral("#005FB8"));
}

QJsonObject deriveBrandOverrides(const QColor& seed)
{
    return detail::brandOverrides(seed, ThemeRegistry::defaultExtendedSnapshot().base);
}

bool applyBrandSeed(const QColor& seed)
{
    const QJsonObject spec = detail::brandOverrides(seed, ThemeRegistry::instance().extendedSnapshot().base);
    if (spec.isEmpty())
        return false;
    return applyOverrides(spec);
}

bool setBrandSeed(const QColor& seed)
{
    return seed.isValid() && saveAccentPreference({seed, true}, true);
}

} // namespace UserTheme

} // namespace fluent
