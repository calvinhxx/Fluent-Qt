#include <gtest/gtest.h>

#include <functional>

#include <QAbstractAnimation>
#include <QApplication>
#include <QCoreApplication>
#include <QImage>
#include <QLabel>
#include <QMetaEnum>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVariantAnimation>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "QtTestEnvironment.h"
#include "compatibility/QtCompat.h"
#include "components/basicinput/Button.h"
#include "components/collections/FlowView.h"
#include "components/collections/GridView.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/scrolling/ScrollBar.h"
#include "components/textfields/Label.h"
#include "design/CornerRadius.h"
#include "design/Typography.h"

using namespace fluent;
using namespace fluent::basicinput;
using namespace fluent::collections;
using namespace fluent::textfields;

namespace {

using Edge = AnchorLayout::Edge;

enum { DelegateSizeRole = Qt::UserRole + 301 };

class FlowItemDelegate : public QStyledItemDelegate {
public:
    explicit FlowItemDelegate(fluent::FluentElement* themeHost, QObject* parent = nullptr)
        : QStyledItemDelegate(parent), m_themeHost(themeHost)
    {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        Q_UNUSED(option);
        const QVariant delegateSize = index.data(DelegateSizeRole);
        if (delegateSize.canConvert<QSize>())
            return delegateSize.toSize();
        return QSize();
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);

        fluent::FluentElement::Colors colors{};
        if (m_themeHost)
            colors = m_themeHost->themeColors();

        QColor fill = colors.bgLayerAlt.isValid() ? colors.bgLayerAlt : QColor(245, 245, 245);
        QColor text = colors.textPrimary.isValid() ? colors.textPrimary : QColor(20, 20, 20);
        if (!(option.state & QStyle::State_Enabled)) {
            text = colors.textDisabled;
        } else if (option.state & QStyle::State_Selected) {
            fill = colors.accentDefault;
            text = colors.textOnAccent;
        } else if (option.state & QStyle::State_MouseOver) {
            fill = colors.subtleSecondary;
        }

        const QRectF card = QRectF(option.rect).adjusted(2, 2, -2, -2);
        QPainterPath path;
        path.addRoundedRect(card, CornerRadius::Control, CornerRadius::Control);
        painter->fillPath(path, fill);

        painter->setFont(option.font);
        painter->setPen(text);
        painter->drawText(card.adjusted(10, 0, -10, 0), Qt::AlignCenter, index.data(Qt::DisplayRole).toString());
        painter->restore();
    }

private:
    fluent::FluentElement* m_themeHost = nullptr;
};

class FlowTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;

    void onThemeUpdated() override
    {
        QPalette palette = this->palette();
        palette.setColor(QPalette::Window, themeColors().bgCanvas);
        setPalette(palette);
        setAutoFillBackground(true);
    }
};

class InspectableFlowView : public FlowView {
public:
    using FlowView::FlowView;

    int exposedVerticalOffset() const { return verticalOffset(); }
};

class LargeFlowModel final : public QAbstractListModel {
public:
    explicit LargeFlowModel(int rowCount, QObject* parent = nullptr) : QAbstractListModel(parent), m_rowCount(rowCount)
    {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const override { return parent.isValid() ? 0 : m_rowCount; }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_rowCount)
            return {};
        if (role == Qt::DisplayRole)
            return QString::number(index.row());
        if (role == Qt::SizeHintRole) {
            ++sizeQueries;
            return QSize(96, 36);
        }
        return {};
    }

    void appendRow()
    {
        beginInsertRows({}, m_rowCount, m_rowCount);
        ++m_rowCount;
        endInsertRows();
    }

    mutable int sizeQueries = 0;

private:
    int m_rowCount = 0;
};

class CountingFlowDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter*, const QStyleOptionViewItem&, const QModelIndex&) const override { ++m_paintCount; }

    void resetPaintCount() const { m_paintCount = 0; }
    int paintCount() const { return m_paintCount; }

private:
    mutable int m_paintCount = 0;
};

class ReentrantFlowDelegate final : public QStyledItemDelegate {
public:
    mutable std::function<void()> onSizeHint;
    mutable std::function<void()> onPaint;
    mutable QHash<int, int> paintCalls;

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        auto callback = std::move(onSizeHint);
        if (callback)
            callback();
        return QSize(100, 40);
    }

    void paint(QPainter*, const QStyleOptionViewItem&, const QModelIndex& index) const override
    {
        ++paintCalls[index.row()];
        auto callback = std::move(onPaint);
        if (callback)
            callback();
    }
};

void processEvents()
{
    QApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QApplication::processEvents();
}

void showOffscreen(QWidget* widget)
{
    widget->setAttribute(Qt::WA_DontShowOnScreen, true);
    widget->show();
    QTest::qWait(50);
    processEvents();
}

void sendMouseEvent(QWidget* target,
    QEvent::Type type,
    const QPoint& position,
    Qt::MouseButton button,
    Qt::MouseButtons buttons,
    Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    FLUENT_MAKE_MOUSE_EVENT(event, type, target, position, button, buttons, modifiers);
    QApplication::sendEvent(target, &event);
}

QStandardItemModel* createModel(QObject* parent,
    const QStringList& labels,
    const QList<QSize>& roleSizes = {},
    const QList<QSize>& delegateSizes = {})
{
    auto* model = new QStandardItemModel(parent);
    for (int row = 0; row < labels.size(); ++row) {
        auto* item = new QStandardItem(labels.at(row));
        if (row < roleSizes.size() && roleSizes.at(row).isValid())
            item->setData(roleSizes.at(row), Qt::SizeHintRole);
        if (row < delegateSizes.size() && delegateSizes.at(row).isValid())
            item->setData(delegateSizes.at(row), DelegateSizeRole);
        model->appendRow(item);
    }
    return model;
}

QStringList modelTexts(const QAbstractItemModel* model)
{
    QStringList texts;
    if (!model)
        return texts;
    for (int row = 0; row < model->rowCount(); ++row)
        texts << model->index(row, 0).data(Qt::DisplayRole).toString();
    return texts;
}

void attachDelegate(FlowView* flow)
{
    flow->setItemDelegate(new FlowItemDelegate(static_cast<fluent::FluentElement*>(flow), flow));
}

} // namespace

class FlowViewTest : public ::testing::Test {
protected:
    static void SetUpTestSuite()
    {
        qRegisterMetaType<fluent::collections::FlowView::SelectionMode>("fluent::collections::FlowView::SelectionMode");
    }

    void SetUp() override
    {
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
        window = new FlowTestWindow();
        window->resize(720, 520);
        window->onThemeUpdated();
    }

    void TearDown() override
    {
        delete window;
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }

    FlowTestWindow* window = nullptr;
};

TEST_F(FlowViewTest, Contract_RemovingRowsUpdatesGeometryHitTestingAndScrollRange)
{
    FlowView flow;
    flow.resize(140, 100);
    auto* model = createModel(&flow, {"A", "B", "C", "D"},
        {QSize(100, 100), QSize(100, 40), QSize(100, 60), QSize(100, 80)});
    flow.setModel(model);
    showOffscreen(&flow);

    // Even a geometry query during the about-to-remove notification must not cache old rows.
    QObject::connect(model, &QAbstractItemModel::rowsAboutToBeRemoved, &flow, [&]() {
        flow.visualRect(model->index(0, 0));
    });
    for (int row : {0, 1, 1}) {
        ASSERT_TRUE(model->removeRow(row));
        flow.scrollTo(model->index(0, 0), QAbstractItemView::PositionAtTop);
        const QRect first = flow.visualRect(model->index(0, 0));
        EXPECT_EQ(first.size(), QSize(100, 40));
        EXPECT_EQ(flow.indexAt(first.center()), model->index(0, 0));
        const QRect last = flow.visualRect(model->index(model->rowCount() - 1, 0));
        const int contentBottom = last.bottom() + 1 + flow.verticalScrollBar()->value()
            + flow.contentMargins().bottom();
        EXPECT_EQ(flow.verticalScrollBar()->maximum(), qMax(0, contentBottom - flow.viewport()->height()));
    }
    ASSERT_TRUE(model->removeRow(0));
    processEvents();
    EXPECT_EQ(flow.verticalScrollBar()->maximum(), 0);
    EXPECT_FALSE(flow.indexAt(QPoint(10, 10)).isValid());
}

TEST_F(FlowViewTest, Contract_AppendBurstDoesNotVisitExistingRows)
{
    LargeFlowModel model(0);
    FlowView flow;
    flow.setModel(&model);
    for (int row = 0; row < 10000; ++row)
        model.appendRow();
    EXPECT_EQ(model.sizeQueries, 0) << "A hidden append burst should defer layout";
    EXPECT_FALSE(flow.visualRect(model.index(9999, 0)).isEmpty());
    EXPECT_EQ(model.sizeQueries, 10000);

    const QRect first = flow.visualRect(model.index(0, 0));
    const int previousQueries = model.sizeQueries;
    for (int row = 0; row < 100; ++row) {
        model.appendRow();
        EXPECT_FALSE(flow.visualRect(model.index(model.rowCount() - 1, 0)).isEmpty());
    }
    EXPECT_EQ(model.sizeQueries - previousQueries, 100);
    EXPECT_EQ(flow.visualRect(model.index(0, 0)), first);
}

TEST_F(FlowViewTest, Contract_ChangedSuffixReusesPrefixAndMatchesFreshLayout)
{
    LargeFlowModel large(10000);
    FlowView flow;
    flow.setModel(&large);
    const auto last = large.index(9999, 0);
    ASSERT_FALSE(flow.visualRect(last).isEmpty());
    large.sizeQueries = 0;
    emit large.dataChanged(last, last, {Qt::DisplayRole});
    ASSERT_FALSE(flow.visualRect(last).isEmpty());
    EXPECT_EQ(large.sizeQueries, 1);

    QStandardItemModel model(42, 1);
    for (int row = 0; row < model.rowCount(); ++row)
        model.setData(model.index(row, 0), QSize(68 + row % 3, 24 + row % 5), Qt::SizeHintRole);
    flow.setModel(&model);
    ASSERT_FALSE(flow.visualRect(model.index(41, 0)).isEmpty());
    const auto verify = [&] {
        FlowView fresh;
        fresh.resize(flow.size());
        fresh.setModel(&model);
        for (int row = 0; row < model.rowCount(); ++row) {
            const auto index = model.index(row, 0);
            EXPECT_EQ(flow.visualRect(index), fresh.visualRect(index)) << row;
        }
    };
    model.setData(model.index(21, 0), QSize(300, 124), Qt::SizeHintRole);
    verify();
    model.setData(model.index(21, 0), QSize(28, 20), Qt::SizeHintRole);
    model.setData(model.index(38, 0), QSize(155, 44), Qt::SizeHintRole);
    verify();
    ASSERT_TRUE(model.removeRows(20, 4));
    verify();
}

TEST_F(FlowViewTest, Contract_AppendSizeHintReentrySeesCommittedLayout)
{
    FlowView flow;
    flow.resize(140, 280);
    auto* model = createModel(&flow, {"A", "B", "C"});
    ReentrantFlowDelegate delegate;
    flow.setItemDelegate(&delegate);
    flow.setModel(model);
    showOffscreen(&flow);
    const QRect first = flow.visualRect(model->index(0, 0));
    const QRect last = flow.visualRect(model->index(2, 0));

    bool reentered = false;
    delegate.onSizeHint = [&]() {
        reentered = true;
        EXPECT_EQ(flow.visualRect(model->index(0, 0)), first);
        EXPECT_EQ(flow.visualRect(model->index(2, 0)), last);
        EXPECT_EQ(flow.indexAt(last.center()), model->index(2, 0));
    };
    model->appendRow(new QStandardItem("D"));
    const QRect appended = flow.visualRect(model->index(3, 0));
    ASSERT_TRUE(reentered);
    EXPECT_EQ(appended.top(), last.bottom() + 1 + flow.verticalSpacing());
    for (int row = 0; row < model->rowCount(); ++row) {
        const QRect rect = flow.visualRect(model->index(row, 0));
        EXPECT_EQ(flow.indexAt(rect.center()), model->index(row, 0)) << row;
    }
    delegate.paintCalls.clear();
    QImage image(flow.size(), QImage::Format_ARGB32_Premultiplied);
    flow.render(&image);
    for (int row = 0; row < model->rowCount(); ++row)
        EXPECT_EQ(delegate.paintCalls.value(row), 1) << row;
}

TEST_F(FlowViewTest, Contract_GeometryQueryDuringPaintDefersScrollRangeChanges)
{
    FlowView flow;
    flow.resize(140, 100);
    auto* model = createModel(&flow, {"A", "B", "C"});
    ReentrantFlowDelegate delegate;
    flow.setItemDelegate(&delegate);
    flow.setModel(model);
    showOffscreen(&flow);

    bool inDelegatePaint = false;
    bool repainted = false;
    QObject::connect(flow.verticalScrollBar(), &QScrollBar::rangeChanged, &flow, [&]() {
        EXPECT_FALSE(inDelegatePaint);
    });
    delegate.onPaint = [&]() {
        repainted = true;
        inDelegatePaint = true;
        model->item(0)->setSizeHint(QSize(100, 180));
        flow.visualRect(model->index(0, 0));
        flow.refreshFluentScrollChrome();
        inDelegatePaint = false;
    };
    QImage image(flow.size(), QImage::Format_ARGB32_Premultiplied);
    flow.render(&image);
    ASSERT_TRUE(repainted);
    processEvents();
    EXPECT_EQ(flow.visualRect(model->index(0, 0)).height(), 180);
    EXPECT_GT(flow.verticalScrollBar()->maximum(), 100);
}

TEST_F(FlowViewTest, Contract_SizeHintInvalidationDoesNotPublishStaleLayout)
{
    FlowView flow;
    flow.resize(140, 280);
    auto* model = createModel(&flow, {"A", "B", "C"});
    ReentrantFlowDelegate delegate;
    flow.setItemDelegate(&delegate);
    flow.setModel(model);
    showOffscreen(&flow);

    delegate.onSizeHint = [&]() {
        model->item(0)->setSizeHint(QSize(100, 180));
        QCoreApplication::processEvents();
    };
    model->appendRow(new QStandardItem("D"));
    flow.visualRect(model->index(3, 0));
    processEvents();
    EXPECT_EQ(flow.visualRect(model->index(0, 0)).height(), 180);
    for (int row = 1; row < model->rowCount(); ++row) {
        const QRect previous = flow.visualRect(model->index(row - 1, 0));
        const QRect current = flow.visualRect(model->index(row, 0));
        EXPECT_EQ(current.top(), previous.bottom() + 1 + flow.verticalSpacing());
    }
    EXPECT_GT(flow.verticalScrollBar()->maximum(), 0);
}

TEST_F(FlowViewTest, Contract_IncrementalLayoutMatchesFullLayoutAfterWrapAndResize)
{
    for (int width : {140, 320, 640}) {
        FlowView incremental;
        FlowView reference;
        incremental.resize(width, 160);
        reference.resize(width, 160);
        QStandardItemModel model;
        incremental.setModel(&model);
        reference.setModel(&model);
        showOffscreen(&incremental);
        showOffscreen(&reference);
        for (int row = 0; row < 25; ++row) {
            auto* item = new QStandardItem(QString::number(row));
            item->setSizeHint(QSize(40 + row % 5 * 28, 32 + row % 3 * 20));
            model.appendRow(item);
            const QRect appended = incremental.visualRect(model.index(row, 0));
            static_cast<QAbstractItemView&>(reference).reset();
            EXPECT_EQ(appended, reference.visualRect(model.index(row, 0)));
            EXPECT_EQ(incremental.verticalScrollBar()->maximum(), reference.verticalScrollBar()->maximum());
        }
        incremental.scrollTo(model.index(10, 0), QAbstractItemView::PositionAtTop);
        const QRect anchor = incremental.visualRect(model.index(10, 0));
        model.appendRow(new QStandardItem("tail"));
        incremental.visualRect(model.index(25, 0));
        EXPECT_EQ(incremental.visualRect(model.index(10, 0)), anchor);
        incremental.resize(width + 50, 160);
        reference.resize(width + 50, 160);
        processEvents();
        incremental.scrollTo(model.index(0, 0), QAbstractItemView::PositionAtTop);
        reference.scrollTo(model.index(0, 0), QAbstractItemView::PositionAtTop);
        for (int row = 0; row < model.rowCount(); ++row)
            EXPECT_EQ(incremental.visualRect(model.index(row, 0)), reference.visualRect(model.index(row, 0)));
    }
}

TEST_F(FlowViewTest, DefaultsPropertiesAndGridViewRemainSeparate)
{
    FlowView flow;
    EXPECT_EQ(flow.selectionMode(), SelectionMode::Single);
    EXPECT_TRUE(flow.borderVisible());
    EXPECT_TRUE(flow.isBorderVisible());
    EXPECT_EQ(flow.defaultItemSize(), QSize(120, 64));
    EXPECT_EQ(flow.minimumItemSize(), QSize(24, 24));
    EXPECT_EQ(flow.itemSizeRole(), static_cast<int>(Qt::SizeHintRole));
    EXPECT_FALSE(flow.canReorderItems());
    EXPECT_NE(dynamic_cast<QAbstractItemView*>(&flow), nullptr);
    EXPECT_NE(dynamic_cast<fluent::FluentElement*>(&flow), nullptr);
    EXPECT_NE(dynamic_cast<QMLPlus*>(&flow), nullptr);

    QSignalSpy selectionSpy(&flow, &FlowView::selectionModeChanged);
    QSignalSpy borderSpy(&flow, &FlowView::borderVisibleChanged);
    QSignalSpy headerSpy(&flow, &FlowView::headerTextChanged);
    QSignalSpy spacingSpy(&flow, &FlowView::horizontalSpacingChanged);
    flow.setSelectionMode(SelectionMode::Multiple);
    flow.setBorderVisible(false);
    flow.setHeaderText(QStringLiteral("Flow samples"));
    flow.setHorizontalSpacing(12);

    EXPECT_EQ(selectionSpy.count(), 1);
    EXPECT_EQ(borderSpy.count(), 1);
    EXPECT_FALSE(flow.borderVisible());
    EXPECT_FALSE(flow.isBorderVisible());
    EXPECT_EQ(headerSpy.count(), 1);
    EXPECT_EQ(spacingSpy.count(), 1);
    EXPECT_EQ(flow.accessibleName(), QStringLiteral("Flow samples"));

    GridView grid;
    EXPECT_EQ(grid.cellSize(), QSize(112, 112));
    EXPECT_EQ(grid.gridSize(), QSize(116, 116));
}

TEST_F(FlowViewTest, RowWrapLayoutVisualRectAndHitTestingUseVariableSizes)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 300, 220);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(10);
    flow->setVerticalSpacing(10);
    attachDelegate(flow);
    flow->setModel(createModel(flow, {"A", "B", "C"}, {QSize(100, 40), QSize(120, 80), QSize(160, 50)}));

    showOffscreen(window);

    const QRect r0 = flow->visualRect(flow->model()->index(0, 0));
    const QRect r1 = flow->visualRect(flow->model()->index(1, 0));
    const QRect r2 = flow->visualRect(flow->model()->index(2, 0));

    EXPECT_EQ(r0.top(), r1.top());
    EXPECT_GT(r2.top(), r0.top());
    EXPECT_EQ(r2.top(), 90);
    EXPECT_EQ(r1.left(), r0.right() + 1 + 10);
    EXPECT_EQ(flow->indexAt(r0.center()).row(), 0);
    EXPECT_EQ(flow->indexAt(r1.center()).row(), 1);
    EXPECT_EQ(flow->indexAt(r2.center()).row(), 2);
    EXPECT_FALSE(flow->indexAt(QPoint(290, 10)).isValid());

    flow->setGeometry(0, 0, 220, 220);
    processEvents();
    const QRect narrowR1 = flow->visualRect(flow->model()->index(1, 0));
    EXPECT_GT(narrowR1.top(), flow->visualRect(flow->model()->index(0, 0)).top());
}

TEST_F(FlowViewTest, ItemSizeResolutionUsesRoleDelegateAndDefaultWithClamping)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 640, 220);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(0);
    flow->setVerticalSpacing(0);
    flow->setDefaultItemSize(QSize(90, 40));
    flow->setMinimumItemSize(QSize(40, 30));
    flow->setMaximumItemSize(QSize(150, 90));
    attachDelegate(flow);
    flow->setModel(createModel(flow, {"Role", "Delegate", "Default"}, {QSize(300, 5), QSize(), QSize()},
        {QSize(), QSize(130, 70), QSize()}));

    showOffscreen(window);

    EXPECT_EQ(flow->visualRect(flow->model()->index(0, 0)).size(), QSize(150, 30));
    EXPECT_EQ(flow->visualRect(flow->model()->index(1, 0)).size(), QSize(130, 70));
    EXPECT_EQ(flow->visualRect(flow->model()->index(2, 0)).size(), QSize(90, 40));
}

TEST_F(FlowViewTest, ScrollingHeaderPlaceholderThemeAndAccessibility)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 180, 140);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(5);
    flow->setVerticalSpacing(5);
    flow->setHeaderText(QStringLiteral("Flow content"));
    flow->setPlaceholderText(QStringLiteral("No flow items"));
    attachDelegate(flow);

    QStringList labels;
    QList<QSize> sizes;
    for (int row = 0; row < 10; ++row) {
        labels << QStringLiteral("Item %1").arg(row);
        sizes << QSize(100, 40);
    }
    flow->setModel(createModel(flow, labels, sizes));

    showOffscreen(window);
    EXPECT_EQ(flow->accessibleName(), QStringLiteral("Flow content"));
    EXPECT_GT(flow->verticalScrollBar()->maximum(), 0);
    ASSERT_NE(flow->verticalFluentScrollBar(), nullptr);
    EXPECT_TRUE(flow->verticalFluentScrollBar()->isVisible());

    const QModelIndex last = flow->model()->index(flow->model()->rowCount() - 1, 0);
    flow->scrollTo(last, QAbstractItemView::PositionAtBottom);
    processEvents();
    EXPECT_LE(flow->visualRect(last).bottom(), flow->viewport()->height());

    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    processEvents();
    EXPECT_EQ(fluent::FluentElement::currentTheme(), fluent::FluentElement::Dark);
}

TEST_F(FlowViewTest, WheelScrollConsumesEventWhenFlowCanScroll)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 260, 120);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(8);
    flow->setVerticalSpacing(8);
    attachDelegate(flow);

    QStringList labels;
    QList<QSize> sizes;
    for (int row = 0; row < 12; ++row) {
        labels << QStringLiteral("Photo %1").arg(row + 1);
        sizes << QSize(120, 56);
    }
    flow->setModel(createModel(flow, labels, sizes));
    showOffscreen(window);

    ASSERT_GT(flow->verticalScrollBar()->maximum(), 0);
    const int before = flow->verticalScrollBar()->value();
    const QPoint wheelPoint = flow->viewport()->rect().center();
    FLUENT_MAKE_WHEEL_EVENT(wheel, wheelPoint.x(), wheelPoint.y(), -120, Qt::NoModifier);
    wheel.setAccepted(false);
    QApplication::sendEvent(flow->viewport(), &wheel);
    processEvents();

    EXPECT_TRUE(wheel.isAccepted());
    EXPECT_GT(flow->verticalScrollBar()->value(), before);
}

TEST_F(FlowViewTest, WheelAtBoundaryIsConsumedWhenFlowCanScroll)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 260, 120);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(8);
    flow->setVerticalSpacing(8);
    attachDelegate(flow);

    QStringList labels;
    QList<QSize> sizes;
    for (int row = 0; row < 12; ++row) {
        labels << QStringLiteral("Photo %1").arg(row + 1);
        sizes << QSize(120, 56);
    }
    flow->setModel(createModel(flow, labels, sizes));
    showOffscreen(window);

    ASSERT_GT(flow->verticalScrollBar()->maximum(), 0);
    ASSERT_EQ(flow->verticalScrollBar()->value(), flow->verticalScrollBar()->minimum());

    // Scroll-up at the top edge: nothing moves, but the event must not bubble
    // to an enclosing scroller (it would pan the host page mid-gesture).
    // zh_CN: 顶端向上滚：内容不动，但事件不能冒泡给外层滚动容器
    // （否则手势中途会带动宿主页面平移）。
    const QPoint wheelPoint = flow->viewport()->rect().center();
    FLUENT_MAKE_WHEEL_EVENT(wheel, wheelPoint.x(), wheelPoint.y(), 120, Qt::NoModifier);
    wheel.setAccepted(false);
    QApplication::sendEvent(flow->viewport(), &wheel);
    processEvents();

    EXPECT_TRUE(wheel.isAccepted());
    EXPECT_EQ(flow->verticalScrollBar()->value(), flow->verticalScrollBar()->minimum());
}

TEST_F(FlowViewTest, BoundaryWheelShowsBounceAndSettles)
{
    auto* flow = new InspectableFlowView(window);
    flow->setGeometry(0, 0, 260, 120);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(8);
    flow->setVerticalSpacing(8);
    attachDelegate(flow);

    QStringList labels;
    QList<QSize> sizes;
    for (int row = 0; row < 12; ++row) {
        labels << QStringLiteral("Photo %1").arg(row + 1);
        sizes << QSize(120, 56);
    }
    flow->setModel(createModel(flow, labels, sizes));
    showOffscreen(window);

    ASSERT_GT(flow->verticalScrollBar()->maximum(), 0);
    ASSERT_EQ(flow->verticalScrollBar()->value(), flow->verticalScrollBar()->minimum());
    const int initialOffset = flow->exposedVerticalOffset();

    const QPoint wheelPoint = flow->viewport()->rect().center();
    FLUENT_MAKE_WHEEL_EVENT(wheel, wheelPoint.x(), wheelPoint.y(), 120, Qt::NoModifier);
    wheel.setAccepted(false);
    QApplication::sendEvent(flow->viewport(), &wheel);
    processEvents();

    EXPECT_TRUE(wheel.isAccepted());
    EXPECT_LT(flow->exposedVerticalOffset(), initialOffset);

    QTest::qWait(500);
    processEvents();
    EXPECT_EQ(flow->exposedVerticalOffset(), initialOffset);
}

TEST_F(FlowViewTest, ScrollChainingPropertyControlsBoundaryWheel)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 260, 120);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(8);
    flow->setVerticalSpacing(8);
    attachDelegate(flow);

    QStringList labels;
    QList<QSize> sizes;
    for (int row = 0; row < 12; ++row) {
        labels << QStringLiteral("Photo %1").arg(row + 1);
        sizes << QSize(120, 56);
    }
    flow->setModel(createModel(flow, labels, sizes));
    showOffscreen(window);

    ASSERT_GT(flow->verticalScrollBar()->maximum(), 0);
    ASSERT_EQ(flow->verticalScrollBar()->value(), flow->verticalScrollBar()->minimum());
    EXPECT_FALSE(flow->isScrollChainingEnabled());

    QSignalSpy spy(flow, &FlowView::scrollChainingEnabledChanged);
    flow->setScrollChainingEnabled(true);
    EXPECT_TRUE(flow->isScrollChainingEnabled());
    EXPECT_EQ(spy.count(), 1);
    flow->setScrollChainingEnabled(true);
    EXPECT_EQ(spy.count(), 1);

    const QPoint wheelPoint = flow->viewport()->rect().center();
    FLUENT_MAKE_WHEEL_EVENT(wheel, wheelPoint.x(), wheelPoint.y(), 120, Qt::NoModifier);
    wheel.setAccepted(false);
    QApplication::sendEvent(flow->viewport(), &wheel);
    processEvents();

    EXPECT_FALSE(wheel.isAccepted());
    EXPECT_EQ(flow->verticalScrollBar()->value(), flow->verticalScrollBar()->minimum());
}

TEST_F(FlowViewTest, WheelPassesThroughWhenContentFits)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 260, 200);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(8);
    flow->setVerticalSpacing(8);
    attachDelegate(flow);
    flow->setModel(createModel(flow, {"A", "B"}, {QSize(100, 40), QSize(100, 40)}));
    showOffscreen(window);

    ASSERT_EQ(flow->verticalScrollBar()->maximum(), flow->verticalScrollBar()->minimum());

    // Content fits: stay transparent so an enclosing scroller takes the wheel.
    // zh_CN: 内容未超出视口：保持透传，外层滚动容器可接管滚轮。
    const QPoint wheelPoint = flow->viewport()->rect().center();
    FLUENT_MAKE_WHEEL_EVENT(wheel, wheelPoint.x(), wheelPoint.y(), -120, Qt::NoModifier);
    wheel.setAccepted(false);
    QApplication::sendEvent(flow->viewport(), &wheel);
    processEvents();

    EXPECT_FALSE(wheel.isAccepted());
}

TEST_F(FlowViewTest, PointerSelectionKeyboardNavigationAndDisabledState)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 230, 180);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(10);
    flow->setVerticalSpacing(10);
    attachDelegate(flow);
    flow->setModel(createModel(flow, {"A", "B", "C"}, {QSize(100, 40), QSize(100, 40), QSize(100, 40)}));

    showOffscreen(window);
    QSignalSpy inheritedPressSpy(flow, &QAbstractItemView::pressed);
    QSignalSpy inheritedClickSpy(flow, &QAbstractItemView::clicked);
    QSignalSpy clickSpy(flow, &FlowView::itemClicked);
    const QRect r1 = flow->visualRect(flow->model()->index(1, 0));
    QTest::mouseClick(flow->viewport(), Qt::LeftButton, Qt::NoModifier, r1.center());
    processEvents();
    EXPECT_EQ(flow->selectedIndex(), 1);
    ASSERT_EQ(inheritedPressSpy.count(), 1);
    EXPECT_EQ(qvariant_cast<QModelIndex>(inheritedPressSpy.takeFirst().at(0)), flow->model()->index(1, 0));
    ASSERT_EQ(inheritedClickSpy.count(), 1);
    EXPECT_EQ(qvariant_cast<QModelIndex>(inheritedClickSpy.takeFirst().at(0)), flow->model()->index(1, 0));
    ASSERT_EQ(clickSpy.count(), 1);
    EXPECT_EQ(clickSpy.takeFirst().at(0).toInt(), 1);

    flow->setCurrentIndex(flow->model()->index(0, 0));
    flow->setFocus();
    QTest::keyClick(flow, Qt::Key_Right);
    EXPECT_EQ(flow->currentIndex().row(), 1);
    flow->setCurrentIndex(flow->model()->index(0, 0));
    QTest::keyClick(flow, Qt::Key_Down);
    EXPECT_EQ(flow->currentIndex().row(), 2);

    flow->setEnabled(false);
    const QRect r2 = flow->visualRect(flow->model()->index(2, 0));
    QTest::mouseClick(flow->viewport(), Qt::LeftButton, Qt::NoModifier, r2.center());
    processEvents();
    EXPECT_EQ(inheritedPressSpy.count(), 0);
    EXPECT_EQ(inheritedClickSpy.count(), 0);
    EXPECT_EQ(clickSpy.count(), 0);
}

TEST_F(FlowViewTest, LargeModelPaintAndHitTestingStayViewportBounded)
{
    constexpr int kRowCount = 20000;

    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 360, 220);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(8);
    flow->setVerticalSpacing(8);

    auto* model = new LargeFlowModel(kRowCount, flow);
    auto* delegate = new CountingFlowDelegate(flow);
    flow->setItemDelegate(delegate);
    flow->setModel(model);
    showOffscreen(window);

    const QModelIndex last = model->index(kRowCount - 1, 0);
    flow->scrollTo(last, QAbstractItemView::PositionAtBottom);
    processEvents();

    const QRect lastRect = flow->visualRect(last);
    ASSERT_TRUE(lastRect.isValid());
    ASSERT_TRUE(flow->viewport()->rect().intersects(lastRect));
    EXPECT_EQ(flow->indexAt(lastRect.center()), last);

    delegate->resetPaintCount();
    QImage image(flow->viewport()->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    flow->viewport()->render(&painter);
    painter.end();

    EXPECT_GT(delegate->paintCount(), 0);
    EXPECT_LT(delegate->paintCount(), 100) << "A viewport repaint must delegate only visible large-model rows";
}

TEST_F(FlowViewTest, MultiSelectRequiresControlClickAndDragDoesNotRubberBandSelect)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 260, 180);
    flow->setSelectionMode(SelectionMode::Extended);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(10);
    flow->setVerticalSpacing(10);
    attachDelegate(flow);
    flow->setModel(createModel(flow, {"A", "B", "C"}, {QSize(100, 40), QSize(100, 40), QSize(100, 40)}));

    showOffscreen(window);
    const QRect r0 = flow->visualRect(flow->model()->index(0, 0));
    const QRect r1 = flow->visualRect(flow->model()->index(1, 0));
    const QRect r2 = flow->visualRect(flow->model()->index(2, 0));

    QTest::mouseClick(flow->viewport(), Qt::LeftButton, Qt::NoModifier, r0.center());
    QTest::mouseClick(flow->viewport(), Qt::LeftButton, Qt::ControlModifier, r1.center());
    processEvents();
    EXPECT_EQ(flow->selectedRows(), QList<int>({0, 1}));

    QTest::mousePress(flow->viewport(), Qt::LeftButton, Qt::NoModifier, r0.topLeft() + QPoint(2, 2));
    QTest::mouseMove(flow->viewport(), r2.bottomRight() + QPoint(2, 2));
    QTest::mouseRelease(flow->viewport(), Qt::LeftButton, Qt::NoModifier, r2.bottomRight() + QPoint(2, 2));
    processEvents();
    EXPECT_EQ(flow->selectedRows(), QList<int>({0, 1}));
}

TEST_F(FlowViewTest, DragReorderUsesVariableGeometryAndPreservesSelection)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 360, 220);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(10);
    flow->setVerticalSpacing(10);
    flow->setCanReorderItems(true);
    attachDelegate(flow);
    auto* model = createModel(flow, {"A", "B", "C", "D"},
        {QSize(80, 40), QSize(120, 50), QSize(80, 40), QSize(140, 50)});
    flow->setModel(model);

    showOffscreen(window);
    flow->setSelectedIndex(0);
    QSignalSpy reorderSpy(flow, &FlowView::itemReordered);

    const QRect sourceRect = flow->visualRect(model->index(0, 0));
    const QRect targetRect = flow->visualRect(model->index(2, 0));
    const QPoint start = sourceRect.center();
    const QPoint dragStart = start + QPoint(QApplication::startDragDistance() + 4, 0);
    const QPoint dropPoint(targetRect.right() + 18, targetRect.center().y());

    sendMouseEvent(flow->viewport(), QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    sendMouseEvent(flow->viewport(), QEvent::MouseMove, dragStart, Qt::NoButton, Qt::LeftButton);
    sendMouseEvent(flow->viewport(), QEvent::MouseMove, dropPoint, Qt::NoButton, Qt::LeftButton);
    EXPECT_LE(flow->findChildren<QVariantAnimation*>(QStringLiteral("_q_fluentFlowDragDisplacementAnimation")).size(),
        1);
    sendMouseEvent(flow->viewport(), QEvent::MouseButtonRelease, dropPoint, Qt::LeftButton, Qt::NoButton);
    processEvents();

    ASSERT_EQ(reorderSpy.count(), 1);
    EXPECT_EQ(reorderSpy.first().at(0).toInt(), 0);
    EXPECT_EQ(reorderSpy.first().at(1).toInt(), 2);
    EXPECT_EQ(modelTexts(model), QStringList({"B", "C", "A", "D"}));
    EXPECT_EQ(flow->selectedRows(), QList<int>({2}));
}

TEST_F(FlowViewTest, DragReorderWithoutModifierSelectsOnlyDraggedItem)
{
    auto* flow = new FlowView(window);
    flow->setGeometry(0, 0, 360, 220);
    flow->setSelectionMode(SelectionMode::Extended);
    flow->setContentMargins(QMargins());
    flow->setHorizontalSpacing(10);
    flow->setVerticalSpacing(10);
    flow->setCanReorderItems(true);
    attachDelegate(flow);
    auto* model = createModel(flow, {"A", "B", "C", "D"},
        {QSize(80, 40), QSize(120, 50), QSize(80, 40), QSize(140, 50)});
    flow->setModel(model);

    showOffscreen(window);
    QTest::mouseClick(flow->viewport(), Qt::LeftButton, Qt::NoModifier, flow->visualRect(model->index(0, 0)).center());
    processEvents();
    EXPECT_EQ(flow->selectedRows(), QList<int>({0}));

    const QRect sourceRect = flow->visualRect(model->index(2, 0));
    const QRect targetRect = flow->visualRect(model->index(3, 0));
    const QPoint start = sourceRect.center();
    const QPoint dragStart = start + QPoint(QApplication::startDragDistance() + 4, 0);
    const QPoint dropPoint(targetRect.right() + 18, targetRect.center().y());

    sendMouseEvent(flow->viewport(), QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    sendMouseEvent(flow->viewport(), QEvent::MouseMove, dragStart, Qt::NoButton, Qt::LeftButton);
    sendMouseEvent(flow->viewport(), QEvent::MouseMove, dropPoint, Qt::NoButton, Qt::LeftButton);
    sendMouseEvent(flow->viewport(), QEvent::MouseButtonRelease, dropPoint, Qt::LeftButton, Qt::NoButton);
    processEvents();

    const QList<int> selectedRows = flow->selectedRows();
    ASSERT_EQ(selectedRows.size(), 1);
    EXPECT_EQ(model->index(selectedRows.first(), 0).data(Qt::DisplayRole).toString(), QStringLiteral("C"));
}

TEST_F(FlowViewTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }

    window->resize(960, 640);
    auto* layout = new AnchorLayout(window);
    window->setLayout(layout);

    auto* title = new Label(QStringLiteral("FlowView"), window);
    title->setFluentTypography(Typography::FontRole::Title);
    title->anchors()->top = {window, Edge::Top, 28};
    title->anchors()->left = {window, Edge::Left, 32};
    title->anchors()->right = {window, Edge::Right, -32};
    layout->addWidget(title);

    auto* flow = new FlowView(window);
    flow->setHeaderText(QStringLiteral("Variable size flow"));
    flow->setPlaceholderText(QStringLiteral("No items"));
    flow->setCanReorderItems(true);
    flow->setSelectionMode(SelectionMode::Extended);
    flow->setContentMargins(QMargins(12, 12, 12, 12));
    flow->setHorizontalSpacing(10);
    flow->setVerticalSpacing(10);
    attachDelegate(flow);
    flow->anchors()->top = {title, Edge::Bottom, 24};
    flow->anchors()->left = {title, Edge::Left, 0};
    flow->anchors()->right = {title, Edge::Right, -280};
    flow->anchors()->bottom = {window, Edge::Bottom, -32};
    layout->addWidget(flow);

    auto* model = createModel(flow,
        {"Compact", "Wide card", "Tall", "Chip", "Large", "Small", "Dashboard", "Tag", "Media", "Action"},
        {QSize(116, 48), QSize(220, 72), QSize(120, 124), QSize(92, 40), QSize(260, 96), QSize(84, 44), QSize(180, 110),
            QSize(100, 40), QSize(210, 120), QSize(138, 54)});
    flow->setModel(model);

    auto* disabled = new FlowView(window);
    disabled->setHeaderText(QStringLiteral("Disabled"));
    disabled->setEnabled(false);
    disabled->setContentMargins(QMargins(10, 10, 10, 10));
    disabled->setHorizontalSpacing(8);
    disabled->setVerticalSpacing(8);
    attachDelegate(disabled);
    disabled->setModel(createModel(disabled, {"One", "Two", "Three"}, {QSize(96, 44), QSize(136, 56), QSize(112, 44)}));
    disabled->anchors()->top = {flow, Edge::Top, 0};
    disabled->anchors()->left = {flow, Edge::Right, 32};
    disabled->anchors()->right = {title, Edge::Right, 0};
    disabled->anchors()->bottom = {flow, Edge::Top, 180};
    layout->addWidget(disabled);

    auto* addButton = new Button(QStringLiteral("Add"), window);
    addButton->setFixedSize(96, 32);
    addButton->anchors()->top = {disabled, Edge::Bottom, 24};
    addButton->anchors()->left = {disabled, Edge::Left, 0};
    layout->addWidget(addButton);
    QObject::connect(addButton, &Button::clicked, flow, [model]() {
        auto* item = new QStandardItem(QStringLiteral("New item"));
        item->setData(QSize(132, 48), Qt::SizeHintRole);
        model->appendRow(item);
    });

    auto* themeButton = new Button(QStringLiteral("Dark"), window);
    themeButton->setFluentStyle(Button::Accent);
    themeButton->setIconGlyph(Typography::Icons::Color, 16);
    themeButton->setFluentLayout(Button::IconBefore);
    themeButton->setFixedSize(112, 32);
    themeButton->anchors()->top = {addButton, Edge::Bottom, 12};
    themeButton->anchors()->left = {addButton, Edge::Left, 0};
    layout->addWidget(themeButton);
    QObject::connect(themeButton, &Button::clicked, themeButton, [themeButton]() {
        const bool dark = fluent::FluentElement::currentTheme() == fluent::FluentElement::Dark;
        fluent::FluentElement::setTheme(dark ? fluent::FluentElement::Light : fluent::FluentElement::Dark);
        themeButton->setText(dark ? QStringLiteral("Dark") : QStringLiteral("Light"));
    });

    window->onThemeUpdated();
    window->show();
    if (tests::support::shouldCaptureVisualSnapshot()) {
        ASSERT_TRUE(tests::support::captureVisualSnapshot(window));
        return;
    }

    qApp->exec();
}

TEST_F(FlowViewTest, ChangingItemFontDoesNotReapplyUnchangedHeaderStyle)
{
    struct StyleCounter final : QObject {
        int changes = 0;
        bool eventFilter(QObject*, QEvent* event) override
        {
            if (event->type() == QEvent::StyleChange)
                ++changes;
            return false;
        }
    } counter;

    FlowView view;
    view.setHeaderText(QStringLiteral("Flow Header"));
    auto* header = view.findChild<QLabel*>();
    ASSERT_NE(header, nullptr);
    header->ensurePolished();
    header->installEventFilter(&counter);
    view.setFontRole(Typography::FontRole::Caption);
    view.setFontRole(Typography::FontRole::Body);
    EXPECT_EQ(counter.changes, 0);
    view.setEnabled(false);
    EXPECT_GT(counter.changes, 0);
}

TEST_F(FlowViewTest, DisabledStateUpdatesTextPaletteAndHeaderStyle)
{
    FlowView view;
    QStandardItemModel model;
    model.appendRow(new QStandardItem(QStringLiteral("Tag A")));
    view.setModel(&model);
    view.setHeaderText(QStringLiteral("Flow Header"));
    view.resize(260, 180);

    EXPECT_EQ(view.palette().color(QPalette::Disabled, QPalette::Text), view.themeColors().textDisabled);
    EXPECT_EQ(view.palette().color(QPalette::Active, QPalette::Highlight), view.themeColors().subtleSecondary);
    EXPECT_EQ(view.palette().color(QPalette::Disabled, QPalette::Highlight).alpha(), 0);
    auto* hdr = view.findChild<QLabel*>();
    ASSERT_NE(hdr, nullptr);
    QFont customFont = view.font();
    customFont.setPixelSize(29);
    view.setFont(customFont);
    const QString enabledHeaderStyle = hdr->styleSheet();
    view.setEnabled(false);
    EXPECT_NE(hdr->styleSheet(), enabledHeaderStyle);
    EXPECT_EQ(view.font(), customFont);
    view.setEnabled(true);
    EXPECT_EQ(view.font(), customFont);
    EXPECT_EQ(hdr->styleSheet(), enabledHeaderStyle);
}

TEST_F(FlowViewTest, DefaultDelegateSelectionRemainsVisibleWithoutFocusInBothThemes)
{
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        fluent::FluentElement::setTheme(theme);
        FlowView view;
        view.resize(520, 270);
        QStandardItemModel model;
        model.appendRow(new QStandardItem(QStringLiteral("First")));
        model.appendRow(new QStandardItem(QStringLiteral("Second")));
        view.setModel(&model);
        view.ensurePolished();
        view.clearFocus();
        const auto idle = view.grab().toImage();
        view.selectionModel()->select(model.index(0, 0), QItemSelectionModel::Select);
        EXPECT_NE(view.grab().toImage(), idle);
        EXPECT_EQ(view.palette().color(QPalette::Inactive, QPalette::Highlight), view.themeColors().subtleSecondary);
        view.clearSelection();
        EXPECT_EQ(view.grab().toImage(), idle);
    }
    fluent::FluentElement::setTheme(fluent::FluentElement::Light);
}
