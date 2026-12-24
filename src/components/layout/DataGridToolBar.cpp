#include "components/foundation/private/ControlMetrics_p.h"
#include "DataGridToolBar.h"

#include <QFontMetrics>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLayout>
#include <QSet>
#include <QSignalBlocker>
#include <QStringListModel>
#include "components/basicinput/Button.h"
#include "components/basicinput/DropDownButton.h"
#include "components/basicinput/MultiSelectComboBox.h"
#include "components/collections/DataGrid.h"
#include "components/collections/private/DataGridColumnState_p.h"
#include "components/menus_toolbars/Menu.h"
#include "components/textfields/LineEdit.h"
#include "design/Spacing.h"

namespace fluent::layout {
namespace {
constexpr int maxViewsBytes = 8 * 1024 * 1024;

QByteArray encodeViews(const QJsonObject& views)
{
    return QJsonDocument(QJsonObject{{"version", 1}, {"views", views}}).toJson(QJsonDocument::Compact);
}

bool validSavedView(const QJsonObject& view)
{
    if (!view.value("search").isString() || !view.value("filters").isObject() || !view.value("layout").isObject())
        return false;
    // DataGrid owns column schema validation. Importing a collection does not require a live grid.
    // zh_CN: 列结构由 DataGrid 在应用视图时验证，导入视图集合不要求已绑定表格。
    const auto layout = view.value("layout").toObject();
    if (QJsonDocument(layout).toJson(QJsonDocument::Compact).size() > collections::detail::maxColumnStateBytes
        || !collections::detail::validColumnState(layout))
        return false;
    const auto filters = view.value("filters").toObject();
    for (auto it = filters.constBegin(); it != filters.constEnd(); ++it) {
        if (it.key().isEmpty() || !it.value().isArray())
            return false;
        for (const auto& option : it.value().toArray()) {
            if (!option.isString())
                return false;
        }
    }
    return true;
}

void prepareToolBarControl(QWidget* control)
{
    auto policy = control->sizePolicy();
    policy.setVerticalPolicy(QSizePolicy::Preferred);
    control->setSizePolicy(policy);
    control->setMinimumHeight(::Spacing::ControlHeight::Standard);
}

void updateColumnDescription(fluent::basicinput::DropDownButton* button, fluent::collections::DataGrid* grid)
{
    if (!grid || !grid->model()) {
        button->setAccessibleDescription(QString());
        return;
    }
    QStringList visible, pinned;
    auto* header = grid->horizontalHeader();
    for (int v = 0; v < header->count(); ++v) {
        const int c = header->logicalIndex(v);
        const QString name = grid->model()->headerData(c, Qt::Horizontal).toString();
        if (grid->isColumnVisible(c))
            visible.append(name);
        if (grid->isColumnPinned(c))
            pinned.append(name);
    }
    button->setAccessibleDescription(DataGridToolBar::tr("Visible columns: %1. Pinned columns: %2.")
            .arg(visible.isEmpty() ? DataGridToolBar::tr("None") : visible.join(QStringLiteral(", ")),
                pinned.isEmpty() ? DataGridToolBar::tr("None") : pinned.join(QStringLiteral(", "))));
}

// The controls stay alive and keep focus when the toolbar wraps.
// zh_CN: 换行仅改变布局，控件及其焦点保持不变。
class ToolBarLayout final : public QLayout {
public:
    explicit ToolBarLayout(QWidget* parent) : QLayout(parent) { setContentsMargins(0, 0, 0, 0); }
    ~ToolBarLayout() override
    {
        while (auto* item = takeAt(0))
            delete item;
    }
    void addItem(QLayoutItem* item) override
    {
        m_items.append(item);
        invalidate();
    }
    int count() const override { return m_items.size(); }
    QLayoutItem* itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem* takeAt(int i) override { return i >= 0 && i < count() ? m_items.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return Qt::Horizontal; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), false); }
    QSize minimumSize() const override { return QSize(180, controlHeight()); }
    QSize sizeHint() const override { return QSize(720, heightForWidth(720)); }
    void setGeometry(const QRect& rect) override
    {
        QLayout::setGeometry(rect);
        arrange(rect, true);
    }

private:
    int controlHeight() const
    {
        int height = ::Spacing::ControlHeight::Standard;
        for (auto* item : m_items) {
            if (item->isEmpty() || !item->widget())
                continue;
            const auto* control = item->widget();
            height = qMax(height, control->minimumHeight());
            height = qMax(height, ::fluent::detail::standardControlHeight(control->fontMetrics()));
            if (const auto* button = qobject_cast<const fluent::basicinput::Button*>(control)) {
                if (button->text().contains(QLatin1Char('\n')))
                    height = qMax(height, button->sizeHint().height());
            }
        }
        // Keep one compact height across wrapped rows, growing only for larger text.
        // zh_CN: 换行后仍保持统一的紧凑高度，仅在较大字体需要时增高。
        return ((height + ::Spacing::BaseUnit - 1) / ::Spacing::BaseUnit) * ::Spacing::BaseUnit;
    }

    int arrange(const QRect& rect, bool apply) const
    {
        const int gap = ::Spacing::Small;
        const int height = controlHeight();
        int trailing = 0;
        for (int i = 1; i < count(); ++i) {
            if (!itemAt(i)->isEmpty())
                trailing += qMin(180, itemAt(i)->sizeHint().width()) + gap;
        }
        int x = rect.x(), y = rect.y(), rowHeight = 0;
        for (int i = 0; i < count(); ++i) {
            auto* item = itemAt(i);
            if (item->isEmpty())
                continue;
            int width = i == 0 ? qMax(180, rect.width() - trailing) : qMin(180, item->sizeHint().width());
            width = qMin(qMax(1, rect.width()), width);
            if (x > rect.x() && x + width > rect.right() + 1) {
                x = rect.x();
                y += rowHeight + gap;
                rowHeight = 0;
            }
            if (apply) {
                QRect geometry(x, y, width, height);
                if (parentWidget()->layoutDirection() == Qt::RightToLeft)
                    geometry.moveLeft(rect.right() - (x - rect.x()) - width + 1);
                item->setGeometry(geometry);
            }
            x += width + gap;
            rowHeight = qMax(rowHeight, height);
        }
        return y + rowHeight - rect.y();
    }
    QList<QLayoutItem*> m_items;
};
} // namespace

DataGridToolBar::DataGridToolBar(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("FluentQtDataGridToolBar"));
    // The preferred height is measured at one width. Wrapped rows may need more vertical space.
    // zh_CN: 首选高度只对应一个参考宽度，窄屏换行时允许布局分配更多高度。
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_controls = new ToolBarLayout(this);
    m_search = new fluent::textfields::LineEdit(this);
    m_search->setObjectName(QStringLiteral("dataGridSearch"));
    m_search->setAccessibleName(tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_clear = new fluent::basicinput::Button(tr("Clear"), this);
    m_clear->setObjectName(QStringLiteral("dataGridClearFilters"));
    m_clear->setAccessibleName(tr("Clear filters"));
    m_columns = new fluent::basicinput::DropDownButton(tr("Columns"), this);
    m_columns->setObjectName(QStringLiteral("dataGridColumns"));
    m_columnsMenu = new fluent::menus_toolbars::FluentMenu(QString(), this);
    m_columnsMenu->setObjectName(QStringLiteral("dataGridColumnsMenu"));
    m_columns->setMenu(m_columnsMenu);
    m_columns->setEnabled(false);
    prepareToolBarControl(m_search);
    prepareToolBarControl(m_clear);
    prepareToolBarControl(m_columns);
    m_controls->addWidget(m_search);
    m_controls->addWidget(m_clear);
    m_controls->addWidget(m_columns);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& value) {
        if (m_resetting)
            return;
        updateClearButton();
        emit searchTextChanged(value);
    });
    connect(m_clear, &QAbstractButton::clicked, this, &DataGridToolBar::clearFilters);
    connect(m_columnsMenu, &QMenu::aboutToShow, this, &DataGridToolBar::rebuildColumnsMenu);
    updateClearButton();
}

DataGridToolBar::~DataGridToolBar()
{
    if (m_grid)
        disconnect(m_grid, nullptr, this, nullptr);
}
fluent::collections::DataGrid* DataGridToolBar::dataGrid() const
{
    return m_grid.data();
}

void DataGridToolBar::setDataGrid(fluent::collections::DataGrid* grid)
{
    if (m_grid == grid)
        return;
    if (m_grid)
        disconnect(m_grid, nullptr, this, nullptr);
    disconnect(m_gridDestroyed);
    m_columnsMenu->close();
    m_columnsMenu->setProperty("fluentColumnModel", QVariant());
    m_grid = grid;
    m_columns->setEnabled(grid != nullptr);
    updateColumnDescription(m_columns, grid);
    if (grid) {
        const auto refresh = [this] {
            m_columnsMenu->close();
            updateColumnDescription(m_columns, m_grid);
        };
        connect(grid, &fluent::collections::DataGrid::modelChanged, this, [this, refresh] {
            m_columnsMenu->setProperty("fluentColumnModel", QVariant());
            refresh();
        });
        connect(grid, &fluent::collections::DataGrid::columnLayoutChanged, this, refresh);
        m_gridDestroyed = connect(grid, &QObject::destroyed, this, [this] {
            m_grid = nullptr;
            m_columnsMenu->close();
            m_columns->setEnabled(false);
            updateColumnDescription(m_columns, nullptr);
            emit dataGridChanged(nullptr);
        });
    }
    emit dataGridChanged(grid);
}

QString DataGridToolBar::searchText() const
{
    return m_search->text();
}
void DataGridToolBar::setSearchText(const QString& text)
{
    m_search->setText(text);
}

QVariantMap DataGridToolBar::filters() const
{
    QVariantMap result;
    for (auto it = m_filters.cbegin(); it != m_filters.cend(); ++it) {
        if (!it.value())
            continue;
        QStringList values;
        for (const auto& index : it.value()->selectedIndexes())
            values.append(index.data().toString());
        if (!values.isEmpty())
            result.insert(it.key(), values);
    }
    return result;
}

fluent::basicinput::MultiSelectComboBox*
DataGridToolBar::addFilter(const QString& key, const QString& label, const QStringList& options)
{
    if (key.isEmpty() || m_filters.contains(key))
        return nullptr;
    auto* control = new fluent::basicinput::MultiSelectComboBox(this);
    control->setObjectName(QStringLiteral("dataGridFilter_") + key);
    control->setAccessibleName(label);
    control->setPlaceholderText(label);
    QStringList unique = options;
    unique.removeDuplicates();
    control->setModel(new QStringListModel(unique, control));
    control->setSearchEnabled(true);
    control->setSearchPlaceholderText(tr("Search options"));
    prepareToolBarControl(control);
    m_filters.insert(key, control);
    // Keep clear and column management last without recreating their widgets.
    QLayoutItem* columns = m_controls->takeAt(m_controls->count() - 1);
    QLayoutItem* clear = m_controls->takeAt(m_controls->count() - 1);
    m_controls->addWidget(control);
    m_controls->addItem(clear);
    m_controls->addItem(columns);
    connect(control, &fluent::basicinput::MultiSelectComboBox::selectionChanged, this, [this] {
        if (m_resetting)
            return;
        updateClearButton();
        notifyFiltersChanged();
    });
    return control;
}

void DataGridToolBar::setFilterValues(const QString& key, const QStringList& values)
{
    auto* control = m_filters.value(key).data();
    if (!control || !control->model())
        return;
    const QSet<QString> requested(values.cbegin(), values.cend());
    QList<int> rows;
    for (int row = 0; row < control->model()->rowCount(); ++row)
        if (requested.contains(control->model()->index(row, 0).data().toString()))
            rows.append(row);
    control->setSelectedRows(rows);
}

void DataGridToolBar::removeFilter(const QString& key)
{
    auto* control = m_filters.take(key).data();
    if (!control)
        return;
    m_controls->removeWidget(control);
    control->close();
    delete control;
    updateClearButton();
    if (!m_resetting)
        notifyFiltersChanged();
}

void DataGridToolBar::clearFilters()
{
    if (m_resetting)
        return;
    applyCriteria({}, {});
}

void DataGridToolBar::applyCriteria(const QString& search, const QVariantMap& values)
{
    const QString previousSearch = searchText();
    QPointer<DataGridToolBar> guard(this);
    // A child callback can remove another filter. Only update controls from the original set.
    // zh_CN: 子控件的回调可能移除其他筛选器，只更新原有控件。
    const auto controls = m_filters;
    m_resetting = true;
    for (auto it = controls.cbegin(); it != controls.cend(); ++it) {
        if (!it.value())
            continue;
        if (values.contains(it.key()))
            setFilterValues(it.key(), values.value(it.key()).toStringList());
        else
            it.value()->clearSelection();
        if (!guard)
            return;
    }
    if (search.isEmpty())
        m_search->clear();
    else if (searchText() != search)
        setSearchText(search);
    if (!guard)
        return;
    m_resetting = false;
    updateClearButton();
    // Finish mutating the search LineEdit before signals allow callers to destroy this toolbar.
    const QString currentSearch = searchText();
    if (previousSearch != currentSearch)
        emit searchTextChanged(currentSearch);
    if (guard)
        notifyFiltersChanged();
}

QStringList DataGridToolBar::viewNames() const
{
    return m_views.keys();
}

bool DataGridToolBar::saveView(const QString& name)
{
    const auto key = name.trimmed();
    if (key.isEmpty() || !m_grid || !m_grid->model() || m_resetting)
        return false;
    const auto columns = m_grid->saveColumnState();
    if (columns.isEmpty() || columns.size() > collections::detail::maxColumnStateBytes)
        return false;
    const auto layout = QJsonDocument::fromJson(columns).object();
    if (!collections::detail::validColumnState(layout))
        return false;
    const QJsonObject view{{"search", searchText()}, {"filters", QJsonObject::fromVariantMap(filters())},
        {"layout", layout}};
    if (m_views.value(key) == view)
        return true;
    auto next = m_views;
    next.insert(key, view);
    if (encodeViews(next).size() > maxViewsBytes)
        return false;
    m_views = next;
    emit viewsChanged();
    return true;
}

bool DataGridToolBar::restoreView(const QString& name)
{
    const auto view = m_views.value(name.trimmed()).toObject();
    if (view.isEmpty() || !m_grid || !m_grid->model() || m_resetting)
        return false;
    const auto values = view.value("filters").toObject().toVariantMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        const auto filter = m_filters.value(it.key());
        if (!filter || !filter->model())
            return false;
        QSet<QString> available;
        for (int row = 0; row < filter->model()->rowCount(); ++row)
            available.insert(filter->model()->index(row, 0).data().toString());
        for (const auto& value : it.value().toStringList()) {
            if (!available.contains(value))
                return false;
        }
    }
    const QPointer<DataGridToolBar> guard(this);
    const auto grid = m_grid;
    const QPointer<QAbstractItemModel> model(grid->model());
    const auto layout = QJsonDocument(view.value("layout").toObject()).toJson(QJsonDocument::Compact);
    m_resetting = true;
    const bool restored = grid->restoreColumnState(layout);
    if (!guard)
        return false;
    m_resetting = false;
    if (!restored || !grid || grid != m_grid || !model || grid->model() != model)
        return false;
    applyCriteria(view.value("search").toString(), values);
    return true;
}

bool DataGridToolBar::removeView(const QString& name)
{
    const auto key = name.trimmed();
    if (!m_views.contains(key))
        return false;
    m_views.remove(key);
    emit viewsChanged();
    return true;
}

QByteArray DataGridToolBar::saveViews() const
{
    return encodeViews(m_views);
}

bool DataGridToolBar::restoreViews(const QByteArray& state)
{
    if (state.size() > maxViewsBytes)
        return false;
    const auto doc = QJsonDocument::fromJson(state).object();
    if (doc.value("version").toInt() != 1 || !doc.value("views").isObject())
        return false;
    const auto next = doc.value("views").toObject();
    for (auto it = next.constBegin(); it != next.constEnd(); ++it) {
        if (it.key().isEmpty() || it.key() != it.key().trimmed() || !validSavedView(it.value().toObject()))
            return false;
    }
    if (m_views != next) {
        m_views = next;
        emit viewsChanged();
    }
    return true;
}

void DataGridToolBar::notifyFiltersChanged()
{
    const auto current = filters();
    if (m_reportedFilters != current) {
        m_reportedFilters = current;
        emit filtersChanged();
    }
}

void DataGridToolBar::updateClearButton()
{
    m_clear->setEnabled(!searchText().isEmpty() || !filters().isEmpty());
}
void DataGridToolBar::onThemeUpdated()
{
    if (m_controls)
        m_controls->invalidate();
    updateGeometry();
}

void DataGridToolBar::rebuildColumnsMenu()
{
    if (!m_grid || !m_grid->model()) {
        qDeleteAll(
            m_columnsMenu->findChildren<fluent::menus_toolbars::FluentMenu*>(QString(), Qt::FindDirectChildrenOnly));
        m_columnsMenu->clear();
        m_columnsMenu->setProperty("fluentColumnModel", QVariant());
        return;
    }
    updateColumnDescription(m_columns, m_grid);
    const QPointer<fluent::collections::DataGrid> grid = m_grid;
    auto* header = grid->horizontalHeader();
    if (m_columnsMenu->property("fluentColumnModel").value<QObject*>() != grid->model()
        || m_columnsMenu->actions().size() != header->count()) {
        const auto children = m_columnsMenu->findChildren<fluent::menus_toolbars::FluentMenu*>(QString(),
            Qt::FindDirectChildrenOnly);
        qDeleteAll(children);
        m_columnsMenu->clear();
        m_columnsMenu->setProperty("fluentColumnModel", QVariant::fromValue<QObject*>(grid->model()));
    }
    int visible = 0;
    for (int c = 0; c < header->count(); ++c)
        visible += !grid->isColumnHidden(c);
    for (int v = 0; v < header->count(); ++v) {
        const int c = header->logicalIndex(v);
        const QString name = QStringLiteral("dataGridColumn_%1").arg(c);
        auto* menu = m_columnsMenu->findChild<fluent::menus_toolbars::FluentMenu*>(name, Qt::FindDirectChildrenOnly);
        if (!menu) {
            menu = new fluent::menus_toolbars::FluentMenu(QString(), m_columnsMenu);
            menu->setObjectName(name);
            m_columnsMenu->addMenu(menu)->setObjectName(QStringLiteral("dataGridColumnAction_%1").arg(c));
            auto* show = menu->addAction(tr("Visible"));
            show->setObjectName(QStringLiteral("columnVisible"));
            show->setCheckable(true);
            connect(show, &QAction::triggered, this, [grid, c](bool value) {
                if (grid)
                    grid->setColumnVisible(c, value);
            });
            auto* pin = menu->addAction(tr("Pin to start"));
            pin->setObjectName(QStringLiteral("columnPinned"));
            pin->setCheckable(true);
            connect(pin, &QAction::triggered, this, [grid, c](bool value) {
                if (grid)
                    grid->setColumnPinned(c, value);
            });
            menu->addSeparator();
            for (const int delta : {-1, 1}) {
                auto* move = menu->addAction(delta < 0 ? tr("Move earlier") : tr("Move later"));
                move->setObjectName(
                    delta < 0 ? QStringLiteral("columnMoveEarlier") : QStringLiteral("columnMoveLater"));
                connect(move, &QAction::triggered, this, [grid, c, delta] {
                    if (!grid)
                        return;
                    auto* h = grid->horizontalHeader();
                    const int from = h->visualIndex(c);
                    if (from + delta >= 0 && from + delta < h->count())
                        h->moveSection(from, from + delta);
                });
            }
        }
        // Reuse existing column actions so accessibility nodes keep stable identities across openings.
        menu->setTitle(grid->model()->headerData(c, Qt::Horizontal).toString());
        if (m_columnsMenu->actions().indexOf(menu->menuAction()) != v) {
            m_columnsMenu->removeAction(menu->menuAction());
            m_columnsMenu->insertMenu(m_columnsMenu->actions().value(v), menu);
        }
        auto* show = menu->findChild<QAction*>(QStringLiteral("columnVisible"));
        show->setChecked(grid->isColumnVisible(c));
        show->setEnabled(!show->isChecked() || visible > 1);
        auto* pin = menu->findChild<QAction*>(QStringLiteral("columnPinned"));
        pin->setChecked(grid->isColumnPinned(c));
        for (const int delta : {-1, 1}) {
            auto* move = menu->findChild<QAction*>(
                delta < 0 ? QStringLiteral("columnMoveEarlier") : QStringLiteral("columnMoveLater"));
            const int neighbor = v + delta;
            move->setEnabled(neighbor >= 0 && neighbor < header->count()
                && grid->isColumnPinned(header->logicalIndex(neighbor)) == grid->isColumnPinned(c));
        }
    }
}
} // namespace fluent::layout
