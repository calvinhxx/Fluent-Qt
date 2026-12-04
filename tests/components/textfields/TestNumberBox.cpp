#include <gtest/gtest.h>
#include "QtTestEnvironment.h"

#include <QApplication>
#include <QImage>
#include <QInputMethodEvent>
#include <QIntValidator>
#include <QPalette>
#include <QPainter>
#include <QPointer>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>
#include <QtMath>

#include <cmath>
#include <limits>

#include "compatibility/EventConstructionCompat.h"
#include "components/basicinput/Button.h"
#include "components/basicinput/RepeatButton.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/textfields/Label.h"
#include "components/textfields/NumberBox.h"
#include "design/Spacing.h"
#include "design/Typography.h"

using namespace fluent;
using namespace fluent::basicinput;
using namespace fluent::textfields;

namespace {
void moveScrubPointer(QWidget* target, const QPoint& position)
{
    FLUENT_MAKE_MOUSE_EVENT(event, QEvent::MouseMove, target, position, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target, &event);
}
} // namespace

class NumberBoxTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;
    void onThemeUpdated() override
    {
        const auto& colors = themeColors();
        QPalette pal = palette();
        pal.setColor(QPalette::Window, colors.bgCanvas);
        setPalette(pal);
        setAutoFillBackground(true);
    }
};

class NumberBoxTest : public ::testing::Test {
protected:
    static void SetUpTestSuite()
    {
        qRegisterMetaType<fluent::textfields::NumberBox::SpinButtonPlacementMode>(
            "fluent::textfields::NumberBox::SpinButtonPlacementMode");
    }

    void SetUp() override
    {
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
        window = new NumberBoxTestWindow();
        window->setFixedSize(620, 520);
        layout = new AnchorLayout(window);
        window->setLayout(layout);
        window->onThemeUpdated();
    }

    void TearDown() override
    {
        delete window;
        fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    }

    ::testing::AssertionResult showAndFocus(NumberBox* box) { return tests::support::showAndFocusWidget(box); }

    void commit(NumberBox* box, const QString& text)
    {
        box->setText(text);
        ASSERT_TRUE(showAndFocus(box));
        QTest::keyClick(box, Qt::Key_Return);
        QApplication::processEvents();
    }

    NumberBoxTestWindow* window = nullptr;
    AnchorLayout* layout = nullptr;
};

TEST_F(NumberBoxTest, RequiredValuesSurviveBlankInvalidAndProgrammaticCommits)
{
    NumberBox box;
    EXPECT_TRUE(box.isEmptyAllowed());
    box.setRange(1, 99);
    QSignalSpy values(&box, &NumberBox::valueChanged);
    QSignalSpy policy(&box, &NumberBox::emptyAllowedChanged);
    box.setEmptyAllowed(false);
    box.setEmptyAllowed(false);
    EXPECT_EQ(policy.count(), 1);
    EXPECT_EQ(values.count(), 1);
    EXPECT_DOUBLE_EQ(box.value(), 1);
    EXPECT_EQ(box.text(), QStringLiteral("1"));

    box.setValue(23);
    values.clear();
    box.selectAll();
    QTest::keyClick(&box, Qt::Key_Backspace);
    EXPECT_TRUE(box.text().isEmpty());
    EXPECT_DOUBLE_EQ(box.value(), 23);
    QTest::keyClicks(&box, "45");
    QTest::keyClick(&box, Qt::Key_Return);
    EXPECT_DOUBLE_EQ(box.value(), 45);
    EXPECT_EQ(values.count(), 1);
    values.clear();
    for (const auto& draft : {QString(), QStringLiteral("abc"), QStringLiteral("1 / 0")}) {
        box.setText(draft);
        box.commitInput();
        EXPECT_EQ(box.text(), QStringLiteral("45"));
    }
    box.setValue(std::numeric_limits<double>::quiet_NaN());
    EXPECT_DOUBLE_EQ(box.value(), 45);
    EXPECT_TRUE(values.isEmpty());
    box.clear();
    QFocusEvent blur(QEvent::FocusOut, Qt::TabFocusReason);
    QApplication::sendEvent(&box, &blur);
    EXPECT_EQ(box.text(), QStringLiteral("45"));
    box.setScrubbingEnabled(true);
    box.clear();
    QTest::mousePress(&box, Qt::LeftButton, Qt::NoModifier, box.scrubHandleRect().center());
    ASSERT_TRUE(box.isScrubbing());
    QApplication::sendEvent(&box, &blur);
    EXPECT_FALSE(box.isScrubbing());
    EXPECT_EQ(box.text(), QStringLiteral("45"));
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, box.scrubHandleRect().center());
    box.setRange(-9, -2);
    EXPECT_DOUBLE_EQ(box.value(), -2);
    box.setEmptyAllowed(true);
    box.clear();
    box.commitInput();
    EXPECT_TRUE(std::isnan(box.value()));
    box.setEmptyAllowed(false);
    EXPECT_DOUBLE_EQ(box.value(), -2);
}

TEST_F(NumberBoxTest, SplitPlacesCommandsAroundTextAndMirrorsWithTheField)
{
    using Placement = NumberBox::SpinButtonPlacementMode;
    NumberBox box;
    box.setRange(1, 3);
    box.setValue(2);
    box.setHeader("Quantity");
    box.setTrailingText("kg");
    box.setScrubbingEnabled(true);
    box.setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    const auto original = box.alignment();
    box.setSpinButtonPlacementMode(Placement::Split);
    box.resize(240, box.sizeHint().height());
    box.show();
    QApplication::processEvents();
    auto* minus = box.findChild<RepeatButton*>("NumberBoxSpinDownButton");
    auto* plus = box.findChild<RepeatButton*>("NumberBoxSpinUpButton");
    ASSERT_NE(minus, nullptr);
    ASSERT_NE(plus, nullptr);
    EXPECT_EQ(minus->fluentStyle(), Button::Subtle);
    EXPECT_EQ(plus->fluentStyle(), Button::Subtle);
    EXPECT_EQ(box.alignment(), Qt::AlignCenter);
    for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        box.setLayoutDirection(direction);
        const auto handle = box.scrubHandleRect();
        EXPECT_FALSE(minus->geometry().intersects(handle));
        EXPECT_FALSE(plus->geometry().intersects(handle));
        EXPECT_EQ(minus->x() < plus->x(), direction == Qt::LeftToRight);
        EXPECT_EQ(box.childAt(plus->geometry().center()), plus);
        QTest::mouseClick(plus, Qt::LeftButton);
        EXPECT_DOUBLE_EQ(box.value(), 3);
        EXPECT_FALSE(plus->isEnabled());
        QTest::mouseClick(minus, Qt::LeftButton);
        EXPECT_DOUBLE_EQ(box.value(), 2);
    }
    box.setSpinButtonPlacementMode(Placement::Inline);
    EXPECT_EQ(box.alignment(), original);
    EXPECT_EQ(minus->fluentStyle(), Button::Standard);
    box.setSpinButtonPlacementMode(Placement::Split);
    box.setAlignment(Qt::AlignLeft);
    box.setSpinButtonPlacementMode(Placement::Hidden);
    EXPECT_TRUE(box.alignment().testFlag(Qt::AlignLeft));
}

TEST_F(NumberBoxTest, Contract_ExplicitCommitKeepsPrecisionUntilTextChanges)
{
    NumberBox box;
    const double precise = 1.2345678901234567;
    box.setValue(precise);
    QSignalSpy changed(&box, &NumberBox::valueChanged);
    box.commitInput();
    EXPECT_DOUBLE_EQ(box.value(), precise);
    EXPECT_EQ(changed.count(), 0);
    box.setText(QStringLiteral("27.5"));
    box.commitInput();
    EXPECT_DOUBLE_EQ(box.value(), 27.5);
    EXPECT_EQ(changed.count(), 1);
    box.commitInput();
    EXPECT_EQ(changed.count(), 1);
    box.setText(QStringLiteral("invalid"));
    box.commitInput();
    EXPECT_TRUE(std::isnan(box.value()));
    EXPECT_EQ(box.text(), QStringLiteral("invalid"));
    box.setText(QStringLiteral("27.5"));
    box.commitInput();
    EXPECT_DOUBLE_EQ(box.value(), 27.5);
}

TEST_F(NumberBoxTest, Contract_FrameVisibilityControlsTheWholeNumericSurface)
{
    QWidget surface;
    surface.resize(240, 80);
    surface.setAutoFillBackground(true);
    QPalette palette = surface.palette();
    const QColor backdrop(45, 83, 110);
    palette.setColor(QPalette::Window, backdrop);
    surface.setPalette(palette);
    NumberBox box(&surface);
    box.setGeometry(20, 20, 180, 32);
    box.setValue(12);
    ASSERT_TRUE(box.isFrameVisible());
    box.setFrameVisible(false);
    surface.show();
    QApplication::processEvents();
    QImage image(surface.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    surface.render(&image);
    for (const auto point : {QPoint(2, 2), QPoint(80, 3), QPoint(160, 28)})
        EXPECT_EQ(image.pixelColor(box.mapTo(&surface, point)), backdrop);
}

TEST_F(NumberBoxTest, Contract_ScrubIndicatorCentersOnInputAtEveryScale)
{
    NumberBox box;
    box.setFocusPolicy(Qt::NoFocus);
    box.setFixedWidth(260);
    box.setValue(std::numeric_limits<double>::quiet_NaN());
    const auto render = [&](qreal dpr) {
        QImage image(QSize(qCeil(box.width() * dpr), qCeil(box.height() * dpr)), QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(dpr);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        box.render(&painter);
        return image;
    };
    for (auto appearance : {FluentElement::Light, FluentElement::Dark}) {
        FluentElement::setTheme(appearance);
        for (bool header : {false, true}) {
            box.setHeader(header ? QStringLiteral("Rotation angle") : QString());
            for (bool enabled : {true, false}) {
                box.setEnabled(enabled);
                for (qreal dpr : {1.0, 1.25, 1.5, 2.0, 3.0}) {
                    SCOPED_TRACE(::testing::Message()
                        << "theme=" << appearance << " header=" << header << " enabled=" << enabled << " dpr=" << dpr);
                    box.setScrubbingEnabled(false);
                    const QImage plain = render(dpr);
                    box.setScrubbingEnabled(true);
                    const QRectF handle(box.scrubHandleRect());
                    const QImage decorated = render(dpr);
                    QRect ink;
                    for (int y = qCeil(handle.top() * dpr); y < qFloor(handle.bottom() * dpr); ++y) {
                        for (int x = qCeil(handle.left() * dpr); x < qFloor(handle.right() * dpr); ++x) {
                            if (plain.pixel(x, y) != decorated.pixel(x, y))
                                ink |= QRect(x, y, 1, 1);
                        }
                    }
                    ASSERT_FALSE(ink.isEmpty());
                    const QPointF paintedCenter = QRectF(ink).center();
                    EXPECT_NEAR(paintedCenter.y(), handle.center().y() * dpr, 0.5);
                    EXPECT_NEAR(paintedCenter.x(), handle.center().x() * dpr, 0.5);
                }
            }
        }
    }
}

TEST_F(NumberBoxTest, Contract_ScrubbingCommitCancelAndTextSelection)
{
    NumberBox box;
    box.resize(260, 32);
    box.setRange(0, 100);
    box.setValue(20);
    box.setScrubbingEnabled(true);
    box.setScrubSensitivity(0.5);
    box.show();
    QApplication::processEvents();
    QSignalSpy finished(&box, &NumberBox::scrubFinished);
    const QPoint handle = box.scrubHandleRect().center();
    QTest::mousePress(&box, Qt::LeftButton, Qt::NoModifier, handle);
    ASSERT_TRUE(box.isScrubbing());
    moveScrubPointer(&box, handle + QPoint(40, 0));
    EXPECT_DOUBLE_EQ(box.value(), 40);
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, handle + QPoint(40, 0));
    ASSERT_EQ(finished.count(), 1);
    EXPECT_FALSE(finished.at(0).at(2).toBool());
    QTest::mousePress(&box, Qt::LeftButton, Qt::NoModifier, handle);
    moveScrubPointer(&box, handle + QPoint(30, 0));
    QTest::keyClick(&box, Qt::Key_Escape);
    EXPECT_DOUBLE_EQ(box.value(), 40);
    ASSERT_EQ(finished.count(), 2);
    EXPECT_TRUE(finished.at(1).at(2).toBool());
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, handle);
    // A quick second drag arrives as MouseButtonDblClick after the canceled drag.
    QTest::mouseDClick(&box, Qt::LeftButton, Qt::NoModifier, handle);
    ASSERT_TRUE(box.isScrubbing());
    moveScrubPointer(&box, handle + QPoint(20, 0));
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, handle + QPoint(20, 0));
    EXPECT_DOUBLE_EQ(box.value(), 50);
    ASSERT_EQ(finished.count(), 3);
    EXPECT_FALSE(finished.at(2).at(2).toBool());
    QTest::mouseClick(&box, Qt::LeftButton, Qt::NoModifier, QPoint(120, 16));
    EXPECT_FALSE(box.isScrubbing());
    box.selectAll();
    EXPECT_EQ(box.selectedText(), box.text());
    box.setReadOnly(true);
    QTest::mousePress(&box, Qt::LeftButton, Qt::NoModifier, handle);
    EXPECT_FALSE(box.isScrubbing());
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, handle);
}

TEST_F(NumberBoxTest, Contract_ScrubbingEmptyRollbackAndExternalUpdate)
{
    NumberBox box;
    box.resize(240, 32);
    box.setScrubbingEnabled(true);
    box.show();
    QApplication::processEvents();
    const QPoint handle = box.scrubHandleRect().center();
    QTest::mousePress(&box, Qt::LeftButton, Qt::NoModifier, handle);
    moveScrubPointer(&box, handle + QPoint(25, 0));
    EXPECT_DOUBLE_EQ(box.value(), 25);
    box.cancelScrub();
    EXPECT_TRUE(std::isnan(box.value()));
    EXPECT_TRUE(box.text().isEmpty());
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, handle);
    box.setValue(5);
    QTest::mousePress(&box, Qt::LeftButton, Qt::NoModifier, handle);
    moveScrubPointer(&box, handle + QPoint(25, 0));
    box.setValue(75);
    EXPECT_FALSE(box.isScrubbing());
    EXPECT_DOUBLE_EQ(box.value(), 75);
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, handle);
    box.setScrubSensitivity(-1);
    EXPECT_DOUBLE_EQ(box.scrubSensitivity(), 1);
}

TEST_F(NumberBoxTest, Contract_ExpressionDepthIsBounded)
{
    NumberBox box;
    box.setAcceptsExpression(true);
    const QStringList invalid = {QString(box.maxLength(), '('), QString(129, '(') + "1" + QString(129, ')'),
        QString("1^").repeated(129) + "1",
        QString("(").repeated(64) + QString("1^").repeated(65) + "1" + QString(64, ')')};
    for (const QString& input : invalid) {
        box.setValue(7);
        box.setText(input);
        ASSERT_TRUE(QMetaObject::invokeMethod(&box, "editingFinished", Qt::DirectConnection));
        EXPECT_TRUE(std::isnan(box.value()));
        EXPECT_EQ(box.text(), input);
    }

    box.setText(QString(128, '(') + "2 + 3 * 4" + QString(128, ')'));
    ASSERT_TRUE(QMetaObject::invokeMethod(&box, "editingFinished", Qt::DirectConnection));
    EXPECT_DOUBLE_EQ(box.value(), 14);
    box.setText(QString("1^").repeated(128) + "1");
    ASSERT_TRUE(QMetaObject::invokeMethod(&box, "editingFinished", Qt::DirectConnection));
    EXPECT_DOUBLE_EQ(box.value(), 1);
    box.setText(QString(box.maxLength() - 2, '-') + "1");
    ASSERT_TRUE(QMetaObject::invokeMethod(&box, "editingFinished", Qt::DirectConnection));
    EXPECT_DOUBLE_EQ(box.value(), -1);
}

TEST_F(NumberBoxTest, Contract_TextChangedMayDestroyControlDuringValueAndFormatSetters)
{
    for (int operation = 0; operation < 4; ++operation) {
        SCOPED_TRACE(operation);
        QPointer<NumberBox> box = new NumberBox;
        box->setValue(1.25);
        QObject::connect(box, &QLineEdit::textChanged, qApp, [box]() { delete box.data(); });
        switch (operation) {
        case 0:
            box->setValue(2);
            break;
        case 1:
            box->setRange(2, 5);
            break;
        case 2:
            box->setDisplayPrecision(1);
            break;
        case 3:
            box->setFormatStep(1);
            break;
        }
        EXPECT_TRUE(box.isNull());
    }
}

TEST_F(NumberBoxTest, Contract_RangeNotificationsMayDestroyControl)
{
    for (bool destroyOnValue : {false, true}) {
        QPointer<NumberBox> box = new NumberBox;
        box->setValue(1);
        const auto destroy = [box]() { delete box.data(); };
        if (destroyOnValue)
            QObject::connect(box, &NumberBox::valueChanged, qApp, destroy);
        else
            QObject::connect(box, &NumberBox::minimumChanged, qApp, destroy);
        box->setRange(2, 5);
        EXPECT_TRUE(box.isNull());
    }
}

TEST_F(NumberBoxTest, Contract_ReentrantTextChangeDoesNotNotifySupersededValue)
{
    NumberBox box;
    box.setValue(1);
    QSignalSpy values(&box, &NumberBox::valueChanged);
    QObject::connect(&box, &QLineEdit::textChanged, &box, [&box]() {
        if (box.value() == 2)
            box.setValue(3);
    });
    box.setValue(2);
    EXPECT_DOUBLE_EQ(box.value(), 3);
    EXPECT_EQ(box.text(), QStringLiteral("3"));
    ASSERT_EQ(values.count(), 1);
    EXPECT_DOUBLE_EQ(values.front().front().toDouble(), 3);
}

TEST_F(NumberBoxTest, Contract_FormattingPreservesQtTextSelectionAndCursorSignals)
{
    NumberBox box;
    QLineEdit reference;
    box.setValue(1234);
    reference.setText(QStringLiteral("1234"));
    box.selectAll();
    reference.selectAll();

    QStringList actual;
    QStringList expected;
    const auto observe = [](QLineEdit* edit, QStringList* events) {
        QObject::connect(edit, &QLineEdit::textChanged, edit, [events]() { events->append(QStringLiteral("text")); });
        QObject::connect(edit, &QLineEdit::selectionChanged, edit, [events]() {
            events->append(QStringLiteral("selection"));
        });
        QObject::connect(edit, &QLineEdit::cursorPositionChanged, edit, [events]() {
            events->append(QStringLiteral("cursor"));
        });
        QObject::connect(edit, &QLineEdit::inputRejected, edit, [events]() {
            events->append(QStringLiteral("rejected"));
        });
    };
    observe(&box, &actual);
    observe(&reference, &expected);
    box.setValue(12);
    reference.setText(QStringLiteral("12"));
    EXPECT_EQ(actual, expected);
    EXPECT_EQ(box.cursorPosition(), reference.cursorPosition());
    EXPECT_EQ(box.selectedText(), reference.selectedText());

    QIntValidator validator(0, 20);
    box.setValidator(&validator);
    reference.setValidator(&validator);
    actual.clear();
    expected.clear();
    box.setValue(123);
    reference.setText(QStringLiteral("123"));
    EXPECT_EQ(actual, expected);

    actual.clear();
    box.setValue(123);
    EXPECT_TRUE(actual.isEmpty());
    {
        const QSignalBlocker blocker(&box);
        box.setValue(7);
    }
    EXPECT_TRUE(actual.isEmpty());
}

TEST_F(NumberBoxTest, Contract_FormattingPreservesQtModifiedAndUndoState)
{
    NumberBox box;
    QLineEdit reference;
    QList<bool> actualModified;
    QList<bool> expectedModified;
    QObject::connect(&box, &QLineEdit::textChanged, &box, [&]() { actualModified.append(box.isModified()); });
    QObject::connect(&reference, &QLineEdit::textChanged, &reference, [&]() {
        expectedModified.append(reference.isModified());
    });

    for (double value : {12.0, 12.0, 34.0}) {
        box.setModified(true);
        reference.setModified(true);
        box.setValue(value);
        reference.setText(QString::number(value));
        EXPECT_EQ(box.isModified(), reference.isModified());
        EXPECT_FALSE(box.isModified());
        EXPECT_EQ(actualModified, expectedModified);
    }

    box.insert(QStringLiteral("5"));
    reference.insert(QStringLiteral("5"));
    ASSERT_TRUE(box.isModified());
    ASSERT_TRUE(box.isUndoAvailable());
    box.setValue(7);
    reference.setText(QStringLiteral("7"));
    EXPECT_EQ(box.isModified(), reference.isModified());
    EXPECT_EQ(box.isUndoAvailable(), reference.isUndoAvailable());
    EXPECT_EQ(box.isRedoAvailable(), reference.isRedoAvailable());
    EXPECT_EQ(actualModified, expectedModified);
}

TEST_F(NumberBoxTest, DefaultsAndSizeHint)
{
    NumberBox box(window);

    EXPECT_TRUE(std::isnan(box.value()));
    EXPECT_TRUE(std::isinf(box.minimum()));
    EXPECT_LT(box.minimum(), 0.0);
    EXPECT_TRUE(std::isinf(box.maximum()));
    EXPECT_GT(box.maximum(), 0.0);
    EXPECT_DOUBLE_EQ(box.smallChange(), 1.0);
    EXPECT_DOUBLE_EQ(box.largeChange(), 10.0);
    EXPECT_TRUE(box.header().isEmpty());
    EXPECT_FALSE(box.acceptsExpression());
    EXPECT_EQ(box.spinButtonPlacementMode(), NumberBox::SpinButtonPlacementMode::Hidden);
    EXPECT_EQ(box.spinButtonSize(), QSize(24, 14));
    EXPECT_EQ(box.inlineSpinButtonSize(), QSize(24, 20));
    EXPECT_EQ(box.spinButtonRightMargin(), 4);
    EXPECT_EQ(box.compactSpinButtonReservedWidth(), 14);
    EXPECT_EQ(box.spinButtonSpacing(), 2);
    EXPECT_EQ(box.spinButtonTextGap(), 2);
    EXPECT_EQ(box.spinButtonIconSize(), 10);
    EXPECT_EQ(box.displayPrecision(), -1);
    EXPECT_DOUBLE_EQ(box.formatStep(), 0.0);
    EXPECT_EQ(box.sizeHint().height(), 32);
    EXPECT_GE(box.minimumSizeHint().width(), 124);
}

TEST_F(NumberBoxTest, PropertySignalsAndNaNDedupe)
{
    NumberBox box(window);
    QSignalSpy valueSpy(&box, &NumberBox::valueChanged);
    QSignalSpy minimumSpy(&box, &NumberBox::minimumChanged);
    QSignalSpy maximumSpy(&box, &NumberBox::maximumChanged);
    QSignalSpy smallSpy(&box, &NumberBox::smallChangeChanged);
    QSignalSpy largeSpy(&box, &NumberBox::largeChangeChanged);
    QSignalSpy modeSpy(&box, &NumberBox::spinButtonPlacementModeChanged);

    box.setValue(42.5);
    ASSERT_EQ(valueSpy.count(), 1);
    EXPECT_DOUBLE_EQ(box.value(), 42.5);
    EXPECT_EQ(box.text(), "42.5");

    box.setValue(42.5);
    EXPECT_EQ(valueSpy.count(), 1);

    box.setValue(std::numeric_limits<double>::quiet_NaN());
    EXPECT_EQ(valueSpy.count(), 2);
    EXPECT_TRUE(std::isnan(box.value()));
    EXPECT_TRUE(box.text().isEmpty());

    box.setValue(std::numeric_limits<double>::quiet_NaN());
    EXPECT_EQ(valueSpy.count(), 2);

    box.setMinimum(10);
    box.setMaximum(100);
    box.setSmallChange(2);
    box.setLargeChange(20);
    box.setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    EXPECT_EQ(minimumSpy.count(), 1);
    EXPECT_EQ(maximumSpy.count(), 1);
    EXPECT_EQ(smallSpy.count(), 1);
    EXPECT_EQ(largeSpy.count(), 1);
    EXPECT_EQ(modeSpy.count(), 1);
}

TEST_F(NumberBoxTest, RangeClampAndInvalidSteps)
{
    NumberBox box(window);
    box.setMinimum(10);
    box.setValue(5);
    EXPECT_DOUBLE_EQ(box.value(), 10);
    EXPECT_EQ(box.text(), "10");

    box.setMaximum(100);
    box.setValue(120);
    EXPECT_DOUBLE_EQ(box.value(), 100);
    EXPECT_EQ(box.text(), "100");

    box.setRange(50, 20);
    EXPECT_DOUBLE_EQ(box.minimum(), 50);
    EXPECT_DOUBLE_EQ(box.maximum(), 50);
    EXPECT_DOUBLE_EQ(box.value(), 50);

    box.setSmallChange(4);
    box.setLargeChange(40);
    box.setSmallChange(0);
    box.setLargeChange(-1);
    EXPECT_DOUBLE_EQ(box.smallChange(), 4);
    EXPECT_DOUBLE_EQ(box.largeChange(), 40);
}

TEST_F(NumberBoxTest, ParsesNumbersAndExpressions)
{
    auto* box = new NumberBox(window);
    box->setFixedWidth(220);
    layout->addWidget(box);

    commit(box, "60");
    EXPECT_DOUBLE_EQ(box->value(), 60);
    EXPECT_EQ(box->text(), "60");

    commit(box, "");
    EXPECT_TRUE(std::isnan(box->value()));
    EXPECT_TRUE(box->text().isEmpty());

    commit(box, "1 + 2^2");
    EXPECT_TRUE(std::isnan(box->value()));
    EXPECT_EQ(box->text(), "1 + 2^2");

    box->setAcceptsExpression(true);
    commit(box, "1 + 2^2");
    EXPECT_DOUBLE_EQ(box->value(), 5);
    EXPECT_EQ(box->text(), "5");

    commit(box, "(2 + 3) * -4 / 2");
    EXPECT_DOUBLE_EQ(box->value(), -10);
    EXPECT_EQ(box->text(), "-10");

    commit(box, "4 / 0");
    EXPECT_TRUE(std::isnan(box->value()));
    EXPECT_EQ(box->text(), "4 / 0");

    commit(box, "(1 + 2");
    EXPECT_TRUE(std::isnan(box->value()));
    EXPECT_EQ(box->text(), "(1 + 2");
}

TEST_F(NumberBoxTest, KeyboardAndSpinnerStep)
{
    auto* box = new NumberBox(window);
    box->setFixedWidth(220);
    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    box->setValue(10);
    layout->addWidget(box);
    ASSERT_TRUE(showAndFocus(box));

    QTest::keyClick(box, Qt::Key_Up);
    EXPECT_DOUBLE_EQ(box->value(), 11);
    QTest::keyClick(box, Qt::Key_Down);
    EXPECT_DOUBLE_EQ(box->value(), 10);
    QTest::keyClick(box, Qt::Key_PageUp);
    EXPECT_DOUBLE_EQ(box->value(), 20);
    QTest::keyClick(box, Qt::Key_PageDown);
    EXPECT_DOUBLE_EQ(box->value(), 10);

    auto* upButton = box->findChild<RepeatButton*>("NumberBoxSpinUpButton");
    auto* downButton = box->findChild<RepeatButton*>("NumberBoxSpinDownButton");
    ASSERT_NE(upButton, nullptr);
    ASSERT_NE(downButton, nullptr);
    ASSERT_FALSE(upButton->isHidden());
    ASSERT_FALSE(downButton->isHidden());

    upButton->click();
    EXPECT_DOUBLE_EQ(box->value(), 11);
    downButton->click();
    EXPECT_DOUBLE_EQ(box->value(), 10);
    EXPECT_TRUE(box->hasFocus());
}

TEST_F(NumberBoxTest, SpinButtonsDisableAtRangeEdges)
{
    auto* box = new NumberBox(window);
    box->resize(240, box->sizeHint().height());
    box->setRange(0, 2);
    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    layout->addWidget(box);

    auto* upButton = box->findChild<RepeatButton*>("NumberBoxSpinUpButton");
    auto* downButton = box->findChild<RepeatButton*>("NumberBoxSpinDownButton");
    ASSERT_NE(upButton, nullptr);
    ASSERT_NE(downButton, nullptr);

    box->setValue(0);
    EXPECT_TRUE(upButton->isEnabled());
    EXPECT_FALSE(downButton->isEnabled());

    upButton->click();
    EXPECT_DOUBLE_EQ(box->value(), 1);
    EXPECT_TRUE(upButton->isEnabled());
    EXPECT_TRUE(downButton->isEnabled());

    upButton->click();
    EXPECT_DOUBLE_EQ(box->value(), 2);
    EXPECT_FALSE(upButton->isEnabled());
    EXPECT_TRUE(downButton->isEnabled());

    downButton->click();
    EXPECT_DOUBLE_EQ(box->value(), 1);
    EXPECT_TRUE(upButton->isEnabled());
    EXPECT_TRUE(downButton->isEnabled());

    box->setRange(0, 1);
    EXPECT_FALSE(upButton->isEnabled());
    EXPECT_TRUE(downButton->isEnabled());

    box->setRange(1, 1);
    EXPECT_FALSE(upButton->isEnabled());
    EXPECT_FALSE(downButton->isEnabled());

    box->setValue(std::numeric_limits<double>::quiet_NaN());
    EXPECT_TRUE(upButton->isEnabled());
    EXPECT_TRUE(downButton->isEnabled());

    box->setRange(0, 2);
    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Compact);
    box->setValue(2);
    EXPECT_FALSE(upButton->isEnabled());
    EXPECT_TRUE(downButton->isEnabled());

    box->setValue(0);
    EXPECT_TRUE(upButton->isEnabled());
    EXPECT_FALSE(downButton->isEnabled());
}

TEST_F(NumberBoxTest, NaNStepStartUsesZeroOrNearestBoundary)
{
    NumberBox box(window);
    box.setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);

    box.setValue(std::numeric_limits<double>::quiet_NaN());
    QTest::keyClick(&box, Qt::Key_Up);
    EXPECT_DOUBLE_EQ(box.value(), 1);

    box.setRange(10, 20);
    box.setValue(std::numeric_limits<double>::quiet_NaN());
    QTest::keyClick(&box, Qt::Key_Down);
    EXPECT_DOUBLE_EQ(box.value(), 10);
}

TEST_F(NumberBoxTest, SpinButtonPlacementAndMargins)
{
    auto* box = new NumberBox(window);
    box->resize(240, box->sizeHint().height());
    layout->addWidget(box);
    auto* upButton = box->findChild<RepeatButton*>("NumberBoxSpinUpButton");
    auto* downButton = box->findChild<RepeatButton*>("NumberBoxSpinDownButton");
    ASSERT_NE(upButton, nullptr);
    ASSERT_NE(downButton, nullptr);

    EXPECT_TRUE(upButton->isHidden());
    const int hiddenMargin = box->contentMargins().right();

    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    EXPECT_FALSE(upButton->isHidden());
    EXPECT_FALSE(downButton->isHidden());
    EXPECT_GT(box->contentMargins().right(), hiddenMargin);

    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Compact);
    box->clearFocus();
    QApplication::processEvents();
    EXPECT_FALSE(upButton->isHidden());
    EXPECT_FALSE(downButton->isHidden());
    EXPECT_GT(box->contentMargins().right(), hiddenMargin);

    box->setEnabled(false);
    QApplication::processEvents();
    EXPECT_FALSE(upButton->isEnabled());
    EXPECT_FALSE(downButton->isEnabled());
}

TEST_F(NumberBoxTest, InlineSpinButtonsAreLaidOutHorizontally)
{
    auto* box = new NumberBox(window);
    box->resize(260, box->sizeHint().height());
    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    layout->addWidget(box);

    auto* upButton = box->findChild<RepeatButton*>("NumberBoxSpinUpButton");
    auto* downButton = box->findChild<RepeatButton*>("NumberBoxSpinDownButton");
    ASSERT_NE(upButton, nullptr);
    ASSERT_NE(downButton, nullptr);

    EXPECT_FALSE(upButton->isHidden());
    EXPECT_FALSE(downButton->isHidden());
    EXPECT_EQ(upButton->fluentStyle(), Button::Standard);
    EXPECT_EQ(downButton->fluentStyle(), Button::Standard);
    EXPECT_EQ(upButton->size(), box->inlineSpinButtonSize());
    EXPECT_EQ(downButton->size(), box->inlineSpinButtonSize());
    EXPECT_GT(upButton->height(), box->spinButtonSize().height());
    EXPECT_EQ(upButton->y(), downButton->y());
    EXPECT_EQ(upButton->x(), downButton->x() + downButton->width() + box->spinButtonSpacing());
    EXPECT_EQ(upButton->geometry().right(), box->width() - box->spinButtonRightMargin() - 1);

    const int expectedMargin = ::Spacing::Padding::TextFieldHorizontal + box->spinButtonRightMargin()
        + box->inlineSpinButtonSize().width() * 2 + box->spinButtonSpacing() + box->spinButtonTextGap();
    EXPECT_EQ(box->contentMargins().right(), expectedMargin);
}

TEST_F(NumberBoxTest, CompactSpinButtonsAreVisibleByDefault)
{
    auto* box = new NumberBox(window);
    box->resize(260, box->sizeHint().height());
    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Compact);
    layout->addWidget(box);

    auto* upButton = box->findChild<RepeatButton*>("NumberBoxSpinUpButton");
    auto* downButton = box->findChild<RepeatButton*>("NumberBoxSpinDownButton");
    ASSERT_NE(upButton, nullptr);
    ASSERT_NE(downButton, nullptr);

    EXPECT_FALSE(upButton->isHidden());
    EXPECT_FALSE(downButton->isHidden());
    EXPECT_EQ(upButton->fluentStyle(), Button::Standard);
    EXPECT_EQ(downButton->fluentStyle(), Button::Standard);
    EXPECT_EQ(upButton->size(), box->spinButtonSize());
    EXPECT_EQ(downButton->size(), box->spinButtonSize());
    EXPECT_EQ(upButton->x(), downButton->x());
    EXPECT_EQ(downButton->y(), upButton->y() + upButton->height());
    EXPECT_GT(upButton->y(), 0);
    EXPECT_LT(downButton->geometry().bottom(), box->height() - 1);

    const int expectedMargin = ::Spacing::Padding::TextFieldHorizontal + box->spinButtonRightMargin()
        + box->spinButtonSize().width() + box->spinButtonTextGap();
    EXPECT_EQ(box->contentMargins().right(), expectedMargin);

    ASSERT_TRUE(showAndFocus(box));
    box->clearFocus();
    QApplication::processEvents();
    EXPECT_FALSE(upButton->isHidden());
    EXPECT_FALSE(downButton->isHidden());
}

TEST_F(NumberBoxTest, ConfigurableSpinButtonMetrics)
{
    auto* box = new NumberBox(window);
    box->resize(260, box->sizeHint().height());
    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    layout->addWidget(box);

    auto* upButton = box->findChild<RepeatButton*>("NumberBoxSpinUpButton");
    auto* downButton = box->findChild<RepeatButton*>("NumberBoxSpinDownButton");
    ASSERT_NE(upButton, nullptr);
    ASSERT_NE(downButton, nullptr);

    QSignalSpy sizeSpy(box, &NumberBox::spinButtonSizeChanged);
    QSignalSpy inlineSizeSpy(box, &NumberBox::inlineSpinButtonSizeChanged);
    QSignalSpy marginSpy(box, &NumberBox::spinButtonRightMarginChanged);
    QSignalSpy reservedSpy(box, &NumberBox::compactSpinButtonReservedWidthChanged);
    QSignalSpy spacingSpy(box, &NumberBox::spinButtonSpacingChanged);
    QSignalSpy gapSpy(box, &NumberBox::spinButtonTextGapChanged);
    QSignalSpy iconSpy(box, &NumberBox::spinButtonIconSizeChanged);

    box->setInlineSpinButtonSize(QSize(28, 20));
    EXPECT_EQ(inlineSizeSpy.count(), 1);
    EXPECT_EQ(box->inlineSpinButtonSize(), QSize(28, 20));
    EXPECT_EQ(upButton->size(), QSize(28, 20));
    EXPECT_EQ(downButton->size(), QSize(28, 20));
    EXPECT_EQ(upButton->y(), downButton->y());
    EXPECT_EQ(upButton->x(), downButton->x() + downButton->width() + box->spinButtonSpacing());

    int expectedMargin = ::Spacing::Padding::TextFieldHorizontal + box->spinButtonRightMargin()
        + box->inlineSpinButtonSize().width() * 2 + box->spinButtonSpacing() + box->spinButtonTextGap();
    EXPECT_EQ(box->contentMargins().right(), expectedMargin);

    box->setSpinButtonSize(QSize(28, 12));
    EXPECT_EQ(sizeSpy.count(), 1);
    EXPECT_EQ(box->spinButtonSize(), QSize(28, 12));
    EXPECT_EQ(upButton->size(), QSize(28, 20));
    EXPECT_EQ(downButton->size(), QSize(28, 20));

    box->setSpinButtonRightMargin(8);
    box->setSpinButtonSpacing(4);
    box->setSpinButtonTextGap(6);
    EXPECT_EQ(marginSpy.count(), 1);
    EXPECT_EQ(spacingSpy.count(), 1);
    EXPECT_EQ(gapSpy.count(), 1);
    expectedMargin = ::Spacing::Padding::TextFieldHorizontal + 8 + 28 * 2 + 4 + 6;
    EXPECT_EQ(box->contentMargins().right(), expectedMargin);

    box->setSpinButtonIconSize(12);
    EXPECT_EQ(iconSpy.count(), 1);
    EXPECT_EQ(box->spinButtonIconSize(), 12);

    box->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Compact);
    box->clearFocus();
    EXPECT_EQ(upButton->size(), QSize(28, 12));
    EXPECT_EQ(downButton->size(), QSize(28, 12));
    box->setCompactSpinButtonReservedWidth(20);
    EXPECT_EQ(reservedSpy.count(), 1);
    EXPECT_EQ(box->compactSpinButtonReservedWidth(), 20);
    expectedMargin = ::Spacing::Padding::TextFieldHorizontal + 8 + 28 + 6;
    EXPECT_EQ(box->contentMargins().right(), expectedMargin);

    box->setSpinButtonSize(QSize(0, 12));
    box->setInlineSpinButtonSize(QSize(0, 20));
    box->setSpinButtonIconSize(0);
    EXPECT_EQ(sizeSpy.count(), 1);
    EXPECT_EQ(inlineSizeSpy.count(), 1);
    EXPECT_EQ(iconSpy.count(), 1);
}

TEST_F(NumberBoxTest, FormattingPrecisionAndFormatStep)
{
    auto* box = new NumberBox(window);
    box->setFixedWidth(220);
    layout->addWidget(box);

    box->setDisplayPrecision(2);
    box->setValue(3);
    EXPECT_DOUBLE_EQ(box->value(), 3);
    EXPECT_EQ(box->text(), "3.00");

    box->setFormatStep(0.25);
    commit(box, "1.13");
    EXPECT_DOUBLE_EQ(box->value(), 1.25);
    EXPECT_EQ(box->text(), "1.25");

    box->setFormatStep(-1);
    EXPECT_DOUBLE_EQ(box->formatStep(), 0.0);
}

TEST_F(NumberBoxTest, HeaderSizeHint)
{
    NumberBox box(window);
    EXPECT_EQ(box.sizeHint().height(), 32);
    box.setHeader("Amount");
    EXPECT_EQ(box.sizeHint().height(), 60);
    EXPECT_EQ(box.minimumSizeHint().height(), 60);
}

TEST_F(NumberBoxTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }

    using Edge = AnchorLayout::Edge;
    window->setFixedSize(620, 560);

    auto* title = new Label("NumberBox", window);
    title->setFluentTypography(Typography::FontRole::Subtitle);
    title->anchors()->top = {window, Edge::Top, 28};
    title->anchors()->left = {window, Edge::Left, 40};
    layout->addWidget(title);

    auto* equation = new NumberBox(window);
    equation->setHeader("Equation");
    equation->setPlaceholderText("1 + 2^2");
    equation->setAcceptsExpression(true);
    equation->anchors()->top = {title, Edge::Bottom, 18};
    equation->anchors()->left = {window, Edge::Left, 40};
    equation->anchors()->right = {window, Edge::Right, -40};
    layout->addWidget(equation);

    auto* inlineSpinner = new NumberBox(window);
    inlineSpinner->setHeader("Inline spinner");
    inlineSpinner->setValue(50);
    inlineSpinner->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    inlineSpinner->anchors()->top = {equation, Edge::Bottom, 20};
    inlineSpinner->anchors()->left = {window, Edge::Left, 40};
    inlineSpinner->anchors()->right = {window, Edge::Right, -40};
    layout->addWidget(inlineSpinner);

    auto* compactSpinner = new NumberBox(window);
    compactSpinner->setHeader("Compact spinner");
    compactSpinner->setValue(12);
    compactSpinner->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Compact);
    compactSpinner->anchors()->top = {inlineSpinner, Edge::Bottom, 20};
    compactSpinner->anchors()->left = {window, Edge::Left, 40};
    compactSpinner->anchors()->right = {window, Edge::Right, -40};
    layout->addWidget(compactSpinner);

    auto* amount = new NumberBox(window);
    amount->setHeader("Formatted amount");
    amount->setDisplayPrecision(2);
    amount->setFormatStep(0.25);
    amount->setValue(1.13);
    amount->anchors()->top = {compactSpinner, Edge::Bottom, 20};
    amount->anchors()->left = {window, Edge::Left, 40};
    amount->anchors()->right = {window, Edge::Right, -40};
    layout->addWidget(amount);

    auto* disabled = new NumberBox(window);
    disabled->setHeader("Disabled");
    disabled->setValue(100);
    disabled->setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Inline);
    disabled->setEnabled(false);
    disabled->anchors()->top = {amount, Edge::Bottom, 20};
    disabled->anchors()->left = {window, Edge::Left, 40};
    disabled->anchors()->right = {window, Edge::Right, -40};
    layout->addWidget(disabled);

    auto* themeButton = new Button("Switch Theme", window);
    themeButton->setFluentStyle(Button::Accent);
    themeButton->setFixedSize(120, 32);
    themeButton->anchors()->bottom = {window, Edge::Bottom, -28};
    themeButton->anchors()->right = {window, Edge::Right, -40};
    layout->addWidget(themeButton);

    QObject::connect(themeButton, &Button::clicked, []() {
        fluent::FluentElement::setTheme(fluent::FluentElement::currentTheme() == fluent::FluentElement::Light
                ? fluent::FluentElement::Dark
                : fluent::FluentElement::Light);
    });

    window->show();
    QTimer::singleShot(0, [equation]() {
        equation->setFocus(Qt::OtherFocusReason);
        QTest::keyClicks(equation, "1 + 2^2");
    });
    qApp->exec();
}

TEST_F(NumberBoxTest, Contract_ScrubbingExtremeFiniteValuesCannotProduceNaN)
{
    NumberBox box;
    box.resize(400, 32);
    box.setValue(1e308);
    box.setScrubbingEnabled(true);
    box.setScrubSensitivity(std::numeric_limits<double>::max());
    box.show();
    QApplication::processEvents();
    const QPoint handle = box.scrubHandleRect().center();
    QTest::mousePress(&box, Qt::LeftButton, Qt::NoModifier, handle);
    moveScrubPointer(&box, handle + QPoint(30, 0));
    EXPECT_TRUE(std::isfinite(box.value()));
    moveScrubPointer(&box, handle - QPoint(30, 0));
    EXPECT_TRUE(std::isfinite(box.value()));
    QTest::keyClick(&box, Qt::Key_Escape);
    QTest::mouseRelease(&box, Qt::LeftButton, Qt::NoModifier, handle);
    EXPECT_EQ(box.value(), 1e308);
}

TEST_F(NumberBoxTest, Contract_TinyAndLargeRepresentableChangesNotify)
{
    NumberBox box;
    box.setValue(1e-20);
    QSignalSpy changed(&box, &NumberBox::valueChanged);
    box.setValue(2e-20);
    EXPECT_EQ(changed.count(), 1);
    box.setValue(1e18);
    changed.clear();
    box.setValue(1e18 + 128);
    EXPECT_EQ(box.value(), 1e18 + 128);
    EXPECT_EQ(changed.count(), 1);
}

TEST_F(NumberBoxTest, Contract_ExplicitCompactHeightSurvivesShowResizeAndUpdates)
{
    NumberBox box;
    box.resize(220, 32);
    box.setFixedHeight(26);
    EXPECT_EQ(box.height(), 26);

    box.show();
    QApplication::processEvents();
    EXPECT_EQ(box.height(), 26);

    box.setFixedHeight(24);
    QApplication::processEvents();
    EXPECT_EQ(box.height(), 24);

    box.setTrailingText(QStringLiteral("px"));
    QFont customFont = box.font();
    customFont.setPointSize(9);
    box.setFont(customFont);
    box.setLayoutDirection(Qt::RightToLeft);
    box.onThemeUpdated();
    QApplication::processEvents();
    EXPECT_EQ(box.height(), 24);
    box.setLayoutDirection(Qt::LeftToRight);
    box.setTrailingText(QString());

    box.setValue(42);
    box.setFocus();
    QApplication::processEvents();
    auto* clearButton = box.findChild<Button*>(QStringLiteral("fluentLineEditClearButton"));
    ASSERT_NE(clearButton, nullptr);
    EXPECT_TRUE(clearButton->isVisible());
    EXPECT_LE(clearButton->height(), 22);
    EXPECT_GE(clearButton->geometry().top(), 1);
    EXPECT_LE(clearButton->geometry().bottom(), box.height() - 2);
    EXPECT_TRUE(box.rect().contains(clearButton->geometry()));

    auto* upButton = box.findChild<RepeatButton*>(QStringLiteral("NumberBoxSpinUpButton"));
    auto* downButton = box.findChild<RepeatButton*>(QStringLiteral("NumberBoxSpinDownButton"));
    ASSERT_NE(upButton, nullptr);
    ASSERT_NE(downButton, nullptr);
    for (const auto mode : {NumberBox::SpinButtonPlacementMode::Inline, NumberBox::SpinButtonPlacementMode::Split,
             NumberBox::SpinButtonPlacementMode::Compact}) {
        SCOPED_TRACE(static_cast<int>(mode));
        box.setSpinButtonPlacementMode(mode);
        QApplication::processEvents();
        EXPECT_EQ(box.height(), 24);
        EXPECT_GE(upButton->geometry().top(), 1);
        EXPECT_LE(upButton->geometry().bottom(), box.height() - 2);
        EXPECT_GE(downButton->geometry().top(), 1);
        EXPECT_LE(downButton->geometry().bottom(), box.height() - 2);
    }

    box.setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Hidden);
    box.setScrubbingEnabled(true);
    QApplication::processEvents();
    const QRect handle = box.scrubHandleRect();
    EXPECT_TRUE(box.rect().contains(handle));
    EXPECT_NEAR(QRectF(handle).center().y(), QRectF(box.rect()).center().y(), 1.0);

    box.setScrubbingEnabled(false);
    QImage focused(box.size(), QImage::Format_ARGB32_Premultiplied);
    focused.fill(Qt::transparent);
    box.render(&focused);
    const QColor accent = box.themeColors().accentDefault;
    bool sawFocusAccentOnBottomEdge = false;
    for (int x = 16; x < box.width() - 16; ++x) {
        const QColor pixel = focused.pixelColor(x, box.height() - 2);
        if (qAbs(pixel.red() - accent.red()) <= 25 && qAbs(pixel.green() - accent.green()) <= 25
            && qAbs(pixel.blue() - accent.blue()) <= 25) {
            sawFocusAccentOnBottomEdge = true;
            break;
        }
    }
    EXPECT_TRUE(sawFocusAccentOnBottomEdge);
    box.close();

    QWidget host;
    auto* vLayout = new QVBoxLayout(&host);
    vLayout->setContentsMargins(0, 0, 0, 0);
    auto* layoutBox = new NumberBox(&host);
    layoutBox->setFixedHeight(24);
    vLayout->addWidget(layoutBox);
    host.resize(260, 80);
    host.show();
    QApplication::processEvents();
    EXPECT_EQ(layoutBox->height(), 24);
    host.close();

    NumberBox autoBox;
    EXPECT_EQ(autoBox.height(), 32);
    autoBox.setHeader(QStringLiteral("Amount"));
    EXPECT_EQ(autoBox.height(), 60);
    autoBox.setHeader(QString());
    EXPECT_EQ(autoBox.height(), 32);

    NumberBox unconstrainedBox;
    unconstrainedBox.setMinimumHeight(0);
    unconstrainedBox.setMaximumHeight(QWIDGETSIZE_MAX);
    unconstrainedBox.resize(220, 24);
    unconstrainedBox.show();
    QApplication::processEvents();
    EXPECT_EQ(unconstrainedBox.height(), 24);
    unconstrainedBox.close();
}

TEST_F(NumberBoxTest, Contract_NumericInputOnlyFiltersTypingAndPreservesCustomValidator)
{
    NumberBox box(window);
    EXPECT_FALSE(box.isNumericInputOnly());

    QSignalSpy modeSpy(&box, &NumberBox::numericInputOnlyChanged);
    QSignalSpy rejectedSpy(&box, &QLineEdit::inputRejected);
    box.setNumericInputOnly(true);
    box.setNumericInputOnly(true);
    EXPECT_TRUE(box.isNumericInputOnly());
    EXPECT_EQ(modeSpy.count(), 1);
    EXPECT_NE(box.validator(), nullptr);

    ASSERT_TRUE(showAndFocus(&box));
    QTest::keyClicks(&box, QStringLiteral("abc"));
    EXPECT_TRUE(box.text().isEmpty());
    EXPECT_GT(rejectedSpy.count(), 0);

    rejectedSpy.clear();
    QTest::keyClicks(&box, QStringLiteral("-12.5"));
    EXPECT_EQ(box.text(), QStringLiteral("-12.5"));
    EXPECT_EQ(rejectedSpy.count(), 0);

    QTest::keyClicks(&box, QStringLiteral(".a "));
    EXPECT_EQ(box.text(), QStringLiteral("-12.5"));
    EXPECT_EQ(rejectedSpy.count(), 3);

    QTest::keyClick(&box, Qt::Key_Return);
    EXPECT_DOUBLE_EQ(box.value(), -12.5);

    box.selectAll();
    QTest::keyClicks(&box, QStringLiteral("1.25e-3"));
    EXPECT_EQ(box.text(), QStringLiteral("1.25e-3"));
    box.selectAll();
    QTest::keyClicks(&box, QStringLiteral("1e2"));
    rejectedSpy.clear();
    QTest::keyClicks(&box, QStringLiteral(".5"));
    EXPECT_EQ(box.text(), QStringLiteral("1e25"));
    EXPECT_EQ(rejectedSpy.count(), 1);

    box.selectAll();
    QTest::keyClicks(&box, QStringLiteral("1.25e-3"));
    QTest::keyClick(&box, Qt::Key_Return);
    EXPECT_DOUBLE_EQ(box.value(), 0.00125);

    box.setEmptyAllowed(false);
    box.selectAll();
    QTest::keyClick(&box, Qt::Key_Backspace);
    EXPECT_TRUE(box.text().isEmpty());
    box.setEmptyAllowed(true);

    rejectedSpy.clear();
    box.setValue(1e-20);
    box.setValue(std::numeric_limits<double>::quiet_NaN());
    EXPECT_EQ(rejectedSpy.count(), 0);

    box.setAcceptsExpression(true);
    box.clear();
    rejectedSpy.clear();
    QTest::keyClicks(&box, QStringLiteral("(1 + 2^2) * 3"));
    EXPECT_EQ(box.text(), QStringLiteral("(1 + 2^2) * 3"));
    EXPECT_EQ(rejectedSpy.count(), 0);
    QTest::keyClicks(&box, QStringLiteral("x"));
    EXPECT_EQ(box.text(), QStringLiteral("(1 + 2^2) * 3"));
    EXPECT_EQ(rejectedSpy.count(), 1);
    QTest::keyClick(&box, Qt::Key_Return);
    EXPECT_DOUBLE_EQ(box.value(), 15.0);

    box.setNumericInputOnly(false);
    EXPECT_EQ(modeSpy.count(), 2);
    EXPECT_EQ(box.validator(), nullptr);
    box.clear();
    QTest::keyClicks(&box, QStringLiteral("abc"));
    EXPECT_EQ(box.text(), QStringLiteral("abc"));

    QIntValidator custom(0, 100);
    box.setValidator(&custom);
    box.setNumericInputOnly(true);
    EXPECT_EQ(box.validator(), &custom);
    box.setNumericInputOnly(false);
    EXPECT_EQ(box.validator(), &custom);
}

TEST_F(NumberBoxTest, Contract_CompactLayoutKeepsCallerMarginsAndFont)
{
    NumberBox box;
    box.setFixedSize(240, 24);
    ASSERT_TRUE(showAndFocus(&box));
    const QMargins customMargins(19, 2, 31, 3);
    box.setContentMargins(customMargins);
    QSignalSpy marginsChanged(&box, &LineEdit::contentMarginsChanged);
    QFont font = box.font();
    font.setPixelSize(28);
    box.setFont(font);
    box.setFixedWidth(241);
    box.setTrailingText(QStringLiteral("kg"));
    box.setReadOnly(true);
    box.setReadOnly(false);
    EXPECT_EQ(box.height(), 24);
    EXPECT_EQ(box.font().pixelSize(), 28);
    EXPECT_EQ(box.contentMargins(), customMargins);
    EXPECT_EQ(marginsChanged.count(), 0);
    box.setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Compact);
    EXPECT_EQ(box.contentMargins().top(), 2);
    EXPECT_EQ(box.contentMargins().left(), 19);
    box.setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Hidden);
    EXPECT_EQ(box.contentMargins(), customMargins);
    EXPECT_EQ(box.font().pixelSize(), 28);
}

TEST_F(NumberBoxTest, Contract_HeaderYieldsToEditableRowWithinExplicitHeightBounds)
{
    NumberBox automatic;
    automatic.setHeader(QStringLiteral("Amount"));
    EXPECT_FALSE(automatic.testAttribute(Qt::WA_Resized));
    automatic.show();
    QApplication::processEvents();
    const QSize firstShowSize = automatic.size();
    automatic.adjustSize();
    EXPECT_EQ(firstShowSize, automatic.size());
    automatic.close();

    NumberBox explicitWidth;
    explicitWidth.resize(317, explicitWidth.height());
    explicitWidth.setHeader(QStringLiteral("Amount"));
    explicitWidth.show();
    QApplication::processEvents();
    EXPECT_EQ(explicitWidth.width(), 317);
    explicitWidth.close();

    NumberBox box;
    const int preferred = box.sizeHint().height();
    box.setFixedHeight(preferred);
    box.setHeader(QStringLiteral("Amount"));
    EXPECT_EQ(box.height(), preferred);
    EXPECT_GT(box.sizeHint().height(), preferred);
    box.setValue(42);
    box.setClearButtonFocusPolicy(Qt::TabFocus);
    ASSERT_TRUE(showAndFocus(&box));
    auto* clear = box.findChild<Button*>(QStringLiteral("fluentLineEditClearButton"));
    auto* up = box.findChild<RepeatButton*>(QStringLiteral("NumberBoxSpinUpButton"));
    auto* down = box.findChild<RepeatButton*>(QStringLiteral("NumberBoxSpinDownButton"));
    ASSERT_TRUE(clear && up && down);
    box.setTextMargins(2, 1, 3, 4);
    for (const int compact : {24, 26, 32}) {
        box.setFixedHeight(compact);
        EXPECT_EQ(box.header(), QStringLiteral("Amount"));
        EXPECT_EQ(box.text(), QStringLiteral("42"));
        EXPECT_EQ(box.textMargins(), QMargins(2, 1, 3, 4));
        EXPECT_TRUE(clear->isVisible());
        EXPECT_TRUE(box.rect().contains(clear->geometry()));
        EXPECT_EQ(box.childAt(clear->geometry().center()), clear);
        for (const auto mode : {NumberBox::SpinButtonPlacementMode::Inline, NumberBox::SpinButtonPlacementMode::Split,
                 NumberBox::SpinButtonPlacementMode::Compact}) {
            box.setSpinButtonPlacementMode(mode);
            EXPECT_TRUE(box.rect().contains(up->geometry()));
            EXPECT_TRUE(box.rect().contains(down->geometry()));
            EXPECT_FALSE(clear->isVisible());
        }
        box.setSpinButtonPlacementMode(NumberBox::SpinButtonPlacementMode::Hidden);
        box.setFixedHeight(box.sizeHint().height());
        EXPECT_EQ(box.textMargins(), QMargins(2, 1, 3, 4));
        EXPECT_GE(clear->geometry().top(), box.height() - preferred);
        EXPECT_EQ(box.childAt(QPoint(clear->geometry().center().x(), 12)), nullptr);
    }

    NumberBox bounded;
    bounded.setMaximumHeight(48);
    bounded.setHeader(QStringLiteral("Amount"));
    EXPECT_EQ(bounded.height(), 48);
    bounded.setHeader({});
    EXPECT_EQ(bounded.height(), preferred);
    bounded.setMinimumHeight(25);
    bounded.setMaximumHeight(QWIDGETSIZE_MAX);
    bounded.setHeader(QStringLiteral("Amount"));
    EXPECT_EQ(bounded.height(), bounded.sizeHint().height());
}

TEST_F(NumberBoxTest, Contract_NumericFilterResumesAfterRemovingOrDestroyingBorrowedValidator)
{
    NumberBox box;
    ASSERT_TRUE(showAndFocus(&box));
    QSignalSpy mode(&box, &NumberBox::numericInputOnlyChanged);
    QSignalSpy rejected(&box, &QLineEdit::inputRejected);
    QIntValidator first(0, 9);
    box.setValidator(&first);
    box.setNumericInputOnly(true);
    EXPECT_EQ(box.validator(), &first);
    box.setValidator(nullptr);
    const auto* builtin = box.validator();
    ASSERT_NE(builtin, nullptr);
    box.insert(QStringLiteral("abc"));
    EXPECT_TRUE(box.text().isEmpty());
    {
        QIntValidator replacement(0, 20);
        box.setValidator(&replacement);
        ASSERT_EQ(box.validator(), &replacement);
    }
    EXPECT_EQ(box.validator(), builtin);
    QInputMethodEvent ime;
    ime.setCommitString(QStringLiteral("abc"));
    QApplication::sendEvent(&box, &ime);
    EXPECT_TRUE(box.text().isEmpty());

    QLineEdit* base = &box;
    base->setValidator(nullptr);
    QTest::keyClicks(&box, QStringLiteral("x3"));
    EXPECT_EQ(box.text(), QStringLiteral("3"));
    EXPECT_EQ(box.validator(), builtin);
    base->setValidator(nullptr);
    box.setNumericInputOnly(true);
    EXPECT_EQ(box.validator(), builtin);
    EXPECT_EQ(mode.count(), 1);
    EXPECT_EQ(rejected.count(), 3);
    box.setValidator(&first);
    box.setNumericInputOnly(false);
    EXPECT_EQ(box.validator(), &first);
    box.setValidator(nullptr);
    EXPECT_EQ(box.validator(), nullptr);
}
