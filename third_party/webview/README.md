# webview 0.12.0

The [fluentqt-webview overlay](../../ports/fluentqt-webview/portfile.cmake)
fetches a pinned archive, verifies its SHA-512 and applies the same four
patches on every host. WebBridge compiles the resulting C API
privately in `WebEngine.cpp`. Its header and CMake target stay out of
installed FluentQt SDKs.

The root project selects the `web-bridge` manifest feature before CMake
initializes vcpkg when `FLUENT_QT_BUILD_WEB_BRIDGE=ON`. The feature is
optional. With an existing parent manifest, register the single
`ports/fluentqt-webview` overlay directory and add `fluentqt-webview` to
that manifest. The port name, header path, C entry points, C++ namespace,
Objective-C classes and Win32 window classes are private to WebBridge. An
application linking the upstream library keeps its own implementation
regardless of archive order. Never exchange engine handles between them.

For a build without vcpkg, provide the installed overlay prefix through
`CMAKE_PREFIX_PATH`, or apply the patches to a clean checkout of the pinned
commit and set `FLUENT_QT_WEBVIEW_INCLUDE_DIR` to its `core/include` directory.
Run these commands from the FluentQt source root with an absolute path
to the separate upstream checkout:

```sh
git -C "$WEBVIEW_SOURCE" apply "$PWD/ports/fluentqt-webview/linux.patch"
git -C "$WEBVIEW_SOURCE" apply "$PWD/ports/fluentqt-webview/windows.patch"
git -C "$WEBVIEW_SOURCE" apply "$PWD/ports/fluentqt-webview/macos.patch"
git -C "$WEBVIEW_SOURCE" apply "$PWD/ports/fluentqt-webview/private-symbols.patch"
cmake -S . -B build/webbridge -DFLUENT_QT_BUILD_WEB_BRIDGE=ON \
  -DFLUENT_QT_WEBVIEW_INCLUDE_DIR="$WEBVIEW_SOURCE/core/include"
```

The upstream hashes identify the base files from
[webview/webview 0.12.0](https://github.com/webview/webview/tree/3ab4b5d722438fc8a13e6ca830c5e2372d19a01d).

| Upstream file | SHA-256 |
| --- | --- |
| `core/include/webview/webview.h` | `b1ff6e11431d031e5f7917e5301f4bcdf3910a2763a0720abfd291994eee7f7b` |
| `LICENSE` | `22c4c38a605ae5362bdbd795b4358f3599c7a7e58d4824c4ed55e3be192386e0` |

The Windows WebView2 SDK and the native browser engines are external
dependencies. Webview is covered by the [MIT license](LICENSE).

### Local backend patches

On macOS, the engine leaves the system clipboard, paste and fullscreen
preferences untouched. Its script handler accepts only string messages.

On Windows, each WebView2 initialization or script registration wait has a
30-second deadline. Nested waits share the enclosing deadline. Terminal
failures end the wait early. Destruction detaches callbacks, releases
COM references and closes the controller even after partial construction. The
backend denies permission requests, preserves WM_QUIT, and reports synchronous
script and navigation errors. The private hook in `WebHost_win.cpp` supplies
the full user data path under `%LOCALAPPDATA%\FluentQt\WebBridge`. The
executable path determines the profile, so programs with the same file name
in different directories use separate profiles. Existing roaming profiles
are left untouched.

On Linux, the engine leaves JavaScript clipboard access disabled. The upstream
WebKitGTK 2.42+ NVIDIA workaround retains its X11 and
environment checks. The affected web view requests software rendering via
its own WebKit settings. WebBridge leaves the process environment unchanged.
Applications that specifically require the DMA-BUF override can set
`WEBKIT_DISABLE_DMABUF_RENDERER=1` before starting the process.

Apply `private-symbols.patch` last. When upgrading, review all platform
fixes, the symbol map and the repository's `.github/scripts/check-webbridge-symbols.py`.
Update the overlay's version, revision and archive hash, then update the
expected header hash in [FluentQtWebBridge.cmake](../../cmake/FluentQtWebBridge.cmake).

The SHA-256 of the patched header with LF line endings is
`ab0533af3f9c8c1ab2309ab60f5c9245aaf201d04f237f9e84e21314a7bfa3a2`.
