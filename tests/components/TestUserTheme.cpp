#include "components/basicinput/Button.h"
#include "basicinput/ControlSurfaceTestUtils.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/foundation/UserTheme.h"
#include "design/Oklch.h"
#include "design/ThemeColors.h"
#include "components/foundation/private/ThemeColorFields_p.h"
#include "components/foundation/private/ThemeSpec_p.h"
#include <QSet>
#include <algorithm>
#include <vector>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include <gtest/gtest.h>

namespace {

class UserThemeTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        QFile::remove(fluent::UserTheme::filePath());
        fluent::ThemeRegistry::instance().resetToDefaults();
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }

    void TearDown() override
    {
        QFile::remove(fluent::UserTheme::filePath());
        fluent::ThemeRegistry::instance().resetToDefaults();
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }
};

TEST_F(UserThemeTest, Contract_PathAndDefaultsAreFluentOnly)
{
    EXPECT_EQ(fluent::UserTheme::filePath(),
        QDir(fluent::UserTheme::directory()).filePath(QStringLiteral("fluent.json")));
    EXPECT_EQ(fluent::UserTheme::defaultAccent(false), QColor(QStringLiteral("#005FB8")));
    EXPECT_EQ(fluent::UserTheme::defaultAccent(true), QColor(QStringLiteral("#60CDFF")));
}

TEST_F(UserThemeTest, Contract_ApplyDoesNotCreateUserFile)
{
    const QString path = fluent::UserTheme::filePath();

    fluent::UserTheme::apply();

    EXPECT_FALSE(QFile::exists(path));
}

TEST_F(UserThemeTest, Contract_ExportWritesVersionedEnvelopeAndPreservesIt)
{
    const QString path = fluent::UserTheme::filePath();

    ASSERT_TRUE(fluent::UserTheme::exportTemplate());
    EXPECT_FALSE(fluent::UserTheme::exportTemplate());

    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    ASSERT_TRUE(document.isObject());
    const QJsonObject root = document.object();
    EXPECT_EQ(root.value(QStringLiteral("schemaVersion")).toInt(), 1);
    EXPECT_EQ(root.value(QStringLiteral("theme")).toString(), QStringLiteral("fluent"));
    const QJsonObject overrides = root.value(QStringLiteral("overrides")).toObject();
    EXPECT_TRUE(overrides.value(QStringLiteral("radius")).isObject());
    EXPECT_TRUE(overrides.value(QStringLiteral("light")).isObject());
    EXPECT_TRUE(overrides.value(QStringLiteral("dark")).isObject());
}

TEST_F(UserThemeTest, Contract_OnlyPublicColorsRoundTripAndEveryPaletteFieldHasChangeDetection)
{
    using fluent::FluentElement;
    using Colors = FluentElement::Colors;
    auto& registry = fluent::ThemeRegistry::instance();
    const auto defaults = fluent::ThemeRegistry::defaultExtendedSnapshot();
    EXPECT_EQ(defaults.base.lightColors.textOnAccent, ThemeColors::Light::Text::OnAccentPrimary);
    EXPECT_EQ(defaults.base.darkColors.textOnAccent, ThemeColors::Dark::Text::OnAccentPrimary);
    EXPECT_EQ(defaults.contrastColors.textOnAccent, ThemeColors::Contrast::Text::OnAccent);
    EXPECT_EQ(defaults.base.lightColors.bgLayerOverlay, ThemeColors::Light::BackgroundLayerOverlay);
    EXPECT_EQ(defaults.base.darkColors.bgLayerOverlay, ThemeColors::Dark::BackgroundLayerOverlay);
    EXPECT_EQ(defaults.contrastColors.bgLayerOverlay, ThemeColors::Contrast::BackgroundLayerOverlay);
    const auto checkCharts = [](const Colors& colors, const std::vector<QColor>& tokens) {
        ASSERT_EQ(static_cast<size_t>(colors.charts.size()), tokens.size());
        EXPECT_TRUE(std::equal(tokens.cbegin(), tokens.cend(), colors.charts.cbegin()));
    };
    checkCharts(defaults.base.lightColors, ThemeColors::Light::Charts);
    checkCharts(defaults.base.darkColors, ThemeColors::Dark::Charts);
    checkCharts(defaults.contrastColors, ThemeColors::Contrast::Charts);

    ASSERT_TRUE(fluent::UserTheme::exportTemplate());
    QFile file(fluent::UserTheme::filePath());
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const auto exported =
        QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("overrides")).toObject();
    const QColor marker(17, 33, 71, 193);
    const QString token = fluent::detail::colorToHex(marker);
    for (auto theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
        const QString mode = theme == FluentElement::Light ? QStringLiteral("light")
            : theme == FluentElement::Dark
            ? QStringLiteral("dark")
            : QStringLiteral("contrast");
        SCOPED_TRACE(mode.toStdString());
        const auto keys = exported.value(mode).toObject();
        const auto base = registry.colors(theme);
        auto colors = base;
        auto verifyField = [&](QColor& field) {
            ASSERT_TRUE(field.isValid());
            const auto original = field;
            field = original == marker ? QColor(Qt::magenta) : marker;
            const auto revision = registry.revision();
            registry.setColors(theme, colors);
            EXPECT_EQ(registry.revision(), revision + 1);
            registry.setColors(theme, colors);
            EXPECT_EQ(registry.revision(), revision + 1);
            // Release the registry's shared chart palette before writing through a QList element reference.
            registry.setColors(theme, base);
            EXPECT_EQ(registry.revision(), revision + 2);
            field = original;
        };

        // Compare one field at a time. A sparse accent override can derive additional colors.
        QSet<QString> names;
        fluent::detail::forEachColorField(colors, [&](const char* key, QColor& field) {
            SCOPED_TRACE(key);
            const QString name = QString::fromLatin1(key);
            EXPECT_FALSE(names.contains(name));
            names.insert(name);
            EXPECT_EQ(keys.value(name).toString(), fluent::detail::colorToHex(field));
            verifyField(field);
            auto spec = defaults;
            const QJsonObject overrideSpec{{mode, QJsonObject{{name, token}}}};
            ASSERT_TRUE(fluent::detail::validateThemeSpec(overrideSpec));
            fluent::detail::applyThemeSpec(spec, overrideSpec);
            const auto& applied = theme == FluentElement::Light ? spec.base.lightColors
                : theme == FluentElement::Dark
                ? spec.base.darkColors
                : spec.contrastColors;
            fluent::detail::forEachColorField(applied, [&](const char* fieldName, const QColor& value) {
                if (QLatin1String(fieldName) == name)
                    EXPECT_EQ(value, marker);
            });
        });
        EXPECT_EQ(keys.size(), names.size());
        EXPECT_EQ(names.size(), 39);
        for (auto member :
            {&Colors::grey10, &Colors::grey20, &Colors::grey30, &Colors::grey40, &Colors::grey50, &Colors::grey60,
                &Colors::grey90, &Colors::grey130, &Colors::grey160, &Colors::grey190, &Colors::subtleTransparent})
            verifyField(colors.*member);
        ASSERT_FALSE(colors.charts.isEmpty());
        verifyField(colors.charts.first());
        for (const auto& reserved : {QStringLiteral("grey10"), QStringLiteral("subtleTransparent"),
                 QStringLiteral("charts"), QStringLiteral("unknownColor")}) {
            EXPECT_FALSE(keys.contains(reserved));
            EXPECT_FALSE(fluent::detail::validateThemeSpec(QJsonObject{{mode, QJsonObject{{reserved, token}}}}));
        }
    }
}

TEST_F(UserThemeTest, Contract_LegacyFlatThemeMigratesOnExplicitEdit)
{
    using fluent::ThemeRegistry;
    const QString path = fluent::UserTheme::filePath();
    ASSERT_TRUE(QDir().mkpath(fluent::UserTheme::directory()));

    QJsonObject radius;
    radius.insert(QStringLiteral("control"), 17);
    QJsonObject light;
    light.insert(QStringLiteral("bgCanvas"), QStringLiteral("#123456"));
    QJsonObject dark;
    dark.insert(QStringLiteral("bgCanvas"), QStringLiteral("#654321"));
    QJsonObject legacy;
    legacy.insert(QStringLiteral("radius"), radius);
    legacy.insert(QStringLiteral("light"), light);
    legacy.insert(QStringLiteral("dark"), dark);

    QFile legacyFile(path);
    ASSERT_TRUE(legacyFile.open(QIODevice::WriteOnly | QIODevice::Text));
    const QByteArray legacyPayload = QJsonDocument(legacy).toJson();
    ASSERT_EQ(legacyFile.write(legacyPayload), legacyPayload.size());
    legacyFile.close();

    fluent::UserTheme::apply();
    EXPECT_EQ(ThemeRegistry::instance().radius().control, 17);
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).bgCanvas.rgb(),
        QColor(QStringLiteral("#123456")).rgb());
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Dark).bgCanvas.rgb(),
        QColor(QStringLiteral("#654321")).rgb());

    const QColor picked(QStringLiteral("#4DA04D"));
    fluent::UserTheme::setAccent(picked);

    QFile migratedFile(path);
    ASSERT_TRUE(migratedFile.open(QIODevice::ReadOnly | QIODevice::Text));
    const QJsonObject root = QJsonDocument::fromJson(migratedFile.readAll()).object();
    EXPECT_EQ(root.value(QStringLiteral("schemaVersion")).toInt(), 1);
    EXPECT_EQ(root.value(QStringLiteral("theme")).toString(), QStringLiteral("fluent"));
    const QJsonObject overrides = root.value(QStringLiteral("overrides")).toObject();
    EXPECT_EQ(overrides.value(QStringLiteral("radius")).toObject().value(QStringLiteral("control")).toInt(), 17);
    EXPECT_EQ(overrides.value(QStringLiteral("light")).toObject().value(QStringLiteral("bgCanvas")).toString(),
        QStringLiteral("#123456"));
    EXPECT_EQ(overrides.value(QStringLiteral("dark")).toObject().value(QStringLiteral("bgCanvas")).toString(),
        QStringLiteral("#654321"));
    EXPECT_EQ(overrides.value(QStringLiteral("light")).toObject().value(QStringLiteral("accentDefault")).toString(),
        QStringLiteral("#4DA04D"));
    EXPECT_EQ(overrides.value(QStringLiteral("dark")).toObject().value(QStringLiteral("accentDefault")).toString(),
        QStringLiteral("#4DA04D"));
}

TEST_F(UserThemeTest, Contract_UnsupportedSchemaIsIgnoredAndPreserved)
{
    using fluent::ThemeRegistry;
    ASSERT_TRUE(QDir().mkpath(fluent::UserTheme::directory()));

    QJsonObject light;
    light.insert(QStringLiteral("accentDefault"), QStringLiteral("#FF0000"));
    QJsonObject overrides;
    overrides.insert(QStringLiteral("light"), light);
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 999);
    root.insert(QStringLiteral("theme"), QStringLiteral("fluent"));
    root.insert(QStringLiteral("overrides"), overrides);

    QFile file(fluent::UserTheme::filePath());
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
    const QByteArray payload = QJsonDocument(root).toJson();
    ASSERT_EQ(file.write(payload), payload.size());
    file.close();

    fluent::UserTheme::apply();
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault.rgb(),
        fluent::UserTheme::defaultAccent(false).rgb());

    fluent::UserTheme::setAccent(QColor(QStringLiteral("#4DA04D")));
    QFile preservedFile(fluent::UserTheme::filePath());
    ASSERT_TRUE(preservedFile.open(QIODevice::ReadOnly | QIODevice::Text));
    EXPECT_EQ(preservedFile.readAll(), payload);
}

TEST_F(UserThemeTest, Contract_MalformedThemeIsNotOverwrittenByAccentEdit)
{
    ASSERT_TRUE(QDir().mkpath(fluent::UserTheme::directory()));
    const QByteArray malformedPayload("{ this is not valid JSON");

    QFile file(fluent::UserTheme::filePath());
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
    ASSERT_EQ(file.write(malformedPayload), malformedPayload.size());
    file.close();

    fluent::UserTheme::setAccent(QColor(QStringLiteral("#4DA04D")));

    QFile preservedFile(fluent::UserTheme::filePath());
    ASSERT_TRUE(preservedFile.open(QIODevice::ReadOnly | QIODevice::Text));
    EXPECT_EQ(preservedFile.readAll(), malformedPayload);
}

TEST_F(UserThemeTest, Contract_SetAccentPersistsSparseOverrideAndDerivesVariants)
{
    using fluent::ThemeRegistry;
    const QColor picked(0x4D, 0xA0, 0x4D);

    fluent::UserTheme::setAccent(picked);

    QFile file(fluent::UserTheme::filePath());
    ASSERT_TRUE(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    const QJsonObject overrides = root.value(QStringLiteral("overrides")).toObject();
    for (const QString& modeName : {QStringLiteral("light"), QStringLiteral("dark")}) {
        const QJsonObject mode = overrides.value(modeName).toObject();
        EXPECT_EQ(mode.size(), 1);
        EXPECT_EQ(mode.value(QStringLiteral("accentDefault")).toString(), QStringLiteral("#4DA04D"));
    }

    fluent::UserTheme::apply();
    for (bool dark : {false, true}) {
        const auto colors = ThemeRegistry::instance().colors(
            dark ? fluent::FluentElement::Dark : fluent::FluentElement::Light);
        EXPECT_EQ(colors.accentDefault.rgb(), picked.rgb()) << "dark=" << dark;
        EXPECT_EQ(colors.accentSecondary.rgb(), picked.rgb()) << "dark=" << dark;
        EXPECT_EQ(colors.accentTertiary.rgb(), picked.rgb()) << "dark=" << dark;
        EXPECT_EQ(colors.textAccentPrimary.rgb(), picked.rgb()) << "dark=" << dark;
    }

    fluent::UserTheme::clearAccent();
    fluent::UserTheme::apply();
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault.rgb(),
        fluent::UserTheme::defaultAccent(false).rgb());
}

TEST_F(UserThemeTest, Contract_InMemoryAccentDoesNotWriteAndInvalidColorIsNoOp)
{
    auto& registry = fluent::ThemeRegistry::instance();
    const quint64 initialRevision = registry.revision();

    fluent::UserTheme::applyAccentOverride(QColor());
    EXPECT_EQ(registry.revision(), initialRevision);

    const QColor picked(QStringLiteral("#AA3377"));
    fluent::UserTheme::applyAccentOverride(picked);

    EXPECT_FALSE(QFile::exists(fluent::UserTheme::filePath()));
    EXPECT_EQ(registry.colors(fluent::FluentElement::Light).accentDefault.rgb(), picked.rgb());
    EXPECT_EQ(registry.colors(fluent::FluentElement::Dark).accentDefault.rgb(), picked.rgb());
    EXPECT_GT(registry.revision(), initialRevision);
}

TEST_F(UserThemeTest, Contract_CustomBgLayerOverlayAppliesThroughUserTheme)
{
    using fluent::ThemeRegistry;
    const QString path = fluent::UserTheme::filePath();
    ASSERT_TRUE(QDir().mkpath(fluent::UserTheme::directory()));

    QJsonObject light;
    light.insert(QStringLiteral("bgLayerOverlay"), QStringLiteral("#11223344"));
    QJsonObject dark;
    dark.insert(QStringLiteral("bgLayerOverlay"), QStringLiteral("#55667788"));
    QJsonObject root;
    root.insert(QStringLiteral("schemaVersion"), 1);
    root.insert(QStringLiteral("theme"), QStringLiteral("fluent"));
    QJsonObject overrides;
    overrides.insert(QStringLiteral("light"), light);
    overrides.insert(QStringLiteral("dark"), dark);
    root.insert(QStringLiteral("overrides"), overrides);

    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
    const QByteArray payload = QJsonDocument(root).toJson();
    ASSERT_EQ(file.write(payload), payload.size());
    file.close();

    fluent::UserTheme::apply();
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).bgLayerOverlay.rgba(),
        QColor(0x11, 0x22, 0x33, 0x44).rgba());
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Dark).bgLayerOverlay.rgba(),
        QColor(0x55, 0x66, 0x77, 0x88).rgba());
}

TEST_F(UserThemeTest, Contract_BrandSeedAppliesAndPersistsPerceptuallyAdjustedTokens)
{
    using fluent::ThemeRegistry;
    const QColor amber(QStringLiteral("#FFB900"));

    QFile fixtures(QFINDTESTDATA("data/adaptive-brand-colors.json"));
    ASSERT_TRUE(fixtures.open(QIODevice::ReadOnly));
    const auto samples = QJsonDocument::fromJson(fixtures.readAll()).object();
    ASSERT_FALSE(samples.isEmpty());
    for (auto item = samples.begin(); item != samples.end(); ++item)
        EXPECT_EQ(fluent::UserTheme::deriveBrandOverrides(QColor(item.key())), item.value().toObject())
            << qPrintable(item.key());

    EXPECT_FALSE(fluent::UserTheme::applyBrandSeed(QColor()));
    EXPECT_TRUE(fluent::UserTheme::deriveBrandOverrides(QColor()).isEmpty());

    ASSERT_TRUE(fluent::UserTheme::applyBrandSeed(amber));
    const auto light = ThemeRegistry::instance().colors(fluent::FluentElement::Light);
    const auto dark = ThemeRegistry::instance().colors(fluent::FluentElement::Dark);
    EXPECT_EQ(light.textOnAccent, QColor(Qt::black));
    EXPECT_EQ(dark.textOnAccent, QColor(Qt::black));
    EXPECT_GE(Oklch::contrastRatio(light.textAccentPrimary, light.bgLayer), 4.5);
    EXPECT_GE(Oklch::contrastRatio(dark.textAccentPrimary, dark.bgLayer), 7.0);
    EXPECT_FALSE(fluent::UserTheme::applyBrandSeed(amber));

    ASSERT_TRUE(fluent::UserTheme::setBrandSeed(amber));
    ASSERT_TRUE(QFile::exists(fluent::UserTheme::filePath()));
    fluent::ThemeRegistry::instance().resetToDefaults();
    const auto saved = fluent::UserTheme::applyStoredTheme();
    EXPECT_EQ(saved.seed, amber);
    EXPECT_TRUE(saved.adaptive);
    const auto decoded = fluent::UserTheme::AccentPreference::fromJson(saved.toJson());
    EXPECT_EQ(decoded.seed, saved.seed);
    EXPECT_EQ(decoded.adaptive, saved.adaptive);
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).textOnAccent, QColor(Qt::black));
    EXPECT_GE(Oklch::contrastRatio(ThemeRegistry::instance().colors(fluent::FluentElement::Light).textAccentPrimary,
                  ThemeRegistry::instance().colors(fluent::FluentElement::Light).bgLayer),
        4.5);

    fluent::UserTheme::clearAccent();
    fluent::UserTheme::apply();
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault,
        fluent::UserTheme::defaultAccent(false));
}

TEST_F(UserThemeTest, Contract_ApplyOverridesSupportsOklchAndAccessibleOnAccentFallback)
{
    ASSERT_TRUE(fluent::UserTheme::applyOverrides(
        {{QStringLiteral("light"), QJsonObject{{QStringLiteral("accentDefault"), QStringLiteral("#FFB900")}}},
            {QStringLiteral("dark"),
                QJsonObject{{QStringLiteral("accentDefault"), QStringLiteral("oklch(0.78 0.16 250)")}}}}));
    const auto light = fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Light);
    const auto dark = fluent::ThemeRegistry::instance().colors(fluent::FluentElement::Dark);
    EXPECT_EQ(light.textOnAccent, QColor(Qt::black));
    EXPECT_EQ(dark.textOnAccent, QColor(Qt::black));
}

TEST_F(UserThemeTest, TranslucentAccentUsesRenderedLayerAndHonorsExplicitText)
{
    using fluent::FluentElement;
    const QJsonObject accent{{"accentDefault", "#7840FF20"}};
    ASSERT_TRUE(fluent::UserTheme::applyOverrides({{"light", accent}, {"dark", accent}}));
    fluent::basicinput::Button button(QStringLiteral("MMMM"));
    button.setFluentStyle(fluent::basicinput::Button::Accent);
    button.resize(160, 40);
    for (const auto theme : {FluentElement::Light, FluentElement::Dark}) {
        FluentElement::setTheme(theme);
        const auto colors = fluent::ThemeRegistry::instance().colors(theme);
        const QColor ink = theme == FluentElement::Light ? Qt::black : Qt::white;
        EXPECT_EQ(colors.textOnAccent, ink);
        const QImage image = fluent::testutils::renderControlSurface(button, 2, colors.bgLayer);
        const QColor fill = image.pixelColor(16, image.height() / 2);
        EXPECT_GT(fluent::testutils::surfaceColorPixels(image, ink), 0);
        EXPECT_GE(Oklch::contrastRatio(ink, fill), 4.5);
    }
    ASSERT_TRUE(fluent::UserTheme::applyOverrides(
        {{"light", QJsonObject{{"bgLayer", "#00000010"}, {"bgCanvas", "#FAFAFA"}, {"accentDefault", "#7840FF20"}}}}));
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(FluentElement::Light).textOnAccent, QColor(Qt::black));
    ASSERT_TRUE(fluent::UserTheme::applyOverrides(
        {{"light", QJsonObject{{"accentDefault", "#7840FF20"}, {"textOnAccent", "#123456"}}}}));
    EXPECT_EQ(fluent::ThemeRegistry::instance().colors(FluentElement::Light).textOnAccent, QColor("#123456"));
}

TEST_F(UserThemeTest, Contract_DtcgExportParseRoundTripAliasesAndValidation)
{
    using fluent::ThemeRegistry;

    ASSERT_TRUE(fluent::UserTheme::applyOverrides({
        {QStringLiteral("radius"), QJsonObject{{QStringLiteral("control"), 9}}},
        {QStringLiteral("font"), QJsonObject{{QStringLiteral("scale"), 1.25}}},
        {QStringLiteral("light"), QJsonObject{{QStringLiteral("accentDefault"), QStringLiteral("#7A2454")}}},
    }));
    const ThemeRegistry::ExtendedSnapshot before = ThemeRegistry::instance().extendedSnapshot();
    const QJsonObject exported = fluent::UserTheme::exportDtcgTokens();
    EXPECT_TRUE(exported.contains(QStringLiteral("color")));
    EXPECT_TRUE(exported.contains(QStringLiteral("dimension")));
    EXPECT_TRUE(exported.contains(QStringLiteral("fontFamily")));
    EXPECT_TRUE(exported.contains(QStringLiteral("number")));

    const auto accentValue =
        exported["color"].toObject()["light"].toObject()["accentDefault"].toObject()["$value"].toObject();
    EXPECT_EQ(accentValue["colorSpace"].toString(), QStringLiteral("srgb"));
    EXPECT_EQ(accentValue["components"].toArray(), (QJsonArray{122 / 255.0, 36 / 255.0, 84 / 255.0}));
    const auto radiusValue =
        exported["dimension"].toObject()["radius"].toObject()["control"].toObject()["$value"].toObject();
    EXPECT_EQ(radiusValue, (QJsonObject{{"value", 9}, {"unit", "px"}}));

    ThemeRegistry::instance().resetToDefaults();
    QString error;
    EXPECT_TRUE(fluent::UserTheme::applyDtcgTokens(exported, &error)) << error.toStdString();
    EXPECT_EQ(ThemeRegistry::instance().radius().control, before.base.radius.control);
    EXPECT_NEAR(ThemeRegistry::instance().fontScale(), before.base.fontScale, 1e-4);
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).accentDefault,
        before.base.lightColors.accentDefault);

    // Aliases, OKLCH color objects, and brand.seed expansion with explicit light override.
    const QJsonObject validAliasDtcg{
        {QStringLiteral("brand"),
            QJsonObject{{QStringLiteral("seed"),
                QJsonObject{{QStringLiteral("$type"), QStringLiteral("color")},
                    {QStringLiteral("$value"), QStringLiteral("#FFB900")}}}}},
        {QStringLiteral("color"),
            QJsonObject{{QStringLiteral("$type"), QStringLiteral("color")},
                {QStringLiteral("light"),
                    QJsonObject{{QStringLiteral("bgSolid"),
                        QJsonObject{{QStringLiteral("$value"), QStringLiteral("{color.dark.bgCanvas}")}}}}},
                {QStringLiteral("dark"),
                    QJsonObject{{QStringLiteral("bgCanvas"),
                                    QJsonObject{{QStringLiteral("$value"),
                                        QJsonObject{{QStringLiteral("colorSpace"), QStringLiteral("oklch")},
                                            {QStringLiteral("components"), QJsonArray{0.22, 0.01, 250.0}}}}}},
                        {QStringLiteral("textPrimary"),
                            QJsonObject{{QStringLiteral("$value"),
                                QJsonObject{{QStringLiteral("colorSpace"), QStringLiteral("srgb")},
                                    {QStringLiteral("components"), QJsonArray{0.95, 0.96, 0.98}}}}}}}}}},
        {QStringLiteral("dimension"),
            QJsonObject{{QStringLiteral("$type"), QStringLiteral("dimension")},
                {QStringLiteral("radius"),
                    QJsonObject{{QStringLiteral("overlay"),
                        QJsonObject{{QStringLiteral("$value"),
                            QJsonObject{{QStringLiteral("value"), 12},
                                {QStringLiteral("unit"), QStringLiteral("px")}}}}}}}}},
        {QStringLiteral("number"),
            QJsonObject{{QStringLiteral("$type"), QStringLiteral("number")},
                {QStringLiteral("fontScale"), QJsonObject{{QStringLiteral("$value"), 1.5}}}}},
    };
    EXPECT_TRUE(fluent::UserTheme::applyDtcgTokens(validAliasDtcg, &error)) << error.toStdString();
    EXPECT_EQ(ThemeRegistry::instance().radius().overlay, 12);
    EXPECT_NEAR(ThemeRegistry::instance().fontScale(), 1.5, 1e-4);
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).bgSolid,
        ThemeRegistry::instance().colors(fluent::FluentElement::Dark).bgCanvas);
    EXPECT_EQ(ThemeRegistry::instance().colors(fluent::FluentElement::Light).textOnAccent, QColor(Qt::black));

    // Rejections must populate errorMessage and leave existing state unchanged.
    const auto snapshotBeforeError = ThemeRegistry::instance().extendedSnapshot();
    const QJsonObject cyclicDtcg{{QStringLiteral("color"),
        QJsonObject{{QStringLiteral("$type"), QStringLiteral("color")},
            {QStringLiteral("light"),
                QJsonObject{{QStringLiteral("accentDefault"),
                                QJsonObject{{QStringLiteral("$value"), QStringLiteral("{color.light.bgCanvas}")}}},
                    {QStringLiteral("bgCanvas"),
                        QJsonObject{{QStringLiteral("$value"), QStringLiteral("{color.light.accentDefault}")}}}}}}}};
    EXPECT_TRUE(fluent::UserTheme::parseDtcgOverrides(cyclicDtcg, &error).isEmpty());
    EXPECT_FALSE(error.isEmpty());
    EXPECT_FALSE(fluent::UserTheme::applyDtcgTokens(cyclicDtcg, &error));

    const QJsonObject badUnitDtcg{{QStringLiteral("dimension"),
        QJsonObject{{QStringLiteral("$type"), QStringLiteral("dimension")},
            {QStringLiteral("radius"),
                QJsonObject{
                    {QStringLiteral("control"), QJsonObject{{QStringLiteral("$value"), QStringLiteral("2rem")}}}}}}}};
    EXPECT_FALSE(fluent::UserTheme::applyDtcgTokens(badUnitDtcg, &error));
    EXPECT_FALSE(error.isEmpty());
    EXPECT_EQ(ThemeRegistry::instance().radius().overlay, snapshotBeforeError.base.radius.overlay);
}

TEST_F(UserThemeTest, DtcgReferencesInheritTypesAndRejectMismatchesAtomically)
{
    auto& registry = fluent::ThemeRegistry::instance();
    const QJsonObject palette{{"$type", "color"}, {"blue", QJsonObject{{"$value", "#7840FF20"}}}};
    QJsonObject doc{{"palette", palette},
        {"color", QJsonObject{{"light", QJsonObject{{"accentDefault", QJsonObject{{"$value", "{palette.blue}"}}}}}}}};
    QString error;
    ASSERT_TRUE(fluent::UserTheme::applyDtcgTokens(doc, &error)) << error.toStdString();
    const auto value =
        fluent::UserTheme::exportDtcgTokens()["color"]
            .toObject()["light"]
            .toObject()["accentDefault"]
            .toObject()["$value"]
            .toObject();
    EXPECT_DOUBLE_EQ(value["alpha"].toDouble(), 32 / 255.0);
    EXPECT_EQ(value["components"].toArray(), (QJsonArray{120 / 255.0, 64 / 255.0, 1.0}));
    const auto rev = registry.revision();
    const auto bad = [&](const QJsonObject& extra) {
        auto invalid = doc;
        for (auto it = extra.begin(); it != extra.end(); ++it)
            invalid.insert(it.key(), it.value());
        EXPECT_FALSE(fluent::UserTheme::applyDtcgTokens(invalid, &error));
        EXPECT_FALSE(error.isEmpty());
        EXPECT_EQ(registry.revision(), rev);
    };
    bad({{"number", QJsonObject{{"$type", "color"}, {"fontScale", QJsonObject{{"$value", 1.75}}}}}});
    bad({{"dimension",
        QJsonObject{{"radius", QJsonObject{{"control", QJsonObject{{"$type", "number"}, {"$value", 12}}}}}}}});
    bad({{"fontFamily", QJsonObject{{"ui", QJsonObject{{"$type", "color"}, {"$value", "Arial"}}}}}});
    bad({{"brand", QJsonObject{{"seed", QJsonObject{{"$type", "number"}, {"$value", "{palette.blue}"}}}}}});
    bad({{"palette", QJsonObject{{"$type", "number"}, {"blue", QJsonObject{{"$value", "#000000"}}}}}});
    bad({{"palete", palette}});
}

} // namespace
