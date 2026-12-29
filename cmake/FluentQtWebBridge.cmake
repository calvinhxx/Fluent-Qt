function(fluent_qt_use_webview_headers target)
    if(FLUENT_QT_WEBVIEW_INCLUDE_DIR)
        # Explicit headers for non-vcpkg builds must carry the same platform fixes.
        get_filename_component(_include "${FLUENT_QT_WEBVIEW_INCLUDE_DIR}" ABSOLUTE)
    else()
        find_package(fluentqt-webview CONFIG QUIET)
        if(NOT TARGET fluentqt-webview::headers)
            message(FATAL_ERROR
                "WebBridge needs the patched fluentqt-webview headers. Use the repository's vcpkg "
                "web-bridge feature, add the overlay package to CMAKE_PREFIX_PATH, or set "
                "FLUENT_QT_WEBVIEW_INCLUDE_DIR to the patched include root.")
        endif()
        get_target_property(_include fluentqt-webview::headers INTERFACE_INCLUDE_DIRECTORIES)
        # Static SDKs must not export a link-time requirement on a private header package.
        target_link_libraries(${target} PRIVATE "$<BUILD_INTERFACE:fluentqt-webview::headers>")
        if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR AND VCPKG_MANIFEST_INSTALL)
            file(GLOB _recipe CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/ports/fluentqt-webview/*")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_recipe})
        endif()
    endif()
    if(NOT EXISTS "${_include}/webview/webview.h")
        message(FATAL_ERROR "Expected the patched webview/webview.h under ${_include}.")
    endif()
    # Normalize line endings for manually patched Windows checkouts.
    file(READ "${_include}/webview/webview.h" _header)
    string(REPLACE "\r\n" "\n" _header "${_header}")
    string(SHA256 _sha "${_header}")
    if(NOT _sha STREQUAL "ab0533af3f9c8c1ab2309ab60f5c9245aaf201d04f237f9e84e21314a7bfa3a2")
        message(FATAL_ERROR
            "WebBridge requires the patched webview 0.12.0 header described in "
            "third_party/webview/README.md. Unexpected header in ${_include}.")
    endif()
    # A parent project's -I can precede vcpkg's system includes. Compile the
    # verified bytes even when that parent also supplies <webview/webview.h>.
    set(_private "${CMAKE_CURRENT_BINARY_DIR}/webbridge-private")
    configure_file("${_include}/webview/webview.h" "${_private}/webview/webview.h" COPYONLY)
    target_include_directories(${target} BEFORE PRIVATE "${_private}")
endfunction()

# enable_language must run in file scope, so use a macro for discovery.
macro(fluent_qt_find_web_bridge_dependencies)
    if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
        enable_language(OBJCXX)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(PkgConfig REQUIRED)
        set(FLUENT_QT_WEB_BRIDGE_PACKAGES webkit2gtk-4.1 gtk+-3.0 x11)
        pkg_check_modules(FLUENT_QT_WEB_BRIDGE REQUIRED IMPORTED_TARGET ${FLUENT_QT_WEB_BRIDGE_PACKAGES})
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        if(NOT MSVC)
            message(FATAL_ERROR
                "WebBridge needs the MSVC toolchain with Windows Runtime Library headers (wrl.h). "
                "Use an MSVC Qt kit or set FLUENT_QT_BUILD_WEB_BRIDGE=OFF.")
        endif()
        find_path(FLUENT_QT_WEBVIEW2_INCLUDE_DIR WebView2.h
            HINTS "${MSWebView2_ROOT}" ENV WEBVIEW2_SDK_ROOT
            PATH_SUFFIXES build/native/include include)
        if(NOT EXISTS "${FLUENT_QT_WEBVIEW2_INCLUDE_DIR}/WebView2.h")
            message(FATAL_ERROR
                "WebBridge requires Microsoft.Web.WebView2 SDK headers. "
                "Set FLUENT_QT_WEBVIEW2_INCLUDE_DIR to the directory containing WebView2.h.")
        endif()
    else()
        message(FATAL_ERROR "WebBridge requires desktop Windows, macOS or Linux. Set FLUENT_QT_BUILD_WEB_BRIDGE=OFF.")
    endif()
endmacro()

function(fluent_qt_add_web_bridge_library)
    # The common inventory includes every .cpp but no Objective-C++ sources.
    # Only the selected host may pull in its platform headers.
    set(_web "${PROJECT_SOURCE_DIR}/src/compatibility/private/web")
    list(FILTER FLUENT_QT_WEB_BRIDGE_SOURCES EXCLUDE REGEX "/WebHost_[^/]+\\.cpp$")
    fluent_qt_add_sdk_library(FluentQtWebBridge WebBridge
        ${FLUENT_QT_WEB_BRIDGE_SOURCES}
        "${PROJECT_SOURCE_DIR}/src/components/webbridge/webbridge.qrc")
    target_link_libraries(FluentQtWebBridge PUBLIC FluentQt::Plugins)
    # WebEngine.cpp owns the C API definitions even in a shared FluentQt SDK.
    set_source_files_properties("${_web}/WebEngine.cpp" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
    if(FLUENT_QT_BUILD_SHARED)
        set_target_properties(FluentQtWebBridge PROPERTIES
            CXX_VISIBILITY_PRESET hidden OBJCXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    endif()
    target_compile_definitions(FluentQtWebBridge PUBLIC FLUENT_QT_HAS_WEB_BRIDGE=1 PRIVATE WEBVIEW_STATIC)
    fluent_qt_use_webview_headers(FluentQtWebBridge)
    if(APPLE)
        target_sources(FluentQtWebBridge PRIVATE "${_web}/WebHost_mac.mm")
        # An embedding application can initialize Objective-C++ independently of C++.
        set_target_properties(FluentQtWebBridge PROPERTIES
            OBJCXX_STANDARD 17 OBJCXX_STANDARD_REQUIRED ON OBJCXX_EXTENSIONS OFF)
        target_compile_options(FluentQtWebBridge PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
        target_link_libraries(FluentQtWebBridge PRIVATE "-framework Cocoa" "-framework WebKit")
    elseif(WIN32)
        target_sources(FluentQtWebBridge PRIVATE "${_web}/WebHost_win.cpp")
        target_include_directories(FluentQtWebBridge SYSTEM PRIVATE "${FLUENT_QT_WEBVIEW2_INCLUDE_DIR}")
        target_link_libraries(FluentQtWebBridge PRIVATE advapi32 ole32 shell32 shlwapi user32 version)
    else()
        target_sources(FluentQtWebBridge PRIVATE "${_web}/WebHost_linux.cpp")
        target_link_libraries(FluentQtWebBridge PRIVATE PkgConfig::FLUENT_QT_WEB_BRIDGE ${CMAKE_DL_LIBS})
    endif()
endfunction()
