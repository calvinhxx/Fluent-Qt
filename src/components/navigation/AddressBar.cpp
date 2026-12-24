#include "AddressBar.h"
#include "Breadcrumb.h"
#include "components/basicinput/Button.h"
#include "components/foundation/overlay/OverlayPresentation.h"
#include "components/foundation/private/TextInputFrame_p.h"
#include "components/menus_toolbars/Menu.h"
#include "components/textfields/LineEdit.h"

#include <QAction>
#include <QFocusEvent>
#include <QHash>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QShortcut>
#include <QStackedLayout>

namespace fluent::navigation {
namespace {
using basicinput::Button;
using menus_toolbars::FluentMenu;

// Derive display labels only. The confirmed string is never canonicalized or resolved.
// zh_CN: 只推导显示标签，保持原始地址，不解析或访问实际资源。
QStringList labelsForAddress(const QString& address)
{
    const QString path = QString(address).replace(QLatin1Char('\\'), QLatin1Char('/'));
    QStringList labels;
    const int scheme = path.indexOf(QStringLiteral("://"));
    int offset = 0;
    if (scheme > 0 && scheme == path.indexOf(QLatin1Char('/')) - 1) {
        offset = path.indexOf(QLatin1Char('/'), scheme + 3);
        if (offset < 0)
            return {address};
        labels.append(address.left(offset));
    } else if (path.startsWith(QStringLiteral("//"))) {
        offset = path.indexOf(QLatin1Char('/'), 2);
        if (offset < 0)
            return {address};
        labels.append(address.left(offset));
    } else if (path.startsWith(QLatin1Char('/'))) {
        labels.append(address.left(1));
    }
    labels.append(path.mid(offset).split(QLatin1Char('/'), Qt::SkipEmptyParts));
    return labels;
}
} // namespace

struct AddressBar::Private {
    QString address;
    QStringList segments;
    QHash<int, QStringList> children;
    QStackedLayout* stack = nullptr;
    Breadcrumb* trail = nullptr;
    Button* more = nullptr;
    textfields::LineEdit* editor = nullptr;
    QShortcut* focusShortcut = nullptr;
    QShortcut* alternateShortcut = nullptr;
    QPointer<FluentMenu> menu;
    int menuIndex = -1;
    bool editing = false;
    quint64 revision = 0;
};

AddressBar::AddressBar(QWidget* parent) : QWidget(parent), d(std::make_unique<Private>())
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
    d->stack = new QStackedLayout(this);
    d->stack->setContentsMargins(0, 0, 0, 0);
    auto* display = new QWidget(this);
    auto* row = new QHBoxLayout(display);
    row->setContentsMargins(6, 2, 6, 2);
    row->setSpacing(0);
    d->trail = new Breadcrumb(display);
    d->trail->setOverflowMode(Breadcrumb::OverflowMode::Middle);
    d->trail->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Expanding);
    d->trail->installEventFilter(this);
    row->addWidget(d->trail);
    d->more = new Button(display);
    d->more->setFluentStyle(Button::Subtle);
    d->more->setIconGlyph(Typography::Icons::ChevronDown, Typography::IconSize::Compact);
    d->more->setFixedSize(24, 24);
    d->more->hide();
    row->addWidget(d->more);
    row->addStretch(1);
    d->stack->addWidget(display);
    d->editor = new textfields::LineEdit(this);
    d->stack->addWidget(d->editor);
    d->editor->installEventFilter(this);
    setFocusProxy(d->trail);
    connect(d->trail, &Breadcrumb::itemClicked, this, &AddressBar::segmentActivated);
    connect(d->trail, &Breadcrumb::overflowActivated, this, [this] {
        showMenu(-1, d->trail->overflowGeometry().bottomLeft());
    });
    connect(d->more, &Button::clicked, this, [this] {
        showMenu(d->segments.size() - 1, d->trail->mapFrom(this, d->more->mapTo(this, d->more->rect().bottomLeft())));
    });
    connect(d->editor, &QLineEdit::returnPressed, this, [this] {
        if (!d->editing)
            return;
        const QString requested = d->editor->text();
        const auto revision = d->revision;
        const QPointer<AddressBar> guard(this);
        finishEditing(true);
        if (guard && revision == d->revision && !d->editing)
            emit addressSubmitted(requested);
    });
    d->focusShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+L")), this);
    d->alternateShortcut = new QShortcut(QKeySequence(QStringLiteral("Alt+D")), this);
    connect(d->focusShortcut, &QShortcut::activated, this, &AddressBar::beginEditing);
    connect(d->alternateShortcut, &QShortcut::activated, this, &AddressBar::beginEditing);
}

AddressBar::~AddressBar()
{
    d->editor->removeEventFilter(this);
    d->trail->removeEventFilter(this);
}

QString AddressBar::address() const
{
    return d->address;
}

QStringList AddressBar::segments() const
{
    return d->segments;
}

void AddressBar::setAddress(const QString& address)
{
    setLocation(address, labelsForAddress(address));
}

void AddressBar::setLocation(const QString& address, const QStringList& segments)
{
    const bool addressChangedValue = d->address != address;
    const bool labelsChanged = d->segments != segments;
    const QPointer<AddressBar> guard(this);
    const auto previous = d->revision;
    if (isEditing())
        cancelEditing();
    if (!guard || previous != d->revision || (!addressChangedValue && !labelsChanged))
        return;
    if (d->menu)
        d->menu->close();
    if (!guard || previous != d->revision)
        return;
    const auto revision = ++d->revision;
    d->address = address;
    d->segments = segments;
    d->children.clear();
    d->more->hide();
    if (labelsChanged)
        d->trail->setItems(segments);
    if (guard && revision == d->revision && addressChangedValue)
        emit addressChanged(address);
    if (guard && revision == d->revision && labelsChanged)
        emit segmentsChanged(segments);
}

bool AddressBar::isEditing() const
{
    return d->editing;
}

void AddressBar::beginEditing()
{
    if (!isEnabled())
        return;
    const bool starting = !d->editing;
    if (starting) {
        if (d->menu)
            d->menu->close();
        d->editor->setAccessibleName(accessibleName().isEmpty() ? d->address : accessibleName());
        d->editor->setText(d->address);
        d->editing = true;
        d->stack->setCurrentWidget(d->editor);
        setFocusProxy(d->editor);
    }
    d->editor->setFocus(Qt::ShortcutFocusReason);
    d->editor->selectAll();
    if (starting)
        emit editingChanged(true);
}

void AddressBar::finishEditing(bool restoreFocus)
{
    if (!d->editing)
        return;
    d->editing = false;
    setFocusProxy(d->trail);
    d->stack->setCurrentIndex(0);
    if (restoreFocus)
        d->trail->setFocus(Qt::OtherFocusReason);
    update();
    emit editingChanged(false);
}

void AddressBar::cancelEditing()
{
    finishEditing(d->editor->hasFocus());
}

bool AddressBar::areShortcutsEnabled() const
{
    return d->focusShortcut->isEnabled();
}

void AddressBar::setShortcutsEnabled(bool enabled)
{
    if (enabled == areShortcutsEnabled())
        return;
    d->focusShortcut->setEnabled(enabled);
    d->alternateShortcut->setEnabled(enabled);
    emit shortcutsEnabledChanged(enabled);
}

void AddressBar::setChildItems(int index, const QStringList& items)
{
    if (index < 0 || index >= d->segments.size() || d->children.value(index) == items)
        return;
    if (items.isEmpty())
        d->children.remove(index);
    else
        d->children.insert(index, items);
    if (index == d->segments.size() - 1) {
        d->more->setAccessibleName(d->segments.last());
        d->more->setVisible(!items.isEmpty());
    }
    if (d->menu && d->menuIndex == index) {
        auto* menu = d->menu.data();
        d->menu.clear();
        menu->close();
    }
}

QStringList AddressBar::childItems(int index) const
{
    return d->children.value(index);
}

void AddressBar::showMenu(int index, const QPoint& anchor)
{
    const QPointer<AddressBar> guard(this);
    const auto revision = d->revision;
    if (index >= 0)
        emit childrenRequested(index);
    if (!guard || d->revision != revision || d->editing || !isEnabled() || !isVisible())
        return;
    const auto hidden = d->trail->hiddenItemIndexes();
    const auto choices = childItems(index);
    if (index < 0 ? hidden.isEmpty() : choices.isEmpty())
        return;
    auto* menu = new FluentMenu(QString(), this);
    d->menu = menu;
    d->menuIndex = index;
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    if (index < 0) {
        for (int position : hidden) {
            auto* action = menu->addAction(d->segments.at(position));
            connect(action, &QAction::triggered, this, [this, revision, menu, position] {
                if (revision == d->revision && d->menu == menu && !d->editing)
                    emit segmentActivated(position);
            });
        }
    } else {
        for (const auto& choice : choices) {
            auto* action = menu->addAction(choice);
            connect(action, &QAction::triggered, this, [this, revision, menu, index, choice] {
                if (revision == d->revision && d->menu == menu && !d->editing)
                    emit childActivated(index, choice);
            });
        }
    }
    overlay::presentation::popupMenu(menu, d->trail, anchor);
}

bool AddressBar::eventFilter(QObject* watched, QEvent* event)
{
    const auto type = event->type();
    if (type == QEvent::FocusIn || type == QEvent::FocusOut)
        update();
    if (watched == d->editor && isEditing()) {
        if (type == QEvent::FocusOut && static_cast<QFocusEvent*>(event)->reason() != Qt::PopupFocusReason) {
            const QPointer<AddressBar> guard(this);
            finishEditing(false);
            return !guard;
        }
        if ((type == QEvent::ShortcutOverride || type == QEvent::KeyPress)
            && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            event->accept();
            if (type == QEvent::KeyPress)
                cancelEditing();
            return true;
        }
    }
    if (watched == d->trail && isEnabled()) {
        if (type == QEvent::KeyPress) {
            const int key = static_cast<QKeyEvent*>(event)->key();
            if (key == Qt::Key_F2
                || ((key == Qt::Key_Return || key == Qt::Key_Enter) && d->trail->firstInteractiveRecord() < 0)) {
                beginEditing();
                return true;
            }
            if (key == Qt::Key_Down) {
                const int index = d->trail->focusedItemIndex();
                if (index >= 0)
                    showMenu(index, d->trail->itemGeometry(index).bottomLeft());
                else if (d->trail->overflowGeometry().isValid())
                    showMenu(-1, d->trail->overflowGeometry().bottomLeft());
                else if (!d->segments.isEmpty())
                    showMenu(0, d->trail->itemGeometry(0).bottomLeft());
                return true;
            }
        }
        if (type == QEvent::MouseButtonPress && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton) {
            const int hit = d->trail->recordAt(static_cast<QMouseEvent*>(event)->pos());
            if (hit > 0 && d->trail->m_records.at(hit).type == Breadcrumb::RecordType::Separator) {
                const auto previous = d->trail->m_records.at(hit - 1);
                showMenu(previous.itemIndex, d->trail->m_records.at(hit).rect.bottomLeft());
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void AddressBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && isEnabled() && !d->editing) {
        event->accept();
        beginEditing();
        return;
    }
    QWidget::mousePressEvent(event);
}

QSize AddressBar::sizeHint() const
{
    return d->editor->sizeHint().expandedTo(QSize(300, d->trail->sizeHint().height() + 4));
}

QSize AddressBar::minimumSizeHint() const
{
    return QSize(88, sizeHint().height());
}

void AddressBar::onThemeUpdated()
{
    updateGeometry();
    update();
}

void AddressBar::paintEvent(QPaintEvent*)
{
    if (d->editing)
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    ::fluent::detail::TextInputFrameState frame;
    frame.enabled = isEnabled();
    frame.hovered = underMouse();
    frame.focused = d->trail->hasFocus() || d->more->hasFocus();
    ::fluent::detail::paintTextInputFrame(painter, QRectF(rect()), themeColorsRef(), themeRadius().control, frame);
}

} // namespace fluent::navigation
