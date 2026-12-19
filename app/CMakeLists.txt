if(EMSCRIPTEN)
    if(NOT FLUENT_QT_BUILD_WEBASSEMBLY_SUPPORT)
        message(FATAL_ERROR
            "Gallery logging requires FLUENT_QT_BUILD_WEBASSEMBLY_SUPPORT")
    endif()
    set(_fluent_qt_logging_source
        "${PROJECT_SOURCE_DIR}/platforms/webassembly/LogBackend.cpp")
else()
    set(_fluent_qt_logging_source
        "${PROJECT_SOURCE_DIR}/support/logging/Log.cpp")
endif()
add_library(FluentQtLoggingSupport STATIC
    "${_fluent_qt_logging_source}"
    "${PROJECT_SOURCE_DIR}/support/logging/DiagnosticSink.cpp"
    "${PROJECT_SOURCE_DIR}/support/logging/Log.h")
set_target_properties(FluentQtLoggingSupport PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
    AUTOGEN_BUILD_DIR "${PROJECT_BINARY_DIR}/FluentQtLoggingSupport_autogen")
fluent_qt_configure_cpp_target(FluentQtLoggingSupport)
target_include_directories(FluentQtLoggingSupport
    PUBLIC "${PROJECT_SOURCE_DIR}")
target_link_libraries(FluentQtLoggingSupport
    PUBLIC Qt${QT_VERSION_MAJOR}::Core)
if(NOT EMSCRIPTEN)
    target_link_libraries(FluentQtLoggingSupport PRIVATE spdlog::spdlog)
endif()
fluent_qt_enable_sanitizers(FluentQtLoggingSupport)

if(NOT FLUENT_QT_BUILD_GALLERY)
    return()
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/GalleryMetadata.cmake")

file(GLOB_RECURSE FLUENT_QT_GALLERY_CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/model/*.h
    ${CMAKE_CURRENT_SOURCE_DIR}/model/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/view/*.h
    ${CMAKE_CURRENT_SOURCE_DIR}/view/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/viewmodel/*.h
    ${CMAKE_CURRENT_SOURCE_DIR}/viewmodel/*.cpp
)
if(TARGET FluentQtSpatial)
    list(FILTER FLUENT_QT_GALLERY_CORE_SOURCES EXCLUDE REGEX "/GallerySpatialFallback\\.cpp$")
else()
    list(FILTER FLUENT_QT_GALLERY_CORE_SOURCES EXCLUDE REGEX "/(SpatialSamples|GallerySpatialController)\\.cpp$")
endif()
list(APPEND FLUENT_QT_GALLERY_CORE_SOURCES
    "${PROJECT_SOURCE_DIR}/support/clipboard/ClipboardSupport.cpp")
if(NOT TARGET FluentQtChartTools)
    list(FILTER FLUENT_QT_GALLERY_CORE_SOURCES EXCLUDE REGEX "/ChartToolsSamples\\.cpp$")
endif()
if(NOT TARGET FluentQtQmlBridge)
    list(FILTER FLUENT_QT_GALLERY_CORE_SOURCES EXCLUDE REGEX "/QmlBridgeSamples\\.cpp$")
endif()
# Qt enumerates QRC files during configuration (including the Qt 5 test target).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(_playground_generator "${PROJECT_SOURCE_DIR}/tools/site/generate_playgrounds.py")
set(_playground_dir "${CMAKE_CURRENT_BINARY_DIR}/playground-resources")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_playground_generator}" "${CMAKE_CURRENT_SOURCE_DIR}/assets/playgrounds/components.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/playgrounds/button.json")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${_playground_generator}" --resource-dir "${_playground_dir}"
    RESULT_VARIABLE _playground_result)
if(NOT _playground_result EQUAL 0)
    message(FATAL_ERROR "Could not generate Gallery playground resources")
endif()
set(FLUENT_QT_GALLERY_RESOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/gallery_resources.qrc
    "${_playground_dir}/playground_resources.qrc"
)
if(TARGET FluentQtQmlBridge)
    list(APPEND FLUENT_QT_GALLERY_RESOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/qml_bridge_samples.qrc")
endif()
set(FLUENT_QT_GALLERY_WEB_RESOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/gallery_web_resources.qrc
)
if(EMSCRIPTEN)
    # Emscripten 3.1.70 miscompiles Pivot's temporary QString loop with
    # -O3 and plugin exception handling. Keep the workaround on this source;
    # the shared plugin lifecycle and the remaining Gallery retain their flags.
    set_source_files_properties(
        "${CMAKE_CURRENT_SOURCE_DIR}/view/widgets/samples/NavigationSamples.cpp"
        PROPERTIES COMPILE_OPTIONS "-fno-unroll-loops")
    list(APPEND FLUENT_QT_GALLERY_RESOURCES
        ${FLUENT_QT_GALLERY_WEB_RESOURCES})
    list(FILTER FLUENT_QT_GALLERY_CORE_SOURCES EXCLUDE REGEX
        "/Gallery(ApplicationController|SingleInstance|WindowPlacement)\\.(cpp|h)$")
    list(FILTER FLUENT_QT_GALLERY_CORE_SOURCES EXCLUDE REGEX
        "/GalleryCloseBehaviorPrompt\\.(cpp|h)$")
    list(FILTER FLUENT_QT_GALLERY_CORE_SOURCES EXCLUDE REGEX
        "/view/preview/.*\\.(cpp|h)$")
endif()
set(_fluent_qt_gallery_grouped_sources
    ${FLUENT_QT_GALLERY_CORE_SOURCES}
    ${FLUENT_QT_GALLERY_RESOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/GalleryPlatform.h"
)
list(FILTER _fluent_qt_gallery_grouped_sources INCLUDE REGEX "^${CMAKE_CURRENT_SOURCE_DIR}/")
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${_fluent_qt_gallery_grouped_sources})

set(FLUENT_QT_GALLERY_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR} PARENT_SCOPE)

set(FLUENT_QT_GALLERY_RESOURCES ${FLUENT_QT_GALLERY_RESOURCES} PARENT_SCOPE)
set(FLUENT_QT_GALLERY_WEB_RESOURCES ${FLUENT_QT_GALLERY_WEB_RESOURCES} PARENT_SCOPE)

find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Network Svg)

# Keep static-library consumers before their dependencies so older CMake
# versions do not append duplicate archives to satisfy link ordering.
set(_fluent_qt_gallery_link_libraries "")
if(TARGET FluentQtSpatial)
    list(APPEND _fluent_qt_gallery_link_libraries
        FluentQtSpatialRenderer FluentQt::Spatial)
endif()
if(TARGET FluentQtChartTools)
    list(APPEND _fluent_qt_gallery_link_libraries FluentQt::ChartTools)
endif()
if(TARGET FluentQtParticles)
    list(APPEND _fluent_qt_gallery_link_libraries FluentQt::Particles)
endif()
if(TARGET FluentQtQmlBridge)
    list(APPEND _fluent_qt_gallery_link_libraries FluentQt::QmlBridge)
endif()
if(TARGET FluentQtSpatial OR TARGET FluentQtQmlBridge OR TARGET FluentQtChartTools)
    list(APPEND _fluent_qt_gallery_link_libraries FluentQt::Plugins)
endif()
list(APPEND _fluent_qt_gallery_link_libraries
    FluentQt::FluentQt
    FluentQtLoggingSupport
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Svg)

# The application and Gallery test executables share the same model/view code.
# Keep it in one internal object target so a cold full build compiles those sources
# once; platform adapters and qrc files stay on their final executable targets.
add_library(FluentQtGalleryCore OBJECT
    ${FLUENT_QT_GALLERY_CORE_SOURCES}
)
fluent_qt_configure_cpp_target(FluentQtGalleryCore)
fluent_qt_enable_sanitizers(FluentQtGalleryCore)
target_include_directories(FluentQtGalleryCore
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(FluentQtGalleryCore
    PRIVATE ${_fluent_qt_gallery_link_libraries})
if(TARGET FluentQtSpatial AND QT_VERSION_MAJOR EQUAL 6)
    target_link_libraries(FluentQtGalleryCore PRIVATE Qt6::OpenGLWidgets)
endif()
# Consumers already link these runtime dependencies. The object target needs
# their compile usage requirements only; suppress link-only propagation so
# Apple ld does not receive duplicate FluentQt/logging archives.
set_property(TARGET FluentQtGalleryCore PROPERTY INTERFACE_LINK_LIBRARIES "")

if(COMMAND qt_add_executable)
    qt_add_executable(${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
        main.cpp
        ${FLUENT_QT_GALLERY_RESOURCES}
    )
else()
    add_executable(${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
        main.cpp
        ${FLUENT_QT_GALLERY_RESOURCES}
    )
endif()
fluent_qt_configure_cpp_target(${FLUENT_QT_GALLERY_EXECUTABLE_NAME})
fluent_qt_enable_sanitizers(${FLUENT_QT_GALLERY_EXECUTABLE_NAME})
target_sources(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/GalleryPlatform.h")
target_link_libraries(${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
    PRIVATE FluentQtGalleryCore ${_fluent_qt_gallery_link_libraries})
if(TARGET FluentQtQmlBridge)
    if(EMSCRIPTEN AND COMMAND qt_import_qml_plugins)
        set_property(TARGET ${FLUENT_QT_GALLERY_EXECUTABLE_NAME} APPEND PROPERTY
            QT_QML_IMPORT_SCANNER_EXTRA_ROOT_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/view/widgets/samples/qmlbridge")
        qt_import_qml_plugins(${FLUENT_QT_GALLERY_EXECUTABLE_NAME})
    endif()
endif()
if(EMSCRIPTEN)
    include("${CMAKE_CURRENT_SOURCE_DIR}/platform/wasm/FluentQtGalleryWebAssembly.cmake")
    fluent_qt_configure_gallery_webassembly(
        ${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
        "${CMAKE_CURRENT_SOURCE_DIR}")
else()
    target_sources(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/desktop/GalleryApplication.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/desktop/GalleryPlatform.cpp")
    fluent_qt_add_interface_zoom_support(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} REQUIRED)
endif()
target_include_directories(${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} PRIVATE
    FLUENT_QT_GALLERY_VERSION="${PROJECT_VERSION}"
    FLUENT_QT_GALLERY_APP_ID="${FLUENT_QT_GALLERY_APP_ID}"
    FLUENT_QT_GALLERY_DISPLAY_NAME="${FLUENT_QT_GALLERY_DISPLAY_NAME}"
    FLUENT_QT_GALLERY_ORGANIZATION_NAME="${FLUENT_QT_GALLERY_ORGANIZATION_NAME}"
)

# Windows: embed the native icon and version metadata. Non-Debug builds use the
# GUI subsystem; Debug retains a console for interactive diagnostics.
if(WIN32)
    target_link_libraries(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} PRIVATE user32)
    set_target_properties(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} PROPERTIES
        WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
    )

    set(FLUENT_QT_GALLERY_ICO
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/${FLUENT_QT_GALLERY_ICON_BASENAME}.ico")
    file(TO_CMAKE_PATH "${FLUENT_QT_GALLERY_ICO}" FLUENT_QT_GALLERY_ICO)
    set(FLUENT_QT_GALLERY_RC "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/windows/app.rc.in"
        "${FLUENT_QT_GALLERY_RC}"
        @ONLY)
    set_source_files_properties("${FLUENT_QT_GALLERY_RC}" PROPERTIES
        OBJECT_DEPENDS "${FLUENT_QT_GALLERY_ICO}")
    target_sources(${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
        PRIVATE "${FLUENT_QT_GALLERY_RC}")
endif()

# macOS: build a native application bundle using the same canonical identity.
if(APPLE)
    set(FLUENT_QT_GALLERY_ICNS
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/${FLUENT_QT_GALLERY_ICON_BASENAME}.icns")
    target_sources(${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
        PRIVATE "${FLUENT_QT_GALLERY_ICNS}")
    set_source_files_properties("${FLUENT_QT_GALLERY_ICNS}" PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources")
    set_target_properties(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME "${FLUENT_QT_GALLERY_DISPLAY_NAME}"
        MACOSX_BUNDLE_BUNDLE_NAME "${FLUENT_QT_GALLERY_DISPLAY_NAME}"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${FLUENT_QT_GALLERY_APP_ID}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "${FLUENT_QT_GALLERY_ICON_BASENAME}"
        MACOSX_BUNDLE_INFO_PLIST
            "${CMAKE_CURRENT_SOURCE_DIR}/platform/macos/Info.plist.in"
        INSTALL_RPATH "@executable_path/../Frameworks"
    )
endif()

if(NOT EMSCRIPTEN)
    include(GNUInstallDirs)
    install(TARGETS ${FLUENT_QT_GALLERY_EXECUTABLE_NAME}
        COMPONENT GalleryRuntime
        BUNDLE DESTINATION "."
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

# Linux: generate and install the freedesktop launcher from the shared identity.
if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
    set(FLUENT_QT_GALLERY_DESKTOP_FILE
        "${CMAKE_CURRENT_BINARY_DIR}/${FLUENT_QT_GALLERY_APP_ID}.desktop")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/linux/app.desktop.in"
        "${FLUENT_QT_GALLERY_DESKTOP_FILE}"
        @ONLY)
    install(FILES "${FLUENT_QT_GALLERY_DESKTOP_FILE}"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications"
        COMPONENT GalleryRuntime)
    set(_gallery_ico "${CMAKE_CURRENT_SOURCE_DIR}/assets/${FLUENT_QT_GALLERY_ICON_BASENAME}.ico")
    set(_icon_extractor "${PROJECT_SOURCE_DIR}/tools/site/gallery_icon.py")
    foreach(size IN ITEMS 48 256)
        set(png "${CMAKE_CURRENT_BINARY_DIR}/app-icon-${size}.png")
        add_custom_command(OUTPUT "${png}"
            COMMAND "${Python3_EXECUTABLE}" "${_icon_extractor}" "${_gallery_ico}" ${size} "${png}"
            DEPENDS "${_gallery_ico}" "${_icon_extractor}"
            VERBATIM)
        target_sources(${FLUENT_QT_GALLERY_EXECUTABLE_NAME} PRIVATE "${png}")
        install(FILES "${png}"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps"
            RENAME "${FLUENT_QT_GALLERY_APP_ID}.png"
            COMPONENT GalleryRuntime)
    endforeach()
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/assets/app-icon.png"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/1024x1024/apps"
        RENAME "${FLUENT_QT_GALLERY_APP_ID}.png"
        COMPONENT GalleryRuntime)
endif()

# windeployqt installs Qt itself, but the default shared vcpkg triplet also
# needs the linked spdlog/fmt DLLs beside the executable.
if(WIN32)
    set(_fluent_qt_runtime_dlls "")
    foreach(_fluent_qt_dep spdlog::spdlog fmt::fmt)
        if(TARGET ${_fluent_qt_dep})
            get_target_property(_fluent_qt_dep_type ${_fluent_qt_dep} TYPE)
            if(_fluent_qt_dep_type STREQUAL "SHARED_LIBRARY")
                list(APPEND _fluent_qt_runtime_dlls "$<TARGET_FILE:${_fluent_qt_dep}>")
            endif()
        endif()
    endforeach()
    if(_fluent_qt_runtime_dlls)
        install(FILES ${_fluent_qt_runtime_dlls}
            DESTINATION "${CMAKE_INSTALL_BINDIR}"
            COMPONENT GalleryRuntime)
    endif()
endif()
