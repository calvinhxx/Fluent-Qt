#ifndef FLUENTQT_TIMESCRUBBER_H
#define FLUENTQT_TIMESCRUBBER_H

#include "../../compatibility/LibraryExport.h"
#include <memory>
#include <QWidget>
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

namespace fluent::collections {

/**
 * @brief Horizontal replay control. All positions are milliseconds relative to the start of the recording.
 * zh_CN: 横向回放控件，所有时间均以录制起点为零，单位为毫秒。
 */
class FLUENT_QT_EXPORT TimeScrubber : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    Q_PROPERTY(int duration READ duration WRITE setDuration NOTIFY durationChanged)
    Q_PROPERTY(int position READ position WRITE setPosition NOTIFY positionChanged)
    Q_PROPERTY(int frameStep READ frameStep WRITE setFrameStep NOTIFY frameStepChanged)
    Q_PROPERTY(double playbackRate READ playbackRate WRITE setPlaybackRate NOTIFY playbackRateChanged)
    Q_PROPERTY(bool playing READ isPlaying WRITE setPlaying NOTIFY playingChanged)
public:
    explicit TimeScrubber(QWidget* parent = nullptr);
    ~TimeScrubber() override;

    int duration() const;
    /** @brief Resets the selected interval to the full recording and drops events past the end.
     * zh_CN: 更改时长时重置区间并移除超出新时长的事件。 */
    void setDuration(int milliseconds);
    int position() const;
    void setPosition(int milliseconds);
    int frameStep() const;
    void setFrameStep(int milliseconds);
    double playbackRate() const;
    /** @brief Accepts a finite speed multiplier in [0.25, 4].
     * zh_CN: 支持 0.25 到 4 倍的有限播放速率。 */
    void setPlaybackRate(double rate);
    bool isPlaying() const;
    void setPlaying(bool playing);
    int selectionStart() const;
    int selectionEnd() const;
    /** @brief Selects a closed, ordered playback interval. Invalid intervals are ignored.
     * zh_CN: 选择闭合回放区间，忽略逆序、越界或零长度区间。 */
    void setSelection(int start, int end);
    /** @brief Adds or moves a stable event id. Different events can share a timestamp.
     * zh_CN: 添加或移动稳定标识的事件，允许多个事件共用同一时刻。 */
    bool setEventTime(const QString& id, int milliseconds);
    void clearEvents();
    /** @brief Pauses and locates an event within the current selection. Returns false for unavailable events.
     * zh_CN: 暂停并定位到当前区间内的事件，不可用时返回 false。 */
    bool seekToEvent(const QString& id);
    /** @brief Pauses and steps by a signed number of frames, clamped to the selection.
     * zh_CN: 暂停并按有符号帧数移动，限制在所选区间内。 */
    void stepFrames(int count);

signals:
    void durationChanged(int milliseconds);
    void positionChanged(int milliseconds);
    void frameStepChanged(int milliseconds);
    void playbackRateChanged(double rate);
    void playingChanged(bool playing);
    void selectionChanged(int start, int end);
    void eventsChanged();

protected:
    void hideEvent(QHideEvent* event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;
    void syncSelection();
    void advance();
};
} // namespace fluent::collections
#endif
