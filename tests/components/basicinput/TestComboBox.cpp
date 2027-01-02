#include <gtest/gtest.h>
#include <utility>

#include "components/textfields/LineEdit.h"
#include "components/textfields/Label.h"

#include <QAction>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QImage>
#include <QItemSelectionModel>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMoveEvent>
#include <QPixmap>
#include <QPointer>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QStringListModel>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QtMath>
#include <QtTest/QTest>

#include "components/basicinput/Button.h"
#include "components/basicinput/ComboBox.h"
#include "components/collections/ListView.h"
#include "components/dialogs_flyouts/Flyout.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/ThemeRegistry.h"
#include "components/menus_toolbars/Menu.h"
#include "components/scrolling/ScrollBar.h"
#include "design/Typography.h"
#include "QtTestEnvironment.h"
#include "QtFontComparison.h"
#include "ControlSurfaceTestUtils.h"

using namespace fluent;
using namespace fluent::basicinput;

namespace {

class LayoutRequestCounter : public QObject {
public:
    int requests = 0;

private:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::LayoutRequest)
            ++requests;
        return false;
    }
};

} // namespace

TEST(ComboBoxTrailingContentTest, ItemWidthReusesMeasurementsUntilModelOrFontChanges)
{
    class CountingModel final : public QStandardItemModel {
    public:
        mutable int reads = 0;
        QVariant data(const QModelIndex& index, int role) const override
        {
            if (role == Qt::DisplayRole || role == Qt::EditRole)
                ++reads;
            return QStandardItemModel::data(index, role);
        }
    } model;
    const QString wide(80, QLatin1Char('W'));
    for (int row = 0; row < 40; ++row)
        model.appendRow({new QStandardItem("Short"), new QStandardItem(wide)});
    model.setData(model.index(3, 0), QStringLiteral("Other"));
    QStringListModel replacement(QStringList{"Short"});
    ComboBox field;
    field.setModel(&model);
    const int small = field.sizeHint().width();
    model.reads = 0;
    EXPECT_EQ(field.sizeHint().width(), small);
    EXPECT_EQ(model.reads, 0);
    field.setCurrentIndex(3);
    model.reads = 0;
    EXPECT_EQ(field.sizeHint().width(), small);
    EXPECT_EQ(model.reads, 0);
    model.setData(model.index(37, 0), wide);
    const int large = field.sizeHint().width();
    EXPECT_GT(large, small);
    model.removeRow(37);
    EXPECT_EQ(field.sizeHint().width(), small);
    field.setModelColumn(1);
    EXPECT_EQ(field.sizeHint().width(), large);
    QFont font = field.font();
    font.setPixelSize(50);
    field.setFont(font);
    EXPECT_GT(field.sizeHint().width(), large);
    field.setModelColumn(0);
    field.setModel(&replacement);
    const int initial = field.sizeHint().width();
    replacement.setStringList({wide});
    EXPECT_GT(field.sizeHint().width(), initial);
}

TEST(ComboBoxTrailingContentTest, EditableFieldStopsPostingLayoutRequestsWhenIdle)
{
    LayoutRequestCounter counter;
    ComboBox combo;
    combo.addItems({"12", "14"});
    combo.resize(240, combo.height());
    combo.setEditable(true);
    combo.installEventFilter(&counter);
    combo.show();

    for (const QString& suffix : {QString(), QStringLiteral("pt"), QString()}) {
        SCOPED_TRACE(suffix.toStdString());
        combo.setTrailingText(suffix);
        for (int turn = 0; turn < 20; ++turn)
            QApplication::processEvents();
        counter.requests = 0;
        for (int turn = 0; turn < 100; ++turn)
            QApplication::processEvents();
        EXPECT_EQ(counter.requests, 0);
    }
}

TEST(ComboBoxTrailingContentTest, TallerSuffixStillGrowsEditableFieldAfterSameTurnWidthChange)
{
    ComboBox combo;
    combo.addItems({"12", "14"});
    combo.resize(240, combo.height());
    combo.setEditable(true);
    auto* suffix = new QLabel("unit", &combo);
    suffix->setTextFormat(Qt::PlainText);
    ASSERT_TRUE(combo.setTrailingWidget(suffix, WidgetOwnership::Owned));
    combo.show();
    QApplication::processEvents();
    const int initialHeight = combo.height();

    suffix->setText("unit\nunit\nunit\nunit");
    combo.resize(combo.width() + 1, initialHeight);
    for (int turn = 0; turn < 5; ++turn)
        QApplication::processEvents();

    ASSERT_GT(combo.sizeHint().height(), initialHeight);
    EXPECT_EQ(combo.height(), combo.sizeHint().height());
    EXPECT_GE(suffix->height(), suffix->sizeHint().height());
}

TEST(ComboBoxTrailingContentTest, BothModesAndNativeGeometryChangesKeepSuffixOutsideEditor)
{
    for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        ComboBox combo;
        combo.setLayoutDirection(direction);
        combo.addItems({"12", "14", "16"});
        combo.resize(220, 32);
        combo.setTrailingText("pt");
        combo.show();
        QApplication::processEvents();
        auto* suffix = combo.findChild<fluent::textfields::Label*>("fluentFieldTrailingText");
        ASSERT_NE(suffix, nullptr);
        EXPECT_FALSE(suffix->isTextElided());
        const QRect suffixGeometry = suffix->geometry();
        combo.setEditable(true);
        auto* editor = combo.lineEdit();
        ASSERT_NE(editor, nullptr);
        const QRect editorGeometry = editor->geometry();
        EXPECT_FALSE(editorGeometry.intersects(suffixGeometry));
        for (int index : {1, 1, 0}) {
            combo.setCurrentIndex(index);
            EXPECT_EQ(editor->geometry(), editorGeometry);
            EXPECT_EQ(suffix->geometry(), suffixGeometry);
        }
        combo.setItemText(0, "13.5");
        combo.removeItem(0);
        EXPECT_EQ(editor->geometry(), editorGeometry);
        auto* replacement = new QLineEdit;
        replacement->setTextMargins(2, 0, 3, 0);
        combo.setLineEdit(replacement);
        EXPECT_FALSE(replacement->geometry().intersects(suffixGeometry));
        EXPECT_EQ(replacement->textMargins(), QMargins(2, 0, 3, 0));
        combo.setEditable(false);
        EXPECT_EQ(suffix->geometry(), suffixGeometry);
        EXPECT_EQ(suffix->text(), QString("pt"));
    }
}

TEST(ComboBoxTrailingContentTest, CustomActionDoesNotOpenPopupOrFollowEditorLifetime)
{
    ComboBox combo;
    combo.addItems({"12", "14"});
    combo.resize(240, 32);
    QPointer<Button> action = new Button("Reset");
    action->setFixedSize(48, 24);
    ASSERT_TRUE(combo.setTrailingWidget(action, WidgetOwnership::Borrowed));
    combo.setEditable(true);
    EXPECT_FALSE(combo.setTrailingWidget(combo.lineEdit(), WidgetOwnership::Owned));
    combo.setEditable(false);
    ASSERT_FALSE(action.isNull());
    combo.show();
    QApplication::processEvents();
    QSignalSpy clicked(action, &Button::clicked);
    QTest::mouseClick(action, Qt::LeftButton);
    EXPECT_EQ(clicked.count(), 1);
    EXPECT_EQ(combo.currentIndex(), 0);
    for (auto* widget : QApplication::allWidgets()) {
        auto* popup = qobject_cast<fluent::dialogs_flyouts::Flyout*>(widget);
        if (popup && popup->anchor() == &combo)
            EXPECT_FALSE(popup->isOpen());
    }
    combo.releaseTrailingWidget();
    EXPECT_EQ(action->parentWidget(), nullptr);
    delete action.data();
}

TEST(ComboBoxTrailingContentTest, AccessibilityExposesHostedActionAndActualPopupState)
{
    for (bool editable : {false, true}) {
        ComboBox combo;
        combo.setAccessibleName("Size");
        combo.addItems({"12", "14"});
        combo.setEditable(editable);
        auto* accessible = QAccessible::queryAccessibleInterface(&combo);
        ASSERT_NE(accessible, nullptr);
        auto* action = new Button("Reset");
        action->setAccessibleName("Reset size");
        action->setFocusPolicy(Qt::StrongFocus);
        action->setFixedSize(48, 24);
        ASSERT_TRUE(combo.setTrailingWidget(action, WidgetOwnership::Owned));
        combo.resize(240, 32);
        combo.show();
        QApplication::processEvents();
        auto* child = QAccessible::queryAccessibleInterface(action);
        ASSERT_NE(child, nullptr);
        EXPECT_GE(accessible->indexOfChild(child), 0);
        EXPECT_EQ(accessible->role(), QAccessible::ComboBox);
        EXPECT_EQ(accessible->text(QAccessible::Name), QString("Size"));
        EXPECT_EQ(accessible->text(QAccessible::Value), QString("12"));
        EXPECT_EQ(accessible->state().editable, editable);
        EXPECT_EQ(child->text(QAccessible::Name), QString("Reset size"));
        accessible->actionInterface()->doAction(QAccessibleActionInterface::showMenuAction());
        QApplication::processEvents();
        EXPECT_TRUE(accessible->state().expanded);
        const auto controlled = accessible->relations(QAccessible::Controller);
        ASSERT_FALSE(controlled.isEmpty());
        ASSERT_NE(controlled.last().first, nullptr);
        auto* popup = qobject_cast<QWidget*>(controlled.last().first->object());
        ASSERT_NE(popup, nullptr);
        auto* options = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
        ASSERT_NE(options, nullptr);
        auto* optionsAccessible = QAccessible::queryAccessibleInterface(options);
        ASSERT_NE(optionsAccessible, nullptr);
        EXPECT_EQ(optionsAccessible->text(QAccessible::Name), QString("Options"));
        combo.hidePopup();
        EXPECT_FALSE(accessible->state().expanded);
        EXPECT_TRUE(accessible->state().collapsed);
        QApplication::setActiveWindow(&combo);
        action->setFocus(Qt::TabFocusReason);
        ASSERT_TRUE(QTest::qWaitFor([action] { return action->hasFocus(); }, 1000));
        ASSERT_NE(accessible->focusChild(), nullptr);
        EXPECT_EQ(accessible->focusChild()->object(), action);
    }
}

TEST(ComboBoxSurfaceTest, Contract_UnfocusedFrameOmitsUnderline)
{
    for (const bool editable : {false, true}) {
        for (const auto theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
            QWidget host;
            Button focusTarget(QStringLiteral("Focus"), &host);
            ComboBox combo(&host);
            combo.addItems({"2 seconds", "Automatic"});
            combo.setEditable(editable);
            combo.setProperty("fluentThemeOverride", static_cast<int>(theme));
            host.resize(320, 120);
            focusTarget.setGeometry(20, 10, 100, 32);
            host.show();
            QApplication::setActiveWindow(&host);
            focusTarget.setFocus();
            ASSERT_TRUE(QTest::qWaitFor([&focusTarget] { return focusTarget.hasFocus(); }, 1000));

            for (const int width : {120, 240}) {
                combo.setGeometry(20, 60, width, 32);
                for (const bool readOnly : {false, true}) {
                    if (readOnly && !editable)
                        continue;
                    if (combo.lineEdit())
                        combo.lineEdit()->setReadOnly(readOnly);
                    for (const qreal scale : {1.0, 1.25, 1.5, 2.0}) {
                        SCOPED_TRACE(::testing::Message()
                            << "editable=" << editable << " theme=" << theme << " width=" << width
                            << " readOnly=" << readOnly << " scale=" << scale);
                        const QImage image = testutils::renderControlSurface(combo, scale, QColor(17, 23, 31));
                        // An unfocused field has the same rounded outline at both edges.
                        // zh_CN: 未聚焦时上下边缘应只有相同的圆角外框，无额外底线。
                        const int x = image.width() / 2;
                        EXPECT_EQ(image.pixelColor(x, 0), image.pixelColor(x, image.height() - 1));
                    }
                }
            }
        }
    }
}

TEST(ComboBoxSurfaceTest, Contract_LayoutContainsBoundsAndBothEditorModesShowFocus)
{
    for (const bool editable : {false, true}) {
        for (const auto theme : {FluentElement::Light, FluentElement::Dark, FluentElement::HighContrast}) {
            QWidget host;
            QVBoxLayout layout(&host);
            layout.setContentsMargins(0, 0, 0, 0);
            Button before(QStringLiteral("Before"));
            ComboBox combo;
            combo.addItems({"First", "Second"});
            combo.setEditable(editable);
            combo.setProperty("fluentThemeOverride", static_cast<int>(theme));
            layout.addWidget(&before);
            layout.addWidget(&combo);
            host.resize(300, 100);
            host.show();
            QApplication::setActiveWindow(&host);
            before.setFocus();
            ASSERT_TRUE(QTest::qWaitFor([&before] { return before.hasFocus(); }, 1000));
            EXPECT_TRUE(host.contentsRect().contains(combo.geometry()));
            const QColor background(17, 23, 31);
            const QColor accent = combo.themeColors().accentDefault;
            for (const qreal scale : {1.0, 1.25, 1.5, 2.0}) {
                SCOPED_TRACE(
                    ::testing::Message() << "editable=" << editable << " theme=" << theme << " scale=" << scale);
                before.setFocus();
                const QImage resting = testutils::renderControlSurface(combo, scale, background);
                combo.setFocus(Qt::TabFocusReason);
                ASSERT_TRUE(combo.hasFocus() || (combo.lineEdit() && combo.lineEdit()->hasFocus()));
                const QImage focused = testutils::renderControlSurface(combo, scale, background);
                EXPECT_GT(testutils::surfaceColorPixels(focused, accent),
                    testutils::surfaceColorPixels(resting, accent));
                EXPECT_EQ(combo.currentIndex(), 0);
            }
            combo.showPopup();
            QApplication::processEvents();
            const QImage open = testutils::renderControlSurface(combo, 1.0, background);
            EXPECT_GT(testutils::surfaceColorPixels(open, accent), 0);
            combo.hidePopup();
        }
    }
}

// ─── FluentTestWindow ────────────────────────────────────────────────────────

TEST(ComboBoxLifetimeTest, Contract_DeferredDeleteDoesNotSynchronizeDestroyedEditor)
{
    QWidget owner;
    for (bool editable : {false, true}) {
        QPointer<ComboBox> combo = new ComboBox(&owner);
        combo->addItems({"One", "Two"});
        combo->setEditable(editable);
        QPointer<QLineEdit> editor = combo->lineEdit();
        combo->deleteLater();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        EXPECT_TRUE(combo.isNull());
        EXPECT_TRUE(editor.isNull());
    }
    QApplication::processEvents();
}

class ComboBoxTestWindow : public QWidget, public fluent::FluentElement {
public:
    using QWidget::QWidget;
    void onThemeUpdated() override
    {
        const auto& c = themeColors();
        setStyleSheet(QString("background-color: %1;").arg(c.bgCanvas.name()));
    }
};

// ─── 测试主类 ────────────────────────────────────────────────────────────────

class ComboBoxTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        window = new ComboBoxTestWindow;
        window->onThemeUpdated();
        window->resize(600, 500);
    }

    void TearDown() override { delete window; }

    ComboBoxTestWindow* window = nullptr;
};

namespace {
fluent::dialogs_flyouts::Flyout* openPopupFor(ComboBox* comboBox, ComboBoxTestWindow* window)
{
    window->show();
    comboBox->show();
    QApplication::processEvents();
    comboBox->showPopup();
    QApplication::processEvents();
    return window->findChild<fluent::dialogs_flyouts::Flyout*>("ComboBoxPopup");
}

bool focusComboBoxForPopupInput(ComboBox* comboBox, ComboBoxTestWindow* window)
{
    window->show();
    comboBox->show();
    QApplication::processEvents();
    if (!tests::support::isHeadlessPlatform()) {
        if (!QTest::qWaitForWindowExposed(window))
            return false;
        if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
            window->activateWindow();
    }
    comboBox->setFocus(Qt::OtherFocusReason);
    return QTest::qWaitFor(
        [comboBox] { return comboBox->hasFocus() || (comboBox->lineEdit() && comboBox->lineEdit()->hasFocus()); },
        1000);
}

QRect popupCardRect(QWidget* popup)
{
    return popup->geometry().adjusted(::Spacing::Standard, ::Spacing::Standard, -::Spacing::Standard,
        -::Spacing::Standard);
}

int currentRowCenterY(QAbstractItemView* list, QWidget* window)
{
    return list->viewport()->mapTo(window, list->visualRect(list->currentIndex()).center()).y();
}

bool isAccentLike(const QColor& pixel, const QColor& accent)
{
    if (pixel.alpha() < 120)
        return false;
    // Compact glyphs can contain only antialiased pixels. Neutral surface blending
    // preserves their hue, while an exact RGB comparison requires an opaque core.
    // zh_CN: 紧凑字形可能全是抗锯齿像素；中性背景混色保留色相，不保证存在完全不透明的中心像素。
    const int low = qMin(pixel.red(), qMin(pixel.green(), pixel.blue()));
    const int chroma = qMax(pixel.red(), qMax(pixel.green(), pixel.blue())) - low;
    const int accentLow = qMin(accent.red(), qMin(accent.green(), accent.blue()));
    const int accentChroma = qMax(accent.red(), qMax(accent.green(), accent.blue())) - accentLow;
    if (accentChroma == 0 || chroma < accentChroma / 2)
        return false;
    for (const auto channel : {std::make_pair(pixel.red(), accent.red()), std::make_pair(pixel.green(), accent.green()),
             std::make_pair(pixel.blue(), accent.blue())}) {
        if (qAbs(qreal(channel.first - low) / chroma - qreal(channel.second - accentLow) / accentChroma) > 0.08)
            return false;
    }
    return true;
}

QRectF accentBoundsInViewport(ComboBox* comboBox, fluent::collections::ListView* listView)
{
    // Keep selection and text identical in both frames; hide only the accent ink.
    // This isolates the full subpixel glyph without counting a changed row surface.
    // zh_CN: 两帧保留相同选中态和文字，仅隐藏强调色墨迹，测量完整子像素字形而不混入行底色变化。
    const QColor accent = comboBox->themeColorsRef().accentDefault;
    const QJsonObject overrides = comboBox->themeOverrides();
    QJsonObject hiddenMarkerOverrides = overrides;
    for (const auto* theme : {"light", "dark"}) {
        QJsonObject colors = hiddenMarkerOverrides.value(theme).toObject();
        colors.insert("accentDefault", "#00000000");
        hiddenMarkerOverrides.insert(theme, colors);
    }
    comboBox->setThemeOverrides(hiddenMarkerOverrides);
    const QImage withoutMarker = listView->viewport()->grab().toImage().convertToFormat(QImage::Format_ARGB32);
    comboBox->setThemeOverrides(overrides);
    const QPixmap pixmap = listView->viewport()->grab();
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    const qreal dpr = pixmap.devicePixelRatioF();
    if (withoutMarker.size() != image.size())
        return {};

    int minX = image.width();
    int maxX = -1;
    int minY = image.height();
    int maxY = -1;
    bool containsAccent = false;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = QColor::fromRgba(image.pixel(x, y));
            const QColor baseline = QColor::fromRgba(withoutMarker.pixel(x, y));
            const int difference = qMax(qAbs(pixel.red() - baseline.red()),
                qMax(qAbs(pixel.green() - baseline.green()), qAbs(pixel.blue() - baseline.blue())));
            if (difference <= 32)
                continue;
            // Include subpixel edges in the geometry, but require accent ink
            // within the changed region rather than accepting any dark shape.
            // zh_CN: 几何包含子像素边缘，同时要求变化区域存在强调色墨迹。
            containsAccent = containsAccent || isAccentLike(pixel, accent);
            minX = qMin(minX, x);
            maxX = qMax(maxX, x);
            minY = qMin(minY, y);
            maxY = qMax(maxY, y);
        }
    }

    return containsAccent && maxX >= minX
        ? QRectF(minX / dpr, minY / dpr, (maxX - minX + 1) / dpr, (maxY - minY + 1) / dpr)
        : QRectF();
}

void sendWheel(QWidget* target, int angleDeltaY)
{
    const QPoint local = target->rect().center();
    QWheelEvent event(QPointF(local), QPointF(target->mapToGlobal(local)), QPoint(), QPoint(0, angleDeltaY),
        Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(target, &event);
}

class ComboBoxGeometryRecordingEditor : public QLineEdit {
public:
    QList<QPair<QPoint, QPoint>> moves;
    QList<QPair<QSize, QSize>> resizes;

protected:
    void moveEvent(QMoveEvent* event) override
    {
        moves.append(qMakePair(event->pos(), pos()));
        QLineEdit::moveEvent(event);
    }

    void resizeEvent(QResizeEvent* event) override
    {
        resizes.append(qMakePair(event->size(), size()));
        QLineEdit::resizeEvent(event);
    }
};
} // namespace

// ─── 基础功能测试 ────────────────────────────────────────────────────────────

TEST_F(ComboBoxTest, DefaultProperties)
{
    ComboBox cb(window);
    EXPECT_GE(cb.metaObject()->indexOfProperty("pressProgress"), 0);
    EXPECT_EQ(cb.fontRole(), Typography::FontRole::Body);
    EXPECT_EQ(cb.contentPaddingH(), Spacing::Padding::TextFieldHorizontal);
    EXPECT_EQ(cb.contentPaddingV(), Spacing::Padding::ComboBoxVertical);
    EXPECT_EQ(cb.chevronGlyph(), Typography::Icons::ChevronDownMed);
    EXPECT_EQ(cb.chevronSize(), Typography::IconSize::Compact);
    EXPECT_EQ(Typography::Icons::glyphForSize(cb.chevronGlyph(), cb.chevronSize()),
        Typography::Icons::glyph(QStringLiteral("ic_fluent_chevron_down_12_regular")));
    EXPECT_EQ(cb.chevronOffset(), QPoint(Spacing::Padding::ComboBoxHorizontal, 0));
    EXPECT_EQ(cb.popupOffset(), Spacing::Small);
    EXPECT_DOUBLE_EQ(cb.pressProgress(), 0.0);
}

TEST_F(ComboBoxTest, SetFontRole)
{
    ComboBox cb(window);
    QSignalSpy spy(&cb, &ComboBox::fontRoleChanged);
    cb.setFontRole(Typography::FontRole::Caption);
    EXPECT_EQ(cb.fontRole(), Typography::FontRole::Caption);
    EXPECT_EQ(spy.count(), 1);

    // No-op when same value
    cb.setFontRole(Typography::FontRole::Caption);
    EXPECT_EQ(spy.count(), 1);
}

TEST_F(ComboBoxTest, Contract_ExplicitFontReachesPopupAndSurvivesThemeRefresh)
{
    ComboBox cb(window);
    cb.addItems({"Alpha", "Beta", "Gamma"});
    QFont custom = cb.font();
    custom.setPixelSize(27);
    cb.setFont(custom);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* list = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    EXPECT_EQ(list->font(), cb.font());

    // Exercise child refresh after the owner: theme broadcast order must not
    // replace the font of the separately registered popup ListView.
    static_cast<FluentElement*>(&cb)->onThemeUpdated();
    static_cast<FluentElement*>(list)->onThemeUpdated();
    popup->onThemeUpdated();
    EXPECT_EQ(cb.font().pixelSize(), 27);
    EXPECT_EQ(list->font(), cb.font());
    cb.hidePopup();
    cb.showPopup();
    EXPECT_EQ(list->font(), cb.font());
}

TEST_F(ComboBoxTest, Contract_FontChangeUpdatesOpenPopupWithoutResettingSelection)
{
    ComboBox cb(window);
    cb.addItems({"Alpha", "Beta", "Gamma"});
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* list = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    list->setCurrentIndex(list->model()->index(2, 0));
    QSignalSpy closed(popup, &fluent::dialogs_flyouts::Flyout::closed);
    const QSize originalSize = popup->size();
    QFont custom = cb.font();
    custom.setPixelSize(42);
    // Also honor the inherited QWidget setter / Qt font property path.
    static_cast<QWidget*>(&cb)->setFont(custom);
    QApplication::processEvents();
    EXPECT_EQ(list->font(), cb.font());
    EXPECT_EQ(list->currentIndex().row(), 2);
    EXPECT_TRUE(popup->isOpen());
    EXPECT_EQ(closed.count(), 0);
    EXPECT_GT(popup->height(), originalSize.height());
    const QRect row = static_cast<QAbstractItemView*>(list)->visualRect(list->model()->index(1, 0));
    EXPECT_GE(row.height(), QFontMetrics(custom).height());
    EXPECT_GE(cb.height() - 2 * cb.contentPaddingV(), QFontMetrics(custom).height());
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, row.center());
    EXPECT_EQ(cb.currentIndex(), 1);
    EXPECT_FALSE(popup->isOpen());
}

TEST_F(ComboBoxTest, Contract_EditableFontAndSameRoleRestore)
{
    ComboBox cb(window);
    cb.addItems({"Alpha", "Beta"});
    cb.setEditable(true);
    cb.lineEdit()->setText("Uncommitted text");
    QFont custom = cb.font();
    custom.setPointSizeF(19.5);
    cb.setFont(custom);
    ASSERT_NE(cb.fluentLineEdit(), nullptr);
    cb.fluentLineEdit()->onThemeUpdated();
    EXPECT_EQ(cb.lineEdit()->font(), cb.font());
    EXPECT_EQ(cb.lineEdit()->text(), "Uncommitted text");

    QSignalSpy roleChanges(&cb, &ComboBox::fontRoleChanged);
    cb.setFontRole(cb.fontRole());
    EXPECT_EQ(tests::support::normalizedFontFamilies(cb.font()),
        tests::support::normalizedFontFamilies(cb.themeFont(cb.fontRole()).toQFont()));
    EXPECT_EQ(cb.lineEdit()->font(), cb.font());
    EXPECT_EQ(roleChanges.count(), 0);
    EXPECT_EQ(cb.lineEdit()->text(), "Uncommitted text");

    // A setter call with the already-resolved font still pins that font.
    cb.setFont(cb.font());
    const QFont pinned = cb.font();
    const auto saved = ThemeRegistry::instance().snapshot();
    ThemeRegistry::instance().setFontScale(saved.fontScale * 1.25);
    const QFont afterRefresh = cb.font();
    ThemeRegistry::instance().applySnapshot(saved);
    EXPECT_EQ(afterRefresh, pinned);
}

TEST_F(ComboBoxTest, Contract_LargeFontPopupFitsHostAndHonorsFieldConstraint)
{
    ComboBox cb(window);
    cb.move(20, 20);
    for (int i = 0; i < 12; ++i)
        cb.addItem(QStringLiteral("Item %1").arg(i));
    cb.setFixedHeight(36);
    QFont custom = cb.font();
    custom.setPixelSize(42);
    cb.setFont(custom);
    cb.setEditable(true);
    EXPECT_EQ(cb.lineEdit()->font(), cb.font());
    EXPECT_EQ(cb.height(), 36);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    EXPECT_TRUE(window->rect().contains(popupCardRect(popup)));
    auto* list = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    EXPECT_GT(list->verticalScrollBar()->maximum(), 0);
    list->scrollToBottom();
    const QModelIndex last = list->model()->index(11, 0);
    const QRect lastRow = static_cast<QAbstractItemView*>(list)->visualRect(last);
    EXPECT_TRUE(list->viewport()->rect().contains(lastRow.center()));
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, lastRow.center());
    EXPECT_EQ(cb.currentIndex(), 11);
}

TEST_F(ComboBoxTest, Contract_ThemeFontUpdatesOpenPopupAndEditor)
{
    ComboBox cb(window);
    cb.addItems({"Alpha", "Beta"});
    cb.setEditable(true);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* list = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    cb.setFontRole(Typography::FontRole::Subtitle);
    EXPECT_EQ(tests::support::normalizedFontFamilies(cb.font()),
        tests::support::normalizedFontFamilies(cb.themeFont(cb.fontRole()).toQFont()));
    EXPECT_EQ(list->font(), cb.font());
    EXPECT_EQ(cb.lineEdit()->font(), cb.font());
    cb.setFontRole(Typography::FontRole::Body);
    const auto saved = ThemeRegistry::instance().snapshot();
    ThemeRegistry::instance().setFontScale(saved.fontScale * 1.5);
    QApplication::processEvents();
    const bool ownerMatchesTheme = tests::support::normalizedFontFamilies(cb.font())
        == tests::support::normalizedFontFamilies(cb.themeFont(cb.fontRole()).toQFont());
    const bool listMatchesOwner = list->font() == cb.font();
    const bool editorMatchesOwner = cb.lineEdit()->font() == cb.font();
    ThemeRegistry::instance().applySnapshot(saved);
    EXPECT_TRUE(ownerMatchesTheme);
    EXPECT_TRUE(listMatchesOwner);
    EXPECT_TRUE(editorMatchesOwner);
    EXPECT_TRUE(popup->isOpen());
}

TEST_F(ComboBoxTest, VisualCheckCustomFont)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Visual review is opt-in";
    const bool dark = qEnvironmentVariableIntValue("COMBO_FONT_DARK") != 0;
    const bool narrow = qEnvironmentVariableIntValue("COMBO_FONT_NARROW") != 0;
    const int fontSize = qEnvironmentVariableIntValue("COMBO_FONT_LARGE") ? 42 : 22;
    const auto savedTheme = FluentElement::currentTheme();
    FluentElement::setTheme(dark ? FluentElement::Dark : FluentElement::Light);
    window->resize(narrow ? 360 : 640, 600);
    auto* layout = new fluent::AnchorLayout(window);
    auto* title = new fluent::textfields::Label("Custom ComboBox font", window);
    layout->addWidget(title);
    title->setFluentTypography(Typography::FontRole::Subtitle);
    title->setTextColorRole(fluent::textfields::Label::TextColorRole::Primary);
    title->anchors()->top = {window, fluent::AnchorLayout::Edge::Top, 24};
    title->anchors()->left = {window, fluent::AnchorLayout::Edge::Left, 24};
    title->anchors()->right = {window, fluent::AnchorLayout::Edge::Right, -24};
    auto* combo = new ComboBox(window);
    layout->addWidget(combo);
    combo->addItems({"Alpha 文字", "Beta 选项", "Gamma", "Delta", "Epsilon", "Zeta", "Eta"});
    combo->setObjectName("CustomFontComboBox");
    combo->setEditable(true);
    QFont custom = combo->font();
    custom.setPixelSize(fontSize);
    combo->setFont(custom);
    combo->anchors()->top = {title, fluent::AnchorLayout::Edge::Bottom, 16};
    combo->anchors()->left = {window, fluent::AnchorLayout::Edge::Left, 24};
    combo->anchors()->right = {window, fluent::AnchorLayout::Edge::Right, -24};
    window->show();
    QApplication::processEvents();
    combo->showPopup();
    if (tests::support::isVisualSnapshotMode()) {
        tests::support::VisualSnapshotOptions options;
        options.windowSize = window->size();
        options.variant =
            QStringLiteral("font-%1-%2-%3")
                .arg(fontSize)
                .arg(dark ? "dark" : "light")
                .arg(narrow ? "narrow" : "normal");
        options.theme = dark ? tests::support::VisualSnapshotTheme::Dark : tests::support::VisualSnapshotTheme::Light;
        EXPECT_TRUE(tests::support::captureVisualSnapshot(window, options));
        FluentElement::setTheme(savedTheme);
        return;
    }
    qApp->exec();
    FluentElement::setTheme(savedTheme);
}

TEST_F(ComboBoxTest, SetContentPadding)
{
    ComboBox cb(window);
    QSignalSpy spy(&cb, &ComboBox::layoutChanged);
    cb.setContentPaddingH(20);
    EXPECT_EQ(cb.contentPaddingH(), 20);
    EXPECT_EQ(spy.count(), 1);

    cb.setContentPaddingV(8);
    EXPECT_EQ(cb.contentPaddingV(), 8);
    EXPECT_EQ(spy.count(), 2);
}

TEST_F(ComboBoxTest, SetChevron)
{
    ComboBox cb(window);
    QSignalSpy spy(&cb, &ComboBox::chevronChanged);
    cb.setChevronGlyph(Typography::Icons::ChevronDown);
    EXPECT_EQ(cb.chevronGlyph(), Typography::Icons::ChevronDown);
    EXPECT_EQ(spy.count(), 1);

    cb.setChevronSize(16);
    EXPECT_EQ(cb.chevronSize(), 16);
    EXPECT_EQ(spy.count(), 2);
}

TEST_F(ComboBoxTest, WheelAndArrowKeysRequireFocusToChangeSelection)
{
    ComboBox cb(window);
    EXPECT_EQ(cb.focusPolicy(), Qt::StrongFocus);
    cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb.addItems({"Alpha", "Beta", "Gamma"});
    cb.setCurrentIndex(1);

    Button other(QStringLiteral("Other"), window);
    other.setGeometry(40, 100, 100, Spacing::ControlHeight::Standard);
    window->show();
    if (!tests::support::isHeadlessPlatform()) {
        ASSERT_TRUE(QTest::qWaitForWindowExposed(window));
        if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
            window->activateWindow();
    }
    other.setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([&other] { return other.hasFocus(); }, 1000));
    ASSERT_FALSE(cb.hasFocus());

    sendWheel(&cb, -120);
    QTest::keyClick(&cb, Qt::Key_Down);
    EXPECT_EQ(cb.currentIndex(), 1);

    cb.setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([&cb] { return cb.hasFocus(); }, 1000));
    QTest::keyClick(&cb, Qt::Key_Down);
    EXPECT_EQ(cb.currentIndex(), 2);

    cb.setCurrentIndex(1);
    sendWheel(&cb, -120);
    EXPECT_EQ(cb.currentIndex(), 2);
}

TEST_F(ComboBoxTest, SizeHintKeepsWidestItemClearOfElisionBoundary)
{
    ComboBox cb(window);
    const QSize empty = cb.sizeHint();
    EXPECT_EQ(empty.height(), Spacing::ControlHeight::Standard);
    EXPECT_EQ(cb.height(), empty.height());
    EXPECT_GE(empty.width(), 80);
    const QString widest = QStringLiteral("Keep in system tray");
    cb.addItems({QStringLiteral("Use system setting"), widest, QStringLiteral("Light")});
    EXPECT_GT(cb.sizeHint().width(), empty.width());
    cb.resize(cb.sizeHint());

    const int chevronArea = cb.chevronOffset().x() + cb.chevronSize() + ::Spacing::Gap::Tight;
    const int availableTextWidth = cb.width() - cb.contentPaddingH() - chevronArea;
    const QFontMetrics metrics(cb.font());

    EXPECT_GE(availableTextWidth - metrics.horizontalAdvance(widest), ::Spacing::XSmall);
    EXPECT_EQ(metrics.elidedText(widest, Qt::ElideRight, availableTextWidth), widest);
}

TEST_F(ComboBoxTest, EditableFieldGeometryMirrorsInRightToLeftLayouts)
{
    ComboBox cb(window);
    cb.setEditable(true);
    cb.resize(220, Spacing::ControlHeight::Standard);
    window->show();
    cb.show();
    QApplication::processEvents();
    ASSERT_NE(cb.lineEdit(), nullptr);
    const QRect leftToRight = cb.lineEdit()->geometry();

    cb.setLayoutDirection(Qt::RightToLeft);
    QApplication::processEvents();
    const QRect rightToLeft = cb.lineEdit()->geometry();

    EXPECT_EQ(leftToRight.size(), rightToLeft.size());
    EXPECT_LT(leftToRight.center().x(), rightToLeft.center().x());
    EXPECT_EQ(leftToRight.left() + rightToLeft.right(), cb.width() - 1);
}

TEST_F(ComboBoxTest, EditableEditorLeavesTheChevronHitArea)
{
    ComboBox cb(window);
    cb.setEditable(true);
    cb.resize(220, Spacing::ControlHeight::Standard);
    window->show();
    cb.show();
    QApplication::processEvents();
    ASSERT_NE(cb.lineEdit(), nullptr);
    const int chevronArea = cb.chevronOffset().x() + cb.chevronSize() + Spacing::Gap::Tight;
    // A press beside the chevron reaches the ComboBox and opens the list, not the editor.
    EXPECT_LE(cb.lineEdit()->geometry().right(), cb.width() - 1 - chevronArea);

    cb.setLayoutDirection(Qt::RightToLeft);
    QApplication::processEvents();
    EXPECT_GE(cb.lineEdit()->geometry().left(), chevronArea);
}

// ─── 可编辑模式测试 ──────────────────────────────────────────────────────────────

TEST_F(ComboBoxTest, EditableModeCreatesAndRemovesFluentEditor)
{
    ComboBox cb(window);
    cb.addItems({"Item1", "Item2", "Item3"});
    cb.setEditable(true);

    // Line edit should exist and not be hidden
    auto* lineEdit = cb.findChild<fluent::textfields::LineEdit*>();
    ASSERT_NE(lineEdit, nullptr);
    EXPECT_TRUE(cb.isEditable());
    EXPECT_EQ(cb.lineEdit(), lineEdit);
    EXPECT_EQ(cb.fluentLineEdit(), lineEdit);
    EXPECT_FALSE(lineEdit->isHidden());
    EXPECT_FALSE(lineEdit->isClearButtonEnabled());
    EXPECT_EQ(lineEdit->contextMenuPolicy(), Qt::DefaultContextMenu);
    cb.setEditable(false);
    EXPECT_EQ(cb.lineEdit(), nullptr);
    EXPECT_EQ(cb.findChild<fluent::textfields::LineEdit*>(), nullptr);
}

TEST_F(ComboBoxTest, CallerSuppliedQtEditorUsesFluentContextMenu)
{
    ComboBox cb(window);
    cb.addItems({"Alpha", "Beta"});
    auto* editor = new QLineEdit;
    cb.setLineEdit(editor);
    ASSERT_EQ(cb.lineEdit(), editor);
    ASSERT_EQ(cb.fluentLineEdit(), nullptr);
    ASSERT_EQ(editor->contextMenuPolicy(), Qt::DefaultContextMenu);
    editor->setText(QStringLiteral("Caller supplied value"));
    editor->selectAll();
    cb.setGeometry(20, 20, 220, 32);
    window->show();
    QApplication::processEvents();

    bool sawFluentMenu = false;
    QTimer::singleShot(0, [&]() {
        auto* menu = qobject_cast<fluent::menus_toolbars::FluentMenu*>(QApplication::activePopupWidget());
        sawFluentMenu = menu != nullptr;
        if (!menu) {
            QWidget* popup = QApplication::activePopupWidget();
            ADD_FAILURE()
                << "Expected FluentMenu, active popup is " << (popup ? popup->metaObject()->className() : "<none>");
            return;
        }

        EXPECT_EQ(menu->objectName(), QStringLiteral("FluentComboBox.LineEdit.ContextMenu"));
        EXPECT_EQ(menu->font().pixelSize(), Typography::FontSize::Caption);
        for (QAction* action : menu->actions()) {
            if (!action || action->isSeparator() || action->icon().isNull()) {
                continue;
            }
            const QSize iconSize = action->icon().actualSize(QSize(64, 64));
            const int maximumBackingExtent = qCeil(
                Typography::IconSize::Standard * qMax<qreal>(1.0, menu->devicePixelRatioF()));
            EXPECT_LE(iconSize.width(), maximumBackingExtent);
            EXPECT_LE(iconSize.height(), maximumBackingExtent);
        }
        menu->close();
    });

    const QPoint localPosition = editor->rect().center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, localPosition, editor->mapToGlobal(localPosition));
    QApplication::sendEvent(editor, &event);

    EXPECT_TRUE(event.isAccepted());
    ASSERT_TRUE(QTest::qWaitFor([&] { return sawFluentMenu; }, 1000));
    EXPECT_TRUE(sawFluentMenu);
}

TEST_F(ComboBoxTest, EditableModePreservesQComboBoxTextContract)
{
    ComboBox cb(window);
    cb.addItems({"Alpha", "Beta"});
    QSignalSpy editSpy(&cb, &QComboBox::editTextChanged);
    cb.setEditable(true);

    cb.setEditText(QStringLiteral("Caller supplied value"));
    EXPECT_EQ(cb.currentText(), QStringLiteral("Caller supplied value"));
    EXPECT_EQ(cb.lineEdit()->text(), QStringLiteral("Caller supplied value"));
    EXPECT_GE(editSpy.count(), 1);

    QFocusEvent focusOut(QEvent::FocusOut);
    QApplication::sendEvent(cb.lineEdit(), &focusOut);
    EXPECT_EQ(cb.currentText(), QStringLiteral("Caller supplied value"));
}

TEST_F(ComboBoxTest, DirectBaseEditableCallsRemainCoherent)
{
    ComboBox cb(window);
    cb.addItems({"Alpha", "Beta"});
    QComboBox* base = &cb;

    base->setEditable(true);
    ASSERT_TRUE(cb.isEditable());
    ASSERT_NE(cb.lineEdit(), nullptr);
    base->setEditText(QStringLiteral("Direct base edit"));
    EXPECT_EQ(cb.currentText(), QStringLiteral("Direct base edit"));

    base->setEditable(false);
    EXPECT_FALSE(cb.isEditable());
    EXPECT_EQ(cb.lineEdit(), nullptr);
}

TEST_F(ComboBoxTest, Contract_BaseEditorReplacementKeepsNewEditorObserved)
{
    ComboBox cb(window);
    cb.setFontRole(Typography::FontRole::Subtitle);
    cb.setEditable(true);
    cb.show();
    window->show();
    QApplication::processEvents();

    for (bool useFluentEditor : {false, true}) {
        SCOPED_TRACE(useFluentEditor);
        const QPointer<QObject> oldEditor = cb.lineEdit();
        auto* fluentEditor = useFluentEditor ? new fluent::textfields::LineEdit : nullptr;
        auto* replacement = fluentEditor ? fluentEditor : new QLineEdit;
        QFont custom = cb.font();
        custom.setPixelSize(custom.pixelSize() + 16);
        replacement->setFont(custom);
        static_cast<QComboBox&>(cb).setLineEdit(replacement);
        ASSERT_TRUE(QTest::qWaitFor([&] { return oldEditor.isNull(); }));
        ASSERT_EQ(cb.lineEdit(), replacement);
        EXPECT_TRUE(QTest::qWaitFor([&] { return replacement->font() == cb.font(); }, 1000));
        if (fluentEditor)
            EXPECT_EQ(fluentEditor->fontRole(), cb.fontRole());

        cb.setContentPaddingH(cb.contentPaddingH() + 1);
        replacement->setText(QStringLiteral("Replacement editor"));
        replacement->deselect();
        QFocusEvent focus(QEvent::FocusIn);
        QApplication::sendEvent(replacement, &focus);
        EXPECT_EQ(replacement->selectedText(), replacement->text());
    }
}

TEST_F(ComboBoxTest, EditableLineEditKeepsDarkThemeTextPaletteInsideStyledHost)
{
    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    window->onThemeUpdated();

    ComboBox cb(window);
    cb.addItems({"10", "11", "12"});
    cb.setEditable(true);
    cb.setCurrentIndex(1);

    auto* lineEdit = cb.findChild<fluent::textfields::LineEdit*>();
    ASSERT_NE(lineEdit, nullptr);
    const auto colors = lineEdit->themeColors();
    EXPECT_EQ(lineEdit->palette().color(QPalette::Active, QPalette::Text), colors.textPrimary);

    fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    window->onThemeUpdated();
}

TEST_F(ComboBoxTest, Contract_EditableGeometrySurvivesSelectionAndModelChanges)
{
    for (bool nativeEditor : {false, true}) {
        for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
            SCOPED_TRACE(::testing::Message() << "nativeEditor=" << nativeEditor << " direction=" << direction);
            ComboBox combo(window);
            combo.setEditable(true);
            if (nativeEditor)
                combo.setLineEdit(new QLineEdit);
            combo.setLayoutDirection(direction);
            combo.addItems({"640", "1280", "1536"});
            combo.setCurrentIndex(1);
            QComboBox* base = &combo;
            QLineEdit* editor = combo.lineEdit();
            const QMargins extra(5, 0, 7, 0);
            editor->setTextMargins(extra);
            window->show();
            combo.show();
            for (int width : {160, 280}) {
                combo.resize(width, combo.height());
                QApplication::processEvents();
                const QRect expected = editor->geometry();
                for (int index : {0, 1, 1, 2}) {
                    SCOPED_TRACE(index);
                    base->setCurrentIndex(index);
                    EXPECT_EQ(editor->geometry(), expected);
                    EXPECT_EQ(editor->text(), combo.itemText(index));
                    QApplication::processEvents();
                    EXPECT_EQ(editor->geometry(), expected);
                    EXPECT_EQ(editor->textMargins(), extra);
                }
                combo.setItemText(combo.currentIndex(), QStringLiteral("Updated"));
                EXPECT_EQ(editor->geometry(), expected);
                EXPECT_EQ(editor->text(), QStringLiteral("Updated"));
                combo.removeItem(combo.currentIndex());
                EXPECT_EQ(editor->geometry(), expected);
                combo.addItem(QStringLiteral("1536"));
            }
        }
    }
}

TEST_F(ComboBoxTest, Contract_CustomEditorReceivesCurrentGeometryEvents)
{
    ComboBox combo(window);
    auto* editor = new ComboBoxGeometryRecordingEditor;
    combo.setLineEdit(editor);
    combo.setContentPaddingH(17);
    combo.addItems({"640", "1280", "1536"});
    combo.setCurrentIndex(1);
    combo.setGeometry(40, 40, 160, Spacing::ControlHeight::Standard);
    window->show();
    combo.show();
    QApplication::processEvents();
    const QRect expected = editor->geometry();
    for (int row : {0, 1, 1, 2}) {
        SCOPED_TRACE(row);
        editor->moves.clear();
        editor->resizes.clear();
        combo.setCurrentIndex(row);
        EXPECT_EQ(editor->geometry(), expected);
        for (const auto& observation : editor->moves)
            EXPECT_EQ(observation.first, observation.second) << "Move payload must match the current position";
        for (const auto& observation : editor->resizes)
            EXPECT_EQ(observation.first, observation.second) << "Resize payload must match the current size";
    }
}

TEST_F(ComboBoxTest, Contract_EditablePopupCommitsPreserveTextGeometry)
{
    ComboBox combo(window);
    combo.setEditable(true);
    combo.addItems({"640", "1280", "1536"});
    combo.setCurrentIndex(1);
    combo.setGeometry(40, 40, 160, Spacing::ControlHeight::Standard);
    ASSERT_TRUE(focusComboBoxForPopupInput(&combo, window));
    const QRect expected = combo.lineEdit()->geometry();
    for (int row : {0, 1, 1, 2}) {
        SCOPED_TRACE(row);
        auto* popup = openPopupFor(&combo, window);
        ASSERT_NE(popup, nullptr);
        auto* list = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
        ASSERT_NE(list, nullptr);
        const QModelIndex index = list->model()->index(row, 0);
        const QRect itemRect = static_cast<QAbstractItemView*>(list)->visualRect(index);
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, itemRect.center());
        EXPECT_FALSE(popup->isOpen());
        EXPECT_EQ(combo.currentIndex(), row);
        EXPECT_EQ(combo.lineEdit()->text(), combo.itemText(row));
        EXPECT_EQ(combo.lineEdit()->geometry(), expected);
    }
}

// ─── Flyout 弹层行为测试 ────────────────────────────────────────────────────

TEST_F(ComboBoxTest, Contract_SelectionAlignmentIsOptInAndFallsBackForEditableOrEmptySelection)
{
    ComboBox cb(window);
    cb.setGeometry(80, 160, 200, 32);
    cb.addItems({"One", "Two", "Three"});
    cb.setCurrentIndex(1);
    cb.setPopupOffset(13);
    EXPECT_FALSE(cb.isPopupAlignedToSelection());
    QSignalSpy changes(&cb, &ComboBox::popupAlignedToSelectionChanged);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* list = popup->findChild<QAbstractItemView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    const int below = cb.geometry().bottom() + 1 + cb.popupOffset();
    EXPECT_EQ(popupCardRect(popup).top(), below);
    ASSERT_TRUE(cb.setProperty("popupAlignedToSelection", true));
    cb.setPopupAlignedToSelection(true);
    EXPECT_EQ(changes.count(), 1);
    EXPECT_EQ(currentRowCenterY(list, window), cb.geometry().center().y());
    cb.setPopupAlignedToSelection(false);
    EXPECT_EQ(popupCardRect(popup).top(), below);
    EXPECT_EQ(changes.count(), 2);
    cb.hidePopup();

    cb.setPopupAlignedToSelection(true);
    for (const int row : {0, 1, 2, -1}) {
        cb.setCurrentIndex(row);
        ASSERT_EQ(openPopupFor(&cb, window), popup);
        if (row < 0)
            EXPECT_EQ(popupCardRect(popup).top(), below);
        else
            EXPECT_EQ(currentRowCenterY(list, window), cb.geometry().center().y());
        cb.hidePopup();
    }
    cb.setCurrentIndex(1);
    cb.setEditable(true);
    ASSERT_EQ(openPopupFor(&cb, window), popup);
    EXPECT_TRUE(cb.isPopupAlignedToSelection());
    EXPECT_EQ(popupCardRect(popup).top(), below);
}

TEST_F(ComboBoxTest, Contract_AlignedLongListUsesScrollRangeAtWindowEdgesAndKeepsPendingSelection)
{
    ComboBox cb(window);
    cb.setLayoutDirection(Qt::RightToLeft);
    cb.setGeometry(260, 18, 140, 32);
    for (int row = 0; row < 30; ++row)
        cb.addItem(QStringLiteral("A long option with number %1").arg(row));
    cb.setCurrentIndex(15);
    cb.setPopupAlignedToSelection(true);
    QSignalSpy activated(&cb, qOverload<int>(&QComboBox::activated));
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* list = popup->findChild<QAbstractItemView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    for (const int top : {18, 200, 445}) {
        cb.move(cb.x(), top);
        ASSERT_TRUE(QTest::qWaitFor([&] { return currentRowCenterY(list, window) == cb.geometry().center().y(); }));
        EXPECT_TRUE(window->rect().contains(popupCardRect(popup)));
        EXPECT_EQ(popupCardRect(popup).right(), cb.geometry().right());
        EXPECT_TRUE(list->viewport()->rect().contains(list->visualRect(list->currentIndex()).center()));
        const auto first = list->indexAt(QPoint(10, 0));
        const auto last = list->indexAt(QPoint(10, list->viewport()->height() - 1));
        ASSERT_TRUE(first.isValid());
        ASSERT_TRUE(last.isValid());
        EXPECT_EQ(list->visualRect(first).top(), 0);
        EXPECT_EQ(list->visualRect(last).bottom(), list->viewport()->height() - 1);
        EXPECT_EQ(last.row() - first.row() + 1, 6);
    }
    const QRect card = popupCardRect(popup);
    QTest::keyClick(list, Qt::Key_Down);
    EXPECT_EQ(list->currentIndex().row(), 16);
    EXPECT_EQ(cb.currentIndex(), 15);
    EXPECT_EQ(popupCardRect(popup), card);
    QTest::keyClick(list, Qt::Key_Escape);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(activated.count(), 0);
    ASSERT_EQ(openPopupFor(&cb, window), popup);
    EXPECT_EQ(currentRowCenterY(list, window), cb.geometry().center().y());
    QTest::keyClick(list, Qt::Key_Up);
    QTest::keyClick(list, Qt::Key_Return);
    EXPECT_EQ(cb.currentIndex(), 14);
    EXPECT_EQ(activated.count(), 1);
    EXPECT_FALSE(popup->isOpen());
}

TEST_F(ComboBoxTest, Contract_AlignedPopupFitsWholeRowsEvenWithPartiallyVisibleAnchor)
{
    ComboBox cb(window);
    cb.setGeometry(60, 120, 160, 32);
    for (int i = 0; i < 12; ++i)
        cb.addItem(QString::number(i));
    cb.setCurrentIndex(5);
    cb.setPopupAlignedToSelection(true);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* list = popup->findChild<QAbstractItemView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    const int rowHeight = list->visualRect(list->currentIndex()).height();
    ASSERT_GT(rowHeight, 0);
    cb.hidePopup();

    // Leave two pixels less than two rows, the card padding and the outer margins.
    window->resize(420, 2 * rowHeight + 4 * Spacing::XSmall - 2);
    for (const int y : {0, -cb.height() / 3, window->height() - cb.height(), window->height() - cb.height() / 2}) {
        SCOPED_TRACE(y);
        cb.move(60, y);
        ASSERT_EQ(openPopupFor(&cb, window), popup);
        EXPECT_TRUE(window->rect().contains(popupCardRect(popup)));
        EXPECT_EQ(list->viewport()->height(), rowHeight);
        EXPECT_EQ(list->visualRect(list->currentIndex()).top(), 0);
        cb.hidePopup();
    }

    window->resize(420, 480);
    for (const int row : {0, cb.count() - 1}) {
        cb.move(60, row == 0 ? window->height() - cb.height() : 0);
        cb.setCurrentIndex(row);
        ASSERT_EQ(openPopupFor(&cb, window), popup);
        EXPECT_TRUE(window->rect().contains(popupCardRect(popup)));
        EXPECT_EQ(list->currentIndex().row(), row);
        EXPECT_TRUE(list->viewport()->rect().contains(list->visualRect(list->currentIndex()).center()));
        cb.hidePopup();
    }
}

TEST_F(ComboBoxTest, Contract_AlignedPopupMovesOffFieldImmediatelyWhenInstallingLineEdit)
{
    ComboBox cb(window);
    cb.setGeometry(80, 160, 200, 32);
    cb.addItems({"One", "Two", "Three"});
    cb.setCurrentIndex(1);
    cb.setPopupAlignedToSelection(true);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    ASSERT_TRUE(popupCardRect(popup).contains(cb.geometry().center()));
    cb.setLineEdit(new QLineEdit);
    ASSERT_TRUE(cb.isEditable());
    ASSERT_TRUE(popup->isOpen());
    EXPECT_EQ(popupCardRect(popup).top(), cb.geometry().bottom() + 1 + cb.popupOffset());
    EXPECT_EQ(cb.currentText(), QStringLiteral("Two"));
}

TEST_F(ComboBoxTest, Contract_AlignedPopupPreservesWheelScrollAcrossHostLayoutUntilReopened)
{
    ComboBox cb(window);
    cb.setGeometry(80, 160, 200, 32);
    for (int i = 0; i < 30; ++i)
        cb.addItem(QString::number(i));
    cb.setCurrentIndex(15);
    cb.setPopupAlignedToSelection(true);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* list = popup->findChild<QAbstractItemView*>("ComboBoxPopupListView");
    ASSERT_NE(list, nullptr);
    auto* bar = list->verticalScrollBar();
    const int initial = bar->value();
    sendWheel(list->viewport(), -480);
    ASSERT_TRUE(QTest::qWaitFor([&] { return bar->value() > initial; }));
    const int scrolled = bar->value();
    cb.move(105, 160);
    window->resize(window->width() + 30, window->height());
    QApplication::processEvents();
    EXPECT_EQ(popupCardRect(popup).left(), cb.x());
    EXPECT_EQ(bar->value(), scrolled);
    EXPECT_EQ(cb.currentIndex(), 15);
    cb.hidePopup();
    ASSERT_EQ(openPopupFor(&cb, window), popup);
    EXPECT_EQ(bar->value(), initial);
    EXPECT_EQ(currentRowCenterY(list, window), cb.geometry().center().y());
}

TEST_F(ComboBoxTest, PopupOpensAsFlyoutAndClosesThroughLifecycle)
{
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb->addItems({"Alpha", "Beta", "Gamma"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    EXPECT_TRUE(popup->isOpen());
    EXPECT_FALSE(popup->isModal());
    EXPECT_FALSE(popup->isDim());
    EXPECT_EQ(popup->anchor(), cb);
    EXPECT_EQ(popup->parentWidget(), window);
    EXPECT_FALSE(popup->isWindow());
    EXPECT_NE(popup->windowType(), Qt::Window);
    EXPECT_NE(popup->windowType(), Qt::Dialog);
    // ComboBoxPopup already paints the opaque rounded surface, so the inner
    // ListView keeps its own background OFF — a second background would add a tighter (control-radius)
    // corner mask that pokes past the card's overlay-radius corners as white "dog-ears".
    // zh_CN: ComboBoxPopup 已绘制不透明圆角表面,故内部 ListView 不再画自身背景——
    // 否则会叠加一层更紧(control 圆角)的角遮罩,超出卡片 overlay 圆角形成白色「狗耳」。
    EXPECT_FALSE(listView->backgroundVisible());
    EXPECT_TRUE(listView->property("fluentPreserveParentSurface").toBool());
    ASSERT_NE(listView->viewport(), nullptr);
    EXPECT_TRUE(listView->viewport()->property("fluentPreserveParentSurface").toBool());

    cb->hidePopup();
    QApplication::processEvents();
    EXPECT_FALSE(popup->isOpen());
    EXPECT_FALSE(popup->isVisible());
}

TEST_F(ComboBoxTest, PopupIsRecreatedAfterOwnerMovesToAnotherTopLevel)
{
    auto* firstWindow = window;
    auto* secondWindow = new ComboBoxTestWindow;
    secondWindow->resize(600, 500);
    secondWindow->onThemeUpdated();

    auto* host = new QWidget(firstWindow);
    auto* comboBox = new ComboBox(host);
    comboBox->addItems({QStringLiteral("One"), QStringLiteral("Two")});
    host->show();
    auto* firstPopup = openPopupFor(comboBox, firstWindow);
    ASSERT_NE(firstPopup, nullptr);
    QPointer<fluent::dialogs_flyouts::Flyout> firstPopupGuard(firstPopup);

    host->setParent(secondWindow);
    host->show();
    secondWindow->show();
    delete firstWindow;
    window = secondWindow;
    QApplication::processEvents();
    ASSERT_TRUE(firstPopupGuard.isNull());

    comboBox->showPopup();
    QApplication::processEvents();
    auto* recreatedPopup = secondWindow->findChild<fluent::dialogs_flyouts::Flyout*>(QStringLiteral("ComboBoxPopup"));
    ASSERT_NE(recreatedPopup, nullptr);
    EXPECT_TRUE(recreatedPopup->isVisible());
    EXPECT_EQ(recreatedPopup->parentWidget(), secondWindow);
}

TEST_F(ComboBoxTest, PopupInheritsThemeOverrideFromComboBox)
{
    fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    window->onThemeUpdated();

    auto* host = new QWidget(window);
    host->setProperty("fluentThemeOverride", static_cast<int>(fluent::FluentElement::Dark));
    host->setGeometry(24, 24, 260, 180);
    host->show();

    ComboBox* cb = new ComboBox(host);
    cb->setGeometry(16, 16, 180, Spacing::ControlHeight::Standard);
    cb->addItems({"Blue", "Green", "Red", "Yellow"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);

    EXPECT_TRUE(popup->isOpen());
    EXPECT_EQ(cb->effectiveTheme(), fluent::FluentElement::Dark);
    EXPECT_EQ(popup->effectiveTheme(), fluent::FluentElement::Dark);
    EXPECT_EQ(listView->effectiveTheme(), fluent::FluentElement::Dark);
    EXPECT_EQ(popup->themeColors().bgLayer, QColor("#2C2C2C"));

    cb->hidePopup();
}

TEST_F(ComboBoxTest, SelectingPopupItemUpdatesIndexAndCloses)
{
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb->addItems({"Alpha", "Beta", "Gamma", "Delta"});
    cb->setCurrentIndex(0);
    QSignalSpy changed(cb, SIGNAL(currentIndexChanged(int)));
    QSignalSpy activated(cb, SIGNAL(activated(int)));
    QSignalSpy textActivated(cb, &QComboBox::textActivated);

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    EXPECT_EQ(listView->spacing(), 0);

    const QPoint rowTwoCenter = static_cast<QListView*>(listView)->visualRect(listView->model()->index(2, 0)).center();
    QTest::mouseClick(listView->viewport(), Qt::LeftButton, Qt::NoModifier, rowTwoCenter);
    QApplication::processEvents();

    EXPECT_EQ(cb->currentIndex(), 2);
    EXPECT_EQ(cb->currentText(), "Gamma");
    EXPECT_FALSE(popup->isOpen());
    ASSERT_EQ(changed.count(), 1);
    ASSERT_EQ(activated.count(), 1);
    ASSERT_EQ(textActivated.count(), 1);
    EXPECT_EQ(activated.at(0).at(0).toInt(), 2);
    EXPECT_EQ(textActivated.at(0).at(0).toString(), QStringLiteral("Gamma"));

    cb->showPopup();
    QTest::mouseClick(listView->viewport(), Qt::LeftButton, Qt::NoModifier, rowTwoCenter);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(activated.count(), 2);
    EXPECT_EQ(textActivated.count(), 2);
}

TEST_F(ComboBoxTest, Contract_AccessibilityPopupKeyboardNavigationCommitsOnce)
{
    for (const Qt::Key commitKey : {Qt::Key_Return, Qt::Key_Enter}) {
        SCOPED_TRACE(static_cast<int>(commitKey));
        ComboBox cb(window);
        cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
        cb.addItems({"Alpha", "Beta", "Gamma"});
        cb.setCurrentIndex(1);
        ASSERT_TRUE(focusComboBoxForPopupInput(&cb, window));
        QSignalSpy changed(&cb, SIGNAL(currentIndexChanged(int)));
        QSignalSpy activated(&cb, SIGNAL(activated(int)));
        QSignalSpy textActivated(&cb, &QComboBox::textActivated);

        QTest::mouseClick(&cb, Qt::LeftButton);
        auto* popup = window->findChild<fluent::dialogs_flyouts::Flyout*>("ComboBoxPopup");
        ASSERT_NE(popup, nullptr);
        auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
        ASSERT_NE(listView, nullptr);
        ASSERT_TRUE(QTest::qWaitFor([listView] { return listView->hasFocus(); }, 1000));
        EXPECT_EQ(listView->currentIndex(), cb.model()->index(1, 0));

        QTest::keyClick(listView, Qt::Key_Down);
        EXPECT_EQ(listView->currentIndex().row(), 2);
        QTest::keyClick(listView, Qt::Key_Up);
        QTest::keyClick(listView, Qt::Key_Up);
        EXPECT_EQ(listView->currentIndex().row(), 0);
        EXPECT_EQ(cb.currentIndex(), 1);
        EXPECT_EQ(changed.count(), 0);
        EXPECT_EQ(activated.count(), 0);

        QTest::keyClick(listView, commitKey);
        EXPECT_EQ(cb.currentIndex(), 0);
        EXPECT_EQ(cb.currentText(), QStringLiteral("Alpha"));
        EXPECT_FALSE(popup->isOpen());
        ASSERT_EQ(changed.count(), 1);
        ASSERT_EQ(activated.count(), 1);
        ASSERT_EQ(textActivated.count(), 1);
        EXPECT_EQ(activated.at(0).at(0).toInt(), 0);
        EXPECT_EQ(textActivated.at(0).at(0).toString(), QStringLiteral("Alpha"));
        EXPECT_TRUE(cb.hasFocus());

        cb.showPopup();
        QTest::keyClick(listView, commitKey);
        EXPECT_FALSE(popup->isOpen());
        EXPECT_EQ(changed.count(), 1);
        EXPECT_EQ(activated.count(), 2);
        EXPECT_EQ(textActivated.count(), 2);
        cb.setCurrentIndex(2);
        EXPECT_EQ(changed.count(), 2);
        EXPECT_EQ(activated.count(), 2);
    }
}

TEST_F(ComboBoxTest, Contract_AccessibilityPopupEscapeCancelsPendingSelection)
{
    ComboBox cb(window);
    cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb.addItems({"Alpha", "Beta", "Gamma"});
    cb.setCurrentIndex(1);
    ASSERT_TRUE(focusComboBoxForPopupInput(&cb, window));
    QSignalSpy changed(&cb, SIGNAL(currentIndexChanged(int)));
    QSignalSpy activated(&cb, SIGNAL(activated(int)));
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);

    QTest::keyClick(listView, Qt::Key_Down);
    EXPECT_EQ(listView->currentIndex().row(), 2);
    QTest::keyClick(listView, Qt::Key_Escape);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(cb.currentIndex(), 1);
    EXPECT_EQ(changed.count(), 0);
    EXPECT_EQ(activated.count(), 0);
    EXPECT_TRUE(cb.hasFocus());

    cb.showPopup();
    EXPECT_EQ(listView->currentIndex().row(), 1);
    EXPECT_EQ(listView->selectedIndex(), 1);
    cb.hidePopup();
}

TEST_F(ComboBoxTest, Contract_PopupKeyboardUsesConfiguredRootAndModelColumn)
{
    QStandardItemModel model;
    auto* group = new QStandardItem(QStringLiteral("Group"));
    group->appendRow(
        {new QStandardItem(QStringLiteral("First key")), new QStandardItem(QStringLiteral("First label"))});
    group->appendRow(
        {new QStandardItem(QStringLiteral("Second key")), new QStandardItem(QStringLiteral("Second label"))});
    model.appendRow(group);
    ComboBox cb(window);
    cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb.setModel(&model);
    cb.setRootModelIndex(group->index());
    cb.setModelColumn(1);
    cb.setCurrentIndex(1);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    EXPECT_EQ(listView->currentIndex(), model.index(1, 1, group->index()));

    QTest::keyClick(listView, Qt::Key_Up);
    EXPECT_EQ(listView->currentIndex(), model.index(0, 1, group->index()));
    QTest::keyClick(listView, Qt::Key_Return);
    EXPECT_EQ(cb.currentIndex(), 0);
    EXPECT_EQ(cb.currentText(), QStringLiteral("First label"));
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(cb.model(), &model);
}

TEST_F(ComboBoxTest, Contract_PopupKeyboardUpdatesEditableText)
{
    ComboBox cb(window);
    cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb.addItems({"Alpha", "Beta", "Gamma"});
    cb.setEditable(true);
    ASSERT_TRUE(focusComboBoxForPopupInput(&cb, window));
    auto* editor = cb.lineEdit();
    ASSERT_NE(editor, nullptr);
    const QRect expectedEditorGeometry = editor->geometry();
    editor->setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([editor] { return editor->hasFocus(); }, 1000));
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    EXPECT_TRUE(listView->hasFocus());

    QTest::keyClick(listView, Qt::Key_Down);
    EXPECT_EQ(editor->text(), QStringLiteral("Alpha"));
    QTest::keyClick(listView, Qt::Key_Return);
    EXPECT_EQ(cb.currentIndex(), 1);
    EXPECT_EQ(cb.currentText(), QStringLiteral("Beta"));
    EXPECT_EQ(editor->text(), QStringLiteral("Beta"));
    EXPECT_EQ(editor->geometry(), expectedEditorGeometry);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_TRUE(editor->hasFocus());
}

TEST_F(ComboBoxTest, Contract_PopupWithoutCurrentItemDoesNotCommitStaleSelection)
{
    ComboBox cb(window);
    cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb.addItems({"Alpha", "Beta", "Gamma"});
    cb.setCurrentIndex(2);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    cb.hidePopup();
    cb.setCurrentIndex(-1);
    QSignalSpy activated(&cb, SIGNAL(activated(int)));

    cb.showPopup();
    EXPECT_FALSE(listView->currentIndex().isValid());
    EXPECT_TRUE(listView->selectionModel()->selectedIndexes().isEmpty());
    QTest::keyClick(listView, Qt::Key_Return);
    EXPECT_EQ(cb.currentIndex(), -1);
    EXPECT_EQ(activated.count(), 0);
    EXPECT_TRUE(popup->isOpen());
    QTest::keyClick(listView, Qt::Key_Down);
    EXPECT_EQ(listView->currentIndex().row(), 0);
    QTest::keyClick(listView, Qt::Key_Enter);
    EXPECT_EQ(cb.currentIndex(), 0);
    EXPECT_EQ(activated.count(), 1);
    EXPECT_FALSE(popup->isOpen());
}

TEST_F(ComboBoxTest, Contract_PopupDoesNotOpenWhenDisabledOrEmpty)
{
    ComboBox cb(window);
    window->show();
    cb.show();
    cb.showPopup();
    EXPECT_EQ(window->findChild<fluent::dialogs_flyouts::Flyout*>("ComboBoxPopup"), nullptr);
    cb.addItems({"Alpha", "Beta"});
    cb.setEnabled(false);
    cb.repaint();
    cb.showPopup();
    EXPECT_EQ(window->findChild<fluent::dialogs_flyouts::Flyout*>("ComboBoxPopup"), nullptr);
    cb.setEnabled(true);
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    EXPECT_TRUE(popup->isOpen());
    cb.hidePopup();
}

TEST_F(ComboBoxTest, Contract_PopupRejectsDisabledAndUnselectableItems)
{
    ComboBox cb(window);
    cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb.addItems({"Alpha", "Disabled", "Gamma", "Delta"});
    auto* model = qobject_cast<QStandardItemModel*>(cb.model());
    ASSERT_NE(model, nullptr);
    model->item(1)->setEnabled(false);
    QSignalSpy changed(&cb, SIGNAL(currentIndexChanged(int)));
    QSignalSpy activated(&cb, SIGNAL(activated(int)));
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);

    QTest::keyClick(listView, Qt::Key_Down);
    EXPECT_EQ(listView->currentIndex().row(), 2);
    model->item(2)->setSelectable(false);
    QTest::keyClick(listView, Qt::Key_Return);
    EXPECT_TRUE(popup->isOpen());
    EXPECT_EQ(cb.currentIndex(), 0);
    for (const int row : {1, 2}) {
        const QRect itemRect = static_cast<QListView*>(listView)->visualRect(model->index(row, 0));
        ASSERT_FALSE(itemRect.isEmpty());
        QTest::mouseClick(listView->viewport(), Qt::LeftButton, Qt::NoModifier, itemRect.center());
        EXPECT_TRUE(popup->isOpen());
        EXPECT_EQ(cb.currentIndex(), 0);
    }
    EXPECT_EQ(changed.count(), 0);
    EXPECT_EQ(activated.count(), 0);

    listView->setCurrentIndex(model->index(3, 0));
    QTest::keyClick(listView, Qt::Key_Enter);
    EXPECT_EQ(cb.currentIndex(), 3);
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(activated.count(), 1);
    EXPECT_FALSE(popup->isOpen());
}

TEST_F(ComboBoxTest, Contract_PopupActivationCanDestroyOwner)
{
    auto* cb = new ComboBox(window);
    cb->setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb->addItems({"Alpha", "Beta"});
    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    QPointer<ComboBox> ownerGuard(cb);
    QPointer<fluent::dialogs_flyouts::Flyout> popupGuard(popup);
    QObject::connect(cb, qOverload<int>(&QComboBox::activated), window, [cb](int) { delete cb; });
    QTest::keyClick(listView, Qt::Key_Down);
    QKeyEvent event(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
    QApplication::sendEvent(listView, &event);
    EXPECT_TRUE(ownerGuard.isNull());
    EXPECT_TRUE(popupGuard.isNull());
}

TEST_F(ComboBoxTest, Contract_PopupClosingReentrantInputCommitsOnce)
{
    ComboBox cb(window);
    cb.setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb.addItems({"Alpha", "Beta", "Gamma"});
    auto* popup = openPopupFor(&cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    QSignalSpy closing(popup, &fluent::dialogs_flyouts::Popup::closing);
    QSignalSpy changed(&cb, SIGNAL(currentIndexChanged(int)));
    QSignalSpy activated(&cb, SIGNAL(activated(int)));
    QSignalSpy textActivated(&cb, &QComboBox::textActivated);
    QObject::connect(popup, &fluent::dialogs_flyouts::Popup::closing, &cb,
        [listView](fluent::dialogs_flyouts::Popup::CloseReason) {
            // Exercise input while closing is being delivered, not
            // after the popup's public isOpen state has changed.
            QKeyEvent reentrant(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QApplication::sendEvent(listView, &reentrant);
        });

    QTest::keyClick(listView, Qt::Key_Down);
    QTest::keyClick(listView, Qt::Key_Return);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(cb.currentIndex(), 1);
    ASSERT_EQ(closing.count(), 1);
    ASSERT_EQ(changed.count(), 1);
    ASSERT_EQ(activated.count(), 1);
    ASSERT_EQ(textActivated.count(), 1);
    EXPECT_EQ(activated.at(0).at(0).toInt(), 1);
    EXPECT_EQ(textActivated.at(0).at(0).toString(), QStringLiteral("Beta"));

    cb.showPopup();
    QTest::keyClick(listView, Qt::Key_Down);
    QTest::keyClick(listView, Qt::Key_Enter);
    EXPECT_FALSE(popup->isOpen());
    EXPECT_EQ(cb.currentIndex(), 2);
    ASSERT_EQ(closing.count(), 2);
    ASSERT_EQ(changed.count(), 2);
    ASSERT_EQ(activated.count(), 2);
    ASSERT_EQ(textActivated.count(), 2);
    EXPECT_EQ(activated.at(1).at(0).toInt(), 2);
    EXPECT_EQ(textActivated.at(1).at(0).toString(), QStringLiteral("Gamma"));
}

TEST_F(ComboBoxTest, PopupUsesConfiguredModelColumnAndRootIndex)
{
    QStandardItemModel model;
    auto* group = new QStandardItem(QStringLiteral("Group"));
    group->appendRow(
        {new QStandardItem(QStringLiteral("First key")), new QStandardItem(QStringLiteral("First label"))});
    group->appendRow(
        {new QStandardItem(QStringLiteral("Second key")), new QStandardItem(QStringLiteral("Second label"))});
    model.appendRow(group);

    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(40, 40, 180, Spacing::ControlHeight::Standard);
    cb->setModel(&model);
    cb->setRootModelIndex(group->index());
    cb->setModelColumn(1);
    cb->setCurrentIndex(0);

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    EXPECT_EQ(listView->rootIndex(), group->index());
    EXPECT_EQ(listView->modelColumn(), 1);
    EXPECT_EQ(listView->model()->index(0, 1, listView->rootIndex()).data(Qt::DisplayRole).toString(),
        QStringLiteral("First label"));
    EXPECT_EQ(cb->currentText(), QStringLiteral("First label"));

    cb->hidePopup();
}

TEST_F(ComboBoxTest, PopupUsesLogicalLeadingEdgeAndBoundsLongOptions)
{
    window->resize(420, 360);
    auto* cb = new ComboBox(window);
    cb->setLayoutDirection(Qt::RightToLeft);
    cb->setGeometry(180, 40, 180, Spacing::ControlHeight::Standard);
    cb->addItems({QStringLiteral("A moderately wide option for the menu")});
    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    QRect card = popupCardRect(popup);
    EXPECT_GT(card.width(), cb->width());
    EXPECT_EQ(card.right(), cb->geometry().right());
    cb->hidePopup();
    cb->addItem(QString(400, QLatin1Char('W')));
    popup = openPopupFor(cb, window);
    card = popupCardRect(popup);
    EXPECT_LE(card.width(), window->width() - 8);
    EXPECT_TRUE(window->rect().adjusted(4, 4, -4, -4).contains(card));
    window->resize(300, 250);
    QApplication::processEvents();
    QApplication::processEvents();
    EXPECT_TRUE(window->rect().adjusted(4, 4, -4, -4).contains(popupCardRect(popup)));
}

TEST_F(ComboBoxTest, PopupAlignsBelowWithComboBoxWidth)
{
    window->resize(420, 360);
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(40, 40, 184, Spacing::ControlHeight::Standard);
    cb->addItems({"Alpha", "Beta", "Gamma", "Delta", "Epsilon", "Zeta", "Eta"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    const QRect card = popupCardRect(popup);

    EXPECT_EQ(card.left(), cb->geometry().left());
    EXPECT_GE(card.width(), cb->width());
    EXPECT_EQ(card.top(), cb->geometry().bottom() + 1 + cb->popupOffset());
    EXPECT_GE(card.top() - cb->geometry().bottom() - 1, Spacing::Small);

    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    const int popupContentInset = Spacing::XSmall;
    const QRect listGeometry = listView->geometry();
    EXPECT_EQ(listGeometry.left(), Spacing::Standard + popupContentInset);
    EXPECT_EQ(listGeometry.right(), popup->rect().right() - Spacing::Standard - popupContentInset);
    EXPECT_EQ(listGeometry.top(), Spacing::Standard + popupContentInset);
    EXPECT_EQ(listGeometry.bottom(), popup->rect().bottom() - Spacing::Standard - popupContentInset);

    auto* scrollBar = listView->verticalFluentScrollBar();
    ASSERT_NE(scrollBar, nullptr);
    ASSERT_TRUE(scrollBar->isVisible());
    EXPECT_EQ(scrollBar->geometry().right(), listView->rect().right() - Spacing::XSmall / 2);
    const int scrollBarRightInPopup = listGeometry.left() + scrollBar->geometry().right();
    EXPECT_EQ(popup->rect().right() - Spacing::Standard - scrollBarRightInPopup,
        popupContentInset + Spacing::XSmall / 2);
}

TEST_F(ComboBoxTest, PopupFlipsAboveNearBottomEdge)
{
    window->resize(420, 320);
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(40, 270, 184, Spacing::ControlHeight::Standard);
    cb->addItems({"One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    const QRect card = popupCardRect(popup);

    EXPECT_EQ(card.left(), cb->geometry().left());
    EXPECT_LT(card.bottom(), cb->geometry().top());
}

TEST_F(ComboBoxTest, PopupFitIncludesAnchorGapAndSurfaceMargin)
{
    window->resize(520, 600);
    ComboBox* cb = new ComboBox(window);
    // Six visible rows fit below by card height alone, but not once the popup
    // gap and window margin are included. There is ample room above.
    cb->setGeometry(40, 365, 184, Spacing::ControlHeight::Standard);
    cb->addItems({"Follow system (100%)", "110%", "125%", "150%", "175%", "200%", "250%", "300%"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    const QRect card = popupCardRect(popup);

    EXPECT_LT(card.bottom(), cb->geometry().top());
}

TEST_F(ComboBoxTest, CurrentTextSlotSeesUpdatedHintAndPopupWidth)
{
    for (bool external : {false, true}) {
        auto* cb = new ComboBox(window);
        cb->setGeometry(40, 40, 150, Spacing::ControlHeight::Standard);
        if (external)
            cb->setModel(new QStringListModel(QStringList{"A", "B"}, cb));
        else
            cb->addItems({"A", "B"});
        window->show();
        cb->show();
        QApplication::processEvents();
        const int initial = cb->sizeHint().width();
        int hint = 0;
        int card = 0;
        QObject::connect(cb, &QComboBox::currentTextChanged, cb, [this, cb, &hint, &card] {
            hint = cb->sizeHint().width();
            cb->showPopup();
            auto* popup = window->findChild<fluent::dialogs_flyouts::Flyout*>("ComboBoxPopup");
            if (popup)
                card = popupCardRect(popup).width();
        });
        cb->setItemText(cb->currentIndex(), QString(90, QLatin1Char('W')));
        EXPECT_GT(hint, initial);
        EXPECT_EQ(hint, cb->sizeHint().width());
        EXPECT_GT(card, cb->width());
        delete cb;
    }
}

TEST_F(ComboBoxTest, ScrollingPopupWidensForItsLongestLabel)
{
    window->resize(520, 600);
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(40, 40, 150, Spacing::ControlHeight::Standard);
    cb->addItems({"Follow system (100%)", "110%", "125%", "150%", "175%", "200%", "250%", "300%"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
    ASSERT_NE(listView, nullptr);
    const QModelIndex longest = listView->model()->index(0, 0);
    const QRect row = static_cast<QListView*>(listView)->visualRect(longest);
    ASSERT_FALSE(row.isEmpty());

    int rightInset = 0;
    if (auto* scrollBar = listView->verticalFluentScrollBar())
        rightInset += scrollBar->thickness();
    const int textWidth =
        row.adjusted(0, 1, -rightInset, -1)
            .adjusted(Spacing::Small, 0, -Spacing::Small - Typography::IconSize::Compact - Spacing::Small, 0)
            .width();
    const QString label = longest.data(Qt::DisplayRole).toString();
    const QFontMetrics metrics(listView->font());

    EXPECT_GT(popupCardRect(popup).width(), cb->width());
    EXPECT_EQ(metrics.elidedText(label, Qt::ElideRight, textWidth), label);
}

TEST_F(ComboBoxTest, PopupClampsNearRightEdge)
{
    window->resize(300, 240);
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(230, 40, 120, Spacing::ControlHeight::Standard);
    cb->addItems({"One", "Two", "Three"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    const QRect card = popupCardRect(popup);

    EXPECT_LE(card.right(), window->width() - 4);
    EXPECT_NE(card.left(), cb->geometry().left());
}

TEST_F(ComboBoxTest, EscapeAndOutsidePressDismissPopup)
{
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(80, 80, 180, Spacing::ControlHeight::Standard);
    cb->addItems({"Alpha", "Beta", "Gamma"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    QTest::keyClick(popup, Qt::Key_Escape);
    QApplication::processEvents();
    EXPECT_FALSE(popup->isOpen());

    popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, QPoint(8, 8));
    QApplication::processEvents();
    EXPECT_FALSE(popup->isOpen());
}

TEST_F(ComboBoxTest, PopupShadowMarginPressDismissesAsOutsideVisibleCard)
{
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(80, 80, 180, Spacing::ControlHeight::Standard);
    cb->addItems({"Alpha", "Beta", "Gamma"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    ASSERT_TRUE(popup->isOpen());

    const int shadow = Spacing::Standard;
    QTest::mouseClick(popup, Qt::LeftButton, Qt::NoModifier, QPoint(shadow / 2, shadow + 8));
    QApplication::processEvents();

    EXPECT_FALSE(popup->isOpen());
}

TEST_F(ComboBoxTest, OwnerPressDismissesWithoutImmediateReopen)
{
    ComboBox* cb = new ComboBox(window);
    cb->setGeometry(80, 80, 180, Spacing::ControlHeight::Standard);
    cb->addItems({"Alpha", "Beta", "Gamma"});

    auto* popup = openPopupFor(cb, window);
    ASSERT_NE(popup, nullptr);
    ASSERT_TRUE(popup->isOpen());

    QTest::mouseClick(cb, Qt::LeftButton, Qt::NoModifier, QPoint(8, 8));
    QApplication::processEvents();
    EXPECT_FALSE(popup->isOpen());
}

TEST_F(ComboBoxTest, PopupSelectedCheckmarkIsSingleAndFollowsReadingDirection)
{
    ComboBox cb(window);
    cb.setGeometry(40, 40, 184, Spacing::ControlHeight::Standard);
    cb.addItems({"Home", "Settings", "Scrolling"});
    for (bool strongSelectedBackground : {false, true}) {
        SCOPED_TRACE(strongSelectedBackground);
        if (strongSelectedBackground) {
            ASSERT_TRUE(cb.setThemeOverrides({{"light", QJsonObject{{"subtleSecondary", "#808080"}}},
                {"dark", QJsonObject{{"subtleSecondary", "#808080"}}}}));
            ASSERT_EQ(cb.themeColorsRef().subtleSecondary, QColor("#808080"));
        }
        for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
            SCOPED_TRACE(direction);
            cb.setLayoutDirection(direction);
            for (int row = 0; row < cb.count(); ++row) {
                SCOPED_TRACE(row);
                cb.setCurrentIndex(row);
                auto* popup = openPopupFor(&cb, window);
                ASSERT_NE(popup, nullptr);
                auto* listView = popup->findChild<fluent::collections::ListView*>("ComboBoxPopupListView");
                ASSERT_NE(listView, nullptr);
                QApplication::processEvents();
                EXPECT_FALSE(listView->selectionIndicatorVisible());
                const QRectF marker = accentBoundsInViewport(&cb, listView);
                EXPECT_GT(marker.width(), 4.5);
                EXPECT_LE(marker.width(), Typography::IconSize::Compact);
                EXPECT_LE(marker.height(), Typography::IconSize::Compact);
                EXPECT_EQ(marker.center().x() > listView->viewport()->width() / 2, direction == Qt::LeftToRight);
                const QRectF item = static_cast<QListView*>(listView)->visualRect(listView->model()->index(row, 0));
                EXPECT_NEAR(marker.center().y(), item.center().y(), 2.0);
                cb.hidePopup();
            }
        }
    }
}

TEST_F(ComboBoxTest, PlaceholderTextRendersWhenEmptyAndSyncsWhenEditable)
{
    ComboBox cb(window);
    cb.setGeometry(40, 40, 200, Spacing::ControlHeight::Standard);
    cb.addItems({"Alpha", "Beta"});
    cb.setCurrentIndex(-1);
    EXPECT_EQ(cb.currentIndex(), -1);
    EXPECT_TRUE(cb.currentText().isEmpty());

    const QImage withoutPlaceholder = cb.grab().toImage();
    cb.setPlaceholderText(QStringLiteral("Select item"));
    const QImage withPlaceholder = cb.grab().toImage();
    EXPECT_NE(withPlaceholder, withoutPlaceholder);

    cb.setEditable(true);
    ASSERT_NE(cb.lineEdit(), nullptr);
    EXPECT_EQ(cb.lineEdit()->placeholderText(), QStringLiteral("Select item"));

    cb.setEditable(false);
    cb.setCurrentIndex(0);
    EXPECT_EQ(cb.currentText(), QStringLiteral("Alpha"));
    EXPECT_NE(cb.grab().toImage(), withPlaceholder);
}

TEST_F(ComboBoxTest, VisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST")) {
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    }

    auto* mainLayout = new QVBoxLayout(window);
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    ComboBox* openStateCombo = nullptr;

    // Title
    auto* title = new QLabel("ComboBox — WinUI 3 Fluent Design", window);
    title->setFont(window->themeFont(Typography::FontRole::Subtitle).toQFont());
    mainLayout->addWidget(title);

    // Example 1: Color ComboBox (from WinUI Gallery)
    {
        auto* label = new QLabel("Colors (inline items):", window);
        label->setFont(window->themeFont(Typography::FontRole::BodyStrong).toQFont());
        mainLayout->addWidget(label);

        auto* combo = new ComboBox(window);
        combo->addItems({"Yellow", "Green", "Blue", "Red"});
        combo->setCurrentIndex(0);
        combo->setFixedWidth(200);
        mainLayout->addWidget(combo);
        openStateCombo = combo;
    }

    // Example 2: Font family ComboBox
    {
        auto* label = new QLabel("Fonts (ItemsSource):", window);
        label->setFont(window->themeFont(Typography::FontRole::BodyStrong).toQFont());
        mainLayout->addWidget(label);

        auto* combo = new ComboBox(window);
        combo->addItems({"Arial", "Comic Sans MS", "Courier New", Typography::FontFamily::UIText, "Times New Roman"});
        combo->setCurrentIndex(3); // Bundled FluentQt UI face
        combo->setFixedWidth(200);
        mainLayout->addWidget(combo);
    }

    // Example 3: Disabled ComboBox
    {
        auto* label = new QLabel("Disabled:", window);
        label->setFont(window->themeFont(Typography::FontRole::BodyStrong).toQFont());
        mainLayout->addWidget(label);

        auto* combo = new ComboBox(window);
        combo->addItems({"Item 1", "Item 2", "Item 3"});
        combo->setCurrentIndex(0);
        combo->setEnabled(false);
        combo->setFixedWidth(200);
        mainLayout->addWidget(combo);
    }

    // Example 4: Many items
    {
        auto* label = new QLabel("Many items (scroll):", window);
        label->setFont(window->themeFont(Typography::FontRole::BodyStrong).toQFont());
        mainLayout->addWidget(label);

        auto* combo = new ComboBox(window);
        QStringList items;
        for (int i = 1; i <= 20; ++i)
            items << QString("Item %1").arg(i);
        combo->addItems(items);
        combo->setCurrentIndex(5);
        combo->setFixedWidth(200);
        mainLayout->addWidget(combo);
    }

    // Example 5: Editable ComboBox (Font sizes)
    {
        auto* label = new QLabel("Editable (Font sizes):", window);
        label->setFont(window->themeFont(Typography::FontRole::BodyStrong).toQFont());
        mainLayout->addWidget(label);

        auto* combo = new ComboBox(window);
        combo->addItems({"8", "9", "10", "11", "12", "14", "16", "18", "20", "24", "28", "36", "48", "72"});
        combo->setEditable(true);
        combo->setCurrentIndex(4); // 12
        combo->setFixedWidth(200);
        mainLayout->addWidget(combo);
    }

    mainLayout->addStretch();

    // Theme switch button (bottom-right corner)
    auto* themeBtn = new fluent::basicinput::Button("Switch Theme", window);
    themeBtn->setFluentStyle(fluent::basicinput::Button::Accent);
    themeBtn->setFixedSize(120, 32);
    themeBtn->anchors()->bottom = {window, fluent::AnchorLayout::Edge::Bottom, -20};
    themeBtn->anchors()->right = {window, fluent::AnchorLayout::Edge::Right, -20};
    mainLayout->addWidget(themeBtn);
    QObject::connect(themeBtn, &fluent::basicinput::Button::clicked, []() {
        fluent::FluentElement::setTheme(fluent::FluentElement::currentTheme() == fluent::FluentElement::Light
                ? fluent::FluentElement::Dark
                : fluent::FluentElement::Light);
    });

    window->show();
    QTimer::singleShot(0, window, [openStateCombo]() {
        if (openStateCombo)
            openStateCombo->showPopup();
    });
    qApp->exec();
}
