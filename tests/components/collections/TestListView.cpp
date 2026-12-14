#include "compatibility/QtCompat.h"
#include <QAbstractItemView>
#include <QApplication>
#include <QHash>
#include <QImage>
#include <QItemSelectionModel>
#include <QLabel>
#include <QMetaEnum>
#include <QMouseEvent>
#include <QPainter>
#include <QStandardItemModel>
#include <QVariantAnimation>
#include <QScrollBar>
#include <QStringListModel>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>
#include <QtMath>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include <gtest/gtest.h>
#include "FluentListItemDelegate.h"
#include "components/collections/CollectionViewBackdrop_p.h"
#include "components/collections/ListView.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/layout/Card.h"
#include "design/Spacing.h"
#include "design/Typography.h"

#include "components/scrolling/ScrollBar.h"

using namespace fluent::collections;
using namespace fluent;

namespace {

int defaultListRowHeight()
{
    return Spacing::ControlHeight::Standard + Spacing::Gap::Tight;
}

/** 业务组装：为 ListView 挂上 Fluent 行高代理（主题来自 ListView 的
 * fluent::FluentElement）。 */
void attachFluentDelegate(ListView* lv, int rowHeight = defaultListRowHeight())
{
    lv->setItemDelegate(
        new listview_test::FluentListItemDelegate(static_cast<fluent::FluentElement*>(lv), rowHeight, lv, lv));
    lv->setUniformItemSizes(true);
}

/** 创建 QStringListModel，setModel + attachFluentDelegate。 */
QStringListModel* attachStringListModel(ListView* lv, const QStringList& rows = {})
{
    auto* m = new QStringListModel(rows, lv);
    lv->setModel(m);
    attachFluentDelegate(lv);
    return m;
}

void clearItems(ListView* lv)
{
    auto* slm = qobject_cast<QStringListModel*>(lv->model());
    ASSERT_NE(slm, nullptr);
    slm->setStringList({});
}

class CountingListModel final : public QStringListModel {
public:
    using QStringListModel::QStringListModel;
    QModelIndex index(int row, int column = 0, const QModelIndex& parent = {}) const override
    {
        ++queries;
        return QStringListModel::index(row, column, parent);
    }
    mutable int queries = 0;
};

class IndicatorListView : public ListView {
public:
    using ListView::ListView;

    QRect exposedVisualRect(int row) const
    {
        if (!model() || row < 0 || row >= model()->rowCount())
            return {};
        return ListView::visualRect(model()->index(row, 0));
    }
};

class RecordingStateDelegate : public QStyledItemDelegate {
public:
    explicit RecordingStateDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        Q_UNUSED(option);
        Q_UNUSED(index);
        return QSize(180, defaultListRowHeight());
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (index.isValid())
            m_states[index.row()] = option.state;
        QStyledItemDelegate::paint(painter, option, index);
    }

    QStyle::State stateFor(int row) const { return m_states.value(row, QStyle::State()); }

    void clearStates() const { m_states.clear(); }

private:
    mutable QHash<int, QStyle::State> m_states;
};

void showWindowAndProcess(QWidget* widget)
{
    widget->setAttribute(Qt::WA_DontShowOnScreen, true);
    widget->show();
    QApplication::processEvents();
    QTest::qWait(50);
}

QRectF itemBackgroundRect(const IndicatorListView* lv, int row)
{
    return QRectF(lv->exposedVisualRect(row)).adjusted(2.0, 1.0, -2.0, -1.0);
}

QImage renderViewport(QWidget* viewport)
{
    QImage image(viewport->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    viewport->render(&painter);
    return image;
}

bool isNearColor(const QColor& sample, const QColor& target, int tolerance = 72)
{
    return sample.alpha() > 96 && qAbs(sample.red() - target.red()) <= tolerance
        && qAbs(sample.green() - target.green()) <= tolerance && qAbs(sample.blue() - target.blue()) <= tolerance;
}

IndicatorListView* createIndicatorListView(QWidget* parent,
    QListView::Flow flow = QListView::TopToBottom,
    const QStringList& rows = QStringList{})
{
    auto* lv = new IndicatorListView(parent);
    lv->setGeometry(10, 10, 460, flow == QListView::LeftToRight ? 96 : 220);
    lv->setFlow(flow);
    lv->setWrapping(false);
    lv->setSelectedIndicatorAnimationEnabled(false);
    attachStringListModel(lv,
        rows.isEmpty() ? QStringList{"Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot"} : rows);
    return lv;
}

} // namespace

class FluentTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;
    void onThemeUpdated() override
    {
        const auto& c = themeColors();
        setStyleSheet(QString("background-color: %1;").arg(c.bgCanvas.name()));
    }
};

class ListViewTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window = new FluentTestWindow();
        window->setFixedSize(500, 500);
        window->setWindowTitle("Fluent ListView Test");
        layout = new AnchorLayout(window);
        window->setLayout(layout);
        window->onThemeUpdated();
    }

    void TearDown() override { delete window; }

    FluentTestWindow* window;
    AnchorLayout* layout;
};

// ── 业务层：QStringListModel + Fluent delegate + 数据操作 ─────────────────────

TEST_F(ListViewTest, Contract_ReshowPreservesScrollUnlessSelectionChangedWhileHidden)
{
    auto* list = new ListView(window);
    list->setGeometry(0, 0, 320, 240);
    QStringList names;
    for (int index = 0; index < 100; ++index)
        names.append(QStringLiteral("File %1").arg(index));
    attachStringListModel(list, names);
    list->setSelectedIndex(70);
    window->show();
    QApplication::processEvents();
    EXPECT_GT(list->verticalScrollBar()->value(), 0);
    list->verticalScrollBar()->setValue(200);
    list->hide();
    list->show();
    QApplication::processEvents();
    EXPECT_EQ(list->verticalScrollBar()->value(), 200);
    list->hide();
    list->setSelectedIndex(90);
    list->show();
    QApplication::processEvents();
    EXPECT_TRUE(list->viewport()->rect().intersects(
        static_cast<QAbstractItemView*>(list)->visualRect(list->model()->index(90, 0))));
}

// ── 视图：选择模式 ────────────────────────────────────────────────────────────

TEST_F(ListViewTest, SelectionModeChangesOnlyOnTransitions)
{
    struct Mapping {
        SelectionMode mode;
        QAbstractItemView::SelectionMode qtMode;
    };
    const Mapping modes[] = {
        {SelectionMode::None, QAbstractItemView::NoSelection},
        {SelectionMode::Single, QAbstractItemView::SingleSelection},
        {SelectionMode::Multiple, QAbstractItemView::MultiSelection},
        {SelectionMode::Extended, QAbstractItemView::ExtendedSelection},
    };
    for (const auto& mode : modes) {
        SCOPED_TRACE(static_cast<int>(mode.mode));
        ListView view(window);
        attachStringListModel(&view, {"A", "B", "C"});
        EXPECT_EQ(view.selectionMode(), SelectionMode::Single);
        QSignalSpy spy(&view, &ListView::selectionModeChanged);
        view.setSelectionMode(SelectionMode::Single);
        EXPECT_EQ(spy.count(), 0);

        const int changes = mode.mode == SelectionMode::Single ? 0 : 1;
        view.setSelectionMode(mode.mode);
        EXPECT_EQ(view.selectionMode(), mode.mode);
        EXPECT_EQ(static_cast<QAbstractItemView*>(&view)->selectionMode(), mode.qtMode);
        EXPECT_EQ(spy.count(), changes);
        view.setSelectionMode(mode.mode);
        EXPECT_EQ(spy.count(), changes);

        view.setSelectionMode(SelectionMode::Single);
        EXPECT_EQ(view.selectionMode(), SelectionMode::Single);
        EXPECT_EQ(static_cast<QAbstractItemView*>(&view)->selectionMode(), QAbstractItemView::SingleSelection);
        EXPECT_EQ(spy.count(), 2 * changes);
    }
}

TEST_F(ListViewTest, DefaultEditTriggersDisabled)
{
    ListView* lv = new ListView(window);
    EXPECT_EQ(lv->editTriggers(), QAbstractItemView::NoEditTriggers);
}

TEST_F(ListViewTest, SelectionModeRegisteredInMetaObject)
{
    QMetaEnum me = QMetaEnum::fromType<SelectionMode>();
    ASSERT_TRUE(me.isValid());
    EXPECT_STREQ(me.key(0), "None");
    EXPECT_STREQ(me.key(1), "Single");
    EXPECT_STREQ(me.key(2), "Multiple");
    EXPECT_STREQ(me.key(3), "Extended");
}

// ── 选中 API（依赖已 setModel）────────────────────────────────────────────────

TEST_F(ListViewTest, SingleSelectionClearsOnInvalidIndex)
{
    for (const auto flow : {QListView::TopToBottom, QListView::LeftToRight}) {
        SCOPED_TRACE(static_cast<int>(flow));
        QStandardItemModel model(3, 1);
        ListView view;
        view.setFlow(flow);
        view.setModel(&model);
        attachFluentDelegate(&view);
        EXPECT_EQ(view.selectedIndex(), -1);
        for (const int invalid : {-1, 99}) {
            view.setSelectedIndex(1);
            EXPECT_EQ(view.selectedIndex(), 1);
            view.setSelectedIndex(invalid);
            EXPECT_EQ(view.selectedIndex(), -1);
        }
    }
}

TEST_F(ListViewTest, SelectedRowsSortedAscending)
{
    ListView* lv = new ListView(window);
    attachStringListModel(lv, {"A", "B", "C", "D"});
    lv->setSelectionMode(SelectionMode::Multiple);

    const QModelIndex i0 = lv->model()->index(0, 0);
    const QModelIndex i2 = lv->model()->index(2, 0);
    lv->selectionModel()->select(i2, QItemSelectionModel::Select);
    lv->selectionModel()->select(i0, QItemSelectionModel::Select);

    QList<int> rows = lv->selectedRows();
    ASSERT_EQ(rows.size(), 2);
    EXPECT_EQ(rows.at(0), 0);
    EXPECT_EQ(rows.at(1), 2);
}

TEST_F(ListViewTest, ViewportHoveredSignal)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    ListView* lv = new ListView(window);
    lv->setGeometry(10, 10, 200, 200);

    EXPECT_FALSE(lv->viewportHovered());

    QSignalSpy spy(lv, &ListView::viewportHoveredChanged);
    FLUENT_MAKE_ENTER_EVENT(enterEv, 5, 5);
    QApplication::sendEvent(lv, &enterEv);
    EXPECT_TRUE(lv->viewportHovered());
    EXPECT_EQ(spy.count(), 1);

    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(lv, &leave);
    EXPECT_FALSE(lv->viewportHovered());
    EXPECT_EQ(spy.count(), 2);
}

// ── Typography ───────────────────────────────────────────────────────────────

TEST_F(ListViewTest, SetFontRole)
{
    ListView* lv = new ListView(window);
    EXPECT_EQ(lv->fontRole(), Typography::FontRole::Body);
    QSignalSpy spy(lv, SIGNAL(fontRoleChanged()));
    lv->setFontRole(Typography::FontRole::Subtitle);
    EXPECT_EQ(lv->fontRole(), Typography::FontRole::Subtitle);
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ListViewTest, MousePressDefersSelectionUntilRelease)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    auto* lv = new IndicatorListView(window);
    lv->setGeometry(10, 10, 240, 160);
    attachStringListModel(lv, {"A", "B", "C"});
    QSignalSpy inheritedPressSpy(lv, &QAbstractItemView::pressed);
    QSignalSpy inheritedClickSpy(lv, &QAbstractItemView::clicked);
    QSignalSpy clickSpy(lv, SIGNAL(itemClicked(int)));
    window->show();
    QTest::qWait(50);

    const QPoint point = lv->exposedVisualRect(1).center();
    QTest::mousePress(lv->viewport(), Qt::LeftButton, Qt::NoModifier, point);
    QApplication::processEvents();

    EXPECT_EQ(lv->selectedIndex(), -1);
    ASSERT_EQ(inheritedPressSpy.count(), 1);
    EXPECT_EQ(qvariant_cast<QModelIndex>(inheritedPressSpy.at(0).at(0)), lv->model()->index(1, 0));
    EXPECT_EQ(inheritedClickSpy.count(), 0);
    EXPECT_EQ(clickSpy.count(), 0);

    QTest::mouseRelease(lv->viewport(), Qt::LeftButton, Qt::NoModifier, point);
    QApplication::processEvents();

    EXPECT_EQ(lv->selectedIndex(), 1);
    ASSERT_EQ(inheritedClickSpy.count(), 1);
    EXPECT_EQ(qvariant_cast<QModelIndex>(inheritedClickSpy.at(0).at(0)), lv->model()->index(1, 0));
    ASSERT_EQ(clickSpy.count(), 1);
    EXPECT_EQ(clickSpy.at(0).at(0).toInt(), 1);
}

TEST_F(ListViewTest, PressedPointerMoveUpdatesHoverVisualState)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    auto* lv = new IndicatorListView(window);
    lv->setGeometry(10, 10, 240, 180);
    attachStringListModel(lv, {"A", "B", "C", "D"});
    auto* delegate = new RecordingStateDelegate(lv);
    lv->setItemDelegate(delegate);
    lv->setUniformItemSizes(true);
    window->show();
    QTest::qWait(50);

    const QPoint row1 = lv->exposedVisualRect(1).center();
    const QPoint row2 = lv->exposedVisualRect(2).center();

    QTest::mousePress(lv->viewport(), Qt::LeftButton, Qt::NoModifier, row1);
    lv->viewport()->update();
    QApplication::processEvents();

    EXPECT_TRUE(delegate->stateFor(1) & QStyle::State_MouseOver);
    EXPECT_TRUE(delegate->stateFor(1) & QStyle::State_Sunken);

    delegate->clearStates();
    FLUENT_MAKE_MOUSE_EVENT(moveEvent, QEvent::MouseMove, lv->viewport(), row2, Qt::NoButton, Qt::LeftButton,
        Qt::NoModifier);
    QApplication::sendEvent(lv->viewport(), &moveEvent);
    lv->viewport()->update();
    QApplication::processEvents();

    EXPECT_TRUE(delegate->stateFor(2) & QStyle::State_MouseOver);
    EXPECT_FALSE(delegate->stateFor(2) & QStyle::State_Sunken);

    QTest::mouseRelease(lv->viewport(), Qt::LeftButton, Qt::NoModifier, row2);
}

TEST_F(ListViewTest, MultiplePointerSelectionTogglesRowsOnRelease)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    auto* lv = new IndicatorListView(window);
    lv->setGeometry(10, 10, 240, 180);
    lv->setSelectionMode(SelectionMode::Multiple);
    attachStringListModel(lv, {"A", "B", "C", "D"});
    window->show();
    QTest::qWait(50);

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::NoModifier, lv->exposedVisualRect(1).center());
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedRows(), QList<int>({1}));

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::NoModifier, lv->exposedVisualRect(3).center());
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedRows(), QList<int>({1, 3}));

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::NoModifier, lv->exposedVisualRect(1).center());
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedRows(), QList<int>({3}));
}

TEST_F(ListViewTest, PointerSelectionIgnoresDisabledRows)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    auto* lv = new IndicatorListView(window);
    lv->setGeometry(10, 10, 240, 160);
    lv->setSelectionMode(SelectionMode::Multiple);
    auto* model = new QStandardItemModel(lv);
    model->appendRow(new QStandardItem(QStringLiteral("Enabled")));
    auto* disabled = new QStandardItem(QStringLiteral("Disabled"));
    disabled->setFlags(disabled->flags() & ~Qt::ItemIsEnabled & ~Qt::ItemIsSelectable);
    model->appendRow(disabled);
    lv->setModel(model);
    attachFluentDelegate(lv);
    window->show();
    QTest::qWait(50);

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::NoModifier, lv->exposedVisualRect(1).center());
    QApplication::processEvents();
    EXPECT_TRUE(lv->selectedRows().isEmpty());

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::NoModifier, lv->exposedVisualRect(0).center());
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedRows(), QList<int>({0}));
}

TEST_F(ListViewTest, ExtendedPointerSelectionSupportsControlAndShift)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    auto* lv = new IndicatorListView(window);
    lv->setGeometry(10, 10, 240, 220);
    lv->setSelectionMode(SelectionMode::Extended);
    attachStringListModel(lv, {"A", "B", "C", "D", "E"});
    window->show();
    QTest::qWait(50);

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::NoModifier, lv->exposedVisualRect(1).center());
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedRows(), QList<int>({1}));

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::ShiftModifier, lv->exposedVisualRect(3).center());
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedRows(), QList<int>({1, 2, 3}));

    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::ControlModifier, lv->exposedVisualRect(2).center());
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedRows(), QList<int>({1, 3}));
}

TEST_F(ListViewTest, ViewDoesNotProvideModelByDefault)
{
    ListView* lv = new ListView(window);
    EXPECT_EQ(lv->model(), nullptr);
    // Qt 会为 QAbstractItemView 提供默认 itemDelegate()，故不断言 delegate 为空。
}

// ── 新增属性: borderVisible / headerText / placeholderText ────────────────────

TEST_F(ListViewTest, SetBorderVisible)
{
    ListView* lv = new ListView(window);
    EXPECT_TRUE(lv->borderVisible());
    EXPECT_TRUE(lv->isBorderVisible());
    QSignalSpy spy(lv, &ListView::borderVisibleChanged);
    lv->setBorderVisible(false);
    EXPECT_FALSE(lv->borderVisible());
    EXPECT_FALSE(lv->isBorderVisible());
    EXPECT_EQ(spy.count(), 1);

    // 重复设置不触发信号
    lv->setBorderVisible(false);
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ListViewTest, HeaderTextCreatesAndRemovesVisibleLabel)
{
    ListView view;
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.show();
    EXPECT_TRUE(view.headerText().isEmpty());
    QSignalSpy changes(&view, &ListView::headerTextChanged);
    view.setHeaderText("Header");
    auto* label = qobject_cast<QLabel*>(view.header());
    ASSERT_NE(label, nullptr);
    EXPECT_TRUE(label->isVisible());
    EXPECT_EQ(label->text(), view.headerText());
    EXPECT_EQ(view.headerText(), "Header");
    EXPECT_EQ(changes.count(), 1);
    view.setFlow(QListView::LeftToRight);
    EXPECT_TRUE(label->isVisible());
    view.setHeaderText("Header");
    EXPECT_EQ(changes.count(), 1);
    view.setHeaderText({});
    EXPECT_EQ(view.header(), nullptr);
    EXPECT_EQ(changes.count(), 2);
}

TEST_F(ListViewTest, SetPlaceholderText)
{
    ListView* lv = new ListView(window);
    EXPECT_TRUE(lv->placeholderText().isEmpty());
    QSignalSpy spy(lv, &ListView::placeholderTextChanged);
    lv->setPlaceholderText("No items");
    EXPECT_EQ(lv->placeholderText(), "No items");
    EXPECT_EQ(spy.count(), 1);

    lv->setPlaceholderText("No items");
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ListViewTest, SetCustomHeader)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    ListView* lv = new ListView(window);
    lv->setGeometry(10, 10, 300, 200);

    // Default: no header
    EXPECT_EQ(lv->header(), nullptr);

    // Set custom widget as header
    QSignalSpy spy(lv, &ListView::headerChanged);
    auto* custom = new QWidget;
    custom->setFixedHeight(40);
    lv->setHeader(custom);
    EXPECT_EQ(lv->header(), custom);
    EXPECT_EQ(spy.count(), 1);
    EXPECT_EQ(custom->parentWidget(), lv);

    // Replace with nullptr → removes header
    lv->setHeader(nullptr);
    EXPECT_EQ(lv->header(), nullptr);
    EXPECT_EQ(spy.count(), 2);
}

TEST_F(ListViewTest, SetCustomFooter)
{
    ListView* lv = new ListView(window);

    EXPECT_EQ(lv->footer(), nullptr);

    QSignalSpy spy(lv, &ListView::footerChanged);
    auto* custom = new QWidget;
    custom->setFixedHeight(30);
    lv->setFooter(custom);
    EXPECT_EQ(lv->footer(), custom);
    EXPECT_EQ(spy.count(), 1);
    EXPECT_EQ(custom->parentWidget(), lv);
}

TEST_F(ListViewTest, SetHeaderReplacesTextHeader)
{
    ListView* lv = new ListView(window);
    lv->setHeaderText("Text Header");
    EXPECT_NE(lv->header(), nullptr);

    // Replace text-created header with custom widget
    auto* custom = new QWidget;
    custom->setFixedHeight(40);
    lv->setHeader(custom);
    EXPECT_EQ(lv->header(), custom);
    // headerText still holds old value but internal label is gone
}

// ── Flow 属性 ─────────────────────────────────────────────────────────────────

TEST_F(ListViewTest, FlowChangesOnlyOnTransitions)
{
    ListView view(window);
    EXPECT_EQ(view.flow(), QListView::TopToBottom);
    QSignalSpy spy(&view, &ListView::flowChanged);
    int expectedSignals = 0;
    for (const auto flow :
        {QListView::TopToBottom, QListView::LeftToRight, QListView::LeftToRight, QListView::TopToBottom}) {
        SCOPED_TRACE(static_cast<int>(flow));
        expectedSignals += view.flow() != flow;
        view.setFlow(flow);
        EXPECT_EQ(view.flow(), flow);
        EXPECT_EQ(spy.count(), expectedSignals);
    }
}

TEST_F(ListViewTest, FlowChangesSwitchVisibleScrollBars)
{
    ListView view;
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.resize(110, 65);
    attachStringListModel(&view, {"AAAA", "BBBB", "CCCC", "DDDD", "EEEE", "FFFF"});
    auto* horizontal = view.horizontalFluentScrollBar();
    auto* vertical = view.verticalFluentScrollBar();
    ASSERT_NE(horizontal, nullptr);
    ASSERT_NE(vertical, nullptr);
    view.show();
    for (const auto flow : {QListView::TopToBottom, QListView::LeftToRight, QListView::TopToBottom}) {
        SCOPED_TRACE(static_cast<int>(flow));
        view.setFlow(flow);
        const bool across = flow == QListView::LeftToRight;
        ASSERT_TRUE(QTest::qWaitFor([&] {
            return horizontal->isVisible() == across && vertical->isVisible() != across;
        }));
        auto* active = across ? view.horizontalScrollBar() : view.verticalScrollBar();
        EXPECT_GT(active->maximum(), active->minimum());
    }
}

TEST_F(ListViewTest, BackgroundVisibleProperty)
{
    ListView* lv = new ListView(window);
    EXPECT_TRUE(lv->backgroundVisible());
    EXPECT_TRUE(lv->isBackgroundVisible());
    QSignalSpy spy(lv, &ListView::backgroundVisibleChanged);
    lv->setBackgroundVisible(false);
    EXPECT_FALSE(lv->backgroundVisible());
    EXPECT_FALSE(lv->isBackgroundVisible());
    EXPECT_EQ(spy.count(), 1);
    lv->setBackgroundVisible(false);
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ListViewTest, CornersUsePaintedSurfaceThroughTransparentLayoutContainers)
{
    const auto previousTheme = FluentElement::currentTheme();
    for (const auto theme : {FluentElement::Light, FluentElement::Dark}) {
        FluentElement::setTheme(theme);
        // This case owns its surfaces; the fixture's blanket stylesheet would
        // replace the explicitly supplied Qt parent palette during polish.
        window->setStyleSheet(QString());
        fluent::layout::Card surface(window);
        surface.setGeometry(10, 10, 300, 200);
        QWidget pane(&surface);
        pane.setGeometry(surface.rect());
        QPalette stale = pane.palette();
        stale.setColor(QPalette::Window, QColor("#ececec"));
        pane.setPalette(stale);
        ListView list(&pane);
        list.setGeometry(10, 10, 280, 180);
        list.setBorderVisible(false);
        showWindowAndProcess(window);
        const auto checkCorners = [&](const QColor& expected) {
            const QImage image = renderViewport(list.viewport());
            SCOPED_TRACE(QStringLiteral("theme=%1 fill=%2 expected=%3 actual=%4")
                    .arg(theme)
                    .arg(pane.autoFillBackground())
                    .arg(expected.name())
                    .arg(image.pixelColor(0, 0).name())
                    .toStdString());
            for (const QPoint corner : {QPoint(0, 0), QPoint(image.width() - 1, 0), QPoint(0, image.height() - 1),
                     QPoint(image.width() - 1, image.height() - 1)})
                EXPECT_TRUE(isNearColor(image.pixelColor(corner), expected));
        };
        checkCorners(surface.themeColors().bgLayer);
        surface.setAppearance(fluent::layout::Card::LayerAlt);
        checkCorners(surface.themeColors().bgLayerAlt);
        // Explicitly painted Qt parents still own their fill.
        pane.setAutoFillBackground(true);
        checkCorners(stale.color(QPalette::Window));
    }
    FluentElement::setTheme(previousTheme);
}

TEST_F(ListViewTest, CompositedClearHonorsPreserveParentSurface)
{
    window->setAttribute(Qt::WA_TranslucentBackground, true);

    fluent::windowing::BackdropState state;
    state.requestedEffect = fluent::windowing::BackdropEffect::Mica;
    state.effectiveEffect = fluent::windowing::BackdropEffect::Mica;
    state.backend = fluent::windowing::BackdropBackend::MacVibrancy;
    state.fidelity = fluent::windowing::BackdropFidelity::Native;
    state.surfaceMode = fluent::windowing::BackdropSurfaceMode::CompositedTransparent;
    fluent::windowing::publishWindowBackdropState(window, state);

    auto* lv = new ListView(window);
    EXPECT_TRUE(fluent::collections::detail::shouldClearCompositedViewport(lv));

    lv->setProperty("fluentPreserveParentSurface", true);
    EXPECT_FALSE(fluent::collections::detail::shouldClearCompositedViewport(lv));

    lv->setProperty("fluentPreserveParentSurface", false);
    lv->viewport()->setProperty("fluentPreserveParentSurface", true);
    EXPECT_FALSE(fluent::collections::detail::shouldClearCompositedViewport(lv));

    lv->viewport()->setProperty("fluentPreserveParentSurface", false);
    window->setAttribute(Qt::WA_TranslucentBackground, false);
    EXPECT_FALSE(fluent::collections::detail::shouldClearCompositedViewport(lv));

    window->setAttribute(Qt::WA_TranslucentBackground, true);
    state.surfaceMode = fluent::windowing::BackdropSurfaceMode::PaintedOpaque;
    fluent::windowing::publishWindowBackdropState(window, state);
    EXPECT_FALSE(fluent::collections::detail::shouldClearCompositedViewport(lv));
}

TEST_F(ListViewTest, HorizontalFlowWrapping)
{
    IndicatorListView view;
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.setFlow(QListView::LeftToRight);
    view.setWrapping(true);
    view.resize(200, 200);
    attachStringListModel(&view, {"A", "B", "C", "D", "E", "F", "G", "H"});
    view.show();
    const QRect first = view.exposedVisualRect(0);
    ASSERT_FALSE(first.isEmpty());
    EXPECT_GT(view.exposedVisualRect(1).left(), first.left());
    EXPECT_GT(view.exposedVisualRect(7).top(), first.top());
}

TEST_F(ListViewTest, DefaultDelegateKeepsTextClearOfSelectionIndicator)
{
    auto* lv = new IndicatorListView(window);
    lv->setGeometry(10, 10, 460, 160);
    lv->setSelectedIndicatorAnimationEnabled(false);
    auto* model = new QStringListModel({QStringLiteral("Refine settings panel")}, lv);
    lv->setModel(model);
    lv->setSelectedIndex(0);
    showWindowAndProcess(window);

    const QRectF indicator = lv->selectedIndicatorRect();
    ASSERT_FALSE(indicator.isEmpty());
    const QImage image = renderViewport(lv->viewport());
    ASSERT_FALSE(image.isNull());

    const QRect row = lv->exposedVisualRect(0).intersected(image.rect());
    const QColor textColor = lv->themeColors().textPrimary;
    int firstTextPixelX = -1;
    for (int x = qMax(row.left(), qCeil(indicator.right()) + 1); x <= row.right() && firstTextPixelX < 0; ++x) {
        for (int y = row.top(); y <= row.bottom(); ++y) {
            if (isNearColor(QColor::fromRgba(image.pixel(x, y)), textColor)) {
                firstTextPixelX = x;
                break;
            }
        }
    }

    ASSERT_GE(firstTextPixelX, 0);
    EXPECT_GE(firstTextPixelX - indicator.right(), 6.0)
        << "Default ListView text must not collide with the 3 px selection "
           "indicator";
}

// ── Selected indicator motion ────────────────────────────────────────────────

TEST_F(ListViewTest, SelectedIndicatorVerticalPlacement)
{
    auto* lv = createIndicatorListView(window);
    showWindowAndProcess(window);

    lv->setSelectedIndex(1);
    QApplication::processEvents();

    const QRectF indicator = lv->selectedIndicatorRect();
    const QRectF bg = itemBackgroundRect(lv, 1);
    ASSERT_FALSE(indicator.isEmpty());
    EXPECT_NEAR(indicator.left(), bg.left() + 4.0, 0.75);
    EXPECT_NEAR(indicator.width(), 3.0, 0.75);
    EXPECT_NEAR(indicator.height(), 16.0, 0.75);
    EXPECT_NEAR(indicator.center().y(), bg.center().y(), 0.75);
}

TEST_F(ListViewTest, Contract_SelectedIndicatorPaintsAccentInLightAndDark)
{
    const FluentElement::Theme themes[]{FluentElement::Light, FluentElement::Dark};
    for (const auto theme : themes) {
        FluentElement::setTheme(theme);
        auto* listView = createIndicatorListView(window);
        listView->setSelectedIndex(1);
        showWindowAndProcess(window);

        const QRect indicatorRect = listView->selectedIndicatorRect().toAlignedRect().adjusted(-1, -1, 1, 1);
        const QImage image = renderViewport(listView->viewport());
        ASSERT_FALSE(image.isNull()) << "theme=" << theme;

        bool foundAccent = false;
        const QRect bounded = indicatorRect.intersected(image.rect());
        for (int y = bounded.top(); y <= bounded.bottom() && !foundAccent; ++y) {
            for (int x = bounded.left(); x <= bounded.right(); ++x) {
                if (isNearColor(QColor::fromRgba(image.pixel(x, y)), listView->themeColors().accentDefault)) {
                    foundAccent = true;
                    break;
                }
            }
        }
        EXPECT_TRUE(foundAccent) << "theme=" << theme;
        delete listView;
    }

    ThemeRegistry::instance().resetToDefaults();
    FluentElement::setTheme(FluentElement::Light);
}

TEST_F(ListViewTest, Contract_SelectionIndicatorVisibilityKeepsSelection)
{
    auto* listView = createIndicatorListView(window);
    listView->setSelectedIndicatorAnimationEnabled(false);
    listView->setSelectedIndex(1);
    showWindowAndProcess(window);

    EXPECT_TRUE(listView->selectionIndicatorVisible());
    ASSERT_FALSE(listView->selectedIndicatorRect().isEmpty());
    QSignalSpy visibleSpy(listView, &ListView::selectionIndicatorVisibleChanged);

    listView->setSelectionIndicatorVisible(false);
    QApplication::processEvents();

    EXPECT_FALSE(listView->selectionIndicatorVisible());
    EXPECT_TRUE(listView->selectedIndicatorRect().isEmpty());
    EXPECT_EQ(listView->selectedIndex(), 1);
    EXPECT_EQ(visibleSpy.count(), 1);

    listView->setSelectionIndicatorVisible(false);
    EXPECT_EQ(visibleSpy.count(), 1);
}

TEST_F(ListViewTest, SelectedIndicatorHorizontalPlacement)
{
    auto* lv = createIndicatorListView(window, QListView::LeftToRight);
    showWindowAndProcess(window);

    lv->setSelectedIndex(2);
    QApplication::processEvents();

    const QRectF indicator = lv->selectedIndicatorRect();
    const QRectF bg = itemBackgroundRect(lv, 2);
    ASSERT_FALSE(indicator.isEmpty());
    EXPECT_NEAR(indicator.height(), 3.0, 0.75);
    EXPECT_GE(indicator.width(), 16.0);
    EXPECT_LE(indicator.width(), 24.0);
    EXPECT_NEAR(indicator.center().x(), bg.center().x(), 0.75);
    EXPECT_NEAR(indicator.bottom(), bg.bottom() - 4.0, 0.75);
}

TEST_F(ListViewTest, SelectedIndicatorVerticalDirectionAwareGeometry)
{
    auto* lv = createIndicatorListView(window);
    showWindowAndProcess(window);

    lv->setSelectedIndex(1);
    const QRectF downPrevious = lv->selectedIndicatorRect();
    lv->setSelectedIndex(4);
    const QRectF downTarget = lv->selectedIndicatorRect();
    const QRectF downMid = lv->selectedIndicatorRect(0.5);

    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::Down);
    EXPECT_LT(downMid.top(), downTarget.top());
    EXPECT_GT(downMid.bottom(), downPrevious.bottom());
    EXPECT_GT(downMid.height(), downTarget.height());

    lv->setSelectedIndex(4);
    const QRectF upPrevious = lv->selectedIndicatorRect();
    lv->setSelectedIndex(1);
    const QRectF upTarget = lv->selectedIndicatorRect();
    const QRectF upMid = lv->selectedIndicatorRect(0.5);

    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::Up);
    EXPECT_LT(upMid.top(), upPrevious.top());
    EXPECT_GT(upMid.bottom(), upTarget.bottom());
    EXPECT_GT(upMid.height(), upTarget.height());
}

TEST_F(ListViewTest, SelectedIndicatorHorizontalDirectionAwareGeometry)
{
    auto* lv = createIndicatorListView(window, QListView::LeftToRight);
    showWindowAndProcess(window);

    lv->setSelectedIndex(0);
    const QRectF rightPrevious = lv->selectedIndicatorRect();
    lv->setSelectedIndex(3);
    const QRectF rightTarget = lv->selectedIndicatorRect();
    const QRectF rightMid = lv->selectedIndicatorRect(0.5);

    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::Right);
    EXPECT_LT(rightMid.left(), rightTarget.left());
    EXPECT_GT(rightMid.right(), rightPrevious.right());
    EXPECT_GT(rightMid.width(), rightTarget.width());

    lv->setSelectedIndex(3);
    const QRectF leftPrevious = lv->selectedIndicatorRect();
    lv->setSelectedIndex(0);
    const QRectF leftTarget = lv->selectedIndicatorRect();
    const QRectF leftMid = lv->selectedIndicatorRect(0.5);

    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::Left);
    EXPECT_LT(leftMid.left(), leftPrevious.left());
    EXPECT_GT(leftMid.right(), leftTarget.right());
    EXPECT_GT(leftMid.width(), leftTarget.width());
}

TEST_F(ListViewTest, SelectedIndicatorTracksSelectionSources)
{
    auto* lv = createIndicatorListView(window);
    showWindowAndProcess(window);

    auto expectIndicatorOnRow = [lv](int row) {
        const QRectF indicator = lv->selectedIndicatorRect();
        const QRectF bg = itemBackgroundRect(lv, row);
        ASSERT_FALSE(indicator.isEmpty());
        EXPECT_NEAR(indicator.center().y(), bg.center().y(), 0.75);
    };

    lv->setSelectedIndex(1);
    expectIndicatorOnRow(1);

    const QModelIndex directIndex = lv->model()->index(4, 0);
    lv->selectionModel()->select(directIndex, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedIndex(), 4);
    expectIndicatorOnRow(4);

    lv->setSelectedIndex(1);
    lv->setFocus();
    QTest::keyClick(lv, Qt::Key_Down);
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedIndex(), 2);
    expectIndicatorOnRow(2);

    const QPoint clickPos = lv->exposedVisualRect(3).center();
    QTest::mouseClick(lv->viewport(), Qt::LeftButton, Qt::NoModifier, clickPos);
    QApplication::processEvents();
    EXPECT_EQ(lv->selectedIndex(), 3);
    expectIndicatorOnRow(3);
}

TEST_F(ListViewTest, MultiSelectionUsesPerItemRevealIndicators)
{
    auto* lv = createIndicatorListView(window);
    lv->setSelectionMode(SelectionMode::Multiple);
    showWindowAndProcess(window);

    const QModelIndex row1 = lv->model()->index(1, 0);
    const QModelIndex row3 = lv->model()->index(3, 0);
    lv->selectionModel()->select(row1, QItemSelectionModel::Select | QItemSelectionModel::Rows);
    lv->selectionModel()->select(row3, QItemSelectionModel::Select | QItemSelectionModel::Rows);
    QApplication::processEvents();

    EXPECT_TRUE(lv->selectedIndicatorRect().isEmpty());
    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::None);
    EXPECT_FALSE(lv->selectedIndicatorRectForRow(1).isEmpty());
    EXPECT_FALSE(lv->selectedIndicatorRectForRow(3).isEmpty());
    EXPECT_TRUE(lv->selectedIndicatorRectForRow(2).isEmpty());

    const QRectF full = lv->selectedIndicatorRectForRow(1, 1.0);
    const QRectF revealStart = lv->selectedIndicatorRectForRow(1, 0.0);
    ASSERT_FALSE(full.isEmpty());
    ASSERT_FALSE(revealStart.isEmpty());
    EXPECT_NEAR(revealStart.height(), full.height() * 0.35, 0.75);
    EXPECT_NEAR(revealStart.center().y(), full.center().y(), 0.75);

    lv->selectionModel()->setCurrentIndex(lv->model()->index(4, 0), QItemSelectionModel::NoUpdate);
    QApplication::processEvents();
    EXPECT_TRUE(lv->selectedIndicatorRect().isEmpty());
    EXPECT_FALSE(lv->selectedIndicatorRectForRow(1).isEmpty());
    EXPECT_FALSE(lv->selectedIndicatorRectForRow(3).isEmpty());
}

TEST_F(ListViewTest, Contract_SelectAllOnlyAnimatesVisibleRowsAndKeepsOffscreenSelection)
{
    const int count = 10000;
    CountingListModel model;
    ASSERT_TRUE(model.insertRows(0, count));
    IndicatorListView view;
    view.resize(380, 230);
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.setModel(&model);
    attachFluentDelegate(&view);
    view.setSelectionMode(SelectionMode::Multiple);
    view.setSelectionIndicatorVisible(true);
    view.setSelectedIndicatorAnimationEnabled(true);
    view.show();
    QApplication::processEvents();
    const int before = view.findChildren<QVariantAnimation*>().size();
    view.selectAll();
    EXPECT_LE(view.findChildren<QVariantAnimation*>().size() - before, 12);
    EXPECT_TRUE(view.selectionModel()->isSelected(model.index(count - 1)));
    view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum());
    QApplication::processEvents();
    model.queries = 0;
    const auto image = renderViewport(view.viewport());
    EXPECT_LT(model.queries, 500);
    const auto last = view.selectedIndicatorRectForRow(count - 1);
    ASSERT_FALSE(last.isEmpty());
    EXPECT_TRUE(isNearColor(image.pixelColor(last.center().toPoint()), view.themeColors().accentDefault));
    view.clearSelection();
    EXPECT_TRUE(view.selectedIndicatorRectForRow(count - 1).isEmpty());
}

TEST_F(ListViewTest, HorizontalMultiSelectionUsesBottomRevealIndicators)
{
    auto* lv = createIndicatorListView(window, QListView::LeftToRight);
    lv->setSelectionMode(SelectionMode::Multiple);
    showWindowAndProcess(window);

    lv->selectionModel()->select(lv->model()->index(0, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    lv->selectionModel()->select(lv->model()->index(2, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    QApplication::processEvents();

    EXPECT_EQ(lv->selectedRows(), QList<int>({0, 2}));
    const QRectF full = lv->selectedIndicatorRectForRow(0, 1.0);
    const QRectF revealStart = lv->selectedIndicatorRectForRow(0, 0.0);
    ASSERT_FALSE(full.isEmpty());
    ASSERT_FALSE(revealStart.isEmpty());
    EXPECT_NEAR(full.height(), 3.0, 0.75);
    EXPECT_NEAR(revealStart.width(), full.width() * 0.35, 0.75);
    EXPECT_NEAR(revealStart.center().x(), full.center().x(), 0.75);
    EXPECT_FALSE(lv->selectedIndicatorRectForRow(2).isEmpty());
    EXPECT_TRUE(lv->selectedIndicatorRectForRow(1).isEmpty());
}

TEST_F(ListViewTest, SelectedIndicatorFirstSelectionClearingAndEmptyModel)
{
    auto* lv = createIndicatorListView(window);
    showWindowAndProcess(window);

    EXPECT_TRUE(lv->selectedIndicatorRect().isEmpty());

    lv->setSelectedIndex(2);
    EXPECT_FALSE(lv->selectedIndicatorRect().isEmpty());
    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::None);

    lv->setSelectedIndex(-1);
    EXPECT_TRUE(lv->selectedIndicatorRect().isEmpty());

    clearItems(lv);
    lv->setSelectedIndex(0);
    EXPECT_TRUE(lv->selectedIndicatorRect().isEmpty());
}

TEST_F(ListViewTest, SelectedIndicatorRefreshesOnLayoutAndThemeChanges)
{
    QStringList rows;
    for (int i = 0; i < 30; ++i)
        rows << QStringLiteral("Item %1").arg(i);

    auto* lv = createIndicatorListView(window, QListView::TopToBottom, rows);
    lv->resize(360, 180);
    showWindowAndProcess(window);

    lv->setSelectedIndex(5);
    const QRectF beforeResize = lv->selectedIndicatorRect();
    ASSERT_FALSE(beforeResize.isEmpty());

    lv->resize(420, 220);
    QApplication::processEvents();
    const QRectF afterResize = lv->selectedIndicatorRect();
    EXPECT_FALSE(afterResize.isEmpty());
    EXPECT_NEAR(afterResize.left(), beforeResize.left(), 0.75);

    if (lv->verticalScrollBar()->maximum() > 0) {
        lv->verticalScrollBar()->setValue(
            qMin(lv->verticalScrollBar()->maximum(), lv->verticalScrollBar()->value() + 6));
        QApplication::processEvents();
        EXPECT_FALSE(lv->selectedIndicatorRect().isEmpty());
    }

    lv->setSelectedIndex(1);
    QApplication::processEvents();
    lv->setFlow(QListView::LeftToRight);
    QApplication::processEvents();
    const QRectF horizontalRect = lv->selectedIndicatorRect();
    ASSERT_FALSE(horizontalRect.isEmpty());
    EXPECT_NEAR(horizontalRect.height(), 3.0, 0.75);
    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::None);

    const auto previousTheme = fluent::FluentElement::currentTheme();
    fluent::FluentElement::setTheme(
        previousTheme == fluent::FluentElement::Light ? fluent::FluentElement::Dark : fluent::FluentElement::Light);
    QApplication::processEvents();
    EXPECT_FALSE(lv->selectedIndicatorRect().isEmpty());
    fluent::FluentElement::setTheme(previousTheme);
    QApplication::processEvents();
}

TEST_F(ListViewTest, SelectedIndicatorSettlesAfterDragReorder)
{
    auto* lv = new IndicatorListView(window);
    lv->setGeometry(10, 10, 320, 220);
    lv->setCanReorderItems(true);
    lv->setSelectedIndicatorAnimationEnabled(false);

    auto* stdModel = new QStandardItemModel(lv);
    for (const QString& text :
        {QStringLiteral("High"), QStringLiteral("Medium"), QStringLiteral("Low"), QStringLiteral("None")}) {
        stdModel->appendRow(new QStandardItem(text));
    }
    lv->setModel(stdModel);
    attachFluentDelegate(lv);
    showWindowAndProcess(window);

    lv->setSelectedIndex(0);
    ASSERT_FALSE(lv->selectedIndicatorRect().isEmpty());

    const QPoint startPos = lv->exposedVisualRect(0).center();
    const QPoint dropPos = lv->exposedVisualRect(2).center() + QPoint(0, 8);
    QTest::mousePress(lv->viewport(), Qt::LeftButton, Qt::NoModifier, startPos);
    QTest::mouseMove(lv->viewport(), dropPos, QApplication::startDragDistance() + 2);
    QTest::mouseRelease(lv->viewport(), Qt::LeftButton, Qt::NoModifier, dropPos);
    QApplication::processEvents();

    EXPECT_FALSE(lv->selectedIndicatorRect().isEmpty());
    EXPECT_EQ(lv->selectedIndicatorMotionDirection(), ListView::IndicatorMotionDirection::None);
}

// ── Footer tests ──────────────────────────────────────────────────────────────

TEST_F(ListViewTest, FooterTextCreatesAndRemovesVisibleLabel)
{
    ListView view;
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.show();
    EXPECT_TRUE(view.footerText().isEmpty());
    QSignalSpy changes(&view, &ListView::footerTextChanged);
    view.setFooterText("Footer");
    auto* label = qobject_cast<QLabel*>(view.footer());
    ASSERT_NE(label, nullptr);
    EXPECT_TRUE(label->isVisible());
    EXPECT_EQ(label->text(), view.footerText());
    EXPECT_EQ(view.footerText(), "Footer");
    EXPECT_EQ(changes.count(), 1);
    view.setFooterText("Footer");
    EXPECT_EQ(changes.count(), 1);
    view.setFooterText({});
    EXPECT_EQ(view.footer(), nullptr);
    EXPECT_EQ(changes.count(), 2);
}

// ── Drag reorder tests ────────────────────────────────────────────────────────

TEST_F(ListViewTest, Contract_TailDragDoesNotScanEveryRow)
{
    CountingListModel model;
    ASSERT_TRUE(model.insertRows(0, 10000));
    model.setData(model.index(9998), "Dragged", Qt::EditRole);
    IndicatorListView view;
    view.resize(400, 275);
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.setModel(&model);
    attachFluentDelegate(&view);
    view.setCanReorderItems(true);
    view.show();
    QApplication::processEvents();
    view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum());
    const auto start = view.exposedVisualRect(9998).center();
    const auto end = view.exposedVisualRect(9996).center() - QPoint(0, 4);
    ASSERT_EQ(view.indexAt(start), model.index(9998));
    ASSERT_EQ(view.indexAt(end), model.index(9996));
    auto* target = view.viewport();
    QTest::mousePress(target, Qt::LeftButton, Qt::NoModifier, start);
    model.queries = 0;
    FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, target, end, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target, &move);
    EXPECT_LT(model.queries, 200);
    QTest::mouseRelease(target, Qt::LeftButton, Qt::NoModifier, end);
    EXPECT_EQ(model.index(9996).data().toString(), "Dragged");
}

TEST_F(ListViewTest, CanReorderItemsChangesOnlyOnTransitions)
{
    ListView view;
    EXPECT_FALSE(view.canReorderItems());
    QSignalSpy spy(&view, &ListView::canReorderItemsChanged);
    int expectedSignals = 0;
    for (const bool enabled : {true, true, false, false}) {
        SCOPED_TRACE(enabled);
        expectedSignals += view.canReorderItems() != enabled;
        view.setCanReorderItems(enabled);
        EXPECT_EQ(view.canReorderItems(), enabled);
        EXPECT_EQ(spy.count(), expectedSignals);
    }
}

// ── Section tests ─────────────────────────────────────────────────────────────

TEST_F(ListViewTest, SetSectionEnabled)
{
    ListView* lv = new ListView(window);
    EXPECT_FALSE(lv->sectionEnabled());
    QSignalSpy spy(lv, &ListView::sectionEnabledChanged);
    lv->setSectionEnabled(true);
    EXPECT_TRUE(lv->sectionEnabled());
    EXPECT_EQ(spy.count(), 1);

    lv->setSectionEnabled(true);
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ListViewTest, SetSectionKeyFunction)
{
    window->setAttribute(Qt::WA_DontShowOnScreen, true);
    ListView* lv = new ListView(window);
    lv->setGeometry(10, 10, 300, 300);
    attachStringListModel(lv, {"Apple", "Avocado", "Banana", "Blueberry", "Cherry"});

    lv->setSectionEnabled(true);
    lv->setSectionKeyFunction([lv](int row) -> QString {
        auto idx = lv->model()->index(row, 0);
        return idx.data().toString().left(1); // Group by first letter
    });

    window->show();
    QTest::qWait(50);

    // Just verify it doesn't crash and section is enabled
    EXPECT_TRUE(lv->sectionEnabled());
}

// ── 跨平台 wheelEvent 测试 ─────────────────────────────────────────────────
// 覆盖 PhaseBased / NoPhasePixel / NoPhaseDiscrete 三种事件路径，以及 cluster 节流。

namespace {

class InspectableListView : public ListView {
public:
    using ListView::ListView;
    int exposedVerticalOffset() const { return verticalOffset(); }
};

void prepareWheelLayout(ListView* lv)
{
    lv->window()->setAttribute(Qt::WA_DontShowOnScreen, true);
    lv->window()->show();
    lv->show();
    lv->doItemsLayout();
    QApplication::processEvents();
}

::testing::AssertionResult hasScrollRange(QScrollBar* bar)
{
    if (QTest::qWaitFor([bar] { return bar->maximum() > bar->minimum(); }, 1000))
        return ::testing::AssertionSuccess();
    return ::testing::AssertionFailure()
        << "Expected populated view to scroll after layout; range=" << bar->minimum() << ".." << bar->maximum()
        << ", pageStep=" << bar->pageStep();
}

ListView* makeScrollableListView(QWidget* parent, int rowCount = 100)
{
    auto* lv = new ListView(parent);
    lv->setGeometry(10, 10, 300, 200);
    QStringList items;
    items.reserve(rowCount);
    for (int i = 0; i < rowCount; ++i)
        items << QStringLiteral("Item %1").arg(i);
    attachStringListModel(lv, items);
    prepareWheelLayout(lv);
    return lv;
}

InspectableListView* makeInspectableScrollableListView(QWidget* parent, int rowCount = 100)
{
    auto* lv = new InspectableListView(parent);
    lv->setGeometry(10, 10, 300, 200);
    QStringList items;
    items.reserve(rowCount);
    for (int i = 0; i < rowCount; ++i)
        items << QStringLiteral("Item %1").arg(i);
    attachStringListModel(lv, items);
    prepareWheelLayout(lv);
    return lv;
}

ListView* makeHorizontalScrollableListView(QWidget* parent, int rowCount = 40)
{
    auto* lv = new ListView(parent);
    lv->setGeometry(10, 10, 180, 100);
    lv->setFlow(QListView::LeftToRight);
    lv->setWrapping(false);

    QStringList items;
    items.reserve(rowCount);
    for (int i = 0; i < rowCount; ++i)
        items << QStringLiteral("Wide Item %1").arg(i);
    attachStringListModel(lv, items);

    prepareWheelLayout(lv);
    return lv;
}

void scrollToBottom(ListView* lv)
{
    lv->verticalScrollBar()->setValue(lv->verticalScrollBar()->maximum());
    QTest::qWait(10);
}

QWheelEvent makeWheelEvent(QWidget* target, QPoint pixelDelta, QPoint angleDelta, Qt::ScrollPhase phase)
{
    const QPointF pos = target->rect().center();
    const QPointF globalPos = target->mapToGlobal(pos.toPoint());
    return QWheelEvent(pos, globalPos, pixelDelta, angleDelta, Qt::NoButton, Qt::NoModifier, phase, false);
}

void sendWheel(QWidget* target, QPoint pixelDelta, QPoint angleDelta, Qt::ScrollPhase phase)
{
    QWheelEvent ev = makeWheelEvent(target, pixelDelta, angleDelta, phase);
    QApplication::sendEvent(target, &ev);
}

} // namespace

// 5.4 鼠标滚轮单次离散事件 → 正常滚动
TEST_F(ListViewTest, MouseWheelDiscreteScroll)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    const int before = lv->verticalScrollBar()->value();

    // 单次 ±120 angleDelta，无 pixelDelta，NoScrollPhase（NoPhaseDiscrete）
    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_GT(lv->verticalScrollBar()->value(), before)
        << "Mouse wheel should advance scrollbar via NoPhaseDiscrete path";
    EXPECT_GE(lv->verticalScrollBar()->value() - before, Spacing::ControlHeight::Standard)
        << "A standard mouse wheel notch should move by a usable pixel step";
}

TEST_F(ListViewTest, MouseWheelHalfTickStillScrolls)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    const int before = lv->verticalScrollBar()->value();

    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -60), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_GT(lv->verticalScrollBar()->value(), before)
        << "High-resolution Windows wheel/touchpad fallback ticks should not "
           "feel inert";
}

TEST_F(ListViewTest, ScrollChainingPropertyControlsBoundaryWheel)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int maxValue = lv->verticalScrollBar()->maximum();
    EXPECT_FALSE(lv->isScrollChainingEnabled());

    QSignalSpy spy(lv, &ListView::scrollChainingEnabledChanged);
    lv->setScrollChainingEnabled(true);
    EXPECT_TRUE(lv->isScrollChainingEnabled());
    EXPECT_EQ(spy.count(), 1);
    lv->setScrollChainingEnabled(true);
    EXPECT_EQ(spy.count(), 1);

    QWheelEvent chainedWheel = makeWheelEvent(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    chainedWheel.setAccepted(false);
    QApplication::sendEvent(lv->viewport(), &chainedWheel);
    QTest::qWait(20);
    EXPECT_FALSE(chainedWheel.isAccepted());
    EXPECT_EQ(lv->verticalScrollBar()->value(), maxValue);

    lv->setScrollChainingEnabled(false);
    QWheelEvent containedWheel = makeWheelEvent(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    containedWheel.setAccepted(false);
    QApplication::sendEvent(lv->viewport(), &containedWheel);
    QTest::qWait(20);
    EXPECT_TRUE(containedWheel.isAccepted());
}

TEST_F(ListViewTest, WheelPassesThroughWhenContentFits)
{
    auto* lv = makeScrollableListView(window, 2);
    ASSERT_EQ(lv->verticalScrollBar()->maximum(), lv->verticalScrollBar()->minimum());

    QWheelEvent wheel = makeWheelEvent(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    wheel.setAccepted(false);
    QApplication::sendEvent(lv->viewport(), &wheel);
    QTest::qWait(20);

    EXPECT_FALSE(wheel.isAccepted());
}

// 5.3 Windows 触控板 cluster 高频序列 → 滚动平滑
TEST_F(ListViewTest, WindowsTouchpadClusterScroll)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    const int before = lv->verticalScrollBar()->value();

    // 5 个连续 ±120 事件，间隔 20ms < kClusterGapMs(120)
    for (int i = 0; i < 5; ++i) {
        sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
        QTest::qWait(20);
    }

    EXPECT_GT(lv->verticalScrollBar()->value(), before) << "Windows touchpad cluster should scroll smoothly";
}

// 5.2 Mac RDP → Windows 单次轻拨：5 个小角度事件，30ms 间隔 → 边界不反复 flap
TEST_F(ListViewTest, RdpHighFreqNoBounceFlap)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int sbVal = lv->verticalScrollBar()->value();
    EXPECT_EQ(sbVal, lv->verticalScrollBar()->maximum()) << "Pre-condition: scrolled to bottom";

    // 模拟 Mac RDP 单次轻拨：5 个小 angleDelta（±60，scrollPx ≈ 60/120*20 = 10），30ms 间隔
    // 同向越界尾部可触发一次短回弹，但不能反复叠加或污染滚动条。
    for (int i = 0; i < 5; ++i) {
        sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -60), Qt::NoScrollPhase);
        QTest::qWait(30);
    }
    QTest::qWait(50);

    // 要点：bounce 不应被反复触发；滚动条保持在边界且后续反向输入仍可恢复。
    EXPECT_EQ(lv->verticalScrollBar()->value(), sbVal) << "Scrollbar should stay pinned at boundary";
}

TEST_F(ListViewTest, NoPhaseDiscreteBoundaryTailStartsBounceAndSettles)
{
    auto* lv = makeInspectableScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int beforeOffset = lv->exposedVerticalOffset();

    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_GT(lv->exposedVerticalOffset(), beforeOffset)
        << "Windows NoPhaseDiscrete boundary input should still show a bounded "
           "bounce";

    QTest::qWait(500);

    EXPECT_EQ(lv->exposedVerticalOffset(), beforeOffset)
        << "The one-shot boundary bounce should settle back to the native offset";
}

TEST_F(ListViewTest, NoPhaseDiscreteBoundaryTailDoesNotExtendActiveBounce)
{
    auto* lv = makeInspectableScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int beforeOffset = lv->exposedVerticalOffset();

    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    const int firstDelta = lv->exposedVerticalOffset() - beforeOffset;
    ASSERT_GT(firstDelta, 0)
        << "Pre-condition: boundary input should create "
           "visible overscroll feedback";

    for (int i = 0; i < 4; ++i) {
        sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
        QTest::qWait(5);
    }

    const int tailDelta = lv->exposedVerticalOffset() - beforeOffset;
    EXPECT_LE(tailDelta, firstDelta)
        << "Same-direction boundary tails should "
           "not extend or restart the active bounce";

    QTest::qWait(400);
    EXPECT_EQ(lv->exposedVerticalOffset(), beforeOffset)
        << "The original bounce should settle without being prolonged by tail "
           "events";
}

TEST_F(ListViewTest, NoPhaseDiscreteBoundaryTailAllowsReverseRecovery)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int maxValue = lv->verticalScrollBar()->maximum();

    for (int i = 0; i < 4; ++i) {
        sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -60), Qt::NoScrollPhase);
        QTest::qWait(30);
    }

    EXPECT_EQ(lv->verticalScrollBar()->value(), maxValue)
        << "Same-direction NoPhaseDiscrete boundary tails should be consumed at "
           "the edge";

    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, 120), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_LT(lv->verticalScrollBar()->value(), maxValue)
        << "Reverse NoPhaseDiscrete input should immediately scroll back into "
           "content";
}

TEST_F(ListViewTest, RdpClusterReachingBoundaryRecoversOnReverseTick)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    const int maxValue = lv->verticalScrollBar()->maximum();
    lv->verticalScrollBar()->setValue(qMax(lv->verticalScrollBar()->minimum(), maxValue - 1));
    QTest::qWait(10);

    for (int i = 0; i < 4; ++i) {
        sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
        QTest::qWait(20);
    }
    EXPECT_EQ(lv->verticalScrollBar()->value(), maxValue)
        << "High-frequency NoPhaseDiscrete cluster should pin at the bottom "
           "boundary";

    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, 120), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_LT(lv->verticalScrollBar()->value(), maxValue)
        << "A reverse tick after the boundary cluster should not be swallowed by "
           "stale state";
}

// 5.5 bounce 期间 NoPhase 事件被吞
TEST_F(ListViewTest, BounceConsumesNoPhaseEvents)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);

    // 触发 overscroll：直接发起 NoPhasePixel 事件（pixelDelta 非零），向下越界
    sendWheel(lv->viewport(), QPoint(0, -50), QPoint(0, -120), Qt::NoScrollPhase);
    QTest::qWait(20);
    // 触发 bounce-back（150ms timer）
    QTest::qWait(180);

    // bounce 动画应该正在运行；注入 NoPhaseDiscrete 事件应被吞掉
    const int sbVal = lv->verticalScrollBar()->value();
    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_EQ(lv->verticalScrollBar()->value(), sbVal)
        << "Scrollbar should not move while bounce is consuming NoPhase events";
}

// 5.7 macOS 触控板（PhaseBased）边界 overscroll 不回归
TEST_F(ListViewTest, MacOsTrackpadOverscrollNoRegression)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);

    // ScrollBegin → ScrollUpdate（向下越界）→ ScrollEnd
    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, 0), Qt::ScrollBegin);
    sendWheel(lv->viewport(), QPoint(0, -40), QPoint(0, 0), Qt::ScrollUpdate);
    QTest::qWait(20);
    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, 0), Qt::ScrollEnd);
    // 等待 bounce 完成
    QTest::qWait(400);

    // 滚动条应仍在底部（bounce 已回弹）
    EXPECT_EQ(lv->verticalScrollBar()->value(), lv->verticalScrollBar()->maximum())
        << "After bounce-back, scrollbar should be at boundary";
}

TEST_F(ListViewTest, PhaseBasedOverscrollSettlesWhenBackendOmitsScrollEnd)
{
    auto* lv = makeInspectableScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int beforeOffset = lv->exposedVerticalOffset();

    sendWheel(lv->viewport(), QPoint(0, -40), QPoint(0, 0), Qt::ScrollUpdate);
    ASSERT_GT(lv->exposedVerticalOffset(), beforeOffset) << "A boundary gesture should expose elastic feedback";

    QTest::qWait(500);
    EXPECT_EQ(lv->exposedVerticalOffset(), beforeOffset)
        << "Missing ScrollEnd must not leave a browser-style gesture stretched";
}

TEST_F(ListViewTest, NoPhasePixelOverscrollSettlesAfterInputBecomesIdle)
{
    auto* lv = makeInspectableScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int beforeOffset = lv->exposedVerticalOffset();

    sendWheel(lv->viewport(), QPoint(0, -40), QPoint(0, -120), Qt::NoScrollPhase);
    ASSERT_GT(lv->exposedVerticalOffset(), beforeOffset)
        << "Pixel-delta input should expose elastic feedback at the boundary";

    QTest::qWait(500);
    EXPECT_EQ(lv->exposedVerticalOffset(), beforeOffset)
        << "NoPhasePixel input must bounce back after the wheel stream goes idle";
}

// 5.1 三类事件分类：NoScrollPhase + pixelDelta != 0 走 NoPhasePixel 路径
TEST_F(ListViewTest, NoPhasePixelDirectScroll)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    const int before = lv->verticalScrollBar()->value();

    // NoScrollPhase + pixelDelta = -50 → 应当直接按像素滚动
    sendWheel(lv->viewport(), QPoint(0, -50), QPoint(0, -120), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_GT(lv->verticalScrollBar()->value(), before) << "NoPhasePixel should scroll using pixelDelta directly";
}

// 5.6 PhaseBased 事件可打断 bounce
TEST_F(ListViewTest, BounceInterruptedByPhaseBased)
{
    auto* lv = makeInspectableScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    scrollToBottom(lv);
    const int restingOffset = lv->exposedVerticalOffset();

    sendWheel(lv->viewport(), QPoint(0, -50), QPoint(0, -120), Qt::NoScrollPhase);
    const int overshotOffset = lv->exposedVerticalOffset();
    ASSERT_GT(overshotOffset, restingOffset);
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            const int offset = lv->exposedVerticalOffset();
            return offset > restingOffset && offset < overshotOffset;
        },
        1000))
        << "The idle wheel stream must start bouncing back before interruption";

    // A single reverse input clears the elastic offset and preserves its remaining travel.
    sendWheel(lv->viewport(), QPoint(0, 100), QPoint(0, 0), Qt::ScrollUpdate);
    ASSERT_LT(lv->verticalScrollBar()->value(), lv->verticalScrollBar()->maximum());
    ASSERT_EQ(lv->exposedVerticalOffset(), lv->verticalScrollBar()->value());

    sendWheel(lv->viewport(), QPoint(0, 30), QPoint(0, 0), Qt::ScrollUpdate);
    EXPECT_LT(lv->verticalScrollBar()->value(), lv->verticalScrollBar()->maximum());
    EXPECT_EQ(lv->exposedVerticalOffset(), lv->verticalScrollBar()->value());
}

TEST_F(ListViewTest, HorizontalNoPhaseDiscreteUsesDominantAxis)
{
    auto* lv = makeHorizontalScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->horizontalScrollBar()));
    const int before = lv->horizontalScrollBar()->value();

    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    QTest::qWait(20);

    EXPECT_GT(lv->horizontalScrollBar()->value(), before)
        << "LeftToRight ListView should scroll horizontally from dominant Y-axis "
           "NoPhaseDiscrete input";
}

TEST_F(ListViewTest, KeyboardSelectionWorksAfterNoPhaseDiscreteWheel)
{
    auto* lv = makeScrollableListView(window);
    ASSERT_TRUE(hasScrollRange(lv->verticalScrollBar()));
    lv->setFocusPolicy(Qt::StrongFocus);
    lv->setSelectedIndex(0);
    lv->setCurrentIndex(lv->model()->index(0, 0));

    sendWheel(lv->viewport(), QPoint(0, 0), QPoint(0, -120), Qt::NoScrollPhase);
    QTest::qWait(20);

    lv->setFocus();
    QTest::keyClick(lv, Qt::Key_Down);
    QTest::qWait(20);

    EXPECT_EQ(lv->selectedIndex(), 1)
        << "Keyboard navigation and selection should remain governed by the "
           "selection model";
}

TEST_F(ListViewTest, Contract_DefaultDelegateTrailingMetadataIsOptInAndUpdates)
{
    ListView view;
    QStandardItemModel model;
    auto* item = new QStandardItem(QStringLiteral("layout-notes.md"));
    item->setData(QStringLiteral("Yesterday"), Qt::UserRole + 12);
    item->setSizeHint(QSize(0, 40));
    model.appendRow(item);
    view.setModel(&model);
    view.resize(320, 100);
    view.show();
    QApplication::processEvents();
    EXPECT_EQ(view.trailingTextRole(), -1);
    const QImage before = view.viewport()->grab().toImage();
    QSignalSpy changed(&view, &ListView::trailingTextRoleChanged);
    view.setTrailingTextRole(Qt::UserRole + 12);
    view.setTrailingTextRole(Qt::UserRole + 12);
    EXPECT_EQ(changed.count(), 1);
    const QImage after = view.viewport()->grab().toImage();
    const QRect trailing(235, 2, 70, 34);
    EXPECT_NE(before.copy(trailing), after.copy(trailing));
    item->setData(QStringLiteral("Today"), Qt::UserRole + 12);
    EXPECT_NE(after.copy(trailing), view.viewport()->grab().toImage().copy(trailing));
    EXPECT_EQ(item->text(), QStringLiteral("layout-notes.md"));
    view.setTrailingTextRole(-5);
    EXPECT_EQ(view.trailingTextRole(), -1);
    EXPECT_EQ(changed.count(), 2);
}

TEST_F(ListViewTest, Contract_InactiveSelectionIndicatorsDoNotExpandLargeSelections)
{
    class Model : public QAbstractListModel {
    public:
        mutable int requests = 0;
        int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 10000; }
        QVariant data(const QModelIndex&, int role) const override
        {
            return role == Qt::DisplayRole ? QVariant("Row") : QVariant();
        }
        Qt::ItemFlags flags(const QModelIndex& index) const override
        {
            ++requests;
            return QAbstractListModel::flags(index);
        }
    } model;
    for (bool visible : {false, true}) {
        fluent::collections::ListView view;
        view.setModel(&model);
        view.setSelectionMode(fluent::collections::SelectionMode::Multiple);
        view.setSelectionIndicatorVisible(visible);
        view.setSelectedIndicatorAnimationEnabled(false);
        model.requests = 0;
        view.selectionModel()->select(QItemSelection(model.index(0, 0), model.index(9999, 0)),
            QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        EXPECT_LT(model.requests, 100);
        EXPECT_TRUE(view.selectionModel()->hasSelection());
    }
}

TEST_F(ListViewTest, OffscreenHeaderAndDisabledPaletteWorkWithoutShow)
{
    fluent::collections::ListView view;
    QStringListModel model({QStringLiteral("One"), QStringLiteral("Two")});
    view.setModel(&model);
    view.setHeaderText(QStringLiteral("Header"));
    view.resize(240, 200);

    EXPECT_FALSE(view.isVisible());
    ASSERT_NE(view.viewport(), nullptr);
    EXPECT_GT(view.viewport()->geometry().top(), 0);
    auto* hdr = view.findChild<QLabel*>(QStringLiteral("fluentListViewHeader"));
    ASSERT_NE(hdr, nullptr);
    EXPECT_GT(hdr->height(), 0);

    QFont customFont = view.font();
    customFont.setPixelSize(29);
    view.setFont(customFont);
    const QString enabledHeaderStyle = hdr->styleSheet();
    EXPECT_EQ(view.palette().color(QPalette::Disabled, QPalette::Text), view.themeColors().textDisabled);
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
        EXPECT_EQ(view.palette().color(group, QPalette::Highlight).alpha(), 0);
    view.setEnabled(false);
    EXPECT_NE(hdr->styleSheet(), enabledHeaderStyle);
    EXPECT_EQ(view.font(), customFont);
    view.setEnabled(true);
    EXPECT_EQ(view.font(), customFont);
    EXPECT_EQ(hdr->styleSheet(), enabledHeaderStyle);
}

TEST_F(ListViewTest, CompactWidthWithDecorationIconCentersIconAndKeepsDisplayText)
{
    QPixmap pm(16, 16);
    pm.fill(QColor(QStringLiteral("#0078d4")));

    auto makeImage = [&pm](const QString& text) {
        fluent::collections::ListView view;
        view.setSelectionIndicatorVisible(false);
        QStandardItemModel model;
        auto* item = new QStandardItem(QIcon(pm), text);
        model.appendRow(item);
        view.setModel(&model);
        view.setIconSize(QSize(16, 16));
        view.resize(48, 48);
        view.show();
        QApplication::processEvents();
        EXPECT_EQ(model.index(0, 0).data(Qt::DisplayRole).toString(), text);
        return view.grab().toImage();
    };

    const QImage homeImg = makeImage(QStringLiteral("Home"));
    const QImage longImg = makeImage(QStringLiteral("Workspace Overview"));
    EXPECT_EQ(homeImg, longImg);
}
