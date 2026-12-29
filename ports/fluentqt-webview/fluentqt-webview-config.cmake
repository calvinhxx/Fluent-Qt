if(NOT TARGET fluentqt-webview::headers)
    add_library(fluentqt-webview::headers INTERFACE IMPORTED)
    set_target_properties(fluentqt-webview::headers PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../../include/fluentqt-webview")
endif()
