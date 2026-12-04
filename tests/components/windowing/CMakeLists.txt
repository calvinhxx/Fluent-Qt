add_qt_test_module(test_window TestWindow.cpp TestWindowX11Protocol.cpp)
target_compile_definitions(test_window_objects PRIVATE PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# Native window transitions can change Spaces or focus. Keep these out of local_full,
# while preserving the standard target/category labels for focused selection.
function(configure_native_window_desktop_test test_name platform)
    get_test_property(${test_name} LABELS _native_window_labels)
    list(REMOVE_ITEM _native_window_labels local_full)
    list(APPEND _native_window_labels local_desktop native_window)
    list(REMOVE_DUPLICATES _native_window_labels)
    set_tests_properties(${test_name} PROPERTIES
        LABELS "${_native_window_labels}"
        ENVIRONMENT "SKIP_VISUAL_TEST=1;QT_QPA_PLATFORM=${platform}"
        RUN_SERIAL TRUE
        TIMEOUT 30)
endfunction()

if(APPLE)
    add_qt_test_module(test_window_mac TestWindowMac.cpp)
    if(TARGET FluentQtSpatial)
        target_link_libraries(test_window_mac_objects PRIVATE FluentQt::Spatial)
        if(QT_VERSION_MAJOR EQUAL 6)
            target_link_libraries(test_window_mac_objects PRIVATE Qt6::OpenGLWidgets)
        endif()
    endif()
    configure_native_window_desktop_test(
        CocoaWindowBackdropTest.PreservesQtContentAndReusesInWindowMaterial cocoa)
    configure_native_window_desktop_test(
        CocoaWindowBackdropTest.FirstShowPreparesNativeThemeBackground cocoa)
    configure_native_window_desktop_test(
        CocoaWindowBackdropTest.SuspendedUpdatesKeepMaterialUntilOpaqueFrameCommits cocoa)
    configure_native_window_desktop_test(
        CocoaWindowBackdropTest.GeometryFailureKeepsSafeCoverUntilOpaqueFrameCommits cocoa)
    if(TARGET FluentQtSpatial)
        configure_native_window_desktop_test(
            CocoaWindowBackdropTest.TrafficLightsStayCenteredAfterOpenGLSurfaceCreation cocoa)
        configure_native_window_desktop_test(
            CocoaWindowBackdropTest.BackdropCommitWaitsForOpenGLComposition cocoa)
        configure_native_window_desktop_test(
            CocoaWindowBackdropTest.RecreatedSurfaceDiscardsPendingBackdropCommit cocoa)
    endif()
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_qt_test_module(test_window_linux TestWindowLinux.cpp)
    configure_native_window_desktop_test(
        XcbWindowBackdropTest.SolidFirstExposureUsesNativeThemeBackground xcb)
    configure_native_window_desktop_test(
        XcbWindowBackdropTest.DestroyedSurfaceRequestsReturnErrorsAndKeepConnectionAlive xcb)
    configure_native_window_desktop_test(
        XcbWindowBackdropTest.SuspendedUpdatesKeepBlurUntilSolidFrameCommits xcb)
    configure_native_window_desktop_test(
        XcbWindowBackdropTest.SuspendedUpdatesKeepBlurUntilPaintedMicaFrameCommits xcb)
    configure_native_window_desktop_test(
        WaylandWindowBackdropTest.FirstPaintUsesOpaqueFallback wayland)
    set_property(TEST
        XcbWindowBackdropTest.SolidFirstExposureUsesNativeThemeBackground
        XcbWindowBackdropTest.DestroyedSurfaceRequestsReturnErrorsAndKeepConnectionAlive
        XcbWindowBackdropTest.SuspendedUpdatesKeepBlurUntilSolidFrameCommits
        XcbWindowBackdropTest.SuspendedUpdatesKeepBlurUntilPaintedMicaFrameCommits
        APPEND PROPERTY LABELS native_xcb)
    set_property(TEST WaylandWindowBackdropTest.FirstPaintUsesOpaqueFallback
        APPEND PROPERTY LABELS native_wayland)
endif()
if(WIN32)
    add_qt_test_module(test_window_win TestWindowWin.cpp)
    configure_native_window_desktop_test(
        WindowsSnapLayoutTest.MaximizeHitTestTracksAvailabilityAndGeometry windows)
    configure_native_window_desktop_test(
        WindowsSnapLayoutTest.NativeMousePreservesQtClickAndCancelsOutsideRelease windows)
    configure_native_window_desktop_test(
        WindowsSnapLayoutTest.DestructionDuringPressReleasesNativeCapture windows)
    configure_native_window_desktop_test(
        WindowsSnapLayoutTest.BorrowedControlDeletionAndReplacementClearNativeState windows)
    configure_native_window_desktop_test(
        WindowsWindowOverlayTest.ModalDialogFollowsCaptionMaximizeRestore windows)
    configure_native_window_desktop_test(
        WindowsWindowOverlayTest.MaximizedTopEdgeHitTestsAsCaptionAndCaptionButtons windows)
    if(TARGET FluentQtSpatial)
        target_link_libraries(test_window_win_objects PRIVATE FluentQt::Spatial)
        if(QT_VERSION_MAJOR EQUAL 6)
            target_link_libraries(test_window_win_objects PRIVATE Qt6::OpenGLWidgets)
        endif()
    endif()
    configure_native_window_desktop_test(
        WindowsWindowBackdropTest.HiddenPreparedWindowKeepsRequestedGeometryDuringChromeConfiguration windows)
    configure_native_window_desktop_test(
        WindowsWindowGeometryTest.FirstShowKeepsRequestedClientSizeAndLaterSystemSizes windows)
    configure_native_window_desktop_test(
        WindowsWindowGeometryTest.MaximizedClientStaysInsideProposedMonitorRect windows)
    configure_native_window_desktop_test(
        WindowsWindowGeometryTest.NativeRestorePresentsMaximizedAndFullScreenContent windows)
    configure_native_window_desktop_test(
        WindowsWindowBackdropTest.EffectChangesPreserveNativeWindowWithoutActivationCompensation windows)
    configure_native_window_desktop_test(
        WindowsWindowBackdropTest.StateChangesDoNotRepeatActivationCompensation windows)
    configure_native_window_desktop_test(
        WindowsWindowBackdropTest.SuspendedUpdatesKeepMaterialUntilOpaqueFrameCommits windows)
    configure_native_window_desktop_test(
        WindowsWindowBackdropTest.SolidFirstShowPreparesNativeThemeBackground windows)
    configure_native_window_desktop_test(
        WindowsWindowBackdropTest.NativeErasePaintsFallbackAndPreservesCompositedPixels windows)
endif()
