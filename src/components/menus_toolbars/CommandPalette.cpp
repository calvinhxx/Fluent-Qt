#include "CommandPalette.h"

#include <QAbstractListModel>
#include <QAction>
#include <QActionEvent>
#include <QApplication>
#include <QFontMetricsF>
#include <QHash>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QKeySequence>
#include <QPainter>
#include <QPointer>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSet>
#include <QVector>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <QtMath>
#include <utility>

#include "compatibility/private/WidgetPlatformCompat_p.h"
#include "components/basicinput/Button.h"
#include "components/collections/ListView.h"
#include "components/collections/private/CollectionItemState_p.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/foundation/overlay/OverlayPresentation_p.h"
#include "components/foundation/FontIcon.h"
#include "components/menus_toolbars/private/CommandActionModel_p.h"
#include "components/menus_toolbars/private/CommandText_p.h"
#include "components/textfields/Label.h"
#include "components/textfields/LineEdit.h"
#include "design/Spacing.h"

namespace fluent::menus_toolbars {
namespace {

QString commandLabel(const QAction* action)
{
    const QString text = detail::textBeforeShortcut(action->text());
    return detail::decodeMnemonics(text.isEmpty() ? action->iconText() : text).trimmed();
}

bool isLeaf(const QAction* action)
{
    return action && !action->isSeparator() && !action->menu() && !qobject_cast<const QWidgetAction*>(action);
}

struct SearchMetadata {
    QString group;
    QStringList keywords;
};

struct CommandStep {
    QPointer<QAction> parent;
    QString query;
};

constexpr int BranchRole = Qt::UserRole + 2;

class PaletteModel final : public QAbstractListModel {
public:
    explicit PaletteModel(QObject* parent) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : rows.size();
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= rows.size() || !rows.at(index.row()))
            return {};
        QAction* action = rows.at(index.row());
        switch (role) {
        case Qt::DisplayRole:
            return commandLabel(action);
        case Qt::DecorationRole:
            return action->icon();
        case Qt::ToolTipRole:
            return action->toolTip();
        case Qt::CheckStateRole:
            return action->isCheckable() ? QVariant(action->isChecked() ? Qt::Checked : Qt::Unchecked) : QVariant();
        case Qt::AccessibleTextRole:
            return QStringList(
                {groups.value(index.row()), commandLabel(action),
                    action->shortcut().toString(QKeySequence::NativeText)})
                .join(QStringLiteral(" "))
                .trimmed();
        case Qt::AccessibleDescriptionRole:
            return branches.contains(action)
                ? (CommandPalette::tr("Opens another step.") + QLatin1Char(' ') + action->statusTip()).trimmed()
                : action->statusTip();
        case Qt::UserRole:
            return action->shortcut().toString(QKeySequence::NativeText);
        case Qt::UserRole + 1:
            return index.row() == 0 || groups.value(index.row()) != groups.value(index.row() - 1)
                ? groups.value(index.row())
                : QString();
        case BranchRole:
            return branches.contains(action);
        default:
            return {};
        }
    }

    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= rows.size() || !rows.at(index.row()))
            return Qt::NoItemFlags;
        return rows.at(index.row())->isEnabled() ? Qt::ItemIsEnabled | Qt::ItemIsSelectable : Qt::NoItemFlags;
    }

    void replace(const QList<QPointer<QAction>>& actions, const QStringList& labels)
    {
        beginResetModel();
        rows = actions;
        groups = labels;
        endResetModel();
    }

    QList<QPointer<QAction>> rows;
    QStringList groups;
    QSet<QAction*> branches;
};

class PaletteDelegate final : public QStyledItemDelegate {
public:
    explicit PaletteDelegate(collections::ListView* view) : QStyledItemDelegate(view), m_view(view) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        return QSize(240,
            qMax(::Spacing::ControlHeight::Standard + ::Spacing::XSmall, option.fontMetrics.height() + 12)
                + headerHeight(index));
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const auto& colors = m_view->themeColorsRef();
        const auto visual = collections::detail::collectionItemVisualStyle(option.state, colors);
        const int header = headerHeight(index);
        if (header > 0) {
            painter->setFont(m_view->themeFont(Typography::FontRole::Caption).toQFont());
            painter->setPen(colors.textSecondary);
            const int separator = index.row() > 0 ? ::Spacing::Small : 0;
            if (separator) {
                painter->setPen(colors.strokeDivider);
                painter->drawLine(option.rect.left() + ::Spacing::Small, option.rect.top() + 3,
                    option.rect.right() - ::Spacing::Small, option.rect.top() + 3);
                painter->setPen(colors.textSecondary);
            }
            const QRect heading = option.rect.adjusted(::Spacing::Medium, separator, -::Spacing::Medium, 0);
            painter->drawText(QRect(heading.left(), heading.top(), heading.width(), header - separator),
                Qt::AlignVCenter | Qt::AlignLeading, index.data(Qt::UserRole + 1).toString());
        }
        const QRect card = option.rect.adjusted(2, header + 1, -2, -1);
        painter->setPen(Qt::NoPen);
        painter->setBrush(visual.background);
        painter->drawRoundedRect(card, m_view->themeRadius().control, m_view->themeRadius().control);
        const auto visualRect = [&](QRect rect) { return QStyle::visualRect(option.direction, card, rect); };
        if (option.state & QStyle::State_Selected) {
            painter->setBrush(colors.accentDefault);
            painter->drawRoundedRect(visualRect(QRect(card.left() + 3, card.center().y() - 8, 3, 16)), 1.5, 1.5);
        }
        const bool enabled = option.state & QStyle::State_Enabled;
        const int inset = ::Spacing::Medium;
        const QRect iconRect(card.left() + inset, card.center().y() - 10, 20, 20);
        const auto check = index.data(Qt::CheckStateRole);
        const QIcon icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
        if (check.isValid() && check.toInt() == Qt::Checked) {
            painter->setPen(enabled ? colors.textPrimary : colors.textDisabled);
            Typography::Icons::paintGlyph(*painter, visualRect(iconRect), Typography::Icons::CheckMark, 16,
                Qt::AlignCenter);
        } else {
            icon.paint(painter, visualRect(iconRect), Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
        }
        painter->setFont(option.font);
        const QString shortcut = index.data(Qt::UserRole).toString();
        // Round fractional advances up so a full native shortcut (e.g. Command+C) is not elided to "...".
        const int shortcutWidth = qMin(qCeil(QFontMetricsF(option.font).horizontalAdvance(shortcut)) + 2,
            qMax(0, card.width() / 3));
        painter->setPen(enabled ? colors.textSecondary : colors.textDisabled);
        int trailing = card.right() - inset;
        if (index.data(BranchRole).toBool()) {
            const auto& glyph =
                option.direction == Qt::RightToLeft ? Typography::Icons::ChevronLeft : Typography::Icons::ChevronRight;
            Typography::Icons::paintGlyph(*painter, visualRect(QRect(trailing - 16, card.center().y() - 8, 16, 16)),
                glyph, 12, Qt::AlignCenter);
            trailing -= 16 + ::Spacing::Small;
        }
        QRect shortcutRect(trailing - shortcutWidth, card.top(), shortcutWidth, card.height());
        painter->drawText(visualRect(shortcutRect), Qt::AlignVCenter | Qt::AlignLeading | Qt::TextForceLeftToRight,
            option.fontMetrics.elidedText(shortcut, Qt::ElideRight, shortcutWidth));
        const int textLeft =
            !icon.isNull() || check.isValid() ? iconRect.right() + ::Spacing::Small : card.left() + inset;
        QRect textRect(textLeft, card.top(), qMax(0, shortcutRect.left() - textLeft - ::Spacing::Small), card.height());
        painter->setPen(visual.foreground);
        painter->drawText(visualRect(textRect), Qt::AlignVCenter | Qt::AlignLeading,
            option.fontMetrics.elidedText(index.data().toString(), Qt::ElideRight, textRect.width()));
        painter->restore();
    }

private:
    int headerHeight(const QModelIndex& index) const
    {
        return index.data(Qt::UserRole + 1).toString().isEmpty()
            ? 0
            : QFontMetrics(m_view->themeFont(Typography::FontRole::Caption).toQFont()).height() + ::Spacing::Small
                + (index.row() > 0 ? ::Spacing::Small : 0);
    }

    collections::ListView* m_view;
};

} // namespace

class CommandPalettePrivate {
public:
    explicit CommandPalettePrivate(CommandPalette* owner) : q(owner), registry(owner)
    {
        q->setObjectName(QStringLiteral("FluentCommandPalette"));
        q->setAccessibleName(CommandPalette::tr("Command palette"));
        q->setProperty("_fluentqt_commandActionPresentation", true);
        q->setModal(true);
        q->setDim(false);
        body = new QWidget(q);
        auto* layout = new QVBoxLayout(body);
        layout->setContentsMargins(::Spacing::Medium, ::Spacing::Medium, ::Spacing::Medium, ::Spacing::Medium);
        layout->setSpacing(::Spacing::Small);
        auto* searchRow = new QHBoxLayout;
        searchRow->setContentsMargins(::Spacing::Small, 0, 0, 0);
        searchRow->setSpacing(::Spacing::XSmall);
        searchIcon = new FontIcon(Typography::Icons::Search, body);
        searchRow->addWidget(searchIcon);
        back = new basicinput::Button(body);
        back->setObjectName(QStringLiteral("FluentCommandPalette.Back"));
        back->setFluentStyle(basicinput::Button::Subtle);
        back->setFixedSize(::Spacing::ControlHeight::Standard, ::Spacing::ControlHeight::Standard);
        back->setAccessibleName(CommandPalette::tr("Back"));
        const auto backShortcut = QKeySequence(QStringLiteral("Alt+Left")).toString(QKeySequence::NativeText);
        back->setToolTip(CommandPalette::tr("Back (%1)").arg(backShortcut));
        back->hide();
        searchRow->addWidget(back);
        QObject::connect(back, &QAbstractButton::clicked, q, &CommandPalette::goBack);
        search = new textfields::LineEdit(body);
        search->setObjectName(QStringLiteral("FluentCommandPalette.Search"));
        search->setAccessibleName(CommandPalette::tr("Search commands"));
        search->setPlaceholderText(CommandPalette::tr("Type a command or search…"));
        search->setFrameVisible(false);
        search->setAccessibleDescription(CommandPalette::tr(
            "Up and Down select a command. Enter opens a step or runs a command. %1 goes back. Escape cancels.")
                .arg(backShortcut));
        search->setClearButtonEnabled(true);
        view = new collections::ListView(body);
        view->setObjectName(QStringLiteral("FluentCommandPalette.Results"));
        view->setAccessibleName(CommandPalette::tr("Commands"));
        view->setSpacing(0);
        view->setBorderVisible(false);
        view->setBackgroundVisible(false);
        // Keep the opaque popup surface intact instead of punching a transparent hole under Mica/vibrancy.
        view->setProperty("fluentPreserveParentSurface", true);
        view->viewport()->setProperty("fluentPreserveParentSurface", true);
        view->setPlaceholderText(CommandPalette::tr("No matching commands"));
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setItemDelegate(new PaletteDelegate(view));
        model = new PaletteModel(view);
        view->setModel(model);
        auto* scroll = view->verticalScrollBar();
        QObject::connect(scroll, &QScrollBar::valueChanged, q, [this, scroll](int value) {
            if (q->isOpen() && value > scroll->minimum() && value == scroll->maximum())
                emit q->resultEndReached();
        });
        view->setSelectionIndicatorVisible(false);
        searchRow->addWidget(search, 1);
        layout->addLayout(searchRow);
        pathLabel = new textfields::Label(body);
        pathLabel->setObjectName(QStringLiteral("FluentCommandPalette.Path"));
        pathLabel->setTextFormat(Qt::PlainText);
        pathLabel->setFluentTypography(Typography::FontRole::Caption);
        pathLabel->setTextColorRole(textfields::Label::TextColorRole::Secondary);
        pathLabel->setTextElideMode(Qt::ElideLeft);
        pathLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        pathLabel->hide();
        layout->addWidget(pathLabel);
        layout->addWidget(view, 1);
        q->setFocusProxy(search);
        QObject::connect(search, &QLineEdit::textChanged, q, [this] {
            if (writingQuery)
                return;
            QPointer<CommandPalette> guard(q);
            rebuild();
            if (guard)
                notifyQuery();
        });
        QObject::connect(&registry, &detail::CommandActionModel::structureChanged, q, [this]() {
            structureDirty = true;
            refreshCommands();
        });
        QObject::connect(&registry, &detail::CommandActionModel::presentationChanged, q, [this]() {
            refreshCommands();
        });
        QObject::connect(view->selectionModel(), &QItemSelectionModel::currentChanged, q, [this]() {
            notifyCurrent();
        });
        QObject::connect(view, &QAbstractItemView::clicked, q, [this](const QModelIndex& index) {
            if (model->flags(index) & Qt::ItemIsEnabled) {
                QPointer<CommandPalette> guard(q);
                view->setCurrentIndex(index);
                if (guard)
                    guard->triggerCurrent();
            }
        });
        QObject::connect(q, &dialogs_flyouts::Popup::aboutToShow, q, [this]() {
            QPointer<CommandPalette> guard(q);
            if (path.isEmpty())
                rebuild();
            else
                returnTo(0); // Reopening can interrupt the exit animation before closed().
            if (!guard)
                return;
            q->resize(q->sizeHint());
            search->selectAll();
        });
        QObject::connect(q, &dialogs_flyouts::Popup::closed, q, [this] {
            if (!path.isEmpty())
                returnTo(0);
        });
    }

    bool registerCommand(QAction* parentCommand, QAction* action, const QString& group, const QStringList& keywords);

    // Let LineEdit update its clear button. Rebuild after setText returns so
    // observers can safely destroy the palette when the selected action changes.
    // zh_CN: 输入框自行更新清除按钮。文本设置完成后再刷新命令，允许选中项回调销毁面板。
    bool writeQuery(const QString& text)
    {
        const QPointer<CommandPalette> guard(q);
        const bool previous = writingQuery;
        writingQuery = true;
        search->setText(text);
        if (!guard)
            return false;
        writingQuery = previous;
        return true;
    }

    void changeLevel(const QString& query, QAction* preferred)
    {
        const QPointer<CommandPalette> guard(q);
        const auto revision = ++pathRevision;
        const bool changed = query != search->text();
        if (changed && (!writeQuery(query) || revision != pathRevision))
            return;
        rebuild(preferred);
        if (!guard || revision != pathRevision)
            return;
        if (q->isOpen())
            search->setFocus(Qt::OtherFocusReason);
        if (guard && revision == pathRevision)
            emit q->currentPathChanged();
        if (guard && revision == pathRevision)
            notifyQuery();
    }

    void returnTo(int depth)
    {
        const CommandStep previous = path.at(depth);
        path.resize(depth);
        changeLevel(previous.query, previous.parent);
    }

    bool available(QAction* action) const
    {
        return isLeaf(action) && registry.isPresentable(action) && action->isEnabled() && action->isVisible();
    }

    // Parents must be registered before their children. One pass removes the entire
    // orphaned subtree, even when a parent was destroyed outside the palette.
    // zh_CN: 父项先于子项注册。按注册顺序清理孤立子树，也覆盖外部销毁父项的情况。
    bool reconcile(const QList<QAction*>& registered)
    {
        QSet<QAction*> live;
        QList<QPointer<QAction>> orphans;
        model->branches.clear();
        for (auto* action : registered) {
            const auto parent = parents.constFind(action);
            if (parent != parents.cend()) {
                if (!live.contains(parent->data())) {
                    orphans.append(action);
                    continue;
                }
                model->branches.insert(parent->data());
            }
            live.insert(action);
        }
        for (auto it = metadata.begin(); it != metadata.end();) {
            if (!live.contains(it.key())) {
                parents.remove(it.key());
                it = metadata.erase(it);
            } else
                ++it;
        }
        if (orphans.isEmpty())
            return true;
        const QPointer<CommandPalette> guard(q);
        ++batchDepth;
        for (const auto& action : std::as_const(orphans)) {
            if (action)
                registry.remove(action);
            if (!guard)
                return false;
        }
        --batchDepth;
        refreshCommands();
        return false;
    }

    bool updatePath()
    {
        QStringList labels;
        for (int i = 0; i < path.size(); ++i) {
            QAction* parent = path.at(i).parent;
            if (!available(parent) || !model->branches.contains(parent)) {
                returnTo(i);
                return false;
            }
            labels.append(commandLabel(parent));
        }
        if (!path.isEmpty()) {
            back->setIconGlyph(q->isRightToLeft() ? Typography::Icons::ChevronRight : Typography::Icons::ChevronLeft);
            pathLabel->setText(labels.join(QStringLiteral(" / ")));
        }
        searchIcon->setVisible(path.isEmpty());
        back->setVisible(!path.isEmpty());
        pathLabel->setVisible(!path.isEmpty());
        return true;
    }

    void notifyQuery()
    {
        // Selection and path callbacks can replace the query during the rebuild.
        // zh_CN: 重建结果时，选中项和路径回调可能再次修改查询。
        const QString query = search->text();
        if (query == publishedQuery)
            return;
        publishedQuery = query;
        emit q->queryChanged(query);
    }

    void notifyCurrent()
    {
        QAction* action = model->rows.value(view->currentIndex().row()).data();
        if (current == action)
            return;
        current = action;
        emit q->currentActionChanged(action);
    }

    void refreshCommands()
    {
        if (batchDepth) {
            refreshPending = true;
            return;
        }
        refreshPending = false;
        rebuild();
    }

    void rebuild(QAction* preferred = nullptr)
    {
        const QList<QAction*> registered = registry.actions(detail::CommandActionModel::Section::Primary);
        if (std::exchange(structureDirty, false) && !reconcile(registered))
            return;
        if (!updatePath())
            return;
        const QAction* level = path.isEmpty() ? nullptr : path.last().parent.data();
        const QStringList words = search->text().simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        // Keep groups in first-match order without inserting into the middle of the result list.
        // zh_CN: 按首次匹配顺序分组，避免在结果列表中间反复插入。
        QHash<QString, int> groupIndex;
        QVector<QList<QAction*>> buckets;
        for (QAction* action : registered) {
            if (!parents.isEmpty()) {
                // A destroyed parent may be waiting for the queued registry update. Its children never become roots.
                // zh_CN: 父项已销毁但注册表尚未刷新时，不得把子项当作顶层命令。
                const auto parent = parents.constFind(action);
                if (level ? (parent == parents.cend() || parent->data() != level) : parent != parents.cend())
                    continue;
            }
            if (!isLeaf(action) || !registry.isPresentable(action) || !action->isVisible())
                continue;
            const SearchMetadata meta = metadata.value(action);
            if (!words.isEmpty()) {
                const QString haystack = commandLabel(action) + QLatin1Char(' ') + meta.group + QLatin1Char(' ')
                    + meta.keywords.join(QLatin1Char(' '));
                bool matches = true;
                for (const QString& word : words) {
                    if (!haystack.contains(word, Qt::CaseInsensitive)) {
                        matches = false;
                        break;
                    }
                }
                if (!matches)
                    continue;
            }
            auto group = groupIndex.constFind(meta.group);
            if (group == groupIndex.cend()) {
                const int next = buckets.size();
                groupIndex.insert(meta.group, next);
                buckets.append(QList<QAction*>{action});
            } else {
                buckets[group.value()].append(action);
            }
        }
        QList<QPointer<QAction>> rows;
        QStringList groups;
        rows.reserve(registered.size());
        groups.reserve(registered.size());
        for (const auto& bucket : std::as_const(buckets)) {
            const auto group = metadata.value(bucket.first()).group;
            for (QAction* action : bucket) {
                rows.append(action);
                groups.append(group);
            }
        }
        {
            const QSignalBlocker blocker(view->selectionModel());
            model->replace(rows, groups);
            int selected = -1;
            for (int row = 0; row < rows.size(); ++row) {
                if (!rows.at(row) || !rows.at(row)->isEnabled())
                    continue;
                if (selected < 0)
                    selected = row;
                if (rows.at(row).data() == (preferred ? preferred : current)) {
                    selected = row;
                    break;
                }
            }
            view->setCurrentIndex(model->index(selected));
        }
        if (q->isOpen()) {
            q->resize(q->sizeHint());
            if (QWidget* parent = q->parentWidget()) {
                QWidget* host = overlay::presentedTopLevel(parent);
                QRect bounds = host ? overlay::overlaySurfaceRect(host) : QRect();
                if (!bounds.isEmpty() && host != parent)
                    bounds = QRect(parent->mapFromGlobal(host->mapToGlobal(bounds.topLeft())), bounds.size());
                q->move(overlay::clampCardTopLeft(q->pos(), q->size(),
                    bounds.isEmpty() ? overlay::overlaySurfaceRect(parent) : bounds, ::Spacing::Small));
            }
        }
        QPointer<CommandPalette> guard(q);
        notifyCurrent();
        if (guard && publishedCount != model->rowCount()) {
            publishedCount = model->rowCount();
            emit guard->resultCountChanged(publishedCount);
        }
    }

    void moveCurrent(int direction)
    {
        const int count = model->rowCount();
        int row = view->currentIndex().row();
        for (int i = 0; i < count; ++i) {
            row = (row + direction + count) % count;
            const QModelIndex index = model->index(row);
            if (model->flags(index) & Qt::ItemIsEnabled) {
                QPointer<CommandPalette> guard(q);
                view->setCurrentIndex(index);
                if (guard)
                    view->scrollTo(view->currentIndex());
                return;
            }
        }
    }

    int preferredHeight() const
    {
        int resultsHeight = 0;
        QStyleOptionViewItem option;
        option.initFrom(view);
        option.fontMetrics = view->fontMetrics();
        for (int row = 0; row < model->rowCount() && resultsHeight < 360; ++row)
            resultsHeight += view->itemDelegate()->sizeHint(option, model->index(row)).height();
        resultsHeight = qBound(64, resultsHeight, 360);
        const int stepHeight = path.isEmpty() ? 0 : pathLabel->sizeHint().height() + ::Spacing::Small;
        return q->contentsMargins().top() + q->contentsMargins().bottom() + 2 * ::Spacing::Medium + ::Spacing::Small
            + search->sizeHint().height() + stepHeight + resultsHeight;
    }

    CommandPalette* q;
    detail::CommandActionModel registry;
    QHash<QAction*, SearchMetadata> metadata;
    QHash<QAction*, QPointer<QAction>> parents;
    QVector<CommandStep> path;
    quint64 pathRevision = 0;
    bool writingQuery = false;
    QString publishedQuery;
    int publishedCount = 0;
    int batchDepth = 0;
    bool refreshPending = false;
    bool structureDirty = false;
    QWidget* body = nullptr;
    FontIcon* searchIcon = nullptr;
    basicinput::Button* back = nullptr;
    textfields::Label* pathLabel = nullptr;
    textfields::LineEdit* search = nullptr;
    collections::ListView* view = nullptr;
    PaletteModel* model = nullptr;
    QAction* current = nullptr; // Identity only; model rows guard lifetime.
};

CommandPalette::CommandPalette(QWidget* parent) : Popup(parent), d(new CommandPalettePrivate(this)) {}
CommandPalette::~CommandPalette()
{
    compatibility::detail::clearWidgetTreeFocus(this);
    QObject::disconnect(d->search, nullptr, this, nullptr);
    QObject::disconnect(d->view, nullptr, this, nullptr);
    QObject::disconnect(d->view->selectionModel(), nullptr, this, nullptr);
    d->view->setModel(nullptr);
    delete d;
    d = nullptr;
}

bool CommandPalette::addCommand(QAction* action, const QString& group, const QStringList& keywords)
{
    return d->registerCommand(nullptr, action, group, keywords);
}

bool CommandPalette::addSubcommand(QAction* parentCommand,
    QAction* action,
    const QString& group,
    const QStringList& keywords)
{
    if (!isLeaf(parentCommand) || parentCommand == action
        || !d->registry.contains(detail::CommandActionModel::Section::Primary, parentCommand))
        return false;
    return d->registerCommand(parentCommand, action, group, keywords);
}

bool CommandPalettePrivate::registerCommand(QAction* parentCommand,
    QAction* action,
    const QString& group,
    const QStringList& keywords)
{
    if (!isLeaf(action))
        return false;
    if (registry.contains(detail::CommandActionModel::Section::Primary, action)) {
        if (parents.value(action).data() != parentCommand)
            return false;
        const auto previous = metadata.value(action);
        if (group != previous.group || keywords != previous.keywords) {
            metadata.insert(action, {group, keywords});
            QPointer<CommandPalette> guard(q);
            refreshCommands();
            return !guard.isNull();
        }
        return true;
    }
    if (parentCommand)
        parents.insert(action, parentCommand);
    else
        parents.remove(action);
    metadata.insert(action, {group, keywords});
    QPointer<CommandPalette> guard(q);
    const bool registered = registry.add(detail::CommandActionModel::Section::Primary, action);
    if (!guard)
        return false;
    // A new registration synchronously emits structureChanged, which rebuilds once.
    if (!registered) {
        metadata.remove(action);
        parents.remove(action);
    }
    return registered;
}

int CommandPalette::addCommands(const QList<QAction*>& actions, const QString& group, const QStringList& keywords)
{
    // Associating actions can synchronously dispatch action events and invalidate later entries.
    // zh_CN: 关联动作可能同步分发事件，后续待注册的动作也可能已被销毁。
    QVector<QPointer<QAction>> pending;
    pending.reserve(actions.size());
    QSet<QAction*> seen;
    for (auto* action : actions) {
        if (action && !seen.contains(action)) {
            seen.insert(action);
            pending.append(action);
        }
    }
    const QPointer<CommandPalette> guard(this);
    ++d->batchDepth;
    int accepted = 0;
    for (const auto& action : std::as_const(pending)) {
        if (action && addCommand(action, group, keywords))
            ++accepted;
        if (!guard)
            return 0;
    }
    if (--d->batchDepth == 0 && d->refreshPending)
        d->refreshCommands();
    return guard ? accepted : 0;
}

bool CommandPalette::removeCommand(QAction* action)
{
    return d->registry.remove(action);
}
void CommandPalette::clearCommands()
{
    d->registry.clear(detail::CommandActionModel::Section::Primary);
}
QList<QAction*> CommandPalette::commands() const
{
    return d->registry.actions(detail::CommandActionModel::Section::Primary);
}
QList<QAction*> CommandPalette::filteredCommands() const
{
    QList<QAction*> result;
    for (const auto& action : d->model->rows) {
        if (action)
            result.append(action.data());
    }
    return result;
}
QList<QAction*> CommandPalette::currentPath() const
{
    QList<QAction*> result;
    for (const auto& step : std::as_const(d->path)) {
        if (!step.parent)
            break;
        result.append(step.parent.data());
    }
    return result;
}
QString CommandPalette::query() const
{
    return d->search->text();
}
void CommandPalette::setQuery(const QString& query)
{
    if (d->search->text() == query || !d->writeQuery(query))
        return;
    QPointer<CommandPalette> guard(this);
    d->rebuild();
    if (guard)
        d->notifyQuery();
}
QString CommandPalette::placeholderText() const
{
    return d->search->placeholderText();
}
void CommandPalette::setPlaceholderText(const QString& text)
{
    if (placeholderText() == text)
        return;
    d->search->setPlaceholderText(text);
    emit placeholderTextChanged(text);
}
QString CommandPalette::emptyText() const
{
    return d->view->placeholderText();
}
void CommandPalette::setEmptyText(const QString& text)
{
    if (emptyText() == text)
        return;
    d->view->setPlaceholderText(text);
    emit emptyTextChanged(text);
}
int CommandPalette::resultCount() const
{
    return d->model->rowCount();
}
QAction* CommandPalette::currentAction() const
{
    return d->model->rows.value(d->view->currentIndex().row()).data();
}
void CommandPalette::setCurrentAction(QAction* action)
{
    const int row = d->model->rows.indexOf(action);
    if (action && (row < 0 || !action->isEnabled()))
        return;
    d->view->setCurrentIndex(d->model->index(row));
}

bool CommandPalette::goBack()
{
    if (!isOpen() || d->path.isEmpty())
        return false;
    const QPointer<CommandPalette> guard(this);
    d->returnTo(d->path.size() - 1);
    return !guard.isNull();
}

bool CommandPalette::triggerCurrent()
{
    QPointer<QAction> action = currentAction();
    if (!isOpen() || !d->available(action))
        return false;
    QPointer<CommandPalette> guard(this);
    if (d->model->branches.contains(action.data())) {
        d->path.append(CommandStep{action, query()});
        d->changeLevel({}, nullptr);
        return guard && action && !d->path.isEmpty() && d->path.last().parent == action;
    }
    const auto ancestors = d->path;
    const bool exitAnimation = isExitAnimationEnabled();
    setExitAnimationEnabled(false);
    closeWithReason(ActionButton);
    if (guard)
        setExitAnimationEnabled(exitAnimation);
    if (!guard || isOpen() || !d->available(action) || d->model->branches.contains(action.data()))
        return false;
    // A close handler can also invalidate an ancestor or reconnect this leaf elsewhere.
    // zh_CN: 关闭处理器也可能让上级命令失效，或把当前子项重新注册到其他路径。
    QAction* parent = nullptr;
    for (const auto& step : ancestors) {
        if (!d->available(step.parent) || d->parents.value(step.parent.data()).data() != parent)
            return false;
        parent = step.parent;
    }
    if (d->parents.value(action.data()).data() != parent)
        return false;
    action->trigger();
    return true;
}

QSize CommandPalette::sizeHint() const
{
    QWidget* host = overlay::presentedTopLevel(parentWidget());
    const QRect surface = host ? overlay::overlaySurfaceRect(host) : QRect();
    const QSize available = !surface.isEmpty() ? surface.size() : (host ? host->size() : QSize(640, 480));
    return QSize(qMax(1, qMin(464, available.width() - 16)),
        qMax(1, qMin(d->preferredHeight(), available.height() - 16)));
}

void CommandPalette::onHostGeometryChanged()
{
    if (d && isOpen())
        resize(sizeHint());
}

void CommandPalette::onThemeUpdated()
{
    Popup::onThemeUpdated();
    if (d)
        d->view->viewport()->update();
}

void CommandPalette::actionEvent(QActionEvent* event)
{
    QWidget::actionEvent(event);
    if (d)
        d->registry.handleActionEvent(event);
}

bool CommandPalette::eventFilter(QObject* watched, QEvent* event)
{
    auto* widget = qobject_cast<QWidget*>(watched);
    if (d && isOpen() && widget && (widget == this || isAncestorOf(widget))) {
        if (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (!d->path.isEmpty() && key->key() == Qt::Key_Left && key->modifiers() == Qt::AltModifier) {
                key->accept();
                if (event->type() == QEvent::KeyPress)
                    goBack();
                return true;
            }
            const bool handled = key->key() == Qt::Key_Down || key->key() == Qt::Key_Up || key->key() == Qt::Key_Return
                || key->key() == Qt::Key_Enter || key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab;
            if (handled
                && (key->modifiers() == Qt::NoModifier || key->modifiers() == Qt::KeypadModifier
                    || (key->key() == Qt::Key_Backtab && key->modifiers() == Qt::ShiftModifier))) {
                key->accept();
                if (event->type() == QEvent::KeyPress) {
                    if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
                        if (d->back->hasFocus())
                            goBack();
                        else
                            triggerCurrent();
                    } else if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
                        QList<QWidget*> order{d->search, d->view};
                        if (!d->path.isEmpty())
                            order.append(d->back);
                        const int at = d->search->hasFocus() ? 0 : (d->back->hasFocus() ? 2 : 1);
                        const int step = key->key() == Qt::Key_Backtab ? -1 : 1;
                        order.at((at + step + order.size()) % order.size())->setFocus(Qt::TabFocusReason);
                    } else
                        d->moveCurrent(key->key() == Qt::Key_Down ? 1 : -1);
                }
                return true;
            }
        }
    }
    if (d && isOpen() && widget == parentWidget() && event->type() == QEvent::Resize)
        resize(sizeHint());
    return Popup::eventFilter(watched, event);
}

void CommandPalette::resizeEvent(QResizeEvent* event)
{
    Popup::resizeEvent(event);
    if (d)
        d->body->setGeometry(contentsRect());
}

} // namespace fluent::menus_toolbars
