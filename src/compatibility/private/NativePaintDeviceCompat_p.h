#pragma once

#include "../LibraryExport.h"
#include <QPointer>
#include <QVector>
#include <functional>

class QPaintDevice;

namespace compatibility::detail {

// The repaint adapter opens a scope and the Widgets library observes it while painting.
// zh_CN: 刷新适配层建立作用域，控件库在绘制时读取同一个作用域。
class FLUENT_QT_EXPORT ScopedNativeRasterDevice {
public:
    explicit ScopedNativeRasterDevice(const QPaintDevice* device);
    ~ScopedNativeRasterDevice();
    ScopedNativeRasterDevice(const ScopedNativeRasterDevice&) = delete;
    ScopedNativeRasterDevice& operator=(const ScopedNativeRasterDevice&) = delete;

    void setDevice(const QPaintDevice* device) { m_device = device; }
    static const QPaintDevice* currentDevice();
    static bool afterCommit(const QPaintDevice* device, QObject* context, std::function<void()> callback);

    // Only a successful write back to the backing store counts as a committed surface paint (skips abandoned tiles and grab()).
    // zh_CN: 仅成功写回绘制缓冲后才触发提交回调（放弃的图块与普通截图不计入）。
    void commit();

private:
    struct Callback {
        QPointer<QObject> context;
        std::function<void()> callback;
    };
    const QPaintDevice* m_device;
    ScopedNativeRasterDevice* m_previous;
    QVector<Callback> m_callbacks;
};

} // namespace compatibility::detail
