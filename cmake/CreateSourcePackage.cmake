cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED FLUENT_QT_SOURCE_DIR)
    message(FATAL_ERROR "FLUENT_QT_SOURCE_DIR is required")
endif()
if(NOT DEFINED FLUENT_QT_SOURCE_PACKAGE_DIR)
    message(FATAL_ERROR "FLUENT_QT_SOURCE_PACKAGE_DIR is required")
endif()
if(NOT DEFINED FLUENT_QT_SOURCE_PACKAGE_VERSION)
    message(FATAL_ERROR "FLUENT_QT_SOURCE_PACKAGE_VERSION is required")
endif()

get_filename_component(FLUENT_QT_SOURCE_DIR "${FLUENT_QT_SOURCE_DIR}" ABSOLUTE)
get_filename_component(FLUENT_QT_SOURCE_PACKAGE_DIR
    "${FLUENT_QT_SOURCE_PACKAGE_DIR}" ABSOLUTE)

set(_package_name "FluentQt-${FLUENT_QT_SOURCE_PACKAGE_VERSION}-source")
set(_staging_root "${FLUENT_QT_SOURCE_PACKAGE_DIR}/.source-package")
set(_package_root "${_staging_root}/${_package_name}")
set(_archive "${FLUENT_QT_SOURCE_PACKAGE_DIR}/${_package_name}.zip")

file(MAKE_DIRECTORY "${FLUENT_QT_SOURCE_PACKAGE_DIR}")
file(REMOVE_RECURSE "${_staging_root}")
file(MAKE_DIRECTORY "${_package_root}/cmake")
file(MAKE_DIRECTORY "${_package_root}/docs")
file(MAKE_DIRECTORY "${_package_root}/examples")
file(MAKE_DIRECTORY "${_package_root}/tools")
file(MAKE_DIRECTORY "${_package_root}/.agents/skills")
file(MAKE_DIRECTORY "${_package_root}/.github/scripts")

file(COPY
    "${FLUENT_QT_SOURCE_DIR}/include"
    "${FLUENT_QT_SOURCE_DIR}/src"
    "${FLUENT_QT_SOURCE_DIR}/res"
    "${FLUENT_QT_SOURCE_DIR}/bindings"
    "${FLUENT_QT_SOURCE_DIR}/platforms"
    "${FLUENT_QT_SOURCE_DIR}/uilib"
    "${FLUENT_QT_SOURCE_DIR}/plugin"
    DESTINATION "${_package_root}"
    PATTERN "gallery" EXCLUDE
    PATTERN "__pycache__" EXCLUDE
    PATTERN "*.pyc" EXCLUDE
    PATTERN "*.pyo" EXCLUDE)
# Keep licenses/provenance while excluding maintainer inputs even if an older
# checkout or local experiment left copies beside the metadata.
file(COPY "${FLUENT_QT_SOURCE_DIR}/third_party" DESTINATION "${_package_root}"
    PATTERN "*.ttf" EXCLUDE
    PATTERN "*.otf" EXCLUDE
    PATTERN "FluentSystemIcons-Regular.json" EXCLUDE)
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/support/spatial"
    "${FLUENT_QT_SOURCE_DIR}/support/interfacezoom"
    DESTINATION "${_package_root}/support")
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/.github/scripts/setup-shiboken-clang.py"
    DESTINATION "${_package_root}/.github/scripts")
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/tools/designer"
    "${FLUENT_QT_SOURCE_DIR}/tools/fonts"
    DESTINATION "${_package_root}/tools"
    PATTERN "__pycache__" EXCLUDE
    PATTERN "*.pyc" EXCLUDE
    PATTERN "*.pyo" EXCLUDE)
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/tools/gallery/artwork"
    "${FLUENT_QT_SOURCE_DIR}/tools/gallery/export_control_images.py"
    DESTINATION "${_package_root}/tools/gallery")
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/tools/onboarding"
    DESTINATION "${_package_root}/tools"
    PATTERN "__pycache__" EXCLUDE
    PATTERN "*.pyc" EXCLUDE
    PATTERN "*.pyo" EXCLUDE)
file(COPY "${FLUENT_QT_SOURCE_DIR}/tools/wasm/qt_accessibility_overlay.py"
    DESTINATION "${_package_root}/tools/wasm")
file(COPY "${FLUENT_QT_SOURCE_DIR}/cmake/wasm-accessibility/CMakeLists.txt"
    DESTINATION "${_package_root}/cmake/wasm-accessibility")
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/tools/ai/query_ai_catalog.py"
    "${FLUENT_QT_SOURCE_DIR}/tools/ai/evaluate_ai_catalog.py"
    "${FLUENT_QT_SOURCE_DIR}/tools/ai/fluentqt_catalog_mcp.py"
    "${FLUENT_QT_SOURCE_DIR}/tools/ai/mcp_stdio.py"
    "${FLUENT_QT_SOURCE_DIR}/tools/ai/package_fluentqt_skill.py"
    DESTINATION "${_package_root}/tools/ai")
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/docs/ai"
    DESTINATION "${_package_root}/docs")
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/.agents/skills/build-fluentqt-gui"
    DESTINATION "${_package_root}/.agents/skills"
    PATTERN "fluentqt-ai-catalog.json" EXCLUDE
    PATTERN "__pycache__" EXCLUDE
    PATTERN "*.pyc" EXCLUDE
    PATTERN "*.pyo" EXCLUDE)
configure_file("${FLUENT_QT_SOURCE_DIR}/docs/ai/generated/fluentqt-ai-catalog.json"
    "${_package_root}/.agents/skills/build-fluentqt-gui/assets/fluentqt-ai-catalog.json" COPYONLY)
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/CMakeLists.txt"
    "${FLUENT_QT_SOURCE_DIR}/vcpkg.json"
    "${FLUENT_QT_SOURCE_DIR}/vcpkg-configuration.json"
    "${FLUENT_QT_SOURCE_DIR}/resources.qrc"
    "${FLUENT_QT_SOURCE_DIR}/llms.txt"
    "${FLUENT_QT_SOURCE_DIR}/LICENSE"
    "${FLUENT_QT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
    "${FLUENT_QT_SOURCE_DIR}/TRADEMARKS.md"
    DESTINATION "${_package_root}")
file(COPY "${FLUENT_QT_SOURCE_DIR}/ports/fluentqt-webview"
    DESTINATION "${_package_root}/ports")
include("${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtPluginModules.cmake")
foreach(_module IN LISTS FLUENT_QT_PLUGIN_MODULES)
    file(COPY "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQt${_module}.cmake"
        DESTINATION "${_package_root}/cmake")
endforeach()
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtPluginModules.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtApplePlatformDependencies.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtConfig.cmake.in"
    "${FLUENT_QT_SOURCE_DIR}/cmake/GenerateIconIndex.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtInstallHeaders.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtInterfaceZoom.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtHelloWorldExamples.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtPluginExtensionExample.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtQmlBridgeExample.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtSanitizers.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtTargetOptions.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtRuntime.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/FluentQtWasmAccessibility.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/CreateSourcePackage.cmake"
    "${FLUENT_QT_SOURCE_DIR}/cmake/SourcePackageREADME.md"
    DESTINATION "${_package_root}/cmake")
file(COPY
    "${FLUENT_QT_SOURCE_DIR}/examples/hello_world"
    "${FLUENT_QT_SOURCE_DIR}/examples/plugin_extension"
    "${FLUENT_QT_SOURCE_DIR}/examples/qml_bridge"
    DESTINATION "${_package_root}/examples")
configure_file(
    "${FLUENT_QT_SOURCE_DIR}/cmake/SourcePackageREADME.md"
    "${_package_root}/README.md"
    COPYONLY)
# Directory copies read the working tree, so drop Finder metadata that Git ignores.
file(GLOB_RECURSE _finder_metadata LIST_DIRECTORIES false "${_package_root}/.DS_Store")
if(_finder_metadata)
    file(REMOVE ${_finder_metadata})
endif()

file(REMOVE "${_archive}")
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${_archive}" --format=zip "${_package_name}"
    WORKING_DIRECTORY "${_staging_root}"
    RESULT_VARIABLE _archive_result)
if(NOT _archive_result EQUAL 0)
    message(FATAL_ERROR "Could not create ${_archive}")
endif()

# Check the finished archive, including disabled modules that consumers may
# opt into after unpacking it. Verify the plugin directories independently.
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar tf "${_archive}"
    OUTPUT_VARIABLE _entries RESULT_VARIABLE _list_result)
if(NOT _list_result EQUAL 0)
    message(FATAL_ERROR "Cannot inspect ${_archive}")
endif()
string(REPLACE "\r" "" _entries "${_entries}")
string(REPLACE "\n" ";" _entries "${_entries}")
set(_required cmake/FluentQtPluginModules.cmake plugin/CMakeLists.txt
    res/fonts/FluentQtUISimplifiedChinese-Regular.otf third_party/fonts/noto-sans-sc/LICENSE.txt
    vcpkg.json vcpkg-configuration.json third_party/webview/LICENSE third_party/webview/README.md
    ports/fluentqt-webview/vcpkg.json ports/fluentqt-webview/portfile.cmake
    ports/fluentqt-webview/fluentqt-webview-config.cmake
    ports/fluentqt-webview/linux.patch ports/fluentqt-webview/windows.patch
    ports/fluentqt-webview/macos.patch ports/fluentqt-webview/private-symbols.patch
    src/components/webbridge/webbridge.qrc src/components/webbridge/fluent-web.css
    src/components/webbridge/bridge.js src/compatibility/private/web/WebEngine.cpp
    src/compatibility/private/web/WebHost_mac.mm src/compatibility/private/web/WebHost_win.cpp
    src/compatibility/private/web/WebHost_linux.cpp)
foreach(_module IN LISTS FLUENT_QT_PLUGIN_MODULES)
    list(APPEND _required "cmake/FluentQt${_module}.cmake" "include/FluentQt/${_module}.h")
    if(NOT _module STREQUAL "Plugins")
        list(APPEND _required "plugin/${_module}/CMakeLists.txt")
    endif()
endforeach()
file(GLOB _module_projects RELATIVE "${FLUENT_QT_SOURCE_DIR}/plugin"
    "${FLUENT_QT_SOURCE_DIR}/plugin/*/CMakeLists.txt")
foreach(_project IN LISTS _module_projects)
    get_filename_component(_module "${_project}" DIRECTORY)
    list(FIND FLUENT_QT_PLUGIN_MODULES "${_module}" _index)
    if(NOT _module STREQUAL "plugin_extension" AND _index EQUAL -1)
        message(FATAL_ERROR "Unregistered plugin directory: plugin/${_module}")
    endif()
endforeach()
foreach(_file IN LISTS _required)
    list(FIND _entries "${_package_name}/${_file}" _index)
    if(_index EQUAL -1)
        message(FATAL_ERROR "Missing source-package file: ${_file}")
    endif()
endforeach()

file(REMOVE_RECURSE "${_staging_root}")
message(STATUS "Created ${_archive}")
