#include "components/foundation/UserTheme.h"

#include <QJsonArray>
#include <QSet>
#include <algorithm>
#include <cmath>

#include "components/foundation/private/ThemeColorFields_p.h"
#include "components/foundation/private/ThemeSpec_p.h"
#include "design/Oklch.h"

namespace fluent {
namespace {
using detail::colorToHex;
using detail::forEachColorField;
using detail::parseColor;

bool isKnownColorKey(const QString& key)
{
    FluentElement::Colors probe{};
    bool known = false;
    forEachColorField(probe, [&](const char* name, QColor&) { known |= (key == QLatin1String(name)); });
    return known;
}

QJsonObject colorsToDtcg(const FluentElement::Colors& colors)
{
    QJsonObject out;
    forEachColorField(colors, [&](const char* key, const QColor& field) {
        QJsonObject ext;
        ext.insert(QStringLiteral("oklch"), Oklch::toCssString(Oklch::fromRgb(field)));
        QJsonObject extensions;
        extensions.insert(QStringLiteral("fluentqt"), ext);
        QJsonObject token;
        QJsonObject value{{QStringLiteral("colorSpace"), QStringLiteral("srgb")},
            {QStringLiteral("components"),
                QJsonArray{field.red() / 255.0, field.green() / 255.0, field.blue() / 255.0}}};
        if (field.alpha() != 255)
            value.insert(QStringLiteral("alpha"), field.alpha() / 255.0);
        token.insert(QStringLiteral("$value"), value);
        token.insert(QStringLiteral("$extensions"), extensions);
        out.insert(QLatin1String(key), token);
    });
    return out;
}

bool setDtcgError(QString* errorMessage, const QString& text)
{
    if (errorMessage)
        *errorMessage = text;
    return false;
}

// Resolve type inheritance at each end of an alias, including intermediate aliases.
class TokenReader {
public:
    TokenReader(const QJsonObject& root, QString* error) : m_root(root), m_error(error) {}

    bool read(const QString& path, const QString& expectedType, QJsonValue* out)
    {
        QString target = path;
        QSet<QString> visited;
        for (;;) {
            if (visited.contains(target))
                return setDtcgError(m_error, QStringLiteral("Cyclic DTCG alias at %1: %2").arg(path, target));
            visited.insert(target);
            QJsonObject node = m_root;
            QJsonValue type = node.value(QLatin1String("$type"));
            for (const QString& segment : target.split(QLatin1Char('.'))) {
                if (segment.isEmpty() || segment.startsWith(QLatin1Char('$')) || !node.value(segment).isObject())
                    return setDtcgError(m_error, QStringLiteral("Unresolved DTCG token %1 at %2").arg(target, path));
                node = node.value(segment).toObject();
                if (node.contains(QLatin1String("$type")))
                    type = node.value(QLatin1String("$type"));
            }
            if (!type.isUndefined() && type.toString() != expectedType)
                return setDtcgError(m_error,
                    QStringLiteral("Expected %1 at %2 (token %3)").arg(expectedType, path, target));
            const QJsonValue value = node.value(QLatin1String("$value"));
            if (value.isUndefined())
                return setDtcgError(m_error, QStringLiteral("Missing $value at %1").arg(target));
            const QString ref = value.toString().trimmed();
            if (!ref.startsWith(QLatin1Char('{')) || !ref.endsWith(QLatin1Char('}'))) {
                *out = value;
                return true;
            }
            target = ref.mid(1, ref.size() - 2).trimmed();
            referencedGroups.insert(target.section(QLatin1Char('.'), 0, 0));
        }
    }

    QSet<QString> referencedGroups;

private:
    const QJsonObject& m_root;
    QString* m_error;
};

bool parseDtcgColorComponent(const QJsonValue& v, double* out)
{
    if (v.isDouble()) {
        const double d = v.toDouble();
        if (!std::isfinite(d))
            return false;
        *out = d;
        return true;
    }
    if (v.isString() && v.toString() == QLatin1String("none")) {
        *out = 0.0;
        return true;
    }
    return false;
}

QColor parseDtcgColorValue(const QJsonValue& value, const QString& path, QString* errorMessage)
{
    if (value.isString()) {
        const QColor parsed = parseColor(value.toString());
        if (!parsed.isValid())
            setDtcgError(errorMessage, QStringLiteral("Invalid DTCG color value at %1").arg(path));
        return parsed;
    }
    if (!value.isObject()) {
        setDtcgError(errorMessage, QStringLiteral("Expected color string or color object at %1").arg(path));
        return {};
    }

    const QJsonObject obj = value.toObject();
    const QString space = obj.value(QLatin1String("colorSpace")).toString().toLower();
    const QJsonArray comps = obj.value(QLatin1String("components")).toArray();
    if (comps.size() != 3) {
        setDtcgError(errorMessage, QStringLiteral("DTCG color object requires 3 components at %1").arg(path));
        return {};
    }

    double c0 = 0.0, c1 = 0.0, c2 = 0.0;
    if (!parseDtcgColorComponent(comps.at(0), &c0) || !parseDtcgColorComponent(comps.at(1), &c1)
        || !parseDtcgColorComponent(comps.at(2), &c2)) {
        setDtcgError(errorMessage, QStringLiteral("Invalid DTCG color component at %1").arg(path));
        return {};
    }

    double alpha = 1.0;
    if (obj.contains(QLatin1String("alpha"))) {
        if (!parseDtcgColorComponent(obj.value(QLatin1String("alpha")), &alpha) || alpha < 0.0 || alpha > 1.0) {
            setDtcgError(errorMessage, QStringLiteral("Invalid DTCG alpha at %1").arg(path));
            return {};
        }
    }

    if (space == QLatin1String("srgb")) {
        if (c0 < 0.0 || c0 > 1.0 || c1 < 0.0 || c1 > 1.0 || c2 < 0.0 || c2 > 1.0) {
            setDtcgError(errorMessage, QStringLiteral("Out-of-range sRGB components at %1").arg(path));
            return {};
        }
        return QColor(qRound(c0 * 255.0), qRound(c1 * 255.0), qRound(c2 * 255.0), qRound(alpha * 255.0));
    }
    if (space == QLatin1String("oklch"))
        return Oklch::toRgb({c0, std::max(0.0, c1), c2, alpha});

    setDtcgError(errorMessage, QStringLiteral("Unsupported DTCG colorSpace '%1' at %2").arg(space, path));
    return {};
}

bool parseDtcgPixelDimension(const QJsonValue& value, const QString& path, int* pxOut, QString* errorMessage)
{
    double numeric = -1.0;
    if (value.isDouble()) {
        numeric = value.toDouble(-1.0);
    } else if (value.isString()) {
        QString s = value.toString().trimmed().toLower();
        if (!s.endsWith(QLatin1String("px")))
            return setDtcgError(errorMessage, QStringLiteral("DTCG dimension must use px units at %1").arg(path));
        bool ok = false;
        numeric = s.left(s.length() - 2).trimmed().toDouble(&ok);
        if (!ok)
            return setDtcgError(errorMessage, QStringLiteral("Invalid DTCG pixel dimension at %1").arg(path));
    } else if (value.isObject()) {
        const QJsonObject obj = value.toObject();
        const QString unit = obj.value(QLatin1String("unit")).toString().toLower();
        if (unit != QLatin1String("px") || !obj.value(QLatin1String("value")).isDouble())
            return setDtcgError(errorMessage, QStringLiteral("DTCG dimension object must use px at %1").arg(path));
        numeric = obj.value(QLatin1String("value")).toDouble(-1.0);
    } else {
        return setDtcgError(errorMessage, QStringLiteral("Invalid DTCG dimension value at %1").arg(path));
    }

    if (!std::isfinite(numeric) || numeric < 0.0 || numeric > 64.0 || numeric != static_cast<int>(numeric))
        return setDtcgError(errorMessage, QStringLiteral("Out-of-range radius dimension at %1").arg(path));
    *pxOut = static_cast<int>(numeric);
    return true;
}

bool parseDtcgFontFamilyValue(const QJsonValue& value, const QString& path, QString* out, QString* errorMessage)
{
    if (value.isString()) {
        *out = value.toString();
        return true;
    }
    if (value.isArray()) {
        const QJsonArray arr = value.toArray();
        if (!arr.isEmpty()
            && std::all_of(arr.begin(), arr.end(), [](const QJsonValue& family) { return family.isString(); })) {
            *out = arr.first().toString();
            return true;
        }
    }
    return setDtcgError(errorMessage, QStringLiteral("Invalid DTCG fontFamily value at %1").arg(path));
}

bool parseDtcgOverridesImpl(const QJsonObject& dtcg,
    ThemeRegistry::ExtendedSnapshot base,
    QJsonObject* specOut,
    QString* error)
{
    if (error)
        error->clear();

    TokenReader reader(dtcg, error);
    QJsonObject spec;
    QColor seed;
    QSet<QString> extraGroups;
    // Only known Fluent paths modify the theme. Other top-level groups can supply referenced primitives.
    auto visit = [&](auto&& self, const QJsonObject& group, const QString& parent) -> bool {
        for (auto it = group.begin(); it != group.end(); ++it) {
            const QString key = it.key();
            if (key.startsWith(QLatin1Char('$')))
                continue;
            if (key.isEmpty() || key.contains(QLatin1Char('.')))
                return setDtcgError(error, QStringLiteral("Invalid DTCG name '%1' in %2").arg(key, parent));
            const QString path = parent.isEmpty() ? key : parent + QLatin1Char('.') + key;
            if (parent.isEmpty() && key != QLatin1String("brand") && key != QLatin1String("color")
                && key != QLatin1String("dimension") && key != QLatin1String("fontFamily")
                && key != QLatin1String("number")) {
                extraGroups.insert(key);
                continue;
            }
            if (!it.value().isObject())
                return setDtcgError(error, QStringLiteral("Expected a DTCG object at %1").arg(path));
            const bool colorMode = parent == QLatin1String("color")
                && (key == QLatin1String("light") || key == QLatin1String("dark") || key == QLatin1String("contrast"));
            if (parent.isEmpty() || colorMode || path == QLatin1String("dimension.radius")) {
                if (it.value().toObject().contains(QLatin1String("$value")))
                    return setDtcgError(error, QStringLiteral("Expected a DTCG group at %1").arg(path));
                if (!self(self, it.value().toObject(), path))
                    return false;
                continue;
            }

            QJsonValue value;
            QString section;
            QString field = key;
            QJsonValue converted;
            if (path == QLatin1String("brand.seed")
                || (parent.startsWith(QLatin1String("color.")) && isKnownColorKey(key))) {
                if (!reader.read(path, QStringLiteral("color"), &value))
                    return false;
                const QColor color = parseDtcgColorValue(value, path, error);
                if (!color.isValid())
                    return false;
                if (path == QLatin1String("brand.seed")) {
                    seed = color;
                    continue;
                }
                section = parent.mid(6);
                converted = colorToHex(color);
            } else if (parent == QLatin1String("dimension.radius")
                && (key == QLatin1String("none") || key == QLatin1String("control")
                    || key == QLatin1String("overlay"))) {
                int px = 0;
                if (!reader.read(path, QStringLiteral("dimension"), &value)
                    || !parseDtcgPixelDimension(value, path, &px, error))
                    return false;
                section = QStringLiteral("radius");
                converted = px;
            } else if (path == QLatin1String("fontFamily.ui")) {
                QString family;
                if (!reader.read(path, QStringLiteral("fontFamily"), &value)
                    || !parseDtcgFontFamilyValue(value, path, &family, error))
                    return false;
                section = QStringLiteral("font");
                field = QStringLiteral("family");
                converted = family;
            } else if (path == QLatin1String("number.fontScale")) {
                if (!reader.read(path, QStringLiteral("number"), &value))
                    return false;
                const double scale = value.toDouble(-1.0);
                if (!std::isfinite(scale) || scale < 0.5 || scale > 4.0)
                    return setDtcgError(error, QStringLiteral("DTCG number.fontScale must be in [0.5, 4.0]"));
                section = QStringLiteral("font");
                field = QStringLiteral("scale");
                converted = scale;
            } else {
                return setDtcgError(error, QStringLiteral("Unknown Fluent token at %1").arg(path));
            }
            QJsonObject fields = spec.value(section).toObject();
            fields.insert(field, converted);
            spec.insert(section, fields);
        }
        return true;
    };
    if (!visit(visit, dtcg, {}))
        return false;
    extraGroups.subtract(reader.referencedGroups);
    if (!extraGroups.isEmpty())
        return setDtcgError(error, QStringLiteral("Unsupported DTCG section: %1").arg(*extraGroups.cbegin()));
    if (seed.isValid()) {
        detail::applyThemeSpec(base, spec);
        const QJsonObject derived = detail::brandOverrides(seed, base.base);
        for (auto it = derived.begin(); it != derived.end(); ++it) {
            QJsonObject mode = it.value().toObject();
            const QJsonObject explicitFields = spec.value(it.key()).toObject();
            for (auto field = explicitFields.begin(); field != explicitFields.end(); ++field)
                mode.insert(field.key(), field.value());
            spec.insert(it.key(), mode);
        }
    }
    *specOut = spec;
    return true;
}

} // namespace

namespace UserTheme {
QJsonObject exportDtcgTokens()
{
    const ThemeRegistry::ExtendedSnapshot snapshot = ThemeRegistry::instance().extendedSnapshot();

    QJsonObject colorGroup;
    colorGroup.insert(QStringLiteral("$type"), QStringLiteral("color"));
    colorGroup.insert(QStringLiteral("light"), colorsToDtcg(snapshot.base.lightColors));
    colorGroup.insert(QStringLiteral("dark"), colorsToDtcg(snapshot.base.darkColors));
    colorGroup.insert(QStringLiteral("contrast"), colorsToDtcg(snapshot.contrastColors));

    auto pxToken = [](int px) {
        return QJsonObject{{QStringLiteral("$value"),
            QJsonObject{{QStringLiteral("value"), px}, {QStringLiteral("unit"), QStringLiteral("px")}}}};
    };
    QJsonObject radiusGroup;
    radiusGroup.insert(QStringLiteral("none"), pxToken(snapshot.base.radius.none));
    radiusGroup.insert(QStringLiteral("control"), pxToken(snapshot.base.radius.control));
    radiusGroup.insert(QStringLiteral("overlay"), pxToken(snapshot.base.radius.overlay));

    QJsonObject dimensionGroup;
    dimensionGroup.insert(QStringLiteral("$type"), QStringLiteral("dimension"));
    dimensionGroup.insert(QStringLiteral("radius"), radiusGroup);

    QJsonObject fontFamilyGroup;
    fontFamilyGroup.insert(QStringLiteral("$type"), QStringLiteral("fontFamily"));
    fontFamilyGroup.insert(QStringLiteral("ui"),
        QJsonObject{{QStringLiteral("$value"), snapshot.base.fontFamilyOverride}});

    QJsonObject numberGroup;
    numberGroup.insert(QStringLiteral("$type"), QStringLiteral("number"));
    numberGroup.insert(QStringLiteral("fontScale"), QJsonObject{{QStringLiteral("$value"), snapshot.base.fontScale}});

    QJsonObject fluentExt;
    fluentExt.insert(QStringLiteral("schemaVersion"), 1);
    fluentExt.insert(QStringLiteral("theme"), QStringLiteral("fluent"));
    QJsonObject extensions;
    extensions.insert(QStringLiteral("fluentqt"), fluentExt);

    QJsonObject root;
    root.insert(QStringLiteral("$description"), QStringLiteral("Fluent-Qt design tokens (DTCG 2025.10)"));
    root.insert(QStringLiteral("$extensions"), extensions);
    root.insert(QStringLiteral("color"), colorGroup);
    root.insert(QStringLiteral("dimension"), dimensionGroup);
    root.insert(QStringLiteral("fontFamily"), fontFamilyGroup);
    root.insert(QStringLiteral("number"), numberGroup);
    return root;
}

QJsonObject parseDtcgOverrides(const QJsonObject& dtcg, QString* errorMessage)
{
    QJsonObject spec;
    if (!parseDtcgOverridesImpl(dtcg, ThemeRegistry::defaultExtendedSnapshot(), &spec, errorMessage))
        return {};
    return spec;
}

bool applyDtcgTokens(const QJsonObject& dtcg, QString* errorMessage)
{
    QJsonObject spec;
    if (!parseDtcgOverridesImpl(dtcg, ThemeRegistry::instance().extendedSnapshot(), &spec, errorMessage))
        return false;
    return applyOverrides(spec);
}

} // namespace UserTheme
} // namespace fluent
