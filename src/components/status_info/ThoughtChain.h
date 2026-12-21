#ifndef FLUENTQT_COMPONENTS_STATUS_INFO_THOUGHTCHAIN_H
#define FLUENTQT_COMPONENTS_STATUS_INFO_THOUGHTCHAIN_H

#include "../../compatibility/LibraryExport.h"
#include <memory>
#include <QMetaType>
#include <QString>
#include <QUrl>
#include <QVector>
#include <QWidget>

#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

class QEvent;
class QPaintEvent;

namespace fluent::status_info {

struct ThoughtStep;

/**
 * @brief Collapsible AI reasoning and tool-call execution chain with live progress, status rail, and expandable details.
 * zh_CN: 可折叠的 AI 推理与工具调用思维链组件，支持实时进度状态、步骤连接线及可展开详情/代码块。
 *
 * Displays an aggregate header with running progress indicator and summary pill,
 * vertical connected steps across Pending/Running/Completed/Warning/Error/Skipped
 * states, incremental streaming detail updates via embedded MarkdownView, and
 * embedded CodeBlock payloads without blocking interactive UI threads.
 * zh_CN: 顶部展示带运行进度环与汇总胶囊的可折叠标题栏；主体以纵向连接线展示各推理/工具步骤的等待、运行、完成、警告、错误与跳过状态，支持流式增量追加 Markdown/纯文本详情及内嵌代码块。
 */
class FLUENT_QT_EXPORT ThoughtChain : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    /**
     * @brief Header title displayed for the reasoning chain.
     * zh_CN: 思维链顶部显示的标题文本。
     */
    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    /**
     * @brief Optional custom summary text shown in the header capsule (auto-generated when empty).
     * zh_CN: 标题栏汇总胶囊的自定义文本（为空时自动根据步骤数与耗时生成）。
     */
    Q_PROPERTY(QString subtitle READ subtitle WRITE setSubtitle NOTIFY subtitleChanged)
    /**
     * @brief Whether the outer step list is expanded below the header.
     * zh_CN: 外层思维链步骤列表是否处于展开状态。
     */
    Q_PROPERTY(bool expanded READ isExpanded WRITE setExpanded NOTIFY expandedChanged)
    /**
     * @brief Whether clicking or activating the header toggles outer expansion.
     * zh_CN: 是否允许通过点击或激活标题栏折叠/展开步骤列表。
     */
    Q_PROPERTY(bool collapsible READ isCollapsible WRITE setCollapsible NOTIFY collapsibleChanged)
    /**
     * @brief Whether the chain uses compact spacing and single-line step density.
     * zh_CN: 是否启用紧凑排版与精简行距模式。
     */
    Q_PROPERTY(bool compact READ isCompact WRITE setCompact NOTIFY compactChanged)
    /**
     * @brief Whether the outer Fluent card surface and border are painted.
     * zh_CN: 是否绘制外层 Fluent 卡片背景与边框。
     */
    Q_PROPERTY(bool frameVisible READ isFrameVisible WRITE setFrameVisible NOTIFY frameVisibleChanged)
    /**
     * @brief Whether vertical connector rails link adjacent step status nodes.
     * zh_CN: 是否在相邻步骤节点之间绘制纵向连接线。
     */
    Q_PROPERTY(bool connectorLinesVisible
        READ isConnectorLinesVisible
        WRITE setConnectorLinesVisible
        NOTIFY connectorLinesVisibleChanged)
    /**
     * @brief Whether steps with expandable content automatically expand while Running.
     * zh_CN: 当包含详情或代码的步骤进入 Running 状态时是否自动展开详情面板。
     */
    Q_PROPERTY(bool autoExpandRunning
        READ isAutoExpandRunning
        WRITE setAutoExpandRunning
        NOTIFY autoExpandRunningChanged)
    /**
     * @brief Total number of steps currently present in the chain.
     * zh_CN: 当前思维链中的总步骤数量。
     */
    Q_PROPERTY(int stepCount READ stepCount NOTIFY stepCountChanged)
    /**
     * @brief Number of steps currently in Completed state.
     * zh_CN: 当前处于 Completed 完成状态的步骤数量。
     */
    Q_PROPERTY(int completedStepCount READ completedStepCount NOTIFY stepsChanged)
    /**
     * @brief Whether any step is currently in Running state.
     * zh_CN: 当前是否存在处于 Running 运行状态的步骤。
     */
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    /**
     * @brief Sum of non-negative step durations in milliseconds across all steps.
     * zh_CN: 全部步骤有效耗时的累计毫秒数。
     */
    Q_PROPERTY(int totalDurationMs READ totalDurationMs NOTIFY stepsChanged)

public:
    /**
     * @brief Execution state of an individual reasoning or tool-call step.
     * zh_CN: 单个推理或工具调用步骤的执行状态。
     */
    enum class StepStatus { Pending, Running, Completed, Warning, Error, Skipped };
    Q_ENUM(StepStatus)

    explicit ThoughtChain(QWidget* parent = nullptr);
    explicit ThoughtChain(const QString& title, QWidget* parent = nullptr);
    ~ThoughtChain() override;

    QString title() const { return m_title; }
    void setTitle(const QString& title);

    QString subtitle() const { return m_subtitle; }
    void setSubtitle(const QString& subtitle);

    bool isExpanded() const { return m_expanded; }
    void setExpanded(bool expanded);

    bool isCollapsible() const { return m_collapsible; }
    void setCollapsible(bool collapsible);

    bool isCompact() const { return m_compact; }
    void setCompact(bool compact);

    bool isFrameVisible() const { return m_frameVisible; }
    void setFrameVisible(bool visible);

    bool isConnectorLinesVisible() const { return m_connectorLinesVisible; }
    void setConnectorLinesVisible(bool visible);

    bool isAutoExpandRunning() const { return m_autoExpandRunning; }
    void setAutoExpandRunning(bool enabled);

    int stepCount() const;
    int completedStepCount() const;
    bool isRunning() const;
    int totalDurationMs() const;

    /**
     * @brief Returns a copy of the step at index, or a default ThoughtStep when out of range.
     * zh_CN: 返回指定索引的步骤副本；索引越界时返回默认 ThoughtStep。
     */
    ThoughtStep stepAt(int index) const;
    /**
     * @brief Returns all steps in display order.
     * zh_CN: 按展示顺序返回全部步骤。
     */
    QVector<ThoughtStep> steps() const;
    /**
     * @brief Returns the index of the first step matching id, or -1 if id is empty or not found.
     * zh_CN: 返回匹配指定 id 的首个步骤索引；id 为空或未找到时返回 -1。
     */
    int indexOfStepId(const QString& id) const;

    /**
     * @brief Replaces the step list while reusing existing row widgets incrementally.
     * zh_CN: 替换步骤列表，并增量复用现有步骤行控件以减少重绘闪烁。
     */
    void setSteps(const QVector<ThoughtStep>& steps);
    /**
     * @brief Appends a step by title, status, and description and returns its index.
     * zh_CN: 按标题、状态与说明追加一个步骤并返回其索引。
     */
    int addStep(const QString& title, StepStatus status = StepStatus::Pending, const QString& description = QString());
    /**
     * @brief Appends a structured ThoughtStep and returns its index.
     * zh_CN: 追加结构化 ThoughtStep 并返回其索引。
     */
    int addStep(const ThoughtStep& step);
    /**
     * @brief Inserts a step at the given index; returns false if index is out of range.
     * zh_CN: 在指定位置插入步骤；索引越界时返回 false。
     */
    bool insertStep(int index, const ThoughtStep& step);
    /**
     * @brief Updates the step at index in place; returns false if index is out of range.
     * zh_CN: 原地更新指定索引的步骤；索引越界时返回 false。
     */
    bool updateStep(int index, const ThoughtStep& step);
    /**
     * @brief Updates the first step matching id; returns false if id is empty or missing.
     * zh_CN: 按 id 查找并更新步骤；id 为空或未找到时返回 false。
     */
    bool updateStepById(const QString& id, const ThoughtStep& step);
    /**
     * @brief Updates a step's status and optionally records durationMs when durationMs >= 0.
     * zh_CN: 更新指定步骤状态；当 durationMs >= 0 时同步更新耗时（负值保留原耗时）。
     */
    bool setStepStatus(int index, StepStatus status, int durationMs = -1);
    /**
     * @brief Appends a streaming text or Markdown chunk to the step detail at index.
     * zh_CN: 向指定步骤的详情内容增量追加流式文本或 Markdown 片段。
     */
    bool appendStepDetail(int index, const QString& chunk);
    /**
     * @brief Expands or collapses an individual step's detail section.
     * zh_CN: 设置单个步骤详情区域的展开或收起状态。
     */
    bool setStepExpanded(int index, bool expanded);
    /**
     * @brief Removes the step at index; returns false if index is out of range.
     * zh_CN: 移除指定索引的步骤；索引越界时返回 false。
     */
    bool removeStep(int index);

    /**
     * @brief Formats millisecond durations into compact human-readable strings (e.g. "180 ms", "2.4 s", "1m 12s").
     * zh_CN: 将毫秒耗时格式化为紧凑可读字符串（如 "180 ms"、"2.4 s"、"1m 12s"）。
     */
    static QString formatDuration(int durationMs);

    void onThemeUpdated() override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;

public slots:
    /**
     * @brief Toggles the outer step list expansion when collapsible is enabled.
     * zh_CN: 当 collapsible 为 true 时切换外层步骤列表展开状态。
     */
    void toggleExpanded();
    /**
     * @brief Expands every step that currently has detail or code content.
     * zh_CN: 展开当前所有包含详情或代码内容的步骤。
     */
    void expandAllSteps();
    /**
     * @brief Collapses all expanded step detail sections.
     * zh_CN: 收起所有步骤的详情区域。
     */
    void collapseAllSteps();
    /**
     * @brief Removes all steps from the chain.
     * zh_CN: 清空思维链中的全部步骤。
     */
    void clearSteps();

signals:
    void titleChanged(const QString& title);
    void subtitleChanged(const QString& subtitle);
    void expandedChanged(bool expanded);
    void collapsibleChanged(bool collapsible);
    void compactChanged(bool compact);
    void frameVisibleChanged(bool visible);
    void connectorLinesVisibleChanged(bool visible);
    void autoExpandRunningChanged(bool enabled);
    void stepCountChanged(int count);
    void stepsChanged();
    void runningChanged(bool running);
    void stepClicked(int index);
    void stepExpandedChanged(int index, bool expanded);
    void stepLinkActivated(int index, const QUrl& url);
    void stepCodeCopied(int index, const QString& language, const QString& code);

protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    struct Private;
    std::unique_ptr<Private> d;

    QString m_title = QStringLiteral("Thought process");
    QString m_subtitle;
    bool m_expanded = true;
    bool m_collapsible = true;
    bool m_compact = false;
    bool m_frameVisible = true;
    bool m_connectorLinesVisible = true;
    bool m_autoExpandRunning = false;
};

/**
 * @brief Data record describing one reasoning, planning, or tool-call step in a ThoughtChain.
 * zh_CN: 描述 ThoughtChain 中单个推理、规划或工具调用步骤的值类型数据结构。
 */
struct FLUENT_QT_EXPORT ThoughtStep {
    QString id;
    QString title;
    QString description;
    QString detail;
    QString badgeText;
    QString code;
    QString codeLanguage = QStringLiteral("plain");
    ThoughtChain::StepStatus status = ThoughtChain::StepStatus::Pending;
    int durationMs = -1;
    bool expanded = false;
    bool detailMarkdown = false;

    ThoughtStep() = default;
    explicit ThoughtStep(const QString& title,
        ThoughtChain::StepStatus status = ThoughtChain::StepStatus::Pending,
        const QString& description = QString());

    bool hasExpandableContent() const { return !detail.isEmpty() || !code.isEmpty(); }
    bool operator==(const ThoughtStep& other) const;
    bool operator!=(const ThoughtStep& other) const { return !(*this == other); }
};

} // namespace fluent::status_info

Q_DECLARE_METATYPE(fluent::status_info::ThoughtChain::StepStatus)
Q_DECLARE_METATYPE(fluent::status_info::ThoughtStep)

#endif // FLUENTQT_COMPONENTS_STATUS_INFO_THOUGHTCHAIN_H
