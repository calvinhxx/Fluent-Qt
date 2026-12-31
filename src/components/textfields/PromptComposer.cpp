#include "PromptComposer.h"
#include "components/foundation/private/FocusCue_p.h"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFocusEvent>
#include <QFont>
#include <QHash>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QResizeEvent>
#include <QSet>
#include <QSignalBlocker>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextLayout>
#include <QUrl>
#include <QVBoxLayout>
#include <QtGlobal>
#include <algorithm>

#include "compatibility/AccessibilityCompat.h"
#include "components/status_info/private/ToolTipService_p.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/ComboBox.h"
#include "components/foundation/FontIcon.h"
#include "components/foundation/private/DpiPaintMetrics_p.h"
#include "components/foundation/private/SurfacePainter_p.h"
#include "components/layout/FlexLayout.h"
#include "components/textfields/Label.h"
#include "components/textfields/TextEdit.h"
#include "design/Typography.h"

namespace fluent::textfields {

namespace {

constexpr qreal kCardRadius = 10.0;
constexpr qreal kChipRadius = 6.0;
constexpr int kOuterMarginH = 12;
constexpr int kOuterMarginV = 10;
constexpr int kRootSpacing = 6;
constexpr int kChipIconSize = 13;
constexpr int kActionButtonHeight = 32;
constexpr int kComboButtonHeight = 30;
constexpr int kMaxChipWidth = 280;

QColor blendedOverlay(const QColor& base, const QColor& tint, qreal alphaRatio)
{
    const qreal t = qBound(0.0, alphaRatio, 1.0);
    return QColor::fromRgbF(base.redF() + (tint.redF() - base.redF()) * t,
        base.greenF() + (tint.greenF() - base.greenF()) * t, base.blueF() + (tint.blueF() - base.blueF()) * t, 1.0);
}

QList<QUrl> extractLocalFileUrls(const QMimeData* mime)
{
    QList<QUrl> urls;
    if (!mime || !mime->hasUrls())
        return urls;
    for (const QUrl& url : mime->urls()) {
        if (url.isLocalFile())
            urls.append(url);
    }
    return urls;
}

class CompactHintLabel final : public Label {
public:
    explicit CompactHintLabel(QWidget* parent = nullptr) : Label(parent) {}
    QSize minimumSizeHint() const override { return QSize(0, Label::minimumSizeHint().height()); }
};

class BadgePill final : public QWidget {
public:
    BadgePill(const PromptComposer* host, const QString& text, QWidget* parent = nullptr)
        : QWidget(parent), m_host(host)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(6, 1, 6, 1);
        layout->setSpacing(0);
        m_label = new Label(text, this);
        m_label->setTextFormat(Qt::PlainText);
        m_label->setFluentTypography(Typography::FontRole::Caption);
        QFont f = m_label->font();
        f.setPixelSize(11);
        f.setWeight(QFont::Medium);
        m_label->setFont(f);
        layout->addWidget(m_label);
        refreshColors();
    }

    void setText(const QString& text) { m_label->setText(text); }

    void refreshColors()
    {
        if (!m_host || !m_label)
            return;
        const auto& c = m_host->themeColorsRef();
        const bool isDark = m_host->effectiveThemeUsesDarkAppearance();
        m_bg = c.accentDefault;
        m_bg.setAlpha(isDark ? 46 : 26);
        if (m_label) {
            m_label->setTextColorRole(
                m_host->isEnabled() ? Label::TextColorRole::Accent : Label::TextColorRole::Disabled);
        }
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painting::RoundedSurfacePaint surface;
        surface.fill = m_bg;
        surface.radius = 4.0;
        painting::paintRoundedSurface(painter, QRectF(rect()), surface);
    }

private:
    const PromptComposer* m_host = nullptr;
    Label* m_label = nullptr;
    QColor m_bg;
};

class AttachmentChip final : public QAbstractButton {
public:
    AttachmentChip(PromptComposer* owner, const PromptAttachment& attachment, int index, QWidget* parent)
        : QAbstractButton(parent), m_owner(owner), m_index(index)
    {
        setObjectName(QStringLiteral("PromptComposerAttachmentChip"));
        setAttribute(Qt::WA_Hover);
        setAttribute(Qt::WA_TranslucentBackground);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setMaximumWidth(kMaxChipWidth);
        auto* row = new QHBoxLayout(this);
        row->setSpacing(5);
        m_icon = new FontIcon(Typography::Icons::Document, this);
        m_icon->setIconSize(kChipIconSize);
        m_icon->setFixedSize(kChipIconSize, kChipIconSize);
        m_icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(m_icon, 0, Qt::AlignVCenter);
        m_label = new Label(this);
        m_label->setTextFormat(Qt::PlainText);
        m_label->setFluentTypography(Typography::FontRole::Caption);
        m_label->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(m_label, 0, Qt::AlignVCenter);

        m_removeButton = new basicinput::Button(this);
        m_removeButton->setObjectName(QStringLiteral("PromptComposerChipRemoveButton"));
        m_removeButton->setFluentStyle(basicinput::Button::Subtle);
        m_removeButton->setFluentSize(basicinput::Button::Small);
        m_removeButton->setFluentLayout(basicinput::Button::IconOnly);
        m_removeButton->setIconGlyph(Typography::Icons::Dismiss, Typography::IconSize::Compact);
        m_removeButton->setFixedSize(24, 24);
        m_removeButton->setFocusPolicy(Qt::TabFocus);
        status_info::detail::ToolTipService::setHelp(m_removeButton,
            QCoreApplication::translate("AttachmentChip", "Remove attachment"));
        row->addWidget(m_removeButton, 0, Qt::AlignVCenter);
        connect(m_removeButton, &basicinput::Button::clicked, this, [this]() {
            if (m_owner)
                m_owner->removeAttachment(m_index);
        });
        connect(this, &QAbstractButton::clicked, this, [this]() {
            if (m_owner)
                emit m_owner->attachmentClicked(m_index);
        });
        setAttachment(attachment);
    }

    void setIndex(int index) { m_index = index; }
    QWidget* removeButton() const { return m_removeButton; }

    void setAttachment(const PromptAttachment& attachment)
    {
        m_attachment = attachment;
        m_label->setText(attachment.label);
        setAccessibleName(attachment.label);
        const QString description = attachment.detail.isEmpty() ? attachment.sourceUrl.toString() : attachment.detail;
        setAccessibleDescription(description);
        status_info::detail::ToolTipService::setHelp(this, description.isEmpty() ? attachment.label : description);
        m_removeButton->setAccessibleName(
            QCoreApplication::translate("AttachmentChip", "Remove %1").arg(attachment.label));
        auto* row = static_cast<QHBoxLayout*>(layout());
        const int verticalInset = attachment.removable ? 1 : 3;
        row->setContentsMargins(8, verticalInset, attachment.removable ? 2 : 8, verticalInset);
        if (!attachment.badgeText.isEmpty() && !m_badge) {
            m_badge = new BadgePill(m_owner, attachment.badgeText, this);
            row->insertWidget(2, m_badge, 0, Qt::AlignVCenter);
        }
        if (m_badge) {
            m_badge->setText(attachment.badgeText);
            m_badge->setVisible(!attachment.badgeText.isEmpty());
        }
        refreshTheme();
        refreshRemoval();
    }

    void refreshRemoval()
    {
        const bool canRemove = m_attachment.removable && m_owner && m_owner->isEnabled() && !m_owner->isReadOnly()
            && !m_owner->isGenerating();
        m_removeButton->setVisible(canRemove);
        m_removeButton->setEnabled(canRemove);
    }

    void refreshTheme()
    {
        const auto& colors = m_owner->themeColorsRef();
        const bool enabled = m_owner->isEnabled();
        m_icon->setColor(enabled ? colors.textSecondary : colors.textDisabled);
        m_label->setTextColorRole(enabled ? Label::TextColorRole::Primary : Label::TextColorRole::Disabled);
        const int textWidth = QFontMetrics(m_label->font()).horizontalAdvance(m_attachment.label) + 4;
        m_label->setFixedWidth(qMin(185, textWidth));
        m_label->setTextElideMode(textWidth > 185 ? Qt::ElideMiddle : Qt::ElideNone);
        if (m_badge)
            m_badge->refreshColors();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (!m_owner)
            return;
        const auto& c = m_owner->themeColorsRef();
        painting::RoundedSurfacePaint surface;
        surface.border = c.strokeDefault;
        if (!isEnabled()) {
            surface.fill = c.controlDisabled;
            surface.border = c.strokeDivider;
        } else if (isDown()) {
            surface.fill = c.controlTertiary;
        } else if (underMouse()) {
            surface.fill = c.controlSecondary;
        } else {
            surface.fill = m_owner->effectiveThemeUsesDarkAppearance() ? c.controlSecondary : c.bgLayer;
        }
        const bool cue = hasFocus() && m_keyboardFocus;
        surface.borderWidth = cue ? 2.0 : 1.0;
        if (cue)
            surface.border = c.strokeFocusOuter;
        surface.radius = kChipRadius;
        QPainter painter(this);
        painting::paintRoundedSurface(painter, QRectF(rect()), surface);
    }

    void focusInEvent(QFocusEvent* event) override
    {
        const auto reason = event->reason();
        if (reason != Qt::ActiveWindowFocusReason && reason != Qt::PopupFocusReason)
            m_keyboardFocus = ::fluent::detail::keyboardFocusReason(reason);
        QAbstractButton::focusInEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        m_keyboardFocus = false;
        QAbstractButton::mousePressEvent(event);
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        m_keyboardFocus = true;
        update();
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
            && (event->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
            event->accept();
            if (!event->isAutoRepeat())
                click();
            return;
        }
        QAbstractButton::keyPressEvent(event);
    }

private:
    QPointer<PromptComposer> m_owner;
    PromptAttachment m_attachment;
    int m_index;
    FontIcon* m_icon;
    Label* m_label;
    BadgePill* m_badge = nullptr;
    basicinput::Button* m_removeButton;
    bool m_keyboardFocus = false;
};

} // namespace

PromptAttachment::PromptAttachment(const QString& labelValue,
    const QString& badgeValue,
    const QString& detailValue,
    const QString& idValue,
    const QUrl& urlValue,
    bool removableValue)
    : id(idValue), label(labelValue), detail(detailValue), badgeText(badgeValue), sourceUrl(urlValue),
      removable(removableValue)
{}

bool PromptAttachment::operator==(const PromptAttachment& other) const
{
    return id == other.id && label == other.label && detail == other.detail && badgeText == other.badgeText
        && sourceUrl == other.sourceUrl && removable == other.removable;
}

struct PromptComposer::Private {
    PromptComposer* q = nullptr;
    QVBoxLayout* rootLayout = nullptr;

    QWidget* attachmentStrip = nullptr;
    layout::FlexLayout* attachmentLayout = nullptr;
    QVector<PromptAttachment> attachments;
    QVector<AttachmentChip*> chipWidgets;
    QSet<QString> automaticIds;
    quint64 nextGeneratedId = 1;

    TextEdit* editor = nullptr;
    QPointer<QTextEdit> innerEditor;
    QPointer<QWidget> innerViewport;

    QHBoxLayout* toolbarLayout = nullptr;
    basicinput::Button* attachButton = nullptr;
    basicinput::ComboBox* modeCombo = nullptr;
    bool followUpEnabled = false;
    QPointer<QWidget> modeWidget;
    QMetaObject::Connection modeDestroyed;
    QPointer<QWidget> modeHost;
    Label* hintLabel = nullptr;
    Label* counterLabel = nullptr;
    basicinput::Button* actionButton = nullptr;

    bool editorFocused = false;
    bool dragActive = false;
    bool cachedCanSubmit = false;
    bool prevOverLimit = false;
    bool hasPromptText = false;
    QString lastNotifiedMode;

    QString newAttachmentId(const QSet<QString>& reservedIds)
    {
        QString candidate;
        do {
            candidate = QStringLiteral("attachment-%1").arg(nextGeneratedId++);
        } while (reservedIds.contains(candidate));
        return candidate;
    }

    void notifyCurrentMode()
    {
        const QString mode = q->m_currentMode;
        if (lastNotifiedMode != mode) {
            lastNotifiedMode = mode;
            emit q->currentModeChanged(mode);
        }
    }

    int textLength() const { return innerEditor ? innerEditor->document()->characterCount() - 1 : 0; }

    void updateTextState()
    {
        hasPromptText = false;
        if (!innerEditor)
            return;
        for (auto block = innerEditor->document()->begin(); block.isValid(); block = block.next()) {
            const QString text = block.text();
            if (std::any_of(text.cbegin(), text.cend(), [](QChar ch) { return !ch.isSpace(); })) {
                hasPromptText = true;
                return;
            }
        }
    }

    int findAttachmentIndex(const QString& id) const
    {
        if (id.isEmpty())
            return -1;
        for (int i = 0; i < attachments.size(); ++i) {
            if (attachments.at(i).id == id)
                return i;
        }
        return -1;
    }

    bool isOverLimit() const { return q->m_maxLength > 0 && textLength() > q->m_maxLength; }

    bool computeCanSubmit() const
    {
        if (!q->isEnabled() || q->m_generating || q->m_readOnly || isOverLimit())
            return false;
        return hasPromptText || !attachments.isEmpty();
    }

    QString resolvedHintText(bool concise = false) const
    {
        if (!q->m_footerHint.isEmpty())
            return q->m_footerHint;
        if (dragActive) {
            return concise
                ? QCoreApplication::translate("fluent::textfields::PromptComposer", "Drop files")
                : QCoreApplication::translate("fluent::textfields::PromptComposer", "Drop files to attach");
        }
        if (q->m_generating) {
            return concise
                ? QCoreApplication::translate("fluent::textfields::PromptComposer", "Generating...")
                : QCoreApplication::translate("fluent::textfields::PromptComposer", "Generating response...");
        }
        if (q->m_submitBehavior == SubmitBehavior::CtrlEnterSubmits) {
            return concise
                ? QCoreApplication::translate("fluent::textfields::PromptComposer", "Ctrl+Enter")
                : QCoreApplication::translate("fluent::textfields::PromptComposer", "Ctrl+Enter to send");
        }
        return concise
            ? QCoreApplication::translate("fluent::textfields::PromptComposer", "Enter to send")
            : QCoreApplication::translate("fluent::textfields::PromptComposer",
                  "Enter to send · Shift+Enter for newline");
    }

    bool syncCanSubmit(bool announceLimitTransition = false)
    {
        const QPointer<PromptComposer> guard(q);
        const bool over = isOverLimit();
        const bool announce = announceLimitTransition && over && !prevOverLimit && q->isVisible();
        prevOverLimit = over;
        const bool can = computeCanSubmit();
        actionButton->setEnabled(q->m_generating ? q->isEnabled() : can);
        if (cachedCanSubmit != can) {
            cachedCanSubmit = can;
            emit q->canSubmitChanged(can);
        }
        if (guard && announce && isOverLimit()) {
            fluentSendAccessibleAnnouncement(q,
                QCoreApplication::translate("fluent::textfields::PromptComposer",
                    "Prompt exceeds maximum length of %1 characters")
                    .arg(q->m_maxLength),
                FluentAccessibleAnnouncementPoliteness::Polite);
        }
        return !guard.isNull();
    }

    void replaceAttachments(QVector<PromptAttachment> next)
    {
        QHash<QString, int> previous;
        for (int i = 0; i < attachments.size(); ++i)
            previous.insert(attachments.at(i).id, i);
        QVector<AttachmentChip*> nextChips;
        nextChips.reserve(next.size());
        for (int i = 0; i < next.size(); ++i) {
            const auto& item = next.at(i);
            const auto it = previous.find(item.id);
            AttachmentChip* chip;
            if (it == previous.end()) {
                chip = new AttachmentChip(q, item, i, attachmentStrip);
            } else {
                const int index = it.value();
                previous.erase(it);
                chip = chipWidgets.at(index);
                chip->setIndex(i);
                if (attachments.at(index) != item)
                    chip->setAttachment(item);
            }
            nextChips.append(chip);
        }

        int prefix = 0;
        while (
            prefix < chipWidgets.size() && prefix < nextChips.size() && chipWidgets.at(prefix) == nextChips.at(prefix))
            ++prefix;
        for (int i = chipWidgets.size() - 1; i >= prefix; --i)
            delete attachmentLayout->takeAt(i);
        for (int index : previous) {
            auto* chip = chipWidgets.at(index);
            chip->hide();
            chip->setParent(nullptr);
            chip->deleteLater();
        }
        for (int i = prefix; i < nextChips.size(); ++i) {
            auto* chip = nextChips.at(i);
            attachmentLayout->addWidget(chip);
            chip->show();
            if (i > 0)
                QWidget::setTabOrder(nextChips.at(i - 1)->removeButton(), chip);
            QWidget::setTabOrder(chip, chip->removeButton());
        }
        if (!nextChips.isEmpty() && prefix < nextChips.size())
            QWidget::setTabOrder(nextChips.last()->removeButton(), editor);
        chipWidgets = std::move(nextChips);
        attachments = std::move(next);
        const bool hasAttachments = !attachments.isEmpty();
        attachmentStrip->setVisible(hasAttachments);
        QSizePolicy pol = q->sizePolicy();
        pol.setHeightForWidth(hasAttachments);
        q->setSizePolicy(pol);
        q->updateGeometry();
    }

    bool refreshAttachmentState()
    {
        const QPointer<PromptComposer> guard(q);
        refreshAccessibleDescription();
        return guard && syncCanSubmit();
    }

    void refreshCounter()
    {
        if (!counterLabel)
            return;
        const bool showCounter = q->m_maxLength > 0;
        counterLabel->setVisible(showCounter);
        if (!showCounter)
            return;

        const int len = textLength();
        counterLabel->setText(QStringLiteral("%1 / %2").arg(len).arg(q->m_maxLength));
        const auto& c = q->themeColorsRef();
        if (!q->isEnabled()) {
            counterLabel->setTextColorRole(Label::TextColorRole::Disabled);
        } else if (len > q->m_maxLength) {
            counterLabel->setTextColorRole(Label::TextColorRole::Critical);
        } else if (qint64(len) * 10 >= qint64(q->m_maxLength) * 9) {
            counterLabel->setTextColorRole(Label::TextColorRole::Default);
            counterLabel->setStyleSheet(
                QStringLiteral("color: %1; background: transparent;").arg(c.systemCaution.name(QColor::HexArgb)));
        } else {
            counterLabel->setTextColorRole(Label::TextColorRole::Secondary);
        }
    }

    void refreshHintVisibility(int widthHint = -1)
    {
        if (!hintLabel)
            return;
        if (!q->m_footerHintVisible) {
            hintLabel->setVisible(false);
            return;
        }

        const int effectiveWidth = widthHint >= 0 ? widthHint : q->width();
        const QString fullText = resolvedHintText(false);
        if (fullText.isEmpty()) {
            hintLabel->setVisible(false);
            return;
        }

        if (effectiveWidth <= 0) {
            hintLabel->setMaximumWidth(QWIDGETSIZE_MAX);
            hintLabel->setTextElideMode(Qt::ElideNone);
            hintLabel->setText(fullText);
            hintLabel->setVisible(true);
            return;
        }

        const QMargins m = rootLayout ? rootLayout->contentsMargins() : QMargins();
        const int innerW = qMax(0, effectiveWidth - m.left() - m.right());
        const int spacing = toolbarLayout ? qMax(0, toolbarLayout->spacing()) : 8;

        int usedW = 0;
        auto addWidth = [&](const QWidget* w, bool visible) {
            if (!w || !visible)
                return;
            const int ww = qMax(w->minimumSizeHint().width(), w->sizeHint().width());
            if (usedW > 0)
                usedW += spacing;
            usedW += ww;
        };
        addWidth(attachButton, q->m_attachButtonVisible);
        addWidth(modeCombo, !modeWidget && !q->m_modeOptions.isEmpty());
        if (modeWidget)
            addWidth(modeWidget, true);
        addWidth(counterLabel, q->m_maxLength > 0);
        addWidth(actionButton, true);

        const int available = innerW - usedW - (usedW > 0 ? spacing : 0);
        const QFontMetrics fm(hintLabel->font());

        if (!q->m_footerHint.isEmpty()) {
            if (available < 48) {
                hintLabel->setVisible(false);
                return;
            }
            const bool needsElide = fm.horizontalAdvance(q->m_footerHint) + 6 > available;
            hintLabel->setMaximumWidth(available);
            hintLabel->setTextElideMode(needsElide ? Qt::ElideRight : Qt::ElideNone);
            hintLabel->setText(q->m_footerHint);
            hintLabel->setVisible(true);
            return;
        }

        if (fm.horizontalAdvance(fullText) + 6 <= available) {
            hintLabel->setMaximumWidth(available);
            hintLabel->setTextElideMode(Qt::ElideNone);
            hintLabel->setText(fullText);
            hintLabel->setVisible(true);
            return;
        }

        const QString conciseText = resolvedHintText(true);
        if (fm.horizontalAdvance(conciseText) + 6 <= available) {
            hintLabel->setMaximumWidth(available);
            hintLabel->setTextElideMode(Qt::ElideNone);
            hintLabel->setText(conciseText);
            hintLabel->setVisible(true);
            return;
        }

        hintLabel->setVisible(false);
    }

    void refreshActionButton()
    {
        if (!actionButton)
            return;

        const bool generating = q->m_generating;
        const QString label = generating ? q->m_stopButtonText : q->m_sendButtonText;
        const QString name = !label.isEmpty() ? label
            : generating
            ? PromptComposer::tr("Stop generating")
            : PromptComposer::tr("Send prompt");
        actionButton->setFluentStyle(generating ? basicinput::Button::Standard : basicinput::Button::Accent);
        actionButton->setCriticalOnHover(generating);
        actionButton->setIconGlyph(generating ? Typography::Icons::Stop : Typography::Icons::Send,
            Typography::IconSize::Standard);
        actionButton->setFluentLayout(label.isEmpty() ? basicinput::Button::IconOnly : basicinput::Button::IconBefore);
        actionButton->setText(label);
        actionButton->setMinimumSize(label.isEmpty() ? kActionButtonHeight : 0, kActionButtonHeight);
        actionButton->setMaximumSize(label.isEmpty() ? kActionButtonHeight : QWIDGETSIZE_MAX, kActionButtonHeight);
        status_info::detail::ToolTipService::setHelp(actionButton, name);
        actionButton->setAccessibleName(name);
    }

    void refreshAccessibleDescription()
    {
        QStringList descParts;
        if (q->m_generating)
            descParts.append(QCoreApplication::translate("fluent::textfields::PromptComposer", "Generating"));
        else if (q->m_readOnly)
            descParts.append(QCoreApplication::translate("fluent::textfields::PromptComposer", "Read-only"));
        if (!attachments.isEmpty()) {
            descParts.append(QCoreApplication::translate("fluent::textfields::PromptComposer", "%1 attachments")
                    .arg(attachments.size()));
        }
        if (q->m_maxLength > 0) {
            descParts.append(QCoreApplication::translate("fluent::textfields::PromptComposer", "%1 of %2 characters")
                    .arg(textLength())
                    .arg(q->m_maxLength));
        }
        const QString desc = descParts.join(QStringLiteral(", "));
        if (q->accessibleDescription() != desc) {
            q->setAccessibleDescription(desc);
            fluentNotifyAccessibleDescriptionChanged(q);
        }
    }

    void releaseModeHost()
    {
        QObject::disconnect(modeDestroyed);
        if (modeWidget)
            modeWidget->removeEventFilter(q);
        modeWidget.clear();
        if (auto* host = modeHost.data()) {
            modeHost.clear();
            toolbarLayout->removeWidget(host);
            // Defer deletion of the host so moving or reinstalling its child keeps the control alive.
            host->deleteLater();
            host->hide();
        }
    }

    void restoreModeSelector()
    {
        releaseModeHost();
        modeCombo->setVisible(!q->m_modeOptions.isEmpty());
        refreshHintVisibility();
        q->updateGeometry();
    }

    bool refreshToolbarAndAccessibility()
    {
        const bool enabled = q->isEnabled();
        const bool editable = enabled && !q->m_readOnly && !q->m_generating;

        if (attachButton) {
            attachButton->setVisible(q->m_attachButtonVisible);
            attachButton->setEnabled(editable);
        }
        if (modeCombo) {
            const bool hasModes = !q->m_modeOptions.isEmpty();
            modeCombo->setVisible(hasModes && !modeWidget);
            if (modeHost)
                modeHost->setEnabled(editable);
            modeCombo->setEnabled(editable);
        }
        if (editor) {
            editor->setReadOnly(q->m_readOnly);
            editor->setEnabled(enabled);
        }

        refreshCounter();
        refreshActionButton();
        for (auto* chip : chipWidgets)
            chip->refreshRemoval();
        refreshHintVisibility();
        return refreshAttachmentState();
    }

    void syncLayoutMargins()
    {
        if (!rootLayout)
            return;
        if (q->m_frameVisible)
            rootLayout->setContentsMargins(kOuterMarginH, kOuterMarginV, kOuterMarginH, kOuterMarginV);
        else
            rootLayout->setContentsMargins(0, 0, 0, 0);
    }

    bool canAcceptFileDrop() const
    {
        return q->m_fileDropEnabled && q->isEnabled() && !q->m_readOnly && !q->m_generating;
    }

    void setDragActive(bool active)
    {
        if (dragActive == active)
            return;
        dragActive = active;
        refreshHintVisibility();
        q->update();
    }
};

PromptComposer::PromptComposer(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>())
{
    d->q = this;

    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_Hover);
    setAcceptDrops(true);
    setAccessibleName(tr("Prompt composer"));

    QSizePolicy rootPolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    rootPolicy.setHeightForWidth(false);
    setSizePolicy(rootPolicy);

    d->rootLayout = new QVBoxLayout(this);
    d->rootLayout->setSpacing(kRootSpacing);
    d->syncLayoutMargins();

    d->attachmentStrip = new QWidget(this);
    d->attachmentStrip->setObjectName(QStringLiteral("PromptComposerAttachmentStrip"));
    QSizePolicy stripPolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    stripPolicy.setHeightForWidth(true);
    d->attachmentStrip->setSizePolicy(stripPolicy);
    d->attachmentLayout = new layout::FlexLayout(d->attachmentStrip);
    d->attachmentLayout->setDirection(layout::FlexLayout::Direction::Row);
    d->attachmentLayout->setWrap(layout::FlexLayout::Wrap::Wrap);
    d->attachmentLayout->setRowGap(6);
    d->attachmentLayout->setColumnGap(6);
    d->attachmentLayout->setContentsMargins(0, 0, 0, 2);
    d->attachmentStrip->hide();
    d->rootLayout->addWidget(d->attachmentStrip);

    d->editor = new TextEdit(this);
    d->editor->setObjectName(QStringLiteral("PromptComposerEditor"));
    d->editor->setFrameVisible(false);
    d->editor->setAutoResizeEnabled(true);
    d->editor->setFontRole(Typography::FontRole::Body);
    d->editor->setLineHeight(Typography::LineHeight::Body + 4);
    d->editor->setMinVisibleLines(m_minVisibleLines);
    d->editor->setMaxVisibleLines(m_maxVisibleLines);
    d->editor->setContentMargins(QMargins(2, 2, 2, 2));
    d->editor->setPlaceholderText(m_placeholderText);
    d->editor->setTabChangesFocus(true);
    d->rootLayout->addWidget(d->editor);

    setFocusPolicy(Qt::StrongFocus);
    setFocusProxy(d->editor);

    d->editor->installEventFilter(this);
    d->innerEditor = qobject_cast<QTextEdit*>(d->editor->focusProxy());
    if (d->innerEditor) {
        d->innerEditor->setAccessibleName(tr("Prompt"));
        d->innerEditor->installEventFilter(this);
        d->innerViewport = d->innerEditor->viewport();
        if (d->innerViewport)
            d->innerViewport->installEventFilter(this);
    }

    connect(d->editor, &TextEdit::textChanged, this, [this]() {
        const QPointer<PromptComposer> guard(this);
        d->updateTextState();
        d->refreshCounter();
        d->refreshAccessibleDescription();
        if (guard && d->syncCanSubmit(true))
            emit textChanged();
    });

    d->toolbarLayout = new QHBoxLayout();
    d->toolbarLayout->setContentsMargins(0, 2, 0, 0);
    d->toolbarLayout->setSpacing(8);

    d->attachButton = new basicinput::Button(this);
    d->attachButton->setObjectName(QStringLiteral("PromptComposerAttachButton"));
    d->attachButton->setFluentStyle(basicinput::Button::Subtle);
    d->attachButton->setFluentSize(basicinput::Button::Small);
    d->attachButton->setFluentLayout(basicinput::Button::IconOnly);
    d->attachButton->setIconGlyph(Typography::Icons::Add, Typography::IconSize::Standard);
    d->attachButton->setFixedSize(kActionButtonHeight, kActionButtonHeight);
    d->attachButton->setFocusPolicy(Qt::TabFocus);
    status_info::detail::ToolTipService::setHelp(d->attachButton, tr("Attach files"));
    d->attachButton->setAccessibleName(tr("Attach files"));
    connect(d->attachButton, &basicinput::Button::clicked, this, [this]() {
        if (isEnabled() && !m_readOnly && !m_generating)
            emit attachRequested();
    });
    d->toolbarLayout->addWidget(d->attachButton, 0, Qt::AlignVCenter);

    d->modeCombo = new basicinput::ComboBox(this);
    d->modeCombo->setObjectName(QStringLiteral("PromptComposerModeCombo"));
    d->modeCombo->setFontRole(Typography::FontRole::Caption);
    d->modeCombo->setContentPaddingH(10);
    d->modeCombo->setContentPaddingV(4);
    d->modeCombo->setFixedHeight(kComboButtonHeight);
    d->modeCombo->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    d->modeCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    d->modeCombo->setAccessibleName(tr("Model or mode"));
    d->modeCombo->hide();
    connect(d->modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0 || index >= m_modeOptions.size())
            return;
        const QString chosen = m_modeOptions.at(index);
        if (m_currentMode == chosen)
            return;
        m_currentMode = chosen;
        d->notifyCurrentMode();
    });
    d->toolbarLayout->addWidget(d->modeCombo, 0, Qt::AlignVCenter);

    d->toolbarLayout->addStretch(1);

    d->hintLabel = new CompactHintLabel(this);
    d->hintLabel->setObjectName(QStringLiteral("PromptComposerHintLabel"));
    d->hintLabel->setTextFormat(Qt::PlainText);
    d->hintLabel->setTextElideMode(Qt::ElideRight);
    d->hintLabel->setFluentTypography(Typography::FontRole::Caption);
    d->hintLabel->setTextColorRole(Label::TextColorRole::Secondary);
    d->hintLabel->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    d->toolbarLayout->addWidget(d->hintLabel, 0, Qt::AlignVCenter);

    d->counterLabel = new Label(this);
    d->counterLabel->setObjectName(QStringLiteral("PromptComposerCounterLabel"));
    d->counterLabel->setTextFormat(Qt::PlainText);
    d->counterLabel->setFluentTypography(Typography::FontRole::Caption);
    d->counterLabel->hide();
    d->toolbarLayout->addWidget(d->counterLabel, 0, Qt::AlignVCenter);

    d->actionButton = new basicinput::Button(this);
    d->actionButton->setObjectName(QStringLiteral("PromptComposerActionButton"));
    d->actionButton->setFluentSize(basicinput::Button::Small);
    d->actionButton->setFocusPolicy(Qt::TabFocus);
    connect(d->actionButton, &basicinput::Button::clicked, this, [this]() {
        if (m_generating)
            requestStop();
        else
            submit();
    });
    d->toolbarLayout->addWidget(d->actionButton, 0, Qt::AlignVCenter);

    d->rootLayout->addLayout(d->toolbarLayout);

    onThemeUpdated();
    d->refreshToolbarAndAccessibility();
}

PromptComposer::PromptComposer(const QString& placeholder, QWidget* parent) : PromptComposer(parent)
{
    setPlaceholderText(placeholder);
}

PromptComposer::~PromptComposer()
{
    QObject::disconnect(d->modeDestroyed);
    if (d->modeWidget)
        d->modeWidget->removeEventFilter(this);
}

QString PromptComposer::text() const
{
    return d->editor ? d->editor->toPlainText() : QString();
}

void PromptComposer::setText(const QString& text)
{
    if (!d->editor || d->editor->toPlainText() == text)
        return;
    d->editor->setPlainText(text);
}

void PromptComposer::setPlaceholderText(const QString& placeholder)
{
    if (m_placeholderText == placeholder)
        return;
    m_placeholderText = placeholder;
    if (d->editor)
        d->editor->setPlaceholderText(placeholder);
    emit placeholderTextChanged(m_placeholderText);
}

bool PromptComposer::isFollowUpEnabled() const
{
    return d->followUpEnabled;
}

void PromptComposer::setFollowUpEnabled(bool enabled)
{
    if (enabled == d->followUpEnabled)
        return;
    d->followUpEnabled = enabled;
    emit followUpEnabledChanged(enabled);
}

void PromptComposer::setGenerating(bool generating)
{
    if (m_generating == generating)
        return;
    m_generating = generating;
    if (!d->refreshToolbarAndAccessibility() || m_generating != generating)
        return;
    if (m_generating && isVisible()) {
        const QPointer<PromptComposer> guard(this);
        fluentSendAccessibleAnnouncement(this, tr("Generating response"),
            FluentAccessibleAnnouncementPoliteness::Polite);
        if (!guard || m_generating != generating)
            return;
    }
    update();
    emit generatingChanged(m_generating);
}

void PromptComposer::setReadOnly(bool readOnly)
{
    if (m_readOnly == readOnly)
        return;
    m_readOnly = readOnly;
    if (!d->refreshToolbarAndAccessibility() || m_readOnly != readOnly)
        return;
    update();
    emit readOnlyChanged(m_readOnly);
}

void PromptComposer::setSubmitBehavior(SubmitBehavior behavior)
{
    if (m_submitBehavior == behavior)
        return;
    m_submitBehavior = behavior;
    d->refreshHintVisibility();
    emit submitBehaviorChanged(m_submitBehavior);
}

void PromptComposer::setMinVisibleLines(int lines)
{
    const int normalized = qMax(1, lines);
    const bool maxAdjusted = m_maxVisibleLines < normalized;
    if (m_minVisibleLines == normalized && !maxAdjusted)
        return;
    m_minVisibleLines = normalized;
    if (maxAdjusted)
        m_maxVisibleLines = normalized;
    if (d->editor) {
        d->editor->setMinVisibleLines(m_minVisibleLines);
        d->editor->setMaxVisibleLines(m_maxVisibleLines);
    }
    updateGeometry();
    emit layoutMetricsChanged();
}

void PromptComposer::setMaxVisibleLines(int lines)
{
    const int normalized = qMax(1, lines);
    const bool minAdjusted = m_minVisibleLines > normalized;
    if (m_maxVisibleLines == normalized && !minAdjusted)
        return;
    m_maxVisibleLines = normalized;
    if (minAdjusted)
        m_minVisibleLines = normalized;
    if (d->editor) {
        d->editor->setMaxVisibleLines(m_maxVisibleLines);
        d->editor->setMinVisibleLines(m_minVisibleLines);
    }
    updateGeometry();
    emit layoutMetricsChanged();
}

void PromptComposer::setMaxLength(int maxLength)
{
    const int normalized = qMax(0, maxLength);
    if (m_maxLength == normalized)
        return;
    m_maxLength = normalized;
    if (!d->refreshToolbarAndAccessibility() || m_maxLength != normalized)
        return;
    update();
    emit maxLengthChanged(m_maxLength);
}

void PromptComposer::setAttachButtonVisible(bool visible)
{
    if (m_attachButtonVisible == visible)
        return;
    m_attachButtonVisible = visible;
    if (!d->refreshToolbarAndAccessibility() || m_attachButtonVisible != visible)
        return;
    emit attachButtonVisibleChanged(m_attachButtonVisible);
}

void PromptComposer::setFileDropEnabled(bool enabled)
{
    if (m_fileDropEnabled == enabled)
        return;
    m_fileDropEnabled = enabled;
    if (!m_fileDropEnabled)
        d->setDragActive(false);
    emit fileDropEnabledChanged(m_fileDropEnabled);
}

void PromptComposer::setClearOnSubmit(bool clear)
{
    if (m_clearOnSubmit == clear)
        return;
    m_clearOnSubmit = clear;
    emit clearOnSubmitChanged(m_clearOnSubmit);
}

void PromptComposer::setFrameVisible(bool visible)
{
    if (m_frameVisible == visible)
        return;
    m_frameVisible = visible;
    d->syncLayoutMargins();
    updateGeometry();
    update();
    emit frameVisibleChanged(m_frameVisible);
}

void PromptComposer::setFooterHint(const QString& hint)
{
    if (m_footerHint == hint)
        return;
    m_footerHint = hint;
    d->refreshHintVisibility();
    emit footerHintChanged(m_footerHint);
}

void PromptComposer::setFooterHintVisible(bool visible)
{
    if (m_footerHintVisible == visible)
        return;
    m_footerHintVisible = visible;
    d->refreshHintVisibility();
    emit footerHintVisibleChanged(m_footerHintVisible);
}

void PromptComposer::setSendButtonText(const QString& text)
{
    if (m_sendButtonText == text)
        return;
    m_sendButtonText = text;
    d->refreshActionButton();
    updateGeometry();
    emit sendButtonTextChanged(m_sendButtonText);
}

void PromptComposer::setStopButtonText(const QString& text)
{
    if (m_stopButtonText == text)
        return;
    m_stopButtonText = text;
    d->refreshActionButton();
    updateGeometry();
    emit stopButtonTextChanged(m_stopButtonText);
}

QWidget* PromptComposer::modeWidget() const
{
    return d->modeWidget.data();
}

void PromptComposer::setModeWidget(QWidget* widget)
{
    if (widget == d->modeWidget
        || (widget
            && (widget == this || widget->isAncestorOf(this) || widget == d->modeHost || widget == d->modeCombo
                || widget == d->editor || widget == d->actionButton || widget == d->attachButton)))
        return;
    const QPointer<PromptComposer> guard(this);
    const QPointer<QWidget> next(widget);
    d->releaseModeHost();
    if (!guard || d->modeHost)
        return;
    if (next) {
        // Disable the host while generating without changing the application's enabled state.
        // 生成时禁用容器，保留应用设置的控件启用状态。
        auto* host = new QWidget(this);
        d->modeHost = host;
        auto* layout = new QHBoxLayout(host);
        layout->setContentsMargins(0, 0, 0, 0);
        d->toolbarLayout->insertWidget(d->toolbarLayout->indexOf(d->modeCombo), host, 0, Qt::AlignVCenter);
        layout->addWidget(next);
        if (!guard || d->modeHost != host)
            return;
        if (!next || next->parentWidget() != host) {
            d->restoreModeSelector();
            return;
        }
        d->modeWidget = next;
        next->installEventFilter(this);
        d->modeDestroyed = connect(next.data(), &QObject::destroyed, this, [this] { d->restoreModeSelector(); });
        next->show();
        if (!guard || d->modeHost != host)
            return;
        host->show();
    }
    if (guard && d->refreshToolbarAndAccessibility())
        updateGeometry();
}

void PromptComposer::setModeOptions(const QStringList& options)
{
    QStringList normalized;
    normalized.reserve(options.size());
    for (const QString& opt : options) {
        const QString trimmed = opt.trimmed();
        if (!trimmed.isEmpty() && !normalized.contains(trimmed))
            normalized.append(trimmed);
    }

    const QString prevMode = m_currentMode;
    QString nextMode = m_currentMode;
    if (normalized.isEmpty()) {
        nextMode.clear();
    } else if (!normalized.contains(nextMode)) {
        nextMode = normalized.first();
    }

    const bool optionsChanged = m_modeOptions != normalized;
    const bool modeChanged = prevMode != nextMode;
    if (!optionsChanged && !modeChanged)
        return;

    m_modeOptions = normalized;
    m_currentMode = nextMode;

    if (d->modeCombo) {
        const QSignalBlocker blocker(d->modeCombo);
        d->modeCombo->clear();
        d->modeCombo->addItems(m_modeOptions);
        const int idx = m_modeOptions.indexOf(m_currentMode);
        if (idx >= 0)
            d->modeCombo->setCurrentIndex(idx);
    }

    const QPointer<PromptComposer> guard(this);
    if (!d->refreshToolbarAndAccessibility())
        return;
    updateGeometry();
    if (optionsChanged && m_modeOptions == normalized)
        emit modeOptionsChanged(normalized);
    if (guard)
        d->notifyCurrentMode();
}

void PromptComposer::setCurrentMode(const QString& mode)
{
    if (m_modeOptions.isEmpty() || !m_modeOptions.contains(mode) || m_currentMode == mode)
        return;
    m_currentMode = mode;
    if (d->modeCombo) {
        const QSignalBlocker blocker(d->modeCombo);
        d->modeCombo->setCurrentIndex(m_modeOptions.indexOf(m_currentMode));
    }
    d->notifyCurrentMode();
}

int PromptComposer::attachmentCount() const
{
    return d->attachments.size();
}

bool PromptComposer::canSubmit() const
{
    return d->computeCanSubmit();
}

PromptAttachment PromptComposer::attachmentAt(int index) const
{
    if (index < 0 || index >= d->attachments.size())
        return PromptAttachment();
    return d->attachments.at(index);
}

QVector<PromptAttachment> PromptComposer::attachments() const
{
    return d->attachments;
}

int PromptComposer::indexOfAttachmentId(const QString& id) const
{
    return d->findAttachmentIndex(id);
}

void PromptComposer::setAttachments(const QVector<PromptAttachment>& attachments)
{
    if (attachments.size() == d->attachments.size()
        && std::equal(attachments.cbegin(), attachments.cend(), d->attachments.cbegin(),
            [this](PromptAttachment incoming, const PromptAttachment& current) {
                if (incoming.id.isEmpty() && d->automaticIds.contains(current.id))
                    incoming.id = current.id;
                return incoming == current;
            }))
        return;

    // An unnamed item follows its URL (or label) and its occurrence among identical keys.
    // Explicit IDs always take precedence, regardless of their position in the input.
    QSet<QString> reservedIds;
    for (const auto& item : attachments) {
        const QString id = item.id.trimmed();
        if (!id.isEmpty())
            reservedIds.insert(id);
    }

    using MatchKey = QPair<QUrl, QString>;
    const auto matchKey = [](const PromptAttachment& item) {
        return MatchKey(item.sourceUrl, item.sourceUrl.isEmpty() ? item.label : QString());
    };
    QHash<MatchKey, QVector<QString>> available;
    for (int i = d->attachments.size() - 1; i >= 0; --i) {
        const auto& item = d->attachments.at(i);
        if (d->automaticIds.contains(item.id) && !reservedIds.contains(item.id))
            available[matchKey(item)].append(item.id);
    }

    QVector<PromptAttachment> normalized;
    normalized.reserve(attachments.size());
    QSet<QString> automatic;
    QSet<QString> seen;
    for (auto item : attachments) {
        item.id = item.id.trimmed();
        if (item.id.isEmpty()) {
            auto& matches = available[matchKey(item)];
            item.id = matches.isEmpty() ? d->newAttachmentId(reservedIds) : matches.takeLast();
            automatic.insert(item.id);
        } else if (seen.contains(item.id)) {
            continue;
        } else if (d->automaticIds.contains(item.id)) {
            // Passing attachments() back preserves the identity of an existing anonymous item.
            automatic.insert(item.id);
        }
        seen.insert(item.id);
        normalized.append(std::move(item));
    }
    d->automaticIds = std::move(automatic);
    if (d->attachments == normalized)
        return;
    d->replaceAttachments(std::move(normalized));
    if (d->refreshAttachmentState())
        emit attachmentsChanged();
}

int PromptComposer::addAttachment(const PromptAttachment& attachment)
{
    PromptAttachment item = attachment;
    item.id = item.id.trimmed();
    if (item.id.isEmpty()) {
        do {
            item.id = QStringLiteral("attachment-%1").arg(d->nextGeneratedId++);
        } while (d->findAttachmentIndex(item.id) >= 0);
        d->automaticIds.insert(item.id);
    } else if (d->findAttachmentIndex(item.id) >= 0) {
        return -1;
    }
    auto next = d->attachments;
    const int index = next.size();
    next.append(std::move(item));
    d->replaceAttachments(std::move(next));
    if (d->refreshAttachmentState())
        emit attachmentsChanged();
    return index;
}

bool PromptComposer::removeAttachment(int index)
{
    if (index < 0 || index >= d->attachments.size())
        return false;
    auto next = d->attachments;
    const QString removedId = next.takeAt(index).id;
    d->automaticIds.remove(removedId);
    d->replaceAttachments(std::move(next));
    const QPointer<PromptComposer> guard(this);
    if (d->refreshAttachmentState()) {
        emit attachmentRemoved(index, removedId);
        if (guard)
            emit attachmentsChanged();
    }
    return true;
}

bool PromptComposer::removeAttachmentById(const QString& id)
{
    const int idx = d->findAttachmentIndex(id);
    if (idx < 0)
        return false;
    return removeAttachment(idx);
}

void PromptComposer::clearAttachments()
{
    if (d->attachments.isEmpty())
        return;
    setAttachments({});
}

void PromptComposer::focusEditor()
{
    if (d->editor)
        d->editor->setFocus(Qt::OtherFocusReason);
}

bool PromptComposer::submit()
{
    if (!d->computeCanSubmit())
        return false;

    const QString prompt = text();
    const QVector<PromptAttachment> attached = d->attachments;
    const QPointer<PromptComposer> guard(this);
    if (m_clearOnSubmit && d->editor)
        d->editor->clear();
    if (!guard)
        return true;
    emit submitted(prompt, attached);
    return true;
}

void PromptComposer::requestStop()
{
    if (!isEnabled() || !m_generating)
        return;
    emit stopRequested();
}

void PromptComposer::clear()
{
    if (d->editor)
        d->editor->clear();
}

void PromptComposer::onThemeUpdated()
{
    if (d->editor)
        d->editor->onThemeUpdated();
    if (d->attachButton)
        d->attachButton->onThemeUpdated();
    if (d->actionButton)
        d->actionButton->onThemeUpdated();
    if (d->hintLabel)
        d->hintLabel->setTextColorRole(isEnabled() ? Label::TextColorRole::Secondary : Label::TextColorRole::Disabled);
    d->refreshCounter();
    for (AttachmentChip* chip : d->chipWidgets)
        chip->refreshTheme();
    update();
}

QSize PromptComposer::sizeHint() const
{
    const QMargins m = d->rootLayout ? d->rootLayout->contentsMargins() : QMargins();
    const int minW = qMax(320, d->rootLayout ? d->rootLayout->sizeHint().width() : 320);
    const int h = heightForWidth(minW);
    return QSize(qMax(440, minW + m.left() + m.right()), h);
}

QSize PromptComposer::minimumSizeHint() const
{
    const QMargins m = d->rootLayout ? d->rootLayout->contentsMargins() : QMargins();
    const int toolbarMinW = d->toolbarLayout ? d->toolbarLayout->minimumSize().width() : 220;
    const int width = qMax(240, toolbarMinW + m.left() + m.right());
    const int minEditorH = d->editor ? qMax(32, d->editor->minimumHeight()) : 48;
    int height = m.top() + m.bottom() + minEditorH + kRootSpacing + kActionButtonHeight + 2;
    if (!d->attachments.isEmpty())
        height += 30 + kRootSpacing;
    return QSize(width, height);
}

bool PromptComposer::hasHeightForWidth() const
{
    return !d->attachments.isEmpty() && d->rootLayout && d->rootLayout->hasHeightForWidth();
}

int PromptComposer::heightForWidth(int width) const
{
    const QMargins m = d->rootLayout ? d->rootLayout->contentsMargins() : QMargins();
    const int innerWidth = qMax(180, width - m.left() - m.right());
    int total = m.top() + m.bottom();

    if (!d->attachments.isEmpty() && d->attachmentLayout) {
        total += d->attachmentLayout->heightForWidth(innerWidth) + kRootSpacing;
    }

    int editorHeight = 48;
    if (d->editor) {
        editorHeight = qMax(d->editor->minimumHeight(), d->editor->sizeHint().height());
    }
    total += editorHeight;

    const int toolbarH = d->toolbarLayout
        ? qMax(kActionButtonHeight + 2, d->toolbarLayout->sizeHint().height())
        : kActionButtonHeight + 2;
    total += kRootSpacing + toolbarH;
    return total;
}

void PromptComposer::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    if (!m_frameVisible)
        return;

    const auto& c = themeColorsRef();
    const QRectF bounds(rect());
    if (!bounds.isValid() || bounds.isEmpty())
        return;

    painting::RoundedSurfacePaint card;
    if (!isEnabled()) {
        card.fill = c.controlDisabled;
        card.border = c.strokeDivider;
    } else if (d->dragActive) {
        card.fill = blendedOverlay(c.controlDefault, c.accentDefault, effectiveThemeUsesDarkAppearance() ? 0.14 : 0.08);
        card.border = c.accentDefault;
        card.borderWidth = 1.5;
    } else {
        card.fill = c.controlDefault;
        card.border = c.strokeDefault;
        if (d->editorFocused) {
            const bool highContrast = effectiveTheme() == HighContrast;
            card.border = highContrast ? c.strokeFocusOuter : c.strokeStrong;
            card.borderWidth = highContrast ? 2.0 : 1.0;
        }
    }
    card.radius = kCardRadius;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painting::paintRoundedSurface(painter, bounds, card);

    if (isEnabled() && d->isOverLimit()) {
        const painting::DpiPaintMetrics metrics(painter);
        const auto underline = metrics.alignedStroke(bounds, 2.0);
        QPen warningPen(c.systemCritical, underline.width);
        warningPen.setCapStyle(Qt::RoundCap);
        painter.setPen(warningPen);
        painter.drawLine(underline.rect.bottomLeft() + QPointF(kCardRadius, 0),
            underline.rect.bottomRight() - QPointF(kCardRadius, 0));
    }
}

void PromptComposer::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    d->refreshHintVisibility(event->size().width());
}

void PromptComposer::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (!event)
        return;
    if (event->type() == QEvent::EnabledChange) {
        if (d->refreshToolbarAndAccessibility())
            update();
    } else if (event->type() == QEvent::StyleChange || event->type() == QEvent::ThemeChange) {
        onThemeUpdated();
    }
}

void PromptComposer::dragEnterEvent(QDragEnterEvent* event)
{
    if (event && d->canAcceptFileDrop() && !extractLocalFileUrls(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
        d->setDragActive(true);
        return;
    }
    QWidget::dragEnterEvent(event);
}

void PromptComposer::dragMoveEvent(QDragMoveEvent* event)
{
    if (event && d->canAcceptFileDrop() && !extractLocalFileUrls(event->mimeData()).isEmpty()) {
        event->acceptProposedAction();
        d->setDragActive(true);
        return;
    }
    QWidget::dragMoveEvent(event);
}

void PromptComposer::dragLeaveEvent(QDragLeaveEvent* event)
{
    d->setDragActive(false);
    QWidget::dragLeaveEvent(event);
}

void PromptComposer::dropEvent(QDropEvent* event)
{
    d->setDragActive(false);
    if (event && d->canAcceptFileDrop()) {
        const QList<QUrl> urls = extractLocalFileUrls(event->mimeData());
        if (!urls.isEmpty()) {
            event->acceptProposedAction();
            emit filesDropped(urls);
            return;
        }
    }
    QWidget::dropEvent(event);
}

bool PromptComposer::eventFilter(QObject* watched, QEvent* event)
{
    if (!event)
        return QWidget::eventFilter(watched, event);

    if (watched == d->modeWidget && event->type() == QEvent::ParentChange && watched->parent() != d->modeHost) {
        const QPointer<QObject> guard(watched);
        d->restoreModeSelector();
        return !guard;
    }

    if (watched == d->editor && (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize)) {
        updateGeometry();
    }

    if (watched == d->innerEditor || watched == d->innerViewport) {
        switch (event->type()) {
        case QEvent::FocusIn:
            if (!d->editorFocused) {
                d->editorFocused = true;
                update();
            }
            break;
        case QEvent::FocusOut:
            if (d->editorFocused) {
                d->editorFocused = false;
                update();
            }
            break;
        case QEvent::DragEnter: {
            auto* dragEvent = static_cast<QDragEnterEvent*>(event);
            if (d->canAcceptFileDrop() && !extractLocalFileUrls(dragEvent->mimeData()).isEmpty()) {
                dragEvent->acceptProposedAction();
                d->setDragActive(true);
                return true;
            }
            break;
        }
        case QEvent::DragMove: {
            auto* dragEvent = static_cast<QDragMoveEvent*>(event);
            if (d->canAcceptFileDrop() && !extractLocalFileUrls(dragEvent->mimeData()).isEmpty()) {
                dragEvent->acceptProposedAction();
                d->setDragActive(true);
                return true;
            }
            break;
        }
        case QEvent::DragLeave:
            d->setDragActive(false);
            break;
        case QEvent::Drop: {
            auto* dropEv = static_cast<QDropEvent*>(event);
            d->setDragActive(false);
            if (d->canAcceptFileDrop()) {
                const QList<QUrl> urls = extractLocalFileUrls(dropEv->mimeData());
                if (!urls.isEmpty()) {
                    dropEv->acceptProposedAction();
                    emit filesDropped(urls);
                    return true;
                }
            }
            break;
        }
        case QEvent::KeyPress: {
            if (watched == d->innerEditor) {
                auto* keyEvent = static_cast<QKeyEvent*>(event);
                const int key = keyEvent->key();
                if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                    const Qt::KeyboardModifiers mods = keyEvent->modifiers() & ~Qt::KeypadModifier;
                    const auto* layout = d->innerEditor->textCursor().block().layout();
                    // The input method delivers the chosen text in a separate commit event.
                    // A Return that also reaches the editor must not insert a paragraph or submit.
                    if (layout && !layout->preeditAreaText().isEmpty())
                        return true;

                    const bool command = mods == Qt::ControlModifier || mods == Qt::MetaModifier;
                    const bool plain = mods == Qt::NoModifier;
                    if (mods == Qt::ShiftModifier && isEnabled() && !m_readOnly) {
                        QTextCursor cursor = d->editor->textCursor();
                        cursor.insertBlock();
                        return true;
                    }
                    const bool send = command || (plain && m_submitBehavior == SubmitBehavior::EnterSubmits);
                    if (send && m_generating && d->followUpEnabled) {
                        if (!keyEvent->isAutoRepeat() && isEnabled() && !m_readOnly && !d->isOverLimit()
                            && (d->hasPromptText || !d->attachments.isEmpty()))
                            emit followUpRequested();
                        return true;
                    }
                    if (command || (send && !m_generating)) {
                        if (!keyEvent->isAutoRepeat())
                            submit();
                        return true;
                    }
                }
            }
            break;
        }
        default:
            break;
        }
    }

    return QWidget::eventFilter(watched, event);
}

} // namespace fluent::textfields
