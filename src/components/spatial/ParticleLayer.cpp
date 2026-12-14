#include "compatibility/PaintCompat.h"
#include "ParticleLayer.h"
#include "components/particles/ParticleBackdrop.h"
#include "components/particles/ParticleBackdrop_p.h"

#include <QEvent>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QOpenGLPaintDevice>
#include <QPainter>
#include <QPointer>
#include <QVariant>
#include <QtMath>
#include <cmath>

namespace fluent::spatial {
namespace {
using Access = particles::ParticleBackdropRenderAccess;

// Preserve the caller's framebuffer and viewport across allocation/resolve.
class TargetScope {
public:
    explicit TargetScope(QOpenGLContext* current) : context(current), gl(current->functions())
    {
        gl->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
        gl->glGetIntegerv(GL_VIEWPORT, viewport);
    }
    ~TargetScope()
    {
        if (!context || QOpenGLContext::currentContext() != context)
            return;
        gl->glBindFramebuffer(GL_FRAMEBUFFER, GLuint(framebuffer));
        gl->glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    }

private:
    QPointer<QOpenGLContext> context;
    QOpenGLFunctions* gl;
    GLint framebuffer = 0;
    GLint viewport[4] = {};
};

int actualPaintSamples(QOpenGLContext* context)
{
    // Probe the exact MSAA format once per context since drivers may round sample counts upward.
    constexpr auto key = "_fluentqt_particleLayerPaintSamples";
    const QVariant cached = context->property(key);
    if (cached.isValid())
        return cached.toInt();
    TargetScope scope(context);
    QOpenGLFramebufferObjectFormat format;
    format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
    format.setInternalTextureFormat(GL_RGBA8);
    format.setSamples(4);
    QOpenGLFramebufferObject probe(QSize(1, 1), format);
    const int samples = probe.isValid() ? probe.format().samples() : 0;
    context->setProperty(key, samples);
    return samples;
}
} // namespace

struct ParticleLayer::Private {
    // Store as QObject QPointer and qobject_cast so teardown after ParticleBackdrop pimpl destruction stays safe.
    QPointer<QObject> backdrop;
    QPointer<QOpenGLContext> context;
    QMetaObject::Connection contextDestroyed;
    std::unique_ptr<QOpenGLFramebufferObject> paintTarget;
    std::unique_ptr<QOpenGLFramebufferObject> texture;
    quint64 revision = 0;
    quint64 bytes = 0;
    quint64 frames = 0;
    qreal dpr = 0;
    QSize logicalSize;
    bool active = false;
};

ParticleLayer::ParticleLayer(particles::ParticleBackdrop* backdrop, QObject* parent)
    : QObject(parent), d(std::make_unique<Private>())
{
    d->backdrop = backdrop;
    if (backdrop) {
        backdrop->installEventFilter(this);
        connect(backdrop, &particles::ParticleBackdrop::gpuAccelerationEnabledChanged, this, [this](bool enabled) {
            if (!enabled)
                release();
        });
        connect(backdrop, &QObject::destroyed, this, [this] {
            d->backdrop.clear();
            release();
        });
    }
}

ParticleLayer::~ParticleLayer()
{
    // Suppress activeChanged() during destruction to avoid notifying reentrant listeners.
    d->active = false;
    release();
}

particles::ParticleBackdrop* ParticleLayer::backdrop() const
{
    return qobject_cast<particles::ParticleBackdrop*>(d->backdrop.data());
}

bool ParticleLayer::isActive() const
{
    return d->active && Access::isClaimedBy(backdrop(), this);
}

quint64 ParticleLayer::estimatedBytes(const QSize& logicalSize, qreal devicePixelRatio)
{
    auto* context = QOpenGLContext::currentContext();
    if (!context || !context->isValid() || logicalSize.isEmpty() || !std::isfinite(devicePixelRatio)
        || devicePixelRatio <= 0 || devicePixelRatio > 4)
        return 0;
    auto* gl = context->functions();
    GLint maxTexture = 0, maxRenderbuffer = 0;
    gl->glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
    gl->glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &maxRenderbuffer);
    const int maxDimension = qMin(maxTexture, maxRenderbuffer);
    if (logicalSize.width() * devicePixelRatio > maxDimension || logicalSize.height() * devicePixelRatio > maxDimension)
        return 0;
    const QSize pixels(qCeil(logicalSize.width() * devicePixelRatio), qCeil(logicalSize.height() * devicePixelRatio));
    const int samples = actualPaintSamples(context);
    if (samples < 2)
        return 0;
    // Conservative estimate matching Gallery's policy: MSAA color + depth/stencil plus resolved RGBA texture.
    return quint64(pixels.width()) * quint64(pixels.height()) * quint64(samples * 12 + 4);
}

bool ParticleLayer::render(qreal devicePixelRatio, quint64 maximumBytes)
{
    auto* context = QOpenGLContext::currentContext();
    QPointer<particles::ParticleBackdrop> source(backdrop());
    if (!context || !context->isValid() || !source || !source->isGpuAccelerationEnabled()
        || !Access::isInViewport(source)) {
        release();
        return false;
    }
    // Validate the allocation, including a possibly reduced budget, before touching GL state.
    // At a sub-unit DPR two distinct widget sizes can round up to the same texture dimensions.
    const QSize logicalSize = source->size();
    const bool compatibleTarget = d->context == context && d->texture && d->dpr == devicePixelRatio;
    const bool sameSurface = compatibleTarget && d->logicalSize == logicalSize;
    const quint64 upperBytes = sameSurface ? d->bytes : estimatedBytes(logicalSize, devicePixelRatio);
    if (!upperBytes || upperBytes > maximumBytes) {
        release();
        return false;
    }
    if (sameSurface && d->revision == Access::revision(source) && isActive())
        return true;
    auto* gl = context->functions();
    TargetScope targetScope(context);
    const QSize pixels(qCeil(logicalSize.width() * devicePixelRatio), qCeil(logicalSize.height() * devicePixelRatio));

    if (!compatibleTarget || d->texture->size() != pixels || d->bytes > maximumBytes) {
        QPointer<ParticleLayer> guard(this);
        release();
        if (!guard || !source || QOpenGLContext::currentContext() != context || !Access::isInViewport(source)
            || source->size() != logicalSize || !source->isGpuAccelerationEnabled() || d->context)
            return false;
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        format.setInternalTextureFormat(GL_RGBA8);
        format.setSamples(actualPaintSamples(context));
        auto paintTarget = std::make_unique<QOpenGLFramebufferObject>(pixels, format);
        QOpenGLFramebufferObjectFormat textureFormat;
        textureFormat.setInternalTextureFormat(GL_RGBA8);
        auto texture = std::make_unique<QOpenGLFramebufferObject>(pixels, textureFormat);
        if (!paintTarget->isValid() || !texture->isValid() || gl->glGetError() != GL_NO_ERROR)
            return false;
        const quint64 allocated = quint64(pixels.width()) * quint64(pixels.height())
            * quint64(qMax(1, paintTarget->format().samples()) * 12 + 4);
        if (allocated > maximumBytes)
            return false;
        gl->glBindTexture(GL_TEXTURE_2D, texture->texture());
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        gl->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl->glBindTexture(GL_TEXTURE_2D, 0);
        d->paintTarget = std::move(paintTarget);
        d->texture = std::move(texture);
        d->context = context;
        d->dpr = devicePixelRatio;
        d->bytes = allocated;
        d->contextDestroyed = connect(context, &QOpenGLContext::aboutToBeDestroyed, this, [this] { release(); });
    }

    const quint64 revision = Access::revision(source);
    d->paintTarget->bind();
    gl->glViewport(0, 0, pixels.width(), pixels.height());
    gl->glDisable(GL_SCISSOR_TEST);
    gl->glColorMask(true, true, true, true);
    gl->glStencilMask(0xFFFFFFFF);
    gl->glClearColor(0, 0, 0, 0);
    gl->glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    QOpenGLPaintDevice device(pixels);
    fluentSetRenderTargetDevicePixelRatio(device, devicePixelRatio);
    QPainter painter(&device);
    fluentApplyRenderTargetScale(painter, devicePixelRatio);
    if (!painter.isActive()) {
        release();
        return false;
    }
    painter.save();
    Access::paintIsolated(source, painter);
    painter.restore();
    painter.end();
    gl->glDisable(GL_SCISSOR_TEST);
    QOpenGLFramebufferObject::blitFramebuffer(d->texture.get(), d->paintTarget.get());
    if (gl->glGetError() != GL_NO_ERROR) {
        release();
        return false;
    }
    const bool active = isActive();
    if (!Access::claim(source, this, [this] { emit frameRequested(); })) {
        release();
        return false;
    }
    d->revision = revision;
    d->logicalSize = logicalSize;
    d->active = true;
    ++d->frames;
    if (!active)
        emit activeChanged(true);
    return true;
}

unsigned int ParticleLayer::textureId() const
{
    return d->texture ? d->texture->texture() : 0;
}

QSize ParticleLayer::textureSize() const
{
    return d->texture ? d->texture->size() : QSize();
}

quint64 ParticleLayer::allocatedBytes() const
{
    return d->bytes;
}

quint64 ParticleLayer::renderedFrameCount() const
{
    return d->frames;
}

void ParticleLayer::release()
{
    const bool active = d->active;
    d->active = false;
    Access::release(backdrop(), this);
    disconnect(d->contextDestroyed);
    d->texture.reset();
    d->paintTarget.reset();
    d->context.clear();
    d->revision = 0;
    d->bytes = 0;
    d->dpr = 0;
    d->logicalSize = {};
    if (active)
        emit activeChanged(false);
}

bool ParticleLayer::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == d->backdrop && (event->type() == QEvent::Hide || event->type() == QEvent::ParentChange)) {
        const QPointer<ParticleLayer> guard(this);
        const QPointer<QObject> receiver(watched);
        release();
        if (!guard || !receiver)
            return true;
    }
    return QObject::eventFilter(watched, event);
}

} // namespace fluent::spatial
