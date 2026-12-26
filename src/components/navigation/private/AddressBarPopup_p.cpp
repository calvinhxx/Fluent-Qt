#include "AddressBarPopup_p.h"
#include "compatibility/private/RuntimePlatformCapabilities_p.h"
#include "compatibility/private/WidgetPresentationCompat_p.h"
#include "components/collections/ListView.h"
#include "components/foundation/overlay/FieldPopupGeometry_p.h"
#include "components/foundation/overlay/OverlayPresentation.h"
#include "components/menus_toolbars/private/MenuSurface_p.h"
#include "components/scrolling/ScrollBar.h"
#include "design/Spacing.h"
#include <QAbstractListModel>
#include <QApplication>
#include <QFontMetrics>
#include <QHideEvent>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

namespace fluent::navigation::detail {
namespace {
using collections::ListView;

constexpr int kPopupMinWidth = 140;
constexpr int kPopupMaxWidth = 280;
constexpr int kPopupMaxVisibleItems = 10;
constexpr int kPopupRowHeight = ::Spacing::ControlHeight::Standard;
constexpr int kPopupCardInset = ::Spacing::XSmall;
constexpr int kPopupScreenMargin = 8;

// Keep the immutable choice snapshot shared with the address bar, even for large folders.
// zh_CN: 共享地址栏的只读子目录列表，大目录也无需逐行创建对象。
class PopupModel final : public QAbstractListModel {
public:
    PopupModel(const QStringList& items, QObject* parent) : QAbstractListModel(parent), m_items(items) {}

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : m_items.size(); }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || (role != Qt::DisplayRole && role != Qt::ToolTipRole))
            return {};
        return m_items.at(index.row());
    }

    int boundedTextWidth(const QFontMetrics& metrics, int limit) const
    {
        int width = 0;
        for (const auto& label : m_items) {
            width = qMax(width, metrics.horizontalAdvance(label));
            if (width >= limit)
                break;
        }
        return width;
    }

private:
    const QStringList m_items;
};

class PopupItemDelegate final : public QStyledItemDelegate {
public:
    explicit PopupItemDelegate(ListView* list) : QStyledItemDelegate(list), m_list(list) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        Q_UNUSED(index)
        return QSize(option.rect.width(), kPopupRowHeight);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto& colors = m_list->themeColorsRef();
        const int radius = m_list->themeRadius().control;
        const bool highlighted = (option.state & QStyle::State_MouseOver) || (option.state & QStyle::State_Selected);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setRenderHint(QPainter::TextAntialiasing);
        if (highlighted) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(colors.subtleSecondary);
            painter->drawRoundedRect(QRectF(option.rect).adjusted(2, 1, -2, -1), radius, radius);
        }
        const int padding = ::Spacing::Padding::ListItemHorizontal;
        QRect textRect = option.rect.adjusted(padding, 0, -padding, 0);
        if (m_list->verticalScrollBar()->maximum() > 0) {
            const auto* bar = m_list->verticalFluentScrollBar();
            const int reserve = (bar ? bar->thickness() : ::Spacing::Small) + 4;
            textRect = option.direction == Qt::RightToLeft
                ? textRect.adjusted(reserve, 0, 0, 0)
                : textRect.adjusted(0, 0, -reserve, 0);
        }
        const QString text = index.data(Qt::DisplayRole).toString();
        const QFontMetrics fm(option.font);
        const QString elided = fm.elidedText(text, Qt::ElideRight, qMax(0, textRect.width()));
        painter->setFont(option.font);
        painter->setPen(colors.textPrimary);
        const auto align = QStyle::visualAlignment(option.direction, Qt::AlignVCenter | Qt::AlignLeft);
        painter->drawText(textRect, align, elided);
        painter->restore();
    }

private:
    const ListView* m_list = nullptr;
};

} // namespace

AddressBarPopup::AddressBarPopup(const QStringList& items, QWidget* owner)
    : QWidget(owner, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint),
      m_shadowSize(
          compatibility::detail::runtimePlatformCapabilities().translucentPopupSurfaces ? ::Spacing::Standard : 0)
{
    setObjectName(QStringLiteral("fluentAddressBarPopup"));
    setAttribute(Qt::WA_TranslucentBackground, m_shadowSize > 0);
    setAttribute(Qt::WA_OpaquePaintEvent, m_shadowSize == 0);
    setAutoFillBackground(false);
    setLayoutDirection(owner->layoutDirection());
    overlay::syncInheritedThemeOverride(this, owner);

    auto* layout = new QVBoxLayout(this);
    const int margin = m_shadowSize + kPopupCardInset;
    layout->setContentsMargins(margin, margin, margin, margin);
    layout->setSpacing(0);
    m_list = new ListView(this);
    m_list->setObjectName(QStringLiteral("fluentAddressBarPopupList"));
    m_list->setProperty("fluentPreserveParentSurface", true);
    if (m_list->viewport())
        m_list->viewport()->setProperty("fluentPreserveParentSurface", true);
    m_list->setBorderVisible(false);
    m_list->setBackgroundVisible(false);
    m_list->setSelectionIndicatorVisible(false);
    m_list->setSelectionMode(ListView::SelectionMode::Single);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setTextElideMode(Qt::ElideRight);
    m_list->setUniformItemSizes(true);
    m_list->setSpacing(0);
    m_list->setMouseTracking(true);

    m_list->setModel(new PopupModel(items, m_list));
    m_list->setItemDelegate(new PopupItemDelegate(m_list));
    m_list->installEventFilter(this);
    layout->addWidget(m_list);
    connect(m_list, &QAbstractItemView::clicked, this, [this](const QModelIndex& index) { activateRow(index.row()); });
}

void AddressBarPopup::showAt(QWidget* source, const QRect& anchor)
{
    const QPointer<AddressBarPopup> guard(this);
    m_trigger = source;
    if (::compatibility::detail::widgetPresentationBridge(source).viewport)
        ::compatibility::detail::prepareNativeWidgetPopup(this);
    if (!guard || !m_trigger)
        return;
    const QRect globalAnchor(overlay::presentation::mapToGlobal(source, anchor.topLeft()),
        overlay::presentation::mapToGlobal(source, anchor.bottomRight()));
    auto* screen = QGuiApplication::screenAt(globalAnchor.center());
    if (!screen)
        screen = source->screen();
    const QRect bounds = screen ? screen->availableGeometry() : QRect(globalAnchor.topLeft(), QSize(1920, 1080));
    const auto space = overlay::fieldPopupSpace(globalAnchor, bounds, 0, kPopupScreenMargin);
    const auto* model = static_cast<const PopupModel*>(m_list->model());
    const int rows = model->rowCount();
    const int desired = qMin(rows, kPopupMaxVisibleItems) * kPopupRowHeight + 2 * kPopupCardInset;
    const int height = qBound(kPopupRowHeight + 2 * kPopupCardInset, space.capacity(desired), desired);
    const bool scroll = rows > (height - 2 * kPopupCardInset) / kPopupRowHeight;
    const auto* bar = m_list->verticalFluentScrollBar();
    const int reserve = scroll ? qMax(::Spacing::Small, bar ? bar->thickness() : 0) : 0;
    const int chrome = 2 * (kPopupCardInset + ::Spacing::Padding::ListItemHorizontal) + reserve + 6;
    const int textWidth = model->boundedTextWidth(QFontMetrics(m_list->font()), kPopupMaxWidth - chrome);
    const int width = space.boundedWidth(qBound(kPopupMinWidth, textWidth + chrome, kPopupMaxWidth));
    const QSize card(width, height);
    const QPoint origin = overlay::fieldPopupCardTopLeft(globalAnchor, card, bounds, layoutDirection(),
        space.opensAbove(desired), 0, kPopupScreenMargin);
    setGeometry(QRect(origin, card).adjusted(-m_shadowSize, -m_shadowSize, m_shadowSize, m_shadowSize));
    show();
    if (guard && isVisible())
        m_list->setFocus(Qt::PopupFocusReason);
}

void AddressBarPopup::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), m_shadowSize ? Qt::transparent : themeColorsRef().bgLayer);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    const QRect cardRect = rect().adjusted(m_shadowSize, m_shadowSize, -m_shadowSize, -m_shadowSize);
    menus_toolbars::detail::paintMenuSurface(painter, cardRect, *this, m_shadowSize > 0);
}

bool AddressBarPopup::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_list && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Escape) {
            event->accept();
            const QPointer<QWidget> target = m_trigger;
            close();
            if (target && target->isVisible() && target->isEnabled() && !QApplication::activePopupWidget())
                target->setFocus(Qt::OtherFocusReason);
            return true;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            event->accept();
            activateRow(m_list->currentIndex().row());
            return true;
        }
        if ((key == Qt::Key_Down || key == Qt::Key_Up) && !m_list->selectionModel()->hasSelection()) {
            const int target = key == Qt::Key_Down ? 0 : m_list->model()->rowCount() - 1;
            event->accept();
            m_list->selectionModel()->setCurrentIndex(m_list->model()->index(target, 0),
                QItemSelectionModel::ClearAndSelect);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void AddressBarPopup::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    deleteLater();
    emit dismissed();
}

void AddressBarPopup::activateRow(int row)
{
    if (!isVisible() || !isEnabled() || row < 0 || row >= m_list->model()->rowCount())
        return;
    // Hiding can synchronously refresh the choices or destroy either widget.
    // zh_CN: 关闭时可能同步刷新列表或销毁控件，交由地址栏在关闭后检查此次请求。
    const QPointer<AddressBarPopup> guard(this);
    if (close() && guard)
        emit rowChosen(row);
}

} // namespace fluent::navigation::detail
