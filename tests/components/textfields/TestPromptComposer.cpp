#include <FluentQt/TextFields.h>
#include <gtest/gtest.h>

#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFocusEvent>
#include <QHBoxLayout>
#include <QImage>
#include <QInputMethodEvent>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QTest>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>

#include "components/basicinput/Button.h"
#include "components/basicinput/ComboBox.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/textfields/Label.h"
#include "components/textfields/TextEdit.h"
#include "design/Typography.h"

using fluent::FluentElement;
using fluent::basicinput::Button;
using fluent::basicinput::ComboBox;
using fluent::textfields::Label;
using fluent::textfields::PromptAttachment;
using fluent::textfields::PromptComposer;
using fluent::textfields::TextEdit;

namespace {

class PromptComposerTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        m_prevTheme = FluentElement::currentTheme();
        FluentElement::setTheme(FluentElement::Light);
        fluent::ThemeRegistry::instance().resetToDefaults();
    }

    void TearDown() override
    {
        fluent::ThemeRegistry::instance().resetToDefaults();
        FluentElement::setTheme(m_prevTheme);
    }

    FluentElement::Theme m_prevTheme = FluentElement::Light;
};

QTextEdit* innerEditorOf(PromptComposer& composer)
{
    auto* fluentEdit = composer.findChild<TextEdit*>(QStringLiteral("PromptComposerEditor"));
    return fluentEdit ? qobject_cast<QTextEdit*>(fluentEdit->focusProxy()) : nullptr;
}

Button* actionButtonOf(PromptComposer& composer)
{
    return composer.findChild<Button*>(QStringLiteral("PromptComposerActionButton"));
}

Button* attachButtonOf(PromptComposer& composer)
{
    return composer.findChild<Button*>(QStringLiteral("PromptComposerAttachButton"));
}

ComboBox* modeComboOf(PromptComposer& composer)
{
    return composer.findChild<ComboBox*>(QStringLiteral("PromptComposerModeCombo"));
}

Label* counterLabelOf(PromptComposer& composer)
{
    return composer.findChild<Label*>(QStringLiteral("PromptComposerCounterLabel"));
}

Label* hintLabelOf(PromptComposer& composer)
{
    return composer.findChild<Label*>(QStringLiteral("PromptComposerHintLabel"));
}

} // namespace

TEST_F(PromptComposerTest, Contract_DefaultsInheritanceAndNoOpSetters)
{
    PromptComposer composer;
    EXPECT_NE(dynamic_cast<FluentElement*>(&composer), nullptr);
    EXPECT_NE(dynamic_cast<fluent::QMLPlus*>(&composer), nullptr);
    EXPECT_TRUE(composer.text().isEmpty());
    EXPECT_EQ(composer.placeholderText(), QStringLiteral("Ask anything..."));
    EXPECT_FALSE(composer.isGenerating());
    EXPECT_FALSE(composer.isReadOnly());
    EXPECT_EQ(composer.submitBehavior(), PromptComposer::SubmitBehavior::EnterSubmits);
    EXPECT_EQ(composer.minVisibleLines(), 2);
    EXPECT_EQ(composer.maxVisibleLines(), 8);
    EXPECT_EQ(composer.maxLength(), 0);
    EXPECT_TRUE(composer.isAttachButtonVisible());
    EXPECT_TRUE(composer.isFileDropEnabled());
    EXPECT_TRUE(composer.isClearOnSubmit());
    EXPECT_TRUE(composer.isFrameVisible());
    EXPECT_TRUE(composer.footerHint().isEmpty());
    EXPECT_TRUE(composer.isFooterHintVisible());
    EXPECT_TRUE(composer.sendButtonText().isEmpty());
    EXPECT_EQ(composer.stopButtonText(), QStringLiteral("Stop"));
    EXPECT_TRUE(composer.modeOptions().isEmpty());
    EXPECT_TRUE(composer.currentMode().isEmpty());
    EXPECT_EQ(composer.attachmentCount(), 0);
    EXPECT_FALSE(composer.canSubmit());
    EXPECT_FALSE(composer.hasHeightForWidth());
    EXPECT_GT(composer.heightForWidth(420), 0);

    QSignalSpy textSpy(&composer, &PromptComposer::textChanged);
    QSignalSpy placeholderSpy(&composer, &PromptComposer::placeholderTextChanged);
    QSignalSpy genSpy(&composer, &PromptComposer::generatingChanged);
    QSignalSpy readOnlySpy(&composer, &PromptComposer::readOnlyChanged);
    QSignalSpy behaviorSpy(&composer, &PromptComposer::submitBehaviorChanged);
    QSignalSpy metricsSpy(&composer, &PromptComposer::layoutMetricsChanged);
    QSignalSpy maxLenSpy(&composer, &PromptComposer::maxLengthChanged);
    QSignalSpy attachVisSpy(&composer, &PromptComposer::attachButtonVisibleChanged);
    QSignalSpy dropSpy(&composer, &PromptComposer::fileDropEnabledChanged);
    QSignalSpy clearSpy(&composer, &PromptComposer::clearOnSubmitChanged);
    QSignalSpy frameSpy(&composer, &PromptComposer::frameVisibleChanged);
    QSignalSpy hintSpy(&composer, &PromptComposer::footerHintChanged);
    QSignalSpy hintVisSpy(&composer, &PromptComposer::footerHintVisibleChanged);
    QSignalSpy sendTextSpy(&composer, &PromptComposer::sendButtonTextChanged);
    QSignalSpy stopTextSpy(&composer, &PromptComposer::stopButtonTextChanged);
    QSignalSpy modesSpy(&composer, &PromptComposer::modeOptionsChanged);
    QSignalSpy curModeSpy(&composer, &PromptComposer::currentModeChanged);
    QSignalSpy attSpy(&composer, &PromptComposer::attachmentsChanged);

    composer.setText(QString());
    composer.setPlaceholderText(QStringLiteral("Ask anything..."));
    composer.setGenerating(false);
    composer.setReadOnly(false);
    composer.setSubmitBehavior(PromptComposer::SubmitBehavior::EnterSubmits);
    composer.setMinVisibleLines(2);
    composer.setMaxVisibleLines(8);
    composer.setMaxLength(0);
    composer.setAttachButtonVisible(true);
    composer.setFileDropEnabled(true);
    composer.setClearOnSubmit(true);
    composer.setFrameVisible(true);
    composer.setFooterHint(QString());
    composer.setFooterHintVisible(true);
    composer.setSendButtonText(QString());
    composer.setStopButtonText(QStringLiteral("Stop"));
    composer.setModeOptions({});
    composer.setCurrentMode(QStringLiteral("Missing"));
    composer.setAttachments({});
    composer.setText({});
    composer.clearAttachments();

    EXPECT_EQ(textSpy.count(), 0);
    EXPECT_EQ(placeholderSpy.count(), 0);
    EXPECT_EQ(genSpy.count(), 0);
    EXPECT_EQ(readOnlySpy.count(), 0);
    EXPECT_EQ(behaviorSpy.count(), 0);
    EXPECT_EQ(metricsSpy.count(), 0);
    EXPECT_EQ(maxLenSpy.count(), 0);
    EXPECT_EQ(attachVisSpy.count(), 0);
    EXPECT_EQ(dropSpy.count(), 0);
    EXPECT_EQ(clearSpy.count(), 0);
    EXPECT_EQ(frameSpy.count(), 0);
    EXPECT_EQ(hintSpy.count(), 0);
    EXPECT_EQ(hintVisSpy.count(), 0);
    EXPECT_EQ(sendTextSpy.count(), 0);
    EXPECT_EQ(stopTextSpy.count(), 0);
    EXPECT_EQ(modesSpy.count(), 0);
    EXPECT_EQ(curModeSpy.count(), 0);
    EXPECT_EQ(attSpy.count(), 0);

    composer.setMinVisibleLines(5);
    composer.setMaxVisibleLines(3);
    EXPECT_EQ(composer.minVisibleLines(), 3);
    EXPECT_EQ(composer.maxVisibleLines(), 3);
    composer.setMaxVisibleLines(-4);
    EXPECT_EQ(composer.minVisibleLines(), 1);
    EXPECT_EQ(composer.maxVisibleLines(), 1);
    composer.setMaxLength(-10);
    EXPECT_EQ(composer.maxLength(), 0);
}

TEST_F(PromptComposerTest, KeyboardSubmitBehaviorEnterVsCtrlEnterAndShiftNewline)
{
    QWidget host;
    QVBoxLayout layout(&host);
    auto* composer = new PromptComposer(QStringLiteral("Write instructions..."), &host);
    layout.addWidget(composer);
    host.resize(520, 260);
    host.show();
    host.activateWindow();
    QApplication::processEvents();

    auto* editor = innerEditorOf(*composer);
    ASSERT_NE(editor, nullptr);
    composer->focusEditor();
    QApplication::processEvents();

    QSignalSpy submittedSpy(composer, &PromptComposer::submitted);
    QSignalSpy canSubmitSpy(composer, &PromptComposer::canSubmitChanged);

    // Whitespace-only input cannot submit; Return should not insert stray blank lines in EnterSubmits mode.
    composer->setText(QStringLiteral("   "));
    EXPECT_FALSE(composer->canSubmit());
    QTest::keyClick(editor, Qt::Key_Return);
    EXPECT_EQ(submittedSpy.count(), 0);
    EXPECT_EQ(composer->text(), QStringLiteral("   "));

    composer->setText(QStringLiteral("First line"));
    EXPECT_TRUE(composer->canSubmit());
    EXPECT_EQ(canSubmitSpy.count(), 1);

    // Shift+Enter inserts a genuine '\n' paragraph break without submitting.
    QTextCursor cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    QTest::keyClick(editor, Qt::Key_Return, Qt::ShiftModifier);
    QTest::keyClicks(editor, QStringLiteral("Second line"));
    EXPECT_EQ(submittedSpy.count(), 0);
    EXPECT_EQ(composer->text(), QStringLiteral("First line\nSecond line"));

    // Plain Enter submits and clears because clearOnSubmit defaults to true.
    QTest::keyClick(editor, Qt::Key_Return);
    ASSERT_EQ(submittedSpy.count(), 1);
    EXPECT_EQ(submittedSpy.last().at(0).toString(), QStringLiteral("First line\nSecond line"));
    EXPECT_TRUE(composer->text().isEmpty());

    // Switch to CtrlEnterSubmits and keep text after submit.
    composer->setClearOnSubmit(false);
    composer->setSubmitBehavior(PromptComposer::SubmitBehavior::CtrlEnterSubmits);
    composer->setText(QStringLiteral("Draft"));
    QTextCursor endCursor = editor->textCursor();
    endCursor.movePosition(QTextCursor::End);
    editor->setTextCursor(endCursor);
    QTest::keyClick(editor, Qt::Key_Return);
    EXPECT_EQ(submittedSpy.count(), 1);
    EXPECT_EQ(composer->text(), QStringLiteral("Draft\n"));

    QTest::keyClick(editor, Qt::Key_Return, Qt::ControlModifier);
    ASSERT_EQ(submittedSpy.count(), 2);
    EXPECT_EQ(submittedSpy.last().at(0).toString(), QStringLiteral("Draft\n"));
    EXPECT_EQ(composer->text(), QStringLiteral("Draft\n"));
}

TEST_F(PromptComposerTest, Contract_GeneratingShortcutRequestsFollowUpOnlyWhenEnabled)
{
    PromptComposer composer;
    auto* editor = innerEditorOf(composer);
    ASSERT_NE(editor, nullptr);
    QSignalSpy sent(&composer, &PromptComposer::submitted);
    QSignalSpy changed(&composer, &PromptComposer::followUpEnabledChanged);
    QSignalSpy follow(&composer, &PromptComposer::followUpRequested);
    EXPECT_FALSE(composer.isFollowUpEnabled());
    composer.setGenerating(true);
    composer.setText(QStringLiteral("draft"));
    editor->moveCursor(QTextCursor::End);
    QTest::keyClick(editor, Qt::Key_Return);
    EXPECT_TRUE(follow.isEmpty());
    EXPECT_EQ(composer.text(), QStringLiteral("draft\n"));
    composer.setFollowUpEnabled(true);
    composer.setFollowUpEnabled(true);
    EXPECT_EQ(changed.count(), 1);
    composer.setText(QStringLiteral("draft"));
    QTest::keyClick(editor, Qt::Key_Return);
    EXPECT_EQ(follow.count(), 1);
    EXPECT_EQ(composer.text(), QStringLiteral("draft"));
    composer.setSubmitBehavior(PromptComposer::SubmitBehavior::CtrlEnterSubmits);
    QTest::keyClick(editor, Qt::Key_Return);
    QTest::keyClick(editor, Qt::Key_Return, Qt::ShiftModifier);
    EXPECT_EQ(follow.count(), 1);
    QTest::keyClick(editor, Qt::Key_Return, Qt::ControlModifier);
    EXPECT_EQ(follow.count(), 2);
    EXPECT_FALSE(composer.canSubmit());
    composer.setReadOnly(true);
    QTest::keyClick(editor, Qt::Key_Return, Qt::ControlModifier);
    composer.setReadOnly(false);
    composer.clear();
    QTest::keyClick(editor, Qt::Key_Return, Qt::ControlModifier);
    EXPECT_EQ(follow.count(), 2);
    EXPECT_TRUE(sent.isEmpty());
}

TEST_F(PromptComposerTest, CandidateConfirmationAndGeneratingDraftNeverSubmit)
{
    for (auto behavior :
        {PromptComposer::SubmitBehavior::EnterSubmits, PromptComposer::SubmitBehavior::CtrlEnterSubmits}) {
        PromptComposer composer;
        composer.setSubmitBehavior(behavior);
        composer.setClearOnSubmit(false);
        auto* editor = innerEditorOf(composer);
        ASSERT_NE(editor, nullptr);
        QSignalSpy sent(&composer, &PromptComposer::submitted);
        QTest::keyClicks(editor, "draft ");
        QInputMethodEvent composition(QStringLiteral("pinyin"), {});
        QApplication::sendEvent(editor, &composition);
        QTest::keyClick(editor, Qt::Key_Return);
        EXPECT_TRUE(sent.isEmpty());
        EXPECT_EQ(composer.text(), QStringLiteral("draft "));
        QInputMethodEvent commit;
        commit.setCommitString(QStringLiteral("拼音"));
        QApplication::sendEvent(editor, &commit);
        const auto draft = composer.text();
        EXPECT_EQ(draft, QStringLiteral("draft 拼音"));
        const auto modifier =
            behavior == PromptComposer::SubmitBehavior::EnterSubmits ? Qt::NoModifier : Qt::ControlModifier;
        QTest::keyClick(editor, Qt::Key_Return, modifier);
        ASSERT_EQ(sent.count(), 1);
        EXPECT_EQ(sent.constFirst().at(0).toString(), draft);
        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Return, modifier, QStringLiteral("\r"), true);
        QApplication::sendEvent(editor, &repeat);
        QTest::keyClick(editor, Qt::Key_Return, Qt::ControlModifier | Qt::ShiftModifier);
        QTest::keyClick(editor, Qt::Key_Return, Qt::ControlModifier | Qt::AltModifier);
        EXPECT_EQ(sent.count(), 1);
        composer.setGenerating(true);
        composer.setText({});
        QTest::keyClicks(editor, "next");
        QTest::keyClick(editor, Qt::Key_Return, Qt::ShiftModifier);
        QTest::keyClicks(editor, "draft");
        EXPECT_EQ(composer.text(), QStringLiteral("next\ndraft"));
        EXPECT_EQ(sent.count(), 1);
        composer.setGenerating(false);
        composer.setMaxLength(1);
        composer.setText(QStringLiteral("😀"));
        EXPECT_FALSE(composer.canSubmit());
        composer.setMaxLength(2);
        EXPECT_TRUE(composer.canSubmit());
    }
}

TEST_F(PromptComposerTest, ResyncPreservesAttachmentIdentityAndKeyboardActions)
{
    PromptComposer composer;
    PromptAttachment anonymous(QStringLiteral("plan.md"));
    anonymous.removable = false;
    PromptAttachment named(QStringLiteral("named"), {}, {}, QStringLiteral("attachment-1"));
    QSignalSpy changed(&composer, &PromptComposer::attachmentsChanged);
    composer.setAttachments({anonymous, named, anonymous});
    ASSERT_EQ(composer.attachmentCount(), 3);
    const auto original = composer.attachments();
    EXPECT_NE(original.at(0).id, named.id);
    EXPECT_NE(original.at(0).id, original.at(2).id);
    composer.setAttachments({anonymous, named, anonymous});
    EXPECT_TRUE(composer.attachments() == original);
    ASSERT_EQ(changed.count(), 1);
    const auto chips = composer.findChildren<QAbstractButton*>(QStringLiteral("PromptComposerAttachmentChip"));
    ASSERT_EQ(chips.size(), 3);
    auto* first = chips.constFirst();
    ASSERT_EQ(first->accessibleName(), anonymous.label);
    auto* accessible = QAccessible::queryAccessibleInterface(first);
    ASSERT_NE(accessible, nullptr);
    EXPECT_EQ(accessible->role(), QAccessible::Button);
    EXPECT_TRUE(first->focusPolicy() & Qt::TabFocus);
    EXPECT_TRUE(first->findChild<Button*>(QStringLiteral("PromptComposerChipRemoveButton"))->isHidden());
    anonymous.detail = QStringLiteral("Updated");
    composer.setAttachments({named, anonymous, anonymous});
    EXPECT_EQ(composer.attachmentAt(1).id, original.at(0).id);
    EXPECT_EQ(composer.attachmentAt(2).id, original.at(2).id);
    EXPECT_EQ(first->accessibleDescription(), anonymous.detail);
    QSignalSpy clicked(&composer, &PromptComposer::attachmentClicked);
    QTest::keyClick(first, Qt::Key_Space);
    QTest::keyClick(first, Qt::Key_Return);
    ASSERT_EQ(clicked.count(), 2);
    EXPECT_EQ(clicked.first().first().toInt(), 1);
    EXPECT_EQ(clicked.last().first().toInt(), 1);
}

TEST_F(PromptComposerTest, ModeChangedReflectsChoiceMadeInOptionsCallbackOnce)
{
    PromptComposer composer;
    composer.setModeOptions({QStringLiteral("A")});
    QSignalSpy selected(&composer, &PromptComposer::currentModeChanged);
    QObject::connect(&composer, &PromptComposer::modeOptionsChanged, &composer, [&composer]() {
        composer.setCurrentMode(QStringLiteral("C"));
    });
    composer.setModeOptions({QStringLiteral("B"), QStringLiteral("C")});
    ASSERT_EQ(selected.count(), 1);
    EXPECT_EQ(selected.first().first().toString(), QStringLiteral("C"));
    EXPECT_EQ(composer.currentMode(), QStringLiteral("C"));
}

TEST_F(PromptComposerTest, AttachmentsLifecycleAndChipInteraction)
{
    QWidget host;
    QVBoxLayout layout(&host);
    auto* composer = new PromptComposer(&host);
    layout.addWidget(composer);
    host.resize(520, 260);
    host.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));

    QSignalSpy attSpy(composer, &PromptComposer::attachmentsChanged);
    QSignalSpy clickedSpy(composer, &PromptComposer::attachmentClicked);
    QSignalSpy removedSpy(composer, &PromptComposer::attachmentRemoved);
    QSignalSpy submitSpy(composer, &PromptComposer::submitted);

    PromptAttachment a1(QStringLiteral("PromptComposer.cpp"), QStringLiteral("C++"), QStringLiteral("Core widget"),
        QStringLiteral("file-1"));
    PromptAttachment a2(QStringLiteral("ThemeColors.h"), QStringLiteral("Context"));

    EXPECT_EQ(composer->addAttachment(a1), 0);
    EXPECT_EQ(composer->addAttachment(a1), -1); // Duplicate ID rejected.
    EXPECT_EQ(composer->addAttachment(a2), 1);
    EXPECT_EQ(composer->attachmentCount(), 2);
    EXPECT_TRUE(composer->hasHeightForWidth());
    EXPECT_EQ(composer->indexOfAttachmentId(QStringLiteral("file-1")), 0);
    EXPECT_FALSE(composer->attachmentAt(1).id.isEmpty());
    EXPECT_TRUE(composer->canSubmit()); // Attachments alone allow submitting.

    // Click attach chip body vs remove button.
    const auto removeButtons = composer->findChildren<Button*>(QStringLiteral("PromptComposerChipRemoveButton"));
    ASSERT_EQ(removeButtons.size(), 2);
    QWidget* firstChip = removeButtons.at(0)->parentWidget();
    ASSERT_NE(firstChip, nullptr);
    QTest::mouseClick(firstChip, Qt::LeftButton, Qt::NoModifier, QPoint(12, firstChip->height() / 2));
    ASSERT_EQ(clickedSpy.count(), 1);
    EXPECT_EQ(clickedSpy.last().at(0).toInt(), 0);

    // Attachment-only submission carries snapshot.
    EXPECT_TRUE(composer->submit());
    ASSERT_EQ(submitSpy.count(), 1);
    const auto submittedAttachments = submitSpy.last().at(1).value<QVector<PromptAttachment>>();
    ASSERT_EQ(submittedAttachments.size(), 2);
    EXPECT_EQ(submittedAttachments.at(0).id, QStringLiteral("file-1"));

    // Remove by dismiss button.
    QTest::mouseClick(removeButtons.at(0), Qt::LeftButton);
    ASSERT_EQ(removedSpy.count(), 1);
    EXPECT_EQ(removedSpy.last().at(0).toInt(), 0);
    EXPECT_EQ(removedSpy.last().at(1).toString(), QStringLiteral("file-1"));
    EXPECT_EQ(composer->attachmentCount(), 1);
    EXPECT_EQ(attSpy.count(), 3);

    // Deduplication and strict no-op on setAttachments.
    PromptAttachment dup1 = a1;
    PromptAttachment dup2(QStringLiteral("Duplicate"), QStringLiteral("Dup"), QString(), QStringLiteral("file-1"));
    composer->setAttachments({dup1, dup2});
    EXPECT_EQ(composer->attachmentCount(), 1);
    const int beforeRepeat = attSpy.count();
    composer->setAttachments({dup1, dup2});
    EXPECT_EQ(attSpy.count(), beforeRepeat);

    EXPECT_FALSE(composer->removeAttachmentById(QStringLiteral("missing")));
    EXPECT_TRUE(composer->removeAttachmentById(QStringLiteral("file-1")));
    EXPECT_EQ(composer->attachmentCount(), 0);
    EXPECT_FALSE(composer->canSubmit());
}

TEST_F(PromptComposerTest, GeneratingStateStopActionAndMaxLengthCounter)
{
    QWidget host;
    QVBoxLayout layout(&host);
    auto* composer = new PromptComposer(&host);
    composer->setModeOptions({QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7")});
    composer->setMaxLength(10);
    layout.addWidget(composer);
    host.resize(520, 240);
    host.show();
    QApplication::processEvents();

    auto* actionBtn = actionButtonOf(*composer);
    auto* attachBtn = attachButtonOf(*composer);
    auto* modeCombo = modeComboOf(*composer);
    auto* counter = counterLabelOf(*composer);
    ASSERT_NE(actionBtn, nullptr);
    ASSERT_NE(attachBtn, nullptr);
    ASSERT_NE(modeCombo, nullptr);
    ASSERT_NE(counter, nullptr);

    EXPECT_FALSE(counter->isHidden());
    EXPECT_EQ(counter->text(), QStringLiteral("0 / 10"));

    composer->setText(QStringLiteral("12345678901"));
    EXPECT_EQ(counter->text(), QStringLiteral("11 / 10"));
    EXPECT_FALSE(composer->canSubmit());
    EXPECT_FALSE(composer->submit());
    EXPECT_FALSE(actionBtn->isEnabled());

    composer->setText(QStringLiteral("Ready"));
    EXPECT_TRUE(composer->canSubmit());
    EXPECT_TRUE(actionBtn->isEnabled());

    QSignalSpy stopSpy(composer, &PromptComposer::stopRequested);
    composer->setGenerating(true);
    EXPECT_FALSE(composer->canSubmit());
    EXPECT_FALSE(composer->submit());
    EXPECT_FALSE(attachBtn->isEnabled());
    EXPECT_FALSE(modeCombo->isEnabled());
    EXPECT_EQ(actionBtn->text(), QStringLiteral("Stop"));
    EXPECT_TRUE(actionBtn->criticalOnHover());
    EXPECT_TRUE(actionBtn->isEnabled());

    QTest::mouseClick(actionBtn, Qt::LeftButton);
    EXPECT_EQ(stopSpy.count(), 1);
}

TEST_F(PromptComposerTest, Contract_ModeWidgetOwnsReplacementsAndRestoresTheBuiltInSelection)
{
    QWidget host;
    PromptComposer composer(&host);
    auto* combo = modeComboOf(composer);
    ASSERT_NE(combo, nullptr);
    EXPECT_EQ(composer.modeWidget(), nullptr);
    composer.setModeWidget(nullptr);
    composer.setModeOptions({QStringLiteral("Fast"), QStringLiteral("Deep")});
    composer.setCurrentMode(QStringLiteral("Deep"));
    QSignalSpy changed(&composer, &PromptComposer::currentModeChanged);
    QPointer<Button> first = new Button(QStringLiteral("Model"));
    composer.setModeWidget(first);
    ASSERT_EQ(composer.modeWidget(), first.data());
    EXPECT_TRUE(composer.isAncestorOf(first));
    EXPECT_TRUE(first->isVisibleTo(&composer));
    EXPECT_TRUE(combo->isHidden());
    composer.setModeWidget(first);
    composer.setModeWidget(&composer);
    composer.setModeWidget(&host);
    composer.setModeWidget(combo);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_FALSE(first.isNull());
    ASSERT_EQ(composer.modeWidget(), first.data());
    composer.setGenerating(true);
    EXPECT_FALSE(first->isEnabled());
    composer.setGenerating(false);
    EXPECT_TRUE(first->isEnabled());
    first->setEnabled(false);
    composer.setReadOnly(true);
    composer.setReadOnly(false);
    EXPECT_FALSE(first->isEnabled());

    QPointer<Button> second = new Button(QStringLiteral("Effort"));
    composer.setModeWidget(second);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(first.isNull());
    ASSERT_EQ(composer.modeWidget(), second.data());
    composer.setModeWidget(nullptr);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    EXPECT_TRUE(second.isNull());
    EXPECT_EQ(composer.modeWidget(), nullptr);
    EXPECT_FALSE(combo->isHidden());
    EXPECT_EQ(combo->currentIndex(), 1);
    EXPECT_EQ(changed.count(), 0);

    auto* transient = new QWidget;
    composer.setModeWidget(transient);
    delete transient;
    EXPECT_EQ(composer.modeWidget(), nullptr);
    EXPECT_FALSE(combo->isHidden());
}

TEST_F(PromptComposerTest, Contract_ModeWidgetFollowsItsCurrentHostAcrossReplacements)
{
    PromptComposer source;
    PromptComposer destination;
    source.setModeOptions({QStringLiteral("Fast"), QStringLiteral("Deep")});
    source.setCurrentMode(QStringLiteral("Deep"));
    auto* combo = modeComboOf(source);
    ASSERT_NE(combo, nullptr);
    QPointer<Button> control = new Button(QStringLiteral("Model"));
    source.setModeWidget(control);
    destination.setModeWidget(control);
    EXPECT_EQ(source.modeWidget(), nullptr);
    EXPECT_FALSE(combo->isHidden());
    EXPECT_EQ(combo->currentIndex(), 1);
    source.setModeWidget(nullptr);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_TRUE(control);
    EXPECT_EQ(destination.modeWidget(), control.data());

    QWidget other;
    QVBoxLayout layout(&other);
    layout.addWidget(control);
    EXPECT_EQ(destination.modeWidget(), nullptr);
    destination.setModeWidget(new QWidget);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_TRUE(control);
    EXPECT_EQ(control->parentWidget(), &other);
}

TEST_F(PromptComposerTest, Contract_ReinstallingModeWidgetBeforeDeferredDeleteKeepsItAlive)
{
    PromptComposer composer;
    QPointer<QWidget> first = new QWidget;
    QPointer<QWidget> second = new QWidget;
    composer.setModeWidget(first);
    composer.setModeWidget(second);
    composer.setModeWidget(first);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_TRUE(first);
    EXPECT_TRUE(second.isNull());
    EXPECT_EQ(composer.modeWidget(), first.data());
    EXPECT_TRUE(first->isVisibleTo(&composer));

    composer.setModeWidget(nullptr);
    QWidget other;
    first->setParent(&other);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ASSERT_TRUE(first);
    EXPECT_EQ(first->parentWidget(), &other);
}

TEST_F(PromptComposerTest, ModeSelectorAndFileDropInterception)
{
    QWidget host;
    QVBoxLayout layout(&host);
    auto* composer = new PromptComposer(&host);
    layout.addWidget(composer);
    host.resize(520, 240);
    host.show();
    QApplication::processEvents();

    auto* modeCombo = modeComboOf(*composer);
    auto* editor = innerEditorOf(*composer);
    ASSERT_NE(modeCombo, nullptr);
    ASSERT_NE(editor, nullptr);
    EXPECT_TRUE(modeCombo->isHidden());

    QSignalSpy modesSpy(composer, &PromptComposer::modeOptionsChanged);
    QSignalSpy currentSpy(composer, &PromptComposer::currentModeChanged);
    composer->setModeOptions({QStringLiteral("Fast"), QStringLiteral("Reasoning"), QStringLiteral("Fast")});
    EXPECT_EQ(modesSpy.count(), 1);
    EXPECT_EQ(composer->modeOptions(), (QStringList{QStringLiteral("Fast"), QStringLiteral("Reasoning")}));
    EXPECT_EQ(composer->currentMode(), QStringLiteral("Fast"));
    EXPECT_FALSE(modeCombo->isHidden());
    EXPECT_EQ(currentSpy.count(), 1);

    modeCombo->setCurrentIndex(1);
    EXPECT_EQ(composer->currentMode(), QStringLiteral("Reasoning"));
    EXPECT_EQ(currentSpy.count(), 2);

    // Local file drop onto inner editor viewport must emit filesDropped without pasting URL into text.
    QTemporaryFile tempFile;
    ASSERT_TRUE(tempFile.open());
    const QUrl localUrl = QUrl::fromLocalFile(tempFile.fileName());

    QMimeData localMime;
    localMime.setUrls({localUrl});
    const QPoint center = editor->viewport()->rect().center();
    QDragEnterEvent enter(center, Qt::CopyAction, &localMime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor->viewport(), &enter);
    EXPECT_TRUE(enter.isAccepted());

    QSignalSpy droppedSpy(composer, &PromptComposer::filesDropped);
    QDropEvent drop(center, Qt::CopyAction, &localMime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(editor->viewport(), &drop);
    EXPECT_TRUE(drop.isAccepted());
    ASSERT_EQ(droppedSpy.count(), 1);
    const QList<QUrl> gotUrls = droppedSpy.last().at(0).value<QList<QUrl>>();
    ASSERT_EQ(gotUrls.size(), 1);
    EXPECT_EQ(gotUrls.first(), localUrl);
    EXPECT_TRUE(composer->text().isEmpty());

    // Non-local URL must not trigger filesDropped.
    QMimeData webMime;
    webMime.setUrls({QUrl(QStringLiteral("https://example.com"))});
    QDropEvent webDrop(center, Qt::CopyAction, &webMime, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(composer, &webDrop);
    EXPECT_EQ(droppedSpy.count(), 1);
}

TEST_F(PromptComposerTest, ThemeSwitchFrameAndAccessibilityMetadata)
{
    QWidget host;
    QVBoxLayout layout(&host);
    auto* composer = new PromptComposer(&host);
    composer->setModeOptions({QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7")});
    composer->setAttachments({PromptAttachment(QStringLiteral("design.md"), QStringLiteral("Spec"))});
    composer->setMaxLength(100);
    composer->setText(QStringLiteral("Audit contrast across themes"));
    layout.addWidget(composer);
    host.resize(520, 260);
    host.show();
    QApplication::processEvents();

    EXPECT_EQ(composer->accessibleName(), QStringLiteral("Prompt composer"));
    auto* removeButton = composer->findChild<Button*>(QStringLiteral("PromptComposerChipRemoveButton"));
    ASSERT_NE(removeButton, nullptr);
    EXPECT_GE(removeButton->width(), 24);
    EXPECT_GE(removeButton->height(), 24);
    EXPECT_TRUE(removeButton->accessibleName().contains(QStringLiteral("design.md")));
    EXPECT_TRUE(composer->accessibleDescription().contains(QStringLiteral("1 attachments")));
    EXPECT_TRUE(composer->accessibleDescription().contains(QStringLiteral("100")));

    auto* hint = hintLabelOf(*composer);
    ASSERT_NE(hint, nullptr);
    EXPECT_FALSE(hint->isHidden());

    auto edgeColors = [composer] {
        QImage image(composer->size(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        composer->render(&image);
        const int x = image.width() / 2;
        return qMakePair(image.pixelColor(x, 0), image.pixelColor(x, image.height() - 1));
    };
    auto* editor = innerEditorOf(*composer);
    ASSERT_NE(editor, nullptr);
    EXPECT_FALSE(editor->accessibleName().isEmpty());
    QFocusEvent blur(QEvent::FocusOut, Qt::TabFocusReason);
    QFocusEvent focus(QEvent::FocusIn, Qt::TabFocusReason);
    for (auto theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
        SCOPED_TRACE(static_cast<int>(theme));
        FluentElement::setTheme(theme);
        composer->setMaxLength(100);
        QApplication::sendEvent(editor, &blur);
        const QColor idleBorder = edgeColors().first;
        QApplication::sendEvent(editor, &focus);
        const auto focused = edgeColors();
        EXPECT_NE(focused.first, idleBorder);
        EXPECT_EQ(focused.second, focused.first);
        composer->setMaxLength(1);
        const auto warningColor = composer->themeColorsRef().systemCritical;
        EXPECT_EQ(edgeColors().second, warningColor);
        QApplication::sendEvent(editor, &blur);
        EXPECT_EQ(edgeColors().second, warningColor);
    }

    composer->setFrameVisible(false);
    EXPECT_FALSE(composer->isFrameVisible());
    host.resize(layout.minimumSize().width(), host.height());
    EXPECT_TRUE(QTest::qWaitFor([&] { return hint->isHidden(); }));
    host.resize(520, host.height());
    EXPECT_TRUE(QTest::qWaitFor([&] { return hint->isVisible() && !hint->isTextElided(); }));
}

TEST_F(PromptComposerTest, AttachmentFillFollowsTheEffectiveTheme)
{
    const auto sample = [](FluentElement::Theme global, FluentElement::Theme effective) {
        FluentElement::setTheme(global);
        QWidget host;
        host.setProperty("fluentThemeOverride", static_cast<int>(effective));
        QPalette palette = host.palette();
        palette.setColor(QPalette::Window, QColor(QStringLiteral("#202020")));
        host.setPalette(palette);
        host.setAutoFillBackground(true);
        QVBoxLayout layout(&host);
        PromptComposer composer(&host);
        layout.addWidget(&composer);
        composer.addAttachment(PromptAttachment(QStringLiteral("file"), QStringLiteral("CSS")));
        host.resize(540, 200);
        host.show();
        QApplication::processEvents();
        auto* chip = composer.findChild<QAbstractButton*>(QStringLiteral("PromptComposerAttachmentChip"));
        const auto point = chip->mapTo(&host, QPoint(40, 3));
        const auto image = host.grab().toImage();
        return image.pixelColor(qRound(point.x() * image.devicePixelRatio()),
            qRound(point.y() * image.devicePixelRatio()));
    };
    for (auto theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
        const auto other = theme == FluentElement::Light ? FluentElement::Dark : FluentElement::Light;
        const auto globalColor = sample(theme, theme);
        EXPECT_EQ(sample(other, theme), globalColor);
    }
}

TEST_F(PromptComposerTest, StackedComposersAndResponsiveToolbar)
{
    QWidget host;
    host.setFixedSize(520, 440);
    auto* layout = new QVBoxLayout(&host);
    layout->setContentsMargins(14, 12, 14, 14);
    layout->setSpacing(10);

    auto* active = new PromptComposer(QStringLiteral("Ask anything about the repo..."), &host);
    active->setAttachments({
        PromptAttachment(QStringLiteral("PromptComposer.cpp"), QStringLiteral("C++")),
        PromptAttachment(QStringLiteral("ThemeColors.h"), QStringLiteral("Context")),
    });
    active->setModeOptions({QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7")});
    active->setMaxLength(2000);
    active->setText(QStringLiteral("Review OKLCH contrast tokens across dark cards and summarize edge-case risks."));
    layout->addWidget(active);

    auto* streaming = new PromptComposer(&host);
    streaming->setModeOptions({QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7")});
    streaming->setGenerating(true);
    streaming->setText(QStringLiteral("Inspecting ThoughtChain and MarkdownView height-for-width integration..."));
    layout->addWidget(streaming);
    layout->addStretch(1);

    host.show();
    QApplication::processEvents();
    QTest::qWait(20);

    EXPECT_TRUE(active->isVisible());
    EXPECT_TRUE(streaming->isVisible());
    EXPECT_GT(active->width(), 300);
    EXPECT_GT(active->height(), 80);
    EXPECT_GT(streaming->width(), 300);
    auto* ed = streaming->findChild<TextEdit*>(QStringLiteral("PromptComposerEditor"));
    QLayoutItem* sItem = layout->itemAt(1);
    EXPECT_GT(streaming->height(), 80)
        << "sh=" << streaming->sizeHint().width() << "x" << streaming->sizeHint().height()
        << " msh=" << streaming->minimumSizeHint().width() << "x" << streaming->minimumSizeHint().height()
        << " hfw=" << streaming->heightForWidth(492) << " minH=" << streaming->minimumHeight()
        << " maxH=" << streaming->maximumHeight() << " pol=" << streaming->sizePolicy().verticalPolicy()
        << " item_sh=" << sItem->sizeHint().height() << " item_min=" << sItem->minimumSize().height()
        << " item_max=" << sItem->maximumSize().height() << " item_hfw=" << sItem->heightForWidth(492)
        << " active_sh=" << active->sizeHint().height() << " ed=" << (ed ? ed->geometry().height() : -1)
        << " tb=" << (actionButtonOf(*streaming) ? actionButtonOf(*streaming)->geometry().height() : -1);
    EXPECT_FALSE(active->geometry().intersects(streaming->geometry()));

    auto* combo = modeComboOf(*active);
    ASSERT_NE(combo, nullptr);
    EXPECT_EQ(combo->currentText(), QStringLiteral("Gemini 2.5 Pro"));
    EXPECT_GE(combo->width(), combo->sizeHint().width());

    auto* hint = hintLabelOf(*active);
    ASSERT_NE(hint, nullptr);
    EXPECT_FALSE(hint->isHidden());
    EXPECT_FALSE(hint->isTextElided());

    auto* streamHint = hintLabelOf(*streaming);
    ASSERT_NE(streamHint, nullptr);
    EXPECT_FALSE(streamHint->isHidden());
    EXPECT_FALSE(streamHint->isTextElided());
    EXPECT_EQ(streamHint->text(), QStringLiteral("Generating response..."));

    const auto labels = active->findChildren<Label*>();
    bool foundFullChipLabel = false;
    for (Label* lbl : labels) {
        if (lbl->text() == QStringLiteral("PromptComposer.cpp")) {
            EXPECT_FALSE(lbl->isTextElided());
            foundFullChipLabel = true;
        }
    }
    EXPECT_TRUE(foundFullChipLabel);

    const QImage shot = host.grab().toImage();
    ASSERT_FALSE(shot.isNull());
    bool foundStreamingInk = false;
    const QRect sr = streaming->geometry();
    for (int y = sr.top() + 8; y < sr.bottom() - 8 && !foundStreamingInk; y += 4) {
        for (int x = sr.left() + 8; x < sr.right() - 8; x += 8) {
            if (shot.pixelColor(x, y) != host.palette().color(QPalette::Window)) {
                foundStreamingInk = true;
                break;
            }
        }
    }
    EXPECT_TRUE(foundStreamingInk)
        << "active=" << active->geometry().x() << "," << active->geometry().y() << "," << active->geometry().width()
        << "x" << active->geometry().height() << " streaming=" << sr.x() << "," << sr.y() << "," << sr.width() << "x"
        << sr.height();
}

TEST_F(PromptComposerTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";

    struct MotionRestore {
        fluent::MotionPolicy::Mode prevMotion;
        ~MotionRestore() { fluent::MotionPolicy::instance().setMode(prevMotion); }
    } restore{fluent::MotionPolicy::instance().mode()};
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Disabled);

    const QString captureDir = qEnvironmentVariable("FLUENT_QT_VISUAL_CAPTURE_DIR");

    auto renderPair = [&](FluentElement::Theme theme, const QString& themeTitle) -> QImage {
        FluentElement::setTheme(theme);
        const bool isDark = theme == FluentElement::Dark;
        const QColor bg = isDark ? QColor(QStringLiteral("#202020")) : QColor(QStringLiteral("#F3F3F3"));
        const QColor fg = isDark ? QColor(Qt::white) : QColor(QStringLiteral("#1A1A1A"));
        const QColor baseBg = isDark ? QColor(QStringLiteral("#2D2D2D")) : QColor(Qt::white);

        auto makeCard = [&](const QString& label, bool usePromptComposer) -> QImage {
            QWidget host;
            host.setFixedSize(520, 440);
            host.setFocusPolicy(Qt::StrongFocus);
            host.setAutoFillBackground(true);
            QPalette p = host.palette();
            p.setColor(QPalette::Window, bg);
            host.setPalette(p);

            auto* layout = new QVBoxLayout(&host);
            layout->setContentsMargins(14, 12, 14, 14);
            layout->setSpacing(10);

            auto* title = new Label(label, &host);
            title->setFluentTypography(Typography::FontRole::BodyStrong);
            layout->addWidget(title);

            if (usePromptComposer) {
                auto* activeComposer = new PromptComposer(QStringLiteral("Ask anything about the repo..."), &host);
                activeComposer->setAttachments({
                    PromptAttachment(QStringLiteral("PromptComposer.cpp"), QStringLiteral("C++"),
                        QStringLiteral("Core multimodal composer")),
                    PromptAttachment(QStringLiteral("ThemeColors.h"), QStringLiteral("Context"),
                        QStringLiteral("OKLCH design tokens")),
                });
                activeComposer->setModeOptions(
                    {QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7"), QStringLiteral("Local Qwen")});
                activeComposer->setCurrentMode(QStringLiteral("Gemini 2.5 Pro"));
                activeComposer->setMaxLength(2000);
                activeComposer->setText(
                    QStringLiteral("Review OKLCH contrast tokens across dark cards and summarize edge-case risks."));
                layout->addWidget(activeComposer);

                auto* streamingComposer = new PromptComposer(&host);
                streamingComposer->setModeOptions({QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7")});
                streamingComposer->setGenerating(true);
                streamingComposer->setText(
                    QStringLiteral("Inspecting ThoughtChain and MarkdownView height-for-width integration..."));
                layout->addWidget(streamingComposer);
                layout->addStretch(1);
            } else {
                auto* rawEdit = new QPlainTextEdit(&host);
                rawEdit->setPlainText(QStringLiteral(
                    "[Attachments: PromptComposer.cpp, ThemeColors.h]\n"
                    "Review OKLCH contrast tokens across dark cards and summarize edge-case risks."));
                QPalette ep = rawEdit->palette();
                ep.setColor(QPalette::Base, baseBg);
                ep.setColor(QPalette::Text, fg);
                rawEdit->setPalette(ep);
                layout->addWidget(rawEdit, 1);

                auto* btnRow = new QHBoxLayout();
                auto* rawAttach = new QPushButton(QStringLiteral("Attach"), &host);
                auto* rawSend = new QPushButton(QStringLiteral("Send"), &host);
                btnRow->addWidget(rawAttach);
                btnRow->addStretch(1);
                btnRow->addWidget(rawSend);
                layout->addLayout(btnRow);
            }

            host.show();
            host.setFocus(Qt::OtherFocusReason);
            QApplication::processEvents();
            QTest::qWait(20);
            QImage img = host.grab().toImage();
            host.hide();
            QApplication::processEvents();
            img.setDevicePixelRatio(1.0);
            return img;
        };

        const QImage before = makeCard(QStringLiteral("BEFORE: Raw QPlainTextEdit + QPushButton (%1)").arg(themeTitle),
            false);
        const QImage after = makeCard(QStringLiteral("AFTER: Fluent PromptComposer (%1)").arg(themeTitle), true);
        const int gap = 20;
        QImage row(before.width() + gap + after.width(), qMax(before.height(), after.height()),
            QImage::Format_ARGB32_Premultiplied);
        row.fill(bg);
        QPainter painter(&row);
        painter.drawImage(0, 0, before);
        painter.drawImage(before.width() + gap, 0, after);
        return row;
    };

    const QImage lightRow = renderPair(FluentElement::Light, QStringLiteral("Light"));
    const QImage darkRow = renderPair(FluentElement::Dark, QStringLiteral("Dark"));
    fluent::MotionPolicy::instance().setMode(restore.prevMotion);
    FluentElement::setTheme(FluentElement::Light);

    const int rowGap = 20;
    QImage combined(qMax(lightRow.width(), darkRow.width()), lightRow.height() + rowGap + darkRow.height(),
        QImage::Format_ARGB32_Premultiplied);
    combined.fill(QColor(QStringLiteral("#181818")));
    {
        QPainter p(&combined);
        p.drawImage(0, 0, lightRow);
        p.drawImage(0, lightRow.height() + rowGap, darkRow);
    }

    if (!captureDir.isEmpty()) {
        ASSERT_TRUE(QDir().mkpath(captureDir));
        EXPECT_TRUE(combined.save(captureDir + QStringLiteral("/p1-prompt-composer-compare.png")));
        return;
    }
    EXPECT_FALSE(combined.isNull());

    QWidget previewWindow;
    previewWindow.setWindowTitle(QStringLiteral("PromptComposer VisualCheck"));
    previewWindow.resize(560, 420);
    auto* previewLayout = new QVBoxLayout(&previewWindow);
    previewLayout->setContentsMargins(16, 16, 16, 16);
    auto* previewComposer = new PromptComposer(&previewWindow);
    previewComposer->setAttachments({PromptAttachment(QStringLiteral("PromptComposer.cpp"), QStringLiteral("C++"))});
    previewComposer->setModeOptions({QStringLiteral("Gemini 2.5 Pro"), QStringLiteral("Claude 3.7")});
    previewComposer->setMaxLength(2000);
    previewLayout->addWidget(previewComposer);
    previewLayout->addStretch(1);
    previewWindow.show();
    qApp->exec();
}
