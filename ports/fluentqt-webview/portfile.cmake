# Every host consumes the same reviewed header. Apply symbol isolation last.
vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO webview/webview
    REF 3ab4b5d722438fc8a13e6ca830c5e2372d19a01d
    SHA512 b06544abaebe2bdede8c6ee004378748449e74580f83a29584e9ed4308f8f935d8901f70abbb6e5aee63acce8b20c4a4f1f37b9512fcde1f474010bd76d085f2
    PATCHES linux.patch windows.patch macos.patch private-symbols.patch
)

# Keep the private fork out of the global webview include namespace.
file(INSTALL "${SOURCE_PATH}/core/include/webview/webview.h"
    DESTINATION "${CURRENT_PACKAGES_DIR}/include/${PORT}/webview")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/fluentqt-webview-config.cmake"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
