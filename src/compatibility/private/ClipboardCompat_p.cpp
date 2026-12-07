#include "ClipboardCompat_p.h"
#include <QClipboard>
#include <QBuffer>
#include <QImage>
#include <QGuiApplication>
#include <QHash>
#include <QPointer>
#include <QObject>
#include <utility>
#if defined(Q_OS_WASM)
#include <emscripten.h>
#else
#include <QRunnable>
#include <QThreadPool>
#include <atomic>
#include <memory>
#endif

namespace compatibility::detail {
bool clipboardWriteSucceeded()
{
#if defined(Q_OS_WASM)
    return false;
#else
    const auto* clipboard = QGuiApplication::clipboard();
    if (!clipboard)
        return false;
#if defined(Q_OS_WIN)
    // Windows QPA checks OleIsCurrentClipboard after the potentially failing write.
    // zh_CN: Windows 原生后端用 OLE 所有权确认可能失败的写入。
    if (QGuiApplication::platformName() == QStringLiteral("windows"))
        return clipboard->ownsClipboard();
#endif
    return true;
#endif
}

#if defined(Q_OS_WASM)
namespace {
struct ClipboardRequest {
    QPointer<QObject> context;
    std::function<void(bool)> completed;
    QMetaObject::Connection destroyedConnection;
};

QHash<quint32, ClipboardRequest> clipboardRequests;
quint32 nextClipboardRequest = 0;

// clang-format off
EM_JS(void, fluentQtCopyTextToClipboard, (unsigned int request, const char* utf8), {
    const complete = success => Module['_fluentQtClipboardCopyCompleted'](request, success ? 1 : 0);
    try {
        const text = UTF8ToString(utf8);
        if (!navigator.clipboard || !navigator.clipboard.writeText) {
            complete(false);
            return;
        }
        // Invoke in the original input turn, before awaiting browser permission.
        navigator.clipboard.writeText(text).then(() => complete(true), () => complete(false));
    } catch (_) {
        complete(false);
    }
});

EM_JS(void, fluentQtCopyImageToClipboard, (unsigned int request, const unsigned char* data, int size), {
    const complete = success => Module['_fluentQtClipboardCopyCompleted'](request, success ? 1 : 0);
    try {
        if (!navigator.clipboard || !navigator.clipboard.write || typeof ClipboardItem === 'undefined') {
            complete(false);
            return;
        }
        const blob = new Blob([HEAPU8.slice(data, data + size)], {type: 'image/png'});
        navigator.clipboard.write([new ClipboardItem({'image/png': blob})])
            .then(() => complete(true), () => complete(false));
    } catch (_) {
        complete(false);
    }
});

// clang-format on
} // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void fluentQtClipboardCopyCompleted(unsigned int request, int success)
{
    const auto found = clipboardRequests.find(request);
    if (found == clipboardRequests.end())
        return;
    const ClipboardRequest pending = found.value();
    clipboardRequests.erase(found);
    QObject::disconnect(pending.destroyedConnection);
    if (pending.context)
        pending.completed(success != 0);
}

void copyText(QObject* context, const QString& text, std::function<void(bool)> completed)
{
    if (!context || !completed)
        return;
    do {
        ++nextClipboardRequest;
    } while (nextClipboardRequest == 0 || clipboardRequests.contains(nextClipboardRequest));
    const quint32 request = nextClipboardRequest;
    ClipboardRequest pending{context, std::move(completed), {}};
    pending.destroyedConnection = QObject::connect(context, &QObject::destroyed, [request] {
        clipboardRequests.remove(request);
    });
    clipboardRequests.insert(request, std::move(pending));
    // Qt's WASM clipboard cache is not proof of a successful browser write.
    // zh_CN: Qt 的 WASM 剪贴板缓存不能证明浏览器写入已成功。
    fluentQtCopyTextToClipboard(request, text.toUtf8().constData());
}

void copyImage(QObject* context, const QImage& image, std::function<void(bool)> completed)
{
    if (!context || !completed)
        return;
    QByteArray bytes;
    QBuffer buffer(&bytes);
    if (image.isNull() || !buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG")) {
        completed(false);
        return;
    }
    do {
        ++nextClipboardRequest;
    } while (nextClipboardRequest == 0 || clipboardRequests.contains(nextClipboardRequest));
    const quint32 request = nextClipboardRequest;
    ClipboardRequest pending{context, std::move(completed), {}};
    pending.destroyedConnection = QObject::connect(context, &QObject::destroyed, [request] {
        clipboardRequests.remove(request);
    });
    clipboardRequests.insert(request, std::move(pending));
    fluentQtCopyImageToClipboard(request, reinterpret_cast<const unsigned char*>(bytes.constData()), bytes.size());
}

#else
namespace {
std::atomic<quint64> clipboardRevision{0};
}
void copyImage(QObject* context, const QImage& image, std::function<void(bool)> completed)
{
    if (!context || !completed)
        return;
    ++clipboardRevision;
    if (image.isNull()) {
        completed(false);
        return;
    }
    const QPointer<QObject> guard(context);
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard)
        clipboard->setImage(image);
    if (!guard)
        return;
    completed(clipboardWriteSucceeded());
}

void copyText(QObject* context, const QString& text, std::function<void(bool)> completed)
{
    if (!context || !completed)
        return;
    ++clipboardRevision;
    const QPointer<QObject> guard(context);
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard)
        clipboard->setText(text);
    if (!guard)
        return;
    completed(clipboardWriteSucceeded());
}
#endif

void copyGeneratedText(QObject* context, std::function<QString()> generate, std::function<void(bool)> completed)
{
    if (!context || !generate || !completed)
        return;
#if defined(Q_OS_WASM)
    copyText(context, generate(), std::move(completed));
#else
    const quint64 revision = ++clipboardRevision;
    const QPointer<QObject> guard(context);
    // The receiver lives on the GUI thread even if the requesting widget closes during formatting.
    auto receiver = std::shared_ptr<QObject>(new QObject, [](QObject* object) { object->deleteLater(); });
    QThreadPool::globalInstance()->start(QRunnable::create(
        [receiver, guard, revision, generate = std::move(generate), completed = std::move(completed)]() mutable {
            QString text;
            if (revision == clipboardRevision)
                text = generate();
            QMetaObject::invokeMethod(
                receiver.get(),
                [guard, revision, text = std::move(text), completed = std::move(completed)]() mutable {
                    if (!guard)
                        return;
                    if (revision != clipboardRevision) {
                        completed(false);
                        return;
                    }
                    copyText(guard, text, std::move(completed));
                },
                Qt::QueuedConnection);
        }));
#endif
}
} // namespace compatibility::detail
