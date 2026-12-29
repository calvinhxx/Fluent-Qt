include_guard(GLOBAL)

option(FLUENT_QT_BUILD_PYSIDE6_GALLERY
    "Build and package the standalone FluentQt PySide6 Gallery"
    OFF)

if(NOT FLUENT_QT_BUILD_PYSIDE6_GALLERY)
    add_custom_target(fluentqt_pyside6_wheels
        DEPENDS fluentqt_pyside6_wheel)
    return()
endif()

set(FLUENTQT_PYSIDE6_GALLERY_SOURCE_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/gallery/src/fluentqt_gallery")
if(NOT IS_DIRECTORY "${FLUENTQT_PYSIDE6_GALLERY_SOURCE_DIR}")
    message(FATAL_ERROR
        "FLUENT_QT_BUILD_PYSIDE6_GALLERY requires the complete FluentQt "
        "repository. The library-only source package intentionally excludes "
        "the standalone Gallery application.")
endif()
set(FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR
    "${PROJECT_BINARY_DIR}/python/fluentqt_gallery")
set(FLUENTQT_PYSIDE6_GALLERY_FILES
    _diagnostic_previews.py
    _teaching.py
    _teaching_commands.py
    _teaching_controls.py
    _teaching_layout.py
    _teaching_navigation.py
    _teaching_status.py
    diagnostics.py
    __init__.py
    __main__.py
    application_controller.py
    app.py
    catalog.py
    commands.py
    foundation_pages.py
    qmlplus_samples.py
    glyph_paint_device.py
    identity.py
    interface_zoom.py
    interface_zoom_controller.py
    intro_tour.py
    metrics.py
    motion.py
    native_samples.py
    native_sample_layouts.py
    native_samples_basic.py
    native_samples_charttools.py
    native_samples_charts.py
    native_samples_files.py
    native_samples_datetime.py
    native_samples_collections.py
    native_samples_layout.py
    native_samples_particles.py
    native_samples_property_panel.py
    native_samples_dialogs.py
    native_samples_overlays.py
    native_samples_navigation.py
    native_samples_sequences.py
    native_samples_scrolling.py
    native_samples_spatial.py
    native_samples_qmlbridge.py
    native_samples_status.py
    native_samples_text_window.py
    native_samples_webbridge.py
    native_source_files.py
    panel_sampler.py
    particle_compositor.py
    samples.py
    settings.py
    spatial_support.py
    qmlbridge_support.py
    spatial_controller.py
    single_instance.py
    update_checker.py
    visual.py
    window.py
    whats_new.py
    window_placement.py)

file(MAKE_DIRECTORY "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}")
set(FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS)
foreach(FLUENTQT_PYSIDE6_GALLERY_FILE
        IN LISTS FLUENTQT_PYSIDE6_GALLERY_FILES)
    set(FLUENTQT_PYSIDE6_GALLERY_SOURCE
        "${FLUENTQT_PYSIDE6_GALLERY_SOURCE_DIR}/${FLUENTQT_PYSIDE6_GALLERY_FILE}")
    list(APPEND FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS
        "${FLUENTQT_PYSIDE6_GALLERY_SOURCE}")
    configure_file(
        "${FLUENTQT_PYSIDE6_GALLERY_SOURCE}"
        "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/${FLUENTQT_PYSIDE6_GALLERY_FILE}"
        COPYONLY)
endforeach()

# Preserve the separately runnable shared-model example and its QML asset.
# Atomic Gallery cards use the four canonical sample assets below.
set(FLUENTQT_PYSIDE6_QML_BRIDGE_EXAMPLE "${CMAKE_CURRENT_SOURCE_DIR}/examples/qml_bridge.py")
set(FLUENTQT_PYSIDE6_QML_BRIDGE_SOURCE "${PROJECT_SOURCE_DIR}/examples/qml_bridge/qml/Preview.qml")
set(FLUENTQT_PYSIDE6_QML_BRIDGE_CPP_SOURCES
    "${PROJECT_SOURCE_DIR}/examples/qml_bridge/QmlBridgeModel.h"
    "${PROJECT_SOURCE_DIR}/examples/qml_bridge/QmlBridgePanel.h"
    "${PROJECT_SOURCE_DIR}/examples/qml_bridge/QmlBridgePanel.cpp")
configure_file("${FLUENTQT_PYSIDE6_QML_BRIDGE_EXAMPLE}"
    "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/_qml_bridge_example.py" COPYONLY)
file(MAKE_DIRECTORY "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/assets/qml_bridge")
configure_file("${FLUENTQT_PYSIDE6_QML_BRIDGE_SOURCE}"
    "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/assets/qml_bridge/Preview.qml" COPYONLY)
list(APPEND FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS
    "${FLUENTQT_PYSIDE6_QML_BRIDGE_EXAMPLE}" "${FLUENTQT_PYSIDE6_QML_BRIDGE_SOURCE}"
    ${FLUENTQT_PYSIDE6_QML_BRIDGE_CPP_SOURCES})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${FLUENTQT_PYSIDE6_QML_BRIDGE_EXAMPLE}" "${FLUENTQT_PYSIDE6_QML_BRIDGE_SOURCE}"
    ${FLUENTQT_PYSIDE6_QML_BRIDGE_CPP_SOURCES})

set(FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCE_DIR
    "${PROJECT_SOURCE_DIR}/app/view/widgets/samples/qmlbridge")
set(FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCES)
file(MAKE_DIRECTORY
    "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/assets/qml_bridge/atomic")
foreach(FLUENTQT_PYSIDE6_QML_ATOMIC_FILE IN ITEMS Basic.qml Theme.qml Context.qml Action.qml)
    set(FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCE
        "${FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCE_DIR}/${FLUENTQT_PYSIDE6_QML_ATOMIC_FILE}")
    list(APPEND FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCES
        "${FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCE}")
    configure_file("${FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCE}"
        "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/assets/qml_bridge/atomic/${FLUENTQT_PYSIDE6_QML_ATOMIC_FILE}"
        COPYONLY)
endforeach()
list(APPEND FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS
    ${FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCES})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCES})

# C++ and Python package the same SVG masters, with no duplicated source files.
set(FLUENTQT_PYSIDE6_GALLERY_ASSET_SOURCE_DIR
    "${PROJECT_SOURCE_DIR}/app/assets")
set(FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR
    "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/assets")
set(_gallery_release_history "${PROJECT_SOURCE_DIR}/tools/site/release-history.json")
configure_file("${_gallery_release_history}"
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/release-history.json" COPYONLY)
install(FILES "${_gallery_release_history}" DESTINATION fluentqt_gallery/assets
    COMPONENT FluentQtPySide6Gallery EXCLUDE_FROM_ALL)
list(APPEND FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS "${_gallery_release_history}")
# The portable reader and the HTML tab use the same page as the native Gallery.
set(_gallery_web_page "${PROJECT_SOURCE_DIR}/app/view/widgets/samples/webbridge/index.html")
configure_file("${_gallery_web_page}"
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/webbridge/index.html" COPYONLY)
install(FILES "${_gallery_web_page}" DESTINATION fluentqt_gallery/assets/webbridge
    COMPONENT FluentQtPySide6Gallery EXCLUDE_FROM_ALL)
list(APPEND FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS "${_gallery_web_page}")
# Remove retired tiles from incremental build-tree packages.
file(REMOVE "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/home_header_tiles/Header-WinUI.png")
file(GLOB_RECURSE FLUENTQT_PYSIDE6_GALLERY_ASSET_FILES
    CONFIGURE_DEPENDS
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_SOURCE_DIR}/home_header_tiles/*.png")
list(APPEND FLUENTQT_PYSIDE6_GALLERY_ASSET_FILES
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_SOURCE_DIR}/app-icon.png")
foreach(FLUENTQT_PYSIDE6_GALLERY_ASSET
        IN LISTS FLUENTQT_PYSIDE6_GALLERY_ASSET_FILES)
    file(RELATIVE_PATH FLUENTQT_PYSIDE6_GALLERY_ASSET_RELATIVE
        "${FLUENTQT_PYSIDE6_GALLERY_ASSET_SOURCE_DIR}"
        "${FLUENTQT_PYSIDE6_GALLERY_ASSET}")
    get_filename_component(FLUENTQT_PYSIDE6_GALLERY_ASSET_RELATIVE_DIR
        "${FLUENTQT_PYSIDE6_GALLERY_ASSET_RELATIVE}" DIRECTORY)
    file(MAKE_DIRECTORY
        "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/${FLUENTQT_PYSIDE6_GALLERY_ASSET_RELATIVE_DIR}")
    configure_file(
        "${FLUENTQT_PYSIDE6_GALLERY_ASSET}"
        "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/${FLUENTQT_PYSIDE6_GALLERY_ASSET_RELATIVE}"
        COPYONLY)
endforeach()
install(FILES "${FLUENTQT_PYSIDE6_QML_BRIDGE_EXAMPLE}"
    DESTINATION fluentqt_gallery RENAME _qml_bridge_example.py
    COMPONENT FluentQtPySide6Gallery EXCLUDE_FROM_ALL)
install(FILES "${FLUENTQT_PYSIDE6_QML_BRIDGE_SOURCE}"
    DESTINATION fluentqt_gallery/assets/qml_bridge
    COMPONENT FluentQtPySide6Gallery EXCLUDE_FROM_ALL)
install(FILES ${FLUENTQT_PYSIDE6_QML_ATOMIC_SOURCES}
    DESTINATION fluentqt_gallery/assets/qml_bridge/atomic
    COMPONENT FluentQtPySide6Gallery EXCLUDE_FROM_ALL)

set(FLUENTQT_PYSIDE6_GALLERY_ARTWORK_SOURCE_DIR
    "${PROJECT_SOURCE_DIR}/tools/gallery/artwork")
file(GLOB_RECURSE FLUENTQT_PYSIDE6_GALLERY_ARTWORK_FILES CONFIGURE_DEPENDS
    "${FLUENTQT_PYSIDE6_GALLERY_ARTWORK_SOURCE_DIR}/*.svg")
# This generated directory was formerly populated with PNG exports. Remove stale
# staged assets when reconfiguring an existing build, including deleted SVGs.
file(REMOVE_RECURSE "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/control_images")
foreach(FLUENTQT_PYSIDE6_GALLERY_ARTWORK IN LISTS FLUENTQT_PYSIDE6_GALLERY_ARTWORK_FILES)
    file(RELATIVE_PATH FLUENTQT_PYSIDE6_GALLERY_ARTWORK_RELATIVE
        "${FLUENTQT_PYSIDE6_GALLERY_ARTWORK_SOURCE_DIR}"
        "${FLUENTQT_PYSIDE6_GALLERY_ARTWORK}")
    configure_file("${FLUENTQT_PYSIDE6_GALLERY_ARTWORK}"
        "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/control_images/${FLUENTQT_PYSIDE6_GALLERY_ARTWORK_RELATIVE}"
        COPYONLY)
endforeach()

set(FLUENTQT_PYSIDE6_GALLERY_ICON_CATALOG
    "${PROJECT_SOURCE_DIR}/res/icons/FluentQtIcons.json")
set(FLUENTQT_PYSIDE6_GALLERY_ICON_ALIASES
    "${PROJECT_SOURCE_DIR}/res/icons/FluentQtIconAliases.json")
configure_file(
    "${FLUENTQT_PYSIDE6_GALLERY_ICON_CATALOG}"
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/icon_catalog.json"
    COPYONLY)
configure_file(
    "${FLUENTQT_PYSIDE6_GALLERY_ICON_ALIASES}"
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_PACKAGE_DIR}/icon_aliases.json"
    COPYONLY)

file(GLOB FLUENTQT_PYSIDE6_NATIVE_GALLERY_SAMPLE_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/app/view/widgets/samples/*Samples.cpp"
    "${PROJECT_SOURCE_DIR}/app/view/widgets/samples/*.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${FLUENTQT_PYSIDE6_NATIVE_GALLERY_SAMPLE_SOURCES}
    "${PROJECT_SOURCE_DIR}/app/model/GalleryComponentCatalog.cpp"
    "${PROJECT_SOURCE_DIR}/app/model/GalleryContentCatalog.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/api-manifest.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/gallery/tools/generate_gallery_contract.py")
set(FLUENTQT_PYSIDE6_GALLERY_CONTRACT
    "${FLUENTQT_PYSIDE6_GALLERY_PACKAGE_DIR}/contract.json")
execute_process(
    COMMAND "${Python_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/gallery/tools/generate_gallery_contract.py"
        --project-root "${PROJECT_SOURCE_DIR}"
        --output "${FLUENTQT_PYSIDE6_GALLERY_CONTRACT}"
    RESULT_VARIABLE FLUENTQT_PYSIDE6_GALLERY_CONTRACT_RESULT
    ERROR_VARIABLE FLUENTQT_PYSIDE6_GALLERY_CONTRACT_ERROR)
if(NOT FLUENTQT_PYSIDE6_GALLERY_CONTRACT_RESULT EQUAL 0)
    message(FATAL_ERROR
        "Unable to generate the standalone PySide6 Gallery contract:\n"
        "${FLUENTQT_PYSIDE6_GALLERY_CONTRACT_ERROR}")
endif()
list(APPEND FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS
    ${FLUENTQT_PYSIDE6_GALLERY_ASSET_FILES}
    "${FLUENTQT_PYSIDE6_GALLERY_ICON_CATALOG}"
    "${FLUENTQT_PYSIDE6_GALLERY_ICON_ALIASES}"
    "${CMAKE_CURRENT_SOURCE_DIR}/gallery/tools/generate_gallery_contract.py"
    "${CMAKE_CURRENT_SOURCE_DIR}/api-manifest.json"
    "${PROJECT_SOURCE_DIR}/app/model/GalleryComponentCatalog.cpp"
    "${PROJECT_SOURCE_DIR}/app/model/GalleryContentCatalog.cpp"
    ${FLUENTQT_PYSIDE6_NATIVE_GALLERY_SAMPLE_SOURCES})

foreach(FLUENTQT_PYSIDE6_GALLERY_FILE
        IN LISTS FLUENTQT_PYSIDE6_GALLERY_FILES)
    install(FILES
        "${FLUENTQT_PYSIDE6_GALLERY_SOURCE_DIR}/${FLUENTQT_PYSIDE6_GALLERY_FILE}"
        DESTINATION fluentqt_gallery
        COMPONENT FluentQtPySide6Gallery
        EXCLUDE_FROM_ALL)
endforeach()
install(FILES
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_SOURCE_DIR}/app-icon.png"
    DESTINATION fluentqt_gallery/assets
    COMPONENT FluentQtPySide6Gallery
    EXCLUDE_FROM_ALL)
install(FILES "${FLUENTQT_PYSIDE6_GALLERY_ICON_CATALOG}"
    DESTINATION fluentqt_gallery/assets
    RENAME icon_catalog.json
    COMPONENT FluentQtPySide6Gallery
    EXCLUDE_FROM_ALL)
install(FILES "${FLUENTQT_PYSIDE6_GALLERY_ICON_ALIASES}"
    DESTINATION fluentqt_gallery/assets
    RENAME icon_aliases.json
    COMPONENT FluentQtPySide6Gallery
    EXCLUDE_FROM_ALL)
install(DIRECTORY
    "${FLUENTQT_PYSIDE6_GALLERY_ASSET_SOURCE_DIR}/home_header_tiles"
    DESTINATION fluentqt_gallery/assets
    COMPONENT FluentQtPySide6Gallery
    EXCLUDE_FROM_ALL
    FILES_MATCHING PATTERN "*.png")
install(DIRECTORY "${FLUENTQT_PYSIDE6_GALLERY_ARTWORK_SOURCE_DIR}/"
    DESTINATION fluentqt_gallery/assets/control_images
    COMPONENT FluentQtPySide6Gallery
    EXCLUDE_FROM_ALL
    FILES_MATCHING PATTERN "*.svg")
install(FILES "${FLUENTQT_PYSIDE6_GALLERY_CONTRACT}"
    DESTINATION fluentqt_gallery
    COMPONENT FluentQtPySide6Gallery
    EXCLUDE_FROM_ALL)

set(FLUENTQT_PYSIDE6_GALLERY_WHEEL_ROOT
    "${PROJECT_BINARY_DIR}/pyside6-gallery-wheel")
set(FLUENTQT_PYSIDE6_GALLERY_WHEEL_STAGE
    "${FLUENTQT_PYSIDE6_GALLERY_WHEEL_ROOT}/staging")
set(FLUENTQT_PYSIDE6_GALLERY_WHEELHOUSE
    "${PROJECT_BINARY_DIR}/gallery-wheelhouse")
add_custom_target(fluentqt_pyside6_gallery_wheel
    COMMAND "${CMAKE_COMMAND}" -E remove_directory
        "${FLUENTQT_PYSIDE6_GALLERY_WHEEL_STAGE}"
    COMMAND "${CMAKE_COMMAND}" -E remove_directory
        "${FLUENTQT_PYSIDE6_GALLERY_WHEELHOUSE}"
    COMMAND "${CMAKE_COMMAND}" --install "${PROJECT_BINARY_DIR}"
        --prefix "${FLUENTQT_PYSIDE6_GALLERY_WHEEL_STAGE}"
        --component FluentQtPySide6Gallery
        --config "$<CONFIG>"
    COMMAND "${Python_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/gallery/tools/build_gallery_wheel.py"
        --package-dir
            "${FLUENTQT_PYSIDE6_GALLERY_WHEEL_STAGE}/fluentqt_gallery"
        --output-dir "${FLUENTQT_PYSIDE6_GALLERY_WHEELHOUSE}"
        --version "${PROJECT_VERSION}"
        --requires-python "${FLUENT_QT_PYSIDE6_REQUIRES_PYTHON}"
        --description-file "${CMAKE_CURRENT_SOURCE_DIR}/gallery/PYPI.md"
        --license-file "${PROJECT_SOURCE_DIR}/LICENSE"
        --license-file "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        --license-file "${PROJECT_SOURCE_DIR}/TRADEMARKS.md"
    DEPENDS
        ${FLUENTQT_PYSIDE6_GALLERY_SOURCE_PATHS}
        "${CMAKE_CURRENT_SOURCE_DIR}/gallery/tools/build_gallery_wheel.py"
        "${CMAKE_CURRENT_SOURCE_DIR}/gallery/PYPI.md"
        "${PROJECT_SOURCE_DIR}/LICENSE"
        "${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md"
        "${PROJECT_SOURCE_DIR}/TRADEMARKS.md"
    COMMENT "Building standalone FluentQt PySide6 Gallery wheel"
    USES_TERMINAL
    VERBATIM)

add_custom_target(fluentqt_pyside6_wheels
    DEPENDS
        fluentqt_pyside6_wheel
        fluentqt_pyside6_gallery_wheel)
