#include <gtest/gtest.h>
#include <QApplication>
#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QSpacerItem>
#include <QTimer>
#include "QtTestEnvironment.h"
#include "components/foundation/QMLPlus.h"
#include "utils/DebugOverlay.h"

using namespace fluent;

class QMLPlusAnchorWidget : public QWidget, public fluent::QMLPlus {
public:
    explicit QMLPlusAnchorWidget(QWidget* parent = nullptr) : QWidget(parent) {}
};

class AnchorLayoutTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window = new QWidget();
        window->setFixedSize(600, 600);
        window->setWindowTitle("AnchorLayout UT Visual Check");
        layout = new AnchorLayout(window);
        window->setLayout(layout);
    }

    void TearDown() override { delete window; }

    QWidget* window;
    AnchorLayout* layout;
};

TEST_F(AnchorLayoutTest, Contract_AnchorsResolveDeterministicallyWithoutVisualSession)
{
    QWidget* child = new QWidget(window);
    child->setFixedSize(80, 40);

    AnchorLayout::Anchors anchors;
    anchors.left = {window, AnchorLayout::Edge::Left, 12};
    anchors.top = {window, AnchorLayout::Edge::Top, 16};
    layout->addAnchoredWidget(child, anchors);

    layout->setGeometry(window->rect());

    EXPECT_EQ(child->geometry(), QRect(12, 16, 80, 40));
}

TEST_F(AnchorLayoutTest, Contract_RightAndBottomEdgesUseExactVisualBoundaries)
{
    QWidget* source = new QWidget(window);
    source->setFixedSize(80, 40);
    AnchorLayout::Anchors sourceAnchors;
    sourceAnchors.left = {window, AnchorLayout::Edge::Left, 12};
    sourceAnchors.top = {window, AnchorLayout::Edge::Top, 16};
    layout->addAnchoredWidget(source, sourceAnchors);

    QWidget* adjacent = new QWidget(window);
    adjacent->setFixedSize(30, 20);
    AnchorLayout::Anchors adjacentAnchors;
    adjacentAnchors.left = {source, AnchorLayout::Edge::Right, 7};
    adjacentAnchors.top = {source, AnchorLayout::Edge::Bottom, 5};
    layout->addAnchoredWidget(adjacent, adjacentAnchors);

    QWidget* trailing = new QWidget(window);
    trailing->setFixedSize(30, 20);
    AnchorLayout::Anchors trailingAnchors;
    trailingAnchors.right = {window, AnchorLayout::Edge::Right, -11};
    trailingAnchors.bottom = {window, AnchorLayout::Edge::Bottom, -13};
    layout->addAnchoredWidget(trailing, trailingAnchors);

    layout->setGeometry(window->rect());

    EXPECT_EQ(adjacent->geometry(), QRect(99, 61, 30, 20));
    EXPECT_EQ(trailing->geometry(), QRect(559, 567, 30, 20));
}

TEST_F(AnchorLayoutTest, Contract_FillOverridesWidgetSizePolicy)
{
    QPushButton* fill = new QPushButton(window);
    ASSERT_EQ(fill->sizePolicy().verticalPolicy(), QSizePolicy::Fixed);

    AnchorLayout::Anchors anchors;
    anchors.fill = true;
    anchors.fillMargins = QMargins(10, 20, 30, 40);
    layout->addAnchoredWidget(fill, anchors);

    layout->setGeometry(window->rect());

    EXPECT_EQ(fill->geometry(), QRect(10, 20, 560, 540));
}

TEST_F(AnchorLayoutTest, Contract_NonWidgetLayoutItemsDoNotCrashGeometryPass)
{
    auto* spacer = new QSpacerItem(20, 10, QSizePolicy::Fixed, QSizePolicy::Fixed);
    layout->addItem(spacer);

    layout->setGeometry(window->rect());

    ASSERT_EQ(layout->count(), 1);
    EXPECT_NE(layout->itemAt(0), nullptr);
    EXPECT_EQ(spacer->geometry(), QRect(0, 0, 20, 10));
}

TEST_F(AnchorLayoutTest, Contract_SizeHintsComeFromAnchoredItemChain)
{
    QWidget* source = new QWidget(window);
    source->setFixedSize(80, 40);
    AnchorLayout::Anchors sourceAnchors;
    sourceAnchors.left = {window, AnchorLayout::Edge::Left, 12};
    sourceAnchors.top = {window, AnchorLayout::Edge::Top, 16};
    layout->addAnchoredWidget(source, sourceAnchors);

    QWidget* adjacent = new QWidget(window);
    adjacent->setFixedSize(30, 20);
    AnchorLayout::Anchors adjacentAnchors;
    adjacentAnchors.left = {source, AnchorLayout::Edge::Right, 7};
    adjacentAnchors.top = {source, AnchorLayout::Edge::Bottom, 5};
    layout->addAnchoredWidget(adjacent, adjacentAnchors);

    EXPECT_EQ(layout->sizeHint(), QSize(129, 81));
    EXPECT_EQ(layout->minimumSize(), QSize(129, 81));
}

TEST_F(AnchorLayoutTest, Contract_SizeHintPreservesNaturalSizeBetweenOpposingAnchors)
{
    QWidget* header = new QWidget(window);
    header->setFixedSize(80, 20);
    AnchorLayout::Anchors headerAnchors;
    headerAnchors.top = {window, AnchorLayout::Edge::Top, 10};
    layout->addAnchoredWidget(header, headerAnchors);

    QWidget* footer = new QWidget(window);
    footer->setFixedSize(80, 30);
    AnchorLayout::Anchors footerAnchors;
    footerAnchors.bottom = {window, AnchorLayout::Edge::Bottom, -10};
    layout->addAnchoredWidget(footer, footerAnchors);

    QWidget* content = new QWidget(window);
    content->setFixedSize(80, 40);
    AnchorLayout::Anchors contentAnchors;
    contentAnchors.top = {header, AnchorLayout::Edge::Bottom, 5};
    contentAnchors.bottom = {footer, AnchorLayout::Edge::Top, -7};
    layout->addAnchoredWidget(content, contentAnchors);

    EXPECT_EQ(layout->sizeHint(), QSize(80, 122));
    EXPECT_EQ(layout->minimumSize(), QSize(80, 122));

    layout->setGeometry(QRect(0, 0, 80, 122));
    EXPECT_EQ(content->geometry(), QRect(0, 35, 80, 40));
}

TEST_F(AnchorLayoutTest, Contract_LongReverseOrderDependencyChainResolvesOnce)
{
    constexpr int itemCount = 8;
    QVector<QWidget*> widgets;
    widgets.reserve(itemCount);
    for (int i = 0; i < itemCount; ++i) {
        QWidget* widget = new QWidget(window);
        widget->setObjectName(QStringLiteral("Chain%1").arg(i));
        widget->setFixedSize(20, 10);
        widgets.append(widget);
    }

    for (int i = itemCount - 1; i >= 0; --i) {
        AnchorLayout::Anchors anchors;
        anchors.left = i == 0
            ? AnchorLayout::Anchor(window, AnchorLayout::Edge::Left, 10)
            : AnchorLayout::Anchor(widgets[i - 1], AnchorLayout::Edge::Right, 3);
        anchors.top = {window, AnchorLayout::Edge::Top, 5};
        layout->addAnchoredWidget(widgets[i], anchors);
    }

    layout->setGeometry(window->rect());

    for (int i = 0; i < itemCount; ++i)
        EXPECT_EQ(widgets[i]->geometry(), QRect(10 + i * 23, 5, 20, 10));
    EXPECT_EQ(layout->sizeHint(), QSize(191, 15));
}

TEST_F(AnchorLayoutTest, Contract_CyclicSiblingAnchorsUseStableFallback)
{
    QWidget* first = new QWidget(window);
    first->setObjectName(QStringLiteral("CycleA"));
    first->setFixedSize(30, 20);
    QWidget* second = new QWidget(window);
    second->setObjectName(QStringLiteral("CycleB"));
    second->setFixedSize(40, 20);

    AnchorLayout::Anchors firstAnchors;
    firstAnchors.left = {second, AnchorLayout::Edge::Right, 5};
    firstAnchors.top = {window, AnchorLayout::Edge::Top, 10};
    AnchorLayout::Anchors secondAnchors;
    secondAnchors.left = {first, AnchorLayout::Edge::Right, 7};
    secondAnchors.top = {window, AnchorLayout::Edge::Top, 40};
    layout->addAnchoredWidget(first, firstAnchors);
    layout->addAnchoredWidget(second, secondAnchors);

    layout->setGeometry(window->rect());
    const QRect firstGeometry = first->geometry();
    const QRect secondGeometry = second->geometry();
    EXPECT_EQ(firstGeometry, QRect(0, 10, 30, 20));
    EXPECT_EQ(secondGeometry, QRect(0, 40, 40, 20));

    layout->setGeometry(QRect(0, 0, 720, 480));
    EXPECT_EQ(first->geometry(), firstGeometry);
    EXPECT_EQ(second->geometry(), secondGeometry);
}

TEST_F(AnchorLayoutTest, Contract_DestroyedAnchorTargetIsSafelyIgnored)
{
    QWidget* unmanagedTarget = new QWidget(window);
    unmanagedTarget->setGeometry(100, 80, 40, 30);
    QWidget* child = new QWidget(window);
    child->setFixedSize(50, 20);

    AnchorLayout::Anchors anchors;
    anchors.left = {unmanagedTarget, AnchorLayout::Edge::Right, 6};
    anchors.top = {window, AnchorLayout::Edge::Top, 12};
    layout->addAnchoredWidget(child, anchors);
    delete unmanagedTarget;

    layout->setGeometry(window->rect());

    EXPECT_EQ(child->geometry(), QRect(0, 12, 50, 20));
}

TEST_F(AnchorLayoutTest, Contract_ManagedAnchorUpdateInvalidatesWithoutParentResize)
{
    auto* child = new QMLPlusAnchorWidget(window);
    child->setFixedSize(80, 40);
    AnchorLayout::Anchors initial;
    initial.left = {window, AnchorLayout::Edge::Left, 12};
    initial.top = {window, AnchorLayout::Edge::Top, 16};
    child->setAnchors(initial);
    layout->addWidget(child);
    layout->setGeometry(window->rect());
    ASSERT_EQ(child->geometry(), QRect(12, 16, 80, 40));
    const QSize parentSize = window->size();

    AnchorLayout::Anchors trailing;
    trailing.right = {window, AnchorLayout::Edge::Right, -11};
    trailing.bottom = {window, AnchorLayout::Edge::Bottom, -13};
    child->setAnchors(trailing);
    layout->activate();

    EXPECT_EQ(window->size(), parentSize);
    EXPECT_EQ(child->geometry(), QRect(509, 547, 80, 40));
    child->resetAnchors();
    layout->activate();
    EXPECT_EQ(child->geometry(), QRect(0, 0, 80, 40));
}

TEST_F(AnchorLayoutTest, Contract_StateAnchorChangesReplaceAndRestoreCompleteAnchorSet)
{
    auto* child = new QMLPlusAnchorWidget(window);
    child->setFixedSize(80, 40);
    AnchorLayout::Anchors initial;
    initial.left = {window, AnchorLayout::Edge::Left, 12};
    initial.top = {window, AnchorLayout::Edge::Top, 16};
    initial.fillMargins = QMargins(1, 2, 3, 4);
    child->setAnchors(initial);
    layout->addWidget(child);
    layout->setGeometry(window->rect());
    const QRect originalGeometry = child->geometry();

    AnchorLayout::Anchors compact;
    compact.horizontalCenter = {window, AnchorLayout::Edge::HCenter, 0};
    compact.bottom = {window, AnchorLayout::Edge::Bottom, -20};
    QMLState state;
    state.name = QStringLiteral("compact");
    state.anchorChanges = {{child, compact}};
    child->addState(state);

    for (int i = 0; i < 3; ++i) {
        SCOPED_TRACE(i);
        child->setState(QStringLiteral("compact"));
        layout->activate();
        EXPECT_EQ(child->geometry(), QRect(260, 540, 80, 40));
        EXPECT_TRUE(child->anchors()->left.target.isNull());
        child->setState(QString());
        layout->activate();
        EXPECT_EQ(child->geometry(), originalGeometry);
        EXPECT_EQ(child->anchors()->left.target.data(), window);
        EXPECT_EQ(child->anchors()->left.offset, 12);
        EXPECT_EQ(child->anchors()->top.offset, 16);
        EXPECT_TRUE(child->anchors()->horizontalCenter.target.isNull());
        EXPECT_EQ(child->anchors()->fillMargins, initial.fillMargins);
    }
}

TEST_F(AnchorLayoutTest, Contract_StateAnchorRestoreSurvivesDestroyedTarget)
{
    QMLPlusAnchorWidget controller;
    auto* child = new QMLPlusAnchorWidget(window);
    child->setFixedSize(80, 40);
    layout->addWidget(child);
    AnchorLayout::Anchors compact;
    compact.left = {window, AnchorLayout::Edge::Left, 30};
    QMLState state;
    state.name = QStringLiteral("compact");
    state.anchorChanges = {{child, compact}};
    controller.addState(state);
    controller.setState(QStringLiteral("compact"));
    delete child;

    controller.setState(QString());
    layout->activate();

    EXPECT_TRUE(controller.state().isEmpty());
    EXPECT_EQ(layout->count(), 0);
}

TEST_F(AnchorLayoutTest, FullScenarioVisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }

    using Edge = AnchorLayout::Edge;

    // 1) 左上：锚定到父控件 (10, 10)
    QPushButton* btn1 = new QPushButton("Top left", window);
    btn1->setFixedSize(100, 100);
    AnchorLayout::Anchors a1;
    a1.left = {window, Edge::Left, 10};
    a1.top = {window, Edge::Top, 10};
    layout->addAnchoredWidget(btn1, a1);
    new DebugOverlay(btn1, Qt::red, window);

    // 2) btn2 放在 btn1 右侧 (+20)
    QPushButton* btn2 = new QPushButton("Right +20", window);
    btn2->setFixedSize(100, 100);
    AnchorLayout::Anchors a2;
    a2.left = {btn1, Edge::Right, 20};
    a2.top = {window, Edge::Top, 10};
    layout->addAnchoredWidget(btn2, a2);
    new DebugOverlay(btn2, Qt::blue, window);

    // 3) 全居中 (250, 250)
    QPushButton* btn3 = new QPushButton("Centered", window);
    btn3->setFixedSize(100, 100);
    AnchorLayout::Anchors a3;
    a3.horizontalCenter = {window, Edge::HCenter, 0};
    a3.verticalCenter = {window, Edge::VCenter, 0};
    layout->addAnchoredWidget(btn3, a3);
    new DebugOverlay(btn3, Qt::magenta, window);

    // 4) 仅水平居中 (位于底部 -20)
    QPushButton* btn6 = new QPushButton("Center X", window);
    btn6->setFixedSize(120, 40);
    AnchorLayout::Anchors a6;
    a6.bottom = {window, Edge::Bottom, -20};
    a6.horizontalCenter = {window, Edge::HCenter, 0};
    layout->addAnchoredWidget(btn6, a6);
    new DebugOverlay(btn6, Qt::cyan, window);

    // 5) 填充区域 (Margins: 0, 200, 400, 200)
    QPushButton* btn4 = new QPushButton("Fill area", window);
    AnchorLayout::Anchors a4;
    a4.fill = true;
    a4.fillMargins = QMargins(0, 200, 400, 200);
    layout->addAnchoredWidget(btn4, a4);
    new DebugOverlay(btn4, Qt::darkYellow, window);

    // 6) 右下锚定 (-16, -16)
    QPushButton* btn5 = new QPushButton("Bottom right", window);
    btn5->setFixedSize(100, 100);
    AnchorLayout::Anchors a5;
    a5.right = {window, Edge::Right, -16};
    a5.bottom = {window, Edge::Bottom, -16};
    layout->addAnchoredWidget(btn5, a5);
    new DebugOverlay(btn5, Qt::black, window);

    // 7) 动态 Resize 测试：QLabel 内容在 3 秒后改变
    QLabel* labelDynamic = new QLabel("Text will grow after 3 seconds...", window);
    labelDynamic->setStyleSheet("background-color: #3498db; color: white; padding: 5px;");
    AnchorLayout::Anchors aDyn;
    aDyn.left = {window, Edge::Left, 20};
    aDyn.top = {btn1, Edge::Bottom, 20};
    layout->addAnchoredWidget(labelDynamic, aDyn);
    new DebugOverlay(labelDynamic, Qt::red, window);

    QTimer::singleShot(3000, [labelDynamic]() {
        labelDynamic->setText("The text is longer now; layout and debug outlines should follow.");
    });

    // 8) 兄弟控件可见性变化测试
    QPushButton* btnA = new QPushButton("A: hide", window);
    btnA->setFixedSize(100, 40);
    AnchorLayout::Anchors aA;
    aA.left = {window, Edge::Left, 20};
    aA.top = {labelDynamic, Edge::Bottom, 40};
    layout->addAnchoredWidget(btnA, aA);

    QPushButton* btnB = new QPushButton("B: right of A", window);
    btnB->setFixedSize(150, 40);
    AnchorLayout::Anchors aB;
    aB.left = {btnA, Edge::Right, 10}; // 锚定到 A 的右侧 10px
    aB.top = {btnA, Edge::Top, 0};
    layout->addAnchoredWidget(btnB, aB);

    QLabel* statusLabel = new QLabel("A visible; B anchored to its right.", window);
    AnchorLayout::Anchors aStatus;
    aStatus.left = {btnB, Edge::Left, 0};
    aStatus.top = {btnB, Edge::Bottom, 5};
    layout->addAnchoredWidget(statusLabel, aStatus);

    new DebugOverlay(btnA, Qt::green, window);
    new DebugOverlay(btnB, Qt::yellow, window);

    // 点击 A 隐藏 A
    QObject::connect(btnA, &QPushButton::clicked, [btnA, statusLabel]() {
        btnA->hide();
        statusLabel->setText("A hidden; B should stay in place.");
    });

    // 增加一个重置按钮
    QPushButton* resetBtn = new QPushButton("Show A", window);
    resetBtn->setFixedSize(80, 30);
    AnchorLayout::Anchors aReset;
    aReset.right = {window, Edge::Right, -10};
    aReset.top = {window, Edge::Top, 10};
    layout->addAnchoredWidget(resetBtn, aReset);
    QObject::connect(resetBtn, &QPushButton::clicked, [btnA, statusLabel]() {
        btnA->show();
        statusLabel->setText("A restored; B anchored to its right.");
    });

    window->show();

    // 验证初始位置
    EXPECT_EQ(btn1->pos(), QPoint(10, 10));
    EXPECT_EQ(btn2->x(), 130);

    int W = window->width();
    int H = window->height();
    EXPECT_EQ(btn3->pos(), QPoint((W - 100) / 2, (H - 100) / 2));
    EXPECT_EQ(btn6->pos(), QPoint((W - 120) / 2, H - 40 - 20));
    EXPECT_EQ(btn4->geometry(), QRect(0, 200, W - 400, H - 400));
    EXPECT_EQ(btn5->pos(), QPoint(W - 100 - 16, H - 100 - 16));

    if (tests::support::shouldCaptureVisualSnapshot()) {
        ASSERT_TRUE(tests::support::captureVisualSnapshot(window));
        return;
    }

    qApp->exec();
}

TEST_F(AnchorLayoutTest, Contract_ForwardReferencesSurviveIndexChanges)
{
    QWidget neighbor(window);
    neighbor.setFixedSize(30, 10);
    AnchorLayout::Anchors linked;
    linked.left = {&neighbor, AnchorLayout::Edge::Right, 5};
    linked.top = {window, AnchorLayout::Edge::Top, 3};
    auto* spacer = new QSpacerItem(4, 4);
    layout->addItem(spacer);
    for (int i = 0; i < 64; ++i) {
        auto* widget = new QWidget(window);
        widget->setFixedSize(20, 10);
        layout->addAnchoredWidget(widget, linked);
    }
    AnchorLayout::Anchors base;
    base.left = {window, AnchorLayout::Edge::Left, 10};
    layout->addAnchoredWidget(&neighbor, base);
    layout->setGeometry(window->rect());
    EXPECT_EQ(layout->itemAt(1)->widget()->x(), 45);
    delete layout->takeAt(0);
    base.left.offset = 30;
    ASSERT_TRUE(layout->setWidgetAnchors(&neighbor, base));
    layout->setGeometry(window->rect());
    for (int i = 0; i < 64; ++i)
        EXPECT_EQ(layout->itemAt(i)->widget()->geometry(), QRect(65, 3, 20, 10));
}
