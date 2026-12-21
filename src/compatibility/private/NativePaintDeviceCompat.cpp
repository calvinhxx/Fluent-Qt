#include "NativePaintDeviceCompat_p.h"

#include <QObject>
#include <utility>

namespace compatibility::detail {
namespace {
// Gallery, Widgets and Spatial must see the same stack even across DLL boundaries.
thread_local ScopedNativeRasterDevice* activeScope = nullptr;
} // namespace

ScopedNativeRasterDevice::ScopedNativeRasterDevice(const QPaintDevice* device)
    : m_device(device), m_previous(std::exchange(activeScope, this))
{}

ScopedNativeRasterDevice::~ScopedNativeRasterDevice()
{
    activeScope = m_previous;
}

const QPaintDevice* ScopedNativeRasterDevice::currentDevice()
{
    return activeScope ? activeScope->m_device : nullptr;
}

bool ScopedNativeRasterDevice::afterCommit(const QPaintDevice* device, QObject* context, std::function<void()> callback)
{
    if (!device || device != currentDevice())
        return false;
    activeScope->m_callbacks.append({context, std::move(callback)});
    return true;
}

void ScopedNativeRasterDevice::commit()
{
    const auto pending = std::exchange(m_callbacks, {});
    for (const auto& item : pending)
        if (item.context)
            item.callback();
}

} // namespace compatibility::detail
