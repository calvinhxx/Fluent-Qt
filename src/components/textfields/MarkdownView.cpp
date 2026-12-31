#include "MarkdownView.h"

#include "CodeBlock.h"
#include "Label.h"
#include "private/MarkdownParser_p.h"
#include "compatibility/private/ClipboardCompat_p.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/foundation/private/SurfacePainter_p.h"
#include "components/layout/Divider.h"
#include "components/scrolling/ScrollBar.h"
#include "components/scrolling/ScrollView.h"

#include <QAccessible>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QMetaObject>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QScrollBar>
#include <QRegularExpression>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>
#include <utility>

namespace fluent::textfields {
namespace {

QColor blendOpaque(const QColor& base, const QColor& overlay, qreal factor)
{
    const qreal t = qBound<qreal>(0.0, factor, 1.0);
    return QColor(qRound(base.red() * (1.0 - t) + overlay.red() * t),
        qRound(base.green() * (1.0 - t) + overlay.green() * t), qRound(base.blue() * (1.0 - t) + overlay.blue() * t));
}

Typography::FontRole fontRoleForHeading(int level)
{
    switch (level) {
    case 1:
        return Typography::FontRole::Title;
    case 2:
        return Typography::FontRole::Subtitle;
    case 3:
        return Typography::FontRole::BodyLargeStrong;
    case 4:
        return Typography::FontRole::BodyStrong;
    case 5:
        return Typography::FontRole::Body;
    default:
        return Typography::FontRole::Caption;
    }
}

// Index individual rich labels, including citations that are registered after the text.
// zh_CN: 按富文本标签记录引用，即使来源稍后才注册也能精确更新。
class CitationIndex final : public QObject {
    struct Source {
        QString text;
        QSet<QString> ids;
    };
    QHash<Label*, Source> sources;
    QHash<QString, QSet<Label*>> labels;

    void detach(Label* label, const QSet<QString>& ids)
    {
        for (const auto& id : ids) {
            auto it = labels.find(id);
            it.value().remove(label);
            if (it.value().isEmpty())
                labels.erase(it);
        }
    }

public:
    void track(Label* label, const QString& text, const QSet<QString>& ids)
    {
        auto it = sources.find(label);
        if (it == sources.end()) {
            if (ids.isEmpty())
                return;
            it = sources.insert(label, Source{});
            connect(label, &QObject::destroyed, this, [this, label] { detach(label, sources.take(label).ids); });
        }
        if (it->ids != ids) {
            detach(label, it->ids);
            for (const auto& id : ids)
                labels[id].insert(label);
            it->ids = ids;
        }
        it->text = ids.isEmpty() ? QString() : text;
    }

    QSet<Label*> targets(const QString& id) const { return labels.value(id); }
    QString source(Label* label) const { return sources.value(label).text; }
};

struct BlockStyle : detail::MarkdownInlineStyle {
    CitationIndex* references = nullptr;
};

void setRichText(Label* label, const QString& text, const BlockStyle& style, bool selectable)
{
    QSet<QString> ids;
    auto format = style;
    format.referencedIds = &ids;
    const QString html = detail::formatInlineMarkdownToHtml(text, format);
    style.references->track(label, text, ids);
    Qt::TextInteractionFlags flags = Qt::LinksAccessibleByMouse;
    if (selectable)
        flags |= Qt::TextSelectableByMouse;
    if (html.contains(QStringLiteral("<a href=")))
        flags |= Qt::LinksAccessibleByKeyboard;
    label->setTextInteractionFlags(flags);
    label->setText(html);
}

void configureRichLabel(Label* label, std::function<void(const QString&)> onLinkActivated, QWidget* ownerContext)
{
    label->setTextFormat(Qt::RichText);
    label->setWordWrap(true);
    label->setOpenExternalLinks(false);
    label->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    label->setMinimumWidth(0);
    label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    QObject::connect(label, &QLabel::linkActivated, ownerContext, std::move(onLinkActivated));
}

// Prose always fills its column. Let the final width drive wrapping instead of probing
// multiple document widths in QLabel's intrinsic size hints.
// 正文占满所在列，按最终列宽换行，避免 QLabel 在估算尺寸时反复重排富文本。
class MarkdownProseLabel : public Label {
public:
    using Label::Label;

    QSize minimumSizeHint() const override { return {0, fontMetrics().height()}; }
    QSize sizeHint() const override { return minimumSizeHint(); }

    int heightForWidth(int width) const override
    {
        if (m_measuredText != text()) {
            m_measuredText = text();
            m_measurement = m_previous = {};
        }
        if (m_measurement.width() != width) {
            // Qt alternates between the layout's preferred width and the viewport width.
            // Qt 交替查询布局的首选宽度和视口宽度，保留这两次排版结果。
            qSwap(m_measurement, m_previous);
            if (m_measurement.width() != width)
                m_measurement = QSize(width, Label::heightForWidth(width));
        }
        return m_measurement.height();
    }

protected:
    void changeEvent(QEvent* event) override
    {
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange
            || event->type() == QEvent::ContentsRectChange || event->type() == QEvent::LayoutDirectionChange)
            m_measurement = m_previous = {};
        Label::changeEvent(event);
    }

private:
    mutable QSize m_measurement, m_previous;
    mutable QString m_measuredText;
};

class MarkdownHeadingBlock final : public QWidget, public FluentElement {
public:
    explicit MarkdownHeadingBlock(std::function<void(const QString&)> onLink, QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("fluentMarkdownHeadingBlock"));
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 4, 0, 2);
        layout->setSpacing(6);

        m_label = new MarkdownProseLabel(this);
        configureRichLabel(m_label, std::move(onLink), this);
        m_label->setTextColorRole(Label::TextColorRole::Primary);
        layout->addWidget(m_label);

        m_divider = new layout::Divider(this);
        m_divider->setVisible(false);
        layout->addWidget(m_divider);
    }

    void updateBlock(const detail::MarkdownBlock& block, const BlockStyle& style, bool selectable)
    {
        m_block = block;
        m_label->setFluentTypography(fontRoleForHeading(block.headingLevel));
        setRichText(m_label, block.text, style, selectable);
        m_divider->setVisible(block.headingLevel <= 2);
        m_label->onThemeUpdated();
        m_divider->onThemeUpdated();
    }

    void refreshStyle(const BlockStyle& style, bool selectable) { updateBlock(m_block, style, selectable); }

    void onThemeUpdated() override
    {
        if (m_label)
            m_label->onThemeUpdated();
        if (m_divider)
            m_divider->onThemeUpdated();
    }

private:
    detail::MarkdownBlock m_block;
    Label* m_label = nullptr;
    layout::Divider* m_divider = nullptr;
};

class MarkdownParagraphBlock final : public MarkdownProseLabel {
public:
    explicit MarkdownParagraphBlock(std::function<void(const QString&)> onLink, QWidget* parent = nullptr)
        : MarkdownProseLabel(parent)
    {
        setObjectName(QStringLiteral("fluentMarkdownParagraphBlock"));
        setFluentTypography(Typography::FontRole::Body);
        setTextColorRole(Label::TextColorRole::Primary);
        configureRichLabel(this, std::move(onLink), this);
    }

    void updateBlock(const detail::MarkdownBlock& block, const BlockStyle& style, bool selectable)
    {
        m_block = block;
        setRichText(this, block.text, style, selectable);
        onThemeUpdated();
    }

    void refreshStyle(const BlockStyle& style, bool selectable) { updateBlock(m_block, style, selectable); }

private:
    detail::MarkdownBlock m_block;
};

class MarkdownQuoteBlock final : public QWidget, public FluentElement {
public:
    explicit MarkdownQuoteBlock(std::function<void(const QString&)> onLink, QWidget* parent = nullptr) : QWidget(parent)
    {
        setObjectName(QStringLiteral("fluentMarkdownQuoteBlock"));
        setAutoFillBackground(false);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 10, 14, 10);
        layout->setSpacing(0);

        m_label = new MarkdownProseLabel(this);
        m_label->setFluentTypography(Typography::FontRole::Body);
        m_label->setTextColorRole(Label::TextColorRole::Secondary);
        configureRichLabel(m_label, std::move(onLink), this);
        layout->addWidget(m_label);
    }

    void updateBlock(const detail::MarkdownBlock& block, const BlockStyle& style, bool selectable)
    {
        m_block = block;
        setRichText(m_label, block.text, style, selectable);
        m_label->onThemeUpdated();
        update();
    }

    void refreshStyle(const BlockStyle& style, bool selectable) { updateBlock(m_block, style, selectable); }

    void onThemeUpdated() override
    {
        if (m_label)
            m_label->onThemeUpdated();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = themeColorsRef();
        const int radius = themeRadius().control;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        painting::RoundedSurfacePaint surface;
        surface.fill = colors.bgLayerAlt;
        surface.border = QColor();
        surface.radius = radius;
        painting::paintRoundedSurface(painter, QRectF(rect()), surface);

        const QRectF accentBar(2.0, 6.0, 3.0, qMax<qreal>(8.0, height() - 12.0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(colors.accentDefault);
        painter.drawRoundedRect(accentBar, 1.5, 1.5);
    }

private:
    detail::MarkdownBlock m_block;
    Label* m_label = nullptr;
};

class TaskGlyphWidget final : public QWidget, public FluentElement {
public:
    explicit TaskGlyphWidget(bool checked, QWidget* parent = nullptr) : QWidget(parent), m_checked(checked)
    {
        setFixedSize(18, 20);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    void setChecked(bool checked)
    {
        if (m_checked == checked)
            return;
        m_checked = checked;
        update();
    }

    void onThemeUpdated() override { update(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = themeColorsRef();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QRectF box(2.0, 3.0, 14.0, 14.0);
        if (m_checked) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(colors.accentDefault);
            painter.drawRoundedRect(box, 3.0, 3.0);

            painter.setPen(QPen(colors.textOnAccent, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            QPainterPath path;
            path.moveTo(box.left() + 3.2, box.top() + 7.2);
            path.lineTo(box.left() + 5.8, box.top() + 10.0);
            path.lineTo(box.left() + 10.8, box.top() + 4.4);
            painter.drawPath(path);
        } else {
            painter.setPen(QPen(colors.strokeStrong.isValid() ? colors.strokeStrong : colors.textSecondary, 1.2));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), 3.0, 3.0);
        }
    }

private:
    bool m_checked = false;
};

class MarkdownListBlock final : public QWidget, public FluentElement {
public:
    explicit MarkdownListBlock(std::function<void(const QString&)> onLink, QWidget* parent = nullptr)
        : QWidget(parent), m_onLink(std::move(onLink))
    {
        setObjectName(QStringLiteral("fluentMarkdownListBlock"));
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        m_layout = new QVBoxLayout(this);
        m_layout->setContentsMargins(2, 0, 0, 0);
        m_layout->setSpacing(6);
    }

    bool hasHeightForWidth() const override { return true; }

    int heightForWidth(int width) const override
    {
        return m_layout ? m_layout->totalHeightForWidth(qMax(1, width)) : QWidget::heightForWidth(width);
    }

    QSize sizeHint() const override
    {
        const int w = width() > 0 ? width() : 360;
        return QSize(360, qMax(20, heightForWidth(w)));
    }

    void updateBlock(const detail::MarkdownBlock& block, const BlockStyle& style, bool selectable)
    {
        // Reuse rows until a structural change, even as the last item's text grows.
        int keep = 0;
        if (block.ordered == m_block.ordered && block.startNumber == m_block.startNumber) {
            const auto count = qMin(block.listItems.size(), m_block.listItems.size());
            while (keep < count) {
                const auto& old = m_block.listItems.at(keep);
                const auto& entry = block.listItems.at(keep);
                if (old.isTask != entry.isTask || !m_labels.at(keep))
                    break;
                if (old.text != entry.text)
                    setRichText(m_labels.at(keep), entry.text, style, selectable);
                if (old.checked != entry.checked) {
                    m_taskGlyphs.at(keep)->setChecked(entry.checked);
                    m_labels.at(keep)->setTextColorRole(
                        entry.checked ? Label::TextColorRole::Secondary : Label::TextColorRole::Primary);
                }
                ++keep;
            }
        }
        while (m_layout->count() > keep) {
            auto* item = m_layout->takeAt(m_layout->count() - 1);
            delete item->widget();
            delete item;
        }
        m_labels.resize(keep);
        m_markers.resize(keep);
        m_taskGlyphs.resize(keep);
        m_block = block;
        for (int idx = keep; idx < block.listItems.size(); ++idx) {
            const auto& entry = block.listItems.at(idx);
            auto* rowWidget = new QWidget(this);
            auto* row = new QHBoxLayout(rowWidget);
            row->setContentsMargins(0, 0, 0, 0);
            row->setSpacing(8);

            if (entry.isTask) {
                auto* box = new TaskGlyphWidget(entry.checked, rowWidget);
                m_taskGlyphs.append(box);
                m_markers.append(nullptr);
                row->addWidget(box, 0, Qt::AlignTop);
            } else {
                const QString markerText =
                    block.ordered ? QStringLiteral("%1.").arg(block.startNumber + idx) : QStringLiteral("\u2022");
                auto* marker = new Label(markerText, rowWidget);
                marker->setFluentTypography(Typography::FontRole::Body);
                marker->setTextColorRole(Label::TextColorRole::Secondary);
                marker->setMinimumWidth(block.ordered ? 22 : 14);
                marker->setAlignment(
                    block.ordered ? (Qt::AlignRight | Qt::AlignTop) : (Qt::AlignHCenter | Qt::AlignTop));
                m_markers.append(marker);
                m_taskGlyphs.append(nullptr);
                row->addWidget(marker, 0, Qt::AlignTop);
            }

            auto* textLabel = new MarkdownProseLabel(rowWidget);
            textLabel->setFluentTypography(Typography::FontRole::Body);
            textLabel->setTextColorRole(
                entry.isTask && entry.checked ? Label::TextColorRole::Secondary : Label::TextColorRole::Primary);
            configureRichLabel(textLabel, m_onLink, textLabel);
            setRichText(textLabel, entry.text, style, selectable);
            m_labels.append(textLabel);
            row->addWidget(textLabel, 1);

            m_layout->addWidget(rowWidget);
        }
    }

    void refreshStyle(const BlockStyle& style, bool selectable)
    {
        for (int idx = 0; idx < m_labels.size() && idx < m_block.listItems.size(); ++idx) {
            Label* label = m_labels.at(idx);
            if (!label)
                continue;
            setRichText(label, m_block.listItems.at(idx).text, style, selectable);
        }
        onThemeUpdated();
    }

    void onThemeUpdated() override
    {
        for (const QPointer<Label>& marker : std::as_const(m_markers)) {
            if (marker)
                marker->onThemeUpdated();
        }
        for (const QPointer<Label>& label : std::as_const(m_labels)) {
            if (label)
                label->onThemeUpdated();
        }
        for (const QPointer<TaskGlyphWidget>& box : std::as_const(m_taskGlyphs)) {
            if (box)
                box->onThemeUpdated();
        }
    }

private:
    std::function<void(const QString&)> m_onLink;
    detail::MarkdownBlock m_block;
    QVBoxLayout* m_layout = nullptr;
    QVector<QPointer<Label>> m_markers;
    QVector<QPointer<Label>> m_labels;
    QVector<QPointer<TaskGlyphWidget>> m_taskGlyphs;
};

class MarkdownTableBlock final : public QWidget, public FluentElement {
public:
    explicit MarkdownTableBlock(std::function<void(const QString&)> onLink, QWidget* parent = nullptr)
        : QWidget(parent), m_onLink(std::move(onLink))
    {
        setObjectName(QStringLiteral("fluentMarkdownTableBlock"));
        setAutoFillBackground(false);
        m_grid = new QGridLayout(this);
        m_grid->setContentsMargins(1, 1, 1, 1);
        m_grid->setHorizontalSpacing(1);
        m_grid->setVerticalSpacing(1);
    }

    void updateBlock(const detail::MarkdownBlock& block, const BlockStyle& style, bool selectable)
    {
        // Keep unchanged cells alive across streamed rows. Width/alignment changes
        // reconfigure the grid, while editing a row only changes its own labels.
        // zh_CN: 流式追加复用稳定单元格；列结构变化时重配网格。
        const int cols = block.tableHeaders.size();
        const bool rebuild = m_headerLabels.size() != cols || m_block.tableAlignments != block.tableAlignments;
        if (rebuild) {
            for (int c = 0; c < m_headerLabels.size(); ++c)
                m_grid->setColumnStretch(c, 0);
            qDeleteAll(m_headerLabels);
            m_headerLabels.clear();
        }
        const int keep = rebuild ? 0 : qMin(m_block.tableRows.size(), block.tableRows.size());
        while (m_cellLabels.size() > keep * cols)
            delete m_cellLabels.takeLast().data();

        auto addCell = [&](int row, int c, const QString& text) {
            const bool header = row == 0;
            auto* cell = new Label(this);
            cell->setObjectName(
                header ? QStringLiteral("fluentMarkdownTableHeaderCell") : QStringLiteral("fluentMarkdownTableCell"));
            cell->setFluentTypography(header ? Typography::FontRole::BodyStrong : Typography::FontRole::Body);
            cell->setTextColorRole(Label::TextColorRole::Primary);
            cell->setContentsMargins(12, header ? 8 : 7, 12, header ? 8 : 7);
            configureRichLabel(cell, m_onLink, cell);
            cell->setAlignment(block.tableAlignments.value(c, Qt::AlignLeft) | Qt::AlignVCenter);
            setRichText(cell, text, style, selectable);
            m_grid->addWidget(cell, row, c);
            return cell;
        };
        for (int c = 0; c < cols; ++c) {
            const auto& text = block.tableHeaders.at(c);
            if (rebuild) {
                m_headerLabels.append(addCell(0, c, text));
                m_grid->setColumnStretch(c, 1);
            } else if (text != m_block.tableHeaders.at(c))
                setRichText(m_headerLabels.at(c), text, style, selectable);
        }
        for (int r = 0; r < block.tableRows.size(); ++r) {
            const auto& row = block.tableRows.at(r);
            if (r >= keep) {
                for (int c = 0; c < cols; ++c)
                    m_cellLabels.append(addCell(r + 1, c, row.value(c)));
                continue;
            }
            const auto& old = m_block.tableRows.at(r);
            for (int c = 0; c < cols; ++c)
                if (row.value(c) != old.value(c))
                    setRichText(m_cellLabels.at(r * cols + c), row.value(c), style, selectable);
        }
        m_block = block;
        update();
    }

    void refreshStyle(const BlockStyle& style, bool selectable)
    {
        const int cols = m_headerLabels.size();
        for (int c = 0; c < cols; ++c)
            setRichText(m_headerLabels.at(c), m_block.tableHeaders.at(c), style, selectable);
        for (int i = 0; i < m_cellLabels.size(); ++i)
            setRichText(m_cellLabels.at(i), m_block.tableRows.at(i / cols).value(i % cols), style, selectable);
        onThemeUpdated();
    }

    void onThemeUpdated() override
    {
        for (const QPointer<Label>& cell : std::as_const(m_headerLabels)) {
            if (cell)
                cell->onThemeUpdated();
        }
        for (const QPointer<Label>& cell : std::as_const(m_cellLabels)) {
            if (cell)
                cell->onThemeUpdated();
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const auto& colors = themeColorsRef();
        const int radius = themeRadius().control;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath clipPath;
        clipPath.addRoundedRect(bounds, radius, radius);

        painter.save();
        painter.setClipPath(clipPath);

        painter.fillRect(rect(), colors.bgLayer);

        if (!m_headerLabels.isEmpty() && m_headerLabels.first()) {
            const int headerBottom = m_headerLabels.first()->geometry().bottom() + 1;
            painter.fillRect(QRect(0, 0, width(), headerBottom), colors.bgLayerAlt);
            painter.fillRect(QRect(0, headerBottom, width(), 1), colors.strokeDivider);
        }

        const int cols = m_block.tableHeaders.size();
        if (cols > 0) {
            const QColor altRow = blendOpaque(colors.bgLayer, colors.bgLayerAlt, 0.55);
            for (int r = 0; r < m_block.tableRows.size(); ++r) {
                const int idx = r * cols;
                if (idx >= m_cellLabels.size() || !m_cellLabels.at(idx))
                    continue;
                const QRect cellRect = m_cellLabels.at(idx)->geometry();
                if (r % 2 == 1)
                    painter.fillRect(QRect(0, cellRect.top(), width(), cellRect.height()), altRow);
                if (r + 1 < m_block.tableRows.size())
                    painter.fillRect(QRect(0, cellRect.bottom() + 1, width(), 1), colors.strokeDivider);
            }
            for (int c = 1; c < cols && c < m_headerLabels.size(); ++c) {
                if (Label* hdr = m_headerLabels.at(c)) {
                    const int x = hdr->geometry().left() - 1;
                    painter.fillRect(QRect(x, 0, 1, height()), colors.strokeDivider);
                }
            }
        }

        painter.restore();

        painter.setPen(QPen(colors.strokeCard.isValid() ? colors.strokeCard : colors.strokeDivider, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(clipPath);
    }

private:
    std::function<void(const QString&)> m_onLink;
    detail::MarkdownBlock m_block;
    QGridLayout* m_grid = nullptr;
    QVector<QPointer<Label>> m_headerLabels;
    QVector<QPointer<Label>> m_cellLabels;
};

class StreamingIndicatorWidget final : public QWidget, public FluentElement {
public:
    explicit StreamingIndicatorWidget(QWidget* parent = nullptr) : QWidget(parent)
    {
        setObjectName(QStringLiteral("fluentMarkdownStreamingIndicator"));
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(0, 2, 0, 2);
        layout->setSpacing(6);

        m_dot = new QWidget(this);
        m_dot->setFixedSize(10, 10);
        m_dot->installEventFilter(this);

        m_label = new Label(tr("Streaming..."), this);
        m_label->setFluentTypography(Typography::FontRole::Caption);
        m_label->setTextColorRole(Label::TextColorRole::Secondary);

        layout->addWidget(m_dot);
        layout->addWidget(m_label);
        layout->addStretch(1);

        m_timer = new QTimer(this);
        m_timer->setInterval(360);
        connect(m_timer, &QTimer::timeout, this, [this]() {
            m_phase = (m_phase + 1) % 2;
            if (m_dot)
                m_dot->update();
        });
        connect(&MotionPolicy::instance(), &MotionPolicy::modeChanged, this, [this]() { syncTimerState(); });
    }

    void setStreamingActive(bool active)
    {
        if (m_active == active)
            return;
        m_active = active;
        setVisible(active);
        syncTimerState();
    }

    void onThemeUpdated() override
    {
        if (m_label)
            m_label->onThemeUpdated();
        if (m_dot)
            m_dot->update();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == m_dot && event && event->type() == QEvent::Paint) {
            QPainter painter(m_dot);
            painter.setRenderHint(QPainter::Antialiasing);
            QColor dotColor = themeColorsRef().accentDefault;
            if (m_active && MotionPolicy::instance().shouldAnimate(true, MotionPolicy::Kind::Continuous)
                && m_phase == 1)
                dotColor.setAlpha(135);
            painter.setPen(Qt::NoPen);
            painter.setBrush(dotColor);
            painter.drawEllipse(QRectF(1.5, 1.5, 7.0, 7.0));
            return true;
        }
        return QWidget::eventFilter(watched, event);
    }

    void showEvent(QShowEvent* event) override
    {
        QWidget::showEvent(event);
        syncTimerState();
    }

    void hideEvent(QHideEvent* event) override
    {
        QWidget::hideEvent(event);
        if (m_timer)
            m_timer->stop();
    }

private:
    void syncTimerState()
    {
        const bool shouldRun = m_active && isVisible()
            && MotionPolicy::instance().shouldAnimate(true, MotionPolicy::Kind::Continuous);
        if (shouldRun && !m_timer->isActive())
            m_timer->start();
        else if (!shouldRun && m_timer->isActive()) {
            m_timer->stop();
            m_phase = 0;
            if (m_dot)
                m_dot->update();
        }
    }

    QWidget* m_dot = nullptr;
    Label* m_label = nullptr;
    QTimer* m_timer = nullptr;
    bool m_active = false;
    int m_phase = 0;
};

class MarkdownScrollContainer final : public scrolling::ScrollView {
public:
    explicit MarkdownScrollContainer(MarkdownView* owner) : ScrollView(owner), m_owner(owner)
    {
        setObjectName(QStringLiteral("fluentMarkdownScrollView"));
        setWidgetResizable(true);
        setFocusPolicy(Qt::NoFocus);
        setScrollChainingEnabled(true);
        setHorizontalScrollBarVisibility(ScrollBarVisibility::Disabled);
        setVerticalScrollBarVisibility(ScrollBarVisibility::Visible);
        setHorizontalScrollMode(ScrollMode::Disabled);
        setVerticalScrollMode(ScrollMode::Auto);
        if (viewport())
            viewport()->setObjectName(QStringLiteral("fluentMarkdownViewport"));
        setProperty("fluentPreserveParentSurface", true);
    }

    bool hasHeightForWidth() const override { return m_owner && !m_owner->isScrollable(); }

    int heightForWidth(int width) const override
    {
        if (m_owner && !m_owner->isScrollable())
            return m_owner->heightForWidth(width);
        return ScrollView::heightForWidth(width);
    }

    QSize sizeHint() const override
    {
        if (m_owner && !m_owner->isScrollable()) {
            const int w = m_owner->width() > 0 ? m_owner->width() : 360;
            return QSize(360, qMax(20, m_owner->heightForWidth(w)));
        }
        return ScrollView::sizeHint();
    }

    QSize minimumSizeHint() const override
    {
        if (m_owner && !m_owner->isScrollable()) {
            const int w = m_owner->width() > 0 ? m_owner->width() : 360;
            return QSize(120, qMax(20, m_owner->heightForWidth(w)));
        }
        return ScrollView::minimumSizeHint();
    }

    void syncContentGeometry()
    {
        QWidget* content = widget();
        QWidget* vp = viewport();
        if (!content || !vp)
            return;
        const int vw = qMax(1, vp->width());
        int targetH = content->heightForWidth(vw);
        if (targetH <= 0 && content->layout())
            targetH = content->layout()->totalHeightForWidth(vw);
        targetH = qMax(vp->height(), targetH);
        if (content->width() != vw || content->height() != targetH) {
            content->resize(vw, targetH);
            if (content->layout())
                content->layout()->activate();
        }
    }

    using ScrollView::onThemeUpdated;

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        ScrollView::resizeEvent(event);
        syncContentGeometry();
    }

private:
    MarkdownView* m_owner = nullptr;
};

} // namespace

struct MarkdownView::Private {
    QHash<QString, QString> citations;
    CitationIndex references;

    QVector<detail::MarkdownBlock> blocks;
    int codeBlocks = 0;
    int firstHeading = -1;
    bool geometryPending = false;
    bool followTail = false;
    QVector<QWidget*> blockWidgets;
    QVector<detail::MarkdownBlock::Kind> widgetKinds;
    MarkdownScrollContainer* scrollView = nullptr;
    QWidget* contentWidget = nullptr;
    QVBoxLayout* contentLayout = nullptr;
    StreamingIndicatorWidget* streamingFooter = nullptr;

    BlockStyle buildInlineStyle(const MarkdownView* owner)
    {
        const auto& colors = owner->themeColorsRef();
        const bool dark = owner->effectiveThemeUsesDarkAppearance();
        const bool highContrast = owner->effectiveTheme() == HighContrast;
        BlockStyle style;
        style.citations = citations;
        style.references = &references;
        style.linkColor = colors.textAccentPrimary.isValid() ? colors.textAccentPrimary : colors.accentDefault;
        style.inlineCodeBg =
            highContrast ? colors.bgLayerAlt : blendOpaque(colors.bgLayer, colors.textPrimary, dark ? 0.11 : 0.06);
        style.inlineCodeFg = colors.textPrimary;
        style.mutedColor = colors.textSecondary;
        style.monoFontFamily = ThemeRegistry::instance().resolvedCodeFont(Typography::FontSize::Body).family();
        return style;
    }

    void handleLinkClicked(MarkdownView* owner, const QString& rawHref)
    {
        if (rawHref.startsWith(QStringLiteral("cite:"))) {
            const auto id = rawHref.mid(5);
            if (citations.contains(id))
                emit owner->citationActivated(id);
            return;
        }
        const QUrl url(rawHref, QUrl::TolerantMode);
        if (!url.isValid())
            return;
        const QPointer<MarkdownView> guard(owner);
        emit owner->linkActivated(url);
        if (guard && guard->isOpenExternalLinks() && detail::isSafeExternalUrl(url))
            QDesktopServices::openUrl(url);
    }

    QWidget* createBlockWidget(MarkdownView* owner, const detail::MarkdownBlock& block, const BlockStyle& style)
    {
        const QPointer<MarkdownView> ownerGuard(owner);
        auto onLink = [this, ownerGuard](const QString& href) {
            if (ownerGuard)
                handleLinkClicked(ownerGuard.data(), href);
        };
        const bool selectable = owner->isTextSelectable();

        switch (block.kind) {
        case detail::MarkdownBlock::Kind::Heading: {
            auto* widget = new MarkdownHeadingBlock(onLink, contentWidget);
            widget->updateBlock(block, style, selectable);
            return widget;
        }
        case detail::MarkdownBlock::Kind::Paragraph: {
            auto* widget = new MarkdownParagraphBlock(onLink, contentWidget);
            widget->updateBlock(block, style, selectable);
            return widget;
        }
        case detail::MarkdownBlock::Kind::CodeFence: {
            auto* codeBlock = new CodeBlock(block.text, contentWidget);
            codeBlock->setObjectName(QStringLiteral("fluentMarkdownCodeBlock"));
            codeBlock->setLanguage(block.language);
            codeBlock->setWordWrap(owner->isCodeBlockWordWrapEnabled());
            codeBlock->setMaxVisibleLines(owner->codeBlockMaxVisibleLines());
            QObject::connect(codeBlock, &CodeBlock::copyFinished, owner, [owner, codeBlock](bool success) {
                if (success)
                    emit owner->codeCopied(codeBlock->language(), codeBlock->code());
            });
            return codeBlock;
        }
        case detail::MarkdownBlock::Kind::BlockQuote: {
            auto* widget = new MarkdownQuoteBlock(onLink, contentWidget);
            widget->updateBlock(block, style, selectable);
            return widget;
        }
        case detail::MarkdownBlock::Kind::List: {
            auto* widget = new MarkdownListBlock(onLink, contentWidget);
            widget->updateBlock(block, style, selectable);
            return widget;
        }
        case detail::MarkdownBlock::Kind::Table: {
            auto* widget = new MarkdownTableBlock(onLink, contentWidget);
            widget->updateBlock(block, style, selectable);
            return widget;
        }
        case detail::MarkdownBlock::Kind::ThematicBreak: {
            auto* divider = new layout::Divider(contentWidget);
            divider->setObjectName(QStringLiteral("fluentMarkdownDividerBlock"));
            return divider;
        }
        }
        return nullptr;
    }

    void
    updateBlockWidget(MarkdownView* owner, QWidget* widget, const detail::MarkdownBlock& block, const BlockStyle& style)
    {
        const bool selectable = owner->isTextSelectable();
        switch (block.kind) {
        case detail::MarkdownBlock::Kind::Heading:
            if (auto* w = dynamic_cast<MarkdownHeadingBlock*>(widget))
                w->updateBlock(block, style, selectable);
            break;
        case detail::MarkdownBlock::Kind::Paragraph:
            if (auto* w = dynamic_cast<MarkdownParagraphBlock*>(widget))
                w->updateBlock(block, style, selectable);
            break;
        case detail::MarkdownBlock::Kind::CodeFence:
            if (auto* codeBlock = qobject_cast<CodeBlock*>(widget)) {
                codeBlock->setLanguage(block.language);
                codeBlock->setCode(block.text);
                codeBlock->setWordWrap(owner->isCodeBlockWordWrapEnabled());
                codeBlock->setMaxVisibleLines(owner->codeBlockMaxVisibleLines());
            }
            break;
        case detail::MarkdownBlock::Kind::BlockQuote:
            if (auto* w = dynamic_cast<MarkdownQuoteBlock*>(widget))
                w->updateBlock(block, style, selectable);
            break;
        case detail::MarkdownBlock::Kind::List:
            if (auto* w = dynamic_cast<MarkdownListBlock*>(widget))
                w->updateBlock(block, style, selectable);
            break;
        case detail::MarkdownBlock::Kind::Table:
            if (auto* w = dynamic_cast<MarkdownTableBlock*>(widget))
                w->updateBlock(block, style, selectable);
            break;
        case detail::MarkdownBlock::Kind::ThematicBreak:
            break;
        }
    }

    void refreshBlockStyle(int idx, const BlockStyle& style, MarkdownView* owner)
    {
        const bool selectable = owner->isTextSelectable();
        QWidget* widget = blockWidgets.at(idx);
        switch (blocks.at(idx).kind) {
        case detail::MarkdownBlock::Kind::Heading:
            if (auto* w = dynamic_cast<MarkdownHeadingBlock*>(widget))
                w->refreshStyle(style, selectable);
            break;
        case detail::MarkdownBlock::Kind::Paragraph:
            if (auto* w = dynamic_cast<MarkdownParagraphBlock*>(widget))
                w->refreshStyle(style, selectable);
            break;
        case detail::MarkdownBlock::Kind::CodeFence:
            if (auto* codeBlock = qobject_cast<CodeBlock*>(widget)) {
                codeBlock->setWordWrap(owner->isCodeBlockWordWrapEnabled());
                codeBlock->setMaxVisibleLines(owner->codeBlockMaxVisibleLines());
                codeBlock->onThemeUpdated();
            }
            break;
        case detail::MarkdownBlock::Kind::BlockQuote:
            if (auto* w = dynamic_cast<MarkdownQuoteBlock*>(widget))
                w->refreshStyle(style, selectable);
            break;
        case detail::MarkdownBlock::Kind::List:
            if (auto* w = dynamic_cast<MarkdownListBlock*>(widget))
                w->refreshStyle(style, selectable);
            break;
        case detail::MarkdownBlock::Kind::Table:
            if (auto* w = dynamic_cast<MarkdownTableBlock*>(widget))
                w->refreshStyle(style, selectable);
            break;
        case detail::MarkdownBlock::Kind::ThematicBreak:
            if (auto* divider = qobject_cast<layout::Divider*>(widget))
                divider->onThemeUpdated();
            break;
        }
    }

    void refreshBlockStyles(MarkdownView* owner)
    {
        const auto style = buildInlineStyle(owner);
        for (int idx = 0; idx < blockWidgets.size() && idx < blocks.size(); ++idx)
            refreshBlockStyle(idx, style, owner);
        if (streamingFooter)
            streamingFooter->onThemeUpdated();
    }

    void refreshReferences(MarkdownView* owner, const QSet<Label*>& labels)
    {
        if (labels.isEmpty())
            return;
        const auto style = buildInlineStyle(owner);
        for (Label* label : labels)
            setRichText(label, references.source(label), style, owner->isTextSelectable());
        contentWidget->updateGeometry();
        owner->updateGeometry();
    }
};

MarkdownView::MarkdownView(QWidget* parent) : MarkdownView(QString(), parent) {}

MarkdownView::MarkdownView(const QString& markdown, QWidget* parent) : QWidget(parent), d(std::make_unique<Private>())
{
    setObjectName(QStringLiteral("fluentMarkdownView"));
    setAutoFillBackground(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(1, 1, 1, 1);
    outerLayout->setSpacing(0);

    d->scrollView = new MarkdownScrollContainer(this);
    outerLayout->addWidget(d->scrollView);

    d->contentWidget = new QWidget;
    d->contentWidget->setObjectName(QStringLiteral("fluentMarkdownContent"));
    d->contentWidget->setMinimumWidth(0);

    d->contentLayout = new QVBoxLayout(d->contentWidget);
    d->contentLayout->setContentsMargins(16, 14, 16, 14);
    d->contentLayout->setSpacing(10);

    d->streamingFooter = new StreamingIndicatorWidget(d->contentWidget);
    d->streamingFooter->setVisible(false);
    d->contentLayout->addWidget(d->streamingFooter);
    d->contentLayout->addStretch(1);

    d->scrollView->setContentWidget(d->contentWidget, WidgetOwnership::Owned);
    d->contentWidget->setAutoFillBackground(false);
    connect(d->scrollView->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        if (value < d->scrollView->verticalScrollBar()->maximum())
            d->followTail = false;
    });

    onThemeUpdated();
    if (!markdown.isEmpty())
        setMarkdown(markdown);
    else
        updateAccessibilitySummary();
}

MarkdownView::~MarkdownView() = default;

void MarkdownView::setMarkdown(const QString& markdown)
{
    if (m_markdown == markdown)
        return;
    applyMarkdown(markdown, false);
}

void MarkdownView::appendMarkdownChunk(const QString& chunk)
{
    if (chunk.isEmpty())
        return;
    applyMarkdown(chunk, true);
}

void MarkdownView::setStreaming(bool streaming)
{
    if (m_streaming == streaming)
        return;
    m_streaming = streaming;
    if (d->streamingFooter)
        d->streamingFooter->setStreamingActive(streaming);
    if (d->contentWidget)
        d->contentWidget->updateGeometry();
    updateGeometry();
    updateAccessibilitySummary();
    emit streamingChanged(m_streaming);
}

void MarkdownView::finishStreaming()
{
    setStreaming(false);
}

void MarkdownView::clear()
{
    // Publish the cleared registry before markdownChanged can install the next document.
    const bool hadCitations = !d->citations.isEmpty();
    d->citations.clear();
    const bool hadStreaming = m_streaming;
    if (hadStreaming) {
        m_streaming = false;
        if (d->streamingFooter)
            d->streamingFooter->setStreamingActive(false);
    }
    const QPointer<MarkdownView> guard(this);
    if (!m_markdown.isEmpty())
        applyMarkdown(QString(), false);
    else if (hadStreaming)
        updateAccessibilitySummary();
    if (guard && hadCitations && d->citations.isEmpty())
        emit citationsChanged();
    if (guard && hadStreaming && !m_streaming)
        emit streamingChanged(false);
}

void MarkdownView::copyAll()
{
    const QPointer<MarkdownView> guard(this);
    ::compatibility::detail::copyText(this, m_markdown, [guard](bool success) {
        if (guard)
            emit guard->copyFinished(success);
    });
}

void MarkdownView::setScrollable(bool scrollable)
{
    if (m_scrollable == scrollable)
        return;
    m_scrollable = scrollable;
    if (!scrollable)
        d->followTail = false;
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(!scrollable);
    setSizePolicy(policy);
    if (d->contentLayout) {
        if (!m_frameVisible && !m_scrollable)
            d->contentLayout->setContentsMargins(0, 0, 0, 0);
        else if (m_frameVisible)
            d->contentLayout->setContentsMargins(16, 14, 16, 14);
        d->contentLayout->setSpacing((!m_frameVisible && !m_scrollable) ? 6 : 10);
    }
    if (d->scrollView) {
        d->scrollView->setVerticalScrollMode(
            scrollable ? scrolling::ScrollView::ScrollMode::Auto : scrolling::ScrollView::ScrollMode::Disabled);
        d->scrollView->setVerticalScrollBarVisibility(scrollable
                ? scrolling::ScrollView::ScrollBarVisibility::Visible
                : scrolling::ScrollView::ScrollBarVisibility::Hidden);
        d->scrollView->syncContentGeometry();
        QSizePolicy scrollPolicy(QSizePolicy::Expanding, scrollable ? QSizePolicy::Expanding : QSizePolicy::Preferred);
        scrollPolicy.setHeightForWidth(!scrollable);
        d->scrollView->setSizePolicy(scrollPolicy);
        d->scrollView->updateGeometry();
    }
    updateGeometry();
    emit scrollableChanged(m_scrollable);
}

void MarkdownView::setAutoScrollOnStream(bool enabled)
{
    if (m_autoScrollOnStream == enabled)
        return;
    m_autoScrollOnStream = enabled;
    if (!enabled)
        d->followTail = false;
    emit autoScrollOnStreamChanged(m_autoScrollOnStream);
}

bool MarkdownView::setCitation(const QString& id, const QString& title)
{
    static const QRegularExpression validId(QStringLiteral("\\A[A-Za-z0-9._-]+\\z"));
    if (!validId.match(id).hasMatch())
        return false;
    if (d->citations.value(id) == title)
        return true;
    if (title.isEmpty())
        d->citations.remove(id);
    else
        d->citations.insert(id, title);
    d->refreshReferences(this, d->references.targets(id));
    emit citationsChanged();
    return true;
}

QString MarkdownView::citationTitle(const QString& id) const
{
    return d->citations.value(id);
}

void MarkdownView::clearCitations()
{
    if (d->citations.isEmpty())
        return;
    QSet<Label*> affected;
    for (auto it = d->citations.cbegin(); it != d->citations.cend(); ++it)
        affected.unite(d->references.targets(it.key()));
    d->citations.clear();
    d->refreshReferences(this, affected);
    emit citationsChanged();
}

void MarkdownView::setOpenExternalLinks(bool enabled)
{
    if (m_openExternalLinks == enabled)
        return;
    m_openExternalLinks = enabled;
    emit openExternalLinksChanged(m_openExternalLinks);
}

void MarkdownView::setTextSelectable(bool selectable)
{
    if (m_textSelectable == selectable)
        return;
    m_textSelectable = selectable;
    d->refreshBlockStyles(this);
    emit textSelectableChanged(m_textSelectable);
}

void MarkdownView::setCodeBlockWordWrap(bool enabled)
{
    if (m_codeBlockWordWrap == enabled)
        return;
    m_codeBlockWordWrap = enabled;
    for (QWidget* widget : std::as_const(d->blockWidgets)) {
        if (auto* codeBlock = qobject_cast<CodeBlock*>(widget))
            codeBlock->setWordWrap(enabled);
    }
    if (d->contentWidget)
        d->contentWidget->updateGeometry();
    updateGeometry();
    emit codeBlockWordWrapChanged(m_codeBlockWordWrap);
}

void MarkdownView::setCodeBlockMaxVisibleLines(int lines)
{
    const int normalized = qMax(0, lines);
    if (m_codeBlockMaxVisibleLines == normalized)
        return;
    m_codeBlockMaxVisibleLines = normalized;
    for (QWidget* widget : std::as_const(d->blockWidgets)) {
        if (auto* codeBlock = qobject_cast<CodeBlock*>(widget))
            codeBlock->setMaxVisibleLines(normalized);
    }
    if (d->contentWidget)
        d->contentWidget->updateGeometry();
    updateGeometry();
    emit codeBlockMaxVisibleLinesChanged(m_codeBlockMaxVisibleLines);
}

void MarkdownView::setFrameVisible(bool visible)
{
    if (m_frameVisible == visible)
        return;
    m_frameVisible = visible;
    if (layout()) {
        layout()->setContentsMargins(visible ? 1 : 0, visible ? 1 : 0, visible ? 1 : 0, visible ? 1 : 0);
    }
    if (d->contentLayout) {
        d->contentLayout->setContentsMargins(visible ? 16 : 0, visible ? 14 : 0, visible ? 16 : 0, visible ? 14 : 0);
        d->contentLayout->setSpacing((!visible && !m_scrollable) ? 6 : 10);
    }
    updateGeometry();
    update();
    emit frameVisibleChanged(m_frameVisible);
}

int MarkdownView::blockCount() const
{
    return d->blocks.size();
}

int MarkdownView::codeBlockCount() const
{
    return d->codeBlocks;
}

QString MarkdownView::plainText() const
{
    return detail::extractPlainText(d->blocks, d->buildInlineStyle(this));
}

void MarkdownView::onThemeUpdated()
{
    const auto& colors = themeColorsRef();
    if (property("fluentSurfaceColor").value<QColor>() != colors.bgLayer)
        setProperty("fluentSurfaceColor", colors.bgLayer);
    if (d->scrollView)
        d->scrollView->onThemeUpdated();
    d->refreshBlockStyles(this);
    update();
}

QSize MarkdownView::sizeHint() const
{
    if (m_scrollable)
        return QSize(560, 320);
    const int width = this->width() > 0 ? this->width() : 520;
    return QSize(520, heightForWidth(width));
}

QSize MarkdownView::minimumSizeHint() const
{
    if (m_scrollable)
        return QSize(220, 120);
    const int width = this->width() > 0 ? this->width() : 360;
    return QSize(140, qMax(20, heightForWidth(width)));
}

bool MarkdownView::hasHeightForWidth() const
{
    return !m_scrollable;
}

int MarkdownView::heightForWidth(int width) const
{
    const int outerH = m_frameVisible ? 2 : 0;
    const int innerW = qMax(1, width - (m_frameVisible ? 2 : 0));
    if (!d->contentWidget || !d->contentLayout)
        return outerH + (m_frameVisible ? 48 : 20);
    const int h = d->contentLayout->hasHeightForWidth()
        ? d->contentLayout->totalHeightForWidth(innerW)
        : d->contentLayout->totalSizeHint().height();
    return qMax(m_frameVisible ? 48 : 20, h + outerH);
}

void MarkdownView::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    if (!m_frameVisible)
        return;

    const auto& colors = themeColorsRef();
    painting::RoundedSurfacePaint surface;
    surface.fill = colors.bgLayer;
    surface.border = colors.strokeCard;
    surface.radius = themeRadius().control;

    QPainter painter(this);
    painting::paintRoundedSurface(painter, QRectF(rect()), surface);
}

void MarkdownView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (d->contentWidget && d->scrollView && d->scrollView->viewport()) {
        const int vw = qMax(1, d->scrollView->viewport()->width());
        if (d->contentWidget->width() != vw)
            d->contentWidget->updateGeometry();
    }
}

void MarkdownView::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event && event->type() == QEvent::EnabledChange)
        updateThemeForTree();
}

void MarkdownView::applyMarkdown(const QString& text, bool append)
{
    QScrollBar* bar = d->scrollView->verticalScrollBar();
    d->followTail = append && m_scrollable && m_autoScrollOnStream
        && (d->followTail || bar->value() >= bar->maximum() - 24);
    const int oldCount = blockCount();
    const int oldCodeCount = codeBlockCount();
    if (append)
        m_markdown.append(text);
    else
        m_markdown = text;
    // A partial line can change the previous block boundary (notably a table separator).
    reconcileBlocks(append ? qMax(0, oldCount - 2) : 0);
    updateAccessibilitySummary();
    if (!d->geometryPending) {
        d->geometryPending = true;
        QMetaObject::invokeMethod(
            this,
            [this]() {
                d->geometryPending = false;
                d->scrollView->syncContentGeometry();
                if (d->followTail) {
                    d->followTail = false;
                    QScrollBar* scrollBar = d->scrollView->verticalScrollBar();
                    scrollBar->setValue(scrollBar->maximum());
                }
            },
            Qt::QueuedConnection);
    }
    const QPointer<MarkdownView> guard(this);
    if (oldCount != blockCount())
        emit blockCountChanged(blockCount());
    if (guard && oldCodeCount != codeBlockCount())
        emit codeBlockCountChanged(codeBlockCount());
    if (guard)
        emit markdownChanged(m_markdown);
}

void MarkdownView::reconcileBlocks(int firstBlock)
{
    const qsizetype offset = firstBlock ? d->blocks.at(firstBlock).sourceStart : 0;
    auto tail = detail::parseMarkdownBlocks(m_markdown.mid(offset));
    for (auto& block : tail)
        block.sourceStart += offset;
    int prefix = firstBlock;
    while (prefix < d->blocks.size() && prefix - firstBlock < tail.size()
        && d->blocks.at(prefix) == tail.at(prefix - firstBlock)) {
        d->blocks[prefix].sourceStart = tail.at(prefix - firstBlock).sourceStart;
        ++prefix;
    }
    // Keep the stable prefix and replace metadata only for the changed suffix.
    while (d->blocks.size() > prefix) {
        if (d->blocks.constLast().kind == detail::MarkdownBlock::Kind::CodeFence)
            --d->codeBlocks;
        d->blocks.removeLast();
    }
    if (d->firstHeading >= prefix)
        d->firstHeading = -1;
    for (int i = prefix - firstBlock; i < tail.size(); ++i) {
        auto& block = tail[i];
        if (block.kind == detail::MarkdownBlock::Kind::CodeFence)
            ++d->codeBlocks;
        if (d->firstHeading < 0 && block.kind == detail::MarkdownBlock::Kind::Heading && !block.text.isEmpty())
            d->firstHeading = d->blocks.size();
        d->blocks.append(std::move(block));
    }
    const auto style = d->buildInlineStyle(this);
    // Update changed tail blocks in place whenever the block kind matches so streaming
    // paragraphs and unclosed CodeBlocks keep their widget identity cleanly.
    int reuseCount = prefix;
    while (reuseCount < d->blockWidgets.size() && reuseCount < d->blocks.size()
        && d->widgetKinds.at(reuseCount) == d->blocks.at(reuseCount).kind) {
        d->updateBlockWidget(this, d->blockWidgets.at(reuseCount), d->blocks.at(reuseCount), style);
        ++reuseCount;
    }

    while (d->blockWidgets.size() > reuseCount) {
        QWidget* oldWidget = d->blockWidgets.takeLast();
        d->widgetKinds.removeLast();
        if (d->contentLayout)
            d->contentLayout->removeWidget(oldWidget);
        delete oldWidget;
    }

    for (int idx = reuseCount; idx < d->blocks.size(); ++idx) {
        const detail::MarkdownBlock& block = d->blocks.at(idx);
        QWidget* created = d->createBlockWidget(this, block, style);
        if (!created)
            continue;
        d->blockWidgets.append(created);
        d->widgetKinds.append(block.kind);
        if (d->contentLayout && d->streamingFooter) {
            d->contentLayout->insertWidget(idx, created);
        }
    }

    if (d->contentWidget)
        d->contentWidget->updateGeometry();
    updateGeometry();
}

void MarkdownView::updateThemeForTree()
{
    onThemeUpdated();
}

void MarkdownView::updateAccessibilitySummary()
{
    const QString title = d->firstHeading < 0 ? QStringLiteral("Markdown content") : d->blocks.at(d->firstHeading).text;
    setAccessibleName(title);
    setAccessibleDescription(QStringLiteral("%1 blocks, %2 code blocks%3")
            .arg(d->blocks.size())
            .arg(codeBlockCount())
            .arg(m_streaming ? QStringLiteral(", streaming") : QString()));
}

} // namespace fluent::textfields
