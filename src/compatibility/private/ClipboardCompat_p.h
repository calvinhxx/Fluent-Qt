#ifndef FLUENTQT_CLIPBOARDCOMPAT_P_H
#define FLUENTQT_CLIPBOARDCOMPAT_P_H
#include "TestExport_p.h"
#include <functional>
#include <QString>
class QObject;
class QImage;
namespace compatibility::detail {
// Query immediately after a native clipboard write; cached MIME data is not proof on Windows.
// zh_CN: 原生剪贴板写入后立即确认结果；Windows 上的 MIME 缓存不能证明写入成功。
FLUENT_QT_EXPORT bool clipboardWriteSucceeded();
// Completion is suppressed if the requesting context is destroyed.
// zh_CN: 发起请求的上下文销毁后不再回调。
FLUENT_QT_TEST_EXPORT void copyText(QObject* context, const QString& text, std::function<void(bool)> completed);
// Format expensive text off the native GUI thread. Web clipboard writes retain the input gesture.
void copyGeneratedText(QObject* context, std::function<QString()> generate, std::function<void(bool)> completed);
void copyImage(QObject* context, const QImage& image, std::function<void(bool)> completed);
} // namespace compatibility::detail
#endif
