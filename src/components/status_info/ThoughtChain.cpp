#include "ThoughtChain.h"

#include "ProgressRing.h"
#include "compatibility/AccessibilityCompat.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/private/MotionPolicy_p.h"
#include "components/foundation/private/SurfacePainter_p.h"
#include "components/layout/DisclosureMotion_p.h"
#include "components/layout/Divider.h"
#include "components/textfields/CodeBlock.h"
#include "components/textfields/Label.h"
#include "components/textfields/MarkdownView.h"
#include "design/Typography.h"

#include <QAbstractButton>
#include <QApplication>
#include <QEvent>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>
#include <functional>
#include <limits>
#include <utility>

namespace fluent::status_info {

ThoughtStep::ThoughtStep(const QString& titleValue,
    ThoughtChain::StepStatus statusValue,
    const QString& descriptionValue)
    : title(titleValue), description(descriptionValue), status(statusValue)
{}

bool ThoughtStep::operator==(const ThoughtStep& other) const
{
    return id == other.id && title == other.title && description == other.description && detail == other.detail
        && badgeText == other.badgeText && code == other.code && codeLanguage == other.codeLanguage
        && status == other.status && durationMs == other.durationMs && expanded == other.expanded
        && detailMarkdown == other.detailMarkdown;
}

namespace {

qreal relativeLuminance(const QColor& color)
{
    auto channel = [](qreal c) -> qreal { return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
    return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) + 0.0722 * channel(color.blueF());
}

QColor contrastInkOn(const QColor& background)
{
    return relativeLuminance(background) > 0.42 ? QColor(QStringLiteral("#141414")) : QColor(Qt::white);
}

QColor blendOpaque(const QColor& base, const QColor& overlay, qreal factor)
{
    const qreal t = qBound<qreal>(0.0, factor, 1.0);
    return QColor(qRound(base.red() * (1.0 - t) + overlay.red() * t),
        qRound(base.green() * (1.0 - t) + overlay.green() * t), qRound(base.blue() * (1.0 - t) + overlay.blue() * t));
}

QString statusLabelText(ThoughtChain::StepStatus status)
{
    switch (status) {
    case ThoughtChain::StepStatus::Pending:
        return QStringLiteral("Pending");
    case ThoughtChain::StepStatus::Running:
        return QStringLiteral("Running");
    case ThoughtChain::StepStatus::Completed:
        return QStringLiteral("Completed");
    case ThoughtChain::StepStatus::Warning:
        return QStringLiteral("Warning");
    case ThoughtChain::StepStatus::Error:
        return QStringLiteral("Error");
    case ThoughtChain::StepStatus::Skipped:
        return QStringLiteral("Skipped");
    }
    return QStringLiteral("Pending");
}

void paintStatusBadgeIcon(QPainter& painter,
    const QRectF& bounds,
    ThoughtChain::StepStatus status,
    const FluentElement::Colors& colors,
    bool highContrast)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QPointF center = bounds.center();
    const qreal radius = qMin(bounds.width(), bounds.height()) * 0.5 - 1.0;

    switch (status) {
    case ThoughtChain::StepStatus::Completed: {
        const QColor fill = colors.systemSuccess;
        const QColor ink = contrastInkOn(fill);
        painter.setPen(highContrast ? QPen(colors.strokeStrong, 1.0) : QPen(Qt::NoPen));
        painter.setBrush(fill);
        painter.drawEllipse(center, radius, radius);
        QPainterPath check;
        check.moveTo(center.x() - radius * 0.44, center.y() + radius * 0.04);
        check.lineTo(center.x() - radius * 0.10, center.y() + radius * 0.36);
        check.lineTo(center.x() + radius * 0.46, center.y() - radius * 0.34);
        painter.setPen(QPen(ink, 1.75, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(check);
        break;
    }
    case ThoughtChain::StepStatus::Warning: {
        const QColor fill = colors.systemCaution;
        const QColor ink = contrastInkOn(fill);
        painter.setPen(highContrast ? QPen(colors.strokeStrong, 1.0) : QPen(Qt::NoPen));
        painter.setBrush(fill);
        painter.drawEllipse(center, radius, radius);
        painter.setPen(QPen(ink, 1.75, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(center.x(), center.y() - radius * 0.42),
            QPointF(center.x(), center.y() + radius * 0.12));
        painter.setBrush(ink);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPointF(center.x(), center.y() + radius * 0.42), 1.05, 1.05);
        break;
    }
    case ThoughtChain::StepStatus::Error: {
        const QColor fill = colors.systemCritical;
        const QColor ink = contrastInkOn(fill);
        painter.setPen(highContrast ? QPen(colors.strokeStrong, 1.0) : QPen(Qt::NoPen));
        painter.setBrush(fill);
        painter.drawEllipse(center, radius, radius);
        const qreal d = radius * 0.36;
        painter.setPen(QPen(ink, 1.7, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(center.x() - d, center.y() - d), QPointF(center.x() + d, center.y() + d));
        painter.drawLine(QPointF(center.x() + d, center.y() - d), QPointF(center.x() - d, center.y() + d));
        break;
    }
    case ThoughtChain::StepStatus::Skipped: {
        painter.setPen(QPen(highContrast ? colors.strokeStrong : colors.strokeDefault, 1.25));
        painter.setBrush(colors.controlSecondary);
        painter.drawEllipse(center, radius, radius);
        painter.setPen(QPen(colors.textSecondary, 1.6, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(center.x() - radius * 0.38, center.y()),
            QPointF(center.x() + radius * 0.38, center.y()));
        break;
    }
    case ThoughtChain::StepStatus::Running: {
        painter.setPen(QPen(colors.accentDefault, 1.6));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(center, radius, radius);
        painter.setBrush(colors.accentDefault);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(center, radius * 0.38, radius * 0.38);
        break;
    }
    case ThoughtChain::StepStatus::Pending:
    default: {
        painter.setPen(QPen(highContrast ? colors.strokeStrong : colors.strokeDefault, 1.4));
        painter.setBrush(colors.bgLayer);
        painter.drawEllipse(center, radius, radius);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors.textTertiary);
        painter.drawEllipse(center, radius * 0.30, radius * 0.30);
        break;
    }
    }
    painter.restore();
}

void paintChevron(QPainter& painter, const QRectF& bounds, qreal progress, const QColor& color)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.translate(bounds.center());
    painter.rotate(90.0 * progress);
    const qreal half = 3.5;
    QPainterPath path;
    path.moveTo(-1.5, -half);
    path.lineTo(2.2, 0);
    path.lineTo(-1.5, half);
    painter.drawPath(path);
    painter.restore();
}

void paintFocusRing(QPainter& painter, const QRectF& rect, qreal radius, const FluentElement::Colors& colors)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(colors.strokeFocusOuter, 2.0));
    painter.drawRoundedRect(rect.adjusted(1.5, 1.5, -1.5, -1.5), radius, radius);
    painter.setPen(QPen(colors.strokeFocusInner, 1.0));
    painter.drawRoundedRect(rect.adjusted(2.5, 2.5, -2.5, -2.5), qMax<qreal>(0.0, radius - 1.0),
        qMax<qreal>(0.0, radius - 1.0));
    painter.restore();
}

class DisclosureButton : public QAbstractButton, public FluentElement {
public:
    explicit DisclosureButton(QWidget* parent) : QAbstractButton(parent)
    {
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
    }

    void takeFocusFrom(const QWidget* child)
    {
        const auto* button = dynamic_cast<const DisclosureButton*>(child);
        const bool keyboard =
            button ? button->m_keyboardFocusVisible : window()->testAttribute(Qt::WA_KeyboardFocusChange);
        setFocus(keyboard ? Qt::TabFocusReason : Qt::OtherFocusReason);
    }

protected:
    bool showsKeyboardFocus() const { return hasFocus() && m_keyboardFocusVisible; }
    bool isHovered() const { return m_hovered; }

    void focusInEvent(QFocusEvent* event) override
    {
        const auto reason = event->reason();
        if (reason != Qt::ActiveWindowFocusReason && reason != Qt::PopupFocusReason) {
            m_keyboardFocusVisible = reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason
                || reason == Qt::ShortcutFocusReason;
        }
        QAbstractButton::focusInEvent(event);
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        m_keyboardFocusVisible = true;
        update();
        QAbstractButton::keyPressEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        m_keyboardFocusVisible = false;
        update();
        QAbstractButton::mousePressEvent(event);
    }

    void enterEvent(FluentEnterEvent* event) override
    {
        m_hovered = true;
        update();
        QAbstractButton::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override
    {
        m_hovered = false;
        update();
        QAbstractButton::leaveEvent(event);
    }

private:
    bool m_keyboardFocusVisible = false;
    bool m_hovered = false;
};

// The child keeps its natural layout while the parent reveals it from the top.
// Only an actively folding section constrains its height.
class DisclosureClip final : public QWidget {
public:
    DisclosureClip(QWidget* content,
        DisclosureButton* header,
        std::function<void(qreal)> rotateChevron,
        QWidget* parent)
        : QWidget(parent), m_content(content), m_header(header), m_rotateChevron(std::move(rotateChevron))
    {
        auto* box = new QVBoxLayout(this);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(0);
        box->setSizeConstraint(QLayout::SetNoConstraint);
        box->addWidget(content, 0, Qt::AlignTop);
        setFixedHeight(0);
        hide();
    }

    void setExpanded(bool expanded, bool animate, const FluentElement::Animation& motion)
    {
        if (expanded == m_open) {
            if (!animate && animating()) {
                m_animation->stop();
                settle();
            }
            return;
        }
        m_open = expanded;
        if (m_animation)
            m_animation->stop();
        if (QWidget* focused = QApplication::focusWidget(); !expanded && isAncestorOf(focused)) {
            const QPointer<DisclosureClip> guard(this);
            m_header->takeFocusFrom(focused);
            if (!guard || m_open != expanded)
                return;
        }
        setAttribute(Qt::WA_TransparentForMouseEvents, !expanded);
        if (!animate || !m_header->isVisible() || !MotionPolicy::instance().shouldAnimate(true)
            || (m_header->visibleRegion().isEmpty() && visibleRegion().isEmpty())) {
            settle();
            return;
        }

        if (!m_animation) {
            m_animation = new QVariantAnimation(this);
            connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
                applyProgress(value.toReal());
            });
            connect(m_animation, &QVariantAnimation::finished, this, &DisclosureClip::settle);
        }
        setFixedHeight(isHidden() ? 0 : height());
        show();
        // The header already spans this column before a newly shown clip receives its first resize.
        measureContent(m_header->width());
        applyProgress(m_progress);
        const qreal target = expanded ? 1.0 : 0.0;
        const int duration = layout::detail::disclosureDuration(motion, m_contentHeight, qAbs(target - m_progress));
        {
            const QSignalBlocker block(m_animation);
            m_animation->setStartValue(m_progress);
            m_animation->setEndValue(target);
            m_animation->setEasingCurve(motion.standard);
            m_animation->setCurrentTime(0);
        }
        fluent::detail::startMotionTransition(m_animation, duration);
    }

    bool isExpanded() const { return m_open; }

    QSize sizeHint() const override
    {
        if (minimumHeight() == maximumHeight())
            return QSize(m_header->width(), minimumHeight());
        return m_content->sizeHint() + QSize(0, contentsMargins().top());
    }

    QSize minimumSizeHint() const override
    {
        if (minimumHeight() == maximumHeight())
            return QSize(0, minimumHeight());
        return m_content->minimumSizeHint() + QSize(0, contentsMargins().top());
    }

    bool hasHeightForWidth() const override
    {
        return minimumHeight() != maximumHeight() && m_content->hasHeightForWidth();
    }

    int heightForWidth(int width) const override
    {
        return hasHeightForWidth() ? m_content->heightForWidth(width) + contentsMargins().top() : sizeHint().height();
    }

protected:
    bool event(QEvent* event) override
    {
        const bool handled = QWidget::event(event);
        if (event->type() == QEvent::LayoutRequest && animating() && measureContent(contentsRect().width()))
            applyProgress(m_progress);
        return handled;
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        if (event->size().width() != event->oldSize().width() && animating() && measureContent(contentsRect().width()))
            applyProgress(m_progress);
    }

private:
    bool animating() const { return m_animation && m_animation->state() == QAbstractAnimation::Running; }

    bool measureContent(int width)
    {
        const int w = qMax(1, width);
        const int height =
            m_content->hasHeightForWidth() ? m_content->heightForWidth(w) : m_content->sizeHint().height();
        const int natural = qMax(0, height);
        if (m_content->minimumHeight() != natural)
            m_content->setMinimumHeight(natural);
        const int total = natural + contentsMargins().top();
        if (total == m_contentHeight)
            return false;
        m_contentHeight = total;
        return true;
    }

    void applyProgress(qreal progress)
    {
        m_progress = progress;
        setFixedHeight(qRound(m_contentHeight * progress));
        m_rotateChevron(progress);
        invalidateParentGeometry();
    }

    void invalidateParentGeometry()
    {
        // Clear nested height-for-width caches in the same frame. Qt can still
        // lay out the chain once when several steps move together.
        for (QWidget* p = parentWidget(); p; p = p->parentWidget()) {
            p->updateGeometry();
            if (qobject_cast<ThoughtChain*>(p))
                break;
        }
    }

    void settle()
    {
        m_progress = m_open ? 1.0 : 0.0;
        setVisible(m_open);
        m_content->setMinimumHeight(0);
        setMinimumHeight(0);
        setMaximumHeight(m_open ? QWIDGETSIZE_MAX : 0);
        m_rotateChevron(m_progress);
        updateGeometry();
        invalidateParentGeometry();
    }

    QWidget* m_content;
    DisclosureButton* m_header;
    std::function<void(qreal)> m_rotateChevron;
    QVariantAnimation* m_animation = nullptr;
    int m_contentHeight = 0;
    qreal m_progress = 0.0;
    bool m_open = false;
};

class SummaryPillLabel final : public QWidget, public FluentElement {
public:
    explicit SummaryPillLabel(QWidget* parent = nullptr) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(8, 2, 8, 2);
        layout->setSpacing(0);
        m_label = new textfields::Label(this);
        m_label->setFluentTypography(Typography::FontRole::Caption);
        m_label->setTextColorRole(textfields::Label::TextColorRole::Secondary);
        m_label->setWordWrap(false);
        layout->addWidget(m_label);
    }

    void setPillText(const QString& text)
    {
        if (m_label->text() == text)
            return;
        m_label->setText(text);
        setVisible(!text.isEmpty());
        updateGeometry();
        update();
    }

    QString pillText() const { return m_label ? m_label->text() : QString(); }

    void setTone(ThoughtChain::StepStatus tone)
    {
        m_tone = tone;
        applyStyle();
    }

    void onThemeUpdated() override { applyStyle(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (!isVisible() || m_label->text().isEmpty())
            return;
        const auto& colors = themeColorsRef();
        const bool isDark = currentTheme() == FluentElement::Dark;
        QColor fill = colors.controlSecondary;
        QColor border = colors.strokeCard;
        switch (m_tone) {
        case ThoughtChain::StepStatus::Running:
            fill = blendOpaque(colors.bgLayer, colors.accentDefault, isDark ? 0.22 : 0.12);
            border = blendOpaque(colors.bgLayer, colors.accentDefault, 0.42);
            break;
        case ThoughtChain::StepStatus::Completed:
            fill = colors.systemSuccessBg;
            border = blendOpaque(colors.bgLayer, colors.systemSuccess, 0.42);
            break;
        case ThoughtChain::StepStatus::Warning:
            fill = colors.systemCautionBg;
            border = blendOpaque(colors.bgLayer, colors.systemCaution, 0.42);
            break;
        case ThoughtChain::StepStatus::Error:
            fill = colors.systemCriticalBg;
            border = blendOpaque(colors.bgLayer, colors.systemCritical, 0.42);
            break;
        case ThoughtChain::StepStatus::Pending:
        case ThoughtChain::StepStatus::Skipped:
        default:
            break;
        }
        painting::RoundedSurfacePaint surface;
        surface.fill = fill;
        surface.border = currentTheme() == FluentElement::HighContrast ? colors.strokeStrong : border;
        surface.radius = qMax<qreal>(4.0, (height() - 1.0) * 0.5);
        QPainter painter(this);
        painting::paintRoundedSurface(painter, QRectF(rect()), surface);
    }

private:
    void applyStyle()
    {
        if (!m_label)
            return;
        switch (m_tone) {
        case ThoughtChain::StepStatus::Running:
            m_label->setTextColorRole(textfields::Label::TextColorRole::Accent);
            break;
        case ThoughtChain::StepStatus::Error:
            m_label->setTextColorRole(textfields::Label::TextColorRole::Critical);
            break;
        default:
            m_label->setTextColorRole(textfields::Label::TextColorRole::Secondary);
            break;
        }
        m_label->onThemeUpdated();
        update();
    }

    textfields::Label* m_label = nullptr;
    ThoughtChain::StepStatus m_tone = ThoughtChain::StepStatus::Pending;
};

class ChainHeaderButton final : public DisclosureButton {
public:
    explicit ChainHeaderButton(QWidget* parent = nullptr) : DisclosureButton(parent)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        m_layout = new QHBoxLayout(this);
        m_layout->setContentsMargins(12, 9, 12, 9);
        m_layout->setSpacing(8);

        m_iconHost = new QWidget(this);
        m_iconHost->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_iconHost->setFixedSize(18, 18);
        auto* iconLayout = new QHBoxLayout(m_iconHost);
        iconLayout->setContentsMargins(1, 1, 1, 1);
        iconLayout->setSpacing(0);
        m_ring = new ProgressRing(m_iconHost);
        m_ring->setRingSize(ProgressRing::ProgressRingSize::Small);
        m_ring->setStrokeWidth(2.0);
        m_ring->setIsIndeterminate(true);
        m_ring->setIsActive(false);
        m_ring->setBackgroundVisible(true);
        m_ring->hide();
        iconLayout->addWidget(m_ring);
        m_layout->addWidget(m_iconHost, 0, Qt::AlignVCenter);

        m_titleLabel = new textfields::Label(this);
        m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_titleLabel->setFluentTypography(Typography::FontRole::BodyStrong);
        m_titleLabel->setTextColorRole(textfields::Label::TextColorRole::Primary);
        m_titleLabel->setTextElideMode(Qt::ElideRight);
        m_titleLabel->setMinimumWidth(0);
        m_layout->addWidget(m_titleLabel, 1);

        m_pill = new SummaryPillLabel(this);
        m_layout->addWidget(m_pill, 0, Qt::AlignVCenter);

        m_chevronSpacer = new QWidget(this);
        m_chevronSpacer->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_chevronSpacer->setFixedSize(16, 16);
        m_layout->addWidget(m_chevronSpacer, 0, Qt::AlignVCenter);
    }

    void setRevealProgress(qreal progress)
    {
        m_reveal = progress;
        update();
    }

    void updateHeader(const QString& title,
        const QString& summaryText,
        ThoughtChain::StepStatus aggregateStatus,
        bool running,
        bool collapsible,
        bool compact)
    {
        m_status = aggregateStatus;
        m_running = running;
        m_collapsible = collapsible;
        m_compact = compact;

        const int vPad = compact ? 6 : 9;
        const int hPad = compact ? 10 : 12;
        setMinimumHeight(compact ? 38 : 44);
        m_layout->setContentsMargins(hPad, vPad, hPad, vPad);

        m_titleLabel->setText(title);
        m_pill->setPillText(summaryText);
        m_pill->setTone(aggregateStatus);

        m_ring->setVisible(running);
        m_ring->setIsActive(running);
        m_chevronSpacer->setVisible(collapsible);
        setCursor(collapsible ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }

    void onThemeUpdated() override
    {
        m_titleLabel->onThemeUpdated();
        m_pill->onThemeUpdated();
        m_ring->onThemeUpdated();
        update();
    }

    QSize sizeHint() const override
    {
        const QSize hint = QAbstractButton::sizeHint();
        return QSize(qMax(160, hint.width()), qMax(m_compact ? 34 : 40, hint.height()));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = themeColorsRef();
        QPainter painter(this);

        if (m_collapsible && (isDown() || isHovered())) {
            painting::RoundedSurfacePaint surface;
            surface.fill = isDown() ? colors.subtleTertiary : colors.subtleSecondary;
            surface.radius = themeRadius().control;
            painting::paintRoundedSurface(painter, QRectF(rect()).adjusted(3, 3, -3, -3), surface);
        }

        if (!m_running && m_iconHost->isVisible()) {
            const QRectF iconRect(m_iconHost->geometry());
            if (m_status == ThoughtChain::StepStatus::Pending) {
                painter.save();
                painter.setRenderHint(QPainter::Antialiasing, true);
                const QPointF c = iconRect.center();
                const qreal r = 6.5;
                painter.setPen(QPen(colors.textAccentPrimary, 1.5));
                painter.setBrush(blendOpaque(colors.bgLayer, colors.accentDefault, 0.14));
                painter.drawEllipse(c, r, r);
                painter.setBrush(colors.textAccentPrimary);
                painter.setPen(Qt::NoPen);
                painter.drawEllipse(c, 2.2, 2.2);
                painter.restore();
            } else {
                paintStatusBadgeIcon(painter, iconRect, m_status, colors,
                    currentTheme() == FluentElement::HighContrast);
            }
        }

        if (m_collapsible && m_chevronSpacer->isVisible()) {
            paintChevron(painter, QRectF(m_chevronSpacer->geometry()), m_reveal, colors.textSecondary);
        }

        if (showsKeyboardFocus())
            paintFocusRing(painter, QRectF(rect()).adjusted(2, 2, -2, -2), themeRadius().control, colors);
    }

private:
    QHBoxLayout* m_layout = nullptr;
    QWidget* m_iconHost = nullptr;
    ProgressRing* m_ring = nullptr;
    textfields::Label* m_titleLabel = nullptr;
    SummaryPillLabel* m_pill = nullptr;
    QWidget* m_chevronSpacer = nullptr;

    ThoughtChain::StepStatus m_status = ThoughtChain::StepStatus::Pending;
    bool m_running = false;
    qreal m_reveal = 1.0;
    bool m_collapsible = true;
    bool m_compact = false;
};

class StepRailWidget final : public QWidget, public FluentElement {
public:
    explicit StepRailWidget(QWidget* parent = nullptr) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setFixedWidth(22);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

        m_ring = new ProgressRing(this);
        m_ring->setRingSize(ProgressRing::ProgressRingSize::Small);
        m_ring->setStrokeWidth(2.0);
        m_ring->setIsIndeterminate(true);
        m_ring->setIsActive(false);
        m_ring->setBackgroundVisible(true);
        m_ring->hide();
    }

    void configure(ThoughtChain::StepStatus status, bool showTop, bool showBottom, int centerY)
    {
        m_status = status;
        m_showTop = showTop;
        m_showBottom = showBottom;
        m_centerY = centerY;

        const bool isRunning = status == ThoughtChain::StepStatus::Running;
        m_ring->setVisible(isRunning);
        m_ring->setIsActive(isRunning);
        positionRing();
        update();
    }

    void onThemeUpdated() override
    {
        if (m_ring)
            m_ring->onThemeUpdated();
        update();
    }

    QSize sizeHint() const override { return QSize(22, 24); }
    QSize minimumSizeHint() const override { return QSize(22, 22); }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        positionRing();
    }

    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = themeColorsRef();
        const bool highContrast = currentTheme() == FluentElement::HighContrast;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const qreal cx = width() * 0.5;
        const qreal cy = qMax<qreal>(11.0, qMin<qreal>(height() - 11.0, m_centerY));
        const qreal nodeRadius = 8.0;
        const qreal gap = 3.0;
        const QColor railColor = highContrast ? colors.strokeStrong : colors.strokeDivider;

        if (m_showTop && (cy - nodeRadius - gap) > 0.0) {
            painter.setPen(QPen(railColor, 1.5, Qt::SolidLine, Qt::FlatCap));
            painter.drawLine(QPointF(cx, 0.0), QPointF(cx, cy - nodeRadius - gap));
        }
        if (m_showBottom && (cy + nodeRadius + gap) < height()) {
            painter.setPen(QPen(railColor, 1.5, Qt::SolidLine, Qt::FlatCap));
            painter.drawLine(QPointF(cx, cy + nodeRadius + gap), QPointF(cx, height()));
        }

        if (m_status != ThoughtChain::StepStatus::Running) {
            const QRectF iconRect(cx - 9.0, cy - 9.0, 18.0, 18.0);
            paintStatusBadgeIcon(painter, iconRect, m_status, colors, highContrast);
        }
    }

private:
    void positionRing()
    {
        if (!m_ring)
            return;
        const int cx = width() / 2;
        const int cy = qBound(10, m_centerY, qMax(10, height() - 10));
        m_ring->setGeometry(cx - 8, cy - 8, 16, 16);
    }

    ProgressRing* m_ring = nullptr;
    ThoughtChain::StepStatus m_status = ThoughtChain::StepStatus::Pending;
    bool m_showTop = false;
    bool m_showBottom = false;
    int m_centerY = 12;
};

class StepRowButton final : public DisclosureButton {
public:
    explicit StepRowButton(QWidget* parent = nullptr) : DisclosureButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);

        m_layout = new QHBoxLayout(this);
        m_layout->setContentsMargins(6, 4, 6, 4);
        m_layout->setSpacing(6);

        m_badge = new SummaryPillLabel(this);
        m_badge->hide();
        m_layout->addWidget(m_badge, 0, Qt::AlignVCenter);

        m_titleLabel = new textfields::Label(this);
        m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_titleLabel->setFluentTypography(Typography::FontRole::Body);
        m_titleLabel->setTextColorRole(textfields::Label::TextColorRole::Primary);
        m_titleLabel->setWordWrap(true);
        m_titleLabel->setMinimumWidth(0);
        m_titleLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        m_layout->addWidget(m_titleLabel, 1);

        m_durationLabel = new textfields::Label(this);
        m_durationLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_durationLabel->setFluentTypography(Typography::FontRole::Caption);
        m_durationLabel->setTextColorRole(textfields::Label::TextColorRole::Tertiary);
        m_durationLabel->setWordWrap(false);
        m_durationLabel->hide();
        m_layout->addWidget(m_durationLabel, 0, Qt::AlignVCenter);

        m_chevronSpacer = new QWidget(this);
        m_chevronSpacer->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_chevronSpacer->setFixedSize(14, 14);
        m_chevronSpacer->hide();
        m_layout->addWidget(m_chevronSpacer, 0, Qt::AlignVCenter);
    }

    void setRevealProgress(qreal progress)
    {
        m_reveal = progress;
        update();
    }

    void updateContent(const ThoughtStep& step, bool compact)
    {
        m_compact = compact;
        m_expandable = step.hasExpandableContent();

        const int vPad = compact ? 2 : 4;
        m_layout->setContentsMargins(6, vPad, 6, vPad);

        m_badge->setPillText(step.badgeText);
        m_badge->setTone(step.status);

        m_titleLabel->setText(step.title);
        m_titleLabel->setFluentTypography(step.status == ThoughtChain::StepStatus::Running
                ? Typography::FontRole::BodyStrong
                : Typography::FontRole::Body);
        m_titleLabel->setTextColorRole(step.status == ThoughtChain::StepStatus::Skipped
                ? textfields::Label::TextColorRole::Secondary
                : textfields::Label::TextColorRole::Primary);

        const QString dur = ThoughtChain::formatDuration(step.durationMs);
        m_durationLabel->setText(dur);
        m_durationLabel->setVisible(!dur.isEmpty());

        m_chevronSpacer->setVisible(m_expandable);
        update();
    }

    void onThemeUpdated() override
    {
        m_badge->onThemeUpdated();
        m_titleLabel->onThemeUpdated();
        m_durationLabel->onThemeUpdated();
        update();
    }

    bool hasHeightForWidth() const override { return true; }

    int heightForWidth(int width) const override
    {
        return m_layout ? m_layout->heightForWidth(qMax(1, width)) : QAbstractButton::heightForWidth(width);
    }

    QSize sizeHint() const override
    {
        const QSize hint = m_layout ? m_layout->sizeHint() : QAbstractButton::sizeHint();
        return QSize(qMax(120, hint.width()), qMax(m_compact ? 24 : 28, hint.height()));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = themeColorsRef();
        QPainter painter(this);

        if (isDown() || isHovered()) {
            painting::RoundedSurfacePaint surface;
            surface.fill = isDown() ? colors.subtleTertiary : colors.subtleSecondary;
            surface.radius = themeRadius().control;
            painting::paintRoundedSurface(painter, QRectF(rect()), surface);
        }

        if (m_expandable && m_chevronSpacer->isVisible())
            paintChevron(painter, QRectF(m_chevronSpacer->geometry()), m_reveal, colors.textSecondary);

        if (showsKeyboardFocus())
            paintFocusRing(painter, QRectF(rect()), themeRadius().control, colors);
    }

private:
    QHBoxLayout* m_layout = nullptr;
    SummaryPillLabel* m_badge = nullptr;
    textfields::Label* m_titleLabel = nullptr;
    textfields::Label* m_durationLabel = nullptr;
    QWidget* m_chevronSpacer = nullptr;

    bool m_compact = false;
    bool m_expandable = false;
    qreal m_reveal = 0.0;
};

class StepDetailSurface final : public QWidget, public FluentElement {
public:
    StepDetailSurface(QWidget* parent,
        std::function<void(const QUrl&)> onLink,
        std::function<void(const QString&, const QString&)> onCodeCopied)
        : QWidget(parent), m_onLink(std::move(onLink)), m_onCodeCopied(std::move(onCodeCopied))
    {
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        m_layout = new QVBoxLayout(this);
        m_layout->setContentsMargins(10, 8, 10, 8);
        m_layout->setSpacing(8);
    }

    void setStepContent(const ThoughtStep& step, bool compact, const QString& chunk)
    {
        const int pad = compact ? 8 : 10;
        m_layout->setContentsMargins(pad, pad - 2, pad, pad - 2);
        m_layout->setSpacing(compact ? 6 : 8);

        if (step.detail.isEmpty()) {
            if (m_plainLabel)
                m_plainLabel->hide();
            if (m_markdownView)
                m_markdownView->hide();
        } else if (step.detailMarkdown) {
            if (m_plainLabel)
                m_plainLabel->hide();
            const bool canAppend = !chunk.isEmpty() && m_markdownView && !m_markdownView->isHidden();
            ensureMarkdownView();
            m_markdownView->show();
            m_markdownView->setStreaming(step.status == ThoughtChain::StepStatus::Running);
            if (canAppend)
                m_markdownView->appendMarkdownChunk(chunk);
            else if (m_markdownView->markdown() != step.detail)
                m_markdownView->setMarkdown(step.detail);
        } else {
            if (m_markdownView)
                m_markdownView->hide();
            ensurePlainLabel();
            m_plainLabel->show();
            if (m_plainLabel->text() != step.detail)
                m_plainLabel->setText(step.detail);
        }

        if (step.code.isEmpty()) {
            if (m_codeBlock)
                m_codeBlock->hide();
        } else {
            ensureCodeBlock();
            m_codeBlock->show();
            const QString lang = step.codeLanguage.isEmpty() ? QStringLiteral("plain") : step.codeLanguage;
            if (m_codeBlock->language() != lang)
                m_codeBlock->setLanguage(lang);
            if (m_codeBlock->code() != step.code)
                m_codeBlock->setCode(step.code);
        }

        updateGeometry();
        update();
    }

    void onThemeUpdated() override
    {
        if (m_plainLabel)
            m_plainLabel->onThemeUpdated();
        if (m_markdownView)
            m_markdownView->onThemeUpdated();
        if (m_codeBlock)
            m_codeBlock->onThemeUpdated();
        update();
    }

    bool hasHeightForWidth() const override { return true; }

    int heightForWidth(int width) const override
    {
        return m_layout ? m_layout->totalHeightForWidth(qMax(1, width)) : QWidget::heightForWidth(width);
    }

    QSize sizeHint() const override
    {
        const int w = width() > 0 ? width() : 320;
        return QSize(320, qMax(24, heightForWidth(w)));
    }

    QSize minimumSizeHint() const override
    {
        const int w = width() > 0 ? width() : 320;
        return QSize(160, qMax(24, heightForWidth(w)));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = themeColorsRef();
        painting::RoundedSurfacePaint surface;
        surface.fill = colors.bgLayerAlt;
        surface.border = currentTheme() == FluentElement::HighContrast ? colors.strokeStrong : colors.strokeCard;
        surface.radius = 6.0;
        QPainter painter(this);
        painting::paintRoundedSurface(painter, QRectF(rect()), surface);
    }

private:
    void ensurePlainLabel()
    {
        if (m_plainLabel)
            return;
        m_plainLabel = new textfields::Label(this);
        m_plainLabel->setFluentTypography(Typography::FontRole::Caption);
        m_plainLabel->setTextColorRole(textfields::Label::TextColorRole::Secondary);
        m_plainLabel->setWordWrap(true);
        m_plainLabel->setMinimumWidth(0);
        m_plainLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        const int insertIdx = m_codeBlock ? qMax(0, m_layout->indexOf(m_codeBlock)) : m_layout->count();
        m_layout->insertWidget(insertIdx, m_plainLabel);
    }

    void ensureMarkdownView()
    {
        if (m_markdownView)
            return;
        m_markdownView = new textfields::MarkdownView(this);
        m_markdownView->setFrameVisible(false);
        m_markdownView->setScrollable(false);
        m_markdownView->setCodeBlockMaxVisibleLines(8);
        m_markdownView->setMinimumWidth(0);
        connect(m_markdownView, &textfields::MarkdownView::linkActivated, this, [this](const QUrl& url) {
            if (m_onLink)
                m_onLink(url);
        });
        connect(m_markdownView, &textfields::MarkdownView::codeCopied, this,
            [this](const QString& language, const QString& code) {
                if (m_onCodeCopied)
                    m_onCodeCopied(language, code);
            });
        const int insertIdx = m_codeBlock ? qMax(0, m_layout->indexOf(m_codeBlock)) : m_layout->count();
        m_layout->insertWidget(insertIdx, m_markdownView);
    }

    void ensureCodeBlock()
    {
        if (m_codeBlock)
            return;
        m_codeBlock = new textfields::CodeBlock(this);
        m_codeBlock->setMaxVisibleLines(8);
        m_codeBlock->setMinimumWidth(0);
        connect(m_codeBlock, &textfields::CodeBlock::copyFinished, this, [this](bool ok) {
            if (ok && m_onCodeCopied && m_codeBlock)
                m_onCodeCopied(m_codeBlock->language(), m_codeBlock->code());
        });
        m_layout->addWidget(m_codeBlock);
    }

    QVBoxLayout* m_layout = nullptr;
    textfields::Label* m_plainLabel = nullptr;
    textfields::MarkdownView* m_markdownView = nullptr;
    textfields::CodeBlock* m_codeBlock = nullptr;
    std::function<void(const QUrl&)> m_onLink;
    std::function<void(const QString&, const QString&)> m_onCodeCopied;
};

class ThoughtStepRow final : public QWidget, public FluentElement {
public:
    explicit ThoughtStepRow(ThoughtChain* owner, QWidget* parent = nullptr) : QWidget(parent), m_owner(owner)
    {
        QSizePolicy rowPolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        rowPolicy.setHeightForWidth(true);
        setSizePolicy(rowPolicy);
        m_rootLayout = new QHBoxLayout(this);
        m_rootLayout->setContentsMargins(0, 0, 0, 0);
        m_rootLayout->setSpacing(6);

        m_rail = new StepRailWidget(this);
        m_rootLayout->addWidget(m_rail);

        auto* contentCol = new QWidget(this);
        contentCol->setSizePolicy(rowPolicy);
        m_contentLayout = new QVBoxLayout(contentCol);
        m_contentLayout->setContentsMargins(0, 0, 0, 8);
        m_contentLayout->setSpacing(0);

        m_button = new StepRowButton(contentCol);
        connect(m_button, &QAbstractButton::clicked, this, [this]() {
            if (!m_owner || m_index < 0)
                return;
            const QPointer<ThoughtStepRow> guard(this);
            const int index = m_index;
            const ThoughtStep clicked = m_owner->stepAt(index);
            emit m_owner->stepClicked(index);
            if (guard && m_owner && m_index == index && m_hasExpandable && m_owner->stepAt(index) == clicked)
                m_owner->setStepExpanded(index, !m_expanded);
        });
        m_contentLayout->addWidget(m_button);

        m_descriptionLabel = new textfields::Label(contentCol);
        m_descriptionLabel->setFluentTypography(Typography::FontRole::Caption);
        m_descriptionLabel->setTextColorRole(textfields::Label::TextColorRole::Secondary);
        m_descriptionLabel->setWordWrap(true);
        m_descriptionLabel->setMinimumWidth(0);
        m_descriptionLabel->hide();
        m_contentLayout->addWidget(m_descriptionLabel);

        m_rootLayout->addWidget(contentCol, 1);
    }

    void updateRow(int index,
        const ThoughtStep& step,
        bool isFirst,
        bool isLast,
        bool showLines,
        bool compact,
        const QString& chunk = {})
    {
        const QString& key = step.id.isEmpty() ? step.title : step.id;
        const bool sameStep = m_index == index && m_stepKey == key;
        const bool wasExpanded = m_expanded;
        m_index = index;
        m_stepKey = key;
        m_hasExpandable = step.hasExpandableContent();
        m_expanded = step.expanded;

        m_rail->setVisible(true);
        m_rail->configure(step.status, showLines && !isFirst, showLines && !isLast, compact ? 13 : 15);
        m_button->updateContent(step, compact);

        m_contentLayout->setContentsMargins(0, 0, 0, isLast ? 0 : (compact ? 4 : 8));
        const int gap = compact ? 2 : 4;

        const bool showDescription = !compact && !step.description.isEmpty();
        m_descriptionLabel->setVisible(showDescription);
        if (showDescription) {
            m_descriptionLabel->setText(step.description);
            m_descriptionLabel->setContentsMargins(6, gap, 6, 0);
        }

        const bool showDetail = step.expanded && step.hasExpandableContent();
        if (showDetail) {
            ensureDetail();
            // Show the collapsed clip before constructing rich children. Qt can
            // then lay them out together when the clip acquires its open height.
            m_detailClip->show();
            m_detailSurface->setStepContent(step, compact, sameStep && wasExpanded ? chunk : QString());
        }
        if (m_detailClip) {
            m_detailClip->setContentsMargins(0, gap, 0, 0);
            m_detailClip->setExpanded(showDetail, sameStep && m_hasExpandable, themeAnimation());
        }

        QString accName = step.title.isEmpty() ? QStringLiteral("Step %1").arg(index + 1) : step.title;
        if (!step.badgeText.isEmpty())
            accName = QStringLiteral("[%1] %2").arg(step.badgeText, accName);
        QStringList accParts;
        accParts << statusLabelText(step.status);
        const QString durationText = ThoughtChain::formatDuration(step.durationMs);
        if (!durationText.isEmpty())
            accParts << durationText;
        if (step.hasExpandableContent())
            accParts << (step.expanded ? QStringLiteral("expanded") : QStringLiteral("collapsed"));
        const QString accDesc = accParts.join(QStringLiteral(", "));
        if (m_button->accessibleName() != accName) {
            m_button->setAccessibleName(accName);
            fluentNotifyAccessibleNameChanged(m_button);
        }
        if (m_button->accessibleDescription() != accDesc) {
            m_button->setAccessibleDescription(accDesc);
            fluentNotifyAccessibleDescriptionChanged(m_button);
        }

        updateGeometry();
    }

    void onThemeUpdated() override
    {
        m_rail->onThemeUpdated();
        m_button->onThemeUpdated();
        m_descriptionLabel->onThemeUpdated();
        if (m_detailSurface)
            m_detailSurface->onThemeUpdated();
        update();
    }

    bool hasHeightForWidth() const override { return true; }

    int heightForWidth(int width) const override
    {
        return m_rootLayout ? m_rootLayout->totalHeightForWidth(qMax(1, width)) : QWidget::heightForWidth(width);
    }

    QSize sizeHint() const override
    {
        const int w = width() > 0 ? width() : 360;
        return QSize(360, qMax(24, heightForWidth(w)));
    }

    QSize minimumSizeHint() const override
    {
        const int w = width() > 0 ? width() : 360;
        return QSize(180, qMax(24, heightForWidth(w)));
    }

private:
    void ensureDetail()
    {
        if (m_detailClip)
            return;
        QWidget* column = m_contentLayout->parentWidget();
        m_detailSurface = new StepDetailSurface(
            column,
            [this](const QUrl& url) {
                if (m_owner && m_index >= 0)
                    emit m_owner->stepLinkActivated(m_index, url);
            },
            [this](const QString& language, const QString& code) {
                if (m_owner && m_index >= 0)
                    emit m_owner->stepCodeCopied(m_index, language, code);
            });
        m_detailClip = new DisclosureClip(
            m_detailSurface, m_button, [this](qreal progress) { m_button->setRevealProgress(progress); }, column);
        m_contentLayout->addWidget(m_detailClip);
    }

    QPointer<ThoughtChain> m_owner;
    QString m_stepKey;
    int m_index = -1;
    bool m_hasExpandable = false;
    bool m_expanded = false;

    QHBoxLayout* m_rootLayout = nullptr;
    StepRailWidget* m_rail = nullptr;
    QVBoxLayout* m_contentLayout = nullptr;
    StepRowButton* m_button = nullptr;
    textfields::Label* m_descriptionLabel = nullptr;
    StepDetailSurface* m_detailSurface = nullptr;
    DisclosureClip* m_detailClip = nullptr;
};

} // namespace

struct ThoughtChain::Private {
    QVector<ThoughtStep> steps;
    QVector<ThoughtStepRow*> rows;
    int running = 0;
    int completed = 0;
    int warnings = 0;
    int errors = 0;
    qint64 durationMs = 0;
    bool wasRunning = false;
    int lastStepCount = 0;

    QVBoxLayout* rootLayout = nullptr;
    ChainHeaderButton* headerButton = nullptr;
    layout::Divider* divider = nullptr;
    QWidget* bodyContainer = nullptr;
    DisclosureClip* bodyClip = nullptr;
    QVBoxLayout* bodyLayout = nullptr;

    void account(const ThoughtStep& step, int delta)
    {
        using Status = ThoughtChain::StepStatus;
        running += delta * (step.status == Status::Running);
        completed += delta * (step.status == Status::Completed);
        warnings += delta * (step.status == Status::Warning);
        errors += delta * (step.status == Status::Error);
        durationMs += qint64(delta) * qMax(0, step.durationMs);
    }

    ThoughtChain::StepStatus aggregateStatus() const
    {
        using Status = ThoughtChain::StepStatus;
        if (running)
            return Status::Running;
        if (errors)
            return Status::Error;
        if (warnings)
            return Status::Warning;
        return !steps.isEmpty() && completed == steps.size() ? Status::Completed : Status::Pending;
    }

    QString summaryText(const ThoughtChain* chain) const
    {
        if (!chain->subtitle().isEmpty())
            return chain->subtitle();
        const int total = steps.size();
        if (total == 0)
            return QStringLiteral("No steps");

        const int completed = chain->completedStepCount();
        const bool running = chain->isRunning();
        QString base;
        if (completed == total) {
            base = QStringLiteral("%1 step%2").arg(total).arg(total == 1 ? QString() : QStringLiteral("s"));
        } else if (completed > 0 || running) {
            base = QStringLiteral("%1/%2 steps").arg(completed).arg(total);
        } else {
            base = QStringLiteral("%1 step%2").arg(total).arg(total == 1 ? QString() : QStringLiteral("s"));
        }

        const int totalMs = chain->totalDurationMs();
        if (totalMs > 0)
            base += QString::fromUtf8(" \xC2\xB7 ") + ThoughtChain::formatDuration(totalMs);
        return base;
    }

    void refreshChrome(ThoughtChain* owner, bool animateBody = false)
    {
        const bool hasSteps = !steps.isEmpty();
        const bool showBody = owner->isExpanded() && hasSteps;
        if (divider) {
            divider->setLeadingInset(owner->isCompact() ? 10 : 12);
            divider->setTrailingInset(owner->isCompact() ? 10 : 12);
        }
        if (bodyLayout) {
            const int hPad = owner->isCompact() ? 10 : 12;
            const int topPad = owner->isCompact() ? 8 : 10;
            const int bottomPad = owner->isCompact() ? 10 : 12;
            bodyLayout->setContentsMargins(hPad, topPad, hPad, bottomPad);
            bodyLayout->setSpacing(0);
        }

        const ThoughtChain::StepStatus agg = aggregateStatus();
        const QString summary = summaryText(owner);
        const bool runningNow = owner->isRunning();
        if (headerButton) {
            if (bodyClip->isExpanded() != showBody || !hasSteps)
                bodyClip->setExpanded(showBody, animateBody && hasSteps, owner->themeAnimation());
            if (!hasSteps)
                headerButton->setRevealProgress(owner->isExpanded() ? 1.0 : 0.0);
            headerButton->updateHeader(owner->title(), summary, agg, runningNow, owner->isCollapsible(),
                owner->isCompact());
            const QString hdrName = owner->title().isEmpty() ? QStringLiteral("Thought process") : owner->title();
            const QString hdrDesc = QStringLiteral("%1, %2").arg(summary,
                owner->isExpanded() ? QStringLiteral("expanded") : QStringLiteral("collapsed"));
            if (headerButton->accessibleName() != hdrName) {
                headerButton->setAccessibleName(hdrName);
                fluentNotifyAccessibleNameChanged(headerButton);
            }
            if (headerButton->accessibleDescription() != hdrDesc) {
                headerButton->setAccessibleDescription(hdrDesc);
                fluentNotifyAccessibleDescriptionChanged(headerButton);
            }
        }

        const QString rootName = owner->title().isEmpty() ? QStringLiteral("Thought process") : owner->title();
        const QString rootDesc =
            QStringLiteral("%1, %2 of %3 completed%4")
                .arg(statusLabelText(agg))
                .arg(owner->completedStepCount())
                .arg(steps.size())
                .arg(runningNow ? QStringLiteral(", running") : QString());
        if (owner->accessibleName() != rootName) {
            owner->setAccessibleName(rootName);
            fluentNotifyAccessibleNameChanged(owner);
        }
        if (owner->accessibleDescription() != rootDesc) {
            owner->setAccessibleDescription(rootDesc);
            fluentNotifyAccessibleDescriptionChanged(owner);
        }
    }

    void updateRow(ThoughtChain* owner, int index, const QString& chunk = {})
    {
        rows.at(index)->updateRow(index, steps.at(index), index == 0, index + 1 == steps.size(),
            owner->isConnectorLinesVisible(), owner->isCompact(), chunk);
    }

    void syncRows(ThoughtChain* owner, int first = 0, int last = std::numeric_limits<int>::max())
    {
        while (rows.size() > steps.size()) {
            ThoughtStepRow* row = rows.takeLast();
            if (bodyLayout)
                bodyLayout->removeWidget(row);
            delete row;
        }
        while (rows.size() < steps.size()) {
            auto* row = new ThoughtStepRow(owner, bodyContainer);
            rows.append(row);
            if (bodyLayout)
                bodyLayout->insertWidget(int(rows.size()) - 1, row);
        }
        for (int i = first; i < steps.size() && i <= last; ++i)
            updateRow(owner, i);
        refreshChrome(owner);
        if (bodyContainer)
            bodyContainer->updateGeometry();
        owner->updateGeometry();
    }

    void updateExpandedRows(ThoughtChain* owner, const QVector<int>& changed)
    {
        // Showing a child activates its ancestor layouts synchronously. Measure
        // the list once after a bulk change, rather than once for each detail.
        const bool batch = changed.size() > 1 && bodyLayout->isEnabled();
        if (batch)
            bodyLayout->setEnabled(false);
        for (int index : changed)
            updateRow(owner, index);
        if (batch) {
            bodyLayout->setEnabled(true);
            bodyLayout->invalidate();
        }
        bodyContainer->updateGeometry();
        owner->updateGeometry();
    }

    QVector<int> applyAutoExpandRunning(ThoughtChain* owner)
    {
        QVector<int> expandedIndices;
        if (!owner->isAutoExpandRunning())
            return expandedIndices;
        for (int i = 0; i < steps.size(); ++i) {
            if (steps.at(i).status == ThoughtChain::StepStatus::Running && steps.at(i).hasExpandableContent()
                && !steps.at(i).expanded) {
                steps[i].expanded = true;
                expandedIndices.append(i);
            }
        }
        return expandedIndices;
    }

    void commitMutation(ThoughtChain* owner,
        const QVector<int>& autoExpandedIndices = {},
        int first = 0,
        int last = std::numeric_limits<int>::max())
    {
        const int prevCount = lastStepCount;
        const bool prevRunning = wasRunning;
        const int nextCount = steps.size();
        const bool nextRunning = owner->isRunning();
        lastStepCount = nextCount;
        wasRunning = nextRunning;

        syncRows(owner, first, last);
        const QPointer<ThoughtChain> guard(owner);
        for (int idx : autoExpandedIndices) {
            if (!guard)
                return;
            emit owner->stepExpandedChanged(idx, true);
        }
        if (nextCount != prevCount) {
            if (!guard)
                return;
            emit owner->stepCountChanged(nextCount);
        }
        if (!guard)
            return;
        emit owner->stepsChanged();
        if (nextRunning != prevRunning && guard)
            emit owner->runningChanged(nextRunning);
    }
};

ThoughtChain::ThoughtChain(QWidget* parent) : ThoughtChain(QStringLiteral("Thought process"), parent) {}

ThoughtChain::ThoughtChain(const QString& title, QWidget* parent)
    : QWidget(parent), d(std::make_unique<Private>()), m_title(title)
{
    setObjectName(QStringLiteral("fluentThoughtChain"));
    QSizePolicy chainPolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    chainPolicy.setHeightForWidth(true);
    setSizePolicy(chainPolicy);

    d->rootLayout = new QVBoxLayout(this);
    d->rootLayout->setContentsMargins(0, 0, 0, 0);
    d->rootLayout->setSpacing(0);

    d->headerButton = new ChainHeaderButton(this);
    connect(d->headerButton, &QAbstractButton::clicked, this, [this]() {
        if (m_collapsible)
            toggleExpanded();
    });
    d->rootLayout->addWidget(d->headerButton);

    d->divider = new layout::Divider(this);
    d->divider->hide();
    d->rootLayout->addWidget(d->divider);

    d->bodyContainer = new QWidget(this);
    d->bodyContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    d->bodyLayout = new QVBoxLayout(d->bodyContainer);
    d->bodyLayout->setContentsMargins(12, 10, 12, 12);
    d->bodyLayout->setSpacing(0);
    d->bodyLayout->addStretch(1);
    d->bodyClip = new DisclosureClip(
        d->bodyContainer, d->headerButton,
        [this](qreal progress) {
            d->divider->setVisible(progress > 0.0);
            d->headerButton->setRevealProgress(progress);
        },
        this);
    d->rootLayout->addWidget(d->bodyClip);
    d->rootLayout->addStretch(1);

    d->refreshChrome(this);
    onThemeUpdated();
}

ThoughtChain::~ThoughtChain() = default;

void ThoughtChain::setTitle(const QString& title)
{
    if (m_title == title)
        return;
    m_title = title;
    d->refreshChrome(this);
    updateGeometry();
    emit titleChanged(m_title);
}

void ThoughtChain::setSubtitle(const QString& subtitle)
{
    if (m_subtitle == subtitle)
        return;
    m_subtitle = subtitle;
    d->refreshChrome(this);
    updateGeometry();
    emit subtitleChanged(m_subtitle);
}

void ThoughtChain::setExpanded(bool expanded)
{
    if (m_expanded == expanded)
        return;
    m_expanded = expanded;
    d->refreshChrome(this, true);
    if (d->bodyContainer)
        d->bodyContainer->updateGeometry();
    updateGeometry();
    emit expandedChanged(m_expanded);
}

void ThoughtChain::setCollapsible(bool collapsible)
{
    if (m_collapsible == collapsible)
        return;
    m_collapsible = collapsible;
    d->refreshChrome(this);
    emit collapsibleChanged(m_collapsible);
}

void ThoughtChain::setCompact(bool compact)
{
    if (m_compact == compact)
        return;
    m_compact = compact;
    d->syncRows(this);
    emit compactChanged(m_compact);
}

void ThoughtChain::setFrameVisible(bool visible)
{
    if (m_frameVisible == visible)
        return;
    m_frameVisible = visible;
    updateGeometry();
    update();
    emit frameVisibleChanged(m_frameVisible);
}

void ThoughtChain::setConnectorLinesVisible(bool visible)
{
    if (m_connectorLinesVisible == visible)
        return;
    m_connectorLinesVisible = visible;
    d->syncRows(this);
    emit connectorLinesVisibleChanged(m_connectorLinesVisible);
}

void ThoughtChain::setAutoExpandRunning(bool enabled)
{
    if (m_autoExpandRunning == enabled)
        return;
    m_autoExpandRunning = enabled;
    const QVector<int> expanded = d->applyAutoExpandRunning(this);
    if (!expanded.isEmpty()) {
        d->syncRows(this);
        const QPointer<ThoughtChain> guard(this);
        for (int idx : expanded) {
            if (!guard)
                return;
            emit stepExpandedChanged(idx, true);
        }
        if (!guard)
            return;
        emit stepsChanged();
        if (!guard)
            return;
    }
    emit autoExpandRunningChanged(m_autoExpandRunning);
}

int ThoughtChain::stepCount() const
{
    return d->steps.size();
}

int ThoughtChain::completedStepCount() const
{
    return d->completed;
}

bool ThoughtChain::isRunning() const
{
    return d->running != 0;
}

int ThoughtChain::totalDurationMs() const
{
    return int(qMin<qint64>(d->durationMs, std::numeric_limits<int>::max()));
}

ThoughtStep ThoughtChain::stepAt(int index) const
{
    if (index < 0 || index >= d->steps.size())
        return ThoughtStep();
    return d->steps.at(index);
}

QVector<ThoughtStep> ThoughtChain::steps() const
{
    return d->steps;
}

int ThoughtChain::indexOfStepId(const QString& id) const
{
    if (id.isEmpty())
        return -1;
    for (int i = 0; i < d->steps.size(); ++i) {
        if (d->steps.at(i).id == id)
            return i;
    }
    return -1;
}

void ThoughtChain::setSteps(const QVector<ThoughtStep>& steps)
{
    if (d->steps == steps)
        return;
    for (const auto& step : std::as_const(d->steps))
        d->account(step, -1);
    d->steps = steps;
    for (const auto& step : std::as_const(d->steps))
        d->account(step, 1);
    const QVector<int> autoExpanded = d->applyAutoExpandRunning(this);
    d->commitMutation(this, autoExpanded);
}

int ThoughtChain::addStep(const QString& title, StepStatus status, const QString& description)
{
    return addStep(ThoughtStep(title, status, description));
}

int ThoughtChain::addStep(const ThoughtStep& step)
{
    const int index = d->steps.size();
    insertStep(index, step);
    return index;
}

bool ThoughtChain::insertStep(int index, const ThoughtStep& step)
{
    if (index < 0 || index > d->steps.size())
        return false;
    d->steps.insert(index, step);
    d->account(step, 1);
    QVector<int> autoExpanded;
    if (m_autoExpandRunning && step.status == StepStatus::Running && step.hasExpandableContent() && !step.expanded) {
        d->steps[index].expanded = true;
        autoExpanded.append(index);
    }
    d->commitMutation(this, autoExpanded, qMax(0, index - 1));
    return true;
}

bool ThoughtChain::updateStep(int index, const ThoughtStep& step)
{
    if (index < 0 || index >= d->steps.size())
        return false;
    ThoughtStep normalized = step;
    QVector<int> autoExpanded;
    if (m_autoExpandRunning && normalized.status == StepStatus::Running && normalized.hasExpandableContent()
        && !normalized.expanded) {
        normalized.expanded = true;
        autoExpanded.append(index);
    }
    if (d->steps.at(index) == normalized)
        return true;
    d->account(d->steps.at(index), -1);
    d->account(normalized, 1);
    d->steps[index] = normalized;
    d->commitMutation(this, autoExpanded, index, index);
    return true;
}

bool ThoughtChain::updateStepById(const QString& id, const ThoughtStep& step)
{
    const int index = indexOfStepId(id);
    if (index < 0)
        return false;
    return updateStep(index, step);
}

bool ThoughtChain::setStepStatus(int index, StepStatus status, int durationMs)
{
    if (index < 0 || index >= d->steps.size())
        return false;
    ThoughtStep next = d->steps.at(index);
    next.status = status;
    if (durationMs >= 0)
        next.durationMs = durationMs;
    return updateStep(index, next);
}

bool ThoughtChain::appendStepDetail(int index, const QString& chunk)
{
    if (index < 0 || index >= d->steps.size())
        return false;
    if (chunk.isEmpty())
        return true;
    d->steps[index].detail += chunk;
    bool didAutoExpand = false;
    if (m_autoExpandRunning && d->steps.at(index).status == StepStatus::Running
        && d->steps.at(index).hasExpandableContent() && !d->steps.at(index).expanded) {
        d->steps[index].expanded = true;
        didAutoExpand = true;
    }
    d->updateRow(this, index, chunk);
    if (d->bodyContainer)
        d->bodyContainer->updateGeometry();
    updateGeometry();
    const QPointer<ThoughtChain> guard(this);
    if (didAutoExpand) {
        emit stepExpandedChanged(index, true);
        if (!guard)
            return true;
    }
    emit stepsChanged();
    return true;
}

bool ThoughtChain::setStepExpanded(int index, bool expanded)
{
    if (index < 0 || index >= d->steps.size())
        return false;
    if (d->steps.at(index).expanded == expanded)
        return true;
    d->steps[index].expanded = expanded;
    if (index < d->rows.size()) {
        d->rows.at(index)->updateRow(index, d->steps.at(index), index == 0, index + 1 == d->steps.size(),
            m_connectorLinesVisible, m_compact);
    }
    d->refreshChrome(this);
    if (d->bodyContainer)
        d->bodyContainer->updateGeometry();
    updateGeometry();
    const QPointer<ThoughtChain> guard(this);
    emit stepExpandedChanged(index, expanded);
    if (!guard)
        return true;
    emit stepsChanged();
    return true;
}

bool ThoughtChain::removeStep(int index)
{
    if (index < 0 || index >= d->steps.size())
        return false;
    d->account(d->steps.at(index), -1);
    d->steps.removeAt(index);
    d->commitMutation(this, {}, qMax(0, index - 1));
    return true;
}

QString ThoughtChain::formatDuration(int durationMs)
{
    if (durationMs < 0)
        return QString();
    if (durationMs < 1000)
        return QStringLiteral("%1 ms").arg(durationMs);
    if (durationMs < 60000)
        return QStringLiteral("%1 s").arg(QString::number(durationMs / 1000.0, 'f', 1));
    const int totalSeconds = durationMs / 1000;
    const int mins = totalSeconds / 60;
    const int secs = totalSeconds % 60;
    return QStringLiteral("%1m %2s").arg(mins).arg(secs);
}

void ThoughtChain::toggleExpanded()
{
    if (m_collapsible)
        setExpanded(!m_expanded);
}

void ThoughtChain::expandAllSteps()
{
    QVector<int> changed;
    for (int i = 0; i < d->steps.size(); ++i) {
        if (d->steps.at(i).hasExpandableContent() && !d->steps.at(i).expanded) {
            d->steps[i].expanded = true;
            changed.append(i);
        }
    }
    if (changed.isEmpty())
        return;
    d->updateExpandedRows(this, changed);
    const QPointer<ThoughtChain> guard(this);
    for (int idx : changed) {
        if (!guard)
            return;
        emit stepExpandedChanged(idx, true);
    }
    if (!guard)
        return;
    emit stepsChanged();
}

void ThoughtChain::collapseAllSteps()
{
    QVector<int> changed;
    for (int i = 0; i < d->steps.size(); ++i) {
        if (d->steps.at(i).expanded) {
            d->steps[i].expanded = false;
            changed.append(i);
        }
    }
    if (changed.isEmpty())
        return;
    d->updateExpandedRows(this, changed);
    const QPointer<ThoughtChain> guard(this);
    for (int idx : changed) {
        if (!guard)
            return;
        emit stepExpandedChanged(idx, false);
    }
    if (!guard)
        return;
    emit stepsChanged();
}

void ThoughtChain::clearSteps()
{
    if (d->steps.isEmpty())
        return;
    setSteps({});
}

void ThoughtChain::onThemeUpdated()
{
    const auto& colors = themeColorsRef();
    if (property("fluentSurfaceColor").value<QColor>() != colors.bgLayer)
        setProperty("fluentSurfaceColor", colors.bgLayer);
    if (d->headerButton)
        d->headerButton->onThemeUpdated();
    if (d->divider)
        d->divider->onThemeUpdated();
    for (ThoughtStepRow* row : std::as_const(d->rows)) {
        if (row)
            row->onThemeUpdated();
    }
    update();
}

QSize ThoughtChain::sizeHint() const
{
    const int w = width() > 0 ? width() : 420;
    return QSize(420, heightForWidth(w));
}

QSize ThoughtChain::minimumSizeHint() const
{
    const int minW = 220;
    if (!m_expanded || d->steps.isEmpty())
        return QSize(minW, m_compact ? 38 : 44);
    const int w = width() > 0 ? width() : 420;
    return QSize(minW, qMax(m_compact ? 38 : 44, heightForWidth(w)));
}

bool ThoughtChain::hasHeightForWidth() const
{
    return m_expanded && !d->steps.isEmpty() && d->rootLayout && d->rootLayout->hasHeightForWidth();
}

int ThoughtChain::heightForWidth(int width) const
{
    const int w = qMax(180, width);
    if (!d->rootLayout)
        return m_compact ? 38 : 44;
    const int h = d->rootLayout->hasHeightForWidth()
        ? d->rootLayout->totalHeightForWidth(w)
        : d->rootLayout->totalSizeHint().height();
    return qMax(m_compact ? 38 : 44, h);
}

void ThoughtChain::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    if (!m_frameVisible)
        return;
    const auto& colors = themeColorsRef();
    painting::RoundedSurfacePaint surface;
    surface.fill = colors.bgLayer;
    surface.border = currentTheme() == FluentElement::HighContrast ? colors.strokeStrong : colors.strokeCard;
    surface.radius = themeRadius().overlay;

    QPainter painter(this);
    painting::paintRoundedSurface(painter, QRectF(rect()), surface);
}

void ThoughtChain::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event && event->type() == QEvent::EnabledChange)
        onThemeUpdated();
}

} // namespace fluent::status_info
