function(fluent_qt_add_plugins_library)
    fluent_qt_add_sdk_library(FluentQtPlugins Plugins ${FLUENT_QT_PLUGINS_SOURCES})
    target_link_libraries(FluentQtPlugins PUBLIC FluentQt::FluentQt)
    target_compile_definitions(FluentQtPlugins PUBLIC FLUENT_QT_HAS_PLUGINS=1)
    if(EMSCRIPTEN)
        # Activation rollback catches plugin exceptions, including consumer hooks.
        # Keep JavaScript exception handling scoped to this optional module.
        target_compile_options(FluentQtPlugins PUBLIC -fexceptions)
        target_link_options(FluentQtPlugins INTERFACE -fexceptions)
    endif()
endfunction()
