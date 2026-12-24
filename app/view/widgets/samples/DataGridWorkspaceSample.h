#ifndef GALLERY_DATAGRIDWORKSPACESAMPLE_H
#define GALLERY_DATAGRIDWORKSPACESAMPLE_H

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QHBoxLayout>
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
        auto* description = new textfields::Label(QStringLiteral("Search, combine filters, and arrange your columns."),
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
        for (int r = 0; r < names.size(); ++r) {
            auto* priority = new QStandardItem;
            priority->setData(r % 4 + 1, Qt::EditRole);
            priority->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_model->appendRow({new QStandardItem(names.at(r)), new QStandardItem(owners.at(r % 4)),
                new QStandardItem(r % 3 == 0 ? QStringLiteral("Review") : QStringLiteral("Active")), priority});
        }
        m_proxy = new ProjectFilterModel(this);
        m_proxy->setSourceModel(m_model);
        m_grid = new collections::DataGrid(this);
        m_grid->setObjectName(QStringLiteral("workspaceDataGrid"));
        m_grid->setAccessibleName(QStringLiteral("Projects"));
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
        m_summary->setText(QStringLiteral("%1 of %2 projects · %3 selected")
                .arg(m_proxy->rowCount())
                .arg(m_model->rowCount())
                .arg(m_grid->selectionModel()->selectedRows().size()));
    }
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
