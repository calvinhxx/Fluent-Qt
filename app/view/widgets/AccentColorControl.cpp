#include "view/widgets/AccentColorControl.h"
#include "components/status_info/ToolTip.h"

#include <functional>
#include <utility>

#include <QDesktopServices>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSignalBlocker>
#include <QUrl>
#include <QVBoxLayout>
#include <QVector>

#include "compatibility/QtCompat.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/ColorPicker.h"
#include "components/basicinput/HyperlinkButton.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/dialogs_flyouts/Flyout.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/textfields/Label.h"
#include "design/Oklch.h"
#include "design/Typography.h"
#include "platform/GalleryPlatform.h"
#include "viewmodel/GallerySettings.h"
#include "viewmodel/GalleryUserTheme.h"

namespace fluent::gallery {
namespace {

using fluent::basicinput::Button;
using fluent::basicinput::ColorPicker;
using fluent::basicinput::HyperlinkButton;
using fluent::basicinput::ToggleSwitch;
using fluent::dialogs_flyouts::Flyout;
using fluent::dialogs_flyouts::Popup;
using fluent::textfields::Label;

// Curated accents spanning Fluent blue, violet, teal, green, amber, orange,
// red, and magenta families. zh_CN: 覆盖 Fluent 蓝、紫、青、绿、琥珀、橙、红与洋红色系的精选强调色。
const QList<QColor>& presetSwatches()
{
    static const QList<QColor> swatches = {
        QColor(QStringLiteral("#005FB8")),
        QColor(QStringLiteral("#0078D4")),
        QColor(QStringLiteral("#6750A4")),
        QColor(QStringLiteral("#007AFF")),
        QColor(QStringLiteral("#038387")),
        QColor(QStringLiteral("#0099BC")),
        QColor(QStringLiteral("#107C10")),
        QColor(QStringLiteral("#498205")),
        QColor(QStringLiteral("#FFB900")),
        QColor(QStringLiteral("#FF8C00")),
        QColor(QStringLiteral("#F7630C")),
        QColor(QStringLiteral("#CA5010")),
        QColor(QStringLiteral("#D13438")),
        QColor(QStringLiteral("#E81123")),
        QColor(QStringLiteral("#EA005E")),
        QColor(QStringLiteral("#E3008C")),
    };
    return swatches;
}

bool sameRgb(const QColor& a, const QColor& b)
{
    return a.isValid() && b.isValid() && a.rgb() == b.rgb();
}

// A clickable preset color square with hover + selection ring. zh_CN: 可点击的预设色块,带悬停 + 选中环。
class SwatchButton final : public QWidget, public fluent::FluentElement {
public:
    SwatchButton(const QColor& color, std::function<void()> onClick, QWidget* parent)
        : QWidget(parent), m_color(color), m_onClick(std::move(onClick))
    {
        setFixedSize(30, 30);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        fluent::status_info::ToolTip::attach(this, color.name(QColor::HexRgb).toUpper());
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        update();
    }

    void onThemeUpdated() override { update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto colors = themeColors();
        constexpr qreal kRad = 5.0;
        QRectF fill = QRectF(rect()).adjusted(2.5, 2.5, -2.5, -2.5);

        if (m_selected) {
            p.setPen(QPen(colors.textPrimary, 2.0));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0), kRad + 1.5, kRad + 1.5);
            fill = QRectF(rect()).adjusted(4.5, 4.5, -4.5, -4.5);
        } else if (m_hovered) {
            QColor ring = colors.strokeStrong.isValid() ? colors.strokeStrong : colors.textTertiary;
            p.setPen(QPen(ring, 1.0));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0), kRad + 1.5, kRad + 1.5);
        }

        // Hairline so very light swatches stay visible on a light card. zh_CN: 细线,使极浅色块在浅色卡片上仍可见。
        p.setPen(QPen(QColor(0, 0, 0, 30), 1.0));
        p.setBrush(m_color);
        p.drawRoundedRect(fill, kRad, kRad);
    }

    void enterEvent(FluentEnterEvent*) override
    {
        m_hovered = true;
        update();
    }
    void leaveEvent(QEvent*) override
    {
        m_hovered = false;
        update();
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && m_onClick)
            m_onClick();
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Space) && m_onClick)
            m_onClick();
        else
            QWidget::keyPressEvent(event);
    }

private:
    QColor m_color;
    std::function<void()> m_onClick;
    bool m_selected = false;
    bool m_hovered = false;
};

// Compact 11-step OKLCH tonal ramp bar for the selected brand seed.
// zh_CN: 在浮层内展示当前品牌种子色的 11 阶 OKLCH 感知均匀色带。
class TonalPreviewBar final : public QWidget, public fluent::FluentElement {
public:
    explicit TonalPreviewBar(const QColor& seed, QWidget* parent = nullptr) : QWidget(parent)
    {
        setFixedHeight(16);
        setSeed(seed);
    }

    void setSeed(const QColor& seed)
    {
        const QVector<QColor> next = Oklch::generateTonalScale(seed, 11);
        if (m_ramp == next)
            return;
        m_ramp = next;
        update();
    }

    void onThemeUpdated() override { update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (m_ramp.isEmpty())
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int count = m_ramp.size();
        constexpr qreal kGap = 3.0;
        const qreal cellW = qMax(8.0, (width() - kGap * (count - 1)) / count);
        const QColor hairline = effectiveThemeUsesDarkAppearance() ? QColor(255, 255, 255, 42) : QColor(0, 0, 0, 28);
        for (int i = 0; i < count; ++i) {
            const qreal x = i * (cellW + kGap);
            const QRectF cell(x + 0.5, 1.5, cellW - 1.0, height() - 3.0);
            p.setPen(QPen(hairline, 0.8));
            p.setBrush(m_ramp.at(i));
            p.drawRoundedRect(cell, 3.0, 3.0);
        }
    }

private:
    QVector<QColor> m_ramp;
};

Label* addErrorLabel(QVBoxLayout* layout, Flyout* flyout)
{
    auto* error = new Label(flyout);
    error->setFluentTypography(Typography::FontRole::Caption);
    error->setTextColorRole(Label::TextColorRole::Critical);
    error->setWordWrap(true);
    layout->addWidget(error);
    error->hide();
    return error;
}

void showError(Label* label,
    const QString& message = QStringLiteral(
        "Couldn’t save the accent. Check that the theme is writable and uses a supported format."))
{
    label->setText(message);
    label->show();
    label->parentWidget()->adjustSize();
}

QString formatContrastSummary()
{
    const auto colors = fluent::ThemeRegistry::instance().colors(fluent::FluentElement::currentTheme());
    const QColor canvas = Oklch::compositeOverOpaque(colors.bgCanvas, colors.bgSolid);
    const QColor surface = Oklch::compositeOverOpaque(colors.bgLayer, canvas);
    const double onRatio = Oklch::contrastRatio(colors.textOnAccent,
        Oklch::compositeOverOpaque(colors.accentDefault, surface));
    const double linkRatio = Oklch::contrastRatio(colors.textAccentPrimary, surface);
    return QStringLiteral("Contrast: onAccent %1:1 · link %2:1").arg(onRatio, 0, 'f', 1).arg(linkRatio, 0, 'f', 1);
}

} // namespace

AccentColorControl::AccentColorControl(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("gallerySettingsAccentControl"));
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setMinimumSize(64, 32);
    fluent::status_info::ToolTip::attach(this, QStringLiteral("Accent color"));

    auto* settings = &GallerySettings::instance();
    m_accent = settings->accentColor();
    connect(settings, &GallerySettings::accentColorChanged, this, [this](const QColor&) { refreshAccent(); });
}

QSize AccentColorControl::sizeHint() const
{
    return QSize(64, 32);
}

void AccentColorControl::onThemeUpdated()
{
    refreshAccent();
}

void AccentColorControl::refreshAccent()
{
    m_accent = GallerySettings::instance().accentColor();
    update();
}

void AccentColorControl::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const auto colors = themeColors();
    const qreal rad = themeRadius().control;
    const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    const QColor surface = colors.controlDefault.isValid() ? colors.controlDefault : colors.bgLayer;
    const QColor border = colors.strokeDefault.isValid() ? colors.strokeDefault : colors.strokeCard;
    p.setPen(QPen(border, 1.0));
    p.setBrush(surface);
    p.drawRoundedRect(box, rad, rad);

    if (m_hovered) {
        // Theme-aware hover veil (darken light, lighten dark). zh_CN: 主题感知悬停遮罩(浅色变暗、深色变亮)。
        p.setPen(Qt::NoPen);
        p.setBrush(effectiveThemeUsesDarkAppearance() ? QColor(255, 255, 255, 14) : QColor(0, 0, 0, 10));
        p.drawRoundedRect(box, rad, rad);
    }

    // Accent swatch on the left. zh_CN: 左侧强调色块。
    const QRectF swatch(8.0, (height() - 18) / 2.0, 24.0, 18.0);
    QPainterPath swatchPath;
    swatchPath.addRoundedRect(swatch, 4.0, 4.0);
    p.setPen(QPen(QColor(0, 0, 0, 30), 1.0));
    p.setBrush(m_accent.isValid() ? m_accent : colors.accentDefault);
    p.drawPath(swatchPath);

    // Trailing chevron hints the swatch opens a picker. zh_CN: 尾部箭头提示色块可展开选择器。
    QFont icon = Typography::Icons::font(Typography::IconSize::Compact);
    p.setFont(icon);
    p.setPen(colors.textSecondary);
    p.drawText(QRectF(width() - 22.0, 0.0, 18.0, height()), Qt::AlignCenter, Typography::Icons::ChevronDown);
}

void AccentColorControl::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton)
        openFlyout();
}

void AccentColorControl::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Space)
        openFlyout();
    else
        QWidget::keyPressEvent(event);
}

void AccentColorControl::enterEvent(FluentEnterEvent*)
{
    m_hovered = true;
    update();
}

void AccentColorControl::leaveEvent(QEvent*)
{
    m_hovered = false;
    update();
}

void AccentColorControl::openFlyout()
{
    auto* settings = &GallerySettings::instance();
    auto* flyout = new Flyout(window());
    flyout->setPlacement(Flyout::Bottom);
    connect(flyout, &Popup::closed, flyout, &QObject::deleteLater);

    auto* layout = new QVBoxLayout(flyout);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    auto* title = new Label(QStringLiteral("Accent color"), flyout);
    title->setFluentTypography(Typography::FontRole::BodyStrong);
    layout->addWidget(title);

    auto* error = addErrorLabel(layout, flyout);
    auto* grid = new QGridLayout();
    grid->setSpacing(6);
    const auto& swatches = presetSwatches();
    const QColor current = settings->accentSeedColor();
    QVector<SwatchButton*> swatchButtons;
    swatchButtons.reserve(swatches.size());
    constexpr int kCols = 4;
    for (int i = 0; i < swatches.size(); ++i) {
        const QColor c = swatches.at(i);
        auto* sw = new SwatchButton(
            c,
            [settings, c, flyout, error]() {
                if (settings->setAccentColor(c))
                    flyout->close();
                else
                    showError(error);
            },
            flyout);
        sw->setSelected(sameRgb(c, current));
        swatchButtons.append(sw);
        grid->addWidget(sw, i / kCols, i % kCols);
    }
    auto* gridWrap = new QHBoxLayout();
    gridWrap->addLayout(grid);
    gridWrap->addStretch(1);
    layout->addLayout(gridWrap);

    auto* adaptiveRow = new QHBoxLayout();
    adaptiveRow->setSpacing(10);
    auto* adaptiveLabel = new Label(QStringLiteral("Adaptive contrast (OKLCH)"), flyout);
    adaptiveLabel->setFluentTypography(Typography::FontRole::Caption);
    auto* adaptiveToggle = new ToggleSwitch(flyout);
    adaptiveLabel->setBuddy(adaptiveToggle);
    adaptiveToggle->setAccessibleName(adaptiveLabel->text());
    adaptiveToggle->setIsOn(settings->adaptiveAccentEnabled());
    connect(adaptiveToggle, &ToggleSwitch::toggled, flyout, [settings, adaptiveToggle, error](bool on) {
        if (!settings->setAdaptiveAccentEnabled(on)) {
            const QSignalBlocker blocker(adaptiveToggle);
            adaptiveToggle->setIsOn(settings->adaptiveAccentEnabled());
            showError(error);
        } else {
            error->hide();
        }
    });
    adaptiveRow->addWidget(adaptiveLabel);
    adaptiveRow->addStretch(1);
    adaptiveRow->addWidget(adaptiveToggle);
    layout->addLayout(adaptiveRow);

    auto* tonalBar = new TonalPreviewBar(current, flyout);
    layout->addWidget(tonalBar);

    auto* contrastLabel = new Label(formatContrastSummary(), flyout);
    contrastLabel->setFluentTypography(Typography::FontRole::Caption);
    contrastLabel->setTextColorRole(Label::TextColorRole::Secondary);
    layout->addWidget(contrastLabel);

    auto refreshFlyoutMetrics = [settings, swatchButtons, swatches, tonalBar, contrastLabel, adaptiveToggle]() {
        const QColor seed = settings->accentSeedColor();
        for (int i = 0; i < swatchButtons.size(); ++i)
            swatchButtons.at(i)->setSelected(sameRgb(swatches.at(i), seed));
        tonalBar->setSeed(seed);
        contrastLabel->setText(formatContrastSummary());
        const QSignalBlocker blocker(adaptiveToggle);
        adaptiveToggle->setIsOn(settings->adaptiveAccentEnabled());
    };
    connect(settings, &GallerySettings::accentColorChanged, flyout, [refreshFlyoutMetrics](const QColor&) {
        refreshFlyoutMetrics();
    });
    connect(settings, &GallerySettings::adaptiveAccentEnabledChanged, flyout, [refreshFlyoutMetrics](bool) {
        refreshFlyoutMetrics();
    });

    auto* actions = new QHBoxLayout();
    actions->setSpacing(8);
    auto* custom = new Button(QStringLiteral("Custom…"), flyout);
    custom->setFluentStyle(Button::Standard);
    custom->setFluentSize(Button::Small);
    connect(custom, &Button::clicked, this, [this, flyout]() {
        flyout->close();
        openCustomPicker(this);
    });
    auto* reset = new Button(QStringLiteral("Reset"), flyout);
    reset->setFluentStyle(Button::Subtle);
    reset->setFluentSize(Button::Small);
    connect(reset, &Button::clicked, flyout, [settings, flyout, error]() {
        if (settings->resetAccentColor())
            flyout->close();
        else
            showError(error);
    });
    actions->addWidget(custom);
    actions->addWidget(reset);
    actions->addStretch(1);
    layout->addLayout(actions);

    // Theme application is read-only. Export a template or DTCG file only when requested,
    // then open the containing directory.
    // zh_CN: 应用主题本身只读；仅当用户明确要求导出模板或 DTCG 文件时才写入并打开目录。
    if (platform::capabilities().editsThemeFiles) {
        auto* footer = new QHBoxLayout();
        footer->setSpacing(10);
        auto* folder = new HyperlinkButton(QStringLiteral("Open themes folder"), flyout);
        folder->setFluentSize(Button::Small);
        connect(folder, &Button::clicked, flyout, [flyout, error]() {
            if (!QFileInfo::exists(GalleryUserTheme::filePath()) && !GalleryUserTheme::exportTemplate()) {
                showError(error,
                    QStringLiteral("Couldn’t create the theme template. Check the folder’s write permissions."));
                return;
            }
            QDesktopServices::openUrl(QUrl::fromLocalFile(GalleryUserTheme::directory()));
            flyout->close();
        });
        auto* exportDtcg = new HyperlinkButton(QStringLiteral("Export DTCG JSON"), flyout);
        exportDtcg->setFluentSize(Button::Small);
        connect(exportDtcg, &Button::clicked, flyout, [flyout, error]() {
            if (!GalleryUserTheme::exportDtcgTokens(true)) {
                showError(error,
                    QStringLiteral("Couldn’t write fluent-dtcg.json. Check the folder’s write permissions."));
                return;
            }
            QDesktopServices::openUrl(QUrl::fromLocalFile(GalleryUserTheme::directory()));
            flyout->close();
        });
        footer->addWidget(folder);
        footer->addWidget(exportDtcg);
        footer->addStretch(1);
        layout->addLayout(footer);
    }

    flyout->showAt(this);
}

void AccentColorControl::openCustomPicker(QWidget* anchor)
{
    auto* settings = &GallerySettings::instance();
    auto* flyout = new Flyout(window());
    flyout->setPlacement(Flyout::Bottom);
    connect(flyout, &Popup::closed, flyout, &QObject::deleteLater);

    auto* layout = new QVBoxLayout(flyout);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);

    auto* picker = new ColorPicker(flyout);
    picker->setAlphaEnabled(false); // Accent colors are opaque. zh_CN: 强调色不透明。
    picker->setColor(settings->accentSeedColor());
    layout->addWidget(picker);
    auto* error = addErrorLabel(layout, flyout);

    auto* row = new QHBoxLayout();
    row->addStretch(1);
    auto* cancel = new Button(QStringLiteral("Cancel"), flyout);
    cancel->setFluentSize(Button::Small);
    connect(cancel, &Button::clicked, flyout, [flyout]() { flyout->close(); });
    auto* apply = new Button(QStringLiteral("Apply"), flyout);
    apply->setFluentStyle(Button::Accent);
    apply->setFluentSize(Button::Small);
    // Apply only on confirm so we don't re-theme the whole UI on every drag tick. zh_CN: 仅在确认时应用,
    // 避免每次拖拽都重绘整个界面。
    connect(apply, &Button::clicked, flyout, [settings, picker, flyout, error]() {
        if (settings->setAccentColor(picker->color()))
            flyout->close();
        else
            showError(error);
    });
    row->addWidget(cancel);
    row->addWidget(apply);
    layout->addLayout(row);

    flyout->showAt(anchor);
}

} // namespace fluent::gallery
