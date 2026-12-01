#pragma once

#include <FluentQt/FluentQt.h>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <cmath>

namespace fluent::gallery {

class TemplateDataGridModel final : public QStandardItemModel {
public:
    enum Role {
        SortRole = Qt::UserRole + 430,
        SubtitleRole = Qt::UserRole + 431,
        InitialsRole = Qt::UserRole + 432,
        StatusRole = Qt::UserRole + 433,
        ValueRole = Qt::UserRole + 434,
        RatingRole = Qt::UserRole + 435,
    };

    explicit TemplateDataGridModel(QObject* parent = nullptr) : QStandardItemModel(parent)
    {
        setHorizontalHeaderLabels({QStringLiteral("ID"), QStringLiteral("Item"), QStringLiteral("Status"),
            QStringLiteral("Value"), QStringLiteral("Rating")});
        struct Entry {
            int id;
            const char* title;
            const char* subtitle;
            const char* initials;
            const char* status;
            int value;
            int rating;
        };
        const Entry entries[] = {
            {1, "Item 1", "Alpha", "I1", "Active", 25, 1},
            {2, "Item 2", "Beta", "I2", "Paused", 80, 2},
            {3, "Item 3", "Gamma", "I3", "Active", 50, 3},
            {4, "Item 4", "Alpha", "I4", "Paused", 100, 4},
            {5, "Item 5", "Beta", "I5", "Active", 10, 5},
        };
        for (const Entry& entry : entries) {
            auto* idItem = new QStandardItem(QString::number(entry.id));
            idItem->setData(entry.id, SortRole);
            idItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            idItem->setEditable(false);

            auto* itemCell = new QStandardItem();
            const QString title = QString::fromLatin1(entry.title);
            const QString subtitle = QString::fromLatin1(entry.subtitle);
            itemCell->setData(title, SortRole);
            itemCell->setData(subtitle, SubtitleRole);
            itemCell->setData(QString::fromLatin1(entry.initials), InitialsRole);
            itemCell->setData(QStringLiteral("%1, %2").arg(title, subtitle), Qt::AccessibleTextRole);
            itemCell->setEditable(false);

            auto* statusCell = new QStandardItem();
            const QString status = QString::fromLatin1(entry.status);
            statusCell->setData(status, SortRole);
            statusCell->setData(status, StatusRole);
            statusCell->setData(status, Qt::AccessibleTextRole);
            statusCell->setEditable(false);

            auto* valueCell = new QStandardItem();
            valueCell->setData(entry.value, SortRole);
            valueCell->setData(entry.value, ValueRole);
            valueCell->setData(QStringLiteral("%1%").arg(entry.value), Qt::AccessibleTextRole);
            valueCell->setEditable(false);

            auto* ratingCell = new QStandardItem();
            ratingCell->setData(entry.rating, SortRole);
            ratingCell->setData(entry.rating, RatingRole);
            ratingCell->setData(QStringLiteral("%1 of 5 stars").arg(entry.rating), Qt::AccessibleTextRole);
            ratingCell->setEditable(false);

            appendRow({idItem, itemCell, statusCell, valueCell, ratingCell});
        }
    }
};

class DataGridTemplateDelegate final : public QStyledItemDelegate {
public:
    explicit DataGridTemplateDelegate(collections::DataGrid* grid)
        : QStyledItemDelegate(grid), m_grid(grid), m_baseDelegate(grid->itemDelegate())
    {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize hint =
            m_baseDelegate ? m_baseDelegate->sizeHint(option, index) : QStyledItemDelegate::sizeHint(option, index);
        hint.setHeight(qMax(hint.height(), 48));
        return hint;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (m_baseDelegate)
            m_baseDelegate->paint(painter, option, index);
        else
            QStyledItemDelegate::paint(painter, option, index);
        if (!m_grid || !index.isValid() || index.column() == 0)
            return;

        const auto& colors = m_grid->themeColorsRef();
        const QRect r = option.rect.adjusted(10, 4, -10, -4);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setRenderHint(QPainter::TextAntialiasing, true);

        if (index.column() == 1) {
            const QString title = index.data(TemplateDataGridModel::SortRole).toString();
            const QString subtitle = index.data(TemplateDataGridModel::SubtitleRole).toString();
            const QString initials = index.data(TemplateDataGridModel::InitialsRole).toString();
            const QRectF avatar(r.left(), r.center().y() - 14.0, 28.0, 28.0);
            painter->setBrush(colors.controlSecondary);
            painter->setPen(QPen(colors.strokeDefault, 1.0));
            painter->drawEllipse(avatar);

            QFont avatarFont = m_grid->themeFont(Typography::FontRole::Caption).toQFont();
            avatarFont.setWeight(QFont::DemiBold);
            painter->setFont(avatarFont);
            painter->setPen(colors.textPrimary);
            painter->drawText(avatar, Qt::AlignCenter, initials);

            const int textX = r.left() + 38;
            const int textW = qMax(0, r.right() - textX + 1);
            QFont titleFont = m_grid->themeFont(Typography::FontRole::Body).toQFont();
            titleFont.setWeight(QFont::DemiBold);
            painter->setFont(titleFont);
            const QFontMetrics titleMetrics(titleFont);
            painter->drawText(QRect(textX, r.top() + 2, textW, 18), Qt::AlignLeft | Qt::AlignBottom,
                titleMetrics.elidedText(title, Qt::ElideRight, textW));

            const QFont subFont = m_grid->themeFont(Typography::FontRole::Caption).toQFont();
            painter->setFont(subFont);
            painter->setPen(colors.textSecondary);
            const QFontMetrics subMetrics(subFont);
            painter->drawText(QRect(textX, r.top() + 20, textW, 16), Qt::AlignLeft | Qt::AlignTop,
                subMetrics.elidedText(subtitle, Qt::ElideRight, textW));
        } else if (index.column() == 2) {
            const QString status = index.data(TemplateDataGridModel::StatusRole).toString();
            const QRectF badge(r.left(), option.rect.center().y() - 11.0, 62.0, 22.0);
            painter->setBrush(colors.controlSecondary);
            painter->setPen(QPen(colors.strokeDefault, 1.0));
            painter->drawRoundedRect(badge, 4.0, 4.0);
            painter->setFont(m_grid->themeFont(Typography::FontRole::Caption).toQFont());
            painter->setPen(colors.textPrimary);
            painter->drawText(badge, Qt::AlignCenter, status);
        } else if (index.column() == 3) {
            const int value = qBound(0, index.data(TemplateDataGridModel::ValueRole).toInt(), 100);
            const int trackW = qMax(40, r.width() - 36);
            const qreal trackY = option.rect.center().y() - 2.0;
            painter->setPen(Qt::NoPen);
            painter->setBrush(colors.strokeDivider);
            painter->drawRoundedRect(QRectF(r.left(), trackY, trackW, 4.0), 2.0, 2.0);
            if (value > 0) {
                painter->setBrush(colors.accentDefault);
                painter->drawRoundedRect(QRectF(r.left(), trackY, trackW * value / 100.0, 4.0), 2.0, 2.0);
            }
            painter->setFont(m_grid->themeFont(Typography::FontRole::Body).toQFont());
            painter->setPen(colors.textPrimary);
            painter->drawText(QRect(r.right() - 30, r.top(), 30, r.height()), Qt::AlignRight | Qt::AlignVCenter,
                QString::number(value));
        } else if (index.column() == 4) {
            const int rating = qBound(0, index.data(TemplateDataGridModel::RatingRole).toInt(), 5);
            static const QPainterPath star = [] {
                constexpr qreal kPi = 3.14159265358979323846;
                QPainterPath star;
                for (int k = 0; k < 10; ++k) {
                    const qreal radius = (k % 2 == 0) ? 6.5 : 2.8;
                    const qreal angle = -kPi / 2.0 + k * kPi / 5.0;
                    const QPointF pt(radius * std::cos(angle), radius * std::sin(angle));
                    if (k == 0)
                        star.moveTo(pt);
                    else
                        star.lineTo(pt);
                }
                star.closeSubpath();
                return star;
            }();
            painter->translate(r.left() + 7.0, option.rect.center().y());
            for (int i = 0; i < 5; ++i) {
                if (i < rating) {
                    painter->setPen(Qt::NoPen);
                    painter->setBrush(colors.accentDefault);
                } else {
                    painter->setPen(QPen(colors.textTertiary, 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                    painter->setBrush(Qt::NoBrush);
                }
                painter->drawPath(star);
                painter->translate(18.0, 0.0);
            }
        }
        painter->restore();
    }

private:
    collections::DataGrid* m_grid = nullptr;
    QAbstractItemDelegate* m_baseDelegate = nullptr;
};

inline collections::DataGrid* createCustomCellsGrid(QWidget* parent = nullptr)
{
    auto* grid = new collections::DataGrid(parent);
    grid->setAccessibleName(QStringLiteral("Custom cell templates"));
    grid->setFixedSize(700, 284);
    grid->verticalHeader()->setDefaultSectionSize(48);
    auto* proxy = new QSortFilterProxyModel(grid);
    proxy->setSortRole(TemplateDataGridModel::SortRole);
    proxy->setSourceModel(new TemplateDataGridModel(proxy));
    grid->setModel(proxy);
    grid->setItemDelegate(new DataGridTemplateDelegate(grid));
    grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setSortingEnabled(true);
    grid->sortByColumn(0, Qt::AscendingOrder);
    grid->horizontalHeader()->setStretchLastSection(true);
    grid->setColumnWidth(0, 76);
    grid->setColumnWidth(1, 196);
    grid->setColumnWidth(2, 106);
    grid->setColumnWidth(3, 168);
    return grid;
}

} // namespace fluent::gallery
