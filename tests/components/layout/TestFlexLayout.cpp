#include <FluentQt/Layout.h>
#include <gtest/gtest.h>

#include <QSignalSpy>
#include <QVBoxLayout>
#include <QWidget>

#include "components/basicinput/Button.h"
#include "components/textfields/Label.h"

using fluent::basicinput::Button;
using fluent::layout::FlexLayout;

namespace {

QWidget* fixedBox(int w, int h, QWidget* parent)
{
    auto* widget = new QWidget(parent);
    widget->setFixedSize(w, h);
    return widget;
}

} // namespace

TEST(FlexLayoutTest, Contract_DefaultsAndNoOpSignals)
{
    FlexLayout layout;
    EXPECT_EQ(layout.direction(), FlexLayout::Direction::Row);
    EXPECT_EQ(layout.wrap(), FlexLayout::Wrap::NoWrap);
    EXPECT_EQ(layout.justifyContent(), FlexLayout::JustifyContent::FlexStart);
    EXPECT_EQ(layout.alignItems(), FlexLayout::AlignItems::Stretch);
    EXPECT_EQ(layout.alignContent(), FlexLayout::AlignContent::Stretch);
    EXPECT_EQ(layout.rowGap(), 8);
    EXPECT_EQ(layout.columnGap(), 8);
    EXPECT_FALSE(layout.hasHeightForWidth());

    QSignalSpy dirSpy(&layout, &FlexLayout::directionChanged);
    QSignalSpy wrapSpy(&layout, &FlexLayout::wrapChanged);
    QSignalSpy justifySpy(&layout, &FlexLayout::justifyContentChanged);
    QSignalSpy alignItemsSpy(&layout, &FlexLayout::alignItemsChanged);
    QSignalSpy alignContentSpy(&layout, &FlexLayout::alignContentChanged);
    QSignalSpy rowGapSpy(&layout, &FlexLayout::rowGapChanged);
    QSignalSpy colGapSpy(&layout, &FlexLayout::columnGapChanged);

    layout.setDirection(FlexLayout::Direction::Column);
    layout.setDirection(FlexLayout::Direction::Column);
    EXPECT_EQ(dirSpy.count(), 1);

    layout.setWrap(FlexLayout::Wrap::Wrap);
    layout.setWrap(FlexLayout::Wrap::Wrap);
    EXPECT_EQ(wrapSpy.count(), 1);

    layout.setJustifyContent(FlexLayout::JustifyContent::SpaceBetween);
    layout.setJustifyContent(FlexLayout::JustifyContent::SpaceBetween);
    EXPECT_EQ(justifySpy.count(), 1);

    layout.setAlignItems(FlexLayout::AlignItems::Center);
    layout.setAlignItems(FlexLayout::AlignItems::Center);
    EXPECT_EQ(alignItemsSpy.count(), 1);

    layout.setAlignContent(FlexLayout::AlignContent::FlexEnd);
    layout.setAlignContent(FlexLayout::AlignContent::FlexEnd);
    EXPECT_EQ(alignContentSpy.count(), 1);

    layout.setRowGap(-10);
    layout.setRowGap(0);
    EXPECT_EQ(rowGapSpy.count(), 1);
    EXPECT_EQ(layout.rowGap(), 0);

    layout.setColumnGap(12);
    layout.setColumnGap(12);
    EXPECT_EQ(colGapSpy.count(), 1);
    EXPECT_EQ(layout.columnGap(), 12);
}

TEST(FlexLayoutTest, Contract_FlexGrowShrinkBasisOrderAndAlignSelf)
{
    QWidget host;
    host.resize(320, 120);
    auto* layout = new FlexLayout(&host);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setGap(10); // inner width = 300, height = 100
    layout->setAlignItems(FlexLayout::AlignItems::Center);

    auto* first = new Button(QStringLiteral("Second"), &host);
    first->setMinimumWidth(20);
    first->setFixedHeight(32);
    auto* growing = new QWidget(&host);
    growing->setMinimumSize(40, 24);
    auto* stretched = new QWidget(&host);
    stretched->setMinimumSize(60, 20);

    FlexLayout::ItemOptions firstOpts;
    firstOpts.flexGrow = 0.0;
    firstOpts.flexShrink = 0.0;
    firstOpts.flexBasis = 50;
    firstOpts.order = 2;

    FlexLayout::ItemOptions growOpts;
    growOpts.flexGrow = 1.0;
    growOpts.flexShrink = 1.0;
    growOpts.flexBasis = 40;
    growOpts.order = 1;

    FlexLayout::ItemOptions stretchOpts;
    stretchOpts.flexGrow = 2.0;
    stretchOpts.flexShrink = 1.0;
    stretchOpts.flexBasis = 60;
    stretchOpts.order = 1;
    stretchOpts.alignSelf = static_cast<int>(FlexLayout::AlignItems::Stretch);

    layout->addWidget(first, firstOpts);
    layout->addWidget(growing, growOpts);
    layout->addWidget(stretched, stretchOpts);

    layout->setGeometry(host.rect());

    // Remaining main space = 300 - (40 + 60 + 50 + 20 gaps) = 130 -> grow 1:2 => +43, +87.
    EXPECT_EQ(growing->x(), 10);
    EXPECT_EQ(growing->width(), 83);
    EXPECT_EQ(growing->height(), 24);
    EXPECT_EQ(growing->y(), 48); // centered in 100px cross height

    EXPECT_EQ(stretched->x(), 10 + 83 + 10);
    EXPECT_EQ(stretched->width(), 147);
    EXPECT_EQ(stretched->height(), 100); // alignSelf Stretch

    EXPECT_EQ(first->width(), 50);
    EXPECT_EQ(first->x(), 310 - 50);
}

TEST(FlexLayoutTest, Contract_ReadingDirectionMirrorsHorizontalGeometry)
{
    QWidget host;
    auto* layout = new FlexLayout(&host);
    auto* a = fixedBox(42, 22, &host);
    auto* b = fixedBox(28, 18, &host);
    layout->addWidget(a);
    layout->addWidget(b);
    layout->setContentsMargins(8, 2, 8, 2);
    for (const auto direction : {FlexLayout::Direction::Row, FlexLayout::Direction::RowReverse,
             FlexLayout::Direction::Column, FlexLayout::Direction::ColumnReverse}) {
        layout->setDirection(direction);
        host.setLayoutDirection(Qt::LeftToRight);
        layout->setGeometry(QRect(0, 0, 160, 100));
        const QRect ltrA = a->geometry();
        const QRect ltrB = b->geometry();
        host.setLayoutDirection(Qt::RightToLeft);
        layout->setGeometry(QRect(0, 0, 160, 100));
        EXPECT_EQ(a->x(), 159 - ltrA.right());
        EXPECT_EQ(b->x(), 159 - ltrB.right());
        EXPECT_EQ(a->y(), ltrA.y());
        EXPECT_EQ(b->y(), ltrB.y());
    }
}

TEST(FlexLayoutTest, Contract_WrappingHeightForWidthAndDirectionReversal)
{
    QWidget host;
    auto* layout = new FlexLayout(&host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setRowGap(6);
    layout->setColumnGap(10);
    layout->setWrap(FlexLayout::Wrap::Wrap);
    EXPECT_TRUE(layout->hasHeightForWidth());

    QWidget* a = fixedBox(90, 30, &host);
    QWidget* b = fixedBox(90, 40, &host);
    QWidget* c = fixedBox(90, 25, &host);
    layout->addWidget(a);
    layout->addWidget(b);
    layout->addWidget(c);

    // At width 200: line 1 holds a (90) + 10 + b (90) = 190 (cross=40); line 2 holds c (90, cross=25).
    EXPECT_EQ(layout->heightForWidth(200), 40 + 6 + 25);

    layout->setAlignContent(FlexLayout::AlignContent::FlexStart);
    layout->setAlignItems(FlexLayout::AlignItems::FlexStart);
    layout->setGeometry(QRect(0, 0, 200, 120));
    EXPECT_EQ(a->geometry(), QRect(0, 0, 90, 30));
    EXPECT_EQ(b->geometry(), QRect(100, 0, 90, 40));
    EXPECT_EQ(c->geometry(), QRect(0, 46, 90, 25));

    // RowReverse mirrors items right-to-left within each line.
    layout->setDirection(FlexLayout::Direction::RowReverse);
    layout->setGeometry(QRect(0, 0, 200, 120));
    EXPECT_EQ(a->x(), 110);
    EXPECT_EQ(b->x(), 10);

    // Hidden child is skipped completely.
    b->hide();
    layout->setDirection(FlexLayout::Direction::Row);
    layout->setGeometry(QRect(0, 0, 200, 120));
    EXPECT_EQ(a->x(), 0);
    EXPECT_EQ(c->x(), 100);
    EXPECT_EQ(c->y(), 0);
}

TEST(FlexLayoutTest, Contract_NoWrapPropagatesWordWrappedChildHeightToParent)
{
    for (auto direction : {FlexLayout::Direction::Row, FlexLayout::Direction::RowReverse, FlexLayout::Direction::Column,
             FlexLayout::Direction::ColumnReverse}) {
        SCOPED_TRACE(static_cast<int>(direction));
        QWidget surface;
        QVBoxLayout outer(&surface);
        outer.setContentsMargins(0, 0, 0, 0);
        outer.setSpacing(0);
        auto* host = new QWidget(&surface);
        auto* flex = new FlexLayout(host);
        flex->setContentsMargins(3, 4, 5, 6);
        flex->setDirection(direction);
        auto* text = new fluent::textfields::Label(
            QStringLiteral("A sequence of words that wraps across several lines in a narrow window. ").repeated(3),
            host);
        text->setWordWrap(true);
        flex->addWidget(text);
        outer.addWidget(host, 0, Qt::AlignTop);
        auto* following = fixedBox(20, 16, &surface);
        outer.addWidget(following);
        outer.addStretch();
        surface.resize(148, 750);
        surface.show();
        outer.activate();
        flex->activate();

        ASSERT_TRUE(outer.hasHeightForWidth());
        EXPECT_GT(flex->heightForWidth(148), flex->heightForWidth(420));
        EXPECT_LE(text->width(), host->width() - 8);
        EXPECT_GE(text->height(), text->heightForWidth(text->width()));
        EXPECT_GE(following->y(), host->y() + text->geometry().bottom() + 1 + 6);

        text->hide();
        EXPECT_FALSE(flex->hasHeightForWidth());
    }
}

TEST(FlexLayoutTest, Contract_ColumnMeasuresAssignedWidthAndHonorsExplicitBasis)
{
    QWidget host;
    FlexLayout flex(&host);
    flex.setDirection(FlexLayout::Direction::Column);
    flex.setContentsMargins(3, 4, 5, 6);
    flex.setRowGap(7);
    auto* text = new fluent::textfields::Label(QStringLiteral("Several words of text repeat here. ").repeated(5),
        &host);
    text->setWordWrap(true);
    text->setMaximumWidth(130);
    FlexLayout::ItemOptions options;
    options.alignSelf = static_cast<int>(FlexLayout::AlignItems::Center);
    flex.addWidget(text, options);
    flex.addWidget(fixedBox(15, 21, &host));
    const int height = flex.heightForWidth(400);
    flex.setGeometry(QRect(0, 0, 400, height));
    EXPECT_EQ(height, 4 + text->heightForWidth(text->width()) + 7 + 21 + 6);
    EXPECT_LE(text->width(), 130);
    EXPECT_GT(text->x(), 3);

    options.flexBasis = 60;
    flex.setItemOptions(text, options);
    EXPECT_FALSE(flex.hasHeightForWidth());
    flex.setGeometry(QRect(0, 0, 100, 160));
    EXPECT_EQ(text->height(), 60);
}

TEST(FlexLayoutTest, Contract_JustifyModesAndColumnDirection)
{
    QWidget host;
    auto* layout = new FlexLayout(&host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setGap(0);
    layout->setAlignItems(FlexLayout::AlignItems::FlexStart);

    QWidget* a = fixedBox(40, 20, &host);
    QWidget* b = fixedBox(40, 20, &host);
    layout->addWidget(a);
    layout->addWidget(b);

    layout->setJustifyContent(FlexLayout::JustifyContent::Center);
    layout->setGeometry(QRect(0, 0, 200, 40));
    EXPECT_EQ(a->x(), 60);
    EXPECT_EQ(b->x(), 100);

    layout->setJustifyContent(FlexLayout::JustifyContent::SpaceBetween);
    layout->setGeometry(QRect(0, 0, 200, 40));
    EXPECT_EQ(a->x(), 0);
    EXPECT_EQ(b->x(), 160);

    layout->setJustifyContent(FlexLayout::JustifyContent::SpaceEvenly);
    layout->setGeometry(QRect(0, 0, 200, 40));
    EXPECT_EQ(a->x(), 40);
    EXPECT_EQ(b->x(), 120);

    layout->setDirection(FlexLayout::Direction::ColumnReverse);
    layout->setJustifyContent(FlexLayout::JustifyContent::FlexStart);
    layout->setGeometry(QRect(0, 0, 100, 100));
    EXPECT_EQ(a->y(), 80);
    EXPECT_EQ(b->y(), 60);
}

TEST(FlexLayoutTest, Contract_SpacersReserveSpaceAndLimitedPeersShareTheRemainder)
{
    QWidget host;
    auto* layout = new FlexLayout(&host);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setGap(0);
    auto* first = fixedBox(30, 20, &host);
    layout->addWidget(first);
    layout->addItem(new QSpacerItem(80, 10, QSizePolicy::Fixed, QSizePolicy::Fixed));
    auto* last = fixedBox(30, 20, &host);
    layout->addWidget(last);
    layout->setGeometry(QRect(0, 0, 140, 30));
    EXPECT_EQ(layout->sizeHint().width(), 140);
    EXPECT_EQ(layout->minimumSize().width(), 140);
    EXPECT_EQ(last->x() - first->geometry().right() - 1, 80);
    layout->setDirection(FlexLayout::Direction::RowReverse);
    layout->setGeometry(QRect(0, 0, 140, 30));
    EXPECT_EQ(first->x() - last->geometry().right() - 1, 80);
    last->hide();
    EXPECT_EQ(layout->minimumSize().width(), 110);

    QWidget weighted;
    auto* row = new FlexLayout(&weighted);
    row->setContentsMargins(0, 0, 0, 0);
    row->setGap(0);
    QVector<QWidget*> widgets;
    FlexLayout::ItemOptions options;
    options.flexBasis = 30;
    options.flexGrow = 1;
    for (int i = 0; i < 3; ++i) {
        auto* widget = new QWidget(&weighted);
        row->addWidget(widget, options);
        widgets.append(widget);
    }
    widgets.first()->setMaximumWidth(31);
    row->setGeometry(QRect(0, 0, 180, 25));
    EXPECT_EQ(widgets.first()->width(), 31);
    EXPECT_EQ(widgets[1]->width() + widgets[2]->width(), 149);
    EXPECT_LE(std::abs(widgets[1]->width() - widgets[2]->width()), 1);
    widgets.first()->setMinimumWidth(29);
    row->setGeometry(QRect(0, 0, 60, 25));
    EXPECT_EQ(widgets.first()->width(), 29);
    EXPECT_EQ(widgets[1]->width() + widgets[2]->width(), 31);
    EXPECT_LE(std::abs(widgets[1]->width() - widgets[2]->width()), 1);
}
