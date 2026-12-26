#ifndef GALLERY_DATAGRIDWORKSPACESAMPLE_H
#define GALLERY_DATAGRIDWORKSPACESAMPLE_H

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QSet>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QVBoxLayout>

namespace fluent::gallery {

// The app filters rows and decides whether to persist the toolbar's named views.
// zh_CN: 应用负责筛选数据，并决定是否持久化工具栏的命名视图。
class ProjectFilterModel final : public QSortFilterProxyModel {
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void setCriteria(const QString& search, const QVariantMap& filters)
    {
        const auto query = search.trimmed();
        if (query == m_search && filters == m_filters)
            return;
        m_search = query;
        m_filters = filters;
        invalidateFilter();
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override
    {
        bool matchesText = m_search.isEmpty();
        for (int c = 0; !matchesText && c < sourceModel()->columnCount(parent); ++c)
            matchesText =
                sourceModel()->index(row, c, parent).data().toString().contains(m_search, Qt::CaseInsensitive);
        if (!matchesText)
            return false;
        for (const auto& pair : {qMakePair(QStringLiteral("owner"), 1), qMakePair(QStringLiteral("status"), 2)}) {
            const auto values = m_filters.value(pair.first).toStringList();
            if (!values.isEmpty() && !values.contains(sourceModel()->index(row, pair.second, parent).data().toString()))
                return false;
        }
        return true;
    }

private:
    QString m_search;
    QVariantMap m_filters;
};

class DataGridWorkspaceSample final : public layout::Card {
public:
    explicit DataGridWorkspaceSample(QWidget* parent = nullptr) : Card(parent)
    {
        setObjectName(QStringLiteral("dataGridWorkspace"));
        setBorderVisible(false);
        setMaximumWidth(864);
        setMinimumWidth(300);
        setMinimumHeight(480);
        auto* body = new QVBoxLayout(this);
        body->setContentsMargins(24, 24, 24, 24);
        body->setSpacing(12);
        auto* title = new textfields::Label(QStringLiteral("Projects"), this);
        title->setFluentTypography(Typography::FontRole::Subtitle);
        body->addWidget(title);
        auto* description = new textfields::Label(
            QStringLiteral("Select several projects, then switch to In review and back. Hidden selections are kept."),
            this);
        description->setFluentTypography(Typography::FontRole::Caption);
        description->setTextColorRole(textfields::Label::TextColorRole::Secondary);
        description->setWordWrap(true);
        body->addWidget(description);

        m_toolbar = new layout::DataGridToolBar(this);
        m_toolbar->searchField()->setPlaceholderText(QStringLiteral("Search projects…"));
        auto* status = m_toolbar->addFilter(QStringLiteral("status"), QStringLiteral("Status"),
            {QStringLiteral("Active"), QStringLiteral("Review")});
        auto* owner = m_toolbar->addFilter(QStringLiteral("owner"), QStringLiteral("Owner"),
            {QStringLiteral("Maya"), QStringLiteral("Noah"), QStringLiteral("Priya"), QStringLiteral("Riley")});
        status->setMaximumWidth(144);
        owner->setMaximumWidth(144);
        body->addWidget(m_toolbar);

        m_model = new QStandardItemModel(this);
        m_model->setHorizontalHeaderLabels(
            {QStringLiteral("Project"), QStringLiteral("Owner"), QStringLiteral("Status"), QStringLiteral("Priority")});
        m_model->setHeaderData(3, Qt::Horizontal, int(Qt::AlignRight | Qt::AlignVCenter), Qt::TextAlignmentRole);
        const QStringList names{QStringLiteral("Aurora"), QStringLiteral("Beacon"), QStringLiteral("Canvas"),
            QStringLiteral("Delta"), QStringLiteral("Ember"), QStringLiteral("Fjord"), QStringLiteral("Grove"),
            QStringLiteral("Harbor")};
        const QStringList owners{QStringLiteral("Maya"), QStringLiteral("Noah"), QStringLiteral("Priya"),
            QStringLiteral("Riley")};
        const int ids[] = {105, 212, 308, 447, 501, 613, 738, 859};
        for (int r = 0; r < names.size(); ++r) {
            auto* project = new QStandardItem(names.at(r));
            project->setData(ids[r], ProjectIdRole);
            auto* priority = new QStandardItem;
            priority->setData(r % 4 + 1, Qt::EditRole);
            priority->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_model->appendRow({project, new QStandardItem(owners.at(r % 4)),
                new QStandardItem(r % 3 == 0 ? QStringLiteral("Review") : QStringLiteral("Active")), priority});
        }
        m_proxy = new ProjectFilterModel(this);
        m_proxy->setSourceModel(m_model);
        m_grid = new collections::DataGrid(this);
        m_grid->setObjectName(QStringLiteral("workspaceDataGrid"));
        m_grid->setAccessibleName(QStringLiteral("Projects"));
        // Record IDs before Qt drops the disappearing proxy rows from its visible selection.
        // zh_CN: 在 Qt 从可见选择中移除被筛掉的行之前，记录这些项目的稳定 ID。
        connect(m_proxy, &QAbstractItemModel::rowsAboutToBeRemoved, this,
            [this](const QModelIndex&, int first, int last) {
                const auto selected = m_grid->selectionModel()->selectedRows();
                for (const auto& index : selected) {
                    if (index.row() >= first && index.row() <= last)
                        m_hidden << index.data(ProjectIdRole).toInt();
                }
            });
        m_grid->setModel(m_proxy);
        m_grid->setBorderVisible(false);
        m_grid->setPlaceholderText(QStringLiteral("No projects match these filters."));
        m_grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_grid->setSelectionMode(collections::SelectionMode::Extended);
        m_grid->setSortingEnabled(true);
        m_grid->sortByColumn(0, Qt::AscendingOrder);
        m_grid->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
        m_grid->setColumnWidth(0, 184);
        m_grid->setColumnWidth(1, 124);
        m_grid->setColumnWidth(2, 116);
        m_grid->setColumnWidth(3, 118);
        m_grid->horizontalHeader()->setStretchLastSection(true);
        m_grid->setMinimumHeight(220);
        m_toolbar->setDataGrid(m_grid);
        body->addWidget(m_grid, 1);

        m_summary = new textfields::Label(this);
        m_summary->setObjectName(QStringLiteral("dataGridSummary"));
        m_summary->setFluentTypography(Typography::FontRole::Caption);
        m_summary->setTextColorRole(textfields::Label::TextColorRole::Secondary);
        m_summary->setWordWrap(true);
        body->addWidget(m_summary);
        auto* actions = new layout::FlexLayout;
        actions->setWrap(layout::FlexLayout::Wrap::Wrap);
        actions->setAlignItems(layout::FlexLayout::AlignItems::Center);
        actions->setColumnGap(10);
        actions->setRowGap(8);
        m_prioritize = new basicinput::Button(QStringLiteral("Set priority to 1"), this);
        m_prioritize->setObjectName(QStringLiteral("dataGridPrioritize"));
        m_includeHidden = new basicinput::CheckBox(QStringLiteral("Include hidden"), this);
        m_includeHidden->setObjectName(QStringLiteral("dataGridIncludeHidden"));
        m_clear = new basicinput::Button(QStringLiteral("Clear selection"), this);
        m_clear->setObjectName(QStringLiteral("dataGridClearSelection"));
        m_clear->setFluentStyle(basicinput::Button::Subtle);
        actions->addWidget(m_prioritize);
        actions->addWidget(m_includeHidden);
        actions->addWidget(m_clear);
        body->addLayout(actions);
        auto* saveRow = new QHBoxLayout;
        m_name = new textfields::LineEdit(this);
        m_name->setObjectName(QStringLiteral("dataGridViewName"));
        m_name->setAccessibleName(QStringLiteral("View name"));
        m_name->setPlaceholderText(QStringLiteral("View name"));
        m_name->setText(QStringLiteral("My view"));
        saveRow->addWidget(m_name, 1);
        auto* save = new basicinput::Button(QStringLiteral("Save view"), this);
        save->setObjectName(QStringLiteral("dataGridSaveView"));
        saveRow->addWidget(save);
        body->addLayout(saveRow);
        auto* viewRow = new QHBoxLayout;
        m_views = new basicinput::ComboBox(this);
        m_views->setObjectName(QStringLiteral("dataGridViews"));
        m_views->setAccessibleName(QStringLiteral("Saved views"));
        m_views->setPlaceholderText(QStringLiteral("Saved views"));
        m_views->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        viewRow->addWidget(m_views, 1);
        auto* restore = new basicinput::Button(QStringLiteral("Restore"), this);
        restore->setObjectName(QStringLiteral("dataGridRestoreView"));
        auto* remove = new basicinput::Button(QStringLiteral("Delete"), this);
        remove->setObjectName(QStringLiteral("dataGridDeleteView"));
        remove->setAccessibleName(QStringLiteral("Delete saved view"));
        viewRow->addWidget(restore);
        viewRow->addWidget(remove);
        body->addLayout(viewRow);

        m_toolbar->saveView(QStringLiteral("All projects"));
        m_toolbar->setFilterValues(QStringLiteral("status"), {QStringLiteral("Review")});
        m_toolbar->saveView(QStringLiteral("In review"));
        m_toolbar->clearFilters();
        const auto updateButtons = [this, save, restore, remove] {
            const auto name = m_name->text().trimmed();
            save->setEnabled(!name.isEmpty());
            save->setText(
                m_toolbar->viewNames().contains(name) ? QStringLiteral("Update") : QStringLiteral("Save view"));
            restore->setEnabled(m_views->currentIndex() >= 0);
            remove->setEnabled(m_views->currentIndex() >= 0);
        };
        const auto refreshViews = [this, updateButtons](const QString& name) {
            const QSignalBlocker blocker(m_views);
            m_views->clear();
            m_views->addItems(m_toolbar->viewNames());
            m_views->setCurrentIndex(m_views->findText(name));
            m_name->setText(name);
            updateButtons();
        };
        refreshViews(QStringLiteral("My view"));
        connect(m_name, &QLineEdit::textChanged, this, updateButtons);
        connect(save, &QAbstractButton::clicked, this, [this, refreshViews] {
            const auto name = m_name->text().trimmed();
            if (m_toolbar->saveView(name)) {
                refreshViews(name);
                notify(QStringLiteral("View saved for this demo"));
            }
        });
        const auto restoreView = [this, updateButtons] {
            const auto name = m_views->currentText();
            if (m_toolbar->restoreView(name)) {
                m_name->setText(name);
                updateButtons();
                notify(QStringLiteral("View restored"));
            }
        };
        connect(m_views, &QComboBox::currentTextChanged, this, restoreView);
        connect(restore, &QAbstractButton::clicked, this, restoreView);
        connect(remove, &QAbstractButton::clicked, this, [this, refreshViews] {
            if (m_toolbar->removeView(m_views->currentText())) {
                refreshViews({});
                notify(QStringLiteral("View deleted"));
            }
        });
        const auto filter = [this] {
            m_proxy->setCriteria(m_toolbar->searchText(), m_toolbar->filters());
            updateSummary();
        };
        connect(m_proxy, &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex&, int first, int last) {
            QItemSelection restored;
            for (int row = first; row <= last && !m_hidden.isEmpty(); ++row) {
                const auto index = m_proxy->index(row, 0);
                if (m_hidden.remove(index.data(ProjectIdRole).toInt()))
                    restored.select(index, index);
            }
            if (!restored.isEmpty())
                m_grid->selectionModel()->select(restored, QItemSelectionModel::Select | QItemSelectionModel::Rows);
            updateSummary();
        });
        connect(m_proxy, &QAbstractItemModel::rowsRemoved, this, &DataGridWorkspaceSample::updateSummary);
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, [this] {
            QSet<int> remaining;
            for (int row = 0; row < m_model->rowCount(); ++row)
                remaining << m_model->index(row, 0).data(ProjectIdRole).toInt();
            m_hidden &= remaining;
            updateSummary();
        });
        connect(m_model, &QAbstractItemModel::modelReset, this, [this] {
            m_hidden.clear();
            updateSummary();
        });
        connect(m_clear, &QAbstractButton::clicked, this, [this] {
            m_hidden.clear();
            m_grid->clearSelection();
            updateSummary();
        });
        connect(m_includeHidden, &QAbstractButton::toggled, this, [this](bool include) {
            m_prioritize->setEnabled(include || m_grid->selectionModel()->hasSelection());
        });
        connect(m_prioritize, &QAbstractButton::clicked, this, [this] {
            // Snapshot the scope first. A priority change can itself change filtering or order.
            // zh_CN: 修改优先级可能改变筛选或排序，先固定本次操作范围。
            QSet<int> ids = m_includeHidden->isChecked() ? m_hidden : QSet<int>{};
            const auto selected = m_grid->selectionModel()->selectedRows();
            for (const auto& index : selected)
                ids << index.data(ProjectIdRole).toInt();
            for (int row = 0; row < m_model->rowCount(); ++row) {
                if (ids.contains(m_model->index(row, 0).data(ProjectIdRole).toInt()))
                    m_model->setData(m_model->index(row, 3), 1);
            }
            updateSummary();
            notify(QStringLiteral("Priority set to 1 · %1 selected").arg(ids.size()));
        });
        connect(m_toolbar, &layout::DataGridToolBar::searchTextChanged, this, filter);
        connect(m_toolbar, &layout::DataGridToolBar::filtersChanged, this, filter);
        connect(m_grid->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateSummary(); });
        m_grid->selectRow(2);
        updateSummary();
    }

private:
    void notify(const QString& message)
    {
        status_info::Toast::showOrUpdateToast(this, QStringLiteral("gallery.action-feedback"), message,
            status_info::Toast::Success, 2200, status_info::Toast::Top, QMargins(16, 50, 16, 16));
    }

    void updateSummary()
    {
        const auto visible = m_grid->selectionModel()->selectedRows().size();
        m_includeHidden->setChecked(false);
        m_includeHidden->setEnabled(!m_hidden.isEmpty());
        m_prioritize->setEnabled(visible > 0);
        m_clear->setEnabled(visible > 0 || !m_hidden.isEmpty());
        m_summary->setText(QStringLiteral("%1 of %2 projects · %3 selected · %4 hidden by filters")
                .arg(m_proxy->rowCount())
                .arg(m_model->rowCount())
                .arg(visible + m_hidden.size())
                .arg(m_hidden.size()));
    }
    static constexpr int ProjectIdRole = Qt::UserRole + 1;
    QSet<int> m_hidden;
    basicinput::Button* m_prioritize = nullptr;
    basicinput::CheckBox* m_includeHidden = nullptr;
    basicinput::Button* m_clear = nullptr;
    layout::DataGridToolBar* m_toolbar = nullptr;
    collections::DataGrid* m_grid = nullptr;
    QStandardItemModel* m_model = nullptr;
    ProjectFilterModel* m_proxy = nullptr;
    textfields::Label* m_summary = nullptr;
    textfields::LineEdit* m_name = nullptr;
    basicinput::ComboBox* m_views = nullptr;
};
} // namespace fluent::gallery
#endif
