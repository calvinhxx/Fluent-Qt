#ifndef FLUENTQT_COMPONENTS_MENUS_TOOLBARS_COMMANDPALETTE_H
#define FLUENTQT_COMPONENTS_MENUS_TOOLBARS_COMMANDPALETTE_H

#include "../../compatibility/LibraryExport.h"
#include <QList>
#include <QStringList>

#include "../dialogs_flyouts/Popup.h"

class QAction;
class QActionEvent;
class QResizeEvent;

namespace fluent::menus_toolbars {

class CommandPalettePrivate;

/**
 * @brief In-window command search palette that binds existing menu or toolbar actions by label and keywords.
 * zh_CN: 窗口内快捷命令搜索面板，可直接绑定现有菜单或工具栏动作，按名称或关键词快速搜索执行。
 */
class FLUENT_QT_EXPORT CommandPalette final : public dialogs_flyouts::Popup {
    Q_OBJECT
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString placeholderText READ placeholderText WRITE setPlaceholderText NOTIFY placeholderTextChanged)
    Q_PROPERTY(QString emptyText READ emptyText WRITE setEmptyText NOTIFY emptyTextChanged)
    Q_PROPERTY(int resultCount READ resultCount NOTIFY resultCountChanged)
    Q_PROPERTY(QAction* currentAction READ currentAction WRITE setCurrentAction NOTIFY currentActionChanged)

public:
    explicit CommandPalette(QWidget* parent = nullptr);
    ~CommandPalette() override;

    /**
     * @brief Registers a borrowed root action or updates its group and keywords.
     * zh_CN: 注册借用的顶层动作或更新其分组与关键词。
     */
    bool addCommand(QAction* action, const QString& group = QString(), const QStringList& keywords = QStringList());
    /**
     * @brief Registers or updates distinct borrowed actions in order with one result refresh.
     * Returns the number accepted. Invalid actions are skipped. All accepted actions share the group and keywords.
     * zh_CN: 按顺序批量注册或更新借用的动作，共用分组与关键词，合并刷新结果。跳过无效和重复项，返回接受的动作数。
     */
    int addCommands(const QList<QAction*>& actions,
        const QString& group = QString(),
        const QStringList& keywords = QStringList());
    /**
     * @brief Adds or updates a borrowed choice under an existing command. Each action belongs to one level.
     * Activating a parent opens its choices without triggering it. Actions with attached menus are not supported.
     * zh_CN: 在已注册命令下添加或更新借用的子项。每个动作只属于一个层级。激活父项只进入下一层，不触发动作。
     * 不支持带菜单的动作。
     */
    bool addSubcommand(QAction* parentCommand,
        QAction* action,
        const QString& group = QString(),
        const QStringList& keywords = QStringList());
    /** @brief Unregisters a command and its descendants without deleting their actions.
     *  zh_CN: 移除命令及其全部子项的注册，不销毁动作。
     */
    bool removeCommand(QAction* action);
    /** @brief Unregisters all commands without deleting the QAction objects.
     *  zh_CN: 清空已注册命令（不销毁 QAction）。
     */
    void clearCommands();
    /** @brief Returns all borrowed actions in registration order, including nested choices.
     * zh_CN: 按注册顺序返回所有借用的动作，包括子项。 */
    QList<QAction*> commands() const;
    /** @brief Returns matching actions at the current level.
     * zh_CN: 返回当前层级中匹配搜索条件的动作。 */
    QList<QAction*> filteredCommands() const;
    /** @brief Returns the entered parents from the root to the current step. Empty at the root.
     * zh_CN: 从顶层起依次返回已进入的父项，顶层返回空列表。 */
    QList<QAction*> currentPath() const;

    QString query() const;
    void setQuery(const QString& query);
    QString placeholderText() const;
    void setPlaceholderText(const QString& text);
    QString emptyText() const;
    void setEmptyText(const QString& text);
    int resultCount() const;
    QAction* currentAction() const;
    void setCurrentAction(QAction* action);

    QSize sizeHint() const override;
    void onThemeUpdated() override;

public slots:
    /** @brief Returns one level in the open palette, restoring its query and selection when possible.
     * zh_CN: 在已打开的面板中返回上一层，尽可能恢复该层的查询和选中项。 */
    bool goBack();
    /**
     * @brief Enters the selected parent or closes the palette, restores focus, and triggers the selected leaf.
     * Returns false when closed or no enabled match is selected.
     * zh_CN: 进入选中的父项，或关闭面板并恢复焦点后触发叶子动作。未打开或无可用项时返回 false。
     */
    bool triggerCurrent();

signals:
    void queryChanged(const QString& query);
    void placeholderTextChanged(const QString& text);
    void emptyTextChanged(const QString& text);
    void resultCountChanged(int count);
    /** @brief Emitted when scrolling reaches the end of a scrollable result list.
     * zh_CN: 滚动到可滚动结果列表的末尾时发出。 */
    void resultEndReached();
    void currentActionChanged(QAction* action);
    void currentPathChanged();

protected:
    void actionEvent(QActionEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void onHostGeometryChanged() override;

private:
    Q_DISABLE_COPY(CommandPalette)
    CommandPalettePrivate* d = nullptr;
};

} // namespace fluent::menus_toolbars

#endif // FLUENTQT_COMPONENTS_MENUS_TOOLBARS_COMMANDPALETTE_H
