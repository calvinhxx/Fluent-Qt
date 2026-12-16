#include "components/status_info/private/ToolTipService_p.h"
#include "TimeScrubber.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QHash>
#include <QMap>
#include <QPainter>
#include <QPointer>
#include <QSignalBlocker>
#include <QTimer>
#include "../basicinput/Button.h"
#include "../basicinput/RangeSlider.h"
#include "../basicinput/Slider.h"
#include "../textfields/Label.h"

namespace fluent::collections {
namespace {

class ReplaySlider final : public basicinput::Slider {
public:
    explicit ReplaySlider(QWidget* parent) : Slider(parent) {}

    QMap<int, int> ticks;

    void invalidateTicks()
    {
        dirty = true;
        update();
    }

    void snap()
    {
        const auto next = ticks.lowerBound(value());
        int nearest = value();
        int distance = 7;
        auto consider = [&](int time) {
            const int delta = qAbs(valueToPixelPos(time) - valueToPixelPos(value()));
            if (time >= minimum() && time <= maximum() && delta < distance) {
                nearest = time;
                distance = delta;
            }
        };
        if (next != ticks.end())
            consider(next.key());
        if (next != ticks.begin())
            consider(std::prev(next).key());
        setValue(nearest);
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        Slider::paintEvent(event);
        QPainter painter(this);
        painter.setPen(QPen(themeColorsRef().textPrimary, 2));
        const auto track = qMakePair(valueToPixelPos(minimum()), valueToPixelPos(maximum()));
        if (dirty || track != cachedTrack) {
            cachedTrack = track;
            dirty = false;
            rebuildPixels();
        }
        for (int x : std::as_const(pixels))
            painter.drawLine(x, 1, x, 5);
    }

private:
    void rebuildPixels()
    {
        pixels.clear();
        const auto& times = std::as_const(ticks);
        const auto [start, end] = cachedTrack;
        const int length = qAbs(end - start);
        const qint64 range = qint64(maximum()) - minimum();
        // The slider rounds half-pixels toward the right, including on a reversed track.
        // zh_CN: 半像素向右取整。逆向轨道须越过中点，才进入下一个像素。
        const qint64 threshold = start < end ? range - range / 2 : range / 2 + 1;
        auto it = times.lowerBound(minimum());
        while (it != times.end() && it.key() <= maximum()) {
            const int x = valueToPixelPos(it.key());
            pixels.append(x);
            if (x == end)
                break;
            ++it;
            if (it == times.end())
                break;
            // Sparse ticks advance normally. Skip dense runs that map to the same pixel.
            const qint64 next = minimum() + (qAbs(x - start) * range + threshold + length - 1) / length;
            if (it.key() < next)
                it = times.lowerBound(int(next));
        }
    }

    QVector<int> pixels;
    QPair<int, int> cachedTrack;
    bool dirty = true;
};

QString timeText(int ms)
{
    return QStringLiteral("%1:%2.%3")
        .arg(ms / 60000)
        .arg(ms / 1000 % 60, 2, 10, QLatin1Char('0'))
        .arg(ms % 1000, 3, 10, QLatin1Char('0'));
}

} // namespace

struct TimeScrubber::Private {
    QTimer timer;
    QElapsedTimer elapsed;
    int start = 0;
    double rate = 1.0;
    QHash<QString, int> events;
    ReplaySlider* cursor = nullptr;
    basicinput::RangeSlider* window = nullptr;
    basicinput::Button* play = nullptr;
    basicinput::Button* speed = nullptr;
    textfields::Label* time = nullptr;
    QString intervalText;

    void restart()
    {
        start = cursor->value();
        elapsed.restart();
    }

    void refresh() { time->setText(timeText(cursor->value()) + intervalText); }

    void refreshInterval()
    {
        intervalText = QStringLiteral("  ·  ") + timeText(window->lowerValue()) + QStringLiteral(" – ")
            + timeText(window->upperValue());
        play->setEnabled(window->maximum() > 0);
        refresh();
    }
};

TimeScrubber::TimeScrubber(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>())
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    d->cursor = new ReplaySlider(this);
    d->cursor->setObjectName(QStringLiteral("timeScrubberCursor"));
    d->cursor->setAccessibleName(tr("Playback position in milliseconds"));
    d->cursor->setRange(0, 0);
    d->cursor->setSingleStep(40);
    d->cursor->setPageStep(1000);
    d->cursor->setMinimumHeight(32);
    setFocusProxy(d->cursor);
    layout->addWidget(d->cursor);
    d->window = new basicinput::RangeSlider(this);
    d->window->setAccessibleName(tr("Playback interval in milliseconds"));
    d->window->setRange(0, 0);
    d->window->setMinimumRange(1);
    layout->addWidget(d->window);

    d->time = new textfields::Label(this);
    d->time->setAlignment(Qt::AlignCenter);
    d->time->setWordWrap(true);
    layout->addWidget(d->time);
    auto* controls = new QHBoxLayout;
    controls->setSpacing(4);
    controls->addStretch();
    auto button = [this, controls](const QString& text, const QString& name, const QString& glyph = {}) {
        auto* b = new basicinput::Button(text, this);
        b->setAccessibleName(name);
        status_info::detail::ToolTipService::setHelp(b, name);
        b->setFluentStyle(basicinput::Button::Subtle);
        b->setFocusVisual(true);
        if (!glyph.isEmpty()) {
            b->setFluentLayout(basicinput::Button::IconOnly);
            b->setIconGlyph(glyph);
        }
        controls->addWidget(b);
        return b;
    };
    auto* previous = button(QStringLiteral("−1"), tr("Previous frame"), Typography::Icons::SkipBack);
    d->play = button(tr("Play"), tr("Play"), Typography::Icons::Play);
    d->play->setFluentStyle(basicinput::Button::Accent);
    auto* next = button(QStringLiteral("+1"), tr("Next frame"), Typography::Icons::SkipForward);
    d->speed = button(QStringLiteral("1×"), tr("Playback speed"));
    controls->addStretch();
    layout->addLayout(controls);
    d->refreshInterval();

    connect(d->window, &basicinput::RangeSlider::valuesChanged, this, &TimeScrubber::syncSelection);
    connect(d->window, &basicinput::RangeSlider::sliderPressed, this, [this] { setPlaying(false); });
    connect(d->cursor, &QSlider::sliderPressed, this, [this] { setPlaying(false); });
    connect(d->cursor, &QSlider::sliderReleased, d->cursor, &ReplaySlider::snap);
    connect(d->cursor, &QSlider::actionTriggered, this, [this](int action) {
        // Qt has resolved keyboard direction (including RTL) but has not committed the value yet.
        // Widen positive steps before addition so seeking past INT_MAX lands at the interval end.
        if (action == QSlider::SliderSingleStepAdd || action == QSlider::SliderPageStepAdd) {
            auto* slider = d->cursor;
            const int step = action == QSlider::SliderSingleStepAdd ? slider->singleStep() : slider->pageStep();
            slider->setSliderPosition(int(std::min<qint64>(slider->maximum(), qint64(slider->value()) + step)));
        }
        setPlaying(false);
    });
    connect(d->cursor, &QSlider::valueChanged, this, [this](int ms) {
        d->restart();
        d->refresh();
        emit positionChanged(ms);
    });
    connect(previous, &basicinput::Button::clicked, this, [this] { stepFrames(-1); });
    connect(next, &basicinput::Button::clicked, this, [this] { stepFrames(1); });
    connect(d->play, &basicinput::Button::clicked, this, [this] { setPlaying(!isPlaying()); });
    connect(d->speed, &basicinput::Button::clicked, this, [this] {
        setPlaybackRate(d->rate >= 4 ? 0.25 : std::min(4.0, d->rate * 2));
    });
    d->timer.setInterval(16);
    connect(&d->timer, &QTimer::timeout, this, &TimeScrubber::advance);
}

TimeScrubber::~TimeScrubber() = default;
int TimeScrubber::duration() const
{
    return d->window->maximum();
}
int TimeScrubber::position() const
{
    return d->cursor->value();
}
int TimeScrubber::frameStep() const
{
    return d->cursor->singleStep();
}
double TimeScrubber::playbackRate() const
{
    return d->rate;
}
bool TimeScrubber::isPlaying() const
{
    return d->timer.isActive();
}
int TimeScrubber::selectionStart() const
{
    return d->window->lowerValue();
}
int TimeScrubber::selectionEnd() const
{
    return d->window->upperValue();
}

void TimeScrubber::setDuration(int ms)
{
    if (ms < 0 || ms == duration())
        return;
    const int first = selectionStart(), last = selectionEnd();
    const int previousCount = d->events.size();
    if (ms < duration()) {
        for (auto it = d->events.begin(); it != d->events.end();) {
            if (it.value() > ms)
                it = d->events.erase(it);
            else
                ++it;
        }
        auto& ticks = d->cursor->ticks;
        while (!ticks.isEmpty() && ticks.lastKey() > ms)
            ticks.erase(std::prev(ticks.end()));
    }
    {
        const QSignalBlocker block(d->window);
        d->window->setRange(0, ms);
        d->window->setValues(0, ms);
    }
    QPointer<TimeScrubber> guard(this);
    if (first != 0 || last != ms)
        syncSelection();
    else
        d->refreshInterval();
    if (!guard || duration() != ms)
        return;
    if (previousCount != d->events.size())
        emit eventsChanged();
    if (guard && duration() == ms)
        emit durationChanged(ms);
}

void TimeScrubber::setPosition(int ms)
{
    d->cursor->setValue(ms);
}

void TimeScrubber::setSelection(int first, int last)
{
    if (first >= 0 && first < last && last <= duration())
        d->window->setValues(first, last);
}

void TimeScrubber::syncSelection()
{
    const int before = position();
    const int first = selectionStart(), last = selectionEnd();
    {
        const QSignalBlocker block(d->cursor);
        d->cursor->setRange(first, last);
        d->cursor->invalidateTicks();
    }
    d->restart();
    d->refreshInterval();
    const int clamped = position();
    QPointer<TimeScrubber> guard(this);
    // A stop handler may immediately load another recording. Publish only the settled state.
    if (last == 0)
        setPlaying(false);
    if (guard && clamped != before && position() == clamped)
        emit positionChanged(clamped);
    if (guard && selectionStart() == first && selectionEnd() == last)
        emit selectionChanged(first, last);
}

void TimeScrubber::setFrameStep(int ms)
{
    if (ms <= 0 || frameStep() == ms)
        return;
    d->cursor->setSingleStep(ms);
    emit frameStepChanged(ms);
}

void TimeScrubber::setPlaybackRate(double rate)
{
    if (!std::isfinite(rate) || rate < 0.25 || rate > 4 || d->rate == rate)
        return;
    d->rate = rate;
    d->restart();
    d->speed->setText(QString::number(rate, 'g', 4) + QStringLiteral("×"));
    d->speed->setAccessibleName(tr("Playback speed %1").arg(d->speed->text()));
    emit playbackRateChanged(rate);
}

void TimeScrubber::setPlaying(bool playing)
{
    if (playing == isPlaying() || (playing && duration() == 0))
        return;
    if (playing) {
        if (position() == selectionEnd()) {
            QPointer<TimeScrubber> guard(this);
            setPosition(selectionStart());
            if (!guard || !duration() || isPlaying())
                return;
        }
        d->restart();
        d->timer.start();
    } else
        d->timer.stop();
    const auto name = playing ? tr("Pause") : tr("Play");
    d->play->setIconGlyph(playing ? Typography::Icons::Pause : Typography::Icons::Play);
    d->play->setText(name);
    d->play->setAccessibleName(name);
    status_info::detail::ToolTipService::setHelp(d->play, name);
    emit playingChanged(playing);
}

void TimeScrubber::advance()
{
    const auto next = std::min<qint64>(selectionEnd(), d->start + qRound64(d->elapsed.elapsed() * d->rate));
    if (next == position()) {
        if (next == selectionEnd())
            setPlaying(false);
        return;
    }
    // The monotonic clock stays anchored between user seeks, independent of timer jitter.
    {
        const QSignalBlocker block(d->cursor);
        d->cursor->setValue(int(next));
    }
    d->refresh();
    QPointer<TimeScrubber> guard(this);
    emit positionChanged(int(next));
    if (guard && position() == selectionEnd())
        setPlaying(false);
}

void TimeScrubber::stepFrames(int count)
{
    if (!count)
        return;
    QPointer<TimeScrubber> guard(this);
    setPlaying(false);
    if (guard)
        setPosition(
            int(std::clamp<qint64>(position() + qint64(count) * frameStep(), selectionStart(), selectionEnd())));
}

bool TimeScrubber::setEventTime(const QString& id, int ms)
{
    if (id.isEmpty() || ms < 0 || ms > duration())
        return false;
    const int old = d->events.value(id, -1);
    if (old == ms)
        return true;
    auto& ticks = d->cursor->ticks;
    if (old >= 0 && --ticks[old] == 0)
        ticks.remove(old);
    ++ticks[ms];
    d->events.insert(id, ms);
    d->cursor->invalidateTicks();
    emit eventsChanged();
    return true;
}

void TimeScrubber::clearEvents()
{
    if (d->events.isEmpty())
        return;
    d->events.clear();
    d->cursor->ticks.clear();
    d->cursor->invalidateTicks();
    emit eventsChanged();
}

bool TimeScrubber::seekToEvent(const QString& id)
{
    const int ms = d->events.value(id, -1);
    if (ms < selectionStart() || ms > selectionEnd())
        return false;
    QPointer<TimeScrubber> guard(this);
    setPlaying(false);
    if (!guard || d->events.value(id, -1) != ms || ms < selectionStart() || ms > selectionEnd())
        return false;
    setPosition(ms);
    return true;
}

void TimeScrubber::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    setPlaying(false);
}
} // namespace fluent::collections
