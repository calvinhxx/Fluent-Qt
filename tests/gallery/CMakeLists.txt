if(NOT DEFINED FLUENT_QT_GALLERY_SOURCE_DIR)
    set(FLUENT_QT_GALLERY_SOURCE_DIR ${CMAKE_SOURCE_DIR}/app)
endif()
if(NOT TARGET FluentQtGalleryCore)
    message(FATAL_ERROR
        "Gallery tests require the shared FluentQtGalleryCore target")
endif()
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Svg)
if(NOT DEFINED FLUENT_QT_GALLERY_RESOURCES)
    set(FLUENT_QT_GALLERY_RESOURCES
        ${FLUENT_QT_GALLERY_SOURCE_DIR}/gallery_resources.qrc
    )
endif()
if(NOT DEFINED FLUENT_QT_GALLERY_WEB_RESOURCES)
    set(FLUENT_QT_GALLERY_WEB_RESOURCES
        ${FLUENT_QT_GALLERY_SOURCE_DIR}/gallery_web_resources.qrc
    )
endif()

# Link the resource objects into every test executable so static-resource
# initialization is retained, while compiling the large QRC only once.
# Generate explicit sources: Visual Studio can otherwise use different object
# paths for an OBJECT library's AUTORCC output and its consuming executables.
if(QT_VERSION_MAJOR EQUAL 6)
    qt6_add_resources(_gallery_test_resource_sources ${FLUENT_QT_GALLERY_RESOURCES})
else()
    qt5_add_resources(_gallery_test_resource_sources ${FLUENT_QT_GALLERY_RESOURCES})
endif()
add_library(FluentQtGalleryTestResources OBJECT ${_gallery_test_resource_sources})
fluent_qt_configure_cpp_target(FluentQtGalleryTestResources)
fluent_qt_enable_sanitizers(FluentQtGalleryTestResources)
target_link_libraries(FluentQtGalleryTestResources PRIVATE Qt${QT_VERSION_MAJOR}::Core)

add_library(FluentQtGalleryTestPlatform OBJECT
    ${FLUENT_QT_GALLERY_SOURCE_DIR}/platform/desktop/GalleryPlatform.cpp)
fluent_qt_configure_cpp_target(FluentQtGalleryTestPlatform)
fluent_qt_enable_sanitizers(FluentQtGalleryTestPlatform)
target_include_directories(FluentQtGalleryTestPlatform
    PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(FluentQtGalleryTestPlatform
    PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
fluent_qt_add_interface_zoom_support(FluentQtGalleryTestPlatform)

if(Python3_Interpreter_FOUND)
    add_test(NAME InterfaceZoomConfiguration.Contract
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/TestInterfaceZoomConfiguration.py")
    set_tests_properties(InterfaceZoomConfiguration.Contract PROPERTIES
        ENVIRONMENT "CMAKE_COMMAND=${CMAKE_COMMAND}"
        LABELS "gallery;test_interface_zoom;cmake;local_full;ci_full"
        TIMEOUT 90)
endif()

add_executable(test_interface_zoom_startup_probe InterfaceZoomStartupProbe.cpp)
fluent_qt_configure_cpp_target(test_interface_zoom_startup_probe)
target_include_directories(test_interface_zoom_startup_probe PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(test_interface_zoom_startup_probe PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
fluent_qt_add_interface_zoom_support(test_interface_zoom_startup_probe RESTART_ONLY)

set(_interface_zoom_test_sources TestInterfaceZoom.cpp)
if(APPLE)
    list(APPEND _interface_zoom_test_sources TestInterfaceZoomBackdropMac.cpp)
endif()
add_qt_test_module(test_interface_zoom ${_interface_zoom_test_sources})
fluent_qt_add_interface_zoom_support(test_interface_zoom_objects)
if(APPLE)
    set_tests_properties(InterfaceZoomBackdropTest.NativeHalfDprCommitsOpaqueMaterialRemoval PROPERTIES
        ENVIRONMENT "SKIP_VISUAL_TEST=1;QT_QPA_PLATFORM=cocoa"
        LABELS "qt;unit;gallery;test_interface_zoom;platform_macos;local_desktop;native_window"
        RUN_SERIAL TRUE TIMEOUT 30)
endif()
set_tests_properties(InterfaceZoomRepaintTest.NativePartialRepaintsMatchACompleteFrame
    InterfaceZoomRepaintTest.NativeHalfDprSparsePatchesMatchACompleteFrame
    InterfaceZoomRepaintTest.HalfDprWaitsForTheNativeBackingStore
    InterfaceZoomRepaintTest.HalfDprTranslucentWindowNeverFlushesAClearedFrame
    InterfaceZoomRepaintTest.HalfDprKeepsDamageRaisedDuringEffectPainting
    InterfaceZoomRepaintTest.HalfDprGpuFramesAvoidReadbackAndRecoverAfterCompositorUnlock
    InterfaceZoomRepaintTest.HalfDprPreservesNativeEffectsAndOverlaySnapshots
    PROPERTIES RUN_SERIAL TRUE)
if(TARGET FluentQtSpatial)
    # Exercise the GPU-backed QWidget window used by the real Gallery shell.
    target_compile_definitions(test_interface_zoom_objects PRIVATE FLUENT_QT_ZOOM_TEST_HAS_OPENGL_WIDGET=1)
    if(QT_VERSION_MAJOR EQUAL 6)
        target_link_libraries(test_interface_zoom_objects PRIVATE Qt6::OpenGLWidgets)
    endif()
endif()
target_compile_definitions(test_interface_zoom_objects PRIVATE
    FLUENT_QT_ZOOM_STARTUP_PROBE="$<TARGET_FILE:test_interface_zoom_startup_probe>")
add_dependencies(test_interface_zoom test_interface_zoom_startup_probe)

# Deliberately compile the restart-only backend independently of the live lane.
add_library(FluentQtGalleryRestartTestPlatform OBJECT
    ${FLUENT_QT_GALLERY_SOURCE_DIR}/platform/desktop/GalleryPlatform.cpp)
fluent_qt_configure_cpp_target(FluentQtGalleryRestartTestPlatform)
fluent_qt_enable_sanitizers(FluentQtGalleryRestartTestPlatform)
target_include_directories(FluentQtGalleryRestartTestPlatform
    PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(FluentQtGalleryRestartTestPlatform PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
fluent_qt_add_interface_zoom_support(FluentQtGalleryRestartTestPlatform RESTART_ONLY)
# STANDALONE: the restart-only platform objects conflict with the live-zoom
# FluentQtGalleryTestPlatform linked by the other Gallery modules.
add_qt_test_module(test_gallery_zoom_restart TestGalleryZoomRestart.cpp STANDALONE)
target_include_directories(test_gallery_zoom_restart_objects PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})
target_link_libraries(test_gallery_zoom_restart_objects PRIVATE FluentQtGalleryCore
    Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Svg)
fluent_qt_link_test_objects(test_gallery_zoom_restart
    FluentQtGalleryCore FluentQtGalleryRestartTestPlatform FluentQtGalleryTestResources)

add_executable(test_gallery_single_instance_probe
    GallerySingleInstanceProbe.cpp
    ${FLUENT_QT_GALLERY_SOURCE_DIR}/view/shell/GallerySingleInstance.cpp
    ${FLUENT_QT_GALLERY_SOURCE_DIR}/view/shell/GallerySingleInstance.h
)
fluent_qt_configure_cpp_target(test_gallery_single_instance_probe)
target_link_libraries(test_gallery_single_instance_probe
    PRIVATE Qt${QT_VERSION_MAJOR}::Network)
target_include_directories(test_gallery_single_instance_probe
    PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})

add_qt_test_module(test_gallery_single_instance
    TestGallerySingleInstance.cpp
    ${FLUENT_QT_GALLERY_SOURCE_DIR}/view/shell/GallerySingleInstance.cpp
    ${FLUENT_QT_GALLERY_SOURCE_DIR}/view/shell/GallerySingleInstance.h
)
target_include_directories(test_gallery_single_instance_objects PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})
target_link_libraries(test_gallery_single_instance_objects PRIVATE Qt${QT_VERSION_MAJOR}::Network)
target_compile_definitions(test_gallery_single_instance_objects PRIVATE
    FLUENT_QT_GALLERY_SINGLE_INSTANCE_PROBE_PATH="$<TARGET_FILE:test_gallery_single_instance_probe>")
add_dependencies(test_gallery_single_instance test_gallery_single_instance_probe)

add_qt_test_module(test_gallery_shell_framework
    TestGalleryShellFramework.cpp
    TestGallerySpatialFallback.cpp
    TestUpdateChecker.cpp
)
target_include_directories(test_gallery_shell_framework_objects PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})
target_link_libraries(test_gallery_shell_framework_objects
    PRIVATE FluentQtGalleryCore Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Svg)
target_compile_definitions(test_gallery_shell_framework_objects PRIVATE
    FLUENT_QT_GALLERY_SINGLE_INSTANCE_PROBE_PATH="$<TARGET_FILE:test_gallery_single_instance_probe>")
add_dependencies(test_gallery_shell_framework test_gallery_single_instance_probe)

add_qt_test_module(test_gallery_shell_motion_policy
    TestGalleryShellMotionPolicy.cpp
)
target_include_directories(test_gallery_shell_motion_policy_objects
    PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})
target_link_libraries(test_gallery_shell_motion_policy_objects
    PRIVATE FluentQtGalleryCore Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Svg)

if(TARGET FluentQtSpatial)
add_qt_test_module(test_gallery_spatial
    TestGallerySpatial.cpp
    TestGalleryGlyphCache.cpp
    TestGalleryThemeAndCode.cpp
    TestGallerySpatialBackdrop.cpp
    TestGalleryParticleCompositor.cpp
)
target_include_directories(test_gallery_spatial_objects PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})
target_link_libraries(test_gallery_spatial_objects
    PRIVATE FluentQtGalleryCore Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Svg)
if(QT_VERSION_MAJOR EQUAL 6)
    target_link_libraries(test_gallery_spatial_objects PRIVATE Qt6::OpenGLWidgets)
endif()

if(WIN32)
    # Keep the affected zoom ranges in the desktop test inventory, rather than
    # relying on the normal offscreen run or the desktop's default scale.
    foreach(_typography_scale IN ITEMS 0.5 0.75 1 1.25 1.5 2)
        set(_typography_test "GallerySpatialTest.NativeWindowsScaledTypography_${_typography_scale}")
        add_test(NAME "${_typography_test}"
            COMMAND $<TARGET_FILE:${test_gallery_spatial_EXECUTABLE}>
                --gtest_filter=GallerySpatialTest.Contract_WindowsScaledTypographyLimitsInkWithoutLosingContrast)
        set_tests_properties("${_typography_test}" PROPERTIES
            ENVIRONMENT "SKIP_VISUAL_TEST=1;QT_QPA_PLATFORM=windows;QT_SCALE_FACTOR=${_typography_scale}"
            LABELS "qt;unit;gallery;gallery_spatial;test_gallery_spatial;platform_windows;local_desktop;native_window"
            SKIP_REGULAR_EXPRESSION "\\[  SKIPPED \\]"
            RUN_SERIAL TRUE TIMEOUT 60)
    endforeach()
endif()

if(APPLE)
    add_test(NAME GallerySpatialTest.NativeGalleryAssemblyPreservesMaterial
        COMMAND $<TARGET_FILE:${test_gallery_spatial_EXECUTABLE}>
            --gtest_filter=GallerySpatialTest.GalleryAssemblyPreservesMaterialAndNativeSurface)
    set_tests_properties(
        GallerySpatialTest.NativeGalleryAssemblyPreservesMaterial
        GallerySpatialTest.NativeOpenGLPreviewsRevealWithoutHover
        GallerySpatialTest.NativeOpenGLPreviewsSurviveClippingAndExternalUpdates
        GallerySpatialTest.MacStartupPrewarmKeepsNativeWindowSurface
        GallerySpatialTest.MacTrafficLightsRemainCenteredAcrossSpatialNavigation
        GallerySpatialTest.Contract_LiveZoomFooterFocusUsesOnlyFluentChrome
        PROPERTIES
            ENVIRONMENT "SKIP_VISUAL_TEST=1;QT_QPA_PLATFORM=cocoa"
            LABELS "qt;unit;gallery;gallery_spatial;test_gallery_spatial;platform_macos;local_desktop;native_window"
            RUN_SERIAL TRUE
            TIMEOUT 30)
endif()
endif()

add_qt_test_module(test_gallery_content_pages
    TestGalleryComponentPlayground.cpp
    TestGalleryStudioCanvas.cpp
    TestGalleryDiagnostics.cpp
    TestFormSamples.cpp
    TestCommandPaletteSamples.cpp
    TestGalleryOverlaySamples.cpp
    TestCommandSubmenuSamples.cpp
    TestGalleryContentPages.cpp
    TestGalleryParticleBackdrop.cpp
    TestGallerySampleAccessibility.cpp
    TestGalleryPreview.cpp
    TestGalleryPreviewSession.cpp
    TestGalleryInspectorScenes.cpp
    ${FLUENT_QT_GALLERY_WEB_RESOURCES}
)
target_include_directories(test_gallery_content_pages_objects PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})
target_link_libraries(test_gallery_content_pages_objects
    PRIVATE FluentQtGalleryCore Qt${QT_VERSION_MAJOR}::Network Qt${QT_VERSION_MAJOR}::Svg)
target_compile_definitions(test_gallery_content_pages_objects PRIVATE
    FLUENT_QT_GALLERY_VERSION="${PROJECT_VERSION}"
    FLUENT_QT_APPLICATION_SCENES_PATH="${CMAKE_SOURCE_DIR}/docs/ai/evals/application-scenes.json")

add_qt_test_module(test_gallery_preview_cli
    TestGalleryPreviewCli.cpp
)
target_compile_definitions(test_gallery_preview_cli_objects PRIVATE
    FLUENT_QT_GALLERY_PREVIEW_PATH="$<TARGET_FILE:fluent_qt_gallery>")
add_dependencies(test_gallery_preview_cli fluent_qt_gallery)

# These parents launch fresh-process probes that temporarily rewrite the one
# Gallery-identity settings file in Qt's test-mode data directory, including
# the shared home/particlesEnabled key. All other tests use a per-process
# identity, so parallel CTest only has to serialize these three parents.
set_tests_properties(
    GalleryMotionPersistenceTest.LegacyDefaultAndPersistedModeLoadInFreshProcess
    GallerySpatialPreferenceTest.DefaultsAndSavedChoicesLoadInFreshProcesses
    GalleryParticleBackdropTest.HomeEffectDoesNotRepeatAcrossLaunches
    PROPERTIES RESOURCE_LOCK fluentqt_gallery_settings)

foreach(_gallery_acceptance_scale 1.25 2 3)
    string(REPLACE "." "" _gallery_acceptance_scale_id
        "${_gallery_acceptance_scale}")
    add_test(
        NAME "GalleryAcceptanceScaleTest.Scale${_gallery_acceptance_scale_id}"
        COMMAND $<TARGET_FILE:${test_gallery_content_pages_EXECUTABLE}>
            --gtest_filter=GalleryContentPagesTest.GalleryAcceptanceMatrixHonorsProcessScale)
    set_tests_properties(
        "GalleryAcceptanceScaleTest.Scale${_gallery_acceptance_scale_id}"
        PROPERTIES
            ENVIRONMENT
                "SKIP_VISUAL_TEST=1;QT_QPA_PLATFORM=offscreen;QT_FONT_DPI=96;QT_SCALE_FACTOR=${_gallery_acceptance_scale}"
            LABELS
                "qt;unit;test_gallery_content_pages;gallery;gallery_acceptance;high_dpi;ci_full;local_full"
            TIMEOUT 60)
endforeach()

# GalleryCore and the resource platform are OBJECT libraries: their object
# files must be linked by the executable itself, once per shared executable.
foreach(_gallery_platform_test
        test_gallery_shell_framework test_gallery_shell_motion_policy
        test_gallery_spatial test_gallery_content_pages)
    if(TARGET ${_gallery_platform_test}_objects)
        fluent_qt_link_test_objects(${_gallery_platform_test}
            FluentQtGalleryCore FluentQtGalleryTestPlatform FluentQtGalleryTestResources)
    endif()
endforeach()

if(WIN32)
    target_link_libraries(test_gallery_single_instance_probe PRIVATE user32)
    foreach(_gallery_test_target
            test_gallery_zoom_restart
            test_gallery_single_instance
            test_gallery_shell_framework
            test_gallery_shell_motion_policy
            test_gallery_spatial
            test_gallery_content_pages)
        if(TARGET ${_gallery_test_target}_objects)
            target_link_libraries(${_gallery_test_target}_objects PRIVATE user32)
        endif()
    endforeach()
endif()

if(TARGET FluentQtSpatial)
    foreach(_spatial_gallery_test test_gallery_zoom_restart test_gallery_shell_framework test_gallery_shell_motion_policy test_gallery_spatial test_gallery_content_pages)
        target_link_libraries(${_spatial_gallery_test}_objects PRIVATE FluentQtSpatialRenderer FluentQt::Spatial)
    endforeach()
endif()

if(TARGET FluentQtQmlBridge)
    add_qt_test_module(test_gallery_qml_bridge
        TestGalleryQmlBridge.cpp
        ${FLUENT_QT_GALLERY_WEB_RESOURCES}
    )
    target_include_directories(test_gallery_qml_bridge_objects PRIVATE ${FLUENT_QT_GALLERY_SOURCE_DIR})
    target_link_libraries(test_gallery_qml_bridge_objects PRIVATE FluentQtGalleryCore
        FluentQt::QmlBridge Qt${QT_VERSION_MAJOR}::Network
        Qt${QT_VERSION_MAJOR}::Svg Qt${QT_VERSION_MAJOR}::QuickWidgets)
    fluent_qt_link_test_objects(test_gallery_qml_bridge
        FluentQtGalleryCore FluentQtGalleryTestPlatform FluentQtGalleryTestResources)
    if(TARGET FluentQtSpatial)
        target_link_libraries(test_gallery_qml_bridge_objects PRIVATE FluentQtSpatialRenderer FluentQt::Spatial)
    endif()
    if(QT_VERSION_MAJOR EQUAL 6)
        target_link_libraries(test_gallery_qml_bridge_objects PRIVATE Qt6::OpenGLWidgets Qt6::OpenGL)
    endif()
    foreach(_qml_gallery_case IN LISTS test_gallery_qml_bridge_TESTS)
        if(_qml_gallery_case MATCHES "\\.Contract_Native(RequestedSpatialModeRoundtrip|CornersFollowPreviewTheme|SourceSwitchKeepsPaintGeometryConsistent|QmlFailureKeepsTheCompletedFrameUntilFallback)$")
            set_tests_properties(${_qml_gallery_case} PROPERTIES
                LABELS "qt;unit;gallery;test_gallery_qml_bridge;qml_bridge;local_desktop;native_window"
                ENVIRONMENT "SKIP_VISUAL_TEST=1;QT_QUICK_BACKEND="
                RUN_SERIAL TRUE TIMEOUT 90)
            if(APPLE)
                set_property(TEST ${_qml_gallery_case} APPEND PROPERTY ENVIRONMENT
                    "QT_QPA_PLATFORM=cocoa")
            elseif(WIN32)
                set_property(TEST ${_qml_gallery_case} APPEND PROPERTY ENVIRONMENT
                    "QT_QPA_PLATFORM=windows")
            endif()
        else()
            set_property(TEST ${_qml_gallery_case} APPEND PROPERTY ENVIRONMENT
                "QT_QUICK_BACKEND=software")
            if(QT_VERSION_MAJOR EQUAL 5 AND
                    _qml_gallery_case STREQUAL "GalleryQmlBridgeTest.Contract_AtomicSamplesKeepIndependentState")
                # Qt 5's software QWidget grab includes fractional offscreen-DPI
                # edge padding. Keep this CPU pixel fixture at the canonical DPI.
                set_property(TEST ${_qml_gallery_case} APPEND PROPERTY ENVIRONMENT
                    "QT_FONT_DPI=96")
            endif()
        endif()
    endforeach()
    foreach(_qml_gallery_test test_gallery_zoom_restart test_gallery_shell_framework test_gallery_shell_motion_policy test_gallery_spatial test_gallery_content_pages)
        if(TARGET ${_qml_gallery_test}_objects)
            target_link_libraries(${_qml_gallery_test}_objects PRIVATE FluentQt::QmlBridge)
        endif()
    endforeach()
endif()

# GalleryCore keeps runtime dependencies private, so these tests link the
# particle module and its feature definition directly.
if(TARGET FluentQtParticles)
    foreach(_particles_gallery_test
            test_gallery_zoom_restart test_gallery_shell_framework test_gallery_shell_motion_policy
            test_gallery_spatial test_gallery_content_pages test_gallery_qml_bridge)
        if(TARGET ${_particles_gallery_test}_objects)
            target_link_libraries(${_particles_gallery_test}_objects PRIVATE FluentQt::Particles)
        endif()
    endforeach()
endif()

if(TARGET FluentQtChartTools)
    foreach(_chart_tools_gallery_test
            test_gallery_zoom_restart test_gallery_shell_framework test_gallery_shell_motion_policy
            test_gallery_spatial test_gallery_content_pages test_gallery_qml_bridge)
        if(TARGET ${_chart_tools_gallery_test}_objects)
            target_link_libraries(${_chart_tools_gallery_test}_objects PRIVATE FluentQt::ChartTools)
        endif()
    endforeach()
endif()
