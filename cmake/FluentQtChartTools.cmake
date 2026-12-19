function(fluent_qt_add_chart_tools_library)
    add_library(FluentQtChartTools STATIC ${FLUENT_QT_CHART_TOOLS_SOURCES})
    add_library(FluentQt::ChartTools ALIAS FluentQtChartTools)
    fluent_qt_configure_cpp_target(FluentQtChartTools)
    fluent_qt_enable_project_warnings(FluentQtChartTools)
    fluent_qt_enable_sanitizers(FluentQtChartTools)
    target_link_libraries(FluentQtChartTools PUBLIC FluentQt::Plugins)
    target_compile_definitions(FluentQtChartTools PUBLIC FLUENT_QT_HAS_CHART_TOOLS=1)
    set_target_properties(FluentQtChartTools PROPERTIES
        EXPORT_NAME ChartTools OUTPUT_NAME FluentQtChartTools
        ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
        AUTOGEN_BUILD_DIR "${PROJECT_BINARY_DIR}/FluentQtChartTools_autogen")
endfunction()
