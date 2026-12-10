#include "GallerySettings.h"

#include <QApplication>
#include <QCoreApplication>
#include <QEvent>
#include <QPalette>
#include <QSettings>
#include <QTimer>

#include "compatibility/QtCompat.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/ThemeRegistry.h"
#include "platform/GalleryPlatform.h"
#include "support/logging/Log.h"
#include "viewmodel/GalleryUserTheme.h"

namespace fluent::gallery {
namespace {

constexpr char kThemeModeKey[] = "settings/themeMode";
constexpr char kMotionModeKey[] = "settings/motionMode";
constexpr char kNavigationStyleKey[] = "settings/navigationStyle";
constexpr char kWindowEffectKey[] = "settings/windowEffect";
constexpr char kCloseBehaviorKey[] = "settings/closeBehavior";
constexpr char kCloseBehaviorConfirmedKey[] = "settings/closeBehaviorConfirmed";
constexpr char kWindowNormalGeometryKey[] = "window/normalGeometry";
constexpr char kWindowScreenNameKey[] = "window/screenName";
constexpr char kWindowMaximizedKey[] = "window/maximized";
constexpr char kIntroCompletedKey[] = "intro/completed";
constexpr char kLastHomeParticleEffectKey[] = "home/lastParticleEffect";
constexpr char kHomeParticlesEnabledKey[] = "home/particlesEnabled";
constexpr char kInterfaceZoomPercentKey[] = "settings/interfaceZoomPercent";
constexpr char kWindowGeometryZoomPercentKey[] = "window/zoomPercent";
constexpr char kSpatialModeEnabledKey[] = "settings/spatialModeEnabled";

using BackdropEffect = fluent::windowing::BackdropEffect;

// The persisted setting predates the UILib backdrop API. Keep its integer wire format stable so
// existing config.ini files continue to select Normal/Mica/Acrylic respectively.
// zh_CN: 该持久化设置早于 UILib 背景 API；固定整数编码，确保现有 config.ini 仍分别选择 Normal/Mica/Acrylic。
static_assert(static_cast<int>(BackdropEffect::Solid) == 0, "Solid setting must remain 0");
static_assert(static_cast<int>(BackdropEffect::Mica) == 1, "Mica setting must remain 1");
static_assert(static_cast<int>(BackdropEffect::Acrylic) == 2, "Acrylic setting must remain 2");
static_assert(static_cast<int>(GallerySettings::ThemeMode::System) == 0, "System theme setting must remain 0");
static_assert(static_cast<int>(GallerySettings::ThemeMode::Light) == 1, "Light theme setting must remain 1");
static_assert(static_cast<int>(GallerySettings::ThemeMode::Dark) == 2, "Dark theme setting must remain 2");
static_assert(static_cast<int>(GallerySettings::ThemeMode::HighContrast) == 3,
    "High contrast theme setting must remain 3");
static_assert(static_cast<int>(GallerySettings::MotionMode::Full) == 0, "Full motion setting must remain 0");
static_assert(static_cast<int>(GallerySettings::MotionMode::Reduced) == 1, "Reduced motion setting must remain 1");
static_assert(static_cast<int>(GallerySettings::MotionMode::Disabled) == 2, "Disabled motion setting must remain 2");

fluent::FluentElement::Theme systemTheme()
{
    const FluentSystemColorScheme scheme = fluentSystemColorScheme();
    if (scheme == FluentSystemColorScheme::Dark)
        return fluent::FluentElement::Dark;
    if (scheme == FluentSystemColorScheme::Light)
        return fluent::FluentElement::Light;

#ifdef Q_OS_WIN
    const QSettings registry(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat);
    if (registry.contains(QStringLiteral("AppsUseLightTheme"))) {
        return registry.value(QStringLiteral("AppsUseLightTheme"), 1).toInt() == 0
            ? fluent::FluentElement::Dark
            : fluent::FluentElement::Light;
    }
#endif
    if (qApp) {
        const QPalette palette = qApp->palette();
        if (palette.color(QPalette::Window).lightness() < palette.color(QPalette::WindowText).lightness()) {
            return fluent::FluentElement::Dark;
        }
    }
    return fluent::FluentElement::Light;
}

GallerySettings::ThemeMode hostThemeMode(platform::HostTheme theme)
{
    if (theme == platform::HostTheme::HighContrast)
        return GallerySettings::ThemeMode::HighContrast;
    if (theme == platform::HostTheme::Dark)
        return GallerySettings::ThemeMode::Dark;
    if (theme == platform::HostTheme::Light)
        return GallerySettings::ThemeMode::Light;
    return GallerySettings::ThemeMode::System;
}

} // namespace

GallerySettings& GallerySettings::instance()
{
    static auto* settings = new GallerySettings(qApp);
    return *settings;
}

GallerySettings::GallerySettings(QObject* parent) : QObject(parent)
{
    load();
    fluent::MotionPolicy::instance().setMode(m_motionMode);
    if (platform::capabilities().hostControlsTheme) {
        const ThemeMode initialHostMode = hostThemeMode(platform::hostTheme());
        if (initialHostMode != ThemeMode::System)
            m_themeMode = initialHostMode;
        if (m_themeMode == ThemeMode::HighContrast)
            m_spatialModeEnabled = false;
        platform::setHostThemeChangedHandler(this, [this](platform::HostTheme theme) {
            applyHostThemeMode(hostThemeMode(theme));
        });
    }
    // Install user theme overrides before any widget paints so the first frame uses final tokens.
    // zh_CN: 在任何控件绘制前应用用户主题覆盖，保证首帧即使用最终设计 token。
    const auto accent = GalleryUserTheme::apply();
    m_accentSeed = accent.seed;
    m_adaptiveAccent = accent.adaptive;
    if (qApp)
        qApp->installEventFilter(this);
    auto* systemThemePoll = new QTimer(this);
    systemThemePoll->setInterval(1000);
    connect(systemThemePoll, &QTimer::timeout, this, [this]() {
        if (m_themeMode == ThemeMode::System)
            applyThemeMode();
    });
    systemThemePoll->start();
    fluentConnectSystemColorSchemeChanged(this, [this]() {
        if (m_themeMode == ThemeMode::System)
            applyThemeMode();
    });
    applyThemeMode();
    connect(&fluent::MotionPolicy::instance(), &fluent::MotionPolicy::modeChanged, this, [this](MotionMode mode) {
        if (mode != MotionMode::Full)
            setSpatialModeEnabled(false);
    });
}

void GallerySettings::beginSpatialAvailabilityCheck()
{
    m_spatialAvailable = false;
    m_spatialAvailabilityPending = true;
    m_spatialUnavailableReason = tr("3D support is checked when you enable it.");
    emit spatialAvailabilityChanged();
}

void GallerySettings::setSpatialAvailability(bool available, const QString& reason)
{
    const QString effectiveReason = available ? QString() : reason;
    if (!m_spatialAvailabilityPending && m_spatialAvailable == available
        && m_spatialUnavailableReason == effectiveReason)
        return;
    m_spatialAvailabilityPending = false;
    m_spatialAvailable = available;
    m_spatialUnavailableReason = effectiveReason;
    emit spatialAvailabilityChanged();
}

void GallerySettings::setSpatialModeEnabled(bool enabled)
{
    enabled = enabled && fluent::MotionPolicy::instance().mode() == MotionMode::Full
        && fluent::FluentElement::currentTheme() != fluent::FluentElement::HighContrast;
    if (m_spatialModeEnabled == enabled)
        return;
    m_spatialModeEnabled = enabled;
    if (platform::persistenceAvailable())
        platform::createSettings().setValue(QString::fromLatin1(kSpatialModeEnabledKey), enabled);
    emit spatialModeEnabledChanged(enabled);
}

void GallerySettings::setHomeParticlesEnabled(bool enabled)
{
    if (m_homeParticlesEnabled == enabled)
        return;
    m_homeParticlesEnabled = enabled;
    if (platform::persistenceAvailable()) {
        auto settings = platform::createSettings();
        settings.setValue(QString::fromLatin1(kHomeParticlesEnabledKey), enabled);
        settings.sync();
    }
    emit homeParticlesEnabledChanged(enabled);
}

void GallerySettings::setInterfaceZoomPercent(int percent)
{
    percent = interfacezoom::nearestLevel(percent);
    if (m_interfaceZoomPercent == percent)
        return;
    m_interfaceZoomPercent = percent;
    if (platform::persistenceAvailable()) {
        auto settings = platform::createSettings();
        settings.setValue(QString::fromLatin1(kInterfaceZoomPercentKey), percent);
        settings.sync();
    }
    emit interfaceZoomPercentChanged(percent);
}

int GallerySettings::storedInterfaceZoomPercent()
{
    if (!platform::persistenceAvailable())
        return interfacezoom::DefaultPercent;
    return interfacezoom::nearestLevel(platform::createSettings()
            .value(QString::fromLatin1(kInterfaceZoomPercentKey), interfacezoom::DefaultPercent)
            .toInt());
}

void GallerySettings::setLastHomeParticleEffect(const QString& effect)
{
    if (m_lastHomeParticleEffect == effect)
        return;
    m_lastHomeParticleEffect = effect;
    if (platform::persistenceAvailable()) {
        auto settings = platform::createSettings();
        settings.setValue(QString::fromLatin1(kLastHomeParticleEffectKey), effect);
        // Save at selection time so even a quick restart sees the current choice.
        settings.sync();
    }
}

void GallerySettings::setMotionMode(MotionMode mode)
{
    switch (mode) {
    case MotionMode::Full:
    case MotionMode::Reduced:
    case MotionMode::Disabled:
        break;
    default:
        return;
    }
    if (m_motionMode == mode)
        return;

    m_motionMode = mode;
    if (platform::persistenceAvailable()) {
        platform::createSettings().setValue(QString::fromLatin1(kMotionModeKey), static_cast<int>(mode));
    }
    fluent::MotionPolicy::instance().setMode(mode);
    emit motionModeChanged(m_motionMode);
    LOG_INFO(QStringLiteral("GallerySettings motionModeChanged mode=%1").arg(static_cast<int>(mode)));
}

void GallerySettings::setThemeMode(ThemeMode mode)
{
    if (platform::capabilities().hostControlsTheme) {
        applyHostThemeMode(hostThemeMode(platform::hostTheme()));
        return;
    }
    if (m_themeMode == mode)
        return;

    m_themeMode = mode;
    if (platform::persistenceAvailable()) {
        platform::createSettings().setValue(QString::fromLatin1(kThemeModeKey), static_cast<int>(mode));
    }
    applyThemeMode();
    if (mode == ThemeMode::HighContrast)
        setSpatialModeEnabled(false);
    emit themeModeChanged(m_themeMode);
    LOG_INFO(QStringLiteral("GallerySettings themeModeChanged mode=%1").arg(static_cast<int>(mode)));
}

void GallerySettings::applyHostThemeMode(ThemeMode mode)
{
    if (!platform::capabilities().hostControlsTheme || mode == ThemeMode::System) {
        return;
    }
    if (m_themeMode == mode)
        return;

    m_themeMode = mode;
    applyThemeMode();
    emit themeModeChanged(m_themeMode);
    LOG_INFO(QStringLiteral("GallerySettings hostThemeChanged mode=%1").arg(static_cast<int>(mode)));
}

QColor GallerySettings::accentColor() const
{
    return fluent::ThemeRegistry::instance().colors(fluent::FluentElement::currentTheme()).accentDefault;
}

QColor GallerySettings::accentSeedColor() const
{
    return m_accentSeed.isValid() ? m_accentSeed : accentColor();
}

bool GallerySettings::saveAccent(const QColor& seed, bool adaptive, bool editColors)
{
    if (!GalleryUserTheme::saveAccent({seed, adaptive}, editColors))
        return false;
    const bool modeChanged = m_adaptiveAccent != adaptive;
    m_accentSeed = seed;
    m_adaptiveAccent = adaptive;
    if (editColors) {
        GalleryUserTheme::apply();
        emit accentColorChanged(accentColor());
    }
    if (modeChanged)
        emit adaptiveAccentEnabledChanged(adaptive);
    return true;
}

bool GallerySettings::setAdaptiveAccentEnabled(bool enabled)
{
    return m_adaptiveAccent == enabled || saveAccent(m_accentSeed, enabled, m_accentSeed.isValid());
}

bool GallerySettings::setAccentColor(const QColor& accent)
{
    return accent.isValid() && saveAccent(accent, m_adaptiveAccent, true);
}

bool GallerySettings::resetAccentColor()
{
    return saveAccent({}, m_adaptiveAccent, true);
}

void GallerySettings::setNavigationStyle(NavigationStyle style)
{
    if (m_navigationStyle == style)
        return;

    m_navigationStyle = style;
    if (platform::persistenceAvailable()) {
        platform::createSettings().setValue(QString::fromLatin1(kNavigationStyleKey), static_cast<int>(style));
    }
    emit navigationStyleChanged(m_navigationStyle);
    LOG_INFO(QStringLiteral("GallerySettings navigationStyleChanged style=%1").arg(static_cast<int>(style)));
}

void GallerySettings::setWindowEffect(fluent::windowing::BackdropEffect effect)
{
    if (m_windowEffect == effect)
        return;

    m_windowEffect = effect;
    if (platform::persistenceAvailable()) {
        platform::createSettings().setValue(QString::fromLatin1(kWindowEffectKey), static_cast<int>(effect));
    }
    emit windowEffectChanged(m_windowEffect);
    LOG_INFO(QStringLiteral("GallerySettings windowEffectChanged effect=%1").arg(static_cast<int>(effect)));
}

void GallerySettings::setCloseBehavior(CloseBehavior behavior)
{
    if (m_closeBehavior == behavior)
        return;

    m_closeBehavior = behavior;
    if (platform::persistenceAvailable()) {
        platform::createSettings().setValue(QString::fromLatin1(kCloseBehaviorKey), static_cast<int>(behavior));
    }
    emit closeBehaviorChanged(m_closeBehavior);
    LOG_INFO(QStringLiteral("GallerySettings closeBehaviorChanged behavior=%1").arg(static_cast<int>(behavior)));
}

void GallerySettings::setWindowPlacement(const QRect& normalGeometry, const QString& screenName, bool maximized)
{
    const int zoomPercent = qRound(platform::appliedInterfaceZoom() * 100);
    if (m_windowNormalGeometry == normalGeometry && m_windowScreenName == screenName && m_windowMaximized == maximized
        && m_windowGeometryZoomPercent == zoomPercent) {
        return;
    }

    m_windowNormalGeometry = normalGeometry;
    m_windowScreenName = screenName;
    m_windowMaximized = maximized;
    m_windowGeometryZoomPercent = zoomPercent;
    if (!platform::capabilities().persistsWindowPlacement)
        return;
    if (!platform::persistenceAvailable())
        return;

    QSettings settings = platform::createSettings();
    settings.setValue(QString::fromLatin1(kWindowNormalGeometryKey), normalGeometry);
    settings.setValue(QString::fromLatin1(kWindowScreenNameKey), screenName);
    settings.setValue(QString::fromLatin1(kWindowMaximizedKey), maximized);
    settings.setValue(QString::fromLatin1(kWindowGeometryZoomPercentKey), zoomPercent);
}

void GallerySettings::setCloseBehaviorConfirmed(bool confirmed)
{
    if (m_closeBehaviorConfirmed == confirmed)
        return;

    m_closeBehaviorConfirmed = confirmed;
    if (platform::persistenceAvailable()) {
        QSettings settings = platform::createSettings();
        settings.setValue(QString::fromLatin1(kCloseBehaviorConfirmedKey), confirmed);
        if (confirmed) {
            settings.setValue(QString::fromLatin1(kCloseBehaviorKey), static_cast<int>(m_closeBehavior));
        }
    }
}

void GallerySettings::setIntroCompleted(bool completed)
{
    if (m_introCompleted == completed)
        return;

    m_introCompleted = completed;
    if (platform::persistenceAvailable()) {
        platform::createSettings().setValue(QString::fromLatin1(kIntroCompletedKey), completed);
    }
}

bool GallerySettings::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == qApp && event && event->type() == QEvent::ApplicationPaletteChange
        && m_themeMode == ThemeMode::System) {
        applyThemeMode();
    }
    return QObject::eventFilter(watched, event);
}

void GallerySettings::applyThemeMode()
{
    fluent::FluentElement::Theme theme = systemTheme();
    if (m_themeMode == ThemeMode::Light)
        theme = fluent::FluentElement::Light;
    else if (m_themeMode == ThemeMode::Dark)
        theme = fluent::FluentElement::Dark;
    else if (m_themeMode == ThemeMode::HighContrast)
        theme = fluent::FluentElement::HighContrast;
    fluent::FluentElement::setThemeDeferred(theme);
}

void GallerySettings::load()
{
#ifdef FLUENT_QT_HAS_SPATIAL
    m_spatialModeEnabled = true;
#endif
    if (!platform::persistenceAvailable())
        return;

    QSettings settings = platform::createSettings();
    const int theme = qBound(0, settings.value(QString::fromLatin1(kThemeModeKey), 0).toInt(), 3);
    const int motion = qBound(0, settings.value(QString::fromLatin1(kMotionModeKey), 0).toInt(), 2);
    const int navigation = qBound(0, settings.value(QString::fromLatin1(kNavigationStyleKey), 0).toInt(), 4);
    // Default 1 = Mica, matching m_windowEffect's initial value.
    const int windowEffect = qBound(0, settings.value(QString::fromLatin1(kWindowEffectKey), 1).toInt(), 2);
    const int closeBehavior = qBound(0, settings.value(QString::fromLatin1(kCloseBehaviorKey), 1).toInt(), 2);
    m_themeMode = static_cast<ThemeMode>(theme);
    m_motionMode = static_cast<MotionMode>(motion);
    m_navigationStyle = static_cast<NavigationStyle>(navigation);
    m_windowEffect = static_cast<BackdropEffect>(windowEffect);
    m_closeBehavior = static_cast<CloseBehavior>(closeBehavior);
    if (platform::capabilities().persistsWindowPlacement) {
        m_windowNormalGeometry = settings.value(QString::fromLatin1(kWindowNormalGeometryKey)).toRect();
        m_windowScreenName = settings.value(QString::fromLatin1(kWindowScreenNameKey)).toString();
        m_windowMaximized = settings.value(QString::fromLatin1(kWindowMaximizedKey), false).toBool();
    }
    m_closeBehaviorConfirmed = settings.value(QString::fromLatin1(kCloseBehaviorConfirmedKey), false).toBool();
    m_introCompleted = settings.value(QString::fromLatin1(kIntroCompletedKey), false).toBool();
    m_lastHomeParticleEffect = settings.value(QString::fromLatin1(kLastHomeParticleEffectKey)).toString();
    m_homeParticlesEnabled = settings.value(QString::fromLatin1(kHomeParticlesEnabledKey), true).toBool();
    m_interfaceZoomPercent = interfacezoom::nearestLevel(
        settings.value(QString::fromLatin1(kInterfaceZoomPercentKey), interfacezoom::DefaultPercent).toInt());
    // Placement always writes this key with the geometry; without it the
    // geometry predates interface zoom and was saved at 100%.
    // zh_CN: 位置信息总会连同此键一起写入；缺少此键说明几何来自缩放功能之前，按 100% 保存。
    m_windowGeometryZoomPercent = interfacezoom::nearestLevel(
        settings.value(QString::fromLatin1(kWindowGeometryZoomPercentKey), interfacezoom::DefaultPercent).toInt());
    m_spatialModeEnabled = m_motionMode == MotionMode::Full && m_themeMode != ThemeMode::HighContrast
        && settings.value(QString::fromLatin1(kSpatialModeEnabledKey), m_spatialModeEnabled).toBool();
}

} // namespace fluent::gallery
