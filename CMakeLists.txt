cmake_minimum_required(VERSION 3.16)

# Enable CMake's MSVC runtime abstraction before targets are created. The
# caller's toolchain, including a vcpkg triplet, remains responsible for
# selecting dynamic or static CRT linkage through CMAKE_MSVC_RUNTIME_LIBRARY.
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)

# vcpkg resolves features during project(). Keep the automatic choice local
# to this manifest so a parent project and subsequent OFF builds stay untouched.
option(FLUENT_QT_BUILD_WEB_BRIDGE "Build the optional native desktop WebBridge plugin" OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR AND FLUENT_QT_BUILD_WEB_BRIDGE
   AND NOT FLUENT_QT_WEBVIEW_INCLUDE_DIR
   AND (NOT VCPKG_MANIFEST_DIR OR VCPKG_MANIFEST_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
   AND NOT "web-bridge" IN_LIST VCPKG_MANIFEST_FEATURES)
    list(APPEND VCPKG_MANIFEST_FEATURES web-bridge)
endif()

project(FluentQt VERSION 1.14.4 LANGUAGES CXX C)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(cmake/FluentQtInstallHeaders.cmake)
include(cmake/FluentQtSanitizers.cmake)
include(cmake/FluentQtTargetOptions.cmake)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(FLUENT_QT_IS_TOP_LEVEL ON)
    set_property(GLOBAL PROPERTY USE_FOLDERS ON)
else()
    set(FLUENT_QT_IS_TOP_LEVEL OFF)
endif()

option(BUILD_TESTING "Enable testing and build tests" OFF)
option(FLUENT_QT_BUILD_SHARED "Build the desktop Widgets SDK and its enabled modules as shared libraries" OFF)
option(FLUENT_QT_BUILD_TESTS "Build Fluent-Qt test targets" OFF)
option(FLUENT_QT_BUILD_GALLERY "Build the Fluent-Qt Gallery application" OFF)
option(FLUENT_QT_BUILD_CHART_TOOLS "Build the optional ChartTools extension" OFF)
option(FLUENT_QT_BUILD_PARTICLES "Build the optional particle effects plugin" OFF)
option(FLUENT_QT_BUILD_SPATIAL "Build the optional Spatial module (requires Qt OpenGL support)" OFF)
option(FLUENT_QT_BUILD_PLUGINS "Build the optional plugin interfaces and lifecycle manager" OFF)
option(FLUENT_QT_BUILD_QML_BRIDGE "Build the optional QML host plugin (requires Qt QuickWidgets)" OFF)
option(FLUENT_QT_BUILD_EXAMPLES "Build Fluent-Qt executable examples" ${FLUENT_QT_IS_TOP_LEVEL})
option(FLUENT_QT_BUILD_PYSIDE6_BINDINGS "Build the optional PySide6 bindings" OFF)
option(FLUENT_QT_BUILD_WEBASSEMBLY_SUPPORT "Build the optional WebAssembly adapter targets" OFF)
option(FLUENT_QT_INSTALL "Install Fluent-Qt library targets, headers, and CMake package files" ${FLUENT_QT_IS_TOP_LEVEL})
option(FLUENT_QT_ENABLE_GALLERY_PACKAGING "Enable CPack packaging for the Gallery application" OFF)
option(FLUENT_QT_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer for FluentQt tests" OFF)
option(FLUENT_QT_ENABLE_WARNINGS "Enable strict compiler warnings for the FluentQt library" ${FLUENT_QT_IS_TOP_LEVEL})
option(FLUENT_QT_DEBUG_RELEASE_RUNTIME
    "Link Debug builds to release Qt and dependencies with a matching MSVC runtime"
    ${FLUENT_QT_IS_TOP_LEVEL})

if(FLUENT_QT_BUILD_SHARED)
    get_property(_fluent_qt_can_share GLOBAL PROPERTY TARGET_SUPPORTS_SHARED_LIBS)
    if(EMSCRIPTEN OR NOT _fluent_qt_can_share)
        message(FATAL_ERROR "This toolchain requires FLUENT_QT_BUILD_SHARED=OFF.")
    endif()
    # Published wheels and Gallery installers embed the SDK. Keep their
    # self-contained artifact contracts independent of a desktop SDK build.
    if(FLUENT_QT_BUILD_PYSIDE6_BINDINGS OR
       (FLUENT_QT_BUILD_GALLERY AND FLUENT_QT_ENABLE_GALLERY_PACKAGING))
        message(FATAL_ERROR
            "PySide6 bindings and Gallery installers require FLUENT_QT_BUILD_SHARED=OFF. "
            "Use a separate build directory for the shared C++ SDK.")
    endif()
endif()

fluent_qt_configure_debug_runtime()

if(BUILD_TESTING AND
   (FLUENT_QT_BUILD_TESTS OR FLUENT_QT_BUILD_PYSIDE6_BINDINGS))
    enable_testing()
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

# Enforce minimum supported Qt versions
if(QT_VERSION_MAJOR EQUAL 5 AND Qt5_VERSION VERSION_LESS 5.15)
    message(FATAL_ERROR "Qt 5.15 or newer is required (found ${Qt5_VERSION})")
endif()
if(QT_VERSION_MAJOR EQUAL 6 AND Qt6_VERSION VERSION_LESS 6.2)
    message(FATAL_ERROR "Qt 6.2 or newer is required (found ${Qt6_VERSION})")
endif()
message(STATUS "Building with Qt ${QT_VERSION_MAJOR} (${Qt${QT_VERSION_MAJOR}_VERSION})")

# Keep CONFIGURE_DEPENDS here: the source tree is the canonical implementation
# inventory, while cmake/FluentQtInstallHeaders.cmake remains the explicit public
# header allowlist. Sorting keeps IDE and generated build files deterministic.
file(GLOB_RECURSE SRC CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
list(SORT SRC)
# Keep the optional zoom backend separate from ordinary Widgets consumers.
# 将可选缩放后端与普通 Widgets 使用方分离。
list(FILTER SRC EXCLUDE REGEX "/compatibility/(InterfaceZoom|private/InterfaceZoomRepaintCompat)\\.cpp$")
list(FILTER SRC EXCLUDE REGEX "/components/windowing/InterfaceZoomTransition\\.cpp$")
include(cmake/FluentQtPluginModules.cmake)
foreach(_module IN LISTS FLUENT_QT_PLUGIN_MODULES)
    set(_sources FLUENT_QT_${FLUENT_QT_${_module}_KEY}_SOURCES)
    set(${_sources} ${SRC})
    list(FILTER ${_sources} INCLUDE REGEX "${FLUENT_QT_${_module}_SOURCE_PATTERN}")
    list(FILTER SRC EXCLUDE REGEX "${FLUENT_QT_${_module}_SOURCE_PATTERN}")
    include("cmake/FluentQt${_module}.cmake")
endforeach()
set(FLUENT_QT_SPATIAL_RENDERER_SOURCES ${FLUENT_QT_SPATIAL_SOURCES})
list(FILTER FLUENT_QT_SPATIAL_RENDERER_SOURCES INCLUDE REGEX "/compatibility/private/spatial/renderer/")
list(FILTER FLUENT_QT_SPATIAL_SOURCES EXCLUDE REGEX "/compatibility/private/spatial/renderer/")

if(FLUENT_QT_BUILD_GALLERY OR (FLUENT_QT_BUILD_PYSIDE6_BINDINGS AND FLUENT_QT_BUILD_PYSIDE6_GALLERY))
    set(FLUENT_QT_BUILD_CHART_TOOLS ON)
endif()
# Gallery and bindings expose particle controls; Spatial's GPU layer renders them.
if(FLUENT_QT_BUILD_GALLERY OR FLUENT_QT_BUILD_PYSIDE6_BINDINGS OR FLUENT_QT_BUILD_SPATIAL)
    set(FLUENT_QT_BUILD_PARTICLES ON)
endif()
set(FLUENT_QT_OPTIONAL_RESOURCE_ENTRIES "")
if(EMSCRIPTEN AND FLUENT_QT_BUILD_WEBASSEMBLY_SUPPORT)
    set(FLUENT_QT_OPTIONAL_RESOURCE_ENTRIES
        "        <file alias=\"res/fonts/FluentQtUISimplifiedChinese-Regular.otf\">${CMAKE_CURRENT_SOURCE_DIR}/res/fonts/FluentQtUISimplifiedChinese-Regular.otf</file>")
endif()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/resources.qrc"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/resources.qrc"
    @ONLY)
set(RESOURCES ${CMAKE_CURRENT_BINARY_DIR}/generated/resources.qrc)
if(APPLE)
    include(cmake/FluentQtApplePlatformDependencies.cmake)
endif()

set(FLUENT_QT_ENABLED_PLUGIN_MODULES "")
foreach(_module IN LISTS FLUENT_QT_PLUGIN_MODULES)
    if(NOT _module STREQUAL "Plugins" AND FLUENT_QT_BUILD_${FLUENT_QT_${_module}_KEY})
        list(APPEND FLUENT_QT_ENABLED_PLUGIN_MODULES ${_module})
        set(FLUENT_QT_BUILD_PLUGINS ON)
    endif()
endforeach()
if(FLUENT_QT_BUILD_PLUGINS)
    list(PREPEND FLUENT_QT_ENABLED_PLUGIN_MODULES Plugins)
endif()
include(cmake/FluentQtInterfaceZoom.cmake)
# Imported Qt targets must be visible to sibling app, bindings, and tests.
if(FLUENT_QT_BUILD_SPATIAL)
    fluent_qt_find_spatial_dependencies()
endif()
if(FLUENT_QT_BUILD_QML_BRIDGE)
    fluent_qt_find_qml_bridge_dependencies()
endif()
if(FLUENT_QT_BUILD_WEB_BRIDGE)
    fluent_qt_find_web_bridge_dependencies()
endif()

if(FLUENT_QT_BUILD_WEBASSEMBLY_SUPPORT)
    add_subdirectory(platforms/webassembly)
endif()

add_subdirectory(uilib)
if(FLUENT_QT_BUILD_PLUGINS)
    add_subdirectory(plugin)
endif()

# Link dependents first so older CMake versions need not append duplicate
# archives in static builds.
set(FLUENT_QT_PLUGIN_LIBRARIES "")
foreach(_module IN LISTS FLUENT_QT_ENABLED_PLUGIN_MODULES)
    list(PREPEND FLUENT_QT_PLUGIN_LIBRARIES FluentQt${_module})
endforeach()
if(TARGET FluentQtSpatialRenderer)
    list(PREPEND FLUENT_QT_PLUGIN_LIBRARIES FluentQtSpatialRenderer)
endif()

if(FLUENT_QT_BUILD_PYSIDE6_BINDINGS)
    if(NOT QT_VERSION_MAJOR EQUAL 6)
        message(FATAL_ERROR
            "FLUENT_QT_BUILD_PYSIDE6_BINDINGS requires Qt 6.2 or newer")
    endif()
    set_target_properties(FluentQt ${FLUENT_QT_PLUGIN_LIBRARIES}
        PROPERTIES POSITION_INDEPENDENT_CODE ON)
    add_subdirectory(bindings/pyside6)
endif()

add_custom_target(fluent_qt_source_package
    COMMAND ${CMAKE_COMMAND}
        -D "FLUENT_QT_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        -D "FLUENT_QT_SOURCE_PACKAGE_DIR=${CMAKE_CURRENT_BINARY_DIR}/packages"
        -D "FLUENT_QT_SOURCE_PACKAGE_VERSION=${PROJECT_VERSION}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CreateSourcePackage.cmake"
    COMMENT "Create the FluentQt library source package")

if(FLUENT_QT_INSTALL)
    set(_fluent_qt_install_targets FluentQt)
    if(TARGET FluentQtWasmRuntime)
        list(APPEND _fluent_qt_install_targets FluentQtWasmRuntime)
    endif()
    if(TARGET FluentQtWasmAsyncify)
        list(APPEND _fluent_qt_install_targets FluentQtWasmAsyncify)
    endif()
    install(TARGETS ${_fluent_qt_install_targets}
        EXPORT FluentQtTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Development
        INCLUDES DESTINATION
            "${CMAKE_INSTALL_INCLUDEDIR}"
            "${CMAKE_INSTALL_INCLUDEDIR}/FluentQt")
    fluent_qt_install_headers("${CMAKE_CURRENT_SOURCE_DIR}")

    set(FLUENT_QT_CMAKE_PACKAGE_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/FluentQt")
    set(_fluent_sdk_modules ${FLUENT_QT_ENABLED_PLUGIN_MODULES})
    if(TARGET FluentQt::InterfaceZoom)
        list(APPEND _fluent_sdk_modules InterfaceZoom)
        set(FLUENT_QT_ZOOM_QT_VERSION ${Qt${QT_VERSION_MAJOR}_VERSION})
    endif()
    _fluent_qt_msvc_runtime_for_target(FluentQt FLUENT_QT_SDK_MSVC_RUNTIME_LIBRARY)
    configure_package_config_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FluentQtConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/FluentQtConfig.cmake"
        INSTALL_DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}")
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/FluentQtConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion)
    install(EXPORT FluentQtTargets
        NAMESPACE FluentQt::
        DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}"
        COMPONENT Development)
    # Build exactly the libraries installed by the Development component.
    add_custom_target(fluent_qt_development)
    add_dependencies(fluent_qt_development ${_fluent_qt_install_targets})
    foreach(_module IN LISTS _fluent_sdk_modules)
        set(_target FluentQt${_module})
        add_dependencies(fluent_qt_development ${_target})
        install(TARGETS ${_target} EXPORT ${_target}Targets
            ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
            LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT Development
            RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT Development)
        install(EXPORT ${_target}Targets NAMESPACE FluentQt::
            DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}" COMPONENT Development)
    endforeach()
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/FluentQtConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/FluentQtConfigVersion.cmake"
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FluentQtRuntime.cmake"
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FluentQtApplePlatformDependencies.cmake"
        DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}"
        COMPONENT Development)
    install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
        "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        "${CMAKE_CURRENT_SOURCE_DIR}/TRADEMARKS.md"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/FluentQt"
        COMPONENT Development)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/inter/LICENSE.txt"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/FluentQt/third_party/inter"
        COMPONENT Development)
    if(TARGET FluentQtWebBridge)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview/LICENSE"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/FluentQt/third_party/webview"
            COMPONENT Development)
    endif()
    if(EMSCRIPTEN AND FLUENT_QT_BUILD_WEBASSEMBLY_SUPPORT)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FluentQtWasmAccessibility.cmake"
            DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}" COMPONENT Development)
        install(PROGRAMS "${CMAKE_CURRENT_SOURCE_DIR}/tools/wasm/qt_accessibility_overlay.py"
            DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}/wasm-accessibility" COMPONENT Development)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cmake/wasm-accessibility/CMakeLists.txt"
            DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}/wasm-accessibility/build-project" COMPONENT Development)
        install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src/compatibility/private/wasm/qt-6.9.3/"
            DESTINATION "${FLUENT_QT_CMAKE_PACKAGE_DIR}/wasm-accessibility/data" COMPONENT Development)
    endif()
    if(TARGET FluentQtWebBridge OR (EMSCRIPTEN AND FLUENT_QT_BUILD_WEBASSEMBLY_SUPPORT))
        install(FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/third_party/fonts/noto-sans-sc/LICENSE.txt"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/FluentQt/third_party/noto-sans-sc"
            COMPONENT Development)
    endif()
    install(FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/icons/fluentui-system-icons/LICENSE.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/icons/fluentui-system-icons/NOTICE.txt"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/FluentQt/third_party/fluentui-system-icons"
        COMPONENT Development)

    set(_fluent_qt_ai_doc_root "${CMAKE_INSTALL_DATADIR}/doc/FluentQt")
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/llms.txt"
        DESTINATION "${_fluent_qt_ai_doc_root}"
        COMPONENT Development)
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/docs/ai"
        DESTINATION "${_fluent_qt_ai_doc_root}/docs"
        COMPONENT Development)
    install(PROGRAMS
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/ai/query_ai_catalog.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/ai/evaluate_ai_catalog.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/ai/mcp_stdio.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/ai/fluentqt_catalog_mcp.py"
        DESTINATION "${_fluent_qt_ai_doc_root}/tools/ai"
        COMPONENT Development)
    install(PROGRAMS
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/onboarding/fluentqt"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/onboarding/fluentqt_blocks.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/onboarding/fluentqt_create.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/onboarding/fluentqt_doctor.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/tools/onboarding/fluentqt_trial.py"
        DESTINATION "${_fluent_qt_ai_doc_root}/tools/onboarding"
        COMPONENT Development)
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tools/onboarding/"
        DESTINATION "${_fluent_qt_ai_doc_root}/tools/onboarding"
        COMPONENT Development
        PATTERN "fluentqt" EXCLUDE
        PATTERN "fluentqt_blocks.py" EXCLUDE
        PATTERN "fluentqt_create.py" EXCLUDE
        PATTERN "fluentqt_doctor.py" EXCLUDE
        PATTERN "fluentqt_trial.py" EXCLUDE
        PATTERN "test_*.py" EXCLUDE
        PATTERN "__pycache__" EXCLUDE
        PATTERN "*.pyc" EXCLUDE
        PATTERN "*.pyo" EXCLUDE)
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/docs/ai/generated/fluentqt-ai-catalog.json"
        DESTINATION "${_fluent_qt_ai_doc_root}/.agents/skills/build-fluentqt-gui/assets"
        COMPONENT Development)
    install(DIRECTORY
        "${CMAKE_CURRENT_SOURCE_DIR}/.agents/skills/build-fluentqt-gui"
        DESTINATION "${_fluent_qt_ai_doc_root}/.agents/skills"
        COMPONENT Development
        PATTERN "fluentqt-ai-catalog.json" EXCLUDE
        PATTERN "__pycache__" EXCLUDE
        PATTERN "*.pyc" EXCLUDE
        PATTERN "*.pyo" EXCLUDE)
endif()

if(FLUENT_QT_BUILD_GALLERY OR (BUILD_TESTING AND FLUENT_QT_BUILD_TESTS))
    if(NOT EMSCRIPTEN)
        find_package(spdlog CONFIG REQUIRED)
    endif()
    add_subdirectory(app)
endif()

if(EMSCRIPTEN AND TARGET fluent_qt_gallery)
    get_property(_fluent_qt_gallery_examples GLOBAL PROPERTY FLUENT_QT_GALLERY_EXAMPLE_TARGETS)
    if(_fluent_qt_gallery_examples)
        add_dependencies(fluent_qt_gallery ${_fluent_qt_gallery_examples})
    endif()
endif()

# ut
if(BUILD_TESTING AND FLUENT_QT_BUILD_TESTS)
    add_subdirectory(tests)
endif()

if(FLUENT_QT_BUILD_GALLERY AND FLUENT_QT_ENABLE_GALLERY_PACKAGING AND NOT EMSCRIPTEN)
    include(cmake/FluentQTPackaging.cmake)
endif()
