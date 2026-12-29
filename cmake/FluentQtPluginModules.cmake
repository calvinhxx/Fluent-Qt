# Dependency order also determines static archive link order (in reverse).
# Keep this file usable in script mode so the source ZIP uses the same inventory.
set(FLUENT_QT_PLUGIN_MODULES "")
macro(_fluent_qt_register_module name key directory)
    list(APPEND FLUENT_QT_PLUGIN_MODULES "${name}")
    set(FLUENT_QT_${name}_KEY "${key}")
    set(FLUENT_QT_${name}_DIRECTORY "${directory}")
    set(FLUENT_QT_${name}_SOURCE_PATTERN "/components/${directory}/")
endmacro()

_fluent_qt_register_module(Plugins PLUGINS foundation/plugins)
_fluent_qt_register_module(Particles PARTICLES particles)
_fluent_qt_register_module(ChartTools CHART_TOOLS charttools)
_fluent_qt_register_module(Spatial SPATIAL spatial)
_fluent_qt_register_module(QmlBridge QML_BRIDGE qmlbridge)
_fluent_qt_register_module(WebBridge WEB_BRIDGE webbridge)

# These modules also own private platform adapters.
set(FLUENT_QT_Spatial_SOURCE_PATTERN "/(components/spatial|compatibility/private/spatial)/")
set(FLUENT_QT_QmlBridge_SOURCE_PATTERN "/(components/qmlbridge|compatibility/private/quick)/")
set(FLUENT_QT_WebBridge_SOURCE_PATTERN "/(components/webbridge|compatibility/private/web)/")
