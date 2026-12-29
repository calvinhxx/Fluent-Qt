// Compile the upstream implementation exactly once, without Qt's keyword macros.
#include <memory>

#ifdef _WIN32
#include <string>
// Give MSVC a namespace declaration before the engine's block-scope extern.
// zh_CN: 在引擎的局部 extern 前声明命名空间内的函数，避免 MSVC 查找全局符号。
namespace fluentqt_webview::detail {
std::wstring fluentqt_webview2_data_folder();
}
#endif

#include <webview/webview.h>
