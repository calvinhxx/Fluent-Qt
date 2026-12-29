# components 根目录下的测试
add_qt_test_module(test_anchor_layout TestAnchorLayout.cpp)
add_qt_test_module(test_foundation_contracts TestFoundationContracts.cpp TestInputFrames.cpp)
add_qt_test_module(test_form_controller TestFormController.cpp)
add_qt_test_module(test_motion_policy TestMotionPolicy.cpp)
add_qt_test_module(test_fluent_element TestFluentElement.cpp TestHighContrastTheme.cpp TestThemeOverrides.cpp)
add_qt_test_module(test_oklch_color TestOklchColor.cpp)
add_qt_test_module(test_user_theme TestUserTheme.cpp)
add_qt_test_module(test_font_icon TestFontIcon.cpp)
add_qt_test_module(test_qml_plus TestQMLPlus.cpp)
add_qt_test_module(test_resource_initialization TestResourceInitialization.cpp)
if(TARGET FluentQtPlugins)
    add_qt_test_module(test_plugin_manager foundation/plugins/TestPluginManager.cpp)
    target_link_libraries(test_plugin_manager_objects PRIVATE FluentQt::Plugins)
endif()
add_qt_test_module(test_typography TestTypography.cpp TestControlTextAlignment.cpp TestInputTextInsets.cpp DesignTokenProbe.cpp)
add_qt_test_module(test_qt_compat TestQtCompat.cpp TestWindowBackdropCompatibility.cpp TestWidgetCursors.cpp)
# Compile each installed compatibility header without the umbrella or incidental includes.
foreach(_header IN LISTS FLUENT_QT_INSTALL_HEADERS)
    if(_header MATCHES "^src/compatibility/(.+)\\.h$")
        set(_probe "${CMAKE_CURRENT_BINARY_DIR}/compat-headers/${CMAKE_MATCH_1}.cpp")
        file(GENERATE OUTPUT "${_probe}" CONTENT "#include \"${_header}\"\n")
        target_sources(test_qt_compat_objects PRIVATE "${_probe}")
    endif()
endforeach()
target_include_directories(test_qt_compat_objects PRIVATE "${PROJECT_SOURCE_DIR}")
add_qt_test_module(test_inspector TestInspector.cpp TestDiagnosticSession.cpp)
add_qt_test_module(test_value_accessibility TestValueAccessibility.cpp)
add_qt_test_module(test_complex_input_accessibility TestComplexInputAccessibility.cpp)
add_qt_test_module(test_auxiliary_surface_accessibility TestAuxiliarySurfaceAccessibility.cpp)
add_qt_test_module(test_collection_surface_accessibility TestCollectionSurfaceAccessibility.cpp)
add_qt_test_module(test_semantic_presentation_accessibility TestSemanticPresentationAccessibility.cpp)
# The pixel-approval binary is a documented direct-run contract.
add_qt_test_module(test_visual_gate TestVisualGate.cpp STANDALONE)

# Opt-in representative Light/Dark/RTL pixel gate. Not in ci_fast/ci_full/local_full.
# Headless/offscreen skips inside the binary; Linux presets also exclude local_desktop.
add_test(NAME VisualGate.CompareBaselines
    COMMAND $<TARGET_FILE:test_visual_gate>
        --gtest_filter=VisualGateTest.*)
set_tests_properties(VisualGate.CompareBaselines PROPERTIES
    ENVIRONMENT "VISUAL_SNAPSHOT=1;VISUAL_COMPARE=1;QT_SCALE_FACTOR=1;QT_FONT_DPI=96"
    ENVIRONMENT_MODIFICATION "SKIP_VISUAL_TEST=unset:"
    LABELS "qt;unit;test_visual_gate;visual_gate;local_desktop"
    TIMEOUT 90)

add_custom_target(fluent_qt_visual_gate
    COMMAND ${CMAKE_COMMAND} -E env
        --unset=SKIP_VISUAL_TEST
        VISUAL_SNAPSHOT=1
        VISUAL_COMPARE=1
        QT_SCALE_FACTOR=1
        QT_FONT_DPI=96
        $<TARGET_FILE:test_visual_gate>
        --gtest_filter=VisualGateTest.*
    DEPENDS test_visual_gate
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Run the representative Light/Dark/RTL visual gate"
    VERBATIM)

add_subdirectory(basicinput)
if(TARGET FluentQtChartTools)
    add_subdirectory(charttools)
endif()
add_subdirectory(charts)
add_subdirectory(layout)
if(TARGET FluentQtParticles)
    add_subdirectory(particles)
endif()
add_subdirectory(menus_toolbars)
add_subdirectory(textfields)
add_subdirectory(dialogs_flyouts)
add_subdirectory(status_info)
add_subdirectory(scrolling)
if(TARGET FluentQtSpatial)
    add_subdirectory(spatial)
endif()
if(TARGET FluentQtQmlBridge)
    add_subdirectory(qmlbridge)
endif()
if(TARGET FluentQtWebBridge)
    add_subdirectory(webbridge)
endif()
add_subdirectory(collections)
add_subdirectory(navigation)
add_subdirectory(date_time)
add_subdirectory(windowing)
