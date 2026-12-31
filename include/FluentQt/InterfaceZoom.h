#ifndef FLUENTQT_INTERFACEZOOM_H
#define FLUENTQT_INTERFACEZOOM_H

#include "compatibility/InterfaceZoom.h"
#include <QSize>
#include <QWidget>
#include <array>
#include <cstddef>
#include <functional>
#include <limits>

/**
 * @brief Whole-application zoom for Qt Widgets. Link FluentQt::InterfaceZoom once in the application.
 * zh_CN: Qt Widgets 整体界面缩放。在应用程序中链接一次 FluentQt::InterfaceZoom。
 */
namespace fluent::interfacezoom {

/**
 * @brief Browser-style whole-interface zoom levels, in percent of the default size.
 * zh_CN: 浏览器式整体界面缩放档位，以默认尺寸的百分比表示。
 */
inline constexpr int DefaultPercent = 100;
inline constexpr std::array<int, 11> Levels{50, 67, 75, 80, 90, 100, 110, 125, 150, 175, 200};

/**
 * @brief Returns the supported level closest to @p percent. Ties keep the smaller level.
 * zh_CN: 返回最接近 @p percent 的档位；距离相同时取较小档位。
 */
constexpr int nearestLevel(int percent)
{
    if (percent <= Levels.front())
        return Levels.front();
    int nearest = Levels.front();
    for (const int level : Levels) {
        const int distance = level > percent ? level - percent : percent - level;
        const int nearestDistance = nearest > percent ? nearest - percent : percent - nearest;
        if (distance < nearestDistance)
            nearest = level;
    }
    return nearest;
}

/**
 * @brief Returns the next larger level, staying at the largest level.
 * zh_CN: 返回下一个更大的档位，已是最大档位时保持不变。
 */
constexpr int zoomedIn(int percent)
{
    const int current = nearestLevel(percent);
    for (const int level : Levels) {
        if (level > current)
            return level;
    }
    return current;
}

/**
 * @brief Returns the next smaller level, staying at the smallest level.
 * zh_CN: 返回下一个更小的档位，已是最小档位时保持不变。
 */
constexpr int zoomedOut(int percent)
{
    const int current = nearestLevel(percent);
    for (std::size_t index = Levels.size(); index > 0; --index) {
        if (Levels[index - 1] < current)
            return Levels[index - 1];
    }
    return current;
}

/**
 * @brief Converts a window's minimum at 100% to logical pixels for a zoom level.
 * zh_CN: 将窗口在 100% 时的最小尺寸换算为指定缩放档位下的逻辑像素。
 */
inline QSize logicalMinimumSize(QSize base, int percent)
{
    const auto scale = [percent](int value) {
        const int divisor = qMax(1, percent);
        return int(qMin<qint64>((qint64(value) * 100 + divisor - 1) / divisor, (std::numeric_limits<int>::max)()));
    };
    return QSize(scale(base.width()), scale(base.height()));
}

/**
 * @brief Returns the latest requested level, including pending shortcut steps.
 * zh_CN: 返回最新的目标档位，包含尚未应用的快捷键步进。
 */
int requestedLevel();

/**
 * @brief Applies the latest requested level at a bounded rate during repeated shortcuts.
 * zh_CN: 连续按键时按受控频率应用最新的目标档位。
 *
 * The first step runs on the next event loop turn. Later steps replace the
 * pending level without postponing it. The callback can run multiple times
 * while a key is held. Destroying the window cancels any pending step.
 * zh_CN: 首档在下一轮事件循环生效。后续输入只替换目标，不延后更新。
 * 按住快捷键时可能多次回调；销毁窗口会取消待执行的更新。
 */
void queueLevel(QWidget* window, int percent, std::function<void(int)> commit);

/**
 * @brief Applies zoom immediately and animates the visible window when possible.
 * zh_CN: 立即应用缩放，并在条件允许时为可见窗口播放过渡动画。
 *
 * The active window is used by default. Other windows update synchronously.
 * zh_CN: 默认过渡当前活动窗口，其他窗口同步更新。
 */
bool applyAnimated(qreal zoom, QWidget* window = nullptr);

} // namespace fluent::interfacezoom

#endif // FLUENTQT_INTERFACEZOOM_H
