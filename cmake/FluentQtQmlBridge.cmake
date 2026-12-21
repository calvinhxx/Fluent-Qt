function(fluent_qt_find_qml_bridge_dependencies)
    # Qt Quick belongs to this optional host plugin, never to the Widgets core.
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Qml Quick QuickWidgets)
    if(QT_VERSION_MAJOR EQUAL 6)
        find_package(Qt6 REQUIRED COMPONENTS OpenGL)
        if(Qt6_VERSION VERSION_LESS 6.6)
            foreach(module Core Gui Qml QmlModels Quick)
                if(NOT TARGET Qt6::${module}Private)
                    message(FATAL_ERROR
                        "QmlBridge with Qt ${Qt6_VERSION} requires matching Qt Quick private "
                        "development headers for keyboard focus (missing Qt6::${module}Private).")
                endif()
                get_target_property(private_includes Qt6::${module}Private
                    INTERFACE_INCLUDE_DIRECTORIES)
                foreach(directory IN LISTS private_includes)
                    if(NOT directory MATCHES "^\\$<" AND NOT IS_DIRECTORY "${directory}")
                        message(FATAL_ERROR
                            "QmlBridge with Qt ${Qt6_VERSION} requires matching Qt Quick private "
                            "development headers for keyboard focus (missing ${directory}).")
                    endif()
                endforeach()
            endforeach()
        endif()
    endif()

endfunction()

function(fluent_qt_add_qml_bridge_library)
    fluent_qt_add_sdk_library(FluentQtQmlBridge QmlBridge ${FLUENT_QT_QML_BRIDGE_SOURCES})
    target_link_libraries(FluentQtQmlBridge
        PUBLIC FluentQt::Plugins
        PRIVATE
            Qt${QT_VERSION_MAJOR}::Qml
            Qt${QT_VERSION_MAJOR}::Quick
            Qt${QT_VERSION_MAJOR}::QuickWidgets)
    if(QT_VERSION_MAJOR EQUAL 6)
        target_link_libraries(FluentQtQmlBridge PRIVATE Qt6::OpenGL)
        if(Qt6_VERSION VERSION_LESS 6.6)
            # Do not export private Qt headers to installed consumers.
            target_link_libraries(FluentQtQmlBridge PRIVATE
                "$<BUILD_INTERFACE:Qt6::QuickPrivate>")
        endif()
    endif()
    target_compile_definitions(FluentQtQmlBridge PUBLIC FLUENT_QT_HAS_QML_BRIDGE=1)
    set_property(TARGET FluentQtQmlBridge PROPERTY POSITION_INDEPENDENT_CODE ON)
endfunction()
