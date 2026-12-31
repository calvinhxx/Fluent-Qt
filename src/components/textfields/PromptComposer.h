#ifndef FLUENTQT_COMPONENTS_TEXTFIELDS_PROMPTCOMPOSER_H
#define FLUENTQT_COMPONENTS_TEXTFIELDS_PROMPTCOMPOSER_H

#include "../../compatibility/LibraryExport.h"
#include <memory>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>
#include <QWidget>

#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

class QDragEnterEvent;
class QDragLeaveEvent;
class QDragMoveEvent;
class QDropEvent;
class QEvent;
class QPaintEvent;
class QResizeEvent;

namespace fluent::textfields {

struct PromptAttachment;

/**
 * @brief Multimodal AI prompt composer combining attachment context chips, an auto-sizing editor, model selector, character counter, and Send/Stop actions.
 * zh_CN: 多模态 AI 提示词输入框组件，集成上下文附件标签条、自适应高度编辑区、模型/模式选择、字数统计与发送/停止操作栏。
 *
 * Composes Fluent TextEdit, ComboBox, Button, Label, and FlexLayout primitives
 * inside an elevated Fluent input card. Supports Enter vs Ctrl+Enter submission
 * policies, Shift+Enter newlines, generating/streaming Stop state transitions,
 * and local-file drag-and-drop. Confirming an IME candidate keeps the draft intact.
 * The draft remains editable while generating. The limit uses QString length (UTF-16 code units).
 * zh_CN: 基于 Fluent TextEdit、ComboBox、Button、Label 与 FlexLayout 组合构建，
 * 支持 Enter / Ctrl+Enter 提交、Shift+Enter 换行和本地文件拖入。输入法确认候选时保留草稿。
 * 生成期间可以继续编辑草稿，长度上限按 QString 的 UTF-16 码元计算。
 */
class FLUENT_QT_EXPORT PromptComposer : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    /**
     * @brief Current plain-text prompt content inside the composer editor.
     * zh_CN: 编辑框当前的纯文本提示词内容。
     */
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    /**
     * @brief Placeholder text displayed while the prompt editor is empty.
     * zh_CN: 输入框内容为空时显示的占位提示文本。
     */
    Q_PROPERTY(QString placeholderText READ placeholderText WRITE setPlaceholderText NOTIFY placeholderTextChanged)
    /**
     * @brief Whether the downstream assistant is generating a response (swaps Send to Stop and pauses submission).
     * zh_CN: 是否处于生成回复状态（为 true 时将发送按钮切换为停止按钮并阻止重复提交）。
     */
    Q_PROPERTY(bool generating READ isGenerating WRITE setGenerating NOTIFY generatingChanged)
    /**
     * @brief Enable follow-up requests from the send shortcut during generation. Disabled by default.
     * zh_CN: 生成中允许使用发送快捷键请求追问，默认关闭。
     */
    Q_PROPERTY(bool followUpEnabled READ isFollowUpEnabled WRITE setFollowUpEnabled NOTIFY followUpEnabledChanged)
    /**
     * @brief Whether editing, attaching files, changing modes, and submitting are disabled.
     * zh_CN: 是否设为只读状态（禁止编辑内容、管理附件与提交）。
     */
    Q_PROPERTY(bool readOnly READ isReadOnly WRITE setReadOnly NOTIFY readOnlyChanged)
    /**
     * @brief Keyboard shortcut policy distinguishing Enter vs Ctrl/Cmd+Enter submission.
     * zh_CN: 键盘提交快捷键策略，控制 Enter 直接提交或 Ctrl/Cmd+Enter 提交。
     */
    Q_PROPERTY(SubmitBehavior submitBehavior READ submitBehavior WRITE setSubmitBehavior NOTIFY submitBehaviorChanged)
    /**
     * @brief Minimum visible text lines reserved by the auto-sizing prompt editor.
     * zh_CN: 自适应编辑区保留的最少可见行数。
     */
    Q_PROPERTY(int minVisibleLines READ minVisibleLines WRITE setMinVisibleLines NOTIFY layoutMetricsChanged)
    /**
     * @brief Maximum visible text lines before the prompt editor scrolls internally.
     * zh_CN: 自适应编辑区在出现内部滚动前最多展开的可见行数。
     */
    Q_PROPERTY(int maxVisibleLines READ maxVisibleLines WRITE setMaxVisibleLines NOTIFY layoutMetricsChanged)
    /**
     * @brief Optional soft character limit (0 disables the limit and hides the counter pill).
     * zh_CN: 可选的字数上限（0 表示不限制并隐藏计数标签；超出上限时会禁用提交并高亮提醒）。
     */
    Q_PROPERTY(int maxLength READ maxLength WRITE setMaxLength NOTIFY maxLengthChanged)
    /**
     * @brief Whether the attach icon button is visible in the bottom toolbar.
     * zh_CN: 底部工具栏左侧是否显示添加附件按钮。
     */
    Q_PROPERTY(bool attachButtonVisible
        READ isAttachButtonVisible
        WRITE setAttachButtonVisible
        NOTIFY attachButtonVisibleChanged)
    /**
     * @brief Whether dragging local file URLs onto the composer highlights and emits filesDropped().
     * zh_CN: 是否允许拖拽本地文件到输入框以高亮边框并发出 filesDropped() 信号。
     */
    Q_PROPERTY(bool fileDropEnabled READ isFileDropEnabled WRITE setFileDropEnabled NOTIFY fileDropEnabledChanged)
    /**
     * @brief Whether submit() clears the editor text automatically upon emission.
     * zh_CN: 成功触发 submit() 后是否自动清空编辑区文本。
     */
    Q_PROPERTY(bool clearOnSubmit READ isClearOnSubmit WRITE setClearOnSubmit NOTIFY clearOnSubmitChanged)
    /**
     * @brief Whether to draw the card background and border. Focus emphasizes the border. Exceeding maxLength adds a warning underline.
     * zh_CN: 是否绘制卡片背景和边框。编辑区获得焦点时突出外框，超过 maxLength 时在底部显示警示线。
     */
    Q_PROPERTY(bool frameVisible READ isFrameVisible WRITE setFrameVisible NOTIFY frameVisibleChanged)
    /**
     * @brief Custom muted helper text shown beside the action controls (auto-generated when empty).
     * zh_CN: 显示在操作区旁的自定义辅助提示文本（为空时按提交策略与运行状态自动生成）。
     */
    Q_PROPERTY(QString footerHint READ footerHint WRITE setFooterHint NOTIFY footerHintChanged)
    /**
     * @brief Whether the footer helper hint label is displayed when space permits.
     * zh_CN: 宽度充足时是否显示底部辅助提示标签。
     */
    Q_PROPERTY(bool footerHintVisible
        READ isFooterHintVisible
        WRITE setFooterHintVisible
        NOTIFY footerHintVisibleChanged)
    /**
     * @brief Optional label beside the Send glyph (empty renders an icon-only Accent button).
     * zh_CN: 发送按钮文字（为空时仅显示强调色发送图标按钮）。
     */
    Q_PROPERTY(QString sendButtonText READ sendButtonText WRITE setSendButtonText NOTIFY sendButtonTextChanged)
    /**
     * @brief Optional label beside the Stop glyph while generating (default "Stop").
     * zh_CN: 生成中停止按钮文字（默认为 "Stop"，为空时仅显示停止图标按钮）。
     */
    Q_PROPERTY(QString stopButtonText READ stopButtonText WRITE setStopButtonText NOTIFY stopButtonTextChanged)
    /**
     * @brief Optional selectable model or agent mode entries shown in a compact ComboBox.
     * zh_CN: 可选的模型或对话模式列表；非空时在底部工具栏显示紧凑型 ComboBox 选择器。
     */
    Q_PROPERTY(QStringList modeOptions READ modeOptions WRITE setModeOptions NOTIFY modeOptionsChanged)
    /**
     * @brief Currently active model or mode entry selected from modeOptions.
     * zh_CN: 当前在 modeOptions 中选中的模型或模式名称。
     */
    Q_PROPERTY(QString currentMode READ currentMode WRITE setCurrentMode NOTIFY currentModeChanged)
    /**
     * @brief Total number of attachment or context chips currently shown in the composer.
     * zh_CN: 当前已挂载到输入框的附件或上下文标签数量。
     */
    Q_PROPERTY(int attachmentCount READ attachmentCount NOTIFY attachmentsChanged)
    /**
     * @brief Whether submit() can currently fire (enabled, non-readOnly, non-generating, within maxLength, non-empty prompt or attachments).
     * zh_CN: 当前是否满足提交条件（启用、非只读、非生成中、未超字数且包含非空文本或附件）。
     */
    Q_PROPERTY(bool canSubmit READ canSubmit NOTIFY canSubmitChanged)

public:
    /**
     * @brief Keyboard submission shortcut policy.
     * zh_CN: 键盘回车提交策略。
     */
    enum class SubmitBehavior {
        EnterSubmits = 0,
        CtrlEnterSubmits = 1,
    };
    Q_ENUM(SubmitBehavior)

    explicit PromptComposer(QWidget* parent = nullptr);
    explicit PromptComposer(const QString& placeholder, QWidget* parent = nullptr);
    ~PromptComposer() override;

    QString text() const;
    void setText(const QString& text);

    QString placeholderText() const { return m_placeholderText; }
    void setPlaceholderText(const QString& placeholder);

    bool isGenerating() const { return m_generating; }
    void setGenerating(bool generating);

    bool isFollowUpEnabled() const;
    void setFollowUpEnabled(bool enabled);

    bool isReadOnly() const { return m_readOnly; }
    void setReadOnly(bool readOnly);

    SubmitBehavior submitBehavior() const { return m_submitBehavior; }
    void setSubmitBehavior(SubmitBehavior behavior);

    int minVisibleLines() const { return m_minVisibleLines; }
    void setMinVisibleLines(int lines);

    int maxVisibleLines() const { return m_maxVisibleLines; }
    void setMaxVisibleLines(int lines);

    int maxLength() const { return m_maxLength; }
    void setMaxLength(int maxLength);

    bool isAttachButtonVisible() const { return m_attachButtonVisible; }
    void setAttachButtonVisible(bool visible);

    bool isFileDropEnabled() const { return m_fileDropEnabled; }
    void setFileDropEnabled(bool enabled);

    bool isClearOnSubmit() const { return m_clearOnSubmit; }
    void setClearOnSubmit(bool clear);

    bool isFrameVisible() const { return m_frameVisible; }
    void setFrameVisible(bool visible);

    QString footerHint() const { return m_footerHint; }
    void setFooterHint(const QString& hint);

    bool isFooterHintVisible() const { return m_footerHintVisible; }
    void setFooterHintVisible(bool visible);

    QString sendButtonText() const { return m_sendButtonText; }
    void setSendButtonText(const QString& text);

    QString stopButtonText() const { return m_stopButtonText; }
    void setStopButtonText(const QString& text);

    QStringList modeOptions() const { return m_modeOptions; }
    void setModeOptions(const QStringList& options);

    /** @brief Optional custom control in place of the built-in mode selector.
     * zh_CN: 用于替换内置模式选择器的可选控件。 */
    QWidget* modeWidget() const;
    /** @brief Takes ownership until reparented. Pass nullptr to restore the mode options.
     * Replaced controls are deleted on the next event loop turn unless moved or reinstalled.
     * zh_CN: 接管控件直到它被移出。传入空指针恢复内置模式选项。
     * 被替换的控件会在事件循环中延迟销毁，移出或重新装入的控件除外。 */
    void setModeWidget(QWidget* widget);

    QString currentMode() const { return m_currentMode; }
    void setCurrentMode(const QString& mode);

    int attachmentCount() const;
    bool canSubmit() const;

    /**
     * @brief Returns a copy of the attachment at index, or a default PromptAttachment when out of range.
     * zh_CN: 返回指定索引的附件副本；索引越界时返回默认 PromptAttachment。
     */
    PromptAttachment attachmentAt(int index) const;
    /**
     * @brief Returns all current attachments in display order.
     * zh_CN: 按显示顺序返回当前全部附件或上下文标签。
     */
    QVector<PromptAttachment> attachments() const;
    /**
     * @brief Returns the index of the first attachment matching id, or -1 if id is empty or missing.
     * zh_CN: 返回匹配指定 id 的附件索引；id 为空或不存在时返回 -1。
     */
    int indexOfAttachmentId(const QString& id) const;

    /**
     * @brief Replaces all attachments, normalizing empty ids and deduplicating repeated ids.
     * zh_CN: 替换全部附件列表，自动补全空 id 并按首次出现顺序去重。
     * Explicit ids take priority. Entries without ids retain their id by source URL
     * (or label if absent) and occurrence among matches.
     * zh_CN: 显式 id 优先。无 id 项按来源 URL（缺省时按标签）及同名项出现顺序复用 id。
     */
    void setAttachments(const QVector<PromptAttachment>& attachments);
    /**
     * @brief Appends one attachment chip and returns its index, or -1 if a non-empty id already exists.
     * zh_CN: 追加一个附件标签并返回索引；若非空 id 已存在则返回 -1。
     */
    int addAttachment(const PromptAttachment& attachment);
    /**
     * @brief Removes the attachment at index and emits attachmentRemoved(); returns false if out of range.
     * zh_CN: 移除指定索引的附件并发出 attachmentRemoved() 信号；越界返回 false。
     */
    bool removeAttachment(int index);
    /**
     * @brief Removes the attachment matching id; returns false if id is empty or missing.
     * zh_CN: 根据 id 移除附件；id 为空或未找到时返回 false。
     */
    bool removeAttachmentById(const QString& id);

    /**
     * @brief Moves keyboard focus directly to the inner prompt text editor.
     * zh_CN: 将键盘焦点直接定位到内部提示词编辑框。
     */
    void focusEditor();

    void onThemeUpdated() override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;

public slots:
    /**
     * @brief Validates canSubmit(), snapshots text and attachments, optionally clears text, and emits submitted().
     * zh_CN: 校验当前是否可提交，捕获文本与附件快照，按 clearOnSubmit 清空文本后发出 submitted() 信号。
     */
    bool submit();
    /**
     * @brief Emits stopRequested() when the composer is enabled and currently in generating state.
     * zh_CN: 当组件启用且处于生成状态时发出 stopRequested() 信号。
     */
    void requestStop();
    /**
     * @brief Clears only the editor text while leaving attached context chips untouched.
     * zh_CN: 仅清空编辑框文本内容，保留已附加的上下文标签。
     */
    void clear();
    /**
     * @brief Removes all attachment chips from the composer.
     * zh_CN: 清空所有附件与上下文标签。
     */
    void clearAttachments();

signals:
    void textChanged();
    void placeholderTextChanged(const QString& placeholder);
    void generatingChanged(bool generating);
    void followUpEnabledChanged(bool enabled);
    /**
     * @brief Emitted for a valid follow-up draft. The host reads the draft and decides when to clear it.
     * zh_CN: 追问草稿有效时发出，由宿主读取草稿并决定何时清空。
     */
    void followUpRequested();
    void readOnlyChanged(bool readOnly);
    void submitBehaviorChanged(fluent::textfields::PromptComposer::SubmitBehavior behavior);
    void layoutMetricsChanged();
    void maxLengthChanged(int maxLength);
    void attachButtonVisibleChanged(bool visible);
    void fileDropEnabledChanged(bool enabled);
    void clearOnSubmitChanged(bool clear);
    void frameVisibleChanged(bool visible);
    void footerHintChanged(const QString& hint);
    void footerHintVisibleChanged(bool visible);
    void sendButtonTextChanged(const QString& text);
    void stopButtonTextChanged(const QString& text);
    void modeOptionsChanged(const QStringList& options);
    void currentModeChanged(const QString& mode);
    void attachmentsChanged();
    void canSubmitChanged(bool canSubmit);
    void submitted(const QString& prompt, const QVector<fluent::textfields::PromptAttachment>& attachments);
    void stopRequested();
    void attachRequested();
    void filesDropped(const QList<QUrl>& urls);
    void attachmentClicked(int index);
    void attachmentRemoved(int index, const QString& id);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void changeEvent(QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;

    QString m_placeholderText = QStringLiteral("Ask anything...");
    bool m_generating = false;
    bool m_readOnly = false;
    SubmitBehavior m_submitBehavior = SubmitBehavior::EnterSubmits;
    int m_minVisibleLines = 2;
    int m_maxVisibleLines = 8;
    int m_maxLength = 0;
    bool m_attachButtonVisible = true;
    bool m_fileDropEnabled = true;
    bool m_clearOnSubmit = true;
    bool m_frameVisible = true;
    QString m_footerHint;
    bool m_footerHintVisible = true;
    QString m_sendButtonText;
    QString m_stopButtonText = QStringLiteral("Stop");
    QStringList m_modeOptions;
    QString m_currentMode;
};

/**
 * @brief Value record describing an attached file or context chip inside PromptComposer.
 * zh_CN: 描述 PromptComposer 中单个文件附件或上下文标签的值类型数据结构。
 */
struct FLUENT_QT_EXPORT PromptAttachment {
    QString id;
    QString label;
    QString detail;
    QString badgeText;
    QUrl sourceUrl;
    bool removable = true;

    PromptAttachment() = default;
    explicit PromptAttachment(const QString& label,
        const QString& badgeText = QString(),
        const QString& detail = QString(),
        const QString& id = QString(),
        const QUrl& sourceUrl = QUrl(),
        bool removable = true);

    bool operator==(const PromptAttachment& other) const;
    bool operator!=(const PromptAttachment& other) const { return !(*this == other); }
};

} // namespace fluent::textfields

Q_DECLARE_METATYPE(fluent::textfields::PromptComposer::SubmitBehavior)
Q_DECLARE_METATYPE(fluent::textfields::PromptAttachment)
Q_DECLARE_METATYPE(QVector<fluent::textfields::PromptAttachment>)

#endif // FLUENTQT_COMPONENTS_TEXTFIELDS_PROMPTCOMPOSER_H
