#ifndef FLUENTQT_COMPONENTS_LAYOUT_DATAGRIDTOOLBAR_H
#define FLUENTQT_COMPONENTS_LAYOUT_DATAGRIDTOOLBAR_H

#include "../../compatibility/LibraryExport.h"
#include <QJsonObject>
#include <QPointer>
#include <QVariantMap>
#include <QWidget>
#include "../collections/DataGrid.h"
#include "../foundation/FluentElement.h"
#include "../foundation/QMLPlus.h"

class QLayout;
namespace fluent::collections {
class DataGrid;
}
namespace fluent::textfields {
class LineEdit;
}
namespace fluent::basicinput {
class Button;
class DropDownButton;
class MultiSelectComboBox;
} // namespace fluent::basicinput
namespace fluent::menus_toolbars {
class FluentMenu;
}

namespace fluent::layout {

/**
 * @brief Toolbar with search, multi-select filters, column management and named DataGrid views.
 * Emits signals when search text or filters change; data filtering stays handled by the application.
 * zh_CN: 为 DataGrid 提供搜索、多选筛选、列管理及命名视图。实际数据过滤由应用处理。
 */
class FLUENT_QT_EXPORT DataGridToolBar : public QWidget, public FluentElement, public QMLPlus {
    Q_OBJECT
    Q_PROPERTY(fluent::collections::DataGrid* dataGrid READ dataGrid WRITE setDataGrid NOTIFY dataGridChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(QVariantMap filters READ filters NOTIFY filtersChanged)
public:
    explicit DataGridToolBar(QWidget* parent = nullptr);
    ~DataGridToolBar() override;

    fluent::collections::DataGrid* dataGrid() const;
    /** @brief Binds the target DataGrid (still managed by the caller; not deleted by this toolbar).
     * zh_CN: 关联目标 DataGrid（仍由应用管理，不会随工具栏销毁）。 */
    void setDataGrid(fluent::collections::DataGrid* grid);
    QString searchText() const;
    void setSearchText(const QString& text);
    QVariantMap filters() const;

    /**
     * @brief Adds a multi-select filter dropdown owned by the toolbar; empty or duplicate keys are ignored.
     * zh_CN: 添加一个多选筛选下拉框（由工具栏管理生命周期）；空键或重复键将被忽略。
     */
    fluent::basicinput::MultiSelectComboBox*
    addFilter(const QString& key, const QString& label, const QStringList& options);
    /**
     * @brief Selects matching option values for the given filter key, ignoring unknown or duplicate values.
     * zh_CN: 为指定筛选键选中匹配的选项值，忽略未知或重复值。
     */
    void setFilterValues(const QString& key, const QStringList& values);
    void removeFilter(const QString& key);
    void clearFilters();

    /** @brief Returns saved names in case-sensitive key order.
     * zh_CN: 按区分大小写的名称顺序返回已保存的视图。 */
    QStringList viewNames() const;
    /** @brief Saves search, filters and column state, replacing a view of the same trimmed, nonempty name.
     * zh_CN: 保存搜索、筛选与列布局，名称去除首尾空白后不可为空，同名视图将被更新。 */
    bool saveView(const QString& name);
    /** @brief Applies a named view to a compatible grid. Missing selected filter options or a different column
     * schema reject the request before changing the criteria.
     * zh_CN: 恢复命名视图。缺少已选筛选项或列结构不匹配时，拒绝恢复并保留现有筛选条件。 */
    bool restoreView(const QString& name);
    /** @brief Removes a saved view without changing the live grid.
     * zh_CN: 删除已保存的视图，不改变当前表格。 */
    bool removeView(const QString& name);
    /** @brief Serializes the named views for application-managed storage. No model data is included.
     * zh_CN: 将命名视图序列化，交由应用保存，不包含模型数据。 */
    QByteArray saveViews() const;
    /** @brief Replaces the collection without applying any view. Column and filter compatibility is checked on use.
     * zh_CN: 导入并替换命名视图集合，不切换当前视图。应用视图时才检查列和筛选条件是否兼容。 */
    bool restoreViews(const QByteArray& state);

    fluent::textfields::LineEdit* searchField() const { return m_search; }
    fluent::basicinput::Button* clearButton() const { return m_clear; }
    fluent::basicinput::DropDownButton* columnsButton() const { return m_columns; }
    void onThemeUpdated() override;

signals:
    void dataGridChanged(fluent::collections::DataGrid* grid);
    void searchTextChanged(const QString& text);
    void filtersChanged();
    /** @brief Emitted once when saved view names or their contents change.
     * zh_CN: 已保存的视图名称或内容发生变化时发出一次。 */
    void viewsChanged();

private:
    void rebuildColumnsMenu();
    void updateClearButton();
    void notifyFiltersChanged();
    void applyCriteria(const QString& search, const QVariantMap& filters);
    QPointer<fluent::collections::DataGrid> m_grid;
    QMetaObject::Connection m_gridDestroyed;
    QMap<QString, QPointer<fluent::basicinput::MultiSelectComboBox>> m_filters;
    fluent::textfields::LineEdit* m_search = nullptr;
    fluent::basicinput::Button* m_clear = nullptr;
    fluent::basicinput::DropDownButton* m_columns = nullptr;
    fluent::menus_toolbars::FluentMenu* m_columnsMenu = nullptr;
    QLayout* m_controls = nullptr;
    bool m_resetting = false;
    QVariantMap m_reportedFilters;
    QJsonObject m_views;
};
} // namespace fluent::layout
#endif
