#include "viewmodel/GalleryUserTheme.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSettings>

#include "components/foundation/UserTheme.h"
#include "platform/GalleryPlatform.h"

namespace fluent::gallery {
namespace {

QString accentStorageKey()
{
    return QStringLiteral("appearance/accent/fluent");
}

} // namespace

namespace GalleryUserTheme {

fluent::detail::AccentPreference apply()
{
    const auto desktop = fluent::detail::applyStoredTheme();
    if (platform::capabilities().editsThemeFiles)
        return desktop;
    const QSettings settings = platform::createSettings();
    const QString stored = settings.value(accentStorageKey()).toString();
    const QJsonDocument document = QJsonDocument::fromJson(stored.toUtf8());
    fluent::detail::AccentPreference preference;
    if (document.isObject()) {
        preference = fluent::detail::AccentPreference::fromJson(document.object());
    } else {
        preference.seed = QColor(stored);
        preference.adaptive = !preference.seed.isValid()
            || settings.value(QStringLiteral("appearance/accent/mode")).toString() == QLatin1String("brand-seed");
    }
    if (preference.seed.isValid()) {
        if (preference.adaptive)
            UserTheme::applyBrandSeed(preference.seed);
        else
            UserTheme::applyAccentOverride(preference.seed);
    }
    return preference;
}

QString filePath()
{
    if (!platform::capabilities().editsThemeFiles)
        return {};
    return UserTheme::filePath();
}

QString directory()
{
    if (!platform::capabilities().editsThemeFiles)
        return {};
    return UserTheme::directory();
}

bool exportTemplate(bool overwrite)
{
    if (!platform::capabilities().editsThemeFiles)
        return false;
    return UserTheme::exportTemplate(overwrite);
}

QString dtcgFilePath()
{
    if (!platform::capabilities().editsThemeFiles)
        return {};
    return QDir(UserTheme::directory()).filePath(QStringLiteral("fluent-dtcg.json"));
}

bool exportDtcgTokens(bool overwrite)
{
    if (!platform::capabilities().editsThemeFiles)
        return false;
    const QString path = dtcgFilePath();
    if (!overwrite && QFile::exists(path))
        return false;
    if (!QDir().mkpath(UserTheme::directory()))
        return false;

    const QByteArray payload = QJsonDocument(UserTheme::exportDtcgTokens()).toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    return file.write(payload) == payload.size() && file.commit();
}

bool saveAccent(const fluent::detail::AccentPreference& preference, bool editColors)
{
    if (platform::capabilities().editsThemeFiles)
        return fluent::detail::saveAccentPreference(preference, editColors);
    QSettings settings = platform::createSettings();
    const auto previous = settings.value(accentStorageKey());
    settings.setValue(accentStorageKey(),
        QString::fromUtf8(QJsonDocument(preference.toJson()).toJson(QJsonDocument::Compact)));
    settings.sync();
    if (settings.status() == QSettings::NoError)
        return true;
    if (previous.isValid())
        settings.setValue(accentStorageKey(), previous);
    else
        settings.remove(accentStorageKey());
    return false;
}

QColor defaultAccent(bool dark)
{
    return UserTheme::defaultAccent(dark);
}

} // namespace GalleryUserTheme

} // namespace fluent::gallery
