add_qt_test_module(test_web_bridge TestWebBridge.cpp)
target_link_libraries(test_web_bridge_objects PRIVATE FluentQt::WebBridge)

# WebKit and WebView2 must render real native surfaces. Missing runtimes fail this opt-in test.
add_qt_test_module(test_web_bridge_native TestWebBridgeNative.cpp)
target_link_libraries(test_web_bridge_native_objects PRIVATE FluentQt::WebBridge)
if(APPLE)
    set(_web_qpa cocoa)
elseif(WIN32)
    set(_web_qpa windows)
else()
    set(_web_qpa xcb)
endif()
add_test(NAME WebBridgeNativeTest.FractionalApplicationScale
    COMMAND $<TARGET_FILE:${test_web_bridge_native_EXECUTABLE}>
        --gtest_filter=WebBridgeNativeTest.NativeGeometryThemeAndMessagesAtFourScales)
set_tests_properties(${test_web_bridge_native_TESTS} WebBridgeNativeTest.FractionalApplicationScale PROPERTIES
    LABELS "qt;unit;webbridge;test_web_bridge_native;local_desktop;native_window"
    ENVIRONMENT "SKIP_VISUAL_TEST=1;QT_QPA_PLATFORM=${_web_qpa};GDK_BACKEND=x11"
    RUN_SERIAL TRUE TIMEOUT 90)
set_property(TEST WebBridgeNativeTest.FractionalApplicationScale APPEND PROPERTY
    ENVIRONMENT "QT_SCALE_FACTOR=1.25")
