#include <FluentQt/FluentQt.h>
#ifdef FLUENT_QT_INTEGRATION_ZOOM
#include <FluentQt/InterfaceZoom.h>
#endif
#include <components/foundation/overlay/OverlayPresentation.h>

#include <QApplication>
#include <QAction>
#include <QFile>
#include <QLocale>
#include <QMetaEnum>

bool verifyOverlayWindowHeaders(QWidget* child, QWidget* top);
#ifdef FLUENT_QT_HAS_CHART_TOOLS
bool verifyChartToolsModule();
#endif
#ifdef FLUENT_QT_HAS_PARTICLES
bool verifyParticlesModule();
#endif

// Compile/link fixture for external add_subdirectory consumers.
// CI builds this target but does not start its event loop.
int main(int argc, char* argv[])
{
    fluent::prepareHighDpiApplication();
#ifdef FLUENT_QT_INTEGRATION_ZOOM
    namespace zoom = fluent::interfacezoom;
    if (!zoom::isSupported() || !zoom::prepareStartup(1.0))
        return 20;
#endif
    QApplication app(argc, argv);
#ifdef FLUENT_QT_INTEGRATION_ZOOM
    if (!zoom::apply(1.25) || zoom::appliedZoom() != 1.25 || !zoom::apply(1.0))
        return 21;
#endif
    fluent::initializeResources();
    if (!QFile::exists(QStringLiteral(":/res/icons/FluentQtIcons.ttf")) || Typography::Icons::Home.isEmpty()
        || Typography::Icons::catalog().isEmpty() || Typography::Icons::catalog().front().glyph().isEmpty()
        || !ThemeColors::Light::Fill::AccentDefault.isValid()
        || !QMetaEnum::fromType<fluent::WidgetOwnership>().isValid())
        return 9;

    auto theme = fluent::ThemeRegistry::instance().snapshot();
    theme.fontScale = 1.0;
    fluent::ThemeRegistry::instance().applySnapshot(theme);

    fluent::collections::ListView list;
    list.setSelectionMode(fluent::collections::SelectionMode::Single);
    list.setFontRole(Typography::FontRole::Body);

    fluent::scrolling::ScrollView scrollView;
    scrollView.setContentWidget(new fluent::textfields::Label(QStringLiteral("External source consumer")),
        fluent::WidgetOwnership::Owned);

    fluent::date_time::CalendarView calendar;
    calendar.setLocale(QLocale::English);
    calendar.resetFirstDayOfWeek();

    fluent::basicinput::Button button(QStringLiteral("FluentQt external integration"));
    int changes = 0;
    QObject::connect(&button, &fluent::basicinput::Button::fluentStyleChanged, &button, [&changes] { ++changes; });
    button.setFluentStyle(fluent::basicinput::Button::Accent);
    if (changes != 1 || qobject_cast<fluent::basicinput::Button*>(static_cast<QObject*>(&button)) != &button)
        return 10;
    QWidget overlayAnchor(&button);
    if (!verifyOverlayWindowHeaders(&overlayAnchor, &button))
        return 6;
    const QPoint nativeAnchor = button.mapToGlobal(QPoint(3, 5));
    fluent::overlay::presentation::setTransform(&button, QTransform::fromTranslate(7, 11));
    if (!fluent::overlay::presentation::hasTransform(&button)
        || fluent::overlay::presentation::mapToGlobal(&button, QPoint(3, 5)) != nativeAnchor + QPoint(7, 11))
        return 1;
    fluent::overlay::presentation::clearTransform(&button);
    if (fluent::overlay::presentation::mapToGlobal(&button, QPoint(3, 5)) != nativeAnchor)
        return 2;
    fluent::menus_toolbars::CommandBar commandBar;
    QAction command(QStringLiteral("External command"));
    commandBar.addPrimaryAction(&command);
    fluent::menus_toolbars::CommandBarFlyout commandFlyout(&button);
    commandFlyout.addSecondaryAction(&command);
    fluent::basicinput::CompoundButton compoundButton(QStringLiteral("Install update"), &button);
    compoundButton.setSecondaryText(QStringLiteral("Downloads and restarts the application"));
    fluent::layout::Accordion accordion;
#ifdef FLUENT_QT_HAS_PARTICLES
    if (!verifyParticlesModule())
        return 7;
#endif
#ifdef FLUENT_QT_HAS_CHART_TOOLS
    if (!verifyChartToolsModule())
        return 8;
#endif
#ifdef FLUENT_QT_HAS_QML_BRIDGE
    fluent::qmlbridge::QmlSession::prepareApplication();
    fluent::qmlbridge::QmlSession session;
    if (!session.activate() || !session.isActive() || !session.deactivate())
        return 11;
#endif
#ifdef FLUENT_QT_INTEGRATION_WEB_BRIDGE
    fluent::webbridge::WebSession web;
    fluent::webbridge::WebView view;
    if (!web.activate() || !web.attachView(&view) || !view.isActive() || !web.deactivate() || view.isActive())
        return 12;
#endif
    fluent::status_info::Avatar avatar(QStringLiteral("Ada Lovelace"));
#ifdef FLUENT_QT_HAS_SPATIAL
    fluent::spatial::SpatialRuntime::prepareApplication();
    if (!fluent::spatial::SpatialRuntime::isHardwareRenderer(QStringLiteral("Test GPU"))
        || fluent::spatial::SpatialRuntime::isHardwareRenderer(QStringLiteral("llvmpipe")))
        return 5;
    fluent::spatial::SpatialView spatial;
    spatial.setRenderMode(fluent::spatial::SpatialView::RenderMode::Raster);
    auto* card = new fluent::layout::Card;
    spatial.addWidget(card, fluent::WidgetOwnership::Owned)->setRotation(QVector3D(0, 10, 0));
#endif
    return 0;
}
