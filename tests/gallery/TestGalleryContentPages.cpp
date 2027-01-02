#include <gtest/gtest.h>

#ifdef FLUENT_QT_HAS_QML_BRIDGE
#include <FluentQt/QmlBridge.h>
#endif
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
#include <FluentQt/WebBridge.h>
#endif

#include <algorithm>
#include <functional>
#include <memory>
#include <tuple>

#include <QAction>
#include <QApplication>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QBoxLayout>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QEvent>
#include <QFrame>
#include <QFile>
#include <cmath>
#include <QFontDatabase>
#include <QGraphicsOpacityEffect>
#include <QImage>
#include <QInputMethodEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QLabel>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QMargins>
#include <QPoint>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPixmap>
#include <QPainter>
#include <QSvgRenderer>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSortFilterProxyModel>
#include <QSet>
#include <QSizePolicy>
#include <QStringList>
#include <QTest>
#include <QHelpEvent>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextEdit>
#include <QTimer>
#include <QVector>
#include <QVariantAnimation>
#include <QWidget>
#include <QtMath>

#include "components/basicinput/Button.h"
#include "components/basicinput/TreeSelect.h"
#include "components/basicinput/CheckBox.h"
#include "components/basicinput/FileDropZone.h"
#include "components/basicinput/HyperlinkButton.h"
#include "components/collections/FileListView.h"
#include "components/collections/DataGrid.h"
#include "components/collections/FlipView.h"
#include "components/collections/DataGridEditModel.h"
#include "components/layout/DataGridToolBar.h"
#include "components/layout/PropertyPanel.h"
#include "components/basicinput/ColorPicker.h"
#ifdef FLUENT_QT_HAS_CHART_TOOLS
#include <FluentQt/ChartTools.h>
#endif
#include "components/charts/ChartView.h"
#include "components/charts/ChartModel.h"
#include "components/charts/HeatMapChart.h"
#include "components/textfields/NumberBox.h"
#include "components/layout/ListDetailView.h"
#include "components/particles/ParticleBackdrop.h"
#include "components/basicinput/ComboBox.h"
#include "components/basicinput/CompoundButton.h"
#include "components/basicinput/MultiSelectComboBox.h"
#include "components/basicinput/Slider.h"
#include "components/basicinput/RangeSlider.h"
#include "components/basicinput/ToggleButton.h"
#include "components/basicinput/ToggleSwitch.h"
#include "components/date_time/DateTimeRangePicker.h"
#include "compatibility/QtCompat.h"
#include "components/collections/ListView.h"
#include "components/collections/Transfer.h"
#include "components/collections/CollectionViewBackdrop_p.h"
#include "components/dialogs_flyouts/Popup.h"
#include "components/dialogs_flyouts/Flyout.h"
#include "components/collections/TreeView.h"
#include "components/collections/Timeline.h"
#include "components/collections/TimeScrubber.h"
#include "components/textfields/DiffView.h"
#include "components/textfields/MarkdownView.h"
#include "components/dialogs_flyouts/CoachMark.h"
#include "components/foundation/FluentElement.h"
#include "components/foundation/MotionPolicy.h"
#include "components/layout/Field.h"
#include "components/navigation/AddressBar.h"
#include "components/navigation/NavigationView.h"
#include "components/navigation/StackContentHost.h"
#include "components/foundation/FontIcon.h"
#include "components/foundation/QMLPlus.h"
#include "components/foundation/overlay/OverlayGeometry.h"
#include "components/layout/Accordion.h"
#include "components/layout/Card.h"
#include "components/layout/Divider.h"
#include "components/layout/Expander.h"
#include "components/menus_toolbars/CommandBar.h"
#include "components/menus_toolbars/CommandPalette.h"
#include "components/menus_toolbars/CommandBarFlyout.h"
#include "components/menus_toolbars/Menu.h"
#include "components/navigation/SelectorBar.h"
#include "components/scrolling/AnnotatedScrollBar.h"
#include "components/scrolling/PipsPager.h"
#include "components/scrolling/ImageViewer.h"
#include "components/scrolling/ScrollView.h"
#include "components/status_info/Avatar.h"
#include "components/status_info/InfoBadge.h"
#include "components/status_info/ProgressRing.h"
#include "components/status_info/ProgressBar.h"
#include "components/status_info/Shimmer.h"
#include "components/status_info/SplashScreen.h"
#include "components/status_info/ToolTip.h"
#include "components/status_info/Toast.h"
#include "components/textfields/EditingCommandRouter.h"
#include "components/textfields/Label.h"
#include "components/basicinput/RadioButton.h"
#include "components/textfields/LineEdit.h"
#include "components/textfields/TagInput.h"
#include "components/textfields/TextEdit.h"
#include "design/Spacing.h"
#include "design/Typography.h"
#include "model/GalleryComponentCatalog.h"
#include "model/GalleryContentCatalog.h"
#include "model/GalleryPythonSnippetCatalog.h"
#include "platform/GalleryPlatform.h"
#include "utils/Inspector.h"
#include "view/pages/GalleryCategoryPage.h"
#include "view/widgets/GalleryCodeBlock.h"
#include "view/pages/GalleryComponentPage.h"
#include "view/pages/GalleryContentPage.h"
#include "view/pages/GalleryFoundationTopicPage.h"
#include "view/pages/SettingsPage.h"
#include "view/widgets/GalleryComponentReferenceCard.h"
#include "view/widgets/GalleryEntryGrid.h"
#include "view/widgets/GalleryIconTile.h"
#include "view/support/GalleryArtwork.h"
#include "view/widgets/GalleryIconBrowser.h"
#include "view/widgets/GalleryLanguageSelector.h"
#include "view/widgets/GallerySampleCard.h"
#include "view/widgets/GallerySampleCatalog.h"
#include "view/widgets/samples/SampleBuilders.h"
#include "view/widgets/samples/WebViewSample.h"
#include "view/shell/GalleryWindow.h"
#include "view/support/GalleryToast.h"
#include "viewmodel/GalleryNavigationViewModel.h"
#include "viewmodel/GallerySettings.h"
#include "QtTestEnvironment.h"
#include "VisualGeometryTestUtils.h"

using fluent::gallery::GalleryCategoryPage;
using fluent::gallery::GalleryCodeBlock;
using fluent::gallery::GalleryCodeLanguage;
using fluent::gallery::GalleryComponentPage;
using fluent::gallery::GalleryComponentPageOptions;
using fluent::gallery::GalleryComponentReferenceCard;
using fluent::gallery::GalleryContentPage;
using fluent::gallery::GalleryEntryGrid;
using fluent::gallery::GalleryFoundationTopicPage;
using fluent::gallery::GalleryIconBrowser;
using fluent::gallery::GalleryNavigationViewModel;
using fluent::gallery::GallerySampleCard;
using fluent::gallery::GalleryWindow;
using fluent::gallery::GalleryPythonSnippetCatalog;
using fluent::gallery::galleryComponentCatalog;
using fluent::gallery::galleryComponentReference;
using fluent::gallery::galleryControlImageResource;
using fluent::gallery::galleryContentCatalog;
using fluent::gallery::galleryContentEntry;
using fluent::gallery::galleryPythonSnippet;
using fluent::gallery::galleryPythonSnippetCount;
using fluent::gallery::galleryPythonSnippetsAvailable;
using fluent::collections::TreeView;
using fluent::menus_toolbars::CommandBar;
using fluent::menus_toolbars::CommandBarFlyout;
using fluent::menus_toolbars::FluentMenu;
using fluent::textfields::EditingCommandRouter;
using fluent::textfields::LineEdit;
using fluent::textfields::TextEdit;
using fluent::basicinput::Button;
using fluent::basicinput::ComboBox;
using fluent::basicinput::MultiSelectComboBox;

namespace {

class ResizablePreview final : public QWidget {
public:
    explicit ResizablePreview(QWidget* parent = nullptr) : QWidget(parent)
    {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return QSize(180, m_preferredHeight); }

    void setPreferredHeight(int height)
    {
        m_preferredHeight = height;
        updateGeometry();
    }

private:
    int m_preferredHeight = 40;
};

int expectedButtonRowSpacing(int requested)
{
    return fluentAdjacentButtonRowSpacing(requested);
}

QRect mappedRectInAncestor(const QWidget* widget, const QWidget* ancestor)
{
    return QRect(widget->mapTo(const_cast<QWidget*>(ancestor), QPoint(0, 0)), widget->size());
}

GallerySampleCard* sampleCardById(GalleryComponentPage* page, const QString& sampleId)
{
    if (!page)
        return nullptr;
    for (GallerySampleCard* card : page->sampleCards()) {
        if (card && card->sampleId() == sampleId)
            return card;
    }
    return nullptr;
}

Button* buttonWithText(QWidget* root, const QString& text)
{
    if (!root)
        return nullptr;
    const auto buttons = root->findChildren<Button*>();
    for (Button* button : buttons) {
        if (button && button->text() == text)
            return button;
    }
    return nullptr;
}

bool findSampleById(const QString& route, const QString& sampleId, fluent::gallery::GallerySample* outSample)
{
    const auto samples = fluent::gallery::gallerySamplesForRoute(route);
    for (const auto& sample : samples) {
        if (sample.id == sampleId) {
            if (outSample)
                *outSample = sample;
            return true;
        }
    }
    return false;
}

bool actionUsesStandardKey(const QAction* action, QKeySequence::StandardKey key)
{
    if (!action)
        return false;
    const QList<QKeySequence> bindings = QKeySequence::keyBindings(key);
    for (const QKeySequence& shortcut : action->shortcuts()) {
        for (const QKeySequence& binding : bindings) {
            if (shortcut.matches(binding) == QKeySequence::ExactMatch) {
                return true;
            }
        }
    }
    return false;
}

QList<Button*> directButtonsLeftToRight(QWidget* root)
{
    QList<Button*> buttons =
        root ? root->findChildren<Button*>(QString(), Qt::FindDirectChildrenOnly) : QList<Button*>();
    std::sort(buttons.begin(), buttons.end(), [root](Button* left, Button* right) {
        return mappedRectInAncestor(left, root).x() < mappedRectInAncestor(right, root).x();
    });
    return buttons;
}

int horizontalGapInAncestor(const QWidget* left, const QWidget* right, const QWidget* ancestor)
{
    const QRect leftRect = mappedRectInAncestor(left, ancestor);
    const QRect rightRect = mappedRectInAncestor(right, ancestor);
    return rightRect.x() - (leftRect.x() + leftRect.width());
}

bool isContainedIn(const QWidget* child, const QWidget* parent, int tolerance = 0)
{
    if (!child || !parent)
        return false;
    const QRect bounds = parent->rect().adjusted(-tolerance, -tolerance, tolerance, tolerance);
    return bounds.contains(mappedRectInAncestor(child, parent));
}

fluent::FluentElement* firstFluentElement(QWidget* root)
{
    if (!root)
        return nullptr;
    if (auto* element = dynamic_cast<fluent::FluentElement*>(root))
        return element;
    for (QWidget* widget : root->findChildren<QWidget*>()) {
        if (auto* element = dynamic_cast<fluent::FluentElement*>(widget))
            return element;
    }
    return nullptr;
}

QWidget* firstFocusableWidget(QWidget* root)
{
    if (!root)
        return nullptr;
    QList<QWidget*> candidates{root};
    candidates.append(root->findChildren<QWidget*>());
    for (QWidget* candidate : candidates) {
        if (candidate && candidate->isEnabled() && candidate->isVisibleTo(root)
            && candidate->focusPolicy() != Qt::NoFocus) {
            return candidate;
        }
    }
    return nullptr;
}

template <typename PageType> PageType* waitForCurrentPage(GalleryWindow& window, int timeoutMs = 5000)
{
    // Route construction is queued behind page transitions and preview cleanup.
    // zh_CN: 路由构建须等待页面过渡和预览清理，以目标页面就绪作为完成条件。
    PageType* page = nullptr;
    const QString routeId = window.currentRouteId();
    const bool ready = QTest::qWaitFor(
        [&] {
            page = dynamic_cast<PageType*>(window.currentContentPage());
            return page && page->routeId() == routeId;
        },
        timeoutMs);
    return ready ? page : nullptr;
}

} // namespace

class GalleryContentPagesTest : public ::testing::Test {
protected:
    static void SetUpTestSuite()
    {
#ifdef FLUENT_QT_HAS_QML_BRIDGE
        // Route sweeps create Quick surfaces without the Gallery application entry point.
        // Match its default shared OpenGL backend before the first QML page is built.
        // zh_CN: 路由遍历绕过 Gallery 应用入口；创建首个 QML 页面前选择相同的默认共享 OpenGL 后端。
        fluent::qmlbridge::QmlSession::prepareApplication();
        ASSERT_TRUE(
            fluent::qmlbridge::QmlSession::isGraphicsApiCompatible(fluent::qmlbridge::QmlSession::GraphicsApi::OpenGL));
#endif
    }

    void SetUp() override { fluent::FluentElement::setTheme(fluent::FluentElement::Light); }

    void TearDown() override { fluent::FluentElement::setTheme(fluent::FluentElement::Light); }
};

class ExposedGalleryContentPage final : public GalleryContentPage {
public:
    ExposedGalleryContentPage() : GalleryContentPage(QStringLiteral("test"), QStringLiteral("Test")) {}

    fluent::textfields::Label* addBody(const QString& text) { return addBodyText(text); }

    fluent::textfields::Label* addHeader(const QString& text) { return addSectionHeader(text); }

    void trackSecondary(fluent::textfields::Label* label) { trackLabelColor(label, TextRole::Secondary); }
};

TEST_F(GalleryContentPagesTest, Contract_TransferSampleUsesBorrowedModelAndStableMembership)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("transfer"), QStringLiteral("transfer-project-members"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* transfer = preview->findChild<fluent::collections::Transfer*>();
    ASSERT_NE(transfer, nullptr);
    ASSERT_EQ(transfer->model()->rowCount(), 6);
    EXPECT_EQ(transfer->selectedKeys(), (QStringList{"zhou", "shen"}));
    transfer->setSourceFilter(QStringLiteral("Lin Xiao"));
    ASSERT_EQ(transfer->sourceView()->model()->rowCount(), 1);
    transfer->sourceView()->selectionModel()->select(transfer->sourceView()->model()->index(0, 0),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    transfer->addSelected();
    EXPECT_TRUE(transfer->selectedKeys().contains(QStringLiteral("lin")));
    EXPECT_EQ(transfer->model()->rowCount(), 6);
    auto* status = preview->findChild<fluent::textfields::Label*>(QStringLiteral("transferMemberCount"));
    ASSERT_NE(status, nullptr);
    EXPECT_TRUE(status->text().startsWith(QStringLiteral("3 project members")));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("setSelectedKeys")));
    EXPECT_EQ(sample.sourceFiles.size(), 1);
}

TEST_F(GalleryContentPagesTest, Contract_CaretCompletionPreservesPopupSurfaceInCompositedWindow)
{
    QWidget host;
    host.setAttribute(Qt::WA_TranslucentBackground);
    fluent::windowing::BackdropState state;
    state.surfaceMode = fluent::windowing::BackdropSurfaceMode::CompositedTransparent;
    fluent::windowing::publishWindowBackdropState(&host, state);
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("text-edit"), QStringLiteral("text-edit-caret-completion"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(&host));
    auto* results = preview->findChild<fluent::collections::ListView*>(QStringLiteral("caretCompletionResults"));
    ASSERT_NE(results, nullptr);
    EXPECT_EQ(results->window(), &host);
    EXPECT_FALSE(fluent::collections::detail::shouldClearCompositedViewport(results));
}

TEST_F(GalleryContentPagesTest, Contract_CaretCompletionPreservesFocusInsertionUndoAndIme)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("text-edit"), QStringLiteral("text-edit-caret-completion"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(740, 400);
    preview->show();
    preview->activateWindow();
    auto* editor = preview->findChild<fluent::textfields::TextEdit*>(QStringLiteral("caretCompletionEditor"));
    ASSERT_NE(editor, nullptr);
    editor->setFocus();
    ASSERT_TRUE(QTest::qWaitFor([&]() { return preview->property("completionOpen").toBool(); }, 1500));
    EXPECT_EQ(QApplication::focusWidget(), editor->focusProxy());
    auto* results = preview->findChild<fluent::collections::ListView*>(QStringLiteral("caretCompletionResults"));
    ASSERT_NE(results, nullptr);
    const QString originalText = editor->toPlainText();
    const int originalPosition = editor->textCursor().position();
    for (const auto modifiers : {Qt::NoModifier, Qt::KeypadModifier}) {
        SCOPED_TRACE(static_cast<int>(modifiers));
        results->setCurrentIndex(results->model()->index(0, 0));
        for (const auto step :
            {std::make_pair(Qt::Key_Down, 1), std::make_pair(Qt::Key_Up, 0), std::make_pair(Qt::Key_Up, 1)}) {
            QTest::keyClick(editor->focusProxy(), step.first, modifiers);
            EXPECT_EQ(results->currentIndex().row(), step.second);
            EXPECT_EQ(editor->textCursor().position(), originalPosition);
            EXPECT_EQ(editor->toPlainText(), originalText);
            EXPECT_EQ(QApplication::focusWidget(), editor->focusProxy());
        }
    }
    QTest::keyClick(editor->focusProxy(), Qt::Key_Enter, Qt::KeypadModifier);
    EXPECT_TRUE(editor->toPlainText().endsWith(QStringLiteral("@Lin Yue ")));
    EXPECT_EQ(QApplication::focusWidget(), editor->focusProxy());
    editor->textCursor().document()->undo();
    EXPECT_TRUE(editor->toPlainText().endsWith(QStringLiteral("@lin")));

    editor->setPlainText(QString::fromUtf8("🙂 Review @zhou"));
    auto cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    ASSERT_TRUE(QTest::qWaitFor([&]() { return preview->property("completionOpen").toBool(); }, 1000));
    QTest::keyClick(editor->focusProxy(), Qt::Key_Return);
    EXPECT_EQ(editor->toPlainText(), QString::fromUtf8("🙂 Review @Zhou Ning "));

    editor->setPlainText(QStringLiteral("Review @lin"));
    cursor = editor->textCursor();
    cursor.movePosition(QTextCursor::End);
    editor->setTextCursor(cursor);
    ASSERT_TRUE(QTest::qWaitFor([&]() { return preview->property("completionOpen").toBool(); }, 1000));
    QInputMethodEvent preedit(QStringLiteral("林"), {});
    QApplication::sendEvent(editor->focusProxy(), &preedit);
    ASSERT_TRUE(QTest::qWaitFor([&]() { return !preview->property("completionOpen").toBool(); }, 1000));
    EXPECT_TRUE(editor->toPlainText().endsWith(QStringLiteral("@lin")));
    QInputMethodEvent cancel;
    QApplication::sendEvent(editor->focusProxy(), &cancel);
}

TEST_F(GalleryContentPagesTest, DateTimeRangeSamplesUseNativeNullableValues)
{
    const auto samples = fluent::gallery::gallerySamplesForRoute(QStringLiteral("date-time-range-picker"));
    ASSERT_EQ(samples.size(), 4);
    QWidget host;
    for (const auto& sample : samples) {
        SCOPED_TRACE(sample.id.toStdString());
        QWidget* preview = sample.createPreview(&host);
        auto* picker = sample.id == QStringLiteral("date-time-range-reporting-periods")
            ? preview->findChild<fluent::date_time::DateTimeRangePicker*>(QStringLiteral("reportRangePicker"))
            : qobject_cast<fluent::date_time::DateTimeRangePicker*>(preview);
        ASSERT_NE(picker, nullptr);
        EXPECT_TRUE(picker->isRangeValid());
        EXPECT_TRUE(picker->startDateTime().isValid());
        if (sample.id == QStringLiteral("date-time-range-dates")) {
            EXPECT_EQ(picker->startDateTime().date(), QDate(2025, 10, 1));
            EXPECT_FALSE(picker->isTimeEnabled());
            EXPECT_EQ(picker->endDateTime().date(), QDate(2025, 11, 1));
        } else if (sample.id == QStringLiteral("date-time-range-time")) {
            EXPECT_EQ(picker->startDateTime().date(), QDate(2025, 10, 1));
            EXPECT_EQ(picker->startDateTime().time(), QTime(10, 10));
            EXPECT_EQ(picker->endDateTime().time(), QTime(15, 10));
        } else if (sample.id == QStringLiteral("date-time-range-reporting-periods")) {
            EXPECT_FALSE(picker->isTimeEnabled());
            EXPECT_EQ(picker->startDateTime().date(), QDate(2025, 10, 13));
            EXPECT_EQ(picker->endDateTime().date(), QDate(2025, 10, 19));
            auto* localeBox = preview->findChild<fluent::basicinput::ComboBox*>(QStringLiteral("reportWeekLocale"));
            auto* refBox = preview->findChild<fluent::basicinput::ComboBox*>(QStringLiteral("reportReferenceDate"));
            auto* q2 = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("reportQuarter2"));
            auto* summary = preview->findChild<fluent::textfields::Label*>(QStringLiteral("reportRangeSummary"));
            ASSERT_TRUE(localeBox && refBox && q2 && summary);
            localeBox->setCurrentIndex(1);
            EXPECT_EQ(picker->startDateTime().date(), QDate(2025, 10, 12));
            EXPECT_EQ(picker->endDateTime().date(), QDate(2025, 10, 18));
            localeBox->setCurrentIndex(0);
            refBox->setCurrentIndex(1);
            EXPECT_EQ(picker->startDateTime().date(), QDate(2024, 12, 30));
            EXPECT_EQ(picker->endDateTime().date(), QDate(2025, 1, 5));
            q2->click();
            EXPECT_EQ(picker->startDateTime().date(), QDate(2025, 4, 1));
            EXPECT_EQ(picker->endDateTime().date(), QDate(2025, 6, 30));
            localeBox->setCurrentIndex(1);
            EXPECT_EQ(summary->text(),
                QStringLiteral("Range: 2025-04-01 to 2025-06-30 (91 days) · Week starts Sunday"));
            const QDateTime day = picker->startDateTime();
            picker->clearStart();
            EXPECT_TRUE(summary->text().startsWith(QStringLiteral("Through 2025-06-30")));
            picker->clear();
            EXPECT_TRUE(summary->text().startsWith(QStringLiteral("Any date")));
            picker->setStartDateTime(day);
            EXPECT_TRUE(summary->text().startsWith(QStringLiteral("From 2025-04-01")));
            picker->setEndDateTime(day);
            EXPECT_TRUE(summary->text().contains(QStringLiteral("(1 day)")));
            picker->setEndDateTime(day.addDays(-1));
            EXPECT_TRUE(summary->text().startsWith(QStringLiteral("End precedes start")));
        } else {
            EXPECT_EQ(picker->startDateTime().date(), QDate(2025, 10, 1));
            EXPECT_FALSE(picker->endDateTime().isValid());
        }
    }
}

TEST_F(GalleryContentPagesTest, ContentTextRolesAreAppliedBeforeFirstPaint)
{
    ExposedGalleryContentPage page;
    auto* body = page.addBody(QStringLiteral("Body"));
    auto* section = page.addHeader(QStringLiteral("Section"));
    auto* status = new fluent::textfields::Label(QStringLiteral("Status"), &page);
    page.trackSecondary(status);

    ASSERT_NE(page.titleLabel(), nullptr);
    ASSERT_NE(body, nullptr);
    ASSERT_NE(section, nullptr);
    EXPECT_EQ(page.titleLabel()->textColorRole(), fluent::textfields::Label::TextColorRole::Primary);
    EXPECT_EQ(section->textColorRole(), fluent::textfields::Label::TextColorRole::Primary);
    EXPECT_EQ(body->textColorRole(), fluent::textfields::Label::TextColorRole::Secondary);
    EXPECT_EQ(status->textColorRole(), fluent::textfields::Label::TextColorRole::Secondary);

    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    page.onThemeUpdated();
    EXPECT_EQ(body->textColorRole(), fluent::textfields::Label::TextColorRole::Secondary);
}

TEST_F(GalleryContentPagesTest, FontIconCustomFontSamplePreservesVisualStates)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("font-icon"), QStringLiteral("font-icon-custom-font"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    const auto icons = preview->findChildren<fluent::FontIcon*>();
    ASSERT_EQ(icons.size(), 3);
    const QString family = Typography::fontStyle(Typography::FontRole::Body).family;
    for (auto* icon : icons) {
        EXPECT_EQ(icon->fontFamily(), family);
        EXPECT_EQ(icon->glyph(), QStringLiteral("F"));
        EXPECT_EQ(icon->iconSize(), 24);
        EXPECT_FALSE(icon->accessibleName().isEmpty());
        EXPECT_EQ(icon->focusPolicy(), Qt::NoFocus);
        EXPECT_TRUE(icon->testAttribute(Qt::WA_TransparentForMouseEvents));
    }
    EXPECT_DOUBLE_EQ(icons.at(1)->rotation(), 90.0);
    EXPECT_FALSE(icons.at(2)->isEnabled());
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("setFontFamily(family)")));
}

// Task 6.1: seeded content routes resolve and stay consistent with navigation routes.
TEST_F(GalleryContentPagesTest, ContentCatalogSeededRoutesMatchNavigation)
{
    GalleryNavigationViewModel navigationViewModel;

    const QStringList seededRouteIds{QStringLiteral("home"), QStringLiteral("basic-input"),
        QStringLiteral("collections"), QStringLiteral("navigation"), QStringLiteral("button"),
        QStringLiteral("tree-view"), QStringLiteral("tab-view")};

    for (const QString& routeId : seededRouteIds) {
        const auto* entry = galleryContentEntry(routeId);
        ASSERT_NE(entry, nullptr) << routeId.toStdString();
        EXPECT_EQ(entry->routeId, routeId);
        EXPECT_NE(navigationViewModel.itemById(routeId), nullptr) << routeId.toStdString();
    }

    // Settings stays footer-owned and out of the content catalog.
    EXPECT_EQ(galleryContentEntry(QStringLiteral("settings")), nullptr);

    // Every catalog entry must correspond to a known navigation route.
    for (const auto& entry : galleryContentCatalog()) {
        EXPECT_NE(navigationViewModel.itemById(entry.routeId), nullptr) << entry.routeId.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, FoundationLandingOrderMatchesNavigation)
{
    GalleryNavigationViewModel navigationViewModel;
    QStringList navigationRouteIds;
    for (const auto& item : navigationViewModel.items()) {
        if (item.parentId == QStringLiteral("foundation"))
            navigationRouteIds.append(item.id);
    }

    const auto* foundationEntry = galleryContentEntry(QStringLiteral("foundation"));
    ASSERT_NE(foundationEntry, nullptr);
    EXPECT_EQ(navigationRouteIds, foundationEntry->relatedRouteIds);
}

TEST_F(GalleryContentPagesTest, QmlPlusExamplesStayShortAndOrderedByPrerequisite)
{
    const QStringList expectedIds = {QStringLiteral("qmlplus-binding-one-way"),
        QStringLiteral("qmlplus-binding-two-way"), QStringLiteral("qmlplus-binding-computed"),
        QStringLiteral("qmlplus-binding-pause"), QStringLiteral("qmlplus-state-manual"),
        QStringLiteral("qmlplus-state-conditional"), QStringLiteral("qmlplus-state-inheritance"),
        QStringLiteral("qmlplus-state-binding-restore"), QStringLiteral("qmlplus-behavior"),
        QStringLiteral("qmlplus-transition"), QStringLiteral("qmlplus-anchors-center"),
        QStringLiteral("qmlplus-anchors-state")};
    const auto samples = fluent::gallery::gallerySamplesForRoute(QStringLiteral("foundation-qmlplus"));
    ASSERT_EQ(samples.size(), expectedIds.size());
    for (int index = 0; index < samples.size(); ++index) {
        const auto& sample = samples.at(index);
        SCOPED_TRACE(sample.id.toStdString());
        EXPECT_EQ(sample.id, expectedIds.at(index));
        EXPECT_TRUE(static_cast<bool>(sample.createPreview));
        EXPECT_FALSE(sample.codeSnippet.isEmpty());
        EXPECT_LE(sample.codeSnippet.count(QLatin1Char('\n')) + 1, 24);
        EXPECT_TRUE(sample.usageSnippet.isEmpty());
        EXPECT_FALSE(sample.supplementary);
    }

    const auto* entry = galleryContentEntry(QStringLiteral("foundation-qmlplus"));
    ASSERT_NE(entry, nullptr);
    GalleryNavigationViewModel navigationViewModel;
    GalleryFoundationTopicPage page(*entry, navigationViewModel);
    EXPECT_EQ(page.findChildren<QWidget*>(QStringLiteral("gallerySampleCard")).size(), expectedIds.size());
    EXPECT_EQ(page.findChildren<GalleryCodeBlock*>().size(), expectedIds.size());
}

TEST_F(GalleryContentPagesTest, DataGridExamplesKeepTableBehaviorIndependentOfToolBar)
{
    const auto samples = fluent::gallery::gallerySamplesForRoute(QStringLiteral("data-grid"));
    ASSERT_FALSE(samples.isEmpty());
    EXPECT_EQ(samples.first().id, QStringLiteral("data-grid-pinned-columns"));
    for (const auto& sample : samples) {
        SCOPED_TRACE(sample.id.toStdString());
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        auto* grid = qobject_cast<fluent::collections::DataGrid*>(preview.get());
        if (!grid)
            grid = preview->findChild<fluent::collections::DataGrid*>();
        ASSERT_NE(grid, nullptr);
        EXPECT_FALSE(grid->isScrollChainingEnabled());
        EXPECT_TRUE(preview->findChildren<fluent::layout::DataGridToolBar*>().isEmpty());
        EXPECT_FALSE(sample.codeSnippet.contains(QStringLiteral("DataGridToolBar")));
        if (sample.id == QStringLiteral("data-grid-pinned-columns")) {
            ASSERT_NE(grid->model(), nullptr);
            EXPECT_TRUE(grid->isColumnPinned(0));
            EXPECT_EQ(grid->model()->rowCount(), 2);
            EXPECT_TRUE(grid->model()->setData(grid->model()->index(0, 0), QStringLiteral("Edited project")));
            EXPECT_EQ(grid->model()->index(0, 0).data().toString(), QStringLiteral("Edited project"));
        } else if (sample.id == QStringLiteral("data-grid-custom-cells")) {
            ASSERT_EQ(sample.sourceFiles.size(), 1);
            EXPECT_EQ(sample.sourceFiles.first().name, QStringLiteral("DataGridCustomCellsSample.h"));
            EXPECT_EQ(sample.sourceFiles.first().code, sample.codeSnippet);
            ASSERT_NE(grid->model(), nullptr);
            EXPECT_EQ(grid->model()->rowCount(), 5);
            grid->sortByColumn(3, Qt::DescendingOrder);
            EXPECT_EQ(grid->model()->index(0, 0).data().toString(), QStringLiteral("4"));
        } else if (sample.id == QStringLiteral("data-grid-advanced-options")) {
            ASSERT_EQ(sample.sourceFiles.size(), 1);
            EXPECT_EQ(sample.sourceFiles.first().name, QStringLiteral("DataGridOptionsSample.h"));
            EXPECT_EQ(sample.sourceFiles.first().code, sample.codeSnippet);
            EXPECT_EQ(grid->verticalHeader()->defaultSectionSize(), 30);
            EXPECT_EQ(grid->gridLinesVisibility(), fluent::collections::DataGrid::GridLinesVisibility::Vertical);
            EXPECT_TRUE(grid->alternatingRowColors());
            const auto combos = preview->findChildren<fluent::basicinput::ComboBox*>();
            ASSERT_EQ(combos.size(), 2);
            combos.at(0)->setCurrentIndex(2);
            combos.at(1)->setCurrentIndex(3);
            EXPECT_EQ(grid->verticalHeader()->defaultSectionSize(), 44);
            EXPECT_EQ(grid->gridLinesVisibility(), fluent::collections::DataGrid::GridLinesVisibility::Both);
            const auto switches = preview->findChildren<fluent::basicinput::ToggleSwitch*>();
            ASSERT_EQ(switches.size(), 3);
            switches.at(0)->setIsOn(false);
            switches.at(1)->setIsOn(false);
            switches.at(2)->setIsOn(false);
            EXPECT_FALSE(grid->alternatingRowColors());
            EXPECT_EQ(grid->editTriggers(), QAbstractItemView::NoEditTriggers);
            EXPECT_TRUE(grid->isShowingPlaceholder());
        } else if (sample.id == QStringLiteral("data-grid-order-totals")) {
            ASSERT_EQ(sample.sourceFiles.size(), 1);
            EXPECT_EQ(sample.sourceFiles.first().name, QStringLiteral("DataGridOrderTotalsSample.h"));
            EXPECT_EQ(sample.sourceFiles.first().code, sample.codeSnippet);
            auto* summary = preview->findChild<fluent::textfields::Label*>(QStringLiteral("orderTotalsSummary"));
            auto* pasteButton = preview->findChild<fluent::basicinput::Button*>(
                QStringLiteral("orderPasteSampleButton"));
            auto* resetButton = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("orderResetButton"));
            ASSERT_TRUE(summary && pasteButton && resetButton && grid->model());
            EXPECT_TRUE(grid->isClipboardPasteEnabled());
            EXPECT_EQ(grid->model()->index(0, 3).data().toString(), QStringLiteral("$258.00"));
            EXPECT_TRUE(summary->text().contains(QStringLiteral("$710.50")));
            pasteButton->click();
            EXPECT_TRUE(summary->text().contains(QStringLiteral("$1473.50")));
            EXPECT_EQ(grid->model()->index(0, 3).data().toString(), QStringLiteral("$534.00"));
            const int appended = grid->pasteText(QStringLiteral("HDMI Adapter\t25.00\t3\nUSB Cable\t10.00\t2"),
                grid->model()->index(4, 0));
            EXPECT_EQ(appended, 6);
            EXPECT_EQ(grid->model()->rowCount(), 6);
            resetButton->click();
            EXPECT_EQ(grid->model()->rowCount(), 5);
            EXPECT_TRUE(summary->text().contains(QStringLiteral("$710.50")));
        }
    }
    fluent::gallery::GallerySample toolbar;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("data-grid-tool-bar"), QStringLiteral("data-grid-tool-bar-basic"), &toolbar));
    std::unique_ptr<QWidget> workspace(toolbar.createPreview(nullptr));
    ASSERT_NE(workspace->findChild<fluent::layout::DataGridToolBar*>(), nullptr);
    ASSERT_NE(workspace->findChild<fluent::collections::DataGrid*>(), nullptr);
}

TEST_F(GalleryContentPagesTest, Contract_DataGridHierarchyKeepsNestedExpansion)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-hierarchy", &sample));
    ASSERT_FALSE(sample.sourceFiles.isEmpty());
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* grid = panel->findChild<fluent::collections::DataGrid*>("projectHierarchyGrid");
    ASSERT_TRUE(grid && grid->model());
    panel->resize(720, panel->sizeHint().height());
    panel->show();
    QApplication::processEvents();
    auto* model = grid->model();
    const auto project = [model](int row) { return model->index(row, 0); };
    ASSERT_EQ(model->rowCount(), 7);
    EXPECT_EQ(grid->selectionBehavior(), QAbstractItemView::SelectRows);
    EXPECT_TRUE(grid->isCopyMenuEnabled());
    EXPECT_EQ(grid->currentIndex().data().toString(), "Tables");
    EXPECT_EQ(project(3).data().toString(), "Sorting");
    EXPECT_TRUE(project(2).data(Qt::AccessibleTextRole).toString().contains("expanded", Qt::CaseInsensitive));

    QTest::mouseClick(grid->viewport(), Qt::LeftButton, Qt::NoModifier, grid->visualRect(project(2)).center());
    ASSERT_EQ(model->rowCount(), 5);
    EXPECT_EQ(project(3).data().toString(), "Settings");
    EXPECT_TRUE(project(2).data(Qt::AccessibleTextRole).toString().contains("collapsed", Qt::CaseInsensitive));
    grid->setCurrentIndex(project(0));
    QTest::keyClick(grid, Qt::Key_Left);
    ASSERT_EQ(model->rowCount(), 2);
    EXPECT_EQ(project(1).data().toString(), "Mobile");
    QTest::keyClick(grid, Qt::Key_Right);
    ASSERT_EQ(model->rowCount(), 5);
    EXPECT_EQ(project(2).data().toString(), "Tables");
    EXPECT_EQ(project(3).data().toString(), "Settings");
    grid->setCurrentIndex(project(2));
    QTest::keyClick(grid, Qt::Key_Space);
    ASSERT_EQ(model->rowCount(), 7);
    EXPECT_EQ(project(4).data().toString(), "Editing");

    grid->setLayoutDirection(Qt::RightToLeft);
    grid->setCurrentIndex(project(6));
    QTest::keyClick(grid, Qt::Key_Left);
    ASSERT_EQ(model->rowCount(), 9);
    EXPECT_EQ(project(7).data().toString(), "Search");
    QTest::keyClick(grid, Qt::Key_Right);
    EXPECT_EQ(model->rowCount(), 7);
}

TEST_F(GalleryContentPagesTest, Contract_DataGridHierarchyPreservesEditsAndDisplayOptions)
{
    using fluent::basicinput::ToggleSwitch;
    using fluent::collections::DataGrid;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-hierarchy", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* grid = panel->findChild<DataGrid*>("projectHierarchyGrid");
    auto* density = panel->findChild<ComboBox*>("hierarchyDensity");
    auto* lines = panel->findChild<ComboBox*>("hierarchyGridLines");
    auto* stripes = panel->findChild<ToggleSwitch*>("hierarchyAlternatingRows");
    auto* editable = panel->findChild<ToggleSwitch*>("hierarchyEditable");
    ASSERT_TRUE(grid && grid->model() && density && lines && stripes && editable);
    panel->resize(720, panel->sizeHint().height());
    panel->show();
    QApplication::processEvents();
    EXPECT_EQ(grid->rowHeight(0), 36);
    EXPECT_EQ(grid->gridLinesVisibility(), DataGrid::GridLinesVisibility::Both);
    EXPECT_TRUE(grid->alternatingRowColors());
    EXPECT_EQ(grid->editTriggers(), QAbstractItemView::NoEditTriggers);
    density->setCurrentIndex(0);
    lines->setCurrentIndex(1);
    stripes->setIsOn(false);
    editable->setIsOn(true);
    auto* model = grid->model();
    for (int column = 0; column < 4; ++column)
        EXPECT_EQ(model->index(3, column).flags().testFlag(Qt::ItemIsEditable), column == 1 || column == 2);
    grid->setCurrentIndex(model->index(3, 1));
    QTest::keyClick(grid, Qt::Key_F2);
    auto* editor = grid->findChild<LineEdit*>();
    ASSERT_NE(editor, nullptr);
    editor->setText("Jules");
    QTest::keyClick(editor, Qt::Key_Return);
    QApplication::processEvents();
    grid->setCurrentIndex(model->index(0, 0));
    QTest::keyClick(grid, Qt::Key_Return);
    ASSERT_EQ(model->rowCount(), 2);
    QTest::keyClick(grid, Qt::Key_Return);
    ASSERT_EQ(model->rowCount(), 7);
    EXPECT_EQ(model->index(3, 0).data().toString(), "Sorting");
    EXPECT_EQ(model->index(3, 1).data().toString(), "Jules");
    EXPECT_EQ(grid->rowHeight(3), 30);
    EXPECT_EQ(grid->gridLinesVisibility(), DataGrid::GridLinesVisibility::Horizontal);
    EXPECT_FALSE(grid->alternatingRowColors());
    editable->setIsOn(false);
    EXPECT_EQ(grid->editTriggers(), QAbstractItemView::NoEditTriggers);
}

TEST_F(GalleryContentPagesTest, Contract_ReadOnlyCopySamplesKeepSelectionsAndReportCompletion)
{
    using fluent::status_info::Toast;
    const auto check = [](auto* view, QWidget* panel, int selectedCells) {
        ASSERT_NE(view, nullptr);
        EXPECT_EQ(view->editTriggers(), QAbstractItemView::NoEditTriggers);
        EXPECT_EQ(view->selectionMode(), fluent::collections::SelectionMode::Extended);
        EXPECT_TRUE(view->isCopyMenuEnabled());
        const auto selected = view->selectionModel()->selectedIndexes();
        ASSERT_EQ(selected.size(), selectedCells);
        view->copyCompleted(true);
        auto* toast = panel->findChild<Toast*>();
        ASSERT_NE(toast, nullptr);
        EXPECT_EQ(toast->severity(), Toast::Success);
        EXPECT_EQ(toast->message(), QStringLiteral("Copied to clipboard"));
        view->copyCompleted(false);
        EXPECT_EQ(panel->findChildren<Toast*>().size(), 1);
        EXPECT_EQ(toast->severity(), Toast::Warning);
        EXPECT_EQ(view->selectionModel()->selectedIndexes(), selected);
    };
    for (const auto& route : {QStringLiteral("data-grid"), QStringLiteral("tree-view")}) {
        SCOPED_TRACE(route.toStdString());
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(route, route + QStringLiteral("-copy"), &sample));
        ASSERT_EQ(sample.sourceFiles.size(), 1);
        EXPECT_EQ(sample.sourceFiles.first().code, sample.codeSnippet);
        EXPECT_TRUE(sample.usageSnippet.contains(QStringLiteral("copySelection(true)")));
        std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
        panel->resize(560, 300);
        panel->show();
        QApplication::processEvents();
        ASSERT_NE(buttonWithText(panel.get(), QStringLiteral("Copy with headers")), nullptr);
        if (route == QStringLiteral("data-grid"))
            check(panel->findChild<fluent::collections::DataGrid*>(), panel.get(), 4);
        else
            check(panel->findChild<TreeView*>(), panel.get(), 6);
    }
}

TEST_F(GalleryContentPagesTest, OrderTotalsRejectUnrepresentableEditsAndUpdateOncePerLine)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("data-grid"), QStringLiteral("data-grid-order-totals"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* grid = preview->findChild<fluent::collections::DataGrid*>();
    auto* summary = preview->findChild<fluent::textfields::Label*>(QStringLiteral("orderTotalsSummary"));
    ASSERT_TRUE(grid && summary);
    auto* proxy = qobject_cast<QSortFilterProxyModel*>(grid->model());
    ASSERT_TRUE(proxy && proxy->sourceModel());
    auto* model = proxy->sourceModel();
    for (int row = 0; row < model->rowCount(); ++row)
        ASSERT_TRUE(model->setData(model->index(row, 2), 0));
    QSignalSpy changed(model, &QAbstractItemModel::dataChanged);
    const auto price = model->index(0, 1);
    const auto quantity = model->index(0, 2);
    EXPECT_FALSE(model->setData(price, 0.004));
    EXPECT_FALSE(model->setData(price, 1e308));
    EXPECT_FALSE(model->setData(quantity, 1.5));
    EXPECT_EQ(changed.count(), 0);
    EXPECT_EQ(summary->text(), QStringLiteral("5 line items · Total: $0.00"));
    ASSERT_TRUE(model->setData(price, 0.29));
    ASSERT_EQ(grid->pasteText(QStringLiteral("3"), proxy->mapFromSource(quantity)), 1);
    EXPECT_EQ(model->index(0, 3).data().toString(), QStringLiteral("$0.87"));
    EXPECT_EQ(summary->text(), QStringLiteral("5 line items · Total: $0.87"));
    EXPECT_EQ(changed.count(), 2);
    ASSERT_TRUE(model->setData(model->index(1, 2), 1));
    ASSERT_TRUE(model->setData(model->index(1, 1), 9e16));
    ASSERT_TRUE(model->setData(model->index(2, 2), 1));
    const QString before = summary->text();
    changed.clear();
    EXPECT_FALSE(model->setData(model->index(1, 2), 2));
    EXPECT_FALSE(model->setData(model->index(2, 1), 5e15));
    EXPECT_EQ(changed.count(), 0);
    EXPECT_EQ(summary->text(), before);
}

TEST_F(GalleryContentPagesTest, RadioSelectionKeepsCenteredPreviewGeometryStable)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("radio-button"), QStringLiteral("radio-button-group"), &sample));
    for (const auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        QWidget host;
        QVBoxLayout layout(&host);
        auto* group = sample.createPreview(&host);
        group->setLayoutDirection(direction);
        layout.addWidget(group, 0, Qt::AlignCenter);
        host.resize(560, 360);
        host.show();
        QApplication::processEvents();
        const auto radios = group->findChildren<fluent::basicinput::RadioButton*>();
        ASSERT_EQ(radios.size(), 3);
        const auto geometry = [&] {
            QList<QRect> result;
            for (auto* radio : radios)
                result.append(QRect(radio->mapTo(&host, QPoint()), radio->size()));
            return result;
        };
        const auto initial = geometry();
        const QSize groupSize = group->size();
        for (const QString text : {QStringLiteral("High"), QStringLiteral("Low"), QStringLiteral("Medium"),
                 QStringLiteral("Medium"), QStringLiteral("High")}) {
            for (auto* radio : radios)
                if (radio->text() == text)
                    radio->click();
            QApplication::processEvents();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
            layout.activate();
            EXPECT_EQ(geometry(), initial) << text.toStdString();
            EXPECT_EQ(group->size(), groupSize);
            int checked = 0;
            for (auto* radio : radios)
                checked += radio->isChecked();
            EXPECT_EQ(checked, 1);
        }
    }
}

TEST_F(GalleryContentPagesTest, DataGridCappedPreviewAndValidationEditorStayConsistent)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("data-grid"), QStringLiteral("data-grid-pinned-columns"), &sample));
    GallerySampleCard card(sample);
    card.resize(1100, card.sizeHint().height());
    card.show();
    QApplication::processEvents();
    auto* grid = card.findChild<fluent::collections::DataGrid*>();
    auto* surface = card.findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
    ASSERT_NE(grid, nullptr);
    ASSERT_NE(surface, nullptr);
    EXPECT_EQ(grid->mapTo(surface, QPoint()).x(), surface->layout()->contentsMargins().left());

    ASSERT_TRUE(findSampleById(QStringLiteral("data-grid"), QStringLiteral("data-grid-edit-validation"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    grid = qobject_cast<fluent::collections::DataGrid*>(preview.get());
    ASSERT_NE(grid, nullptr);
    grid->show();
    const auto index = grid->model()->index(2, 2);
    grid->setCurrentIndex(index);
    grid->edit(index);
    QApplication::processEvents();
    auto* editor = grid->findChild<fluent::textfields::LineEdit*>();
    ASSERT_NE(editor, nullptr) << "Validation paint must retain the default Fluent editor";
    EXPECT_TRUE(editor->isClearButtonEnabled());
    EXPECT_TRUE(editor->isFrameVisible());
    EXPECT_EQ(editor->geometry(), grid->visualRect(index).adjusted(4, 2, -4, -2));
    editor->setText(QStringLiteral("Project scope"));
    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    QApplication::processEvents();
    EXPECT_EQ(editor->palette().color(QPalette::Text), editor->themeColorsRef().textPrimary);
    QTest::keyClick(editor, Qt::Key_Return);
    QApplication::processEvents();
    EXPECT_EQ(index.data().toString(), QStringLiteral("Project scope"));
}

TEST_F(GalleryContentPagesTest, DataGridNumbersAlignAndSortExampleStartsAscending)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("data-grid"), QStringLiteral("data-grid-large-read-only"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* grid = qobject_cast<fluent::collections::DataGrid*>(preview.get());
    ASSERT_NE(grid, nullptr);
    const auto* model = grid->model();
    const QFontMetricsF metrics(qvariant_cast<QFont>(model->index(77, 4).data(Qt::FontRole)));
    const qreal width = metrics.horizontalAdvance(QStringLiteral("119 MB"));
    for (int row = 77; row <= 79; ++row)
        EXPECT_NEAR(metrics.horizontalAdvance(model->index(row, 4).data().toString()), width, 0.01);
    EXPECT_FALSE(model->index(77, 0).data(Qt::FontRole).isValid());
    EXPECT_EQ(model->headerData(4, Qt::Horizontal, Qt::TextAlignmentRole).toInt(),
        static_cast<int>(Qt::AlignRight | Qt::AlignVCenter));

    ASSERT_TRUE(findSampleById(QStringLiteral("data-grid"), QStringLiteral("data-grid-column-selection"), &sample));
    preview.reset(sample.createPreview(nullptr));
    grid = qobject_cast<fluent::collections::DataGrid*>(preview.get());
    ASSERT_NE(grid, nullptr);
    grid->show();
    QApplication::processEvents();
    EXPECT_EQ(grid->model()->index(0, 0).data().toString(), QStringLiteral("Aurora"));
    EXPECT_EQ(grid->horizontalHeader()->sortIndicatorOrder(), Qt::AscendingOrder);
    QTest::mouseClick(grid->horizontalHeader()->viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(30, 18));
    EXPECT_EQ(grid->model()->index(0, 0).data().toString(), QStringLiteral("Harbor"));
    EXPECT_EQ(grid->horizontalHeader()->sortIndicatorOrder(), Qt::DescendingOrder);
}

TEST_F(GalleryContentPagesTest, ComplexControlsStartWithSmallIndependentExamples)
{
    const QList<QPair<QString, QString>> entries = {{QStringLiteral("tag-input"), QStringLiteral("tag-input-basic")},
        {QStringLiteral("tree-select"), QStringLiteral("tree-select-basic")},
        {QStringLiteral("list-detail-view"), QStringLiteral("list-detail-basic")},
        {QStringLiteral("auto-suggest-box"), QStringLiteral("auto-suggest-box-suggestions")}};
    for (const auto& entry : entries) {
        const auto samples = fluent::gallery::gallerySamplesForRoute(entry.first);
        ASSERT_FALSE(samples.isEmpty());
        const auto& basic = samples.first();
        SCOPED_TRACE(basic.id.toStdString());
        EXPECT_EQ(basic.id, entry.second);
        // The layout sample includes an explicit preview-width control.
        const int lineBudget = entry.first == QStringLiteral("list-detail-view") ? 40 : 25;
        EXPECT_LE(basic.codeSnippet.count(QLatin1Char('\n')) + 1, lineBudget);
        EXPECT_TRUE(basic.sourceFiles.isEmpty());
    }
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-select"), QStringLiteral("tree-select-basic"), &sample));
    std::unique_ptr<QWidget> treePreview(sample.createPreview(nullptr));
    auto* tree = qobject_cast<fluent::basicinput::TreeSelect*>(treePreview.get());
    ASSERT_NE(tree, nullptr);
    EXPECT_EQ(tree->selectedKeys(), QStringList{QStringLiteral("client")});
    tree->setSelectedKeys({QStringLiteral("platform")});
    EXPECT_EQ(tree->selectedKeys(), QStringList{QStringLiteral("platform")});

    ASSERT_TRUE(findSampleById(QStringLiteral("list-detail-view"), QStringLiteral("list-detail-basic"), &sample));
    std::unique_ptr<QWidget> viewPreview(sample.createPreview(nullptr));
    auto* view = viewPreview->findChild<fluent::layout::ListDetailView*>();
    auto* width = viewPreview->findChild<fluent::basicinput::ComboBox*>();
    ASSERT_NE(view, nullptr);
    ASSERT_NE(width, nullptr);
    auto* editor = view->findChild<fluent::textfields::LineEdit*>();
    ASSERT_NE(editor, nullptr);
    editor->setText(QStringLiteral("Retained draft"));
    viewPreview->resize(700, 220);
    viewPreview->show();
    QApplication::processEvents();
    ASSERT_FALSE(view->isCompact());
    width->setCurrentIndex(1);
    QApplication::processEvents();
    ASSERT_TRUE(view->isCompact());
    EXPECT_TRUE(view->listPane()->isVisible());
    EXPECT_FALSE(view->detailPane()->isVisible());
    buttonWithText(view, QStringLiteral("Open meeting note"))->click();
    EXPECT_EQ(view->currentPane(), fluent::layout::ListDetailView::Detail);
    auto* back = buttonWithText(view, QStringLiteral("Back to notes"));
    EXPECT_TRUE(back->isVisible());
    back->click();
    EXPECT_EQ(view->currentPane(), fluent::layout::ListDetailView::List);
    buttonWithText(view, QStringLiteral("Open meeting note"))->click();
    EXPECT_EQ(editor->text(), QStringLiteral("Retained draft"));
    width->setCurrentIndex(0);
    QApplication::processEvents();
    EXPECT_FALSE(view->isCompact());
    EXPECT_TRUE(view->listPane()->isVisible());
    EXPECT_TRUE(view->detailPane()->isVisible());
    EXPECT_FALSE(back->isVisible());
    EXPECT_EQ(editor->text(), QStringLiteral("Retained draft"));
}

TEST_F(GalleryContentPagesTest, MemberSelectionKeepsIdentityAndResolvesExactEmails)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tag-input"), QStringLiteral("tag-input-project-members"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(440, 400);
    preview->show();
    preview->activateWindow();
    auto* input = preview->findChild<fluent::textfields::TagInput*>(QStringLiteral("projectMemberInput"));
    auto* fail = preview->findChild<fluent::basicinput::CheckBox*>(QStringLiteral("tagFailNext"));
    ASSERT_TRUE(input && fail);
    input->setFocus();
    QApplication::processEvents();
    EXPECT_EQ(input->selectedTexts(),
        QStringList({QStringLiteral("Chen Chen · Design team"), QStringLiteral("Lin Xiao")}));
    input->setText(QStringLiteral("Chen Chen"));
    input->requestSuggestions();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return input->loadState() == fluent::textfields::AutoSuggestBox::LoadState::Ready; }, 1500));
    QTest::keyClick(input, Qt::Key_Down);
    EXPECT_EQ(input->selectedCount(), 2);
    QTest::keyClick(input, Qt::Key_Return);
    EXPECT_EQ(input->selectedKeys(), QStringList({"chen-design", "lin", "chen-dev"}));
    EXPECT_EQ(input->selectedTexts().last(), QStringLiteral("Chen Chen · Engineering team"));
    input->removeItem(QStringLiteral("chen-dev"));
    emit input->tokensSubmitted({"chen.dev@example.com", "chen.dev@example.com", "unknown@example.com"});
    EXPECT_EQ(input->selectedCount(), 3);
    EXPECT_EQ(input->selectedTexts().last(), QStringLiteral("Chen Chen · Engineering team"));
    EXPECT_EQ(input->text(), QStringLiteral("unknown@example.com"));
    fail->setChecked(true);
    input->setText(QStringLiteral("wang"));
    input->requestSuggestions();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return input->loadState() == fluent::textfields::AutoSuggestBox::LoadState::Failed; }, 1500));
    EXPECT_EQ(input->selectedCount(), 3);
    input->retrySuggestions();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return input->loadState() == fluent::textfields::AutoSuggestBox::LoadState::Ready; }, 1500));
    EXPECT_EQ(input->suggestionCount(), 1);
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("class MemberSelectionSample")));
}

TEST_F(GalleryContentPagesTest, TreeSelectProjectTeamsShareDirectoryAndPreservePaths)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-select"), QStringLiteral("tree-select-project-teams"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* owner = preview->findChild<fluent::basicinput::TreeSelect*>(QStringLiteral("projectOwningTeam"));
    auto* teams = preview->findChild<fluent::basicinput::TreeSelect*>(QStringLiteral("projectCollaboratingTeams"));
    auto* readOnly = preview->findChild<fluent::basicinput::CheckBox*>(QStringLiteral("teamReadOnly"));
    ASSERT_TRUE(owner && teams && readOnly);
    EXPECT_EQ(owner->model(), teams->model());
    EXPECT_EQ(owner->selectedKeys(), QStringList{"client"});
    teams->setSelectedKeys({"product-design", "brand-design"});
    EXPECT_EQ(teams->selectedCount(), 2);
    EXPECT_NE(teams->selectedItems().first().toMap().value("path"),
        teams->selectedItems().last().toMap().value("path"));
    readOnly->setChecked(true);
    EXPECT_TRUE(owner->isReadOnly());
    EXPECT_TRUE(teams->isReadOnly());
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("class TeamSelectionSample")));
    EXPECT_TRUE(sample.usageSnippet.contains(QStringLiteral("setModel(teamModel)")));
    EXPECT_LT(sample.usageSnippet.count(QLatin1Char('\n')), 25);
    ASSERT_EQ(sample.sourceFiles.size(), 1);
    EXPECT_EQ(sample.sourceFiles.first().code, sample.codeSnippet);
}

TEST_F(GalleryContentPagesTest, ListDetailFileBrowserRetainsSelectionScrollAndDraft)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("list-detail-view"), QStringLiteral("list-detail-file-browser"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(840, 440);
    preview->show();
    preview->activateWindow();
    QApplication::processEvents();
    auto* view = preview->findChild<fluent::layout::ListDetailView*>(QStringLiteral("fileBrowserLayout"));
    auto* list = preview->findChild<fluent::collections::ListView*>(QStringLiteral("fileBrowserList"));
    auto* editor = preview->findChild<fluent::textfields::TextEdit*>(QStringLiteral("fileBrowserEditor"));
    auto* narrow = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("fileBrowserNarrow"));
    auto* back = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("fileBrowserBack"));
    ASSERT_TRUE(view && list && editor && narrow && back);
    EXPECT_EQ(list->mapTo(view->listPane(), QPoint()).x(), 0);
    EXPECT_EQ(list->width(), view->listPane()->width());
    auto* bar = list->findChild<QWidget*>(QStringLiteral("fluentListViewScrollBar"));
    ASSERT_NE(bar, nullptr);
    EXPECT_LE(view->listPane()->width() - bar->mapTo(view->listPane(), bar->rect().topRight()).x() - 1, 3);
    list->setCurrentIndex(list->model()->index(20, 0));
    list->verticalScrollBar()->setValue(300);
    const int offset = list->verticalScrollBar()->value();
    editor->setPlainText(QStringLiteral("A draft across layouts"));
    narrow->click();
    QApplication::processEvents();
    EXPECT_TRUE(view->isCompact());
    EXPECT_TRUE(back->isVisible());
    back->click();
    QApplication::processEvents();
    EXPECT_EQ(list->currentIndex().row(), 20);
    EXPECT_EQ(list->verticalScrollBar()->value(), offset);
    list->setFocus();
    QTest::keyClick(list, Qt::Key_Return);
    QApplication::processEvents();
    EXPECT_EQ(view->currentPane(), fluent::layout::ListDetailView::Detail);
    narrow->click();
    QApplication::processEvents();
    EXPECT_FALSE(view->isCompact());
    EXPECT_EQ(editor->toPlainText(), QStringLiteral("A draft across layouts"));
    EXPECT_EQ(list->model()->index(20, 0).data(Qt::UserRole).toString(), editor->toPlainText());
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("class FileBrowserSample")));
}

TEST_F(GalleryContentPagesTest, FileBrowserSearchCreateSaveAndDraftContinuity)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("list-detail-view"), QStringLiteral("list-detail-file-browser"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(960, 644);
    preview->show();
    QApplication::processEvents();
    auto* list = preview->findChild<fluent::collections::ListView*>(QStringLiteral("fileBrowserList"));
    auto* editor = preview->findChild<fluent::textfields::TextEdit*>(QStringLiteral("fileBrowserEditor"));
    auto* search = preview->findChild<QLineEdit*>(QStringLiteral("fileBrowserSearch"));
    auto* create = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("fileBrowserNew"));
    auto* save = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("fileBrowserSave"));
    ASSERT_TRUE(list && editor && search && create && save);
    EXPECT_EQ(list->currentIndex().data().toString(), QStringLiteral("layout-notes.md"));
    EXPECT_EQ(list->trailingTextRole(), Qt::UserRole + 1);
    EXPECT_FALSE(editor->isAutoResizeEnabled());
    EXPECT_FALSE(editor->isFrameVisible());
    editor->setPlainText(QStringLiteral("A searchable draft"));
    QTextCursor cursor = editor->textCursor();
    cursor.setPosition(2);
    cursor.setPosition(12, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
    search->setText(QStringLiteral("LAYOUT"));
    EXPECT_EQ(list->model()->rowCount(), 1);
    EXPECT_EQ(editor->textCursor().selectedText(), QStringLiteral("searchable"));
    search->setText(QStringLiteral("missing file"));
    EXPECT_EQ(list->model()->rowCount(), 0);
    EXPECT_EQ(editor->toPlainText(), QStringLiteral("A searchable draft"));
    search->clear();
    EXPECT_EQ(list->currentIndex().data().toString(), QStringLiteral("layout-notes.md"));
    EXPECT_EQ(editor->textCursor().selectedText(), QStringLiteral("searchable"));
    save->click();
    EXPECT_FALSE(save->isEnabled());
    EXPECT_EQ(list->currentIndex().data(Qt::UserRole + 1).toString(), QStringLiteral("Just now"));
    EXPECT_EQ(editor->textCursor().selectedText(), QStringLiteral("searchable"));
    const int count = list->model()->rowCount();
    create->click();
    EXPECT_EQ(list->model()->rowCount(), count + 1);
    EXPECT_EQ(list->currentIndex().data().toString(), QStringLiteral("untitled-1.md"));
    EXPECT_TRUE(save->isEnabled());
    list->setCurrentIndex(list->model()->index(2, 0));
    EXPECT_EQ(editor->toPlainText(), QStringLiteral("A searchable draft"));
    list->setCurrentIndex(list->model()->index(0, 0));
    EXPECT_TRUE(editor->isReadOnly());
    EXPECT_FALSE(save->isEnabled());
}

TEST_F(GalleryContentPagesTest, QmlPlusOneWayExampleOnlyFollowsTheSource)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("foundation-qmlplus"), QStringLiteral("qmlplus-binding-one-way"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* slider = preview->findChild<fluent::basicinput::Slider*>(QStringLiteral("qmlplusOneWaySource"));
    auto* bar = preview->findChild<fluent::status_info::ProgressBar*>(QStringLiteral("qmlplusOneWayTarget"));
    ASSERT_NE(slider, nullptr);
    ASSERT_NE(bar, nullptr);
    EXPECT_DOUBLE_EQ(bar->value(), 40);
    slider->setValue(80);
    EXPECT_DOUBLE_EQ(bar->value(), 80);
    bar->setValue(20);
    EXPECT_EQ(slider->value(), 80);
}

TEST_F(GalleryContentPagesTest, QmlPlusTwoWayExampleAcceptsEitherSwitch)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("foundation-qmlplus"), QStringLiteral("qmlplus-binding-two-way"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* first = preview->findChild<fluent::basicinput::ToggleSwitch*>(QStringLiteral("qmlplusTwoWayFirst"));
    auto* second = preview->findChild<fluent::basicinput::ToggleSwitch*>(QStringLiteral("qmlplusTwoWaySecond"));
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    first->setIsOn(true);
    EXPECT_TRUE(second->isOn());
    second->setIsOn(false);
    EXPECT_FALSE(first->isOn());
}

TEST_F(GalleryContentPagesTest, QmlPlusComputedExampleObservesBothInputs)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("foundation-qmlplus"), QStringLiteral("qmlplus-binding-computed"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* first = preview->findChild<fluent::basicinput::Slider*>(QStringLiteral("qmlplusComputedFirst"));
    auto* second = preview->findChild<fluent::basicinput::Slider*>(QStringLiteral("qmlplusComputedSecond"));
    auto* result = preview->findChild<fluent::textfields::Label*>(QStringLiteral("qmlplusComputedResult"));
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->text(), QStringLiteral("20 + 30 = 50"));
    first->setValue(40);
    EXPECT_EQ(result->text(), QStringLiteral("40 + 30 = 70"));
    second->setValue(60);
    EXPECT_EQ(result->text(), QStringLiteral("40 + 60 = 100"));
}

TEST_F(GalleryContentPagesTest, QmlPlusPauseExampleCatchesUpOnResume)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("foundation-qmlplus"), QStringLiteral("qmlplus-binding-pause"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* slider = preview->findChild<fluent::basicinput::Slider*>(QStringLiteral("qmlplusPauseSource"));
    auto* bar = preview->findChild<fluent::status_info::ProgressBar*>(QStringLiteral("qmlplusPauseTarget"));
    auto* toggle = preview->findChild<fluent::basicinput::ToggleSwitch*>(QStringLiteral("qmlplusPauseToggle"));
    ASSERT_NE(slider, nullptr);
    ASSERT_NE(bar, nullptr);
    ASSERT_NE(toggle, nullptr);
    toggle->setIsOn(true);
    slider->setValue(85);
    EXPECT_DOUBLE_EQ(bar->value(), 40);
    toggle->setIsOn(false);
    EXPECT_DOUBLE_EQ(bar->value(), 85);
}

TEST_F(GalleryContentPagesTest, QmlPlusNamedAndConditionalExamplesRestoreTheOriginalText)
{
    const QStringList variants = {QStringLiteral("Manual"), QStringLiteral("Conditional")};
    for (const auto& variant : variants) {
        SCOPED_TRACE(variant.toStdString());
        fluent::gallery::GallerySample sample;
        const QString sampleId = variant == QStringLiteral("Manual")
            ? QStringLiteral("qmlplus-state-manual")
            : QStringLiteral("qmlplus-state-conditional");
        ASSERT_TRUE(findSampleById(QStringLiteral("foundation-qmlplus"), sampleId, &sample));
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        auto* label = preview->findChild<fluent::textfields::Label*>(QStringLiteral("qmlplus%1Result").arg(variant));
        auto* toggle = preview->findChild<fluent::basicinput::ToggleSwitch*>(
            QStringLiteral("qmlplus%1Toggle").arg(variant));
        ASSERT_NE(label, nullptr);
        ASSERT_NE(toggle, nullptr);
        toggle->setIsOn(true);
        EXPECT_EQ(label->text(), QStringLiteral("Active"));
        toggle->setIsOn(false);
        EXPECT_EQ(label->text(), QStringLiteral("Default"));
        // An active condition must also be safe while its preview is closing.
        // zh_CN: 预览关闭时，仍然活动的状态条件也必须安全。
        toggle->setIsOn(true);
        preview.reset();
    }
}

TEST_F(GalleryContentPagesTest, QmlPlusInheritanceExampleCombinesBaseAndDerivedChanges)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("foundation-qmlplus"), QStringLiteral("qmlplus-state-inheritance"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* button = preview->findChild<Button*>(QStringLiteral("qmlplusInheritedTarget"));
    auto* toggle = preview->findChild<fluent::basicinput::ToggleSwitch*>(QStringLiteral("qmlplusInheritedToggle"));
    ASSERT_NE(button, nullptr);
    ASSERT_NE(toggle, nullptr);
    toggle->setIsOn(true);
    EXPECT_FALSE(button->isEnabled());
    EXPECT_EQ(button->text(), QStringLiteral("Saving..."));
    toggle->setIsOn(false);
    EXPECT_TRUE(button->isEnabled());
    EXPECT_EQ(button->text(), QStringLiteral("Ready"));
}

TEST_F(GalleryContentPagesTest, QmlPlusStateOverrideExampleRestoresTheLatestBindingValue)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("foundation-qmlplus"), QStringLiteral("qmlplus-state-binding-restore"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* slider = preview->findChild<fluent::basicinput::Slider*>(QStringLiteral("qmlplusRestoreSource"));
    auto* bar = preview->findChild<fluent::status_info::ProgressBar*>(QStringLiteral("qmlplusRestoreTarget"));
    auto* toggle = preview->findChild<fluent::basicinput::ToggleSwitch*>(QStringLiteral("qmlplusRestoreToggle"));
    ASSERT_NE(slider, nullptr);
    ASSERT_NE(bar, nullptr);
    ASSERT_NE(toggle, nullptr);
    toggle->setIsOn(true);
    EXPECT_DOUBLE_EQ(bar->value(), 100);
    slider->setValue(65);
    EXPECT_DOUBLE_EQ(bar->value(), 100);
    toggle->setIsOn(false);
    EXPECT_DOUBLE_EQ(bar->value(), 65);
}

TEST_F(GalleryContentPagesTest, QmlPlusMotionExamplesAnimateTheirSingleValue)
{
    struct MotionModeRestore {
        fluent::MotionPolicy::Mode previous = fluent::MotionPolicy::instance().mode();
        ~MotionModeRestore() { fluent::MotionPolicy::instance().setMode(previous); }
    } restoreMotionMode;
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    for (const QString& sampleId : {QStringLiteral("qmlplus-behavior"), QStringLiteral("qmlplus-transition")}) {
        SCOPED_TRACE(sampleId.toStdString());
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(QStringLiteral("foundation-qmlplus"), sampleId, &sample));
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        auto* bar = preview->findChild<fluent::status_info::ProgressBar*>();
        ASSERT_NE(bar, nullptr);
        const double initial = bar->value();
        if (auto* slider = preview->findChild<fluent::basicinput::Slider*>())
            slider->setValue(80);
        else
            preview->findChild<fluent::basicinput::ToggleSwitch*>()->setIsOn(true);
        EXPECT_DOUBLE_EQ(bar->value(), initial);
        ASSERT_TRUE(QTest::qWaitFor([&] { return bar->value() > initial; }, 1000));
        ASSERT_TRUE(QTest::qWaitFor([&] { return qAbs(bar->value() - 80) < 0.001; }, 1000));
    }
}

TEST_F(GalleryContentPagesTest, QmlPlusAnchorExamplesCenterMoveAndRestoreOneButton)
{
    for (const QString& sampleId :
        {QStringLiteral("qmlplus-anchors-center"), QStringLiteral("qmlplus-anchors-state")}) {
        SCOPED_TRACE(sampleId.toStdString());
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(QStringLiteral("foundation-qmlplus"), sampleId, &sample));
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        auto* surface = preview->findChild<fluent::layout::Card*>();
        auto* button = preview->findChild<Button*>();
        ASSERT_NE(surface, nullptr);
        ASSERT_NE(button, nullptr);
        preview->resize(480, 220);
        preview->show();
        ASSERT_TRUE(QTest::qWaitFor([&] { return surface->width() > 300; }, 1000));
        surface->layout()->activate();
        const QRect initial = button->geometry();
        if (sampleId == QStringLiteral("qmlplus-anchors-state")) {
            auto* toggle = preview->findChild<fluent::basicinput::ToggleSwitch*>();
            ASSERT_NE(toggle, nullptr);
            EXPECT_EQ(button->x(), 12);
            toggle->setIsOn(true);
            surface->layout()->activate();
            EXPECT_EQ(button->geometry().right(), surface->rect().right() - 12);
            toggle->setIsOn(false);
            surface->layout()->activate();
            EXPECT_EQ(button->geometry(), initial);
        } else {
            EXPECT_LE(qAbs(button->geometry().center().x() - surface->rect().center().x()), 1);
            preview->resize(620, 220);
            ASSERT_TRUE(QTest::qWaitFor([&] { return surface->width() > 500; }, 1000));
            surface->layout()->activate();
            EXPECT_LE(qAbs(button->geometry().center().x() - surface->rect().center().x()), 1);
        }
        EXPECT_LE(qAbs(button->geometry().center().y() - surface->rect().center().y()), 1);
    }
}

// Full coverage: every navigation route except Settings has a content entry, and
// every component route resolves at least one live sample with preview and code.
TEST_F(GalleryContentPagesTest, AllNavigationRoutesHaveContentAndSamples)
{
    GalleryNavigationViewModel navigationViewModel;

    for (const QString& routeId : navigationViewModel.navigationEntryIds()) {
        if (routeId == QStringLiteral("settings"))
            continue;
        const auto* entry = galleryContentEntry(routeId);
        ASSERT_NE(entry, nullptr) << routeId.toStdString();
        EXPECT_FALSE(entry->description.isEmpty()) << routeId.toStdString();

        if (entry->kind != fluent::gallery::GalleryPageKind::Component)
            continue;

        const auto samples = fluent::gallery::gallerySamplesForRoute(routeId);
        ASSERT_GE(samples.size(), 1) << routeId.toStdString();
        for (const auto& sample : samples) {
            EXPECT_TRUE(static_cast<bool>(sample.createPreview)) << sample.id.toStdString();
            EXPECT_FALSE(sample.codeSnippet.isEmpty()) << sample.id.toStdString();
        }
    }
}

TEST_F(GalleryContentPagesTest, FoundationTopicsExposeFullIconCatalogAndSeparateSpacing)
{
    GalleryWindow window;

    ASSERT_TRUE(window.selectRoute(QStringLiteral("foundation-iconography")));
    auto* iconPage = waitForCurrentPage<GalleryFoundationTopicPage>(window);
    ASSERT_NE(iconPage, nullptr);
    auto* browser = iconPage->findChild<GalleryIconBrowser*>(QStringLiteral("galleryIconBrowser"));
    ASSERT_NE(browser, nullptr);
    EXPECT_EQ(browser->iconCount(), 9558);
    EXPECT_EQ(browser->visibleIconCount(), browser->iconCount());
    auto* countLabel = browser->findChild<fluent::textfields::Label*>(QStringLiteral("galleryIconCount"));
    ASSERT_NE(countLabel, nullptr);
    EXPECT_TRUE(countLabel->text().contains(QStringLiteral("icons")));
    EXPECT_EQ(browser->findChild<QAbstractScrollArea*>(), nullptr);
    auto* iconGrid = browser->findChild<QWidget*>(QStringLiteral("galleryIconGrid"));
    ASSERT_NE(iconGrid, nullptr);
    auto* pagination = browser->findChild<QWidget*>(QStringLiteral("galleryIconPagination"));
    auto* pageLabel = browser->findChild<fluent::textfields::Label*>(QStringLiteral("galleryIconPageLabel"));
    auto* pager = browser->findChild<fluent::scrolling::PipsPager*>(QStringLiteral("galleryIconPager"));
    auto* hoverTip = browser->findChild<fluent::status_info::ToolTip*>(QStringLiteral("galleryIconHoverTip"));
    ASSERT_NE(pagination, nullptr);
    ASSERT_NE(pageLabel, nullptr);
    ASSERT_NE(pager, nullptr);
    ASSERT_NE(hoverTip, nullptr);
    EXPECT_FALSE(pagination->isHidden());
    EXPECT_EQ(pager->numberOfPages(), 45);
    EXPECT_EQ(pager->selectedPageIndex(), 0);
    EXPECT_TRUE(pageLabel->text().contains(QStringLiteral("1-216")));
    EXPECT_TRUE(pageLabel->text().contains(QStringLiteral("Page 1 of 45")));

    // The full catalog is split into bounded, dense pages so the gallery keeps
    // one useful outer scrollbar rather than a tiny thumb or nested scroll area.
    // zh_CN: 完整目录按紧凑页分段，页面只保留一个易用的外层滚动条。
    iconGrid->resize(920, iconGrid->heightForWidth(920));
    EXPECT_LT(iconGrid->height(), 700);
    pager->setSelectedPageIndex(1);
    QApplication::processEvents();
    EXPECT_EQ(pager->selectedPageIndex(), 1);
    EXPECT_TRUE(pageLabel->text().contains(QStringLiteral("217-432")));
    EXPECT_TRUE(pageLabel->text().contains(QStringLiteral("Page 2 of 45")));

    auto* search = browser->findChild<QLineEdit*>(QStringLiteral("galleryIconSearch"));
    ASSERT_NE(search, nullptr);
    search->setText(QStringLiteral("ruler 20"));
    QApplication::processEvents();
    EXPECT_GT(browser->visibleIconCount(), 0);
    EXPECT_LT(browser->visibleIconCount(), browser->iconCount());
    EXPECT_FALSE(browser->showingClosestMatches());

    // Name typos fall back only after the deterministic search returns no
    // rows. Structured size terms remain exact during that fallback.
    search->setText(QStringLiteral("calendar 20"));
    QApplication::processEvents();
    const int exactCalendarCount = browser->visibleIconCount();
    ASSERT_GT(exactCalendarCount, 0);
    EXPECT_FALSE(browser->showingClosestMatches());

    search->setText(QStringLiteral("calender 20"));
    QApplication::processEvents();
    EXPECT_EQ(browser->visibleIconCount(), exactCalendarCount);
    EXPECT_TRUE(browser->showingClosestMatches());
    EXPECT_TRUE(countLabel->text().startsWith(QStringLiteral("Closest matches:")));

    // Common design-language aliases rank ahead of edit-distance matches, so
    // a semantic synonym does not pull unrelated spelling-nearby icons in.
    search->setText(QStringLiteral("delete 20"));
    QApplication::processEvents();
    const int exactDeleteCount = browser->visibleIconCount();
    ASSERT_GT(exactDeleteCount, 0);

    search->setText(QStringLiteral("trash 20"));
    QApplication::processEvents();
    EXPECT_EQ(browser->visibleIconCount(), exactDeleteCount);
    EXPECT_TRUE(browser->showingClosestMatches());

    // Very short unknown terms stay strict instead of producing noisy fuzzy
    // result sets.
    search->setText(QStringLiteral("qz"));
    QApplication::processEvents();
    EXPECT_EQ(browser->visibleIconCount(), 0);
    EXPECT_FALSE(browser->showingClosestMatches());

    search->setText(QStringLiteral("U+F109"));
    QApplication::processEvents();
    EXPECT_EQ(browser->visibleIconCount(), 1);
    EXPECT_FALSE(browser->showingClosestMatches());

    search->setText(QStringLiteral("ic_fluent_add_20_regular"));
    QApplication::processEvents();
    ASSERT_EQ(browser->visibleIconCount(), 1);
    EXPECT_FALSE(browser->showingClosestMatches());
    EXPECT_TRUE(pagination->isHidden());
    EXPECT_EQ(pager->numberOfPages(), 1);
    iconGrid->resize(600, iconGrid->heightForWidth(600));
    EXPECT_EQ(iconGrid->height(), 44);

    // Tiles paint only the glyph. The project's Fluent ToolTip supplies the
    // complete name/codepoint/size metadata after the hover delay.
    // zh_CN: 卡片仅绘制图标，悬停后由项目 Fluent ToolTip 展示完整元数据。
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    // Content input starts after the startup cover has actually finished.
    // zh_CN: 启动遮罩完成退场后再操作内容，避免绕过真实输入隔离。
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));
    FLUENT_MAKE_MOUSE_EVENT(hoverMove, QEvent::MouseMove, iconGrid, QPoint(22, 22), Qt::NoButton, Qt::NoButton,
        Qt::NoModifier);
    QApplication::sendEvent(iconGrid, &hoverMove);
    QTest::qWait(360);
    QApplication::processEvents();
    EXPECT_TRUE(hoverTip->text().contains(QStringLiteral("ic_fluent_add_20_regular")));
    EXPECT_TRUE(hoverTip->text().contains(QStringLiteral("U+")));
    EXPECT_TRUE(hoverTip->text().contains(QStringLiteral("20 px")));

    QGuiApplication::clipboard()->clear();
    QTest::mouseClick(iconGrid, Qt::LeftButton, Qt::NoModifier, QPoint(22, 22));
    const QString copiedLookup = QGuiApplication::clipboard()->text();
    EXPECT_EQ(copiedLookup, QStringLiteral("Typography::Icons::glyph(QStringLiteral(\"ic_fluent_add_20_regular\"))"));
    EXPECT_NE(window.findChild<QWidget*>(QStringLiteral("galleryToast")), nullptr);

    // Copy and search are one round trip: the generated C++ expression can be
    // pasted back verbatim instead of forcing users to extract the icon name.
    search->setText(copiedLookup);
    QApplication::processEvents();
    EXPECT_EQ(browser->visibleIconCount(), 1);
    EXPECT_TRUE(pagination->isHidden());

    ASSERT_TRUE(window.selectRoute(QStringLiteral("foundation-spacing")));
    auto* spacingPage = waitForCurrentPage<GalleryFoundationTopicPage>(window);
    ASSERT_NE(spacingPage, nullptr);
    EXPECT_EQ(spacingPage->routeId(), QStringLiteral("foundation-spacing"));
    EXPECT_EQ(spacingPage->title(), QStringLiteral("Spacing"));
}

TEST_F(GalleryContentPagesTest, FoundationVisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    if (tests::support::isHeadlessPlatform())
        GTEST_SKIP() << "Foundation visual review requires a desktop platform";

    auto& settings = fluent::gallery::GallerySettings::instance();
    settings.setIntroCompleted(true);
    const auto previousThemeMode = settings.themeMode();
    struct ThemeModeRestore final {
        fluent::gallery::GallerySettings& settings;
        fluent::gallery::GallerySettings::ThemeMode mode;
        ~ThemeModeRestore() { settings.setThemeMode(mode); }
    } restoreThemeMode{settings, previousThemeMode};
    GalleryWindow window;
    // QWidget::grab cannot capture the pixels supplied by DWM Mica, so use the
    // library's solid backdrop during deterministic snapshots.
    // zh_CN: QWidget::grab 无法抓取 DWM Mica 提供的像素，确定性快照改用库内置纯色背景。
    window.setBackdropEffect(fluent::windowing::BackdropEffect::Solid);
    if (tests::support::shouldCaptureVisualSnapshot()) {
        window.setFixedSize(QSize(1440, 900));
        window.show();

        // Let startup prewarm and the splash fade finish before the first capture.
        // zh_CN: 首张截图前等待启动预热和 splash 淡出完成。
        QElapsedTimer startupTimer;
        startupTimer.start();
        while (window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) && startupTimer.elapsed() < 60000) {
            QApplication::processEvents(QEventLoop::AllEvents, 25);
            QTest::qWait(20);
        }
        ASSERT_EQ(window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")), nullptr);

        const auto waitForRoute = [&window](const QString& routeId) {
            QElapsedTimer timer;
            timer.start();
            while (timer.elapsed() < 5000) {
                if (window.currentRouteId() == routeId)
                    return true;
                QApplication::processEvents(QEventLoop::AllEvents, 25);
                QTest::qWait(20);
            }
            return false;
        };

        struct SnapshotCase {
            QString routeId;
            QString variant;
            tests::support::VisualSnapshotTheme theme;
        };
        const QVector<SnapshotCase> snapshots = {
            {QStringLiteral("foundation-color"), QStringLiteral("color-light"),
                tests::support::VisualSnapshotTheme::Light},
            {QStringLiteral("foundation-geometry"), QStringLiteral("geometry-light"),
                tests::support::VisualSnapshotTheme::Light},
            {QStringLiteral("foundation-iconography"), QStringLiteral("iconography-light"),
                tests::support::VisualSnapshotTheme::Light},
            {QStringLiteral("foundation-spacing"), QStringLiteral("spacing-light"),
                tests::support::VisualSnapshotTheme::Light},
            {QStringLiteral("foundation-typography"), QStringLiteral("typography-light"),
                tests::support::VisualSnapshotTheme::Light},
            {QStringLiteral("foundation-iconography"), QStringLiteral("iconography-dark"),
                tests::support::VisualSnapshotTheme::Dark},
            {QStringLiteral("foundation-typography"), QStringLiteral("typography-dark"),
                tests::support::VisualSnapshotTheme::Dark},
        };

        for (const SnapshotCase& snapshot : snapshots) {
            const bool dark = snapshot.theme == tests::support::VisualSnapshotTheme::Dark;
            settings.setThemeMode(
                dark ? fluent::gallery::GallerySettings::ThemeMode::Dark
                     : fluent::gallery::GallerySettings::ThemeMode::Light);
            ASSERT_TRUE(window.selectRoute(snapshot.routeId));
            ASSERT_TRUE(waitForRoute(snapshot.routeId)) << snapshot.routeId.toStdString();
            QTest::qWait(250); // Let the navigation selection indicator settle.
            QApplication::processEvents(QEventLoop::AllEvents, 25);
            ASSERT_EQ(fluent::FluentElement::currentTheme(),
                dark ? fluent::FluentElement::Dark : fluent::FluentElement::Light);
            tests::support::VisualSnapshotOptions options;
            options.windowSize = QSize(1440, 900);
            options.variant = snapshot.variant;
            options.theme = snapshot.theme;
            ASSERT_TRUE(tests::support::captureVisualSnapshot(&window, options));
        }
        return;
    }

    ASSERT_TRUE(window.selectRoute(QStringLiteral("foundation-typography")));
    window.show();
    qApp->exec();
}

TEST_F(GalleryContentPagesTest, PythonParityVisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    if (tests::support::isHeadlessPlatform())
        GTEST_SKIP() << "Gallery parity review requires a desktop platform";

    auto& settings = fluent::gallery::GallerySettings::instance();
    settings.setIntroCompleted(true);
    const auto previousThemeMode = settings.themeMode();
    struct ThemeModeRestore final {
        fluent::gallery::GallerySettings& settings;
        fluent::gallery::GallerySettings::ThemeMode mode;
        ~ThemeModeRestore() { settings.setThemeMode(mode); }
    } restoreThemeMode{settings, previousThemeMode};
    const QString previousApplicationVersion = QCoreApplication::applicationVersion();
    struct ApplicationVersionRestore final {
        QString version;
        ~ApplicationVersionRestore() { QCoreApplication::setApplicationVersion(version); }
    } restoreApplicationVersion{previousApplicationVersion};
    QCoreApplication::setApplicationVersion(QString::fromLatin1(FLUENT_QT_GALLERY_VERSION));
    const QVariant previousAutomatedProperty = qApp->property("fluentqtGalleryAutomated");
    struct AutomatedPropertyRestore final {
        QVariant value;
        ~AutomatedPropertyRestore() { qApp->setProperty("fluentqtGalleryAutomated", value); }
    } restoreAutomatedProperty{previousAutomatedProperty};
    qApp->setProperty("fluentqtGalleryAutomated", true);

    GalleryWindow window;
    window.setBackdropEffect(fluent::windowing::BackdropEffect::Solid);
    if (tests::support::shouldCaptureVisualSnapshot()) {
        window.setFixedSize(QSize(1440, 900));
        window.show();

        QElapsedTimer startupTimer;
        startupTimer.start();
        while (window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) && startupTimer.elapsed() < 60000) {
            QApplication::processEvents(QEventLoop::AllEvents, 25);
            QTest::qWait(20);
        }
        ASSERT_EQ(window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")), nullptr);

        const auto waitForRoute = [&window](const QString& routeId) {
            QElapsedTimer timer;
            timer.start();
            while (timer.elapsed() < 5000) {
                QWidget* page = routeId == QStringLiteral("settings")
                    ? static_cast<QWidget*>(window.currentSettingsPage())
                    : window.currentContentPage();
                if (window.currentRouteId() == routeId && page && page->isVisible()
                    && page->property("galleryRouteId").toString() == routeId)
                    return true;
                QApplication::processEvents(QEventLoop::AllEvents, 25);
                QTest::qWait(20);
            }
            return false;
        };

        const QString requestedTheme = qEnvironmentVariable("GALLERY_PARITY_THEME", QStringLiteral("light")).trimmed();
        ASSERT_TRUE(requestedTheme == QStringLiteral("light") || requestedTheme == QStringLiteral("dark"))
            << "GALLERY_PARITY_THEME must be light or dark";
        const bool dark = requestedTheme == QStringLiteral("dark");
        settings.setThemeMode(
            dark ? fluent::gallery::GallerySettings::ThemeMode::Dark
                 : fluent::gallery::GallerySettings::ThemeMode::Light);
        QStringList routes = {
            QStringLiteral("home"),
            QStringLiteral("settings"),
            QStringLiteral("foundation"),
            QStringLiteral("basic-input"),
            QStringLiteral("button"),
        };
        const QString requestedRoute = qEnvironmentVariable("GALLERY_PARITY_ROUTE").trimmed();
        if (!requestedRoute.isEmpty()) {
            routes.clear();
            routes.append(requestedRoute);
        } else if (qEnvironmentVariableIsSet("GALLERY_PARITY_ALL_ROUTES")) {
            routes = GalleryNavigationViewModel().navigationEntryIds();
        }
        for (const QString& routeId : routes) {
            ASSERT_TRUE(window.selectRoute(routeId));
            ASSERT_TRUE(waitForRoute(routeId)) << routeId.toStdString();
            QTest::qWait(500);
            for (auto* ring : window.findChildren<fluent::status_info::ProgressRing*>()) {
                ring->setAnimationEnabled(false);
            }
            for (auto* shimmer : window.findChildren<fluent::status_info::Shimmer*>()) {
                shimmer->setAnimationEnabled(false);
                shimmer->setShimmerProgress(0.42);
            }
            QApplication::processEvents(QEventLoop::AllEvents, 25);

            tests::support::VisualSnapshotOptions options;
            options.windowSize = QSize(1440, 900);
            options.variant = QStringLiteral("parity-%1-%2").arg(routeId, requestedTheme);
            options.theme =
                dark ? tests::support::VisualSnapshotTheme::Dark : tests::support::VisualSnapshotTheme::Light;
            ASSERT_TRUE(tests::support::captureVisualSnapshot(&window, options));
        }
        return;
    }

    ASSERT_TRUE(window.selectRoute(QStringLiteral("home")));
    window.show();
    qApp->exec();
}

TEST_F(GalleryContentPagesTest, ComponentReferencesMatchPublicIntegrationSurface)
{
    QStringList referencedHeaders;
    for (const auto& category : galleryComponentCatalog()) {
        for (const auto& component : category.components) {
            const auto reference = galleryComponentReference(component.id);
            ASSERT_TRUE(reference.isValid()) << component.id.toStdString();
            EXPECT_TRUE(reference.header.startsWith(QStringLiteral("<FluentQt/")));
            EXPECT_TRUE(reference.header.endsWith(QStringLiteral(".h>")));
            EXPECT_NE(reference.header, QStringLiteral("<FluentQt/FluentQt.h>"));
            const bool isSpatial = category.id == QStringLiteral("spatial");
            const bool isChartTools = category.id == QStringLiteral("chart-tools");
            const bool isQmlBridge = category.id == QStringLiteral("qml-bridge");
            const bool isWebBridge = category.id == QStringLiteral("web-bridge");
            const bool isParticles = category.id == QStringLiteral("particles");
            EXPECT_EQ(reference.cmakeTarget,
                isSpatial          ? QStringLiteral("FluentQt::Spatial")
                    : isChartTools ? QStringLiteral("FluentQt::ChartTools")
                    : isQmlBridge  ? QStringLiteral("FluentQt::QmlBridge")
                    : isWebBridge  ? QStringLiteral("FluentQt::WebBridge")
                    : isParticles
                    ? QStringLiteral("FluentQt::Particles")
                    : QStringLiteral("FluentQt::FluentQt"));
            if (category.id == QStringLiteral("spatial")) {
                EXPECT_TRUE(reference.hasPythonReference());
                EXPECT_EQ(reference.pythonType, component.title);
                EXPECT_EQ(reference.pythonImport,
                    QStringLiteral("from fluentqt.spatial import %1").arg(component.title));
                EXPECT_TRUE(reference.pythonInstall.contains(QStringLiteral("FLUENT_QT_BUILD_SPATIAL=ON")));
            } else if (isParticles) {
                EXPECT_EQ(reference.header, QStringLiteral("<FluentQt/Particles.h>"));
                EXPECT_TRUE(reference.hasPythonReference());
                EXPECT_EQ(reference.pythonType, component.title);
                EXPECT_EQ(reference.pythonImport,
                    QStringLiteral("from fluentqt.particles import %1").arg(component.title));
                EXPECT_TRUE(reference.pythonInstall.contains(QStringLiteral("FLUENT_QT_BUILD_PARTICLES=ON")));
            } else if (isChartTools) {
                EXPECT_EQ(reference.header, QStringLiteral("<FluentQt/ChartTools.h>"));
                EXPECT_TRUE(reference.hasPythonReference());
                EXPECT_EQ(reference.pythonType, component.title);
                EXPECT_EQ(reference.pythonImport,
                    QStringLiteral("from fluentqt.charttools import %1").arg(component.title));
                EXPECT_TRUE(reference.pythonInstall.contains(QStringLiteral("FLUENT_QT_BUILD_CHART_TOOLS=ON")));
            } else if (isWebBridge) {
                EXPECT_EQ(reference.header, QStringLiteral("<FluentQt/WebBridge.h>"));
                EXPECT_TRUE(reference.hasPythonReference());
                EXPECT_EQ(reference.pythonType, QStringLiteral("QTextBrowser (Gallery example only)"));
                EXPECT_EQ(reference.pythonImport, QStringLiteral("from PySide6.QtWidgets import QTextBrowser"));
            } else if (isQmlBridge) {
                EXPECT_EQ(reference.header, QStringLiteral("<FluentQt/QmlBridge.h>"));
                EXPECT_TRUE(reference.hasPythonReference());
                EXPECT_EQ(reference.pythonType, component.title);
                EXPECT_EQ(reference.pythonImport,
                    QStringLiteral("from fluentqt.qmlbridge import %1").arg(component.title));
                EXPECT_EQ(reference.pythonInstall, QStringLiteral("python -m pip install FluentQt"));
            } else {
                EXPECT_TRUE(reference.hasPythonReference());
                EXPECT_EQ(reference.pythonInstall, QStringLiteral("python -m pip install FluentQt"));
                EXPECT_EQ(reference.pythonImport, QStringLiteral("import fluentqt"));
                EXPECT_TRUE(reference.pythonType.startsWith(QStringLiteral("fluentqt.")));
            }
            const QString expectedNamespace = component.apiNamespace.isEmpty()
                ? QStringLiteral("fluent::%1").arg(category.sourceDirectory)
                : component.apiNamespace;
            EXPECT_TRUE(reference.qualifiedType.startsWith(expectedNamespace + QStringLiteral("::")));
            referencedHeaders.append(reference.header);
        }
    }
    referencedHeaders.removeDuplicates();
    EXPECT_EQ(referencedHeaders.size(), galleryComponentCatalog().size());

    EXPECT_EQ(galleryComponentReference(QStringLiteral("menu")).qualifiedType,
        QStringLiteral("fluent::menus_toolbars::FluentMenu"));
    EXPECT_EQ(galleryComponentReference(QStringLiteral("font-icon")).qualifiedType, QStringLiteral("fluent::FontIcon"));
    EXPECT_FALSE(galleryComponentReference(QStringLiteral("missing-route")).isValid());
}

// Every component route builds its page with live sample previews, exercising
// each preview factory once so a broken sample fails fast here.
TEST_F(GalleryContentPagesTest, EveryComponentRouteBuildsItsPage)
{
    GalleryWindow window;
    GalleryNavigationViewModel navigationViewModel;
    for (const auto& item : navigationViewModel.items()) {
        if (item.kind != fluent::gallery::GalleryNavigationItem::Kind::ComponentRoute)
            continue;
        const auto* entry = galleryContentEntry(item.id);
        if (!entry || entry->kind != fluent::gallery::GalleryPageKind::Component)
            continue;
        ASSERT_TRUE(window.selectRoute(item.id)) << item.id.toStdString();
        auto* page = waitForCurrentPage<GalleryComponentPage>(window);
        ASSERT_NE(page, nullptr) << item.id.toStdString();
        EXPECT_GE(page->sampleCount(), 1) << item.id.toStdString();
        for (GallerySampleCard* card : page->sampleCards()) {
            EXPECT_NE(card->previewWidget(), nullptr) << item.id.toStdString() << " " << card->sampleId().toStdString();
        }
    }
}

TEST_F(GalleryContentPagesTest, GalleryAcceptanceMatrixCoversEveryComponentRoute)
{
    auto& settings = fluent::gallery::GallerySettings::instance();
    settings.setIntroCompleted(true);

    GalleryWindow window;
    window.setBackdropEffect(fluent::windowing::BackdropEffect::Solid);
    window.resize(1180, 760);
    window.show();
    QApplication::processEvents();
    // Content input starts after the startup cover has actually finished.
    // zh_CN: 启动遮罩完成退场后再操作内容，避免绕过真实输入隔离。
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    int reviewedRoutes = 0;
    int focusableRoutes = 0;
    for (const auto& category : galleryComponentCatalog()) {
        for (const auto& component : category.components) {
            SCOPED_TRACE(QStringLiteral("route=%1").arg(component.id).toStdString());
            ASSERT_TRUE(window.selectRoute(component.id));
            auto* page = waitForCurrentPage<GalleryComponentPage>(window);
            ASSERT_NE(page, nullptr);
            ASSERT_FALSE(page->sampleCards().isEmpty());

            for (GallerySampleCard* card : page->sampleCards()) {
                ASSERT_NE(card, nullptr);
                ASSERT_NE(card->previewWidget(), nullptr) << card->sampleId().toStdString();
                card->setPreviewThemeOverride(fluent::FluentElement::Dark);
                card->previewWidget()->setLayoutDirection(Qt::RightToLeft);
                card->previewWidget()->setEnabled(false);
            }
            QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
            QApplication::processEvents();

            for (GallerySampleCard* card : page->sampleCards()) {
                QWidget* preview = card->previewWidget();
                auto* surface = card->findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
                ASSERT_NE(surface, nullptr) << card->sampleId().toStdString();
                EXPECT_EQ(preview->layoutDirection(), Qt::RightToLeft) << card->sampleId().toStdString();
                EXPECT_FALSE(preview->isEnabled()) << card->sampleId().toStdString();
                EXPECT_TRUE(isContainedIn(preview, surface, 1)) << card->sampleId().toStdString();
                EXPECT_TRUE(isContainedIn(surface, card, 1)) << card->sampleId().toStdString();

                if (auto* element = firstFluentElement(preview))
                    EXPECT_EQ(element->effectiveTheme(), fluent::FluentElement::Dark) << card->sampleId().toStdString();
            }

            GallerySampleCard* representative = page->sampleCards().first();
            const QPixmap darkRtlDisabled = representative->grab();
            ASSERT_FALSE(darkRtlDisabled.isNull());
            EXPECT_EQ(fluentPixmapLogicalSize(darkRtlDisabled), representative->size());

            QWidget* focusTarget = nullptr;
            for (GallerySampleCard* card : page->sampleCards()) {
                card->clearPreviewThemeOverride();
                card->previewWidget()->setLayoutDirection(Qt::LeftToRight);
                card->previewWidget()->setEnabled(true);
                if (!focusTarget)
                    focusTarget = firstFocusableWidget(card->previewWidget());
            }
            QApplication::processEvents();
            if (focusTarget) {
                ++focusableRoutes;
                focusTarget->setFocus(Qt::TabFocusReason);
                QApplication::processEvents();
                QWidget* focused = QApplication::focusWidget();
                EXPECT_TRUE(focused == focusTarget || (focused && focusTarget->isAncestorOf(focused))
                    || (focused && focused->isAncestorOf(focusTarget)));
            }
            ++reviewedRoutes;
        }
    }

    EXPECT_GT(reviewedRoutes, 50);
    EXPECT_GT(focusableRoutes, 30);
}

TEST_F(GalleryContentPagesTest, GalleryAcceptanceMatrixHonorsProcessScale)
{
    auto& settings = fluent::gallery::GallerySettings::instance();
    settings.setIntroCompleted(true);

    GalleryWindow window;
    window.setBackdropEffect(fluent::windowing::BackdropEffect::Solid);
    window.resize(1180, 760);
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    window.show();
    QApplication::processEvents();

    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    GallerySampleCard* card = sampleCardById(page, QStringLiteral("button-interaction-state"));
    ASSERT_NE(card, nullptr);
    ASSERT_NE(card->previewWidget(), nullptr);

    card->setPreviewThemeOverride(fluent::FluentElement::Dark);
    card->previewWidget()->setLayoutDirection(Qt::RightToLeft);
    QApplication::processEvents();

    const QPixmap capture = window.grab();
    ASSERT_FALSE(capture.isNull());
    EXPECT_EQ(fluentPixmapLogicalSize(capture), window.size());
    bool hasRequestedScale = false;
    const qreal requestedScale = qEnvironmentVariable("QT_SCALE_FACTOR").toDouble(&hasRequestedScale);
    if (hasRequestedScale)
        EXPECT_NEAR(capture.devicePixelRatioF(), requestedScale, 0.01);
    else
        EXPECT_GE(capture.devicePixelRatioF(), 1.0);

    auto* surface = card->findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
    ASSERT_NE(surface, nullptr);
    EXPECT_TRUE(isContainedIn(card->previewWidget(), surface, 1));
    EXPECT_TRUE(isContainedIn(surface, card, 1));
}

TEST_F(GalleryContentPagesTest, TreeViewRtlCheckBoxHitTargetUsesLeadingEdge)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-checkboxes"), &sample));
    GallerySampleCard card(sample);
    card.resize(760, card.sizeHint().height());
    card.previewWidget()->setLayoutDirection(Qt::RightToLeft);
    card.show();
    QApplication::processEvents();

    auto* tree = qobject_cast<TreeView*>(card.previewWidget());
    if (!tree)
        tree = card.previewWidget()->findChild<TreeView*>();
    ASSERT_NE(tree, nullptr);
    ASSERT_NE(tree->model(), nullptr);

    const QModelIndex root = tree->model()->index(0, 0);
    ASSERT_TRUE(root.isValid());
    EXPECT_EQ(root.data(Qt::CheckStateRole).toInt(), int(Qt::PartiallyChecked));

    const QRect rowRect = tree->visualRect(root);
    ASSERT_FALSE(rowRect.isEmpty());
    constexpr int cursorStart = 12;
    constexpr int checkBoxHalfWidth = 11;
    const QPoint rtlCheckBoxCenter(rowRect.x() + rowRect.width() - cursorStart - checkBoxHalfWidth,
        rowRect.center().y());
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, rtlCheckBoxCenter);
    QApplication::processEvents();

    EXPECT_EQ(root.data(Qt::CheckStateRole).toInt(), int(Qt::Checked));
}

TEST_F(GalleryContentPagesTest, ComponentStateMatrixVisualCheck)
{
    if (qEnvironmentVariableIsSet("SKIP_VISUAL_TEST"))
        GTEST_SKIP() << "Set SKIP_VISUAL_TEST=1 to skip visual tests";
    if (tests::support::isHeadlessPlatform())
        GTEST_SKIP() << "Component state review requires a desktop platform";

    if (tests::support::shouldCaptureVisualSnapshot()) {
        fluent::gallery::GallerySample buttonSample;
        ASSERT_TRUE(
            findSampleById(QStringLiteral("button"), QStringLiteral("button-interaction-state"), &buttonSample));
        GallerySampleCard buttonCard(buttonSample);
        buttonCard.resize(760, buttonCard.sizeHint().height());
        QApplication::processEvents();

        tests::support::VisualSnapshotOptions options;
        options.windowSize = buttonCard.size();
        options.variant = QStringLiteral("button-states-light-ltr");
        options.theme = tests::support::VisualSnapshotTheme::Light;
        ASSERT_TRUE(tests::support::captureVisualSnapshot(&buttonCard, options));

        buttonCard.previewWidget()->setLayoutDirection(Qt::RightToLeft);
        options.variant = QStringLiteral("button-states-dark-rtl");
        options.theme = tests::support::VisualSnapshotTheme::Dark;
        ASSERT_TRUE(tests::support::captureVisualSnapshot(&buttonCard, options));

        buttonCard.previewWidget()->setEnabled(false);
        options.variant = QStringLiteral("button-states-dark-rtl-disabled");
        ASSERT_TRUE(tests::support::captureVisualSnapshot(&buttonCard, options));

        fluent::gallery::GallerySample treeSample;
        ASSERT_TRUE(findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-basic"), &treeSample));
        GallerySampleCard treeCard(treeSample);
        treeCard.resize(760, treeCard.sizeHint().height());
        treeCard.previewWidget()->setLayoutDirection(Qt::RightToLeft);
        QApplication::processEvents();
        options.windowSize = treeCard.size();
        options.variant = QStringLiteral("tree-view-dark-rtl");
        ASSERT_TRUE(tests::support::captureVisualSnapshot(&treeCard, options));
        return;
    }

    auto& settings = fluent::gallery::GallerySettings::instance();
    settings.setIntroCompleted(true);
    GalleryWindow window;
    window.setBackdropEffect(fluent::windowing::BackdropEffect::Solid);
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    window.show();
    qApp->exec();
}

TEST_F(GalleryContentPagesTest, Contract_ProjectTreeSortsSiblingsAndKeepsExpandedRows)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-projects"), &sample));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("setSortingEnabled(true)")));
    EXPECT_TRUE(sample.usageSnippet.contains(QStringLiteral("createProjectTree")));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* tree = preview->findChild<TreeView*>(QStringLiteral("treeProjectTasks"));
    ASSERT_NE(tree, nullptr);
    preview->resize(620, preview->heightForWidth(620));
    preview->show();
    QApplication::processEvents();
    ASSERT_EQ(tree->model()->columnCount(), 4);
    ASSERT_FALSE(tree->isHeaderHidden());
    EXPECT_TRUE(tree->isSortingEnabled());
    EXPECT_EQ(tree->selectedItem().data().toString(), QStringLiteral("Tables"));
    tree->sortByColumn(3, Qt::AscendingOrder);
    QApplication::processEvents();
    const auto mobile = tree->model()->index(0, 0);
    EXPECT_EQ(mobile.data().toString(), QStringLiteral("Mobile"));
    EXPECT_TRUE(tree->isExpanded(mobile));
    EXPECT_EQ(tree->model()->index(0, 3, mobile).data().toInt(), 2);
    EXPECT_EQ(tree->model()->index(1, 3, mobile).data().toInt(), 10);
    EXPECT_EQ(tree->selectedItem().data().toString(), QStringLiteral("Tables"));
    preview->resize(340, preview->heightForWidth(340));
    QApplication::processEvents();
    EXPECT_GT(tree->horizontalScrollBar()->maximum(), 0);
    EXPECT_TRUE(preview->rect().contains(tree->geometry()));
    for (auto* control : preview->findChildren<ComboBox*>()) {
        const QRect bounds = mappedRectInAncestor(control, preview.get());
        EXPECT_TRUE(preview->rect().contains(bounds));
        EXPECT_LT(bounds.bottom(), tree->y());
    }
    for (auto* toggle : preview->findChildren<fluent::basicinput::ToggleSwitch*>()) {
        EXPECT_TRUE(preview->rect().contains(toggle->geometry()));
        EXPECT_LT(toggle->geometry().bottom(), tree->y());
    }
}

TEST_F(GalleryContentPagesTest, Contract_ProjectTreeOptionsPreserveSelectionAndEditOnlyTextColumns)
{
    using fluent::basicinput::ToggleSwitch;
    using Lines = TreeView::GridLinesVisibility;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-projects"), &sample));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("setDefaultRowHeight")));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("setEditTriggers")));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* tree = panel->findChild<TreeView*>(QStringLiteral("treeProjectTasks"));
    auto* density = panel->findChild<ComboBox*>(QStringLiteral("treeDensity"));
    auto* lines = panel->findChild<ComboBox*>(QStringLiteral("treeGridLines"));
    auto* stripes = panel->findChild<ToggleSwitch*>(QStringLiteral("treeAlternatingRows"));
    auto* editable = panel->findChild<ToggleSwitch*>(QStringLiteral("treeEditable"));
    ASSERT_TRUE(tree && density && lines && stripes && editable);
    panel->resize(720, panel->heightForWidth(720));
    panel->show();
    QApplication::processEvents();
    const auto selected = tree->selectedItem();
    ASSERT_TRUE(selected.isValid());
    EXPECT_EQ(tree->defaultRowHeight(), 36);
    EXPECT_EQ(tree->gridLinesVisibility(), Lines::Horizontal);
    EXPECT_TRUE(tree->alternatingRowColors());
    EXPECT_EQ(tree->editTriggers(), QAbstractItemView::NoEditTriggers);
    density->setCurrentIndex(0);
    EXPECT_EQ(tree->defaultRowHeight(), 30);
    density->setCurrentIndex(2);
    lines->setCurrentIndex(3);
    stripes->setIsOn(false);
    editable->setIsOn(true);
    QApplication::processEvents();
    EXPECT_EQ(tree->visualRect(selected).height(), 44);
    EXPECT_EQ(tree->gridLinesVisibility(), Lines::Both);
    EXPECT_FALSE(tree->alternatingRowColors());
    EXPECT_EQ(tree->selectedItem(), selected);
    EXPECT_TRUE(tree->isExpanded(selected.parent()));
    EXPECT_FALSE(selected.flags().testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(selected.flags().testFlag(Qt::ItemIsUserCheckable));
    EXPECT_TRUE(selected.siblingAtColumn(2).flags().testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(selected.siblingAtColumn(3).flags().testFlag(Qt::ItemIsEditable));
    const auto owner = selected.siblingAtColumn(1);
    const QPoint cell = tree->visualRect(owner).center();
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
    QTest::mouseDClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, cell);
    auto* editor = tree->findChild<QLineEdit*>();
    ASSERT_NE(editor, nullptr);
    editor->setText(QStringLiteral("Jules"));
    QTest::keyClick(editor, Qt::Key_Return);
    QApplication::processEvents();
    EXPECT_EQ(owner.data().toString(), QStringLiteral("Jules"));
    editable->setIsOn(false);
    EXPECT_EQ(tree->editTriggers(), QAbstractItemView::NoEditTriggers);
}

TEST_F(GalleryContentPagesTest, Contract_TreeColumnHeaderSampleTogglesWithoutCoveringRows)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-column-headers"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(500, 300);
    preview->show();
    QApplication::processEvents();
    auto* tree = preview->findChild<fluent::collections::TreeView*>(QStringLiteral("treeColumnHeaders"));
    auto* toggle = preview->findChild<fluent::basicinput::Button*>();
    ASSERT_NE(tree, nullptr);
    ASSERT_NE(toggle, nullptr);
    EXPECT_FALSE(tree->isHeaderHidden());
    EXPECT_EQ(tree->header()->geometry().bottom() + 1, tree->viewport()->y());
    toggle->click();
    QApplication::processEvents();
    EXPECT_TRUE(tree->isHeaderHidden());
    auto* heading = preview->findChild<fluent::textfields::Label*>(QStringLiteral("externalTreeHeader"));
    ASSERT_NE(heading, nullptr);
    EXPECT_EQ(heading->geometry().bottom() + 1, tree->viewport()->mapTo(preview.get(), QPoint()).y());
    toggle->click();
    QApplication::processEvents();
    EXPECT_FALSE(tree->isHeaderHidden());
    EXPECT_EQ(tree->header()->geometry().bottom() + 1, tree->viewport()->y());
    const QModelIndex first = tree->model()->index(0, 0);
    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier, tree->visualRect(first).center());
    EXPECT_EQ(tree->currentIndex(), first);
}

// All controls lists every base component; plugins have their own landing page.
TEST_F(GalleryContentPagesTest, AllControlsRouteListsEveryComponent)
{
    GalleryWindow window;
    ASSERT_TRUE(window.selectRoute(QStringLiteral("all-controls")));
    auto* page = waitForCurrentPage<GalleryCategoryPage>(window);
    ASSERT_NE(page, nullptr);

    GalleryNavigationViewModel navigationViewModel;
    QSet<QString> pluginCategories;
    for (const auto& category : galleryComponentCatalog()) {
        if (category.plugin)
            pluginCategories.insert(category.id);
    }
    int componentCount = 0;
    for (const auto& item : navigationViewModel.items()) {
        if (item.kind == fluent::gallery::GalleryNavigationItem::Kind::ComponentRoute
            && !pluginCategories.contains(item.parentId))
            ++componentCount;
    }
    EXPECT_EQ(page->componentRouteIds().size(), componentCount);
    EXPECT_FALSE(page->componentRouteIds().contains(QStringLiteral("spatial-view")));
    EXPECT_FALSE(page->componentRouteIds().contains(QStringLiteral("spatial-item")));
    EXPECT_FALSE(page->componentRouteIds().contains(QStringLiteral("chart-tools-session")));
    EXPECT_FALSE(page->componentRouteIds().contains(QStringLiteral("chart-dataset")));
    EXPECT_FALSE(page->componentRouteIds().contains(QStringLiteral("qml-view")));
    EXPECT_FALSE(page->componentRouteIds().contains(QStringLiteral("web-view")));
}

TEST_F(GalleryContentPagesTest, PluginLandingListsModulesSeparatelyFromControls)
{
    GalleryNavigationViewModel navigation;
    const auto* entry = galleryContentEntry(QStringLiteral("plugins"));
    QStringList modules;
#ifdef FLUENT_QT_HAS_PARTICLES
    modules.append(QStringLiteral("particles"));
#endif
#ifdef FLUENT_QT_HAS_SPATIAL
    modules.append(QStringLiteral("spatial"));
#endif
#ifdef FLUENT_QT_HAS_QML_BRIDGE
    modules.append(QStringLiteral("qml-bridge"));
#endif
#ifdef FLUENT_QT_HAS_CHART_TOOLS
    modules.append(QStringLiteral("chart-tools"));
#endif
    modules.append(QStringLiteral("web-bridge"));
    ASSERT_NE(entry, nullptr);
    GalleryCategoryPage page(*entry, navigation);
    EXPECT_EQ(page.componentRouteIds(), modules);
    EXPECT_EQ(entry->relatedRouteIds, modules);
#ifdef FLUENT_QT_HAS_PARTICLES
    const auto* particlesEntry = galleryContentEntry(QStringLiteral("particles"));
    ASSERT_NE(particlesEntry, nullptr);
    GalleryCategoryPage particlesModule(*particlesEntry, navigation);
    EXPECT_EQ(particlesModule.componentRouteIds(), QStringList{QStringLiteral("particle-backdrop")});
#endif
#ifdef FLUENT_QT_HAS_SPATIAL
    const auto* spatialEntry = galleryContentEntry(QStringLiteral("spatial"));
    ASSERT_NE(spatialEntry, nullptr);
    GalleryCategoryPage module(*spatialEntry, navigation);
    EXPECT_EQ(module.componentRouteIds(),
        (QStringList{QStringLiteral("spatial-view"), QStringLiteral("spatial-item")}));
#endif
#ifdef FLUENT_QT_HAS_QML_BRIDGE
    const auto* qmlEntry = galleryContentEntry(QStringLiteral("qml-bridge"));
    ASSERT_NE(qmlEntry, nullptr);
    GalleryCategoryPage qmlModule(*qmlEntry, navigation);
    EXPECT_EQ(qmlModule.componentRouteIds(), QStringList{QStringLiteral("qml-view")});
#endif
#ifdef FLUENT_QT_HAS_CHART_TOOLS
    const auto* toolsEntry = galleryContentEntry(QStringLiteral("chart-tools"));
    ASSERT_NE(toolsEntry, nullptr);
    GalleryCategoryPage toolsModule(*toolsEntry, navigation);
    EXPECT_EQ(toolsModule.componentRouteIds(), (QStringList{"chart-tools-session", "chart-dataset"}));
    GalleryWindow window;
    EXPECT_TRUE(window.navigateToSearchResult("ChartTools"));
    EXPECT_EQ(window.currentRouteId(), "chart-tools");
    EXPECT_TRUE(window.navigateToSearchResult("ChartToolsSession"));
    EXPECT_EQ(window.currentRouteId(), "chart-tools-session");
    EXPECT_TRUE(window.navigateToSearchResult("ChartDataset"));
    EXPECT_EQ(window.currentRouteId(), "chart-dataset");
#endif
}

TEST_F(GalleryContentPagesTest, Contract_WebBridgeSharesRoutesAndTeachingSources)
{
    GalleryNavigationViewModel navigation;
    const auto samples = fluent::gallery::gallerySamplesForRoute("web-view");
    EXPECT_EQ(navigation.parentRouteId("web-bridge"), "plugins");
    EXPECT_EQ(navigation.parentRouteId("web-view"), "web-bridge");
    const auto* module = galleryContentEntry("web-bridge");
    ASSERT_NE(module, nullptr);
    GalleryCategoryPage page(*module, navigation);
    EXPECT_EQ(page.componentRouteIds(), QStringList{"web-view"});
    GalleryWindow window;
    EXPECT_TRUE(window.navigateToSearchResult("WebBridge"));
    EXPECT_EQ(window.currentRouteId(), "web-bridge");
    EXPECT_TRUE(window.navigateToSearchResult("WebView"));
    EXPECT_EQ(window.currentRouteId(), "web-view");
    ASSERT_EQ(samples.size(), 3);
    EXPECT_EQ(samples.first().id, "web-view-page");
    EXPECT_EQ(samples.at(1).id, "web-view-preview");
    EXPECT_EQ(samples.last().id, "web-view-controls");
    QFile journal(":/app/samples/webbridge/index.html");
    ASSERT_TRUE(journal.open(QIODevice::ReadOnly));
    const auto html = QString::fromUtf8(journal.readAll());
    EXPECT_TRUE(html.contains("A day above the clouds"));
    EXPECT_TRUE(html.contains("href=\"#packing\""));
    using fluent::gallery::WebViewSample;
    EXPECT_TRUE(html.startsWith("<!doctype html>"));
    const auto fragment = WebViewSample::journalPart("fluent");
    ASSERT_FALSE(fragment.isEmpty());
    EXPECT_FALSE(fragment.contains("<!doctype"));
    EXPECT_FALSE(fragment.contains("<title>"));
    EXPECT_FALSE(fragment.contains("<meta"));
    EXPECT_TRUE(fragment.contains("<style>"));
    EXPECT_TRUE(fragment.contains("<script>"));
    EXPECT_TRUE(fragment.contains(WebViewSample::journalPart("article")));
    EXPECT_TRUE(WebViewSample::journalPart("article").startsWith("<main"));
    EXPECT_TRUE(WebViewSample::journalPart("cover").startsWith("<svg"));
    EXPECT_TRUE(WebViewSample::journalPart("absent").isEmpty());
    EXPECT_TRUE(samples.first().usageSnippet.contains("setHtml"));
    EXPECT_TRUE(samples.at(1).usageSnippet.contains("setPreviewHtml"));
    const auto& source = samples.at(1).codeSnippet;
    EXPECT_TRUE(source.contains("<table "));
    EXPECT_TRUE(source.contains("<thead><tr><th>"));
    EXPECT_TRUE(source.contains("<tbody>"));
    EXPECT_TRUE(source.contains("<tr><td>"));
    EXPECT_TRUE(source.contains("<a href="));
    EXPECT_TRUE(source.contains("<script>document.body.textContent"));
    EXPECT_TRUE(samples.last().usageSnippet.contains("messageReceived"));
    EXPECT_TRUE(samples.last().usageSnippet.contains("postMessage"));
    EXPECT_TRUE(samples.last().codeSnippet.contains("window.fluent.postMessage"));
    EXPECT_TRUE(samples.last().codeSnippet.contains("setZoomFactor"));
    const auto* entry = galleryContentEntry("web-view");
    ASSERT_NE(entry, nullptr);
    GalleryComponentPageOptions options;
    options.requestBilingualDocumentation = true;
    GalleryComponentPage bilingual(*entry, navigation, options);
    ASSERT_TRUE(bilingual.bilingualDocumentationEnabled());
    ASSERT_NE(bilingual.referenceCard()->languageSelector(), nullptr);
    bilingual.referenceCard()->languageSelector()->pythonButton()->click();
    ASSERT_EQ(bilingual.sampleCount(), 3);
    for (auto* card : bilingual.sampleCards()) {
        ASSERT_NE(card->codeBlock(), nullptr);
        EXPECT_EQ(card->codeBlock()->codeLanguage(), GalleryCodeLanguage::Python);
        const auto python = galleryPythonSnippet("web-view", card->sampleId());
        EXPECT_TRUE(python.contains("QTextBrowser"));
        EXPECT_FALSE(python.contains("fluentqt.webbridge"));
        auto* block = card->codeBlock();
        auto* tabs = block->findChild<fluent::navigation::SelectorBar*>("galleryCodeBlockSourceSelector");
        ASSERT_NE(tabs, nullptr);
        ASSERT_EQ(tabs->itemCount(), 3);
        EXPECT_FALSE(tabs->isHidden());
        tabs->setSelectedIndex(2);
        for (const auto language : {GalleryCodeLanguage::Python, GalleryCodeLanguage::Cpp}) {
            block->setCodeLanguage(language);
            ASSERT_EQ(block->sourceFileBundle().size(), 2);
            EXPECT_EQ(block->sourceLanguage(), "html");
            EXPECT_EQ(block->code(), block->sourceFileBundle().last().code);
            if (card->sampleId() == "web-view-page") {
                SCOPED_TRACE(language == GalleryCodeLanguage::Python ? "Python" : "C++");
                EXPECT_EQ(block->code(), html);
                auto* copy = block->copyButton();
                ASSERT_NE(copy, nullptr);
                // Let the preceding copy feedback finish before testing the next language.
                using fluent::textfields::CodeBlock;
                ASSERT_TRUE(QTest::qWaitFor([&] { return copy->toolTip() == CodeBlock::tr("Copy code"); }, 3000));
                QSignalSpy copied(block, &CodeBlock::copyFinished);
                copy->click();
                // Both tabs use the same HTML. A stale clipboard must not pass the second copy.
                // zh_CN: 两个语言标签使用同一份 HTML，第二次复制也必须确实成功。
                ASSERT_EQ(copied.count(), 1);
                ASSERT_TRUE(copied.first().first().toBool());
                EXPECT_EQ(copy->toolTip(), CodeBlock::tr("Copied"));
                EXPECT_TRUE(QTest::qWaitFor([&] { return QApplication::clipboard()->text() == html; }, 2000));
            }
        }
        tabs->setSelectedIndex(1);
        EXPECT_EQ(block->sourceLanguage(), "cpp");
        EXPECT_EQ(block->code(), block->sourceFileBundle().first().code);
        tabs->setSelectedIndex(0);
        EXPECT_EQ(block->code(), block->sourceFileBundle().first().usageSnippet);
        block->setCodeLanguage(GalleryCodeLanguage::Python);
        EXPECT_NE(card->findChild<Button*>("openWebView"), nullptr);
#ifdef FLUENT_QT_HAS_WEB_BRIDGE
        EXPECT_EQ(card->findChild<fluent::webbridge::WebSession*>(), nullptr);
        EXPECT_EQ(card->findChild<fluent::webbridge::WebView*>(), nullptr);
#endif
    }
    bilingual.referenceCard()->languageSelector()->cppButton()->click();
    EXPECT_EQ(bilingual.codeLanguage(), GalleryCodeLanguage::Cpp);
}

TEST_F(GalleryContentPagesTest, Contract_WebBridgeSamplesOpenOnDemandAndReleaseOnHide)
{
    using fluent::textfields::Label;
    const auto samples = fluent::gallery::gallerySamplesForRoute("web-view");
    ASSERT_EQ(samples.size(), 3);
#ifndef FLUENT_QT_HAS_WEB_BRIDGE
    QWidget host;
    host.resize(840, 680);
    host.show();
    for (const auto& sample : samples) {
        SCOPED_TRACE(sample.id.toStdString());
        std::unique_ptr<QWidget> preview(sample.createPreview(&host));
        preview->show();
        auto* open = preview->findChild<Button*>("openWebView");
        ASSERT_NE(open, nullptr);
        open->click();
        QPointer<QTextBrowser> page = host.findChild<QTextBrowser*>("webDocument");
        ASSERT_TRUE(page);
        EXPECT_FALSE(page->viewport()->autoFillBackground());
        EXPECT_FALSE(page->openLinks());
        EXPECT_FALSE(page->openExternalLinks());
        auto* theme = host.findChild<Button*>("webTheme");
        auto* scale = host.findChild<fluent::basicinput::RadioButton*>("webZoom200");
        ASSERT_TRUE(theme && scale);
        auto* status = host.findChild<Label*>("webStatus");
        ASSERT_TRUE(status);
        ASSERT_TRUE(QTest::qWaitFor([&] { return status->isVisible() && status->height() > 0; }));
        const auto background = page->palette().color(QPalette::Base);
        theme->click();
        EXPECT_NE(page->palette().color(QPalette::Base), background);
        const auto original = QFontInfo(page->document()->defaultFont()).pixelSize();
        scale->click();
        EXPECT_GT(QFontInfo(page->document()->defaultFont()).pixelSize(), original);
        if (sample.id == "web-view-page") {
            const auto text = page->toPlainText();
            EXPECT_TRUE(text.contains("A day above the clouds"));
            EXPECT_FALSE(text.contains("addEventListener"));
            EXPECT_FALSE(text.contains("linearGradient"));
            const auto cursor = page->document()->find(QString(QChar::ObjectReplacementCharacter));
            ASSERT_FALSE(cursor.isNull());
            const auto image = cursor.charFormat().toImageFormat();
            const QSvgRenderer svg(fluent::gallery::WebViewSample::journalPart("cover").toUtf8());
            const auto size = svg.viewBoxF().size();
            ASSERT_FALSE(size.isEmpty());
            ASSERT_GT(image.width(), 0);
            EXPECT_NEAR(image.height(), image.width() * size.height() / size.width(), 1.0);
            EXPECT_TRUE(QTest::qWaitFor([&] { return page->verticalScrollBar()->maximum() > 0; }));
            page->anchorClicked(QUrl("#packing"));
            EXPECT_GT(page->verticalScrollBar()->value(), 0);
            page->anchorClicked(QUrl("#top"));
            EXPECT_LE(page->verticalScrollBar()->value(), 10);
            EXPECT_EQ(page->horizontalScrollBar()->maximum(), 0);
        } else if (sample.id == "web-view-preview") {
            EXPECT_TRUE(page->toPlainText().contains("Display settings"));
            EXPECT_TRUE(page->toPlainText().contains("Web zoom"));
            EXPECT_FALSE(page->toHtml().contains("#display"));
        } else {
            auto* add = host.findChild<Button*>("qtIncrement");
            auto* label = host.findChild<Label*>("qtCount");
            ASSERT_TRUE(add && label);
            add->click();
            EXPECT_TRUE(page->toPlainText().contains("Checks 1"));
            page->anchorClicked(QUrl("#increment"));
            EXPECT_EQ(label->text(), QStringLiteral("Qt · Checks 2"));
            EXPECT_TRUE(page->toPlainText().contains("Checks 2"));
            theme->click();
            EXPECT_TRUE(page->toPlainText().contains("Checks 2"));
            EXPECT_TRUE(status->text().contains("Displayed count 2"));
            page->anchorClicked(QUrl("#other"));
            EXPECT_EQ(label->text(), QStringLiteral("Qt · Checks 2"));
        }
        preview->hide();
        EXPECT_TRUE(QTest::qWaitFor([&] { return !page; }));
    }
#else
    using fluent::webbridge::WebView;
    for (const auto& sample : samples) {
        SCOPED_TRACE(sample.id.toStdString());
        // Opening a native preview from a scrolled card must not change how its owner is painted.
        QScrollArea page;
        page.resize(360, 200);
        auto* preview = sample.createPreview(nullptr);
        ASSERT_NE(preview, nullptr);
        preview->resize(300, 400);
        page.setWidget(preview);
        page.show();
        page.verticalScrollBar()->setValue(80);
        ASSERT_GT(page.verticalScrollBar()->value(), 0);
        auto* open = preview->findChild<Button*>("openWebView");
        ASSERT_NE(open, nullptr);
        auto* const viewportHandle = page.viewport()->windowHandle();
        auto* const buttonHandle = open->windowHandle();
        open->click();
        QPointer<WebView> view = preview->findChild<WebView*>();
        ASSERT_TRUE(view);
        ASSERT_TRUE(QTest::qWaitFor(
            [&] {
                return view && (view->status() == WebView::Status::Ready || view->status() == WebView::Status::Error);
            },
            20000));
        EXPECT_EQ(page.viewport()->windowHandle(), viewportHandle);
        EXPECT_EQ(open->windowHandle(), buttonHandle);
        auto* status = preview->findChild<Label*>("webStatus");
        auto* fallback = preview->findChild<Label*>("webFallback");
        ASSERT_TRUE(status && fallback);
        auto* add = preview->findChild<Button*>("qtIncrement");
        const bool interactive = sample.id == "web-view-controls";
        EXPECT_EQ(add != nullptr, interactive);
        if (QGuiApplication::platformName() == "cocoa")
            ASSERT_EQ(view->status(), WebView::Status::Ready) << view->lastError().toStdString();
        if (view->status() == WebView::Status::Error) {
            EXPECT_FALSE(view->isVisible());
            EXPECT_TRUE(fallback->isVisible());
            EXPECT_FALSE(view->lastError().isEmpty());
            EXPECT_TRUE(status->text().contains(view->lastError()));
            if (add)
                EXPECT_FALSE(add->isEnabled());
            else if (sample.id == "web-view-page")
                EXPECT_TRUE(fallback->text().contains("Fieldnotes"));
            else {
                EXPECT_TRUE(fallback->text().contains("Display settings"));
                EXPECT_TRUE(fallback->text().contains("Web zoom"));
                EXPECT_FALSE(fallback->text().contains("<"));
            }
        } else {
            EXPECT_FALSE(fallback->isVisible());
            EXPECT_TRUE(status->text().contains(view->backendName()));
            auto* theme = preview->findChild<Button*>("webTheme");
            ASSERT_NE(theme, nullptr);
            const bool journal = sample.id == "web-view-page";
            if (journal) {
                // Instrument only the test copy of the trusted fragment, never the copyable page.
                QFont hostFont = view->font();
                hostFont.setPixelSize(19);
                view->setFont(hostFont);
                const auto probe = QStringLiteral(R"html(<script>
window.addEventListener("fluentmessage", () => {
    const root = document.documentElement;
    const body = getComputedStyle(document.body);
    const inherited = getComputedStyle(root);
    const scroller = root.hasAttribute("data-scaled") ? document.body : document.scrollingElement;
    document.querySelector('a[href="#packing"]').click();
    const moved = scroller.scrollTop > 0;
    document.querySelector('a[href="#top"]').click();
    window.fluent.postMessage({
        font: body.fontSize, family: body.fontFamily === inherited.fontFamily,
        line: body.lineHeight === inherited.lineHeight, moved, top: scroller.scrollTop
    });
});
</script>)html");
                ASSERT_TRUE(view->setHtml(fluent::gallery::WebViewSample::journalPart("fluent") + probe));
                ASSERT_TRUE(QTest::qWaitFor([&] { return view && view->status() == WebView::Status::Ready; }, 20000));
            }
            const auto original = view->effectiveTheme();
            theme->click();
            EXPECT_NE(view->effectiveTheme(), original);
            EXPECT_EQ(fluent::FluentElement::currentTheme(), fluent::FluentElement::Light);
            for (int percent : {125, 150, 200, 100}) {
                auto* choice = preview->findChild<fluent::basicinput::RadioButton*>(QString("webZoom%1").arg(percent));
                ASSERT_NE(choice, nullptr);
                choice->click();
                EXPECT_EQ(view->zoomFactor(), percent / 100.0);
                if (journal) {
                    SCOPED_TRACE(percent);
                    QSignalSpy reply(view.data(), &WebView::messageReceived);
                    ASSERT_TRUE(view->postMessage({}));
                    ASSERT_TRUE(!reply.isEmpty() || reply.wait(5000));
                    const auto result = reply.first().at(0).toJsonObject();
                    EXPECT_EQ(result.value("font").toString(), "19px");
                    EXPECT_TRUE(result.value("family").toBool());
                    EXPECT_TRUE(result.value("line").toBool());
                    EXPECT_TRUE(result.value("moved").toBool());
                    EXPECT_NEAR(result.value("top").toDouble(-1), 0, 0.5);
                }
            }
            if (interactive) {
                ASSERT_TRUE(add && add->isEnabled());
                add->click();
                EXPECT_TRUE(QTest::qWaitFor([&] { return status->text().contains("Confirmed count 1"); }, 5000));
            } else if (sample.id == "web-view-preview") {
                EXPECT_FALSE(view->postMessage({{"count", 1}}));
            }
        }
        open->click();
        EXPECT_EQ(preview->findChildren<WebView*>().size(), 1);
        preview->hide();
        EXPECT_TRUE(QTest::qWaitFor([&] { return !view; }));
        page.verticalScrollBar()->setValue(0);
        EXPECT_EQ(page.viewport()->windowHandle(), viewportHandle);
        EXPECT_EQ(open->windowHandle(), buttonHandle);
    }
#endif
}

TEST_F(GalleryContentPagesTest, EntryGridExpandsCardsForWrappedDescriptions)
{
    GalleryEntryGrid grid;
    grid.resize(480, 100);
    grid.setEntries({{QStringLiteral("foundation-qmlplus"), QStringLiteral("QML+"),
        QStringLiteral("QML+ brings anchors, reactive property binding, and named "
                       "states to plain QWidget controls."),
        QString(), QString()}});
    grid.show();
    QApplication::processEvents();
    const int wideHeight = grid.sizeHint().height();

    grid.resize(240, 100);
    QApplication::processEvents();
    const int narrowHeight = grid.sizeHint().height();

    EXPECT_GT(narrowHeight, 86);
    EXPECT_GT(narrowHeight, wideHeight);
}

TEST_F(GalleryContentPagesTest, EntryGridExpandsOnlyRowsThatNeedWrappedDescriptions)
{
    const GalleryEntryGrid::Entry wrappedEntry{QStringLiteral("wrapped"), QStringLiteral("Wrapped"),
        QStringLiteral(
            "A deliberately long description that wraps across several "
            "lines in one card without stretching every later row in the "
            "catalog grid."),
        QString(), QString()};
    const GalleryEntryGrid::Entry compactEntry{QStringLiteral("compact"), QStringLiteral("Compact"), QString(),
        QString(), QString()};

    GalleryEntryGrid wrappedRow;
    wrappedRow.resize(1000, 100);
    wrappedRow.setEntries({wrappedEntry});
    const int wrappedRowHeight = wrappedRow.sizeHint().height();
    ASSERT_GT(wrappedRowHeight, 86);

    GalleryEntryGrid mixedRows;
    mixedRows.resize(1000, 100);
    mixedRows.setEntries({wrappedEntry, compactEntry, compactEntry, compactEntry, compactEntry});

    EXPECT_EQ(mixedRows.sizeHint().height(), wrappedRowHeight + 12 + 86);
    EXPECT_LT(mixedRows.sizeHint().height(), wrappedRowHeight * 2 + 12);
}

TEST_F(GalleryContentPagesTest, ComponentCardsUseBundledImagesOrCatalogGlyphs)
{
    const QString placeholder = QStringLiteral(":/app/assets/control_images/Placeholder.svg");

    for (const auto& category : galleryComponentCatalog()) {
        for (const auto& component : category.components) {
            const QString resource = galleryControlImageResource(component.title);
            if (resource.isEmpty()) {
                EXPECT_FALSE(component.iconGlyph.isEmpty()) << component.title.toStdString();
                continue;
            }
            EXPECT_NE(resource, placeholder) << component.title.toStdString();
            EXPECT_TRUE(QFile::exists(resource)) << resource.toStdString();
        }
    }
}

TEST_F(GalleryContentPagesTest, ControlImageAssetsMeetPixelContract)
{
    const QString placeholder = QStringLiteral(":/app/assets/control_images/Placeholder.svg");
    QSet<QString> expected{placeholder};
    for (const auto& category : galleryComponentCatalog()) {
        for (const auto& component : category.components) {
            const QString resource = galleryControlImageResource(component.title);
            ASSERT_FALSE(resource.isEmpty()) << component.title.toStdString();
            ASSERT_NE(resource, placeholder) << component.title.toStdString();
            expected.insert(resource);
        }
    }
    const QStringList foundationTopics{QStringLiteral("QML+"), QStringLiteral("Typography"), QStringLiteral("Color"),
        QStringLiteral("Iconography"), QStringLiteral("Geometry"), QStringLiteral("Spacing")};
    for (const QString& title : foundationTopics) {
        const QString resource = galleryControlImageResource(title);
        ASSERT_FALSE(resource.isEmpty()) << title.toStdString();
        ASSERT_NE(resource, placeholder) << title.toStdString();
        expected.insert(resource);
    }

    // Resources are shared by all build configurations, including disabled modules.
    // zh_CN: 各构建配置共享资源包，其中也包含当前未启用的可选模块。
#ifndef FLUENT_QT_HAS_SPATIAL
    expected.insert(QStringLiteral(":/app/assets/control_images/spatial/SpatialView.svg"));
    expected.insert(QStringLiteral(":/app/assets/control_images/spatial/SpatialItem.svg"));
#endif
#ifndef FLUENT_QT_HAS_CHART_TOOLS
    expected.insert(QStringLiteral(":/app/assets/control_images/chart-tools/ChartToolsSession.svg"));
    expected.insert(QStringLiteral(":/app/assets/control_images/chart-tools/ChartDataset.svg"));
#endif
#ifndef FLUENT_QT_HAS_QML_BRIDGE
    expected.insert(QStringLiteral(":/app/assets/control_images/qml-bridge/QmlView.svg"));
#endif

    QSet<QString> actual;
    QDirIterator resources(QStringLiteral(":/app/assets/control_images"), QStringList{QStringLiteral("*.svg")},
        QDir::Files, QDirIterator::Subdirectories);
    while (resources.hasNext())
        actual.insert(resources.next());

    EXPECT_EQ(actual, expected);
    for (const QString& resource : actual) {
        QSvgRenderer renderer(resource);
        ASSERT_TRUE(renderer.isValid()) << resource.toStdString();
        EXPECT_EQ(renderer.viewBox(), QRect(0, 0, 72, 72)) << resource.toStdString();
        const QImage image = fluent::gallery::galleryArtworkPixmap(resource, QSize(36, 36), 2).toImage();
        ASSERT_FALSE(image.isNull()) << resource.toStdString();
        EXPECT_EQ(image.size(), QSize(72, 72)) << resource.toStdString();
        EXPECT_TRUE(image.hasAlphaChannel()) << resource.toStdString();
        EXPECT_EQ(qAlpha(image.pixel(0, 0)), 0) << resource.toStdString();
        EXPECT_EQ(qAlpha(image.pixel(image.width() - 1, 0)), 0) << resource.toStdString();
        EXPECT_EQ(qAlpha(image.pixel(0, image.height() - 1)), 0) << resource.toStdString();
        EXPECT_EQ(qAlpha(image.pixel(image.width() - 1, image.height() - 1)), 0) << resource.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, ColorPickerArtworkRetainsLightCenterAndSaturatedRim)
{
    const QString resource = galleryControlImageResource(QStringLiteral("ColorPicker"));
    const QImage wheel = fluent::gallery::galleryArtworkPixmap(resource, QSize(36, 36), 2).toImage();
    ASSERT_EQ(wheel.size(), QSize(72, 72));
    const QColor center = wheel.pixelColor(36, 36);
    EXPECT_GT(center.lightness(), 220);
    EXPECT_LT(center.saturation(), 45);
    EXPECT_GT(wheel.pixelColor(60, 36).saturation(), 120);
}

TEST_F(GalleryContentPagesTest, SvgArtworkUsesDisplayResolutionAndReusesCachedPixels)
{
    const QString resource = galleryControlImageResource(QStringLiteral("Timeline"));
    QSvgRenderer renderer(resource);
    ASSERT_TRUE(renderer.isValid());
    QVector<QPixmap> renders;
    for (const qreal dpr : {1.0, 1.25, 2.0, 3.0}) {
        const QPixmap pixmap = fluent::gallery::galleryArtworkPixmap(resource, QSize(36, 36), dpr);
        ASSERT_FALSE(pixmap.isNull());
        EXPECT_EQ(pixmap.size(), QSize(qRound(36 * dpr), qRound(36 * dpr)));
        EXPECT_DOUBLE_EQ(pixmap.devicePixelRatioF(), dpr);
        EXPECT_EQ(fluent::gallery::galleryArtworkPixmap(resource, QSize(36, 36), dpr).cacheKey(), pixmap.cacheKey());

        QImage reference(pixmap.size(), QImage::Format_ARGB32_Premultiplied);
        reference.fill(Qt::transparent);
        QPainter painter(&reference);
        painter.setRenderHint(QPainter::Antialiasing);
        renderer.render(&painter, QRectF(QPointF(), reference.size()));
        painter.end();
        QImage actual = pixmap.toImage();
        actual.setDevicePixelRatio(1);
        EXPECT_EQ(actual, reference) << "DPR " << dpr;
        renders.append(pixmap);
    }
    for (const QPixmap& pixmap : renders) {
        EXPECT_EQ(fluent::gallery::galleryArtworkPixmap(resource, QSize(36, 36), pixmap.devicePixelRatioF()).cacheKey(),
            pixmap.cacheKey());
    }
    const QPixmap larger = fluent::gallery::galleryArtworkPixmap(resource, QSize(40, 40), 3);
    EXPECT_EQ(larger.size(), QSize(120, 120));
    EXPECT_NE(larger.cacheKey(), renders.constLast().cacheKey());
}

TEST_F(GalleryContentPagesTest, SvgArtworkPaintsTilesAndVirtualizedCardsAtThreeTimesScale)
{
    const QString resource = galleryControlImageResource(QStringLiteral("Timeline"));
    const QImage expected = fluent::gallery::galleryArtworkPixmap(resource, QSize(36, 36), 3).toImage();
    fluent::gallery::GalleryIconTile tile(QStringLiteral("Timeline"));
    GalleryEntryGrid grid;
    grid.resize(320, 86);
    grid.setEntries({{QStringLiteral("timeline"), QStringLiteral("Timeline"), {}, resource, {}}});
    for (QWidget* widget : {static_cast<QWidget*>(&tile), static_cast<QWidget*>(&grid)}) {
        QImage image(widget->size() * 3, QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(3);
        image.fill(Qt::transparent);
        widget->render(&image);
        const QPoint origin = widget == &tile ? QPoint(6, 6) : QPoint(54, 54);
        // Compare opaque interior pixels: the card surface fills transparent corners.
        // zh_CN: 比较不透明的内部像素；卡片表面会填充图标透明的边角。
        for (int y = 0; y < expected.height(); ++y) {
            for (int x = 0; x < expected.width(); ++x) {
                if (expected.pixelColor(x, y).alpha() == 255)
                    ASSERT_EQ(image.pixelColor(origin + QPoint(x, y)), expected.pixelColor(x, y));
            }
        }
    }
}

// Task 6.2: category routes build category overview pages with virtualized component grids.
TEST_F(GalleryContentPagesTest, CategoryRoutesCreateCategoryPages)
{
    GalleryWindow window;

    struct CategoryCase {
        QString routeId;
        QString seededComponentRouteId;
    };
    const QVector<CategoryCase> cases{{QStringLiteral("basic-input"), QStringLiteral("button")},
        {QStringLiteral("collections"), QStringLiteral("tree-view")},
        {QStringLiteral("navigation"), QStringLiteral("tab-view")}};

    for (const CategoryCase& categoryCase : cases) {
        ASSERT_TRUE(window.selectRoute(categoryCase.routeId)) << categoryCase.routeId.toStdString();
        auto* page = waitForCurrentPage<GalleryCategoryPage>(window);
        ASSERT_NE(page, nullptr) << categoryCase.routeId.toStdString();
        EXPECT_EQ(page->routeId(), categoryCase.routeId);
        EXPECT_TRUE(page->componentRouteIds().contains(categoryCase.seededComponentRouteId))
            << categoryCase.routeId.toStdString();

        auto* grid = page->findChild<GalleryEntryGrid*>();
        ASSERT_NE(grid, nullptr) << categoryCase.routeId.toStdString();
        EXPECT_EQ(grid->entryCount(), page->componentRouteIds().size()) << categoryCase.routeId.toStdString();
    }
}

// Task 6.3: component routes build component pages with expected ids and sample counts.
TEST_F(GalleryContentPagesTest, ComponentRoutesCreateComponentPages)
{
    GalleryWindow window;

    struct ComponentCase {
        QString routeId;
        QString title;
        int minimumSampleCount;
    };
    const QVector<ComponentCase> cases{{QStringLiteral("button"), QStringLiteral("Button"), 4},
        {QStringLiteral("compound-button"), QStringLiteral("CompoundButton"), 2},
        {QStringLiteral("accordion"), QStringLiteral("Accordion"), 2},
        {QStringLiteral("card"), QStringLiteral("Card"), 2}, {QStringLiteral("divider"), QStringLiteral("Divider"), 2},
        {QStringLiteral("expander"), QStringLiteral("Expander"), 2},
        {QStringLiteral("font-icon"), QStringLiteral("FontIcon"), 3},
        {QStringLiteral("avatar"), QStringLiteral("Avatar"), 2},
        {QStringLiteral("info-badge"), QStringLiteral("InfoBadge"), 4},
        {QStringLiteral("toast"), QStringLiteral("Toast"), 5},
        {QStringLiteral("tree-view"), QStringLiteral("TreeView"), 1},
        {QStringLiteral("tab-view"), QStringLiteral("TabView"), 1}};

    for (const ComponentCase& componentCase : cases) {
        ASSERT_TRUE(window.selectRoute(componentCase.routeId)) << componentCase.routeId.toStdString();
        auto* page = waitForCurrentPage<GalleryComponentPage>(window);
        ASSERT_NE(page, nullptr) << componentCase.routeId.toStdString();
        EXPECT_EQ(page->routeId(), componentCase.routeId);
        EXPECT_EQ(page->title(), componentCase.title);
        EXPECT_FALSE(page->overviewText().isEmpty()) << componentCase.routeId.toStdString();
        ASSERT_NE(page->referenceCard(), nullptr) << componentCase.routeId.toStdString();
        EXPECT_TRUE(page->referenceCard()->reference().isValid());
        EXPECT_GE(page->sampleCount(), componentCase.minimumSampleCount) << componentCase.routeId.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, DeferredComponentConstructionKeepsCompleteSampleContracts)
{
    GalleryNavigationViewModel model;
    for (const QString& routeId : {QStringLiteral("button"), QStringLiteral("spatial-view")}) {
        const auto* entry = fluent::gallery::galleryContentEntry(routeId);
        if (!entry)
            continue; // Spatial is an opt-in build target.
        const auto samples = fluent::gallery::gallerySamplesForRoute(routeId);
        GalleryComponentPage page(*entry, model, GalleryComponentPageOptions{false, true});
        page.resize(900, 700);
        EXPECT_EQ(page.sampleCount(), 0);
        EXPECT_TRUE(page.isHidden());
        for (int index = 0; index < samples.size(); ++index) {
            ASSERT_TRUE(page.hasPendingSamples());
            page.buildNextSample();
            QApplication::processEvents();
            ASSERT_EQ(page.sampleCount(), index + 1);
            auto* card = page.sampleCards().at(index);
            EXPECT_EQ(card->sampleId(), samples.at(index).id);
            ASSERT_NE(card->previewWidget(), nullptr);
            EXPECT_FALSE(card->previewWidget()->isVisible());
            if (card->codeBlock()) {
                EXPECT_EQ(card->codeBlock()->cppCode(), samples.at(index).codeSnippet);
                EXPECT_EQ(card->codeBlock()->code(),
                    samples.at(index).usageSnippet.isEmpty()
                        ? samples.at(index).codeSnippet
                        : samples.at(index).usageSnippet);
            }
        }
        EXPECT_FALSE(page.hasPendingSamples());
        page.buildNextSample();
        EXPECT_EQ(page.sampleCount(), samples.size());
        EXPECT_FALSE(page.grab(QRect(0, 0, 1, 1)).isNull());
        EXPECT_TRUE(page.isHidden());
    }
}

TEST_F(GalleryContentPagesTest, ExtractedComponentsHaveDedicatedLiveSamples)
{
    struct SampleCase {
        QString routeId;
        QString sampleId;
    };
    const QVector<SampleCase> cases{
        {QStringLiteral("accordion"), QStringLiteral("accordion-single-expansion")},
        {QStringLiteral("avatar"), QStringLiteral("avatar-image-presence")},
        {QStringLiteral("card"), QStringLiteral("card-surface-appearances")},
        {QStringLiteral("compound-button"), QStringLiteral("compound-button-content")},
        {QStringLiteral("divider"), QStringLiteral("divider-vertical-orientation")},
        {QStringLiteral("expander"), QStringLiteral("expander-state-signal")},
        {QStringLiteral("font-icon"), QStringLiteral("font-icon-optical-sizes")},
        {QStringLiteral("info-badge"), QStringLiteral("info-badge-accessibility")},
        {QStringLiteral("toast"), QStringLiteral("toast-action-lifecycle")},
        {QStringLiteral("toast"), QStringLiteral("toast-update-key")},
    };

    for (const SampleCase& sampleCase : cases) {
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(sampleCase.routeId, sampleCase.sampleId, &sample))
            << sampleCase.routeId.toStdString();
        ASSERT_TRUE(static_cast<bool>(sample.createPreview));
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        ASSERT_NE(preview, nullptr);
        EXPECT_FALSE(sample.codeSnippet.isEmpty());
    }

    fluent::gallery::GallerySample expanderSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("expander"), QStringLiteral("expander-state-signal"), &expanderSample));
    std::unique_ptr<QWidget> expanderPreview(expanderSample.createPreview(nullptr));
    auto* expander = expanderPreview->findChild<fluent::layout::Expander*>();
    auto* stateLabel = expanderPreview->findChild<fluent::textfields::Label*>(
        QStringLiteral("galleryExpanderStateLabel"));
    ASSERT_NE(expander, nullptr);
    ASSERT_NE(stateLabel, nullptr);
    expander->setExpandedAnimated(true, false);
    EXPECT_EQ(stateLabel->text(), QStringLiteral("Expanded"));

    fluent::gallery::GallerySample accordionSample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("accordion"), QStringLiteral("accordion-single-expansion"), &accordionSample));
    std::unique_ptr<QWidget> accordionPreview(accordionSample.createPreview(nullptr));
    auto* accordion = accordionPreview->findChild<fluent::layout::Accordion*>();
    ASSERT_NE(accordion, nullptr);
    ASSERT_EQ(accordion->count(), 3);
    accordion->itemAt(1)->setExpandedAnimated(true, false);
    EXPECT_FALSE(accordion->itemAt(0)->isExpanded());
    EXPECT_TRUE(accordion->itemAt(1)->isExpanded());

    fluent::gallery::GallerySample avatarSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("avatar"), QStringLiteral("avatar-image-presence"), &avatarSample));
    std::unique_ptr<QWidget> avatarPreview(avatarSample.createPreview(nullptr));
    auto* avatar = avatarPreview->findChild<fluent::status_info::Avatar*>();
    ASSERT_NE(avatar, nullptr);
    EXPECT_NE(avatar->presence(), fluent::status_info::Avatar::PresenceStatus::None);

    fluent::gallery::GallerySample compoundSample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("compound-button"), QStringLiteral("compound-button-content"), &compoundSample));
    std::unique_ptr<QWidget> compoundPreview(compoundSample.createPreview(nullptr));
    auto* compoundButton = compoundPreview->findChild<fluent::basicinput::CompoundButton*>();
    ASSERT_NE(compoundButton, nullptr);
    EXPECT_FALSE(compoundButton->secondaryText().isEmpty());
}

TEST_F(GalleryContentPagesTest, MultiSelectStatusWrapsCompleteSelection)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("multi-select-combobox"),
        QStringLiteral("multi-select-combobox-selection"), &sample));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("status->setWordWrap(true)")));

    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    ASSERT_NE(preview, nullptr);
    auto* box = preview->findChild<MultiSelectComboBox*>();
    ASSERT_NE(box, nullptr);

    fluent::textfields::Label* status = nullptr;
    for (auto* label : preview->findChildren<fluent::textfields::Label*>()) {
        if (label->text().startsWith(QStringLiteral("Selected:"))) {
            status = label;
            break;
        }
    }
    ASSERT_NE(status, nullptr);

    box->selectAll();
    QApplication::processEvents();
    EXPECT_EQ(status->text(), QStringLiteral("Selected: Design, Engineering, Research, Support"));
    EXPECT_TRUE(status->wordWrap());
    EXPECT_EQ(status->width(), box->width());
    EXPECT_GT(status->heightForWidth(status->width()), status->fontMetrics().height());
}

TEST_F(GalleryContentPagesTest, SplashPreviewScalesAndReplaysTheStartupSequence)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("splash-screen"), QStringLiteral("splash-screen-startup"), &sample));
    GallerySampleCard card(sample);
    card.resize(800, card.sizeHint().height());
    card.show();
    QApplication::processEvents();
    auto* splash = card.findChild<fluent::status_info::SplashScreen*>();
    auto* replay = card.findChild<Button*>(QStringLiteral("replaySplashButton"));
    auto* loading = card.findChild<QVariantAnimation*>(QStringLiteral("sampleSplashLoading"));
    auto* surface = card.findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
    ASSERT_NE(splash, nullptr);
    ASSERT_NE(replay, nullptr);
    ASSERT_NE(loading, nullptr);
    ASSERT_NE(surface, nullptr);
    // Isolated previews cannot rely on QApplication::windowIcon being configured.
    EXPECT_FALSE(splash->icon().isNull());
    EXPECT_EQ(splash->presentation(), fluent::status_info::SplashScreen::Presentation::Branded);
    EXPECT_EQ(splash->title(), QStringLiteral("FluentQt"));
    EXPECT_EQ(splash->transitionTarget(), card.findChild<QWidget*>(QStringLiteral("splashDestinationIcon")));
    EXPECT_TRUE(splash->isIndeterminate());
    for (int width : {800, 480}) {
        card.resize(width, card.height());
        QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QApplication::processEvents();
        QApplication::processEvents();
        EXPECT_TRUE(isContainedIn(splash, surface, 1));
        EXPECT_GE(splash->width(), surface->width() - 42);
    }
    replay->click();
    ASSERT_EQ(loading->state(), QAbstractAnimation::Running);
    loading->setCurrentTime(1800);
    EXPECT_FALSE(splash->isIndeterminate());
    EXPECT_GT(splash->progress(), 0);
    EXPECT_LT(splash->progress(), 100);
    loading->setCurrentTime(loading->duration());
    ASSERT_TRUE(QTest::qWaitFor([&] { return !splash->isVisible(); }, 2000));
    replay->click();
    EXPECT_TRUE(splash->isVisible());
    EXPECT_TRUE(splash->isIndeterminate());
    // Replaying during the fade cancels that fade instead of hiding the new run.
    loading->setCurrentTime(loading->duration());
    replay->click();
    EXPECT_TRUE(splash->isVisible());
    EXPECT_TRUE(splash->isIndeterminate());
    EXPECT_EQ(loading->state(), QAbstractAnimation::Running);
    auto* presentation = card.findChild<ComboBox*>(QStringLiteral("splashPresentation"));
    ASSERT_NE(presentation, nullptr);
    presentation->setCurrentIndex(1);
    EXPECT_EQ(splash->presentation(), fluent::status_info::SplashScreen::Presentation::Simple);
    EXPECT_TRUE(splash->isVisible());
    presentation->setCurrentIndex(0);
    EXPECT_EQ(splash->presentation(), fluent::status_info::SplashScreen::Presentation::Branded);
    EXPECT_TRUE(splash->isVisible());
}

TEST_F(GalleryContentPagesTest, NarrowCardsKeepNavigationPreviewsInsideTheirSurface)
{
    struct SampleCase {
        QString routeId;
        QString sampleId;
        QString childObjectName;
    };
    const QVector<SampleCase> cases{
        {QStringLiteral("navigation-view"), QStringLiteral("navigation-view-display-modes"),
            QStringLiteral("navigationViewDisplayModesPreview")},
        {QStringLiteral("tab-view"), QStringLiteral("tab-view-hosted-pages"),
            QStringLiteral("tabViewHostedPagesSurface")},
    };

    for (const SampleCase& sampleCase : cases) {
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(sampleCase.routeId, sampleCase.sampleId, &sample));
        GallerySampleCard card(sample);
        card.resize(600, card.sizeHint().height());
        card.show();
        QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QApplication::processEvents();
        QApplication::processEvents();

        auto* previewSurface = card.findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
        auto* responsiveChild = card.findChild<QWidget*>(sampleCase.childObjectName);
        ASSERT_NE(previewSurface, nullptr) << sampleCase.sampleId.toStdString();
        ASSERT_NE(responsiveChild, nullptr) << sampleCase.sampleId.toStdString();
        EXPECT_TRUE(isContainedIn(responsiveChild, previewSurface, 1)) << sampleCase.sampleId.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, CoachMarkSampleReleasesOverlayWhenCardIsDestroyed)
{
    using fluent::dialogs_flyouts::CoachMark;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("coach-mark"), QStringLiteral("coach-mark-targeted-glide"), &sample));

    for (const bool closeBeforeDestroy : {false, true}) {
        SCOPED_TRACE(closeBeforeDestroy ? "closed overlay" : "open overlay");
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto card = std::make_unique<GallerySampleCard>(sample, &window);
        layout->addWidget(card.get());
        window.resize(800, 500);
        window.show();
        QApplication::processEvents();

        auto* open = card->findChild<Button*>(QStringLiteral("galleryCoachMarkBottom"));
        ASSERT_NE(open, nullptr);
        QTest::mouseClick(open, Qt::LeftButton);
        QPointer<CoachMark> coach = window.findChild<CoachMark*>();
        ASSERT_NE(coach, nullptr);
        ASSERT_TRUE(coach->isOpen());
        EXPECT_EQ(coach->parentWidget(), &window);

        auto* dismiss = coach->findChild<Button*>(QStringLiteral("galleryCoachMarkDismiss"));
        ASSERT_NE(dismiss, nullptr);
        EXPECT_EQ(dismiss->accessibleName(), QStringLiteral("Close"));

        auto* close = coach->findChild<Button*>(QStringLiteral("galleryCoachMarkClose"));
        ASSERT_NE(close, nullptr);
        QTest::mouseClick(close, Qt::LeftButton);
        ASSERT_FALSE(coach->isOpen());
        ASSERT_TRUE(QTest::qWaitFor([coach]() { return coach && !coach->isVisible(); }, 1000));
        QTest::mouseClick(open, Qt::LeftButton);
        ASSERT_TRUE(coach->isOpen());
        EXPECT_EQ(window.findChildren<CoachMark*>().size(), 1);
        EXPECT_EQ(window.findChild<CoachMark*>(), coach.data());

        if (closeBeforeDestroy) {
            QTest::mouseClick(close, Qt::LeftButton);
            ASSERT_FALSE(coach->isOpen());
            ASSERT_TRUE(QTest::qWaitFor([coach]() { return coach && !coach->isVisible(); }, 1000));
        }

        card.reset();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        EXPECT_TRUE(coach.isNull()) << "A removed Gallery card must not retain its overlay in the window";
        EXPECT_TRUE(window.findChildren<CoachMark*>().isEmpty());
    }
}

TEST_F(GalleryContentPagesTest, ListSamplesStartOnCompleteRows)
{
    for (const QString& sampleId : {QStringLiteral("list-view-basic"), QStringLiteral("list-view-multi-select")}) {
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(QStringLiteral("list-view"), sampleId, &sample));
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        ASSERT_NE(preview, nullptr);
        auto* listView = qobject_cast<fluent::collections::ListView*>(preview.get());
        if (!listView) {
            listView = preview->findChild<fluent::collections::ListView*>();
        }
        ASSERT_NE(listView, nullptr) << sampleId.toStdString();
        ASSERT_NE(listView->model(), nullptr);
        EXPECT_FALSE(listView->accessibleName().isEmpty()) << sampleId.toStdString();

        listView->show();
        QApplication::processEvents();
        const QRect viewportRect = listView->viewport()->rect();
        int visibleRows = 0;
        for (int row = 0; row < listView->model()->rowCount(); ++row) {
            const QRect rowRect = static_cast<QAbstractItemView*>(listView)->visualRect(
                listView->model()->index(row, 0));
            if (!viewportRect.intersects(rowRect))
                continue;
            ++visibleRows;
            EXPECT_TRUE(viewportRect.contains(rowRect)) << sampleId.toStdString() << " row=" << row;
        }
        EXPECT_EQ(visibleRows, 5) << sampleId.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, ChangedSampleSnippetsMatchPreviewSemantics)
{
    struct SnippetCase {
        QString routeId;
        QString sampleId;
        QStringList required;
        QStringList forbidden;
    };
    const QVector<SnippetCase> cases{
        {QStringLiteral("list-view"), QStringLiteral("list-view-basic"),
            {QStringLiteral("setBackgroundVisible(false)"), QStringLiteral("setBorderVisible(false)"),
                QStringLiteral("fluentPreserveParentSurface"), QStringLiteral("setFixedSize(320, 234)"),
                QStringLiteral("setIconSize(QSize(28, 28))"), QStringLiteral("setAccessibleName(\"Contacts\")"),
                QStringLiteral("accentPalette().at("), QStringLiteral("setSelectedIndex(0)")},
            {QStringLiteral("initialsAvatar(contact)")}},
        {QStringLiteral("list-view"), QStringLiteral("list-view-multi-select"),
            {QStringLiteral("setBackgroundVisible(false)"), QStringLiteral("setBorderVisible(false)"),
                QStringLiteral("fluentPreserveParentSurface"), QStringLiteral("setFixedSize(320, 234)"),
                QStringLiteral("setHeaderText(\"Filters\")"), QStringLiteral("setIconSize(QSize(24, 24))"),
                QStringLiteral("setSelectionMode("), QStringLiteral("selectionModel()->select("),
                QStringLiteral("{\"Archived\", Typography::Icons::Folder}")},
            {}},
        {QStringLiteral("navigation-view"), QStringLiteral("navigation-view-chrome-slots"),
            {QStringLiteral("setMinimumWidth(440)"), QStringLiteral("setMaximumWidth(620)"),
                QStringLiteral("setFixedHeight(340)"), QStringLiteral("QSizePolicy::Expanding, QSizePolicy::Fixed")},
            {}},
        {QStringLiteral("navigation-view"), QStringLiteral("navigation-view-display-modes"),
            {QStringLiteral("setMinimumWidth(440)"), QStringLiteral("setMaximumWidth(620)"),
                QStringLiteral("setFixedHeight(340)"), QStringLiteral("setTopBarHeight(48)")},
            {}},
        {QStringLiteral("navigation-view"), QStringLiteral("navigation-view-content-host"),
            {QStringLiteral("setMinimumWidth(440)"), QStringLiteral("setMaximumWidth(620)"),
                QStringLiteral("setFixedHeight(320)"), QStringLiteral("setAnimationEnabled(true)")},
            {}},
        {QStringLiteral("tab-view"), QStringLiteral("tab-view-hosted-pages"),
            {QStringLiteral("auto* surface = new QWidget(this)"), QStringLiteral("surface->setMinimumWidth(360)"),
                QStringLiteral("surface->setMaximumWidth(560)"), QStringLiteral("tabs->setFixedHeight(40)"),
                QStringLiteral("host->setFixedHeight(146)"), QStringLiteral("host->setCurrentIndex(index, 0, true)"),
                QStringLiteral("layout->addWidget(host)")},
            {QStringLiteral("setCloseButtonOverlayMode")}},
        {QStringLiteral("teaching-tip"), QStringLiteral("teaching-tip-placement-tail"),
            {QStringLiteral("new Button(\"Top\", this)"), QStringLiteral("new Button(\"RightTop\", this)"),
                QStringLiteral("new Button(\"Auto\", this)"),
                QStringLiteral("setAccessibleName(\"Show TeachingTip tail\")"),
                QStringLiteral("name + \" placement tip\""), QStringLiteral("setLightDismissEnabled(true)"),
                QStringLiteral("showTip(automatic, TeachingTip::Auto)")},
            {QStringLiteral("setAccessibleName(\"Placement preview\")")}},
    };

    for (const SnippetCase& sampleCase : cases) {
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(sampleCase.routeId, sampleCase.sampleId, &sample));
        for (const QString& fragment : sampleCase.required) {
            EXPECT_TRUE(sample.codeSnippet.contains(fragment))
                << sampleCase.sampleId.toStdString() << " missing: " << fragment.toStdString();
        }
        for (const QString& fragment : sampleCase.forbidden) {
            EXPECT_FALSE(sample.codeSnippet.contains(fragment))
                << sampleCase.sampleId.toStdString() << " keeps redundant: " << fragment.toStdString();
        }
    }

    struct ListPreviewCase {
        QString sampleId;
        QString header;
        QString accessibleName;
        QSize iconSize;
        int selectedRows;
    };
    for (const ListPreviewCase& listCase :
        {ListPreviewCase{QStringLiteral("list-view-basic"), QStringLiteral("Contacts"), QStringLiteral("Contacts"),
             QSize(28, 28), 1},
            ListPreviewCase{QStringLiteral("list-view-multi-select"), QStringLiteral("Filters"),
                QStringLiteral("Message filters"), QSize(24, 24), 2}}) {
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(QStringLiteral("list-view"), listCase.sampleId, &sample));
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        auto* listView = qobject_cast<fluent::collections::ListView*>(preview.get());
        if (!listView)
            listView = preview->findChild<fluent::collections::ListView*>();
        ASSERT_NE(listView, nullptr);
        EXPECT_EQ(listView->minimumSize(), QSize(320, 234));
        EXPECT_EQ(listView->maximumSize(), QSize(320, 234));
        EXPECT_EQ(listView->headerText(), listCase.header);
        EXPECT_EQ(listView->accessibleName(), listCase.accessibleName);
        EXPECT_EQ(listView->iconSize(), listCase.iconSize);
        EXPECT_FALSE(listView->isBackgroundVisible());
        EXPECT_FALSE(listView->isBorderVisible());
        EXPECT_TRUE(listView->property("fluentPreserveParentSurface").toBool());
        ASSERT_NE(listView->viewport(), nullptr);
        EXPECT_TRUE(listView->viewport()->property("fluentPreserveParentSurface").toBool());
        EXPECT_EQ(listView->selectionModel()->selectedRows().size(), listCase.selectedRows);
    }

    for (const auto& navigationCase :
        {std::make_tuple(QStringLiteral("navigation-view-chrome-slots"),
             QStringLiteral("navigationViewChromeSlotsPreview"), 340),
            std::make_tuple(QStringLiteral("navigation-view-display-modes"),
                QStringLiteral("navigationViewDisplayModesPreview"), 340),
            std::make_tuple(QStringLiteral("navigation-view-nested-menu"),
                QStringLiteral("navigationViewNestedMenuPreview"), 232),
            std::make_tuple(QStringLiteral("navigation-view-content-host"),
                QStringLiteral("navigationViewContentHostPreview"), 320)}) {
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(QStringLiteral("navigation-view"), std::get<0>(navigationCase), &sample));
        std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
        auto* navigation = preview->findChild<QWidget*>(std::get<1>(navigationCase));
        ASSERT_NE(navigation, nullptr);
        EXPECT_EQ(navigation->minimumWidth(), 440);
        EXPECT_EQ(navigation->maximumWidth(), 620);
        EXPECT_EQ(navigation->minimumHeight(), std::get<2>(navigationCase));
        EXPECT_EQ(navigation->maximumHeight(), std::get<2>(navigationCase));
        EXPECT_EQ(navigation->sizePolicy().horizontalPolicy(), QSizePolicy::Expanding);
        EXPECT_EQ(navigation->sizePolicy().verticalPolicy(), QSizePolicy::Fixed);
    }

    fluent::gallery::GallerySample tabSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tab-view"), QStringLiteral("tab-view-hosted-pages"), &tabSample));
    std::unique_ptr<QWidget> tabPreview(tabSample.createPreview(nullptr));
    auto* tabSurface = tabPreview->findChild<QWidget*>(QStringLiteral("tabViewHostedPagesSurface"));
    auto* tabStrip = tabPreview->findChild<QWidget*>(QStringLiteral("tabViewHostedPagesTabs"));
    auto* tabHost = tabPreview->findChild<QWidget*>(QStringLiteral("tabViewHostedPagesHost"));
    ASSERT_NE(tabSurface, nullptr);
    ASSERT_NE(tabStrip, nullptr);
    ASSERT_NE(tabHost, nullptr);
    EXPECT_EQ(tabSurface->minimumWidth(), 360);
    EXPECT_EQ(tabSurface->maximumWidth(), 560);
    EXPECT_EQ(tabSurface->minimumHeight(), 186);
    EXPECT_EQ(tabSurface->maximumHeight(), 186);
    EXPECT_EQ(tabStrip->minimumHeight(), 40);
    EXPECT_EQ(tabStrip->maximumHeight(), 40);
    EXPECT_EQ(tabHost->minimumHeight(), 146);
    EXPECT_EQ(tabHost->maximumHeight(), 146);
}

TEST_F(GalleryContentPagesTest, InteractiveSampleRootsHaveAccessibleNames)
{
    fluent::gallery::GallerySample sliderSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("slider"), QStringLiteral("slider-live-value"), &sliderSample));
    std::unique_ptr<QWidget> sliderPreview(sliderSample.createPreview(nullptr));
    auto* slider = sliderPreview->findChild<fluent::basicinput::Slider*>();
    ASSERT_NE(slider, nullptr);
    EXPECT_EQ(slider->accessibleName(), QStringLiteral("Value"));

    fluent::gallery::GallerySample multiSelectSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("multi-select-combobox"),
        QStringLiteral("multi-select-combobox-selection"), &multiSelectSample));
    std::unique_ptr<QWidget> multiSelectPreview(multiSelectSample.createPreview(nullptr));
    auto* multiSelect = multiSelectPreview->findChild<MultiSelectComboBox*>();
    ASSERT_NE(multiSelect, nullptr);
    EXPECT_EQ(multiSelect->accessibleName(), QStringLiteral("Teams"));

    fluent::gallery::GallerySample treeSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-checkboxes"), &treeSample));
    std::unique_ptr<QWidget> treePreview(treeSample.createPreview(nullptr));
    auto* tree = qobject_cast<TreeView*>(treePreview.get());
    if (!tree)
        tree = treePreview->findChild<TreeView*>();
    ASSERT_NE(tree, nullptr);
    EXPECT_EQ(tree->accessibleName(), QStringLiteral("Sync settings"));

    fluent::gallery::GallerySample motionSample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-indicator-motion"), &motionSample));
    std::unique_ptr<QWidget> motionPreview(motionSample.createPreview(nullptr));
    auto* motionTree = motionPreview->findChild<TreeView*>();
    ASSERT_NE(motionTree, nullptr);
    EXPECT_EQ(motionTree->accessibleName(), QStringLiteral("Folders and documents"));

    fluent::gallery::GallerySample downloadsSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("list-view"), QStringLiteral("list-view-placeholder"), &downloadsSample));
    std::unique_ptr<QWidget> downloads(downloadsSample.createPreview(nullptr));
    EXPECT_EQ(downloads->accessibleName(), QStringLiteral("Downloads"));

    fluent::gallery::GallerySample teachingTipSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("teaching-tip"), QStringLiteral("teaching-tip-placement-tail"),
        &teachingTipSample));
    std::unique_ptr<QWidget> teachingTipPreview(teachingTipSample.createPreview(nullptr));
    auto* tail = teachingTipPreview->findChild<fluent::basicinput::ToggleSwitch*>(
        QStringLiteral("teachingTipTailToggle"));
    ASSERT_NE(tail, nullptr);
    EXPECT_EQ(tail->accessibleName(), QStringLiteral("Show TeachingTip tail"));
    EXPECT_GE(tail->minimumSizeHint().height(), Spacing::ControlHeight::Small);
}

TEST_F(GalleryContentPagesTest, NotificationLifecycleSamplesMatchPreviewBehavior)
{
    fluent::gallery::GallerySample badgeSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("info-badge"), QStringLiteral("info-badge-accessibility"), &badgeSample));
    EXPECT_TRUE(badgeSample.codeSnippet.contains(QStringLiteral("setAccessibleName")));
    EXPECT_TRUE(badgeSample.codeSnippet.contains(QStringLiteral("setVisible")));

    std::unique_ptr<QWidget> badgePreview(badgeSample.createPreview(nullptr));
    auto* badge = badgePreview->findChild<fluent::status_info::InfoBadge*>(
        QStringLiteral("galleryInfoBadgeAccessibleValue"));
    auto* increment = badgePreview->findChild<fluent::basicinput::Button*>(
        QStringLiteral("galleryInfoBadgeAccessibleIncrement"));
    auto* toggle = badgePreview->findChild<fluent::basicinput::Button*>(
        QStringLiteral("galleryInfoBadgeAccessibleToggle"));
    auto* badgeStatus = badgePreview->findChild<fluent::textfields::Label*>(
        QStringLiteral("galleryInfoBadgeAccessibleStatus"));
    ASSERT_NE(badge, nullptr);
    ASSERT_NE(increment, nullptr);
    ASSERT_NE(toggle, nullptr);
    ASSERT_NE(badgeStatus, nullptr);
    EXPECT_EQ(badge->value(), 3);
    increment->click();
    EXPECT_EQ(badge->value(), 4);
    EXPECT_EQ(badgeStatus->text(), QStringLiteral("Unread value: 4"));
    toggle->click();
    EXPECT_TRUE(badge->isHidden());
    EXPECT_EQ(badgeStatus->text(), QStringLiteral("Badge hidden"));

    fluent::gallery::GallerySample updateSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("toast"), QStringLiteral("toast-update-key"), &updateSample));
    EXPECT_TRUE(updateSample.codeSnippet.contains(QStringLiteral("showOrUpdateToast")));
    EXPECT_TRUE(updateSample.codeSnippet.contains(QStringLiteral("\"upload\"")));

    std::unique_ptr<QWidget> toastPreview(updateSample.createPreview(nullptr));
    auto* advance = toastPreview->findChild<fluent::basicinput::Button*>(QStringLiteral("galleryToastUpdateTrigger"));
    auto* toastStatus = toastPreview->findChild<fluent::textfields::Label*>(QStringLiteral("galleryToastUpdateStatus"));
    ASSERT_NE(advance, nullptr);
    ASSERT_NE(toastStatus, nullptr);

    advance->click();
    auto* firstToast = toastPreview->findChild<fluent::status_info::Toast*>();
    ASSERT_NE(firstToast, nullptr);
    EXPECT_EQ(firstToast->updateKey(), QStringLiteral("upload"));
    EXPECT_EQ(firstToast->message(), QStringLiteral("Uploading: 25%"));

    advance->click();
    auto* updatedToast = toastPreview->findChild<fluent::status_info::Toast*>();
    EXPECT_EQ(updatedToast, firstToast);
    EXPECT_EQ(updatedToast->message(), QStringLiteral("Uploading: 50%"));
    EXPECT_EQ(toastStatus->text(), QStringLiteral("Progress: 50%"));

    int openToastCount = 0;
    for (auto* toast : toastPreview->findChildren<fluent::status_info::Toast*>()) {
        if (toast->isOpen())
            ++openToastCount;
    }
    EXPECT_EQ(openToastCount, 1);
    updatedToast->setAnimationEnabled(false);
    updatedToast->dismiss();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

TEST_F(GalleryContentPagesTest, LongComboBoxSampleComparesPopupPlacementWithoutChangingSelection)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("combobox"), QStringLiteral("combobox-many-items"), &sample));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("&ComboBox::setPopupAlignedToSelection")));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    ASSERT_NE(preview, nullptr);
    auto* box = preview->findChild<ComboBox*>();
    auto* align = preview->findChild<fluent::basicinput::CheckBox*>();
    ASSERT_NE(box, nullptr);
    ASSERT_NE(align, nullptr);
    EXPECT_TRUE(align->isChecked());
    EXPECT_TRUE(box->isPopupAlignedToSelection());
    align->click();
    EXPECT_FALSE(box->isPopupAlignedToSelection());
    EXPECT_EQ(box->currentIndex(), 5);
}

TEST_F(GalleryContentPagesTest, EditableComboBoxSampleMakesCustomValueContractVisible)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("combobox"), QStringLiteral("combobox-editable"), &sample));
    EXPECT_TRUE(sample.description.contains(QStringLiteral("refine the value")));
    for (const QString& sourceFragment : {QStringLiteral("setEditable(true)"),
             QStringLiteral("setInsertPolicy(QComboBox::NoInsert)"), QStringLiteral("QComboBox::editTextChanged"),
             QStringLiteral("findText("), QStringLiteral("Suggested"), QStringLiteral("Custom")}) {
        EXPECT_TRUE(sample.codeSnippet.contains(sourceFragment)) << sourceFragment.toStdString();
    }

    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    ASSERT_NE(preview, nullptr);
    auto* comboBox = preview->findChild<ComboBox*>(QStringLiteral("galleryEditableComboBox"));
    auto* status = preview->findChild<fluent::textfields::Label*>(QStringLiteral("galleryEditableComboBoxStatus"));
    ASSERT_NE(comboBox, nullptr);
    ASSERT_NE(status, nullptr);
    EXPECT_TRUE(comboBox->isEditable());
    preview->resize(764, preview->sizeHint().height());
    preview->show();
    QApplication::processEvents();
    EXPECT_EQ(comboBox->width(), 370);
    EXPECT_EQ(status->width(), 370);
    EXPECT_EQ(comboBox->insertPolicy(), QComboBox::NoInsert);
    EXPECT_EQ(status->text(), QStringLiteral("Suggested value: 12"));

    const int originalCount = comboBox->count();
    comboBox->setEditText(QStringLiteral("13.5"));
    EXPECT_EQ(comboBox->currentText(), QStringLiteral("13.5"));
    EXPECT_EQ(comboBox->count(), originalCount);
    EXPECT_EQ(comboBox->findText(QStringLiteral("13.5"), Qt::MatchFixedString | Qt::MatchCaseSensitive), -1);
    EXPECT_EQ(status->text(), QStringLiteral("Custom value: 13.5"));

    comboBox->setEditText(QStringLiteral("14"));
    EXPECT_EQ(status->text(), QStringLiteral("Suggested value: 14"));
}

// Task 6.4: sample cards host a live preview widget and expose code snippets where defined.
TEST_F(GalleryContentPagesTest, SampleCardsHostLivePreviewAndCode)
{
    GalleryWindow window;
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    ASSERT_GE(page->sampleCount(), 4);

    for (GallerySampleCard* card : page->sampleCards()) {
        ASSERT_NE(card, nullptr);
        EXPECT_NE(card->previewWidget(), nullptr) << card->sampleId().toStdString();
        ASSERT_NE(card->codeBlock(), nullptr) << card->sampleId().toStdString();
        EXPECT_FALSE(card->codeBlock()->code().isEmpty()) << card->sampleId().toStdString();
        EXPECT_NE(card->codeBlock()->copyButton(), nullptr) << card->sampleId().toStdString();
    }
}

TEST_F(GalleryContentPagesTest, ConstantVelocityStopsWhileHiddenAndResumesOnlyOnRequest)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("scroll-view"), QStringLiteral("scroll-view-constant-velocity"), &sample));
    GallerySampleCard card(sample);
    card.resize(760, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    auto* view = card.previewWidget()->findChild<fluent::scrolling::ScrollView*>();
    ASSERT_NE(view, nullptr);
    QTimer* timer = nullptr;
    for (auto* candidate : view->findChildren<QTimer*>()) {
        if (candidate->property("velocity").isValid())
            timer = candidate;
    }
    auto* down = buttonWithText(card.previewWidget(), QStringLiteral("Down"));
    auto* stop = buttonWithText(card.previewWidget(), QStringLiteral("Stop"));
    ASSERT_TRUE(timer && down && stop);
    down->click();
    ASSERT_TRUE(QTest::qWaitFor([&] { return view->verticalOffset() > 0; }, 1000));
    card.hide();
    ASSERT_FALSE(timer->isActive());
    const auto offset = view->verticalOffset();
    QTest::qWait(110);
    EXPECT_EQ(view->verticalOffset(), offset);
    card.show();
    ASSERT_TRUE(timer->isActive());
    ASSERT_TRUE(QTest::qWaitFor([&] { return view->verticalOffset() > offset; }, 1000));
    stop->click();
    card.hide();
    card.show();
    EXPECT_FALSE(timer->isActive());
}

TEST_F(GalleryContentPagesTest, LinkedAnnotatedScrollContentCoversItsViewport)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("annotated-scrollbar"), QStringLiteral("annotated-scrollbar-scrollview"),
        &sample));

    GallerySampleCard card(sample);
    card.resize(760, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    auto* scrollView = card.previewWidget()->findChild<fluent::scrolling::ScrollView*>();
    ASSERT_NE(scrollView, nullptr);
    ASSERT_NE(scrollView->contentWidget(), nullptr);
    ASSERT_NE(scrollView->viewport(), nullptr);
    EXPECT_EQ(scrollView->contentWidget()->width(), scrollView->viewport()->width());
}

TEST_F(GalleryContentPagesTest, AnnotatedScrollDensityKeepsPreviewGeometryStable)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("annotated-scrollbar"),
        QStringLiteral("annotated-scrollbar-label-density"), &sample));

    GallerySampleCard card(sample);
    card.resize(760, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    QWidget* preview = card.previewWidget();
    ASSERT_NE(preview, nullptr);
    auto* bar = preview->findChild<fluent::scrolling::AnnotatedScrollBar*>();
    auto* slider = preview->findChild<fluent::basicinput::Slider*>();
    ASSERT_NE(bar, nullptr);
    ASSERT_NE(slider, nullptr);

    const QSize previewSize = preview->size();
    const int barTop = bar->y();
    const int cardHeight = card.height();
    const int codeBlockTop = card.codeBlock()->y();

    slider->setValue(220);
    QApplication::processEvents();

    EXPECT_EQ(preview->size(), previewSize);
    EXPECT_EQ(preview->size(), QSize(382, 360));
    EXPECT_EQ(bar->height(), 220);
    EXPECT_EQ(bar->y(), barTop);
    EXPECT_EQ(bar->y(), 0);
    EXPECT_EQ(card.height(), cardHeight);
    EXPECT_EQ(card.codeBlock()->y(), codeBlockTop);
}

TEST_F(GalleryContentPagesTest, Contract_ImageComparisonKeepsBothLayersAligned)
{
    using fluent::scrolling::ImageViewer;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("image-viewer"), QStringLiteral("image-viewer-compare"), &sample));
    ASSERT_TRUE(sample.codeSnippet.contains(QStringLiteral("setViewCenter")));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* original = preview->findChild<ImageViewer*>(QStringLiteral("compareOriginal"));
    auto* marked = preview->findChild<ImageViewer*>(QStringLiteral("compareMarked"));
    auto* divider = preview->findChild<QWidget*>(QStringLiteral("compareHandle"));
    auto* split = preview->findChild<fluent::basicinput::Slider*>(QStringLiteral("compareSplit"));
    auto* horizontal = preview->findChild<fluent::basicinput::CheckBox*>(QStringLiteral("compareHorizontal"));
    auto* fit = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("compareFit"));
    ASSERT_TRUE(original && marked && divider && split && horizontal && fit);
    preview->resize(460, preview->sizeHint().height());
    preview->show();
    QApplication::processEvents();

    const auto expectAligned = [&] {
        EXPECT_EQ(original->geometry(), marked->geometry());
        EXPECT_EQ(original->viewCenter(), marked->viewCenter());
        EXPECT_EQ(original->zoomFactor(), marked->zoomFactor());
        EXPECT_EQ(original->mapFromImage(QPointF(1136, 560)), marked->mapFromImage(QPointF(1136, 560)));
    };
    ASSERT_TRUE(marked->testAttribute(Qt::WA_TransparentForMouseEvents));
    EXPECT_EQ(marked->mask().boundingRect().left(), original->width() / 2);
    original->zoomToActualSize();
    const auto center = original->viewCenter();
    original->panBy(80, -60);
    EXPECT_NE(center, original->viewCenter());
    expectAligned();

    const QPoint start = divider->rect().center();
    const QPoint target = start + QPoint(original->width() / 4, 0);
    QTest::mousePress(divider, Qt::LeftButton, {}, start);
    FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, divider, target, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(divider, &move);
    QTest::mouseRelease(divider, Qt::LeftButton, {}, start);
    EXPECT_NEAR(split->value(), 75, 1);
    horizontal->setChecked(true);
    const int before = split->value();
    QTest::keyClick(split, Qt::Key_Left);
    EXPECT_LT(split->value(), before);
    EXPECT_EQ(marked->mask().boundingRect().top(), qRound(split->value() * original->height() / 100.0));
    QTest::keyClick(split, Qt::Key_End);
    EXPECT_TRUE(marked->isHidden());
    preview->resize(310, preview->height());
    QApplication::processEvents();
    QTest::keyClick(split, Qt::Key_Home);
    EXPECT_FALSE(marked->isHidden());
    EXPECT_EQ(marked->mask().boundingRect(), original->rect());
    expectAligned();
    fit->click();
    EXPECT_DOUBLE_EQ(original->zoomFactor(), original->fitZoomFactor());
    expectAligned();
}

TEST_F(GalleryContentPagesTest, Contract_ImageReviewTracksSelectionAfterPanAndZoom)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("image-viewer"), QStringLiteral("image-viewer-review"), &sample));
    ASSERT_TRUE(sample.codeSnippet.contains("mapToImage("));
    ASSERT_TRUE(sample.codeSnippet.contains("mapFromImage("));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* image = preview->findChild<fluent::scrolling::ImageViewer*>("inspectionImage");
    auto* grid = preview->findChild<fluent::collections::DataGrid*>("inspectionGrid");
    auto* reviewed = preview->findChild<fluent::basicinput::CheckBox*>("inspectionReviewed");
    auto* fit = preview->findChild<fluent::basicinput::Button*>("inspectionFit");
    auto* locate = preview->findChild<fluent::basicinput::Button*>("inspectionLocate");
    ASSERT_TRUE(image && grid && reviewed && fit && locate);
    preview->resize(320, preview->sizeHint().height());
    preview->show();
    QApplication::processEvents();
    const auto cell = [grid](int row, int column) { return grid->model()->index(row, column); };
    ASSERT_EQ(grid->model()->rowCount(), 3);
    ASSERT_EQ(grid->currentIndex(), cell(1, 0));
    EXPECT_EQ(cell(1, 0).data().toString(), QStringLiteral("T07"));
    EXPECT_DOUBLE_EQ(image->zoomFactor(), image->fitZoomFactor());
    const QPointF first(360, 80);
    EXPECT_EQ(cell(0, 0).data(Qt::UserRole).toRectF().center(), first);
    image->setZoomFactor(.75);
    image->setViewCenter(QPointF(480, 180));
    const auto from = image->mapFromImage(first).toPoint();
    const auto to = from + QPoint(QApplication::startDragDistance() + 8, 0);
    QTest::mousePress(image, Qt::LeftButton, {}, from);
    FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, image, to, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(image, &move);
    QTest::mouseRelease(image, Qt::LeftButton, {}, to);
    EXPECT_EQ(grid->currentIndex().row(), 1);
    EXPECT_NE(image->mapFromImage(first).toPoint(), from);
    QTest::mouseClick(image, Qt::LeftButton, {}, image->mapFromImage(first).toPoint());
    ASSERT_EQ(grid->currentIndex().row(), 0);
    EXPECT_GT(image->zoomFactor(), image->fitZoomFactor());
    reviewed->click();
    EXPECT_EQ(cell(0, 2).data().toString(), QStringLiteral("Reviewed"));
    grid->selectRow(1);
    EXPECT_FALSE(reviewed->isChecked());
    const QPointF middle(600, 240);
    EXPECT_EQ(image->viewCenter(), middle);
    fit->click();
    EXPECT_DOUBLE_EQ(image->zoomFactor(), image->fitZoomFactor());
    locate->click();
    EXPECT_EQ(image->viewCenter(), middle);
    fit->click();
    preview->resize(520, preview->height());
    QApplication::processEvents();
    QTest::mouseClick(image, Qt::LeftButton, {}, image->mapFromImage(QPointF(360, 38)).toPoint());
    EXPECT_EQ(grid->currentIndex().row(), 0);
    EXPECT_TRUE(reviewed->isChecked());
}

TEST_F(GalleryContentPagesTest, Contract_SamplesFitNarrowPreviews)
{
    const std::function<void(QWidget*)> expectContainedRows = [&](QWidget* parent) {
        auto* box = qobject_cast<QBoxLayout*>(parent->layout());
        if (!box)
            return;
        QList<QWidget*> children;
        for (int index = 0; index < box->count(); ++index) {
            QWidget* child = box->itemAt(index)->widget();
            if (!child || child->isHidden())
                continue;
            EXPECT_TRUE(parent->rect().contains(child->geometry()))
                << child->metaObject()->className() << " exceeds its sample row";
            for (QWidget* previous : children) {
                EXPECT_FALSE(previous->geometry().intersects(child->geometry()))
                    << previous->metaObject()->className() << " overlaps " << child->metaObject()->className();
            }
            children.append(child);
            expectContainedRows(child);
        }
    };

    const QPair<QString, int> routes[] = {{QStringLiteral("range-slider"), 3}, {QStringLiteral("image-viewer"), 6},
        {QStringLiteral("markdown-view"), 2}};
    for (const auto& [route, expectedCount] : routes) {
        const auto samples = fluent::gallery::gallerySamplesForRoute(route);
        ASSERT_EQ(samples.size(), expectedCount);
        for (const auto& sample : samples) {
            QWidget host;
            GallerySampleCard card(sample, &host);
            for (const auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
                card.setPreviewThemeOverride(theme);
                for (const int width : {420, 920}) {
                    SCOPED_TRACE(
                        ::testing::Message() << sample.id.toStdString() << " width=" << width << " theme=" << theme);
                    host.resize(width, 900);
                    card.setGeometry(16, 16, width - 32, card.sizeHint().height());
                    host.show();
                    card.show();
                    ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));
                    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
                    QApplication::processEvents();
                    QWidget* preview = card.previewWidget();
                    ASSERT_NE(preview, nullptr);
                    QWidgetItem previewItem(preview);
                    const QMargins margins = preview->parentWidget()->layout()->contentsMargins();
                    const int availableWidth = preview->parentWidget()->contentsRect().width() - margins.left()
                        - margins.right();
                    EXPECT_LE(previewItem.minimumSize().width(), availableWidth)
                        << "The declared layout minimum must allow the sample to shrink";
                    EXPECT_TRUE(preview->parentWidget()->rect().contains(preview->geometry()));
                    expectContainedRows(preview);

                    if (auto* slider = preview->findChild<fluent::basicinput::RangeSlider*>()) {
                        const int span = slider->maximum() - slider->minimum();
                        const int lower = slider->minimum() + span / 4;
                        const int upper = slider->minimum() + span * 3 / 4;
                        slider->setValues(lower, upper);
                        EXPECT_EQ(slider->lowerValue(), lower);
                        EXPECT_EQ(slider->upperValue(), upper);
                        const auto boxes = preview->findChildren<fluent::textfields::NumberBox*>();
                        if (!boxes.isEmpty()) {
                            ASSERT_EQ(boxes.size(), 2);
                            EXPECT_DOUBLE_EQ(boxes[0]->value(), lower);
                            EXPECT_DOUBLE_EQ(boxes[1]->value(), upper);
                            boxes[0]->setValue(lower + slider->singleStep());
                            EXPECT_EQ(slider->lowerValue(), lower + slider->singleStep());
                        } else {
                            auto* status = preview->findChild<fluent::textfields::Label*>();
                            ASSERT_NE(status, nullptr);
                            EXPECT_EQ(status->text(), QStringLiteral("Range: %1 to %2").arg(lower).arg(upper));
                        }
                    }
                    const auto viewers = preview->findChildren<fluent::scrolling::ImageViewer*>();
                    for (auto* viewer : viewers) {
                        if (!viewer->isVisibleTo(preview))
                            continue;
                        viewer->zoomToActualSize();
                        EXPECT_DOUBLE_EQ(viewer->zoomFactor(), 1.0);
                        viewer->fitToView();
                        const QRectF fitted(viewer->mapFromImage(QPointF()),
                            viewer->mapFromImage(QPointF(viewer->imageSize().width(), viewer->imageSize().height())));
                        EXPECT_TRUE(QRectF(viewer->rect()).adjusted(-1, -1, 1, 1).contains(fitted));
                    }
                }
            }
        }
    }
}

TEST_F(GalleryContentPagesTest, HorizontalSampleGroupUsesRequestedSpacing)
{
    std::unique_ptr<QWidget> group(fluent::gallery::samples::horizontalGroup(nullptr, 10));

    auto* first = new Button(QStringLiteral("First"), group.get());
    auto* second = new Button(QStringLiteral("Second"), group.get());
    auto* third = new Button(QStringLiteral("Third"), group.get());

    group->layout()->addWidget(first);
    group->layout()->addWidget(second);
    group->layout()->addWidget(third);
    group->resize(group->sizeHint());
    group->layout()->setGeometry(group->rect());
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();

    EXPECT_EQ(second->x() - (first->x() + first->width()), expectedButtonRowSpacing(10));
    EXPECT_EQ(third->x() - (second->x() + second->width()), expectedButtonRowSpacing(10));
    ASSERT_EQ(group->layout()->count(), 5);
    ASSERT_NE(group->layout()->itemAt(1)->widget(), nullptr);
    EXPECT_EQ(group->layout()->itemAt(1)->widget()->width(), expectedButtonRowSpacing(10));
    ASSERT_NE(group->layout()->itemAt(3)->widget(), nullptr);
    EXPECT_EQ(group->layout()->itemAt(3)->widget()->width(), expectedButtonRowSpacing(10));
}

TEST_F(GalleryContentPagesTest, HorizontalSampleGroupKeepsSpacingThroughQBoxLayoutApi)
{
    std::unique_ptr<QWidget> group(fluent::gallery::samples::horizontalGroup(nullptr, 10));
    auto* layout = qobject_cast<QBoxLayout*>(group->layout());
    ASSERT_NE(layout, nullptr);

    auto* first = new Button(QStringLiteral("First"), group.get());
    auto* second = new Button(QStringLiteral("Second"), group.get());
    auto* third = new Button(QStringLiteral("Third"), group.get());

    layout->addWidget(first);
    layout->addWidget(second);
    layout->addWidget(third);
    layout->addStretch(1);
    group->resize(group->sizeHint() + QSize(160, 20));
    layout->setGeometry(group->rect());
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();

    EXPECT_EQ(first->x(), 0);
    EXPECT_EQ(second->x() - (first->x() + first->width()), expectedButtonRowSpacing(10));
    EXPECT_EQ(third->x() - (second->x() + second->width()), expectedButtonRowSpacing(10));
    ASSERT_EQ(layout->count(), 6);
    ASSERT_NE(layout->itemAt(1)->widget(), nullptr);
    EXPECT_EQ(layout->itemAt(1)->widget()->width(), expectedButtonRowSpacing(10));
    ASSERT_NE(layout->itemAt(3)->widget(), nullptr);
    EXPECT_EQ(layout->itemAt(3)->widget()->width(), expectedButtonRowSpacing(10));
    ASSERT_NE(layout->itemAt(5)->spacerItem(), nullptr);
}

TEST_F(GalleryContentPagesTest, StackViewSampleButtonsUseRequestedSpacing)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("stack-view"), QStringLiteral("stack-view-basic"), &sample));
    ASSERT_TRUE(static_cast<bool>(sample.createPreview));

    GallerySampleCard card(sample);
    card.resize(640, card.sizeHint().height());
    card.show();
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();

    Button* pushButton = buttonWithText(card.previewWidget(), QStringLiteral("Push page"));
    Button* popButton = buttonWithText(card.previewWidget(), QStringLiteral("Pop page"));
    ASSERT_NE(pushButton, nullptr);
    ASSERT_NE(popButton, nullptr);

    EXPECT_EQ(popButton->x() - (pushButton->x() + pushButton->width()), expectedButtonRowSpacing(8));
}

TEST_F(GalleryContentPagesTest, Contract_IconAboveButtonsMatchDisplayedSource)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("button"), QStringLiteral("button-icon-above"), &sample));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("Button::IconAbove")));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("redo->setEnabled(false)")));
    GallerySampleCard card(sample);
    card.resize(400, card.sizeHint().height());
    card.show();
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();
    auto* undo = card.findChild<Button*>(QStringLiteral("buttonIconAboveUndo"));
    auto* redo = card.findChild<Button*>(QStringLiteral("buttonIconAboveRedo"));
    ASSERT_NE(undo, nullptr);
    ASSERT_NE(redo, nullptr);
    for (auto* button : {undo, redo}) {
        EXPECT_EQ(button->fluentLayout(), Button::IconAbove);
        EXPECT_GE(button->height(), button->sizeHint().height());
        EXPECT_GT(button->height(), 32);
        EXPECT_TRUE(card.previewWidget()->rect().contains(button->geometry()));
    }
    EXPECT_TRUE(undo->isEnabled());
    EXPECT_FALSE(redo->isEnabled());
}

TEST_F(GalleryContentPagesTest, Contract_IconBelowButtonsMatchDisplayedSource)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("button"), QStringLiteral("button-icon-below"), &sample));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("Button::IconBelow")));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("redo->setEnabled(false)")));
    GallerySampleCard card(sample);
    card.resize(400, card.sizeHint().height());
    card.show();
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();
    auto* undo = card.findChild<Button*>(QStringLiteral("buttonIconBelowUndo"));
    auto* redo = card.findChild<Button*>(QStringLiteral("buttonIconBelowRedo"));
    ASSERT_NE(undo, nullptr);
    ASSERT_NE(redo, nullptr);
    for (auto* button : {undo, redo}) {
        EXPECT_EQ(button->fluentLayout(), Button::IconBelow);
        EXPECT_GE(button->height(), button->sizeHint().height());
        EXPECT_GT(button->height(), 32);
        EXPECT_TRUE(card.previewWidget()->rect().contains(button->geometry()));
    }
    EXPECT_TRUE(undo->isEnabled());
    EXPECT_FALSE(redo->isEnabled());
}

TEST_F(GalleryContentPagesTest, ButtonLikeSampleRowsPreserveRequestedSpacing)
{
    struct SampleCase {
        QString route;
        QString id;
        int buttonCount;
        int spacing;
    };

    const QVector<SampleCase> cases = {
        {QStringLiteral("button"), QStringLiteral("button-styles"), 3, 10},
        {QStringLiteral("button"), QStringLiteral("button-sizes"), 3, 10},
        {QStringLiteral("button"), QStringLiteral("button-icon-layouts"), 3, 10},
        {QStringLiteral("button"), QStringLiteral("button-icon-above"), 2, 10},
        {QStringLiteral("button"), QStringLiteral("button-icon-below"), 2, 10},
        {QStringLiteral("button"), QStringLiteral("button-interaction-state"), 5, 10},
        {QStringLiteral("repeat-button"), QStringLiteral("repeat-button-timing"), 2, 10},
        {QStringLiteral("split-button"), QStringLiteral("split-button-sizes"), 3, 10},
    };

    for (const SampleCase& sampleCase : cases) {
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(sampleCase.route, sampleCase.id, &sample)) << sampleCase.id.toStdString();
        ASSERT_TRUE(static_cast<bool>(sample.createPreview)) << sampleCase.id.toStdString();

        GallerySampleCard card(sample);
        card.resize(720, card.sizeHint().height());
        card.show();
        QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QApplication::processEvents();

        QWidget* preview = card.previewWidget();
        ASSERT_NE(preview, nullptr) << sampleCase.id.toStdString();

        const QList<Button*> buttons = directButtonsLeftToRight(preview);
        ASSERT_EQ(buttons.size(), sampleCase.buttonCount) << sampleCase.id.toStdString();
        for (int i = 0; i + 1 < buttons.size(); ++i) {
            EXPECT_EQ(horizontalGapInAncestor(buttons.at(i), buttons.at(i + 1), preview),
                expectedButtonRowSpacing(sampleCase.spacing))
                << sampleCase.id.toStdString() << " pair " << i;
        }
    }
}

TEST_F(GalleryContentPagesTest, StackViewTransitionButtonsUseRequestedSpacing)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("stack-view"), QStringLiteral("stack-view-transition-type"), &sample));
    ASSERT_TRUE(static_cast<bool>(sample.createPreview));

    GallerySampleCard card(sample);
    card.resize(640, card.sizeHint().height());
    card.show();
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();

    QWidget* preview = card.previewWidget();
    ASSERT_NE(preview, nullptr);

    const QVector<QString> labels = {
        QStringLiteral("ScaleFade"),
        QStringLiteral("SlideFade"),
        QStringLiteral("Push"),
        QStringLiteral("Pop"),
    };
    QVector<Button*> buttons;
    for (const QString& label : labels) {
        Button* button = buttonWithText(preview, label);
        ASSERT_NE(button, nullptr) << label.toStdString();
        buttons.append(button);
    }

    for (int i = 0; i + 1 < buttons.size(); ++i)
        EXPECT_EQ(horizontalGapInAncestor(buttons.at(i), buttons.at(i + 1), preview), expectedButtonRowSpacing(8))
            << "pair " << i;
}

TEST_F(GalleryContentPagesTest, EditingCommandSampleReusesRouterActions)
{
    using Command = EditingCommandRouter::Command;

    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("line-edit"), QStringLiteral("line-edit-editing-commands"), &sample));
    ASSERT_TRUE(static_cast<bool>(sample.createPreview));

    GallerySampleCard card(sample);
    card.resize(640, card.sizeHint().height());
    card.show();
    if (!tests::support::isHeadlessPlatform()) {
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&card));
        if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
            card.activateWindow();
        ASSERT_TRUE(QTest::qWaitFor([&card] { return card.isActiveWindow(); }, 3000));
    }
    QApplication::processEvents();

    auto* router = card.findChild<EditingCommandRouter*>();
    auto* menu = card.findChild<FluentMenu*>();
    auto* lineEdit = card.findChild<LineEdit*>();
    auto* textEdit = card.findChild<TextEdit*>();
    ASSERT_NE(router, nullptr);
    ASSERT_NE(menu, nullptr);
    ASSERT_NE(lineEdit, nullptr);
    ASSERT_NE(textEdit, nullptr);

    for (QAction* action : router->actions()) {
        ASSERT_NE(action, nullptr);
        EXPECT_TRUE(menu->actions().contains(action));
    }

    lineEdit->selectAll();
    lineEdit->setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([lineEdit] { return lineEdit->hasFocus(); }, 1000));
    EXPECT_TRUE(router->hasActiveTarget());
    EXPECT_TRUE(router->canExecute(Command::Copy));

    textEdit->setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([textEdit] { return textEdit->hasFocus(); }, 1000));
    EXPECT_TRUE(router->hasActiveTarget());
    EXPECT_EQ(router->scopeWindow(), card.window());
}

TEST_F(GalleryContentPagesTest, EditingCommandSampleKeepsDefaultTextEditHeightMotion)
{
    struct MotionModeRestore {
        fluent::MotionPolicy::Mode previous = fluent::MotionPolicy::instance().mode();
        ~MotionModeRestore() { fluent::MotionPolicy::instance().setMode(previous); }
    } restoreMotionMode;
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("line-edit"), QStringLiteral("line-edit-editing-commands"), &sample));
    GallerySampleCard card(sample);
    card.resize(800, card.sizeHint().height());
    card.show();
    card.activateWindow();
    QApplication::processEvents();
    auto* edit = card.findChild<TextEdit*>();
    ASSERT_NE(edit, nullptr);
    TextEdit defaults;
    EXPECT_EQ(edit->minVisibleLines(), defaults.minVisibleLines());
    EXPECT_EQ(edit->maxVisibleLines(), defaults.maxVisibleLines());
    EXPECT_EQ(edit->isAutoResizeEnabled(), defaults.isAutoResizeEnabled());
    EXPECT_TRUE(sample.description.contains(QStringLiteral("single-line LineEdit")));
    EXPECT_TRUE(sample.description.contains(QStringLiteral("multi-line TextEdit")));
    auto* inner = edit->findChild<QTextEdit*>();
    auto* animation = edit->findChild<QVariantAnimation*>(QStringLiteral("fluentTextEditHeightAnimation"));
    ASSERT_NE(inner, nullptr);
    ASSERT_NE(animation, nullptr);
    edit->setPlainText(QStringLiteral("Alpha"));
    inner->moveCursor(QTextCursor::End);
    edit->setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([&] { return inner->hasFocus(); }, 1000));
    QApplication::processEvents();
    const int initialHeight = edit->height();
    const int initialCardHeight = card.height();
    QTest::keyClick(inner, Qt::Key_Return);
    QTest::keyClicks(inner, "Beta");
    QApplication::processEvents();
    ASSERT_EQ(animation->state(), QAbstractAnimation::Running);
    const int expandedHeight = animation->endValue().toInt();
    EXPECT_GT(expandedHeight, initialHeight);
    EXPECT_LT(edit->height(), expandedHeight);
    ASSERT_TRUE(QTest::qWaitFor([&] { return edit->height() == expandedHeight; }, 1000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return card.height() > initialCardHeight; }, 1000));
    EXPECT_TRUE(mappedRectInAncestor(card.previewWidget(), &card).contains(mappedRectInAncestor(edit, &card)));
    inner->moveCursor(QTextCursor::StartOfBlock);
    QTest::keyClick(inner, Qt::Key_Backspace);
    QApplication::processEvents();
    EXPECT_EQ(animation->state(), QAbstractAnimation::Running);
    ASSERT_TRUE(QTest::qWaitFor([&] { return edit->height() == initialHeight; }, 1000));
    ASSERT_TRUE(QTest::qWaitFor([&] { return card.height() == initialCardHeight; }, 1000));
    EXPECT_EQ(edit->toPlainText(), QStringLiteral("AlphaBeta"));
    EXPECT_TRUE(inner->hasFocus());
}

TEST_F(GalleryContentPagesTest, EditingCommandSamplesShareOneRouterPerGalleryWindow)
{
    fluent::gallery::GallerySample menuSample;
    fluent::gallery::GallerySample barSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("line-edit"), QStringLiteral("line-edit-editing-commands"), &menuSample));
    ASSERT_TRUE(
        findSampleById(QStringLiteral("command-bar"), QStringLiteral("command-bar-editing-router"), &barSample));

    QWidget host;
    auto* menuCard = new GallerySampleCard(menuSample, &host);
    auto* barCard = new GallerySampleCard(barSample, &host);

    const auto routers = host.findChildren<EditingCommandRouter*>(QStringLiteral("Gallery.WindowEditingCommandRouter"),
        Qt::FindDirectChildrenOnly);
    ASSERT_EQ(routers.size(), 1);
    auto* bar = barCard->findChild<CommandBar*>(QStringLiteral("Gallery.CommandBar.EditingRouter"));
    auto* menu = menuCard->findChild<FluentMenu*>();
    ASSERT_NE(bar, nullptr);
    ASSERT_NE(menu, nullptr);
    for (QAction* action : routers.first()->actions()) {
        EXPECT_TRUE(bar->primaryActions().contains(action) || bar->secondaryActions().contains(action));
        EXPECT_TRUE(menu->actions().contains(action));
    }
}

TEST_F(GalleryContentPagesTest, ParentedPrewarmSampleUsesGalleryWindowRouter)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("command-bar"), QStringLiteral("command-bar-editing-router"), &sample));

    GalleryWindow window;
    auto* router = window.findChild<EditingCommandRouter*>(QStringLiteral("Gallery.WindowEditingCommandRouter"),
        Qt::FindDirectChildrenOnly);
    ASSERT_NE(router, nullptr);

    GallerySampleCard prewarmedCard(sample, &window);
    auto* bar = prewarmedCard.findChild<CommandBar*>(QStringLiteral("Gallery.CommandBar.EditingRouter"));
    ASSERT_NE(bar, nullptr);
    EXPECT_EQ(prewarmedCard.findChild<EditingCommandRouter*>(), nullptr);
    for (QAction* action : router->actions()) {
        EXPECT_TRUE(bar->primaryActions().contains(action) || bar->secondaryActions().contains(action));
    }
}

TEST_F(GalleryContentPagesTest, CommandBarRoutesExposePublicSamplesAndBundledArtwork)
{
    const auto barReference = galleryComponentReference(QStringLiteral("command-bar"));
    const auto flyoutReference = galleryComponentReference(QStringLiteral("command-bar-flyout"));
    ASSERT_TRUE(barReference.isValid());
    ASSERT_TRUE(flyoutReference.isValid());
    EXPECT_EQ(barReference.qualifiedType, QStringLiteral("fluent::menus_toolbars::CommandBar"));
    EXPECT_EQ(flyoutReference.qualifiedType, QStringLiteral("fluent::menus_toolbars::CommandBarFlyout"));

    for (const QString& title : {QStringLiteral("CommandBar"), QStringLiteral("CommandBarFlyout")}) {
        const QString resource = galleryControlImageResource(title);
        ASSERT_FALSE(resource.isEmpty());
        ASSERT_TRUE(QFile::exists(resource));
        const QImage image = fluent::gallery::galleryArtworkPixmap(resource, QSize(36, 36), 2).toImage();
        ASSERT_FALSE(image.isNull());
        EXPECT_EQ(image.size(), QSize(72, 72));
        EXPECT_TRUE(image.hasAlphaChannel());
        EXPECT_EQ(image.pixelColor(0, 0).alpha(), 0);
    }

    fluent::gallery::GallerySample responsive;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("command-bar"), QStringLiteral("command-bar-responsive-overflow"), &responsive));
    EXPECT_TRUE(responsive.codeSnippet.contains(QStringLiteral("QAction::HighPriority")));
    EXPECT_TRUE(responsive.codeSnippet.contains(QStringLiteral(":/icons/add.svg")));
    for (const QString& sourceFragment : {QStringLiteral("new CommandBar(barHost)"),
             QStringLiteral("barHost->setFixedWidth(536)"), QStringLiteral("setBackgroundVisible(false)"),
             QStringLiteral(":/icons/settings.svg"), QStringLiteral(":/icons/help.svg")}) {
        EXPECT_TRUE(responsive.codeSnippet.contains(sourceFragment)) << sourceFragment.toStdString();
    }
    GallerySampleCard responsiveCard(responsive);
    responsiveCard.resize(720, responsiveCard.sizeHint().height());
    responsiveCard.show();
    QApplication::processEvents();
    auto* bar = responsiveCard.findChild<CommandBar*>(QStringLiteral("Gallery.CommandBar.Responsive"));
    Button* compact = buttonWithText(&responsiveCard, QStringLiteral("Compact view"));
    Button* labels = buttonWithText(&responsiveCard, QStringLiteral("Labels: Right"));
    Button* background = buttonWithText(&responsiveCard, QStringLiteral("Show background"));
    ASSERT_NE(bar, nullptr);
    ASSERT_NE(compact, nullptr);
    ASSERT_NE(labels, nullptr);
    ASSERT_NE(background, nullptr);
    QStringList primaryTexts;
    for (QAction* action : bar->primaryActions()) {
        if (action && !action->isSeparator()) {
            EXPECT_FALSE(action->icon().isNull());
            primaryTexts.append(action->text());
        }
    }
    EXPECT_EQ(primaryTexts,
        (QStringList{QStringLiteral("Add"), QStringLiteral("Edit"), QStringLiteral("Share"), QStringLiteral("Sync"),
            QStringLiteral("Pin")}));
    QStringList secondaryTexts;
    for (QAction* action : bar->secondaryActions()) {
        ASSERT_NE(action, nullptr);
        secondaryTexts.append(action->text());
    }
    EXPECT_EQ(secondaryTexts, (QStringList{QStringLiteral("Settings"), QStringLiteral("Help")}));
    compact->click();
    QApplication::processEvents();
    EXPECT_FALSE(bar->overflowedPrimaryActions().isEmpty());
    labels->click();
    EXPECT_EQ(bar->labelPosition(), CommandBar::LabelPosition::Collapsed);
    background->click();
    EXPECT_TRUE(bar->backgroundVisible());

    fluent::gallery::GallerySample integration;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("command-bar"), QStringLiteral("command-bar-editing-router"), &integration));
    EXPECT_TRUE(integration.codeSnippet.contains(QStringLiteral("EditingCommandRouter")));
    for (const QString& sourceFragment : {QStringLiteral("CommandBar::LabelPosition::Right"),
             QStringLiteral("router->action(command)"), QStringLiteral(":/icons/undo.svg"),
             QStringLiteral(":/icons/redo.svg"), QStringLiteral(":/icons/cut.svg"), QStringLiteral(":/icons/copy.svg"),
             QStringLiteral(":/icons/paste.svg"), QStringLiteral(":/icons/delete.svg"),
             QStringLiteral(":/icons/select-all.svg"), QStringLiteral("QTimer::singleShot(0, editor")}) {
        EXPECT_TRUE(integration.codeSnippet.contains(sourceFragment)) << sourceFragment.toStdString();
    }
    GallerySampleCard integrationCard(integration);
    integrationCard.resize(720, integrationCard.sizeHint().height());
    integrationCard.show();
    QApplication::processEvents();
    auto* router = integrationCard.findChild<EditingCommandRouter*>();
    auto* integrationBar = integrationCard.findChild<CommandBar*>(QStringLiteral("Gallery.CommandBar.EditingRouter"));
    auto* editor = integrationCard.findChild<LineEdit*>(QStringLiteral("Gallery.CommandBar.EditingTarget"));
    Button* selectText = buttonWithText(&integrationCard, QStringLiteral("Select text"));
    Button* clearSelection = buttonWithText(&integrationCard, QStringLiteral("Clear selection"));
    Button* readOnly = buttonWithText(&integrationCard, QStringLiteral("Read-only: Off"));
    ASSERT_NE(router, nullptr);
    ASSERT_NE(integrationBar, nullptr);
    ASSERT_NE(editor, nullptr);
    ASSERT_NE(selectText, nullptr);
    ASSERT_NE(clearSelection, nullptr);
    ASSERT_NE(readOnly, nullptr);
    EXPECT_EQ(integrationBar->labelPosition(), CommandBar::LabelPosition::Right);
    EXPECT_NE(buttonWithText(&integrationCard, QStringLiteral("Undo")), nullptr);
    EXPECT_NE(buttonWithText(&integrationCard, QStringLiteral("Redo")), nullptr);
    EXPECT_FALSE(integrationBar->backgroundVisible());
    for (QAction* action : router->actions()) {
        EXPECT_TRUE(
            integrationBar->primaryActions().contains(action) || integrationBar->secondaryActions().contains(action));
        EXPECT_FALSE(action->icon().isNull());
    }
    QApplication::clipboard()->clear();
    QTest::mouseClick(selectText, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return router->canExecute(EditingCommandRouter::Command::Cut); }, 5000));
    EXPECT_TRUE(router->canExecute(EditingCommandRouter::Command::Copy));

    const auto visibleCommandButton = [integrationBar](const QString& text) -> Button* {
        for (Button* button : integrationBar->findChildren<Button*>()) {
            if (button && button->text() == text && button->isVisibleTo(integrationBar)) {
                return button;
            }
        }
        return nullptr;
    };
    Button* copy = visibleCommandButton(QStringLiteral("Copy"));
    ASSERT_NE(copy, nullptr);
    copy->setFocus(Qt::MouseFocusReason);
    editor->deselect();
    QApplication::processEvents();
    EXPECT_TRUE(router->canExecute(EditingCommandRouter::Command::Copy));
    ASSERT_TRUE(copy->isEnabled());
    QTest::mouseClick(copy, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor(
        [&] {
            return (QApplication::clipboard()->text()) == (QStringLiteral("Review the release notes before Friday"));
        },
        5000));

    editor->setText(QStringLiteral("Cut this text"));
    editor->setFocus(Qt::OtherFocusReason);
    editor->selectAll();
    QApplication::processEvents();
    Button* cut = visibleCommandButton(QStringLiteral("Cut"));
    ASSERT_NE(cut, nullptr);
    cut->setFocus(Qt::MouseFocusReason);
    editor->deselect();
    QApplication::processEvents();
    EXPECT_TRUE(router->canExecute(EditingCommandRouter::Command::Cut));
    ASSERT_TRUE(cut->isEnabled());
    QTest::mouseClick(cut, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return (editor->text()) == (QString()); }, 5000));
    EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("Cut this text"));

    editor->setText(QStringLiteral("Review the release notes before Friday"));
    editor->setFocus(Qt::OtherFocusReason);
    editor->selectAll();
    router->refresh();
    QApplication::processEvents();
    QTest::mouseClick(readOnly, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return editor->isReadOnly(); }, 5000));
    EXPECT_FALSE(router->canExecute(EditingCommandRouter::Command::Cut));
    EXPECT_TRUE(router->canExecute(EditingCommandRouter::Command::Copy));
    QTest::mouseClick(clearSelection, Qt::LeftButton);
    ASSERT_TRUE(QTest::qWaitFor([&] { return !router->canExecute(EditingCommandRouter::Command::Copy); }, 5000));

    fluent::gallery::GallerySample modes;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("command-bar-flyout"), QStringLiteral("command-bar-flyout-show-modes"), &modes));
    EXPECT_TRUE(modes.codeSnippet.contains(QStringLiteral("CommandBarFlyout::ShowMode::Transient")));
    for (const QString& sourceFragment : {QStringLiteral(":/icons/share.svg"), QStringLiteral(":/icons/save.svg"),
             QStringLiteral(":/icons/delete.svg"), QStringLiteral(":/icons/resize.svg"),
             QStringLiteral(":/icons/move.svg"), QStringLiteral("QAbstractButton::clicked"),
             QStringLiteral("Qt::CustomContextMenu"), QStringLiteral("QWidget::customContextMenuRequested"),
             QStringLiteral("CommandBarFlyout::ShowMode::Standard")}) {
        EXPECT_TRUE(modes.codeSnippet.contains(sourceFragment)) << sourceFragment.toStdString();
    }
    GallerySampleCard flyoutCard(modes);
    flyoutCard.resize(720, flyoutCard.sizeHint().height());
    flyoutCard.show();
    QApplication::processEvents();
    auto* flyout = flyoutCard.findChild<CommandBarFlyout*>(QStringLiteral("Gallery.CommandBarFlyout"));
    QWidget* tile = flyoutCard.findChild<QWidget*>(QStringLiteral("Gallery.CommandBarFlyout.ContextTile"));
    ASSERT_NE(flyout, nullptr);
    ASSERT_NE(tile, nullptr);
    EXPECT_EQ(flyout->primaryActions().size(), 3);
    EXPECT_EQ(flyout->secondaryActions().size(), 2);
    QStringList flyoutPrimaryTexts;
    for (QAction* action : flyout->primaryActions()) {
        ASSERT_NE(action, nullptr);
        flyoutPrimaryTexts.append(action->text());
    }
    EXPECT_EQ(flyoutPrimaryTexts,
        (QStringList{QStringLiteral("Share"), QStringLiteral("Save"), QStringLiteral("Delete")}));
    QStringList flyoutSecondaryTexts;
    for (QAction* action : flyout->secondaryActions()) {
        ASSERT_NE(action, nullptr);
        flyoutSecondaryTexts.append(action->text());
    }
    EXPECT_EQ(flyoutSecondaryTexts, (QStringList{QStringLiteral("Resize"), QStringLiteral("Move")}));
    for (QAction* action : flyout->primaryActions() + flyout->secondaryActions()) {
        ASSERT_NE(action, nullptr);
        EXPECT_FALSE(action->icon().isNull());
    }
    flyout->setAnimationEnabled(false);
    const QPoint contextPosition = tile->rect().center();
    QContextMenuEvent contextEvent(QContextMenuEvent::Mouse, contextPosition, tile->mapToGlobal(contextPosition));
    QApplication::sendEvent(tile, &contextEvent);
    QApplication::processEvents();
    EXPECT_TRUE(flyout->isOpen());
    EXPECT_EQ(flyout->showMode(), CommandBarFlyout::ShowMode::Standard);
    EXPECT_TRUE(flyout->isExpanded());
    flyout->close();
    QTest::mouseClick(tile, Qt::LeftButton, Qt::NoModifier, tile->rect().center());
    QApplication::processEvents();
    EXPECT_TRUE(flyout->isOpen());
    EXPECT_EQ(flyout->showMode(), CommandBarFlyout::ShowMode::Transient);
    EXPECT_FALSE(flyout->isAlwaysExpanded());
    EXPECT_FALSE(flyout->isExpanded());
    flyout->close();

    fluent::gallery::GallerySample alwaysExpandedSample;
    ASSERT_TRUE(findSampleById(QStringLiteral("command-bar-flyout"),
        QStringLiteral("command-bar-flyout-always-expanded"), &alwaysExpandedSample));
    for (const QString& sourceFragment :
        {QStringLiteral("setAlwaysExpanded(true)"), QStringLiteral("CommandBarFlyout::ShowMode::Transient"),
            QStringLiteral("favoriteAction->setCheckable(true)"), QStringLiteral(":/icons/link.svg"),
            QStringLiteral(":/icons/favorite.svg"), QStringLiteral(":/icons/edit.svg"),
            QStringLiteral(":/icons/info.svg")}) {
        EXPECT_TRUE(alwaysExpandedSample.codeSnippet.contains(sourceFragment)) << sourceFragment.toStdString();
    }
    GallerySampleCard alwaysExpandedCard(alwaysExpandedSample);
    alwaysExpandedCard.resize(720, alwaysExpandedCard.sizeHint().height());
    alwaysExpandedCard.show();
    if (!tests::support::isHeadlessPlatform()) {
        ASSERT_TRUE(QTest::qWaitForWindowExposed(&alwaysExpandedCard));
        if (!QGuiApplication::platformName().startsWith(QStringLiteral("wayland")))
            alwaysExpandedCard.activateWindow();
        ASSERT_TRUE(QTest::qWaitFor([&alwaysExpandedCard] { return alwaysExpandedCard.isActiveWindow(); }, 3000));
    }
    QApplication::processEvents();
    auto* alwaysExpandedFlyout = alwaysExpandedCard.findChild<CommandBarFlyout*>(
        QStringLiteral("Gallery.CommandBarFlyout.AlwaysExpanded"));
    Button* openActions = buttonWithText(&alwaysExpandedCard, QStringLiteral("Open actions"));
    Button* alwaysExpandedToggle = buttonWithText(&alwaysExpandedCard, QStringLiteral("Always expanded: On"));
    ASSERT_NE(alwaysExpandedFlyout, nullptr);
    ASSERT_NE(openActions, nullptr);
    ASSERT_NE(alwaysExpandedToggle, nullptr);
    alwaysExpandedFlyout->setAnimationEnabled(false);
    EXPECT_TRUE(alwaysExpandedFlyout->isAlwaysExpanded());
    openActions->setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([openActions] { return QApplication::focusWidget() == openActions; }, 1000));
    openActions->click();
    QApplication::processEvents();
    EXPECT_TRUE(alwaysExpandedFlyout->isOpen());
    EXPECT_EQ(alwaysExpandedFlyout->showMode(), CommandBarFlyout::ShowMode::Transient);
    EXPECT_TRUE(alwaysExpandedFlyout->isExpanded());
    EXPECT_EQ(QApplication::focusWidget(), openActions);
    alwaysExpandedFlyout->close();
    alwaysExpandedToggle->click();
    EXPECT_FALSE(alwaysExpandedFlyout->isAlwaysExpanded());
    openActions->click();
    QApplication::processEvents();
    EXPECT_TRUE(alwaysExpandedFlyout->isOpen());
    EXPECT_FALSE(alwaysExpandedFlyout->isExpanded());
    alwaysExpandedFlyout->close();
}

// Regression: the TreeView "Selection indicator motion" sample shares one left-aligned group with a
// controls row whose status label reads "Transition: <none|inward|outward|same level>". The collections
// makeStatusLabel sets no width floor, so without a reservation the label resizes with the text, the
// group (and the tree filling it) resizes too, and the tree's translucent backdrop visibly jumps on every
// selection. The fix reserves the longest transition text's width up front. zh_CN: TreeView「选择指示器动效」
// 示例的 tree 与控制行同处一个左对齐 group,状态标签随过渡文案变宽变窄,若不预留最长文案宽度,group(及填满它的 tree)
// 会随之伸缩,tree 半透明背景在每次选择时跳动。修复为预留最长过渡文案的宽度。
TEST_F(GalleryContentPagesTest, TreeViewIndicatorMotionStatusLabelReservesLongestWidth)
{
    const auto samples = fluent::gallery::gallerySamplesForRoute(QStringLiteral("tree-view"));
    const fluent::gallery::GallerySample* sample = nullptr;
    for (const auto& candidate : samples) {
        if (candidate.id == QStringLiteral("tree-view-indicator-motion")) {
            sample = &candidate;
            break;
        }
    }
    ASSERT_NE(sample, nullptr);
    ASSERT_TRUE(static_cast<bool>(sample->createPreview));

    GallerySampleCard card(*sample);
    card.resize(640, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    // Find the "Transition: ..." status label.
    QLabel* status = nullptr;
    for (QLabel* label : card.findChildren<QLabel*>()) {
        if (label->text().startsWith(QStringLiteral("Transition:"))) {
            status = label;
            break;
        }
    }
    ASSERT_NE(status, nullptr);
    auto* tree = card.findChild<TreeView*>();
    ASSERT_NE(tree, nullptr);

    const QStringList transitions{QStringLiteral("Transition: none"), QStringLiteral("Transition: inward"),
        QStringLiteral("Transition: outward"), QStringLiteral("Transition: same level")};

    // Font-independent fix postcondition: every transition text fits within the reserved floor, so the
    // label never grows the shared row.
    for (const QString& text : transitions) {
        status->setText(text);
        EXPECT_GE(status->minimumWidth(), status->sizeHint().width()) << text.toStdString();
    }

    // End-to-end: cycling the status text (what a selection does) must not change the tree's width.
    auto settledTreeWidth = [&]() {
        QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        if (card.layout())
            card.layout()->activate();
        QApplication::processEvents();
        return tree->width();
    };
    status->setText(transitions.first());
    const int baselineWidth = settledTreeWidth();
    for (const QString& text : transitions) {
        status->setText(text);
        EXPECT_EQ(settledTreeWidth(), baselineWidth) << text.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, TreeViewIndicatorTargetsDoNotAutoScrollThePreview)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("tree-view"), QStringLiteral("tree-view-indicator-motion"), &sample));

    GallerySampleCard card(sample);
    card.resize(640, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    auto* tree = card.findChild<TreeView*>();
    ASSERT_NE(tree, nullptr);
    ASSERT_NE(tree->verticalScrollBar(), nullptr);
    tree->verticalScrollBar()->setValue(tree->verticalScrollBar()->minimum());
    QApplication::processEvents();
    const int baseline = tree->verticalScrollBar()->value();

    for (const QString& caption : {QStringLiteral("Parent"), QStringLiteral("Child"), QStringLiteral("Sibling")}) {
        Button* button = buttonWithText(&card, caption);
        ASSERT_NE(button, nullptr) << caption.toStdString();
        button->click();
        QApplication::processEvents();
        EXPECT_EQ(tree->verticalScrollBar()->value(), baseline) << caption.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, PropertyTitlePreviewUpdatesClearsAndResets)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("property-panel"), QStringLiteral("property-panel-basic"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* properties = preview->findChild<fluent::layout::PropertyPanel*>("documentProperties");
    auto* title = preview->findChild<fluent::textfields::Label*>("propertyDocumentTitle");
    ASSERT_TRUE(properties);
    ASSERT_TRUE(title);
    auto* editor = qobject_cast<QLineEdit*>(properties->editor("title"));
    ASSERT_TRUE(editor);
    preview->resize(640, preview->sizeHint().height());
    preview->show();
    QApplication::processEvents();
    EXPECT_EQ(title->text(), QStringLiteral("Quarterly report"));
    EXPECT_LT(preview->sizeHint().height(), 160);
    editor->setFocus();
    editor->selectAll();
    QTest::keyClicks(editor, "Planning brief <draft>");
    EXPECT_EQ(title->text(), QStringLiteral("Planning brief <draft>"));
    EXPECT_EQ(title->textFormat(), Qt::PlainText);
    editor->selectAll();
    QTest::keyClick(editor, Qt::Key_Backspace);
    EXPECT_EQ(title->text(), QStringLiteral("Untitled document"));
    EXPECT_TRUE(properties->value("title").toString().isEmpty());
    ASSERT_TRUE(properties->resetProperty("title"));
    EXPECT_EQ(editor->text(), QStringLiteral("Quarterly report"));
    EXPECT_EQ(title->text(), editor->text());
    QTest::keyClicks(editor, " - project planning and review notes for the next quarter");
    preview->resize(320, preview->sizeHint().height());
    QApplication::processEvents();
    EXPECT_LE(preview->width(), 320);
    EXPECT_TRUE(title->isTextElided());
    const QRect editorRect(editor->mapTo(preview.get(), QPoint()), editor->size());
    EXPECT_TRUE(preview->rect().contains(editorRect));
    EXPECT_TRUE(sample.fillAvailableWidth);
}

TEST_F(GalleryContentPagesTest, DiffReviewKeepsNotesAndDecisionsOnSeparateChanges)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("diff-view", "diff-view-review", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    using fluent::textfields::DiffView;
    auto* diff = panel->findChild<DiffView*>("reviewDiff");
    auto* accept = panel->findChild<fluent::basicinput::Button*>("reviewAccept");
    auto* reject = panel->findChild<fluent::basicinput::Button*>("reviewReject");
    auto* note = panel->findChild<fluent::textfields::LineEdit*>("reviewNote");
    ASSERT_TRUE(diff && accept && reject && note);
    accept->click();
    ASSERT_TRUE(diff->jumpToNextHunk());
    EXPECT_EQ(note->text(), "TLS required");
    reject->click();
    EXPECT_EQ(diff->hunkReviewState(0), DiffView::ReviewState::Accepted);
    EXPECT_EQ(diff->hunkReviewState(1), DiffView::ReviewState::Rejected);
}

#ifdef FLUENT_QT_HAS_CHART_TOOLS
TEST_F(GalleryContentPagesTest, ChartToolsBookmarksRecoverPeakAcrossRefresh)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("chart-tools-session", "chart-tools-bookmarks", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* chart = panel->findChild<fluent::charts::ChartView*>("bookmarkChart");
    auto* full = panel->findChild<fluent::basicinput::Button*>("bookmarkOverview");
    auto* peak = panel->findChild<fluent::basicinput::Button*>("bookmarkPeak");
    auto* refresh = panel->findChild<fluent::basicinput::Button*>("bookmarkRefresh");
    ASSERT_TRUE(chart && full && peak && refresh);
    EXPECT_EQ(chart->currentRow(), 7);
    full->click();
    EXPECT_TRUE(chart->isAutoRange());
    EXPECT_EQ(chart->seriesCount(), 2);
    refresh->click();
    peak->click();
    EXPECT_EQ(chart->seriesCount(), 1);
    EXPECT_EQ(chart->currentDataId(), "T7");
    EXPECT_EQ(chart->currentRow(), 8);
}

TEST_F(GalleryContentPagesTest, ChartToolsSwitchRestoresVisualsAndKeepsRawExport)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("chart-tools-session", "chart-tools-marks", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* toggle = panel->findChild<fluent::basicinput::ToggleSwitch*>("chartToolsEnabled");
    auto* chart = panel->findChild<fluent::charts::ChartView*>("chartToolsScatter");
    auto* tools = panel->findChild<fluent::charttools::ChartToolsSession*>();
    ASSERT_TRUE(toggle && chart && tools && tools->isActive());
    chart->resize(640, 330);
    const auto marked = chart->exportImage();
    const auto csv = chart->exportCsv();
    ASSERT_FALSE(marked.isNull());
    ASSERT_FALSE(csv.isEmpty());
    const auto choices = panel->findChildren<fluent::basicinput::CheckBox*>();
    ASSERT_EQ(choices.size(), 4);
    for (auto* choice : choices) {
        SCOPED_TRACE(choice->text().toStdString());
        choice->setChecked(false);
        EXPECT_NE(chart->exportImage(), marked);
        toggle->setIsOn(false);
        EXPECT_FALSE(tools->isActive());
        EXPECT_FALSE(choice->isEnabled());
        EXPECT_NE(chart->exportImage(), marked);
        EXPECT_EQ(chart->exportCsv(), csv);
        toggle->setIsOn(true);
        ASSERT_TRUE(tools->isActive());
        EXPECT_TRUE(choice->isEnabled());
        EXPECT_FALSE(choice->isChecked());
        choice->setChecked(true);
        EXPECT_EQ(chart->exportImage(), marked);
    }
}

TEST_F(GalleryContentPagesTest, ChartToolsLinksCanBeDisabledIndividuallyAndReconnected)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("chart-tools-session", "chart-tools-links", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* traffic = panel->findChild<fluent::charts::ChartView*>("toolsTraffic");
    auto* latency = panel->findChild<fluent::charts::ChartView*>("toolsLatency");
    auto* grid = panel->findChild<fluent::collections::DataGrid*>("toolsReadings");
    auto* zoom = panel->findChild<Button*>("toolsZoom");
    auto* reset = panel->findChild<Button*>("toolsReset");
    auto* toggle = panel->findChild<fluent::basicinput::ToggleSwitch*>("chartToolsLinked");
    ASSERT_TRUE(traffic && latency && grid && zoom && reset && toggle);
    QHash<QString, fluent::basicinput::CheckBox*> choices;
    for (auto* choice : panel->findChildren<fluent::basicinput::CheckBox*>())
        choices.insert(choice->text(), choice);
    auto* axis = choices.value("Link X axes");
    auto* brush = choices.value("Brush zoom");
    auto* table = choices.value("Link table");
    ASSERT_TRUE(axis && brush && table);
    grid->setCurrentIndex(grid->model()->index(3, 1));
    EXPECT_EQ(traffic->currentDataId(), "9");
    table->setChecked(false);
    traffic->setCurrentPoint(0, 5);
    EXPECT_EQ(grid->currentIndex().row(), 3);
    table->setChecked(true);
    traffic->setCurrentPoint(0, 7);
    EXPECT_EQ(grid->currentIndex().row(), 5);
    brush->setChecked(false);
    EXPECT_FALSE(zoom->isEnabled());
    brush->setChecked(true);
    axis->setChecked(false);
    zoom->click();
    EXPECT_EQ(traffic->minimumX(), 4);
    EXPECT_TRUE(latency->isAutoRange());
    axis->setChecked(true);
    EXPECT_EQ(latency->maximumX(), 10);
    toggle->setIsOn(false);
    EXPECT_FALSE(zoom->isEnabled());
    traffic->resetXRange();
    EXPECT_EQ(latency->minimumX(), 4);
    grid->setCurrentIndex(grid->model()->index(4, 1));
    EXPECT_EQ(traffic->currentDataId(), "7");
    toggle->setIsOn(true);
    zoom->click();
    EXPECT_EQ(latency->minimumX(), 4);
    reset->click();
    EXPECT_TRUE(traffic->isAutoRange() && latency->isAutoRange());
}

TEST_F(GalleryContentPagesTest, ChartDatasetSwitchPreservesInputAndUpdatesAllOperations)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("chart-dataset", "chart-dataset-transforms", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* toggle = panel->findChild<fluent::basicinput::ToggleSwitch*>("toolsTransform");
    auto* operation = panel->findChild<ComboBox*>("toolsOperation");
    auto* chart = panel->findChild<fluent::charts::ChartView*>("toolsSeries");
    ASSERT_TRUE(toggle && operation && chart && chart->model());
    auto* model = chart->model();
    EXPECT_EQ(model->rowCount(), 16);
    toggle->setIsOn(false);
    EXPECT_FALSE(operation->isEnabled());
    ASSERT_EQ(model->rowCount(), 60);
    const auto raw = chart->exportCsv();
    EXPECT_EQ(model->dataId(2), "3");
    toggle->setIsOn(true);
    operation->setCurrentIndex(1);
    EXPECT_EQ(model->dataId(2), "2");
    operation->setCurrentIndex(2);
    EXPECT_GT(model->rowCount(), 0);
    EXPECT_LT(model->rowCount(), 60);
    ASSERT_EQ(operation->count(), 8);
    for (int index = 3; index < 8; ++index) {
        operation->setCurrentIndex(index);
        ASSERT_EQ(model->rowCount(), 12);
        EXPECT_TRUE(chart->accessibleDescription().contains(operation->currentText()));
    }
    EXPECT_EQ(model->pointAt(5).y(), 4);
    EXPECT_EQ(model->pointAt(6).y(), 5);
    toggle->setIsOn(false);
    EXPECT_EQ(chart->exportCsv(), raw);
}

TEST_F(GalleryContentPagesTest, ChartToolsCoordinatesMeasuredValuesAndTable)
{
    fluent::gallery::GallerySample sample;
    ASSERT_FALSE(findSampleById("scatter-chart", "chart-tools-oven", &sample));
    ASSERT_TRUE(findSampleById("chart-tools-session", "chart-tools-oven", &sample));
    ASSERT_TRUE(sample.codeSnippet.contains("ChartToolsSession"));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* scatter = preview->findChild<fluent::charts::ChartView*>("temperaturePlot");
    auto* power = preview->findChild<fluent::charts::ChartView*>("powerPlot");
    auto* grid = preview->findChild<fluent::collections::DataGrid*>("ovenReadings");
    auto* peak = preview->findChild<fluent::basicinput::Button*>("zoomToPeak");
    auto* reset = preview->findChild<fluent::basicinput::Button*>("resetLinkedRange");
    ASSERT_TRUE(scatter && power && grid && peak && reset);
    ASSERT_TRUE(scatter->model() && power->model());
    EXPECT_EQ(scatter->model()->pointAt(7).y(), 76);
    EXPECT_EQ(power->model()->pointAt(6).y(), 85);
    grid->setCurrentIndex(grid->model()->index(7, 1));
    EXPECT_EQ(scatter->currentDataId(), "7");
    scatter->setCurrentPoint(0, 3);
    EXPECT_EQ(grid->currentIndex().row(), 3);
    peak->click();
    EXPECT_EQ(power->minimumX(), 4);
    EXPECT_EQ(scatter->maximumX(), 10);
    reset->click();
    EXPECT_TRUE(scatter->isAutoRange());
    EXPECT_TRUE(power->isAutoRange());
    auto* toggle = preview->findChild<fluent::basicinput::ToggleSwitch*>("chartToolsOven");
    ASSERT_TRUE(toggle && toggle->isOn());
    peak->click();
    toggle->setIsOn(false);
    EXPECT_FALSE(peak->isEnabled());
    EXPECT_EQ(power->minimumX(), 4);
    scatter->resetXRange();
    EXPECT_EQ(power->minimumX(), 4);
    grid->setCurrentIndex(grid->model()->index(6, 0));
    EXPECT_EQ(scatter->currentDataId(), "3");
    reset->click();
    EXPECT_TRUE(power->isAutoRange());
    toggle->setIsOn(true);
    peak->click();
    EXPECT_EQ(power->maximumX(), 10);
}
#endif

TEST_F(GalleryContentPagesTest, InspectionScatterKeepsBoardAndRejectsLateSnapshot)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("scatter-chart", "scatter-chart-identity", &sample));
    ASSERT_TRUE(sample.codeSnippet.contains("replaceIfCurrent"));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* chart = preview->findChild<fluent::charts::ChartView*>("inspectionChart");
    auto* reorder = preview->findChild<fluent::basicinput::Button*>("reorderSamples");
    auto* late = preview->findChild<fluent::basicinput::Button*>("applyStaleSamples");
    auto* status = preview->findChild<fluent::textfields::Label*>("inspectionStatus");
    ASSERT_TRUE(chart && reorder && late && status);
    EXPECT_EQ(chart->currentRow(), 1);
    EXPECT_FALSE(late->isEnabled());
    reorder->click();
    EXPECT_EQ(chart->currentRow(), 0);
    EXPECT_EQ(chart->currentDataId(), "PCB-042");
    late->click();
    EXPECT_EQ(chart->model()->revision(), 2u);
    EXPECT_TRUE(status->text().contains("Stale update rejected"));
}

TEST_F(GalleryContentPagesTest, ChartPresentationSwitchesWhileStreamingTheSameModel)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("chart-view", "chart-view-types", &sample));
    ASSERT_TRUE(sample.codeSnippet.contains("setOption("));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* chart = preview->findChild<fluent::charts::ChartView*>("chartPresentation");
    auto* type = preview->findChild<fluent::basicinput::ComboBox*>("chartType");
    auto* toggle = preview->findChild<fluent::basicinput::CheckBox*>("chartReadoutToggle");
    auto* append = preview->findChild<fluent::basicinput::Button*>("chartAppendBatch");
    ASSERT_TRUE(chart && type && toggle && append);
    auto* model = chart->model();
    ASSERT_NE(model, nullptr);
    chart->setCurrentPoint(0, 1);
    const int rows = model->rowCount();
    type->setCurrentIndex(0);
    EXPECT_EQ(chart->chartType(), fluent::charts::ChartView::Line);
    append->click();
    toggle->click();
    type->setCurrentIndex(2);
    EXPECT_EQ(chart->chartType(), fluent::charts::ChartView::Bar);
    EXPECT_EQ(chart->model(), model);
    EXPECT_EQ(chart->currentRow(), 1);
    EXPECT_EQ(model->rowCount(), rows + 3);
    EXPECT_FALSE(chart->option().readoutEnabled);
    EXPECT_TRUE(chart->currentPointText().contains("00:00:01.000Z"));
}

TEST_F(GalleryContentPagesTest, PropertyWorkbenchEditsResetsAndExportsAcrossWidths)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("property-panel"), QStringLiteral("property-panel-chart-workbench"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* properties = preview->findChild<fluent::layout::PropertyPanel*>();
    auto* chart = preview->findChild<fluent::charts::ChartView*>();
    auto* scope = preview->findChild<fluent::basicinput::ComboBox*>("chartExportScope");
    ASSERT_TRUE(properties);
    ASSERT_TRUE(chart);
    ASSERT_TRUE(scope);
    auto* number = qobject_cast<fluent::textfields::NumberBox*>(properties->editor("maximum"));
    ASSERT_TRUE(number);
    preview->resize(1000, 650);
    preview->show();
    QApplication::processEvents();
    number->setValue(120);
    EXPECT_DOUBLE_EQ(chart->maximumY(), 120);
    properties->resetProperty("maximum");
    EXPECT_DOUBLE_EQ(chart->maximumY(), 80);
    auto* color = properties->findChild<fluent::basicinput::ColorPicker*>("propertyColor_accent");
    ASSERT_TRUE(color);
    color->setColor(QColor("#c24531"));
    EXPECT_EQ(chart->themeColors().accentDefault, QColor("#c24531"));
    properties->resetProperty("accent");
    EXPECT_EQ(chart->themeColors().accentDefault, QColor("#0078d4"));
    scope->setCurrentIndex(1);
    auto* rangeSummary = preview->findChild<fluent::textfields::Label*>("chartWorkbenchStatus");
    ASSERT_NE(rangeSummary, nullptr);
    const QString rangeText = rangeSummary->text();
    chart->dataCopied(true);
    auto* feedback = preview->findChild<fluent::status_info::Toast*>();
    ASSERT_NE(feedback, nullptr);
    EXPECT_EQ(feedback->message(), QStringLiteral("Data copied"));
    EXPECT_EQ(rangeSummary->text(), rangeText);
    EXPECT_EQ(chart->exportCsv(true).count('\n'), 5);
    EXPECT_EQ(chart->exportCsv().count('\n'), 8);
    EXPECT_FALSE(chart->exportPng(2).isEmpty());
    EXPECT_NE(chart->model()->parent(), chart);
    for (const int width : {1000, 420, 1000}) {
        preview->resize(width, width < 760 ? 1000 : 650);
        QApplication::processEvents();
        EXPECT_EQ(properties->editor("maximum"), number);
        const QRect chartRect(chart->mapTo(preview.get(), QPoint()), chart->size());
        const QRect propertiesRect(properties->mapTo(preview.get(), QPoint()), properties->size());
        EXPECT_TRUE(preview->rect().contains(chartRect));
        EXPECT_TRUE(preview->rect().contains(propertiesRect));
        EXPECT_FALSE(chartRect.intersects(propertiesRect));
        EXPECT_DOUBLE_EQ(chart->maximumY(), 80);
    }
    EXPECT_TRUE(sample.codeSnippet.contains("exportCsv"));
    EXPECT_TRUE(sample.codeSnippet.contains("setProperties"));
    EXPECT_EQ(sample.sourceFiles.size(), 1);
}

TEST_F(GalleryContentPagesTest, CopyFeedbackUsesOneToastWithoutAddingResultRows)
{
    using fluent::status_info::Toast;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("chart-view", "chart-view-export", &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(800, 420);
    preview->show();
    QApplication::processEvents();
    auto* chart = preview->findChild<fluent::charts::ChartView*>("chartExportPreview");
    ASSERT_NE(chart, nullptr);
    const int rows = preview->layout()->count();
    EXPECT_EQ(rows, 2);
    chart->imageCopied(true);
    auto* toast = preview->findChild<Toast*>();
    ASSERT_NE(toast, nullptr);
    EXPECT_EQ(toast->message(), QStringLiteral("Image copied"));
    EXPECT_EQ(toast->severity(), Toast::Success);
    EXPECT_EQ(toast->duration(), 2200);
    QWidget* focus = QApplication::focusWidget();
    chart->dataCopied(false);
    EXPECT_EQ(preview->findChildren<Toast*>().size(), 1);
    EXPECT_EQ(preview->findChild<Toast*>(), toast);
    EXPECT_EQ(toast->severity(), Toast::Warning);
    EXPECT_EQ(toast->duration(), 4500);
    EXPECT_TRUE(toast->message().contains("Try again"));
    EXPECT_EQ(QApplication::focusWidget(), focus);
    EXPECT_EQ(preview->layout()->count(), rows);
    EXPECT_TRUE(sample.codeSnippet.contains("showOrUpdateToast"));
}

TEST_F(GalleryContentPagesTest, FlipViewLongAlbumSynchronizesPositionAndSlider)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("flip-view", "flip-view-long-album", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* album = panel->findChild<fluent::collections::FlipView*>();
    auto* slider = panel->findChild<fluent::basicinput::Slider*>();
    ASSERT_TRUE(album && slider);
    ASSERT_EQ(album->pageCount(), 30);
    EXPECT_TRUE(album->isDragToFlipEnabled());
    EXPECT_TRUE(album->showPageIndicator());
    slider->setValue(30);
    EXPECT_EQ(album->currentIndex(), 29);
    album->setCurrentIndex(0);
    EXPECT_EQ(slider->value(), 1);
}

TEST_F(GalleryContentPagesTest, BatchEditValidatesHiddenOrdersBeforeApply)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-batch-edit", &sample));
    ASSERT_EQ(sample.sourceFiles.size(), 1);
    EXPECT_EQ(sample.sourceFiles.first().code, sample.codeSnippet);
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* grid = panel->findChild<fluent::collections::DataGrid*>("batchGrid");
    auto* scope = panel->findChild<ComboBox*>("batchScope");
    auto* paste = panel->findChild<Button*>("batchPaste");
    auto* apply = panel->findChild<Button*>("batchApply");
    auto* discard = panel->findChild<Button*>("batchDiscard");
    auto* error = panel->findChild<Button*>("batchFindError");
    auto* review = panel->findChild<fluent::textfields::Label*>("batchReview");
    auto* drafts = panel->findChild<fluent::collections::DataGridEditModel*>();
    ASSERT_TRUE(grid && scope && paste && apply && discard && error && review && drafts);
    ASSERT_NE(drafts->sourceModel(), nullptr);
    const auto dock = drafts->sourceModel()->index(1, 3);
    QSignalSpy writes(drafts->sourceModel(), &QAbstractItemModel::dataChanged);
    paste->click();
    EXPECT_EQ(drafts->pendingCount(), 3);
    EXPECT_TRUE(review->text().contains("10 → 21"));
    scope->setCurrentIndex(1);
    EXPECT_EQ(grid->model()->rowCount(), 2);
    EXPECT_FALSE(apply->isEnabled());
    EXPECT_TRUE(error->isEnabled());
    discard->click();
    EXPECT_EQ(writes.count(), 0);
    EXPECT_EQ(drafts->pendingCount(), 0);
    EXPECT_EQ(dock.data().toString(), "10");
    paste->click();
    scope->setCurrentIndex(1);
    error->click();
    EXPECT_EQ(scope->currentIndex(), 0);
    EXPECT_EQ(grid->currentIndex(), grid->model()->index(1, 3));
    ASSERT_TRUE(grid->model()->setData(grid->currentIndex(), "11"));
    EXPECT_EQ(writes.count(), 0);
    EXPECT_TRUE(apply->isEnabled());
    apply->click();
    EXPECT_EQ(dock.data().toString(), "11");
    EXPECT_EQ(drafts->pendingCount(), 0);
    EXPECT_FALSE(discard->isEnabled());
}

TEST_F(GalleryContentPagesTest, BatchEditTracksRealPasteAndRechecksRefreshedValues)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-batch-edit", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* grid = panel->findChild<fluent::collections::DataGrid*>("batchGrid");
    auto* drafts = panel->findChild<fluent::collections::DataGridEditModel*>();
    auto* review = panel->findChild<fluent::textfields::Label*>("batchReview");
    const auto button = [&](const QString& id) { return panel->findChild<Button*>(id); };
    auto* apply = button("batchApply");
    auto* undo = button("batchUndo");
    auto* redo = button("batchRedo");
    auto* stock = button("batchStock");
    auto* remote = button("batchRemote");
    auto* latest = button("batchLatest");
    auto* keep = button("batchKeep");
    ASSERT_TRUE(grid && drafts && review && apply && undo && redo && stock && remote && latest && keep);
    auto* source = drafts->sourceModel();
    const auto keyboard = drafts->index(0, 3);
    const auto original = source->index(0, 3);
    ASSERT_TRUE(drafts->setData(keyboard, "10"));
    ASSERT_EQ(grid->pasteText("14\n11\n21\n7\n5", grid->model()->index(0, 3)), 4);
    EXPECT_TRUE(review->text().contains("4 accepted, 1 skipped, 0 rejected"));
    undo->click();
    EXPECT_EQ(drafts->pendingCount(), 1);
    EXPECT_EQ(keyboard.data().toString(), "10");
    redo->click();
    EXPECT_EQ(drafts->pendingCount(), 4);
    EXPECT_EQ(original.data().toString(), "8");
    ASSERT_TRUE(apply->isEnabled());
    stock->click();
    EXPECT_FALSE(apply->isEnabled());
    EXPECT_FALSE(undo->isEnabled());
    EXPECT_TRUE(review->text().contains("enter 1–9"));
    apply->click();
    EXPECT_EQ(original.data().toString(), "8");
    stock->click();
    remote->click();
    EXPECT_FALSE(apply->isEnabled());
    EXPECT_TRUE(drafts->hasConflict(keyboard));
    EXPECT_TRUE(review->text().contains("latest 9"));
    EXPECT_FALSE(keep->isHidden());
    EXPECT_TRUE(grid->model()->index(0, 3).data(Qt::FontRole).value<QFont>().underline());
    latest->click();
    EXPECT_EQ(drafts->pendingCount(), 3);
    EXPECT_EQ(keyboard.data().toString(), "9");
    ASSERT_TRUE(drafts->setData(keyboard, "14"));
    remote->click();
    keep->click();
    EXPECT_FALSE(drafts->hasConflict(keyboard));
    EXPECT_EQ(drafts->originalValue(keyboard).toString(), "8");
    EXPECT_EQ(keyboard.data().toString(), "14");
    EXPECT_TRUE(apply->isEnabled());
    apply->click();
    EXPECT_EQ(original.data().toString(), "14");
    EXPECT_FALSE(undo->isEnabled());
    EXPECT_FALSE(redo->isEnabled());
}

TEST_F(GalleryContentPagesTest, BatchEditDoesNotRebaseOldDraftsThroughUndo)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-batch-edit", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* drafts = panel->findChild<fluent::collections::DataGridEditModel*>();
    auto* undo = panel->findChild<Button*>("batchUndo");
    auto* keep = panel->findChild<Button*>("batchKeep");
    ASSERT_TRUE(drafts && undo && keep);
    const auto keyboard = drafts->index(0, 3);
    const auto dock = drafts->index(1, 3);
    ASSERT_TRUE(drafts->setData(keyboard, "42"));
    ASSERT_TRUE(drafts->setData(dock, "11"));
    ASSERT_TRUE(drafts->sourceModel()->setData(drafts->mapToSource(dock), "9"));
    EXPECT_TRUE(drafts->hasConflict(dock));
    EXPECT_FALSE(keep->isHidden());
    ASSERT_TRUE(drafts->setData(keyboard, "13"));
    ASSERT_TRUE(drafts->setData(dock, "9"));
    EXPECT_FALSE(undo->isEnabled());
    undo->click();
    EXPECT_EQ(drafts->pendingCount(), 1);
    EXPECT_EQ(keyboard.data().toString(), "13");
    EXPECT_EQ(dock.data().toString(), "9");
}

TEST_F(GalleryContentPagesTest, BatchEditAbortsUndoIfSourceChangesDuringRestore)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-batch-edit", &sample));
    for (int restored : {0, 1}) {
        SCOPED_TRACE(restored);
        std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
        auto* drafts = panel->findChild<fluent::collections::DataGridEditModel*>();
        auto* undo = panel->findChild<Button*>("batchUndo");
        auto* redo = panel->findChild<Button*>("batchRedo");
        auto* apply = panel->findChild<Button*>("batchApply");
        auto* review = panel->findChild<fluent::textfields::Label*>("batchReview");
        ASSERT_TRUE(drafts && undo && redo && apply && review);
        ASSERT_TRUE(drafts->setData(drafts->index(0, 3), "14"));
        ASSERT_TRUE(drafts->setData(drafts->index(1, 3), "11"));
        ASSERT_TRUE(drafts->setData(drafts->index(0, 3), "16"));
        QObject::connect(drafts, &fluent::collections::DataGridEditModel::pendingChangesChanged, panel.get(),
            [drafts, restored] {
                if (drafts->pendingCount() == restored)
                    drafts->sourceModel()->setData(drafts->sourceModel()->index(restored, 3), "9");
            });
        undo->click();
        EXPECT_EQ(drafts->pendingCount(), restored);
        EXPECT_EQ(drafts->index(restored, 3).data().toString(), "9");
        EXPECT_FALSE(undo->isEnabled());
        EXPECT_FALSE(redo->isEnabled());
        EXPECT_EQ(apply->isEnabled(), restored != 0);
        EXPECT_TRUE(review->text().contains("Undo/redo stopped"));
    }
}

TEST_F(GalleryContentPagesTest, BatchEditRetainsUnwrittenDraftsOnMidCommitRefresh)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-batch-edit", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* grid = panel->findChild<fluent::collections::DataGrid*>("batchGrid");
    auto* drafts = panel->findChild<fluent::collections::DataGridEditModel*>();
    auto* review = panel->findChild<fluent::textfields::Label*>("batchReview");
    auto* apply = panel->findChild<Button*>("batchApply");
    ASSERT_TRUE(grid && drafts && review && apply);
    auto* source = drafts->sourceModel();
    ASSERT_EQ(grid->pasteText("14\n11", grid->model()->index(0, 3)), 2);
    QObject::connect(source, &QAbstractItemModel::dataChanged, panel.get(), [source](const QModelIndex& first) {
        if (first.row() == 0 && first.column() == 3)
            source->setData(source->index(1, 2), "10");
    });
    apply->click();
    EXPECT_EQ(source->index(0, 3).data().toString(), "14");
    EXPECT_EQ(source->index(1, 3).data().toString(), "10");
    EXPECT_EQ(drafts->pendingCount(), 1);
    EXPECT_TRUE(review->text().contains("1 written, 1 pending"));
    EXPECT_FALSE(apply->isEnabled());
}

TEST_F(GalleryContentPagesTest, BatchEditClosingWithPendingChangesReleasesModelsQuietly)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid", "data-grid-batch-edit", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    ASSERT_NE(panel, nullptr);
    QPointer<fluent::collections::DataGridEditModel> drafts =
        panel->findChild<fluent::collections::DataGridEditModel*>();
    auto* paste = panel->findChild<Button*>("batchPaste");
    ASSERT_TRUE(drafts && paste);
    QPointer<QAbstractItemModel> source = drafts->sourceModel();
    ASSERT_FALSE(source.isNull());
    QSignalSpy writes(source.data(), &QAbstractItemModel::dataChanged);
    panel->show();
    paste->click();
    ASSERT_EQ(drafts->pendingCount(), 3);
    QSignalSpy changes(drafts.data(), &fluent::collections::DataGridEditModel::pendingChangesChanged);
    panel.reset();
    EXPECT_TRUE(drafts.isNull());
    EXPECT_TRUE(source.isNull());
    EXPECT_EQ(writes.count(), 0);
    EXPECT_EQ(changes.count(), 0);
}

TEST_F(GalleryContentPagesTest, NamedProjectViewsRestoreSearchAndColumns)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid-tool-bar", "data-grid-tool-bar-basic", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* bar = panel->findChild<fluent::layout::DataGridToolBar*>();
    auto* views = panel->findChild<ComboBox*>("dataGridViews");
    auto* name = panel->findChild<LineEdit*>("dataGridViewName");
    auto* save = panel->findChild<Button*>("dataGridSaveView");
    auto* remove = panel->findChild<Button*>("dataGridDeleteView");
    ASSERT_TRUE(bar && bar->dataGrid() && views && name && save && remove);
    panel->resize(758, 614);
    panel->show();
    QApplication::processEvents();
    views->setCurrentIndex(views->findText("In review"));
    EXPECT_EQ(bar->dataGrid()->model()->rowCount(), 3);
    EXPECT_EQ(bar->dataGrid()->horizontalScrollBar()->maximum(), 0);
    bar->dataGrid()->setColumnWidth(1, 148);
    bar->setSearchText("Aurora");
    bar->dataGrid()->setColumnVisible(3, false);
    name->setText("待复核");
    save->click();
    ASSERT_TRUE(bar->viewNames().contains("待复核"));
    views->setCurrentIndex(views->findText("All projects"));
    EXPECT_EQ(bar->dataGrid()->model()->rowCount(), 8);
    EXPECT_TRUE(bar->dataGrid()->isColumnVisible(3));
    views->setCurrentIndex(views->findText("待复核"));
    EXPECT_EQ(bar->searchText(), "Aurora");
    EXPECT_EQ(bar->dataGrid()->model()->rowCount(), 1);
    EXPECT_EQ(bar->dataGrid()->columnWidth(1), 148);
    EXPECT_FALSE(bar->dataGrid()->isColumnVisible(3));
    remove->click();
    EXPECT_FALSE(bar->viewNames().contains("待复核"));
    EXPECT_EQ(bar->dataGrid()->model()->rowCount(), 1);
}

TEST_F(GalleryContentPagesTest, ProjectSelectionSurvivesFilteringAndKeepsHiddenRowsOutOfBatchEdits)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid-tool-bar", "data-grid-tool-bar-basic", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* bar = panel->findChild<fluent::layout::DataGridToolBar*>();
    auto* views = panel->findChild<ComboBox*>("dataGridViews");
    auto* summary = panel->findChild<fluent::textfields::Label*>("dataGridSummary");
    auto* include = panel->findChild<fluent::basicinput::CheckBox*>("dataGridIncludeHidden");
    auto* prioritize = panel->findChild<Button*>("dataGridPrioritize");
    auto* clear = panel->findChild<Button*>("dataGridClearSelection");
    ASSERT_TRUE(bar && bar->dataGrid() && views && summary && include && prioritize && clear);
    auto* grid = bar->dataGrid();
    auto* proxy = qobject_cast<QSortFilterProxyModel*>(grid->model());
    ASSERT_TRUE(proxy && proxy->sourceModel());
    auto* source = proxy->sourceModel();
    auto* selection = grid->selectionModel();
    for (int row : {0, 3})
        selection->select(proxy->index(row, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    ASSERT_EQ(selection->selectedRows().size(), 3);
    views->setCurrentIndex(views->findText("In review"));
    ASSERT_EQ(selection->selectedRows().size(), 2);
    EXPECT_TRUE(summary->text().contains("3 selected · 1 hidden"));
    EXPECT_TRUE(include->isEnabled());
    EXPECT_FALSE(include->isChecked());
    prioritize->click();
    EXPECT_EQ(source->index(3, 3).data().toInt(), 1);
    EXPECT_EQ(source->index(2, 3).data().toInt(), 3);
    include->click();
    prioritize->click();
    EXPECT_EQ(source->index(2, 3).data().toInt(), 1);
    EXPECT_FALSE(include->isChecked());
    EXPECT_EQ(source->index(1, 3).data().toInt(), 2);
    bar->setSearchText("no matches");
    EXPECT_EQ(proxy->rowCount(), 0);
    EXPECT_FALSE(prioritize->isEnabled());
    EXPECT_TRUE(summary->text().contains("3 selected · 3 hidden"));
    ASSERT_TRUE(source->setData(source->index(2, 0), "Canvas renamed"));
    grid->sortByColumn(0, Qt::DescendingOrder);
    views->setCurrentIndex(views->findText("All projects"));
    EXPECT_EQ(selection->selectedRows().size(), 3);
    for (int row : {0, 2, 3})
        EXPECT_TRUE(selection->isSelected(proxy->mapFromSource(source->index(row, 0))));
    EXPECT_FALSE(include->isEnabled());
    bar->setSearchText("Aurora");
    ASSERT_TRUE(source->removeRow(2));
    EXPECT_TRUE(summary->text().contains("2 selected · 1 hidden"));
    clear->click();
    bar->setSearchText({});
    EXPECT_TRUE(selection->selectedRows().isEmpty());
    EXPECT_FALSE(clear->isEnabled());
}

TEST_F(GalleryContentPagesTest, CommandStepsOnlyRunTheSelectedLeaf)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("command-palette", "command-palette-steps", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* open = panel->findChild<Button*>("commandStepsOpen");
    auto* palette = panel->findChild<fluent::menus_toolbars::CommandPalette*>("commandStepsPalette");
    auto* result = panel->findChild<fluent::textfields::Label*>("commandStepsResult");
    ASSERT_TRUE(open && palette && result);
    palette->setAnimationEnabled(false);
    panel->resize(740, 520);
    panel->show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(panel.get()));
    open->click();
    ASSERT_TRUE(palette->triggerCurrent());
    palette->setQuery("json");
    ASSERT_TRUE(palette->triggerCurrent());
    EXPECT_EQ(palette->currentPath().size(), 2);
    EXPECT_EQ(result->text(), "Choose a format and scope.");
    ASSERT_TRUE(palette->goBack());
    EXPECT_EQ(palette->query(), "json");
    ASSERT_TRUE(palette->triggerCurrent());
    palette->setQuery("All rows");
    ASSERT_TRUE(palette->triggerCurrent());
    EXPECT_EQ(result->text(), "JSON / All rows");
    EXPECT_FALSE(palette->isOpen());
}

TEST_F(GalleryContentPagesTest, SaveViewFeedbackPreservesTheSelectionSummary)
{
    using fluent::status_info::Toast;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("data-grid-tool-bar", "data-grid-tool-bar-basic", &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* summary = preview->findChild<fluent::textfields::Label*>("dataGridSummary");
    auto* save = preview->findChild<fluent::basicinput::Button*>("dataGridSaveView");
    auto* restore = preview->findChild<fluent::basicinput::Button*>("dataGridRestoreView");
    ASSERT_TRUE(summary && save && restore);
    const QString before = summary->text();
    save->click();
    auto* toast = preview->findChild<Toast*>();
    ASSERT_NE(toast, nullptr);
    EXPECT_EQ(toast->message(), QStringLiteral("View saved for this demo"));
    EXPECT_EQ(summary->text(), before);
    restore->click();
    EXPECT_EQ(toast->message(), QStringLiteral("View restored"));
    EXPECT_TRUE(summary->text().contains("projects"));
    EXPECT_EQ(preview->findChildren<Toast*>().size(), 1);
}

TEST_F(GalleryContentPagesTest, Contract_PointerRegionOverlayRestoresLabelHitTargets)
{
    using fluent::basicinput::CheckBox;
    using fluent::diagnostics::Inspector;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("checkbox", "checkbox-hit-regions", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* check = panel->findChild<CheckBox*>("regionTarget");
    auto* radio = panel->findChild<fluent::basicinput::RadioButton*>();
    auto* toggle = panel->findChild<CheckBox*>("regionToggle");
    auto* cover = panel->findChild<CheckBox*>("regionCover");
    ASSERT_TRUE(check && radio && toggle && cover);
    panel->resize(460, panel->sizeHint().height());
    panel->show();
    QApplication::processEvents();
    ASSERT_TRUE(toggle->isChecked());
    const QList<QAbstractButton*> targets{check, radio};
    for (auto* button : targets) {
        const auto regions = Inspector::hitRegions(button);
        EXPECT_FALSE(regions.value("inactive").toArray().isEmpty());
        EXPECT_TRUE(regions.value("unreachable_label").toArray().isEmpty());
    }
    cover->click();
    for (const auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        panel->setLayoutDirection(direction);
        QApplication::processEvents();
        for (auto* button : targets) {
            auto* blocker = button->findChild<QWidget*>("regionObstruction");
            ASSERT_TRUE(blocker && blocker->isVisible());
            const auto regions = Inspector::hitRegions(button);
            const auto labels = regions.value("label").toArray();
            ASSERT_FALSE(labels.isEmpty());
            const auto label = labels.first().toObject();
            const int last = label["x"].toInt() + (direction == Qt::RightToLeft ? 0 : label["width"].toInt() - 1);
            EXPECT_EQ(button->childAt(last, button->height() / 2), blocker);
            EXPECT_FALSE(regions.value("unreachable_label").toArray().isEmpty());
        }
    }
    QTest::keyClick(toggle, Qt::Key_Space);
    EXPECT_FALSE(cover->isEnabled());
    EXPECT_FALSE(cover->isChecked());
    for (auto* button : targets) {
        auto* blocker = button->findChild<QWidget*>("regionObstruction");
        ASSERT_TRUE(blocker && blocker->isHidden());
        EXPECT_TRUE(Inspector::hitRegions(button).value("unreachable_label").toArray().isEmpty());
        const QPoint end = blocker->geometry().center();
        EXPECT_EQ(panel->childAt(button->mapTo(panel.get(), end)), button);
        QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, end);
        EXPECT_TRUE(button->isChecked());
    }
}

TEST_F(GalleryContentPagesTest, PreviewLinksEncodeOnlyTheSelectedPresetWithoutOpeningTheBrowser)
{
    using fluent::basicinput::HyperlinkButton;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("hyperlink-button", "hyperlink-button-preview-links", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* preview = panel->findChild<Button*>("previewPreset");
    auto* playground = panel->findChild<HyperlinkButton*>("previewPlaygroundLink");
    auto* studio = panel->findChild<HyperlinkButton*>("previewStudioLink");
    auto* audit = panel->findChild<HyperlinkButton*>("previewAuditLink");
    ASSERT_TRUE(preview && playground && studio && audit);
    QSignalSpy activated(playground, &QAbstractButton::clicked);
    QSignalSpy auditActivated(audit, &QAbstractButton::clicked);
    const auto original = playground->url();
    for (bool review : {true, false}) {
        const auto url = playground->url();
        EXPECT_EQ(url.adjusted(QUrl::RemoveFragment).toString(),
            "https://calvinhxx.github.io/Fluent-Qt/api/button/?playground=1");
        EXPECT_EQ(studio->url().toString(),
            "https://calvinhxx.github.io/Fluent-Qt/studio/?template=device-monitor&intro=0");
        EXPECT_EQ(audit->url().toString(),
            "https://calvinhxx.github.io/Fluent-Qt/studio/?template=device-monitor&intro=0&audit=1");
        const QString prefix = QStringLiteral("preview=v1.");
        ASSERT_TRUE(url.fragment().startsWith(prefix));
        const auto token = url.fragment().mid(prefix.size()).toLatin1();
        EXPECT_FALSE(token.contains('='));
        const auto payload = QJsonDocument::fromJson(QByteArray::fromBase64(token, QByteArray::Base64UrlEncoding));
        const QJsonObject values{{"text", review ? "Review" : "Continue"},
            {"fluentStyle", review ? "Accent" : "Standard"}};
        const QJsonObject expected{{"route", "button"}, {"sample", "button-styles"}, {"state", "styles"}, {"target", 1},
            {"theme", review ? "dark" : "light"}, {"language", review ? "cpp" : "python"}, {"width", 900},
            {"height", 650}, {"values", values}};
        EXPECT_EQ(payload.object(), expected);
        EXPECT_EQ(preview->text(), values.value("text").toString());
        EXPECT_EQ(preview->fluentStyle(), review ? Button::Accent : Button::Standard);
        preview->click();
    }
    EXPECT_EQ(playground->url(), original);
    EXPECT_EQ(activated.count(), 0);
    EXPECT_EQ(auditActivated.count(), 0);
}

TEST_F(GalleryContentPagesTest, FileSamplesKeepEntryAndModelIndependent)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("file-drop-zone"), QStringLiteral("file-drop-zone-workspace"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* drop = preview->findChild<fluent::basicinput::FileDropZone*>();
    auto* files = preview->findChild<fluent::collections::FileListView*>();
    ASSERT_NE(drop, nullptr);
    ASSERT_NE(files, nullptr);
    EXPECT_TRUE(files->property("fluentPreserveParentSurface").toBool());
    EXPECT_TRUE(files->viewport()->property("fluentPreserveParentSurface").toBool());
    ASSERT_NE(files->model(), nullptr);
    EXPECT_NE(files->model()->parent(), files);
    EXPECT_NE(files->model()->parent(), drop);
    EXPECT_EQ(files->model()->rowCount(), 3);
    files->removeRequested(files->model()->index(0, 0));
    EXPECT_EQ(files->model()->rowCount(), 2);
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("browseRequested")));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("filesDropped")));
}

TEST_F(GalleryContentPagesTest, FileQueueAcceptsPartialBatchesAndRecoversOnlyWaitingRows)
{
    using Files = fluent::collections::FileListView;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("file-drop-zone", "file-drop-zone-workspace", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* drop = panel->findChild<fluent::basicinput::FileDropZone*>();
    auto* files = panel->findChild<Files*>("selectedFiles");
    auto* demo = panel->findChild<Button*>("fileQueueDemo");
    auto* retry = panel->findChild<Button*>("fileQueueRetry");
    auto* remove = panel->findChild<Button*>("fileQueueRemove");
    auto* summary = panel->findChild<fluent::textfields::Label*>("fileQueueSummary");
    ASSERT_TRUE(drop && files && files->model() && demo && retry && remove && summary);
    auto* model = files->model();
    EXPECT_TRUE(drop->errorMessage().isEmpty());
    demo->click();
    ASSERT_EQ(model->rowCount(), 8);
    EXPECT_TRUE(summary->text().contains("5 accepted · 0 slots left · 3 rejected (1 waiting)"));
    EXPECT_EQ(model->index(4, 0).data(Files::StatusRole).toInt(), Files::Rejected);
    EXPECT_TRUE(model->index(5, 0).data(Files::MetadataRole).toString().contains("Possible duplicate"));
    EXPECT_TRUE(model->index(7, 0).data(Files::RetryableRole).toBool());
    EXPECT_FALSE(retry->isEnabled());
    files->removeRequested(model->index(0, 0));
    EXPECT_TRUE(retry->isEnabled());
    retry->click();
    EXPECT_FALSE(retry->isEnabled());
    EXPECT_EQ(model->index(6, 0).data(Files::StatusRole).toInt(), Files::Ready);
    EXPECT_FALSE(model->index(6, 0).data(Files::RetryableRole).toBool());
    EXPECT_TRUE(summary->text().contains("2 rejected"));
    EXPECT_FALSE(drop->errorMessage().isEmpty());
    remove->click();
    EXPECT_EQ(model->rowCount(), 5);
    EXPECT_EQ(model->index(0, 0).data(Files::StatusRole).toInt(), Files::Uploading);
    EXPECT_TRUE(drop->errorMessage().isEmpty());
    EXPECT_FALSE(remove->isEnabled());
}

TEST_F(GalleryContentPagesTest, RetryFailedTransfersPreservesCompletedAndInFlightProgress)
{
    using Files = fluent::collections::FileListView;
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("file-list-view", "file-list-view-basic", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* files = panel->findChild<Files*>("fileList");
    auto* retry = panel->findChild<Button*>("retryFailedTransfers");
    auto* advance = panel->findChild<Button*>("advanceTransfer");
    auto* summary = panel->findChild<fluent::textfields::Label*>("transferSummary");
    ASSERT_TRUE(files && files->model() && retry && advance && summary);
    auto* model = files->model();
    files->retryRequested(model->index(2, 0));
    advance->click();
    retry->click();
    EXPECT_FALSE(retry->isEnabled());
    EXPECT_EQ(model->index(0, 0).data(Files::StatusRole).toInt(), Files::Ready);
    EXPECT_NEAR(model->index(1, 0).data(Files::ProgressRole).toDouble(), 0.81, 1e-5);
    EXPECT_NEAR(model->index(2, 0).data(Files::ProgressRole).toDouble(), 0.19, 1e-5);
    EXPECT_TRUE(summary->text().contains("3 uploading · 0 failed"));
    for (int i = 0; i < 6; ++i)
        advance->click();
    EXPECT_TRUE(summary->text().contains("4 ready"));
    EXPECT_FALSE(advance->isEnabled());
}

TEST_F(GalleryContentPagesTest, EverySampleHasCppAndGeneratedPythonTeachingSource)
{
    int auditedSamples = 0;
    int pythonSamples = 0;
    for (const auto& category : galleryComponentCatalog()) {
        for (const auto& component : category.components) {
            const auto reference = galleryComponentReference(component.id);
            ASSERT_TRUE(reference.isValid()) << component.id.toStdString();
            const QString expectedType = reference.qualifiedType.section(QStringLiteral("::"), -1);
            ASSERT_FALSE(expectedType.isEmpty()) << component.id.toStdString();

            const auto samples = fluent::gallery::gallerySamplesForRoute(component.id);
            ASSERT_FALSE(samples.isEmpty()) << component.id.toStdString();
            QStringList codeSampleIds;
            for (const auto& sample : samples) {
                SCOPED_TRACE(QStringLiteral("route=%1 sample=%2").arg(component.id, sample.id).toStdString());
                EXPECT_TRUE(sample.codeSnippet.contains(expectedType))
                    << "The code block must name the component demonstrated by its route: "
                    << expectedType.toStdString();
                EXPECT_TRUE(sample.codeSnippet.contains(QLatin1Char(';')))
                    << "Gallery source blocks are C++ statements, not pseudocode or QML";
                EXPECT_FALSE(sample.codeSnippet.contains(QStringLiteral("import QtQuick")));
                if (component.id == QStringLiteral("qml-view")) {
                    EXPECT_TRUE(std::any_of(sample.sourceFiles.cbegin(), sample.sourceFiles.cend(),
                        [](const fluent::gallery::GallerySourceFile& file) {
                            return file.language == QStringLiteral("qml") && file.name.endsWith(QStringLiteral(".qml"))
                                && file.code.contains(QStringLiteral("import QtQuick"));
                        }))
                        << "QML belongs in a separate named source file";
                }
                EXPECT_FALSE(sample.codeSnippet.contains(QStringLiteral("import QtQuick.Controls")));
                EXPECT_FALSE(galleryPythonSnippet(component.id, sample.id).isEmpty());
                ++pythonSamples;

                std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
                ASSERT_NE(preview, nullptr);
                if (component.id == QStringLiteral("toast") && sample.id == QStringLiteral("toast-feedback")) {
                    auto* trigger = preview->findChild<Button*>(QStringLiteral("feedback0"));
                    ASSERT_NE(trigger, nullptr);
                    trigger->click();
                    auto* toast = preview->findChild<fluent::status_info::Toast*>(QStringLiteral("feedbackToast"));
                    ASSERT_NE(toast, nullptr);
                    EXPECT_TRUE(toast->isOpen());
                    EXPECT_TRUE(toast->isClosable());
                    EXPECT_EQ(toast->message(), QStringLiteral("Changes saved"));
                }
                // The 1.x Particles namespace aliases the established layout meta-object.
                const QByteArray qualifiedType = component.id == QStringLiteral("particle-backdrop")
                    ? QByteArray(fluent::particles::ParticleBackdrop::staticMetaObject.className())
                    : reference.qualifiedType.toUtf8();
                if (sample.id == QStringLiteral("drawer-view-backdrop-effects")) {
                    auto* trigger = preview->findChild<Button*>(QStringLiteral("Gallery.Drawer.OpenEffects"));
                    ASSERT_NE(trigger, nullptr);
                    trigger->click();
                }
                bool previewContainsType = preview->inherits(qualifiedType.constData());
                if (!previewContainsType) {
                    const auto descendants = preview->findChildren<QObject*>();
                    previewContainsType = std::any_of(descendants.cbegin(), descendants.cend(),
                        [&qualifiedType](QObject* object) {
                            return object && object->inherits(qualifiedType.constData());
                        });
                }
                // Dialog/flyout/tooltip samples create their transient surface
                // only after the trigger is invoked; managed Toast samples do
                // the same through showToast() or showOrUpdateToast(). Window
                // samples intentionally render an embedded chrome simulation
                // instead of nesting a top-level window. All other routes must
                // carry their public component in the initial live preview tree.
                // zh_CN: 对话框、浮层、提示以及托管 Toast 堆叠示例会在触发后创建瞬态表面；
                // Window 示例使用嵌入式 chrome 模拟，避免嵌套顶层窗口。
                const bool deferredPreview = category.id == QStringLiteral("dialogs-flyouts")
                    || component.id == QStringLiteral("web-view") || component.id == QStringLiteral("tooltip")
                    || (component.id == QStringLiteral("toast")
                        && (sample.id == QStringLiteral("toast-stacking")
                            || sample.id == QStringLiteral("toast-update-key")))
                    || component.id == QStringLiteral("window");
                // ChartDataset is a value type. Inspect the published snapshot instead of a QObject.
                if (component.id == QStringLiteral("chart-dataset")) {
                    auto* series = preview->findChild<fluent::charts::ChartView*>("toolsSeries");
                    ASSERT_TRUE(series && series->model());
                    EXPECT_EQ(series->model()->rowCount(), 16);
                } else if (!deferredPreview) {
                    EXPECT_TRUE(previewContainsType)
                        << "The live preview must instantiate the component named by its route";
                }

                GalleryCodeBlock block(sample.codeSnippet);
                auto* language = block.findChild<fluent::textfields::Label*>(QStringLiteral("galleryCodeBlockLang"));
                ASSERT_NE(language, nullptr);
                EXPECT_EQ(language->text(), QStringLiteral("C++"));
                codeSampleIds.append(sample.id);
                ++auditedSamples;
            }
            EXPECT_TRUE(reference.hasPythonReference()) << component.id.toStdString();
            EXPECT_TRUE(galleryPythonSnippetsAvailable(component.id, codeSampleIds)) << component.id.toStdString();
        }
    }

    EXPECT_GT(auditedSamples, 100) << "The audit must cover the complete component sample catalog";
    const auto foundation = fluent::gallery::gallerySamplesForRoute(QStringLiteral("foundation-qmlplus"));
    ASSERT_EQ(foundation.size(), 12);
    for (const auto& sample : foundation) {
        const auto python = galleryPythonSnippet(QStringLiteral("foundation-qmlplus"), sample.id);
        EXPECT_FALSE(python.isEmpty()) << sample.id.toStdString();
        EXPECT_TRUE(python.contains(QStringLiteral("fluentqt.")));
        EXPECT_FALSE(python.contains(QStringLiteral("auto*")));
        ++pythonSamples;
    }

    // The generated resource also teaches modules omitted from this build.
    // zh_CN: 生成资源还包含本次构建未启用模块的教学源码，只扣除明确关闭的路由。
    QSet<QString> disabledRoutes;
#ifndef FLUENT_QT_HAS_SPATIAL
    disabledRoutes.insert(QStringLiteral("spatial-view"));
    disabledRoutes.insert(QStringLiteral("spatial-item"));
#endif
#ifndef FLUENT_QT_HAS_CHART_TOOLS
    disabledRoutes.insert(QStringLiteral("chart-tools-session"));
    disabledRoutes.insert(QStringLiteral("chart-dataset"));
#endif
#ifndef FLUENT_QT_HAS_QML_BRIDGE
    disabledRoutes.insert(QStringLiteral("qml-view"));
#endif
    QFile snippets(QStringLiteral(":/app/data/gallery_python_snippets.json"));
    ASSERT_TRUE(snippets.open(QIODevice::ReadOnly));
    const auto payload = QJsonDocument::fromJson(snippets.readAll());
    ASSERT_TRUE(payload.isObject());
    ASSERT_TRUE(payload.object().value(QStringLiteral("samples")).isArray());
    for (const auto& value : payload.object().value(QStringLiteral("samples")).toArray()) {
        const auto entry = value.toObject();
        const auto routeId = entry.value(QStringLiteral("route_id")).toString();
        if (disabledRoutes.contains(routeId)) {
            const auto sampleId = entry.value(QStringLiteral("sample_id")).toString();
            ASSERT_FALSE(galleryPythonSnippet(routeId, sampleId).isEmpty());
            ++pythonSamples;
        }
    }
    EXPECT_EQ(galleryPythonSnippetCount(), pythonSamples);
}

TEST_F(GalleryContentPagesTest, PythonSnippetCatalogToleratesStaleSummaryCounts)
{
    const QByteArray payload = R"json({
        "schema_version": 1,
        "summary": {"component_count": 67, "sample_count": 199},
        "samples": [
            {"route_id": "button", "sample_id": "styles", "source": "button = fluentqt.Button()"},
            {"route_id": "button", "sample_id": "sizes", "source": "small = fluentqt.Button()"}
        ]
    })json";

    const GalleryPythonSnippetCatalog catalog = GalleryPythonSnippetCatalog::fromJson(payload);
    ASSERT_TRUE(catalog.isLoaded());
    EXPECT_EQ(catalog.snippetCount(), 2);
    EXPECT_TRUE(
        catalog.hasCompleteRoute(QStringLiteral("button"), {QStringLiteral("styles"), QStringLiteral("sizes")}));
}

TEST_F(GalleryContentPagesTest, PythonSnippetCatalogIsolatesAnInvalidRoute)
{
    const QByteArray payload = R"json({
        "schema_version": 1,
        "summary": {"component_count": 2, "sample_count": 3},
        "samples": [
            {"route_id": "button", "sample_id": "styles", "source": "button = fluentqt.Button()"},
            {"route_id": "button", "sample_id": "styles", "source": "duplicate = fluentqt.Button()"},
            {"route_id": "slider", "sample_id": "range", "source": "slider = fluentqt.Slider()"}
        ]
    })json";

    const GalleryPythonSnippetCatalog catalog = GalleryPythonSnippetCatalog::fromJson(payload);
    ASSERT_TRUE(catalog.isLoaded());
    EXPECT_FALSE(catalog.hasCompleteRoute(QStringLiteral("button"), {QStringLiteral("styles")}));
    EXPECT_TRUE(catalog.snippet(QStringLiteral("button"), QStringLiteral("styles")).isEmpty());
    EXPECT_TRUE(catalog.hasCompleteRoute(QStringLiteral("slider"), {QStringLiteral("range")}));
}

TEST_F(GalleryContentPagesTest, SampleCardRefreshesWhenPreviewSizeHintChanges)
{
    ResizablePreview* preview = nullptr;

    fluent::gallery::GallerySample sample;
    sample.id = QStringLiteral("dynamic-preview");
    sample.title = QStringLiteral("Dynamic preview");
    sample.description = QStringLiteral("Preview content can request a taller card.");
    sample.createPreview = [&preview](QWidget* parent) {
        preview = new ResizablePreview(parent);
        return preview;
    };

    GallerySampleCard card(sample);
    card.resize(640, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    auto* previewSurface = card.findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
    ASSERT_NE(preview, nullptr);
    ASSERT_NE(previewSurface, nullptr);
    const int initialPreviewSurfaceHeight = previewSurface->height();
    const int initialCardHeight = card.height();

    preview->setPreferredHeight(120);
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();
    QApplication::processEvents();

    EXPECT_GT(previewSurface->height(), initialPreviewSurfaceHeight);
    EXPECT_GT(card.height(), initialCardHeight);
}

TEST_F(GalleryContentPagesTest, SampleCardHeightChangeSynchronizesEnclosingScrollLayout)
{
    ResizablePreview* preview = nullptr;
    fluent::gallery::GallerySample sample;
    sample.id = QStringLiteral("dynamic-scroll-preview");
    sample.title = QStringLiteral("Dynamic preview");
    sample.description = QStringLiteral("Preview growth must move the following sample.");
    sample.createPreview = [&preview](QWidget* parent) {
        preview = new ResizablePreview(parent);
        return preview;
    };

    fluent::scrolling::ScrollView scroll;
    scroll.setWidgetResizable(true);
    auto* content = new QWidget;
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(12, 12, 12, 12);
    contentLayout->setSpacing(12);
    auto* samples = new QWidget(content);
    auto* samplesLayout = new QVBoxLayout(samples);
    samplesLayout->setContentsMargins(0, 0, 0, 0);
    samplesLayout->setSpacing(16);
    auto* first = new GallerySampleCard(sample, samples);
    samplesLayout->addWidget(first);

    fluent::gallery::GallerySample followingSample;
    followingSample.id = QStringLiteral("following-preview");
    followingSample.title = QStringLiteral("Following sample");
    followingSample.createPreview = [](QWidget* parent) {
        return new fluent::textfields::Label(QStringLiteral("Following preview"), parent);
    };
    auto* second = new GallerySampleCard(followingSample, samples);
    samplesLayout->addWidget(second);
    contentLayout->addWidget(samples);
    auto* tail = new fluent::textfields::Label(QStringLiteral("After the samples"), content);
    contentLayout->addWidget(tail);
    contentLayout->addStretch(1);
    scroll.setWidget(content);
    scroll.resize(720, 280);
    scroll.show();
    ASSERT_NE(preview, nullptr);
    // Show must settle the column even when the cards already have their final heights.
    // zh_CN: 即使卡片高度未变，show 返回时也须排好外列，不能等下一轮布局事件。
    EXPECT_TRUE(first->isVisible());
    EXPECT_TRUE(second->isVisible());
    EXPECT_GE(second->y(), first->geometry().bottom() + 1 + samplesLayout->spacing());
    EXPECT_GE(samples->height(), second->geometry().bottom() + 1);
    EXPECT_GE(content->height(), contentLayout->minimumSize().height());
    EXPECT_GE(content->height(), tail->geometry().bottom() + 1 + contentLayout->contentsMargins().bottom());

    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor([&] {
        return first->isVisible() && second->y() > first->geometry().bottom()
            && content->height() >= contentLayout->minimumSize().height();
    }));
    const int initialCardHeight = first->height();
    const int initialSecondTop = second->y();
    const int initialContentHeight = content->height();

    preview->setPreferredHeight(240);
    // Resize updates the card synchronously. Do not let posted ancestor layout requests
    // repair stale sibling positions before checking this same-frame contract.
    // zh_CN: resize 同步更新卡片；断言前不处理父级布局请求，避免事件循环掩盖同帧重叠。
    first->resize(first->width() + 1, first->height());

    ASSERT_GT(first->height(), initialCardHeight);
    EXPECT_EQ(first->minimumHeight(), first->height());
    EXPECT_EQ(first->maximumHeight(), first->height());
    EXPECT_GT(second->y(), initialSecondTop);
    EXPECT_GE(second->y(), first->geometry().bottom() + 1 + samplesLayout->spacing());
    EXPECT_GE(samples->height(), second->geometry().bottom() + 1);
    EXPECT_GE(tail->y(), samples->geometry().bottom() + 1 + contentLayout->spacing());
    EXPECT_GT(content->height(), initialContentHeight);
    EXPECT_GE(content->height(), contentLayout->minimumSize().height());
    EXPECT_GE(content->height(), tail->geometry().bottom() + 1 + contentLayout->contentsMargins().bottom());
}

TEST_F(GalleryContentPagesTest, InputExamplesWrapWithoutLosingFieldWidthOrOrder)
{
    struct Scene {
        const char* route;
        const char* sample;
        const char* first;
        const char* second;
    };
    const Scene scenes[] = {
        {"line-edit", "line-edit-trailing-content", "galleryTrailingWidth", "galleryTrailingName"},
        {"auto-suggest-box", "auto-suggest-box-async", "asyncProjectSearch", "asyncProjectSearchSlow"},
        {"combobox", "combobox-editable", "galleryEditableComboBox", "galleryCustomComboBox"},
    };
    for (const auto& scene : scenes) {
        SCOPED_TRACE(scene.sample);
        fluent::gallery::GallerySample sample;
        ASSERT_TRUE(findSampleById(QString::fromLatin1(scene.route), QString::fromLatin1(scene.sample), &sample));
        fluent::gallery::GallerySampleCard card(QString::fromLatin1(scene.route), sample);
        auto* first = card.findChild<QWidget*>(QString::fromLatin1(scene.first));
        auto* second = card.findChild<QWidget*>(QString::fromLatin1(scene.second));
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
            card.setLayoutDirection(direction);
            // Exercise both sides of the column breakpoint, including the card's 1 px border.
            // zh_CN: 覆盖分列临界点两侧，包含卡片左右各 1 像素的边框。
            for (int width : {900, 844, 845, 846, 420, 900}) {
                card.resize(width, card.sizeHint().height());
                card.show();
                QApplication::processEvents();
                const QRect a(first->mapTo(&card, QPoint()), first->size());
                const QRect b(second->mapTo(&card, QPoint()), second->size());
                EXPECT_TRUE(card.rect().contains(a));
                EXPECT_TRUE(card.rect().contains(b));
                EXPECT_FALSE(a.intersects(b));
                EXPECT_EQ(first->height(), Spacing::ControlHeight::Standard);
                EXPECT_EQ(second->height(), Spacing::ControlHeight::Standard);
                if (width >= 846) {
                    EXPECT_EQ(first->width(), 370);
                    EXPECT_EQ(second->width(), 370);
                    EXPECT_EQ(a.top(), b.top());
                    EXPECT_EQ(a.left() < b.left(), direction == Qt::LeftToRight);
                } else {
                    EXPECT_GT(b.top(), a.bottom());
                    EXPECT_LE(first->width(), 370);
                }
            }
        }
    }
}

TEST_F(GalleryContentPagesTest, ToolTipSampleSwitchesBetweenSubjectAndActions)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("tooltip", "tooltip-hover", &sample));
    fluent::gallery::GallerySampleCard card("tooltip", sample);
    card.resize(640, card.sizeHint().height());
    card.show();
    QApplication::processEvents();
    const auto* subject = card.findChild<fluent::textfields::Label*>("tooltipSubject");
    ASSERT_NE(subject, nullptr);
    EXPECT_TRUE(subject->isTextElided());
    for (const auto* name : {"tooltipSubject", "tooltipArchive", "tooltipFlag", "tooltipSubject"}) {
        SCOPED_TRACE(name);
        auto* target = card.findChild<QWidget*>(QString::fromLatin1(name));
        ASSERT_NE(target, nullptr);
        const auto center = target->rect().center();
        QHelpEvent help(QEvent::ToolTip, center, target->mapToGlobal(center));
        QApplication::sendEvent(target, &help);
        int count = 0;
        for (auto* tip : card.findChildren<fluent::status_info::ToolTip*>()) {
            if (!tip->isVisible())
                continue;
            ++count;
            EXPECT_EQ(tip->parentWidget(), target);
            EXPECT_EQ(tip->text(), target->toolTip());
        }
        EXPECT_EQ(count, 1);
    }
}

TEST_F(GalleryContentPagesTest, ComponentSamplesSharePreviewAndSourceChrome)
{
    const QList<QPair<QString, QString>> samples{{"tag-input", "tag-input-project-members"},
        {"transfer", "transfer-project-members"}, {"text-edit", "text-edit-caret-completion"},
        {"line-edit", "line-edit-trailing-content"}, {"auto-suggest-box", "auto-suggest-box-async"},
        {"combobox", "combobox-editable"}};
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        fluent::FluentElement::setTheme(theme);
        for (const auto& scene : samples) {
            SCOPED_TRACE(scene.second.toStdString());
            fluent::gallery::GallerySample sample;
            ASSERT_TRUE(findSampleById(scene.first, scene.second, &sample));
            fluent::gallery::GallerySampleCard card(scene.first, sample);
            card.resize(900, card.sizeHint().height());
            card.show();
            QApplication::processEvents();
            auto* preview = card.findChild<fluent::layout::Card*>(QStringLiteral("gallerySampleCardPreview"));
            auto* code = card.findChild<fluent::gallery::GalleryCodeBlock*>();
            ASSERT_NE(preview, nullptr);
            ASSERT_NE(code, nullptr);
            EXPECT_EQ(preview->appearance(), fluent::layout::Card::LayerAlt);
            EXPECT_EQ(code->appearance(), preview->appearance());
            EXPECT_TRUE(preview->isBorderVisible());
            EXPECT_TRUE(code->isBorderVisible());
            auto* sourceSelector = code->findChild<fluent::navigation::SelectorBar*>(
                QStringLiteral("galleryCodeBlockSourceSelector"));
            ASSERT_NE(sourceSelector, nullptr);
            EXPECT_FALSE(sourceSelector->isBackgroundVisible());
            EXPECT_EQ(preview->layout()->contentsMargins(), QMargins(20, 20, 20, 20));
            for (bool expanded : {false, true}) {
                code->setExpanded(expanded, false);
                QApplication::processEvents();
                EXPECT_EQ(code->x(), preview->x());
                EXPECT_EQ(code->width(), preview->width());
                EXPECT_EQ(code->x() - card.contentsRect().left(), 20);
                EXPECT_EQ(code->y() - preview->geometry().bottom() - 1, 12);
            }
        }
    }
}

TEST_F(GalleryContentPagesTest, CodeBlockSampleUsesPublicComponentAndWrapControl)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("code-block"), QStringLiteral("code-block-scrolling"), &sample));
    ASSERT_TRUE(sample.fillAvailableWidth);
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* code = preview->findChild<fluent::textfields::CodeBlock*>(QStringLiteral("sampleCodeBlock"));
    auto* wrap = preview->findChild<fluent::basicinput::ToggleSwitch*>(QStringLiteral("codeBlockWrap"));
    ASSERT_NE(code, nullptr);
    ASSERT_NE(wrap, nullptr);
    EXPECT_EQ(code->maxVisibleLines(), 6);
    EXPECT_EQ(code->language(), QStringLiteral("python"));
    EXPECT_TRUE(code->isWordWrapEnabled());
    const QString source = code->code();
    wrap->setIsOn(false);
    EXPECT_FALSE(code->isWordWrapEnabled());
    EXPECT_EQ(code->code(), source);
    wrap->setIsOn(true);
    EXPECT_TRUE(code->isWordWrapEnabled());
}

TEST_F(GalleryContentPagesTest, CodeBlockDiffSampleShowsUnifiedPatch)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("code-block"), QStringLiteral("code-block-diff"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* code = qobject_cast<fluent::textfields::CodeBlock*>(preview.get());
    ASSERT_NE(code, nullptr);
    EXPECT_EQ(code->language(), QStringLiteral("diff"));
    EXPECT_TRUE(code->code().contains(QStringLiteral("@@ -1,2 +1,2 @@\n [network]\n-timeout = 30\n+timeout = 60")));
    EXPECT_TRUE(sample.codeSnippet.contains(QStringLiteral("setLanguage(\"diff\")")));
    for (const auto& line : code->code().split(QLatin1Char('\n')))
        EXPECT_TRUE(sample.codeSnippet.contains(line));
}

TEST_F(GalleryContentPagesTest, TextEditLogSampleAppendsPlainTextAndClears)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("text-edit"), QStringLiteral("text-edit-log-append"), &sample));
    ASSERT_TRUE(sample.codeSnippet.contains(QStringLiteral("appendPlainText")));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* log = preview->findChild<TextEdit*>(QStringLiteral("appendLog"));
    auto* append = preview->findChild<Button*>(QStringLiteral("appendLogEntry"));
    auto* clear = preview->findChild<Button*>(QStringLiteral("clearLog"));
    ASSERT_NE(log, nullptr);
    ASSERT_NE(append, nullptr);
    ASSERT_NE(clear, nullptr);
    EXPECT_TRUE(log->isReadOnly());
    EXPECT_EQ(log->accessibleName(), QStringLiteral("Activity log"));
    const QString initial = log->toPlainText();
    append->click();
    append->click();
    EXPECT_EQ(log->toPlainText(), initial + QStringLiteral("\nINFO Received: <ready>\nINFO Received: <ready>"));
    clear->click();
    EXPECT_TRUE(log->toPlainText().isEmpty());
    append->click();
    EXPECT_EQ(log->toPlainText(), QStringLiteral("INFO Received: <ready>"));
}

TEST_F(GalleryContentPagesTest, TextEditSampleReflowsAfterVisibleLineGrowth)
{
    GalleryWindow window;
    window.resize(1180, 760);
    ASSERT_TRUE(window.selectRoute(QStringLiteral("text-edit")));
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    GallerySampleCard* card = sampleCardById(page, QStringLiteral("text-edit-visible-lines"));
    ASSERT_NE(card, nullptr);
    ASSERT_NE(card->previewWidget(), nullptr);

    auto* textEdit = card->previewWidget()->findChild<TextEdit*>();
    ASSERT_NE(textEdit, nullptr);
    auto* statusLabel = card->previewWidget()->findChild<fluent::textfields::Label*>(QString(),
        Qt::FindDirectChildrenOnly);
    if (!statusLabel || !statusLabel->text().startsWith(QStringLiteral("Lines:"))) {
        statusLabel = nullptr;
        for (auto* label : card->previewWidget()->findChildren<fluent::textfields::Label*>()) {
            if (label->text().startsWith(QStringLiteral("Lines:"))) {
                statusLabel = label;
                break;
            }
        }
    }
    ASSERT_NE(statusLabel, nullptr);

    const int initialCardHeight = card->height();
    textEdit->setPlainText(QStringLiteral("First line\nSecond line\n\n3123"));
    QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    QApplication::processEvents();
    QApplication::processEvents();

    EXPECT_GT(card->height(), initialCardHeight);
    const QRect editRect = mappedRectInAncestor(textEdit, card);
    const QRect statusRect = mappedRectInAncestor(statusLabel, card);
    EXPECT_GT(statusRect.top(), editRect.bottom());
}

// Task 6.4: TreeView and TabView samples produce live hosted preview widgets.
TEST_F(GalleryContentPagesTest, CollectionAndNavigationSamplesHostLivePreviews)
{
    GalleryWindow window;

    ASSERT_TRUE(window.selectRoute(QStringLiteral("tree-view")));
    auto* treePage = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(treePage, nullptr);
    ASSERT_GE(treePage->sampleCount(), 1);
    EXPECT_NE(treePage->sampleCards().first()->previewWidget(), nullptr);

    ASSERT_TRUE(window.selectRoute(QStringLiteral("tab-view")));
    auto* tabPage = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(tabPage, nullptr);
    ASSERT_GE(tabPage->sampleCount(), 1);
    EXPECT_NE(tabPage->sampleCards().first()->previewWidget(), nullptr);
}

TEST_F(GalleryContentPagesTest, BackgroundlessCollectionSamplesPreservePreviewSurface)
{
    QWidget host;
    host.setAttribute(Qt::WA_TranslucentBackground);
    fluent::windowing::BackdropState state;
    state.surfaceMode = fluent::windowing::BackdropSurfaceMode::CompositedTransparent;
    fluent::windowing::publishWindowBackdropState(&host, state);
    int checkedViews = 0;
    for (const QString& routeId : {QStringLiteral("list-view"), QStringLiteral("tree-view"),
             QStringLiteral("file-list-view"), QStringLiteral("timeline")}) {
        const auto samples = fluent::gallery::gallerySamplesForRoute(routeId);
        ASSERT_FALSE(samples.isEmpty()) << routeId.toStdString();
        for (const auto& sample : samples) {
            if (!sample.createPreview)
                continue;
            GallerySampleCard card(sample, &host);
            QVector<QAbstractItemView*> views;
            for (auto* view : card.findChildren<fluent::collections::ListView*>())
                views.append(view);
            for (auto* view : card.findChildren<TreeView*>())
                views.append(view);
            ASSERT_FALSE(views.isEmpty()) << routeId.toStdString() << ":" << sample.id.toStdString();
            for (QAbstractItemView* view : views) {
                EXPECT_EQ(view->window(), &host);
                EXPECT_FALSE(fluent::collections::detail::shouldClearCompositedViewport(view))
                    << routeId.toStdString() << ":" << sample.id.toStdString();
                EXPECT_TRUE(view->property("fluentPreserveParentSurface").toBool())
                    << routeId.toStdString() << ":" << sample.id.toStdString();
                ASSERT_NE(view->viewport(), nullptr);
                EXPECT_TRUE(view->viewport()->property("fluentPreserveParentSurface").toBool())
                    << routeId.toStdString() << ":" << sample.id.toStdString();
                ++checkedViews;
            }
        }
    }
    EXPECT_GE(checkedViews, 12);
}

// Task 6.6: content page and sample card refresh their surfaces on theme change.
TEST_F(GalleryContentPagesTest, ContentPageAndSampleCardRefreshOnThemeChange)
{
    GalleryWindow window;
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    ASSERT_GE(page->sampleCount(), 1);
    GallerySampleCard* card = page->sampleCards().first();
    ASSERT_NE(card, nullptr);
    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    page->onThemeUpdated();
    card->onThemeUpdated();
    // The page remains transparent so NavigationView's Mica-backed content frame shows through;
    // opaque cards still refresh to the dark layer token (#2C2C2C).
    EXPECT_FALSE(page->autoFillBackground());
    EXPECT_TRUE(page->styleSheet().contains(QStringLiteral("background: transparent")));
    ASSERT_NE(page->titleLabel(), nullptr);
    EXPECT_TRUE(page->titleLabel()->styleSheet().contains(QStringLiteral("rgba(255, 255, 255, 255)")));
    EXPECT_TRUE(card->styleSheet().contains(QStringLiteral("rgba(44, 44, 44, 255)")));

    fluent::FluentElement::setTheme(fluent::FluentElement::Light);
    page->onThemeUpdated();
    card->onThemeUpdated();
    EXPECT_FALSE(page->autoFillBackground());
    EXPECT_TRUE(page->styleSheet().contains(QStringLiteral("background: transparent")));
    EXPECT_TRUE(page->titleLabel()->styleSheet().contains(QStringLiteral("rgba(0, 0, 0, 230)")));
    EXPECT_TRUE(card->styleSheet().contains(QStringLiteral("rgba(255, 255, 255, 255)")));
}

TEST_F(GalleryContentPagesTest, ComponentThemeButtonSwitchesOnlySamplePreviewTheme)
{
    GalleryWindow window;
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    ASSERT_GE(page->sampleCards().size(), 1);

    auto* themeButton = page->findChild<Button*>(QStringLiteral("galleryComponentPageThemeButton"));
    ASSERT_NE(themeButton, nullptr);
    const QString moonGlyph = Typography::Icons::glyph(QStringLiteral("ic_fluent_weather_moon_16_regular"));
    ASSERT_FALSE(moonGlyph.isEmpty());
    EXPECT_EQ(themeButton->property("gallerySampleTheme").toString(), QStringLiteral("Light"));
    EXPECT_EQ(themeButton->property("gallerySampleThemeGlyph").toString(), Typography::Icons::Sunny);
    EXPECT_TRUE(themeButton->accessibleName().contains(QStringLiteral("Preview theme: Light")));
    EXPECT_TRUE(themeButton->accessibleName().contains(QStringLiteral("Switch to Dark")));
    EXPECT_EQ(themeButton->toolTip(), themeButton->accessibleName());

    GallerySampleCard* card = page->sampleCards().first();
    ASSERT_NE(card, nullptr);
    auto* previewSurface = card->findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
    ASSERT_NE(previewSurface, nullptr);
    auto* previewCard = dynamic_cast<fluent::layout::Card*>(previewSurface);
    ASSERT_NE(previewCard, nullptr);
    EXPECT_FALSE(previewSurface->property("fluentThemeOverride").isValid());
    EXPECT_EQ(previewSurface->property("fluentSurfaceColor").value<QColor>(), previewCard->themeColorsRef().bgLayerAlt);
    EXPECT_TRUE(card->styleSheet().contains(QStringLiteral("rgba(255, 255, 255, 255)")));

    auto* sampleButton = previewSurface->findChild<Button*>();
    ASSERT_NE(sampleButton, nullptr);
    EXPECT_EQ(sampleButton->effectiveTheme(), fluent::FluentElement::Light);

    QTest::mouseClick(themeButton, Qt::LeftButton);
    QApplication::processEvents();

    EXPECT_EQ(fluent::FluentElement::currentTheme(), fluent::FluentElement::Light);
    EXPECT_EQ(page->titleLabel()->effectiveTheme(), fluent::FluentElement::Light);
    EXPECT_EQ(themeButton->property("gallerySampleTheme").toString(), QStringLiteral("Dark"));
    EXPECT_EQ(themeButton->property("gallerySampleThemeGlyph").toString(), moonGlyph);
    EXPECT_TRUE(themeButton->accessibleName().contains(QStringLiteral("Preview theme: Dark")));
    EXPECT_TRUE(themeButton->accessibleName().contains(QStringLiteral("Switch to Light")));
    EXPECT_EQ(themeButton->toolTip(), themeButton->accessibleName());
    EXPECT_EQ(previewSurface->property("fluentThemeOverride").toInt(), static_cast<int>(fluent::FluentElement::Dark));
    EXPECT_EQ(previewSurface->property("fluentSurfaceColor").value<QColor>(), previewCard->themeColorsRef().bgLayerAlt);
    EXPECT_TRUE(card->styleSheet().contains(QStringLiteral("rgba(255, 255, 255, 255)")));
    EXPECT_EQ(sampleButton->effectiveTheme(), fluent::FluentElement::Dark);
}

TEST_F(GalleryContentPagesTest, ComponentThemeButtonUpdatesTreeViewPreviewTheme)
{
    GalleryWindow window;
    ASSERT_TRUE(window.selectRoute(QStringLiteral("tree-view")));
    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);

    auto* themeButton = page->findChild<Button*>(QStringLiteral("galleryComponentPageThemeButton"));
    ASSERT_NE(themeButton, nullptr);
    EXPECT_EQ(themeButton->property("gallerySampleTheme").toString(), QStringLiteral("Light"));

    auto* treeView = page->findChild<TreeView*>();
    ASSERT_NE(treeView, nullptr);
    EXPECT_EQ(treeView->effectiveTheme(), fluent::FluentElement::Light);

    QTest::mouseClick(themeButton, Qt::LeftButton);
    QApplication::processEvents();

    EXPECT_EQ(fluent::FluentElement::currentTheme(), fluent::FluentElement::Light);
    EXPECT_EQ(themeButton->property("gallerySampleTheme").toString(), QStringLiteral("Dark"));
    EXPECT_EQ(treeView->effectiveTheme(), fluent::FluentElement::Dark);
    EXPECT_EQ(treeView->themeColors().bgLayer, QColor("#2C2C2C"));
    EXPECT_EQ(page->titleLabel()->effectiveTheme(), fluent::FluentElement::Light);

    QTest::mouseClick(themeButton, Qt::LeftButton);
    QApplication::processEvents();

    EXPECT_EQ(fluent::FluentElement::currentTheme(), fluent::FluentElement::Light);
    EXPECT_EQ(themeButton->property("gallerySampleTheme").toString(), QStringLiteral("Light"));
    EXPECT_EQ(treeView->effectiveTheme(), fluent::FluentElement::Light);
    EXPECT_EQ(treeView->themeColors().bgLayer, QColor("#FFFFFF"));
    EXPECT_EQ(page->titleLabel()->effectiveTheme(), fluent::FluentElement::Light);
}

TEST_F(GalleryContentPagesTest, NavigationViewSampleModesKeepPaneInlineAndToggleSelectionIndicator)
{
    using fluent::navigation::NavigationView;
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    for (auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        fluent::FluentElement::setTheme(theme);
        for (int width : {740, 500}) {
            fluent::gallery::GallerySample sample;
            ASSERT_TRUE(findSampleById("navigation-view", "navigation-view-display-modes", &sample));
            std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
            preview->resize(width, 580);
            preview->show();
            QApplication::processEvents();
            auto* nav = preview->findChild<NavigationView*>();
            ASSERT_NE(nav, nullptr);
            auto* animation = nav->findChild<QPropertyAnimation*>();
            ASSERT_NE(animation, nullptr);
            auto* mainPane = nav->mainChromeWidget();
            ASSERT_NE(mainPane, nullptr);
            ASSERT_NE(mainPane->layout(), nullptr);
            ASSERT_GT(mainPane->layout()->count(), 0);
            auto* homeRow = mainPane->layout()->itemAt(0)->widget();
            ASSERT_NE(homeRow, nullptr);
            const auto expectHomeIndicator = [&](bool visible) {
                ASSERT_TRUE(homeRow->isVisibleTo(preview.get()));
                EXPECT_EQ(nav->contentHost()->currentIndex(), 0);
                // Sample the leading gutter at mid-height, away from the icon and text.
                const auto gutter = homeRow->grab(QRect(0, homeRow->height() / 2, 12, 1)).toImage();
                ASSERT_FALSE(gutter.isNull());
                const QRgb accent = nav->themeColorsRef().accentDefault.rgb();
                bool painted = false;
                for (int x = 0; x < gutter.width(); ++x)
                    painted |= gutter.pixel(x, 0) == accent;
                EXPECT_EQ(painted, visible);
            };
            expectHomeIndicator(true);
            for (const auto& mode : {"Minimal", "Compact", "Left", "Compact", "Minimal", "Top", "Minimal"}) {
                SCOPED_TRACE(::testing::Message() << "theme=" << int(theme) << " width=" << width << " mode=" << mode);
                nav->setAnimationEnabled(false);
                QApplication::processEvents();
                nav->setAnimationEnabled(true);
                auto* button = buttonWithText(preview.get(), QString::fromLatin1(mode));
                ASSERT_NE(button, nullptr);
                button->click();
                animation->pause();
                for (qreal progress : {0.1, 0.49, 0.5, 0.9, 1.0}) {
                    SCOPED_TRACE(progress);
                    ASSERT_TRUE(nav->setProperty("layoutTransitionProgress", progress));
                    for (auto* pane : {nav->headerChromeWidget(), nav->mainChromeWidget(), nav->footerChromeWidget()}) {
                        ASSERT_NE(pane, nullptr);
                        EXPECT_FALSE(pane->property("fluentNavPaneFloating").toBool());
                    }
                }
                if (qstrcmp(mode, "Compact") == 0)
                    expectHomeIndicator(false);
                else if (qstrcmp(mode, "Left") == 0)
                    expectHomeIndicator(true);
            }
        }
    }
}

TEST_F(GalleryContentPagesTest, AddressBarSampleValidatesTypedAndChildLocations)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("breadcrumb", "breadcrumb-address-bar", &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    auto* field = qobject_cast<fluent::layout::Field*>(preview.get());
    ASSERT_NE(field, nullptr);
    auto* bar = qobject_cast<fluent::navigation::AddressBar*>(field->editor());
    ASSERT_NE(bar, nullptr);
    EXPECT_EQ(bar->address(), "Workspace/Documents/Reports");
    bar->segmentActivated(1);
    EXPECT_EQ(bar->address(), "Workspace/Documents");
    EXPECT_TRUE(bar->childItems(1).contains("Letters"));
    bar->childActivated(1, "Letters");
    EXPECT_EQ(bar->address(), "Workspace/Documents/Letters");
    bar->addressSubmitted("Unknown");
    EXPECT_EQ(field->validationState(), fluent::layout::Field::ValidationState::Error);
    EXPECT_EQ(bar->address(), "Workspace/Documents/Letters");
    bar->addressSubmitted("Workspace/Pictures");
    EXPECT_EQ(bar->address(), "Workspace/Pictures");
    EXPECT_EQ(field->validationState(), fluent::layout::Field::ValidationState::None);
    EXPECT_EQ(bar->childItems(1), QStringList{"Travel"});
}

TEST_F(GalleryContentPagesTest, NavigationViewSampleIconsFollowPaneWidth)
{
    struct MotionModeRestore {
        fluent::MotionPolicy::Mode previous = fluent::MotionPolicy::instance().mode();
        ~MotionModeRestore() { fluent::MotionPolicy::instance().setMode(previous); }
    } restore;
    fluent::MotionPolicy::instance().setMode(fluent::MotionPolicy::Mode::Full);
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("navigation-view", "navigation-view-display-modes", &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(740, 580);
    preview->show();
    QApplication::processEvents();
    auto* nav = preview->findChild<fluent::navigation::NavigationView*>();
    ASSERT_NE(nav, nullptr);
    auto* animation = nav->findChild<QPropertyAnimation*>(QString(), Qt::FindDirectChildrenOnly);
    ASSERT_NE(animation, nullptr);
    auto* pane = nav->mainChromeWidget();
    ASSERT_NE(pane, nullptr);
    auto* home = pane->layout()->itemAt(0)->widget();
    ASSERT_NE(home, nullptr);
    for (const auto& mode : {"Compact", "Left"}) {
        nav->setAnimationEnabled(false);
        nav->setAnimationEnabled(true);
        auto* button = buttonWithText(preview.get(), QString::fromLatin1(mode));
        ASSERT_NE(button, nullptr);
        button->click();
        ASSERT_EQ(animation->state(), QAbstractAnimation::Running);
        animation->pause();
        for (qreal progress : {0.0, 0.25, 0.5, 0.75, 1.0}) {
            SCOPED_TRACE(::testing::Message() << mode << " " << progress);
            ASSERT_TRUE(nav->setProperty("layoutTransitionProgress", progress));
            pane->layout()->activate();
            // Exclude the selection gutter, label and rounded corners. Side-mode icons stay pinned at
            // the compact slot across pane width transitions.
            const QRect slot(6, 8, 24, 24);
            ASSERT_TRUE(slot.isValid());
            auto image = home->grab(slot).toImage();
            ASSERT_FALSE(image.isNull());
            const int background = qGray(image.pixel(0, 0));
            int left = image.width();
            int right = -1;
            for (int y = 0; y < image.height(); ++y) {
                for (int x = 0; x < image.width(); ++x) {
                    if (qAbs(qGray(image.pixel(x, y)) - background) > 60) {
                        left = qMin(left, x);
                        right = qMax(right, x);
                    }
                }
            }
            ASSERT_LE(left, right);
            const auto center = home->x() + slot.x() + (left + right + 1) / (2 * image.devicePixelRatio());
            EXPECT_NEAR(center, 26.0, 2.0);
        }
    }
}

TEST_F(GalleryContentPagesTest, NavigationViewNestedMenuSharesSelection)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("navigation-view", "navigation-view-nested-menu", &sample));
    ASSERT_TRUE(sample.codeSnippet.contains("m_flyout->showAt(m_library)"));
    ASSERT_EQ(sample.sourceFiles.size(), 1);
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(600, 280);
    preview->show();
    QApplication::processEvents();
    auto* nav = preview->findChild<fluent::navigation::NavigationView*>();
    ASSERT_NE(nav, nullptr);
    nav->setAnimationEnabled(false);
    auto* flyout = preview->findChild<fluent::dialogs_flyouts::Flyout*>();
    ASSERT_NE(flyout, nullptr);
    flyout->setAnimationEnabled(false);
    auto* toggle = buttonWithText(preview.get(), "Collapse pane");
    ASSERT_NE(toggle, nullptr);
    Button* library = nullptr;
    Button* documents = nullptr;
    Button* downloads = nullptr;
    for (auto* button : nav->mainChromeWidget()->findChildren<Button*>()) {
        if (button->accessibleName() == "Home" || button->accessibleName() == "Library") {
            const auto* label = button->findChild<fluent::textfields::Label*>(QString(), Qt::FindDirectChildrenOnly);
            ASSERT_NE(label, nullptr);
            EXPECT_EQ(label->textColorRole(), fluent::textfields::Label::TextColorRole::Primary);
        }
        if (button->accessibleName() == "Library")
            library = button;
        if (button->isVisible() && button->text() == "Documents")
            documents = button;
        if (button->isVisible() && button->text() == "Downloads")
            downloads = button;
    }
    ASSERT_NE(library, nullptr);
    ASSERT_NE(documents, nullptr);
    ASSERT_NE(downloads, nullptr);
    library->click();
    EXPECT_FALSE(documents->isVisible());
    library->click();
    EXPECT_TRUE(documents->isVisible());
    documents->click();
    EXPECT_EQ(nav->contentHost()->currentIndex(), 1);
    toggle->click();
    EXPECT_FALSE(nav->isPaneOpen());
    EXPECT_FALSE(documents->isVisible());
    library->click();
    ASSERT_TRUE(flyout->isOpen());
    EXPECT_EQ(flyout->anchor(), library);
    auto* selected = buttonWithText(flyout, "Documents");
    auto* target = buttonWithText(flyout, "Downloads");
    ASSERT_NE(selected, nullptr);
    ASSERT_NE(target, nullptr);
    EXPECT_EQ(selected->fluentStyle(), Button::Accent);
    target->click();
    EXPECT_FALSE(flyout->isOpen());
    EXPECT_EQ(nav->contentHost()->currentIndex(), 2);
    toggle->click();
    EXPECT_TRUE(downloads->isVisible());
    EXPECT_EQ(downloads->fluentStyle(), Button::Accent);
}

TEST_F(GalleryContentPagesTest, NavigationViewDisplayModeButtonsKeepContentScrollPosition)
{
    GalleryWindow window;
    window.resize(1180, 760);
    ASSERT_TRUE(window.selectRoute(QStringLiteral("navigation-view")));
    window.show();
    QApplication::processEvents();

    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    auto* scrollView = page->findChild<fluent::scrolling::ScrollView*>(QStringLiteral("galleryContentScrollArea"));
    ASSERT_NE(scrollView, nullptr);
    ASSERT_NE(scrollView->verticalScrollBar(), nullptr);

    GallerySampleCard* card = sampleCardById(page, QStringLiteral("navigation-view-display-modes"));
    ASSERT_NE(card, nullptr);
    ASSERT_NE(card->previewWidget(), nullptr);

    const int cardTop = card->mapTo(scrollView->widget(), QPoint(0, 0)).y();
    scrollView->verticalScrollBar()->setValue(
        qBound(scrollView->verticalScrollBar()->minimum(), cardTop - 28, scrollView->verticalScrollBar()->maximum()));
    QApplication::processEvents();

    const QStringList modeButtons{QStringLiteral("Compact"), QStringLiteral("Minimal"), QStringLiteral("Top"),
        QStringLiteral("Left")};

    for (const QString& buttonText : modeButtons) {
        Button* button = buttonWithText(card->previewWidget(), buttonText);
        ASSERT_NE(button, nullptr) << buttonText.toStdString();
        const int before = scrollView->verticalScrollBar()->value();
        QTest::mouseClick(button, Qt::LeftButton, Qt::NoModifier, button->rect().center());
        QTest::qWait(360);
        QApplication::processEvents();
        EXPECT_LE(qAbs(scrollView->verticalScrollBar()->value() - before), 2) << buttonText.toStdString();
        EXPECT_LT(scrollView->verticalScrollBar()->value(), scrollView->verticalScrollBar()->maximum())
            << buttonText.toStdString();
    }
}

TEST_F(GalleryContentPagesTest, ContentScrollSurfaceStaysTransparentAcrossThemeRefresh)
{
    GalleryContentPage page(QStringLiteral("test"), QStringLiteral("Test"));
    auto* scrollView = page.findChild<fluent::scrolling::ScrollView*>(QStringLiteral("galleryContentScrollArea"));
    ASSERT_NE(scrollView, nullptr);
    ASSERT_NE(scrollView->viewport(), nullptr);

    EXPECT_FALSE(scrollView->viewport()->autoFillBackground());
    EXPECT_FALSE(scrollView->viewport()->testAttribute(Qt::WA_TranslucentBackground));

    fluent::FluentElement::setTheme(fluent::FluentElement::Dark);
    QApplication::processEvents();

    EXPECT_FALSE(scrollView->viewport()->autoFillBackground());
    EXPECT_FALSE(scrollView->viewport()->testAttribute(Qt::WA_TranslucentBackground));
}

// The "Source code" block starts collapsed and toggles its code + copy affordance.
TEST_F(GalleryContentPagesTest, CodeBlockCollapsesAndExpands)
{
    GalleryCodeBlock block(QStringLiteral("auto* button = makeButton();"));
    block.resize(520, block.sizeHint().height());
    block.show();
    QApplication::processEvents();

    auto* header = block.findChild<QWidget*>(QStringLiteral("galleryCodeBlockHeader"));
    auto* content = block.findChild<QWidget*>(QStringLiteral("galleryCodeBlockContent"));
    auto* divider = block.findChild<fluent::layout::Divider*>(QStringLiteral("fluentExpanderDivider"));
    auto* copyButton = block.findChild<QWidget*>(QStringLiteral("galleryCodeBlockCopyButton"));
    ASSERT_NE(header, nullptr);
    ASSERT_NE(content, nullptr);
    ASSERT_NE(divider, nullptr);
    ASSERT_NE(copyButton, nullptr);
    // Copy remains available while folded and does not toggle the header.
    EXPECT_EQ(copyButton->parentWidget(), header);

    // Collapsed by default: the code area remains in the layout but is clipped to zero height.
    // zh_CN: 默认折叠时内容区保留在布局中，但被裁剪到 0 高，避免 show/hide 带来的布局抖动。
    EXPECT_FALSE(block.isExpanded());
    EXPECT_FALSE(content->isHidden());
    EXPECT_EQ(content->height(), 0);
    const QRect collapsedHeaderGeometry = header->geometry();

    // Expanding (non-animated, for determinism) reveals the code.
    block.setExpanded(true, /*animated=*/false);
    block.resize(520, block.sizeHint().height());
    QApplication::processEvents();
    EXPECT_TRUE(block.isExpanded());
    EXPECT_FALSE(content->isHidden());
    EXPECT_GT(content->height(), 0);
    EXPECT_EQ(content->minimumHeight(), content->maximumHeight());
    EXPECT_EQ(header->geometry(), collapsedHeaderGeometry);
    EXPECT_TRUE(divider->isVisible());
    EXPECT_EQ(divider->geometry().top(), header->geometry().bottom() + 1);
    EXPECT_EQ(content->y(), divider->geometry().bottom() + 1);
    EXPECT_EQ(content->geometry().bottom(), block.rect().bottom());

    // Collapsing clips the code again without removing the content widget from the layout.
    block.setExpanded(false, /*animated=*/false);
    block.resize(520, block.sizeHint().height());
    QApplication::processEvents();
    EXPECT_FALSE(block.isExpanded());
    EXPECT_FALSE(content->isHidden());
    EXPECT_EQ(content->height(), 0);
    EXPECT_EQ(header->geometry(), collapsedHeaderGeometry);

    // toggleExpanded flips the state.
    block.toggleExpanded();
    EXPECT_TRUE(block.isExpanded());
}

TEST_F(GalleryContentPagesTest, CodeExcerptSwitchesAndCopiesTheDisplayedSource)
{
    const QString full = QStringLiteral("auto* card = new Card;\n")
        + QStringLiteral("// Full widget setup\n").repeated(20)
        + QStringLiteral("view->addWidget(card, WidgetOwnership::Owned);");
    const QString excerpt = QStringLiteral(
        "// card is built in Full example.\n"
        "view->addWidget(card, WidgetOwnership::Owned);");
    const QString python = QStringLiteral("button = Button(parent)");
    GalleryCodeBlock block(full, python);
    block.setCppExcerpt(excerpt);
    block.resize(620, block.sizeHint().height());
    block.show();
    block.setExpanded(true, false);
    QApplication::processEvents();
    auto* selector = block.findChild<fluent::navigation::SelectorBar*>(
        QStringLiteral("galleryCodeBlockSourceSelector"));
    ASSERT_NE(selector, nullptr);
    EXPECT_EQ(block.cppCode(), full);
    EXPECT_EQ(block.code(), excerpt);
    const int excerptHeight = block.height();
    QTest::mouseClick(block.copyButton(), Qt::LeftButton);
    EXPECT_EQ(QApplication::clipboard()->text(), excerpt);

    QTest::mouseClick(selector, Qt::LeftButton, Qt::NoModifier, selector->itemGeometry(1).center());
    auto* label = block.findChild<QLabel*>(QStringLiteral("galleryCodeBlockText"));
    ASSERT_NE(label, nullptr);
    EXPECT_GE(label->height(), label->heightForWidth(label->width()));
    QApplication::processEvents();
    EXPECT_TRUE(block.isExpanded());
    EXPECT_EQ(block.code(), full);
    EXPECT_GT(block.height(), excerptHeight);
    QTest::mouseClick(block.copyButton(), Qt::LeftButton);
    EXPECT_EQ(QApplication::clipboard()->text(), full);

    block.setCodeLanguage(GalleryCodeLanguage::Python);
    EXPECT_FALSE(selector->isVisible());
    EXPECT_EQ(block.code(), python);
    block.setCodeLanguage(GalleryCodeLanguage::Cpp);
    EXPECT_TRUE(selector->isVisible());
    QTest::mouseClick(selector, Qt::LeftButton, Qt::NoModifier, selector->itemGeometry(0).center());
    EXPECT_EQ(block.code(), excerpt);
    block.setCppExcerpt({});
    EXPECT_FALSE(selector->isVisible());
    EXPECT_EQ(block.code(), full);
    QSignalSpy expandedSpy(&block, &fluent::layout::Expander::expandedChanged);
    block.setCppCode(full + QStringLiteral("\n// Updated source"));
    EXPECT_TRUE(block.isExpanded());
    EXPECT_EQ(expandedSpy.count(), 0);
    EXPECT_GE(label->height(), label->heightForWidth(label->width()));
}

TEST_F(GalleryContentPagesTest, Contract_CodeBlockCompanionTabsFollowTheDisplayedFile)
{
    using fluent::gallery::GallerySourceFile;
    const auto catalog = GalleryPythonSnippetCatalog::fromJson(R"json({
        "schema_version": 1, "summary": {"component_count": 1, "sample_count": 1},
        "samples": [{"route_id": "demo", "sample_id": "app", "source": "show()",
            "source_files": [
                {"name": "app.py", "language": "python", "code": "app.show()", "usage_snippet": "show()"},
                {"name": "page.js", "language": "javascript", "code": "const count = 2;"}
            ]}]
    })json");
    const GallerySourceFile host{"host.cpp", "cpp", "view.show();", "show();"};
    const GallerySourceFile style{"page.css", "css", ".title { color: red; }", {}};
    GalleryCodeBlock block(host.code, catalog.snippet("demo", "app"));
    block.setSourceFiles({host, style}, catalog.sourceFiles("demo", "app"));
    auto* tabs = block.findChild<fluent::navigation::SelectorBar*>("galleryCodeBlockSourceSelector");
    ASSERT_NE(tabs, nullptr);
    ASSERT_EQ(tabs->itemCount(), 3);
    EXPECT_EQ(tabs->itemAt(2).text, "CSS");
    tabs->setSelectedIndex(2);
    EXPECT_EQ(block.code(), style.code);
    EXPECT_EQ(block.language(), "css");
    block.setCodeLanguage(GalleryCodeLanguage::Python);
    EXPECT_EQ(tabs->selectedItem().text, "JavaScript");
    EXPECT_EQ(block.language(), "javascript");
    block.copy();
    EXPECT_EQ(QApplication::clipboard()->text(), "const count = 2;");

    block.setCodeLanguage(GalleryCodeLanguage::Cpp);
    const GallerySourceFile qml{"Page.qml", "qml", "Item {}", {}};
    block.setSourceFiles({host, qml});
    EXPECT_EQ(tabs->itemCount(), 2);
    EXPECT_EQ(block.code(), host.usageSnippet);
    auto* files = block.findChild<ComboBox*>("galleryCodeBlockFileSelector");
    ASSERT_NE(files, nullptr);
    files->setCurrentIndex(1);
    EXPECT_EQ(block.code(), qml.code);
    EXPECT_EQ(block.language(), "qml");
    block.setSourceFiles({host, style});
    EXPECT_TRUE(files->parentWidget()->isHidden());
    EXPECT_EQ(block.code(), host.usageSnippet);
    tabs->setSelectedIndex(2);
    EXPECT_EQ(block.code(), style.code);
    block.setSourceFiles({host});
    EXPECT_EQ(tabs->itemCount(), 2);
    EXPECT_EQ(block.code(), host.usageSnippet);
}

TEST_F(GalleryContentPagesTest, CodeBlockUsesBodySizedNativeMonospaceFont)
{
    GalleryCodeBlock block(QStringLiteral("auto value = compute();"));
    auto* code = block.findChild<QLabel*>(QStringLiteral("galleryCodeBlockText"));
    ASSERT_NE(code, nullptr);
    EXPECT_EQ(code->font().family(), QFontDatabase::systemFont(QFontDatabase::FixedFont).family());
    EXPECT_EQ(code->font().pixelSize(), Typography::FontSize::Body);
}

TEST_F(GalleryContentPagesTest, Contract_CodeBlockWrapsBothLanguagesAndRemeasuresOnResize)
{
    namespace vg = fluent::testutils::visual_geometry;
    const QString cppSource = QStringLiteral(
        "    const auto presentation = fluent::status_info::SplashScreen::Presentation::Simple;\n"
        "    splash->setText(QStringLiteral(\"Loading all resources and restoring the destination "
        "icon\"));");
    const QString pythonSource = QStringLiteral(
        "    presentation = fluentqt.SplashScreen.Presentation.Simple\n"
        "    splash.setText(\"Loading all resources and restoring the destination icon\")");
    GalleryCodeBlock block(cppSource, pythonSource);
    block.resize(760, block.height());
    block.show();
    block.setExpanded(true, /*animated=*/false);
    auto* label = vg::findRequiredChild<QLabel>(&block, QStringLiteral("galleryCodeBlockText"));
    auto* content = vg::findRequiredChild<QWidget>(&block, QStringLiteral("galleryCodeBlockContentInner"));
    ASSERT_NE(label, nullptr);
    ASSERT_NE(content, nullptr);

    for (const auto theme : {fluent::FluentElement::Light, fluent::FluentElement::Dark}) {
        fluent::FluentElement::setTheme(theme);
        for (const auto language : {GalleryCodeLanguage::Cpp, GalleryCodeLanguage::Python}) {
            block.setCodeLanguage(language);
            block.resize(760, block.height());
            QApplication::processEvents();
            const int wideHeight = block.height();
            EXPECT_TRUE(label->wordWrap());
            EXPECT_TRUE(label->hasHeightForWidth());
            EXPECT_GT(label->heightForWidth(170), label->heightForWidth(700));
            for (int width : {300, 460, 760}) {
                block.resize(width, block.height());
                QApplication::processEvents();
                EXPECT_EQ(block.width(), width);
                EXPECT_TRUE(vg::containedIn(label, content));
                EXPECT_TRUE(vg::containedIn(content, &block));
                EXPECT_GE(label->height(), label->heightForWidth(label->width()));
                EXPECT_EQ(block.code(), language == GalleryCodeLanguage::Cpp ? cppSource : pythonSource);
                if (width == 300)
                    EXPECT_GT(block.height(), wideHeight);
                if (width == 760)
                    EXPECT_EQ(block.height(), wideHeight);
            }
        }
    }
}

TEST_F(GalleryContentPagesTest, Contract_CodeBlockSelectionCopiesExactSourceAcrossLanguages)
{
    const QString cppSource = QStringLiteral(
        "prefix\tType::Nested::Value, \"real\u200bvalue\";  \r\n"
        "\t// keep  spaces\r\nsuffix");
    const QString pythonSource = QStringLiteral(
        "prefix\tfluentqt.Button.Style.Accent, \"real\u200bvalue\"  \r\n"
        "\t# keep  spaces\r\nsuffix");
    GalleryCodeBlock block(cppSource, pythonSource);
    block.setExpanded(true, /*animated=*/false);
    block.resize(520, block.sizeHint().height());
    block.show();
    auto* label = block.findChild<QLabel*>(QStringLiteral("galleryCodeBlockText"));
    ASSERT_NE(label, nullptr);
    ASSERT_NE(QApplication::clipboard(), nullptr);
    for (const auto language : {GalleryCodeLanguage::Cpp, GalleryCodeLanguage::Python, GalleryCodeLanguage::Cpp}) {
        block.setCodeLanguage(language);
        QApplication::processEvents();
        const QString source = block.code();
        QTextDocument document;
        document.setHtml(label->text());
        const QString rendered = document.toPlainText();
        const int selectionStart = QStringLiteral("prefix").size();
        const int selectionEnd = rendered.indexOf(QStringLiteral("suffix"));
        ASSERT_GT(selectionEnd, selectionStart);
        label->setSelection(selectionStart, selectionEnd - selectionStart);
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        const QString expected = source.mid(selectionStart, source.indexOf(QStringLiteral("suffix")) - selectionStart);
        EXPECT_EQ(QApplication::clipboard()->text(), expected);
        EXPECT_TRUE(QApplication::clipboard()->text().contains(QChar(0x200b)));

        QApplication::clipboard()->clear();
        QContextMenuEvent contextEvent(QContextMenuEvent::Mouse, label->rect().center(),
            label->mapToGlobal(label->rect().center()));
        QApplication::sendEvent(label, &contextEvent);
        auto* menu = qobject_cast<FluentMenu*>(QApplication::activePopupWidget());
        ASSERT_NE(menu, nullptr);
        QAction* copy = nullptr;
        for (QAction* action : menu->actions()) {
            if (actionUsesStandardKey(action, QKeySequence::Copy))
                copy = action;
        }
        ASSERT_NE(copy, nullptr);
        copy->trigger();
        EXPECT_EQ(QApplication::clipboard()->text(), expected);
        menu->close();

        QTest::keySequence(label, QKeySequence(QKeySequence::SelectAll));
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_EQ(QApplication::clipboard()->text(), source);
        block.copyButton()->click();
        EXPECT_EQ(QApplication::clipboard()->text(), source);

        // Even a single cell of an expanded tab maps back to that source tab.
        label->setSelection(selectionStart + 1, 1);
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("\t"));
        const int syntheticBreak = rendered.indexOf(QChar(0x200b));
        const int originalBreak = rendered.lastIndexOf(QChar(0x200b));
        ASSERT_GE(syntheticBreak, 0);
        ASSERT_GT(originalBreak, syntheticBreak);
        label->setSelection(syntheticBreak, 1);
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_TRUE(QApplication::clipboard()->text().isEmpty());
        label->setSelection(originalBreak, 1);
        QTest::keySequence(label, QKeySequence(QKeySequence::Copy));
        EXPECT_EQ(QApplication::clipboard()->text(), QString(QChar(0x200b)));
    }
}

TEST_F(GalleryContentPagesTest, Contract_CodeBlockSelectionOverridesWindowEditingShortcuts)
{
    const QString source = QStringLiteral("auto value = Type::Nested::Value;\r\n");
    GalleryCodeBlock block(source);
    block.setExpanded(true, /*animated=*/false);
    block.resize(520, block.sizeHint().height());
    block.show();
    block.activateWindow();
    auto* label = block.findChild<QLabel*>(QStringLiteral("galleryCodeBlockText"));
    ASSERT_NE(label, nullptr);
    ASSERT_NE(block.windowHandle(), nullptr);
    ASSERT_NE(QApplication::clipboard(), nullptr);
    label->setFocus(Qt::OtherFocusReason);
    ASSERT_TRUE(QTest::qWaitFor([&] { return label->hasFocus(); }, 5000));

    int competingCopies = 0;
    int competingSelections = 0;
    QAction windowCopy(QStringLiteral("Window copy"), &block);
    windowCopy.setShortcut(QKeySequence::Copy);
    windowCopy.setShortcutContext(Qt::WindowShortcut);
    block.addAction(&windowCopy);
    QObject::connect(&windowCopy, &QAction::triggered, &block, [&]() { ++competingCopies; });
    QAction windowSelectAll(QStringLiteral("Window select all"), &block);
    windowSelectAll.setShortcut(QKeySequence::SelectAll);
    windowSelectAll.setShortcutContext(Qt::WindowShortcut);
    block.addAction(&windowSelectAll);
    QObject::connect(&windowSelectAll, &QAction::triggered, &block, [&]() { ++competingSelections; });

    label->setSelection(0, 4);
    QApplication::clipboard()->setText(QStringLiteral("unchanged until Copy"));
    QKeyEvent shortcutProbe(QEvent::ShortcutOverride, Qt::Key_C, Qt::ControlModifier);
    QApplication::sendEvent(label, &shortcutProbe);
    EXPECT_TRUE(shortcutProbe.isAccepted());
    EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("unchanged until Copy"));

    // Deliver through the window so Qt's shortcut map runs before KeyPress.
    QTest::keySequence(block.windowHandle(), QKeySequence(QKeySequence::Copy));
    EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("auto"));
    EXPECT_EQ(competingCopies, 0);
    QTest::keySequence(block.windowHandle(), QKeySequence(QKeySequence::SelectAll));
    QTest::keySequence(block.windowHandle(), QKeySequence(QKeySequence::Copy));
    EXPECT_EQ(QApplication::clipboard()->text(), source);
    EXPECT_EQ(competingCopies, 0);
    EXPECT_EQ(competingSelections, 0);
}

TEST_F(GalleryContentPagesTest, DualLanguageCodeBlockSwitchesAndCopiesCurrentSource)
{
    const QString cppSource = QStringLiteral("auto* button = new Button();");
    const QString pythonSource = QStringLiteral("import fluentqt\n\nbutton = fluentqt.Button()\n");
    GalleryCodeBlock block(cppSource, pythonSource);
    ASSERT_NE(block.languageSelector(), nullptr);
    EXPECT_EQ(block.codeLanguage(), GalleryCodeLanguage::Cpp);
    EXPECT_EQ(block.code(), cppSource);

    auto* codeLabel = block.findChild<fluent::textfields::Label*>(QStringLiteral("galleryCodeBlockText"));
    ASSERT_NE(codeLabel, nullptr);
    EXPECT_TRUE(codeLabel->text().isEmpty()) << "Collapsed source must remain lazily highlighted";

    block.languageSelector()->pythonButton()->click();
    EXPECT_EQ(block.codeLanguage(), GalleryCodeLanguage::Python);
    EXPECT_EQ(block.code(), pythonSource);
    EXPECT_TRUE(codeLabel->text().isEmpty());

    block.setExpanded(true, /*animated=*/false);
    EXPECT_FALSE(codeLabel->text().isEmpty());
    EXPECT_TRUE(codeLabel->text().contains(QStringLiteral("fluentqt")));
    ASSERT_NE(QApplication::clipboard(), nullptr);
    block.copyButton()->click();
    EXPECT_EQ(QApplication::clipboard()->text(), pythonSource);

    block.languageSelector()->cppButton()->click();
    EXPECT_EQ(block.codeLanguage(), GalleryCodeLanguage::Cpp);
    EXPECT_EQ(block.code(), cppSource);
    EXPECT_TRUE(codeLabel->text().contains(QStringLiteral("Button")));
}

TEST_F(GalleryContentPagesTest, DualLanguageCodeBlockRemeasuresExpandedContent)
{
    const QString cppSource = QStringLiteral("Button button;");
    const QString pythonSource = QStringLiteral(
        "import fluentqt\n\n"
        "button = fluentqt.Button()\n"
        "button.setText(\"One\")\n"
        "button.setEnabled(True)\n"
        "button.setMinimumWidth(160)\n");
    GalleryCodeBlock block(cppSource, pythonSource);
    block.resize(520, block.sizeHint().height());
    block.show();
    QApplication::processEvents();
    block.setExpanded(true, /*animated=*/false);
    QApplication::processEvents();
    const int cppHeight = block.minimumHeight();

    block.setCodeLanguage(GalleryCodeLanguage::Python);
    QApplication::processEvents();
    EXPECT_GT(block.minimumHeight(), cppHeight);

    block.setCodeLanguage(GalleryCodeLanguage::Cpp);
    QApplication::processEvents();
    EXPECT_EQ(block.minimumHeight(), cppHeight);
}

TEST_F(GalleryContentPagesTest, BilingualReferenceCardSwitchesTeachingLanguage)
{
    const auto reference = galleryComponentReference(QStringLiteral("button"));
    ASSERT_TRUE(reference.hasPythonReference());
    GalleryComponentReferenceCard card(reference, /*showLanguageSelector=*/true);
    ASSERT_NE(card.languageSelector(), nullptr);

    card.languageSelector()->pythonButton()->click();
    EXPECT_EQ(card.codeLanguage(), GalleryCodeLanguage::Python);
    auto* pythonImport = card.findChild<fluent::textfields::Label*>(
        QStringLiteral("galleryComponentReferencePythonImport"));
    ASSERT_NE(pythonImport, nullptr);
    EXPECT_EQ(pythonImport->text(), reference.pythonImport);

    card.languageSelector()->cppButton()->click();
    EXPECT_EQ(card.codeLanguage(), GalleryCodeLanguage::Cpp);
    auto* cppHeader = card.findChild<fluent::textfields::Label*>(QStringLiteral("galleryComponentReferenceHeader"));
    ASSERT_NE(cppHeader, nullptr);
    EXPECT_EQ(cppHeader->text(), reference.header);
}

TEST_F(GalleryContentPagesTest, BilingualComponentPageSynchronizesUseAndSources)
{
    const auto* entry = galleryContentEntry(QStringLiteral("button"));
    ASSERT_NE(entry, nullptr);
    GalleryNavigationViewModel navigationViewModel;
    GalleryComponentPageOptions options;
    options.requestBilingualDocumentation = true;
    GalleryComponentPage page(*entry, navigationViewModel, options);

    ASSERT_TRUE(page.bilingualDocumentationEnabled());
    ASSERT_NE(page.referenceCard(), nullptr);
    ASSERT_NE(page.referenceCard()->languageSelector(), nullptr);
    ASSERT_FALSE(page.sampleCards().isEmpty());

    page.referenceCard()->languageSelector()->pythonButton()->click();
    EXPECT_EQ(page.codeLanguage(), GalleryCodeLanguage::Python);
    EXPECT_EQ(page.referenceCard()->codeLanguage(), GalleryCodeLanguage::Python);
    for (GallerySampleCard* card : page.sampleCards()) {
        ASSERT_NE(card, nullptr);
        ASSERT_NE(card->codeBlock(), nullptr);
        ASSERT_NE(card->codeBlock()->languageSelector(), nullptr);
        EXPECT_EQ(card->codeBlock()->codeLanguage(), GalleryCodeLanguage::Python);
    }

    GalleryCodeBlock* sourceBlock = page.sampleCards().last()->codeBlock();
    ASSERT_NE(sourceBlock, nullptr);
    sourceBlock->languageSelector()->cppButton()->click();
    EXPECT_EQ(page.codeLanguage(), GalleryCodeLanguage::Cpp);
    EXPECT_EQ(page.referenceCard()->codeLanguage(), GalleryCodeLanguage::Cpp);
    for (GallerySampleCard* card : page.sampleCards()) {
        ASSERT_NE(card, nullptr);
        ASSERT_NE(card->codeBlock(), nullptr);
        EXPECT_EQ(card->codeBlock()->codeLanguage(), GalleryCodeLanguage::Cpp);
    }
}

TEST_F(GalleryContentPagesTest, NativeComponentPageKeepsCppOnlyPresentation)
{
    EXPECT_FALSE(fluent::gallery::platform::capabilities().showsBilingualDocumentation);
    GalleryWindow window;
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    ASSERT_NE(page->referenceCard(), nullptr);
    EXPECT_EQ(page->referenceCard()->languageSelector(), nullptr);
    EXPECT_EQ(page->referenceCard()->codeLanguage(), GalleryCodeLanguage::Cpp);
    ASSERT_FALSE(page->sampleCards().isEmpty());

    for (GallerySampleCard* card : page->sampleCards()) {
        ASSERT_NE(card->codeBlock(), nullptr);
        EXPECT_FALSE(card->codeBlock()->hasPythonCode());
        EXPECT_EQ(card->codeBlock()->languageSelector(), nullptr);
        EXPECT_EQ(card->codeBlock()->codeLanguage(), GalleryCodeLanguage::Cpp);
    }
}

TEST_F(GalleryContentPagesTest, CodeBlockUsesFluentReadOnlyContextMenu)
{
    const QString source = QStringLiteral("auto value = compute();");
    GalleryCodeBlock block(source);
    block.setExpanded(true, /*animated=*/false);
    block.resize(520, block.sizeHint().height());
    block.show();
    QApplication::processEvents();

    auto* code = block.findChild<QLabel*>(QStringLiteral("galleryCodeBlockText"));
    ASSERT_NE(code, nullptr);
    code->setSelection(0, 4);
    ASSERT_TRUE(code->hasSelectedText());

    bool sawFluentMenu = false;
    bool sawCopy = false;
    bool sawSelectAll = false;
    bool sawCopyIcon = false;
    bool sawSelectAllIcon = false;
    QTimer::singleShot(0, [&]() {
        auto* menu = qobject_cast<FluentMenu*>(QApplication::activePopupWidget());
        sawFluentMenu = menu != nullptr;
        if (!menu)
            return;

        EXPECT_EQ(menu->objectName(), QStringLiteral("FluentLabel.ContextMenu"));
        EXPECT_EQ(menu->fontStyle(), Typography::FontRole::Caption);
        EXPECT_EQ(menu->font().pixelSize(), Typography::FontSize::Caption);
        for (QAction* action : menu->actions()) {
            ASSERT_NE(action, nullptr);
            if (!action->isSeparator()) {
                EXPECT_LT(menu->actionGeometry(action).height(), ::Spacing::ControlHeight::Standard);
            }
            if (!action->icon().isNull()) {
                const QSize iconSize = action->icon().actualSize(QSize(64, 64));
                const int maximumBackingExtent = qCeil(
                    Typography::IconSize::Standard * qMax<qreal>(1.0, menu->devicePixelRatioF()));
                EXPECT_LE(iconSize.width(), maximumBackingExtent);
                EXPECT_LE(iconSize.height(), maximumBackingExtent);
            }
            if (actionUsesStandardKey(action, QKeySequence::Copy)) {
                sawCopy = true;
                sawCopyIcon = !action->icon().isNull();
                EXPECT_TRUE(action->isEnabled());
                action->trigger();
            } else if (actionUsesStandardKey(action, QKeySequence::SelectAll)) {
                sawSelectAll = true;
                sawSelectAllIcon = !action->icon().isNull();
                EXPECT_TRUE(action->isEnabled());
            }
        }
        menu->close();
    });

    const QPoint localPosition = code->rect().center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, localPosition, code->mapToGlobal(localPosition));
    QApplication::sendEvent(code, &event);

    EXPECT_TRUE(event.isAccepted());
    ASSERT_TRUE(QTest::qWaitFor([&] { return sawFluentMenu; }, 1000));
    EXPECT_TRUE(sawFluentMenu);
    EXPECT_TRUE(sawCopy);
    EXPECT_TRUE(sawSelectAll);
    EXPECT_TRUE(sawCopyIcon);
    EXPECT_TRUE(sawSelectAllIcon);
    ASSERT_NE(QApplication::clipboard(), nullptr);
    EXPECT_EQ(QApplication::clipboard()->text(), QStringLiteral("auto"));
}

TEST_F(GalleryContentPagesTest, ComponentReferenceValuesUseSharedFluentContextMenu)
{
    const fluent::gallery::GalleryComponentReference reference{QStringLiteral("<FluentQt/MenusToolbars.h>"),
        QStringLiteral("fluent::menus_toolbars::CommandBar"), QStringLiteral("FluentQt::FluentQt")};
    GalleryComponentReferenceCard card(reference);
    card.resize(620, card.sizeHint().height());
    card.show();
    QApplication::processEvents();

    auto* value = card.findChild<fluent::textfields::Label*>(QStringLiteral("galleryComponentReferenceHeader"));
    ASSERT_NE(value, nullptr);
    value->setSelection(0, 9);
    ASSERT_TRUE(value->hasSelectedText());

    bool sawFluentMenu = false;
    QTimer::singleShot(0, [&]() {
        auto* menu = qobject_cast<FluentMenu*>(QApplication::activePopupWidget());
        sawFluentMenu = menu != nullptr;
        if (!menu)
            return;

        EXPECT_EQ(menu->objectName(), QStringLiteral("FluentLabel.ContextMenu"));
        EXPECT_EQ(menu->font().pixelSize(), Typography::FontSize::Caption);
        menu->close();
    });

    const QPoint localPosition = value->rect().center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, localPosition, value->mapToGlobal(localPosition));
    QApplication::sendEvent(value, &event);

    EXPECT_TRUE(event.isAccepted());
    ASSERT_TRUE(QTest::qWaitFor([&] { return sawFluentMenu; }, 1000));
    EXPECT_TRUE(sawFluentMenu);
}

TEST_F(GalleryContentPagesTest, CodeBlockExpansionKeepsFoundationPageGeometryStable)
{
    GalleryWindow window;
    window.resize(1200, 790);
    ASSERT_TRUE(window.selectRoute(QStringLiteral("foundation-geometry")));
    window.show();
    QApplication::processEvents();

    auto* page = waitForCurrentPage<GalleryFoundationTopicPage>(window);
    ASSERT_NE(page, nullptr);
    auto* codeBlock = page->findChild<GalleryCodeBlock*>();
    ASSERT_NE(codeBlock, nullptr);
    auto* codeHeader = codeBlock->findChild<QWidget*>(QStringLiteral("galleryCodeBlockHeader"));
    ASSERT_NE(codeHeader, nullptr);
    auto* scrollView = page->findChild<fluent::scrolling::ScrollView*>();
    ASSERT_NE(scrollView, nullptr);
    ASSERT_NE(scrollView->viewport(), nullptr);
    QWidget* scrollContent = scrollView->widget();
    ASSERT_NE(scrollContent, nullptr);
    QLayout* pageLayout = scrollContent->layout();
    ASSERT_NE(pageLayout, nullptr);

    fluent::textfields::Label* cornerHeader = nullptr;
    fluent::textfields::Label* strokeHeader = nullptr;
    for (auto* label : page->findChildren<fluent::textfields::Label*>(QStringLiteral("galleryContentSectionHeader"))) {
        if (label->text() == QStringLiteral("Corner radius"))
            cornerHeader = label;
        else if (label->text() == QStringLiteral("Stroke widths"))
            strokeHeader = label;
    }
    ASSERT_NE(cornerHeader, nullptr);
    ASSERT_NE(strokeHeader, nullptr);

    QWidget* radiusCard = nullptr;
    for (int i = 0; i + 1 < pageLayout->count(); ++i) {
        if (pageLayout->itemAt(i)->widget() != cornerHeader)
            continue;
        for (int candidate = i + 1; candidate < pageLayout->count(); ++candidate) {
            if (QWidget* widget = pageLayout->itemAt(candidate)->widget()) {
                radiusCard = widget;
                break;
            }
        }
        break;
    }
    ASSERT_NE(radiusCard, nullptr);

    const QRect radiusGeometry = radiusCard->geometry();
    const QRect strokeGeometry = strokeHeader->geometry();
    const auto codeHeaderViewportY = [&]() {
        return scrollView->viewport()->mapFromGlobal(codeHeader->mapToGlobal(QPoint(0, 0))).y();
    };
    const int anchoredHeaderY = codeHeaderViewportY();

    QVector<int> sampledRadiusHeights;
    QVector<int> sampledStrokeTops;
    QVector<int> sampledHeaderYs;
    QVector<int> sampledContentDeficits;
    const auto captureGeometry = [&]() {
        sampledRadiusHeights.append(radiusCard->height());
        sampledStrokeTops.append(strokeHeader->y());
        sampledHeaderYs.append(codeHeaderViewportY());
        const int requiredHeight = qMax(scrollView->viewport()->height(), pageLayout->minimumSize().height());
        sampledContentDeficits.append(requiredHeight - scrollContent->height());
    };

    int finishedTransitions = 0;
    QObject::connect(codeBlock, &GalleryCodeBlock::expansionTransitionFinished, &window, [&finishedTransitions]() {
        ++finishedTransitions;
    });
    const auto waitForTransition = [&](int expectedCount) {
        QElapsedTimer timer;
        timer.start();
        while (finishedTransitions < expectedCount && timer.elapsed() < 1000) {
            QApplication::processEvents(QEventLoop::AllEvents, 5);
            captureGeometry();
            QTest::qWait(2);
        }
        QApplication::processEvents(QEventLoop::AllEvents, 5);
        QTest::qWait(2);
        QApplication::processEvents(QEventLoop::AllEvents, 5);
        captureGeometry();
        ASSERT_EQ(finishedTransitions, expectedCount);
    };

    codeBlock->setExpanded(true);
    waitForTransition(1);
    codeBlock->setExpanded(false);
    waitForTransition(2);

    // Event-loop scheduling can coalesce animation ticks on a busy Windows host. The contract is
    // that every geometry sample observed across both transitions stays stable, not that the test
    // runner must wake for a fixed number of frames.
    // zh_CN: Windows 忙碌时事件循环会合并动画 tick；契约是展开/收起期间所有已观测几何保持稳定，而非固定采到 8 帧。
    ASSERT_GE(sampledRadiusHeights.size(), 2);
    for (int height : sampledRadiusHeights)
        EXPECT_EQ(height, radiusGeometry.height());
    for (int top : sampledStrokeTops)
        EXPECT_EQ(top, strokeGeometry.top());
    for (int headerY : sampledHeaderYs)
        EXPECT_NEAR(headerY, anchoredHeaderY, 1);
    for (int deficit : sampledContentDeficits)
        EXPECT_LE(deficit, 0);
    EXPECT_EQ(radiusCard->geometry(), radiusGeometry);
    EXPECT_EQ(strokeHeader->geometry(), strokeGeometry);
}

TEST_F(GalleryContentPagesTest, CodeBlockExpansionKeepsSampleChromeStable)
{
    GalleryWindow window;
    window.resize(1180, 760);
    ASSERT_TRUE(window.selectRoute(QStringLiteral("button")));
    window.show();
    QApplication::processEvents();
    ASSERT_TRUE(QTest::qWaitFor(
        [&] { return window.findChild<QWidget*>(QStringLiteral("gallerySplashScreen")) == nullptr; }, 60000));

    auto* page = waitForCurrentPage<GalleryComponentPage>(window);
    ASSERT_NE(page, nullptr);
    ASSERT_GE(page->sampleCards().size(), 1);

    GallerySampleCard* card = page->sampleCards().last();
    ASSERT_NE(card, nullptr);
    EXPECT_NE(qobject_cast<fluent::AnchorLayout*>(card->layout()), nullptr);
    ASSERT_NE(card->titleLabel(), nullptr);
    auto* preview = card->findChild<QWidget*>(QStringLiteral("gallerySampleCardPreview"));
    ASSERT_NE(preview, nullptr);
    GalleryCodeBlock* codeBlock = card->codeBlock();
    ASSERT_NE(codeBlock, nullptr);
    auto* content = codeBlock->findChild<QWidget*>(QStringLiteral("galleryCodeBlockContent"));
    ASSERT_NE(content, nullptr);
    auto* contentInner = codeBlock->findChild<QWidget*>(QStringLiteral("galleryCodeBlockContentInner"));
    ASSERT_NE(contentInner, nullptr);
    auto* header = codeBlock->findChild<QWidget*>(QStringLiteral("galleryCodeBlockHeader"));
    ASSERT_NE(header, nullptr);
    auto* scrollView = page->findChild<fluent::scrolling::ScrollView*>();
    ASSERT_NE(scrollView, nullptr);
    QScrollBar* verticalBar = scrollView->verticalScrollBar();
    ASSERT_NE(verticalBar, nullptr);

    QWidget* followingWidget = nullptr;
    // Samples may be grouped in a container for incremental construction. The
    // next page section remains the anchor even when it is not a direct sibling.
    for (QWidget* item = card; item && item != page && !followingWidget; item = item->parentWidget()) {
        QLayout* parentLayout = item->parentWidget() ? item->parentWidget()->layout() : nullptr;
        if (!parentLayout)
            continue;
        const int itemIndex = parentLayout->indexOf(item);
        if (itemIndex < 0)
            continue;
        for (int i = itemIndex + 1; i < parentLayout->count(); ++i) {
            QWidget* candidate = parentLayout->itemAt(i)->widget();
            if (candidate && candidate->isVisibleTo(page)) {
                followingWidget = candidate;
                break;
            }
        }
    }
    ASSERT_NE(followingWidget, nullptr);

    // Reproduce the user-visible case: the page is at its old maximum when the
    // final source block starts growing. Its header must stay under the pointer.
    // zh_CN: 复现页面位于旧最大滚动值时展开末尾源码块的场景，标题需保持在指针下方。
    verticalBar->setValue(verticalBar->maximum());
    QApplication::processEvents();
    const int anchoredScrollValue = verticalBar->value();
    EXPECT_GT(anchoredScrollValue, 0);

    const auto headerViewportY = [&]() {
        return scrollView->viewport()->mapFromGlobal(header->mapToGlobal(QPoint(0, 0))).y();
    };
    const int anchoredHeaderY = headerViewportY();
    const auto currentFollowingGap = [&]() {
        return mappedRectInAncestor(followingWidget, page).top() - (mappedRectInAncestor(card, page).bottom() + 1);
    };
    const int followingGap = currentFollowingGap();

    const QRect titleGeometry = card->titleLabel()->geometry();
    const QRect previewGeometry = preview->geometry();
    const QRect collapsedCodeGeometry = codeBlock->geometry();

    QVector<int> sampledHeaderYs;
    QVector<int> sampledBlockHeights;
    QVector<int> sampledCardHeights;
    QVector<int> sampledFollowingGaps;
    auto capturePaintableGeometry = [&]() {
        sampledHeaderYs.append(headerViewportY());
        sampledFollowingGaps.append(currentFollowingGap());
    };
    auto captureAnimationHeight = [&]() {
        sampledBlockHeights.append(codeBlock->height());
        sampledCardHeights.append(card->height());
    };
    class PaintGeometryProbe final : public QObject {
    public:
        std::function<void()> capture;

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            if (event && event->type() == QEvent::Paint && capture)
                capture();
            return QObject::eventFilter(watched, event);
        }
    } paintProbe;
    paintProbe.capture = capturePaintableGeometry;
    card->installEventFilter(&paintProbe);
    followingWidget->installEventFilter(&paintProbe);
    const auto samplesText = [](const QVector<int>& samples) {
        QStringList values;
        values.reserve(samples.size());
        for (int value : samples)
            values.append(QString::number(value));
        return values.join(QLatin1Char(',')).toStdString();
    };
    QObject::connect(codeBlock, &GalleryCodeBlock::layoutHeightChanged, &window, [&captureAnimationHeight]() {
        captureAnimationHeight();
    });

    int finishedTransitions = 0;
    QObject::connect(codeBlock, &GalleryCodeBlock::expansionTransitionFinished, &window, [&finishedTransitions]() {
        ++finishedTransitions;
    });
    const auto waitForTransition = [&]() {
        QElapsedTimer timer;
        timer.start();
        while (finishedTransitions == 0 && timer.elapsed() < 1000) {
            QApplication::processEvents(QEventLoop::AllEvents, 5);
            capturePaintableGeometry();
            QTest::qWait(2);
        }
        QApplication::processEvents(QEventLoop::AllEvents, 5);
        QTest::qWait(2); // run the card's queued final anchor correction
        QApplication::processEvents(QEventLoop::AllEvents, 5);
        capturePaintableGeometry();
        ASSERT_EQ(finishedTransitions, 1);
    };

    codeBlock->setExpanded(true);
    const int targetContentHeight = contentInner->height();
    EXPECT_GT(targetContentHeight, 0);
    waitForTransition();

    ASSERT_GE(sampledHeaderYs.size(), 4);
    for (int value : sampledHeaderYs)
        EXPECT_NEAR(value, anchoredHeaderY, 1);
    for (int gap : sampledFollowingGaps)
        EXPECT_EQ(gap, followingGap)
            << "gaps=" << samplesText(sampledFollowingGaps) << " blockHeights=" << samplesText(sampledBlockHeights)
            << " cardHeights=" << samplesText(sampledCardHeights);
    EXPECT_TRUE(std::is_sorted(sampledBlockHeights.cbegin(), sampledBlockHeights.cend()))
        << "block heights must grow monotonically: " << samplesText(sampledBlockHeights);
    EXPECT_TRUE(std::is_sorted(sampledCardHeights.cbegin(), sampledCardHeights.cend()))
        << "card heights must grow monotonically: " << samplesText(sampledCardHeights);

    EXPECT_EQ(card->titleLabel()->geometry(), titleGeometry);
    EXPECT_EQ(preview->geometry(), previewGeometry);
    EXPECT_EQ(codeBlock->geometry().topLeft(), collapsedCodeGeometry.topLeft());
    EXPECT_EQ(codeBlock->geometry().width(), collapsedCodeGeometry.width());
    EXPECT_EQ(contentInner->geometry().topLeft(), QPoint(0, 0));
    EXPECT_EQ(contentInner->height(), targetContentHeight);
    EXPECT_GT(codeBlock->height(), collapsedCodeGeometry.height());
    EXPECT_EQ(verticalBar->value(), anchoredScrollValue);

    const int expandedBlockHeight = codeBlock->height();
    sampledHeaderYs.clear();
    sampledBlockHeights.clear();
    sampledCardHeights.clear();
    sampledFollowingGaps.clear();
    finishedTransitions = 0;
    codeBlock->setExpanded(false);
    waitForTransition();

    ASSERT_GE(sampledHeaderYs.size(), 4);
    for (int value : sampledHeaderYs)
        EXPECT_NEAR(value, anchoredHeaderY, 1);
    for (int gap : sampledFollowingGaps)
        EXPECT_EQ(gap, followingGap) << samplesText(sampledFollowingGaps);
    EXPECT_TRUE(std::is_sorted(sampledBlockHeights.crbegin(), sampledBlockHeights.crend()))
        << "block heights must shrink monotonically: " << samplesText(sampledBlockHeights);
    EXPECT_TRUE(std::is_sorted(sampledCardHeights.crbegin(), sampledCardHeights.crend()))
        << "card heights must shrink monotonically: " << samplesText(sampledCardHeights);
    EXPECT_LT(codeBlock->height(), expandedBlockHeight);
    EXPECT_EQ(codeBlock->height(), collapsedCodeGeometry.height());
    EXPECT_EQ(verticalBar->value(), anchoredScrollValue);
}

TEST_F(GalleryContentPagesTest, GalleryToastUsesOverlayMarginAndSuccessBadge)
{
    QWidget host;
    host.resize(800, 600);

    fluent::gallery::showGalleryToast(&host, QStringLiteral("Copied to clipboard"));

    auto* toast = host.findChild<QWidget*>(QStringLiteral("galleryToast"));
    ASSERT_NE(toast, nullptr);
    ASSERT_NE(toast->layout(), nullptr);
    EXPECT_EQ(toast->layout()->contentsMargins(), fluent::overlay::uniformShadowMargins());

    auto* card = toast->findChild<QFrame*>(QStringLiteral("galleryToastCard"));
    ASSERT_NE(card, nullptr);
    EXPECT_EQ(card->geometry(), fluent::overlay::visibleCardRect(toast->rect()));
    EXPECT_EQ(card->height(), 52);
    EXPECT_GE(card->width(), 220);
    EXPECT_LT(card->width(), 300);
    EXPECT_EQ(toast->size(), toast->sizeHint());
    EXPECT_EQ(toast->size(), fluent::overlay::outerSizeForVisibleCard(card->size()));

    auto* icon = toast->findChild<fluent::FontIcon*>(QStringLiteral("galleryToastIcon"));
    ASSERT_NE(icon, nullptr);
    EXPECT_EQ(icon->size(), QSize(Typography::IconSize::Standard, Typography::IconSize::Standard));
    EXPECT_EQ(icon->glyph(), Typography::Icons::glyph(QStringLiteral("ic_fluent_checkmark_circle_16_regular")));

    auto* reusableToast = qobject_cast<fluent::status_info::Toast*>(toast);
    ASSERT_NE(reusableToast, nullptr);
    EXPECT_EQ(reusableToast->severity(), fluent::status_info::Toast::Success);
    EXPECT_EQ(reusableToast->placementMargins(), QMargins(16, 36 + 14, 16, 16));
    EXPECT_EQ(reusableToast->updateKey(), QStringLiteral("gallery.action-feedback"));
    EXPECT_EQ(reusableToast->duration(), 2200);

    auto* opacity = qobject_cast<QGraphicsOpacityEffect*>(toast->graphicsEffect());
    ASSERT_NE(opacity, nullptr);
    reusableToast->setAnimationEnabled(false);
    EXPECT_DOUBLE_EQ(reusableToast->toastProgress(), 1.0);
    EXPECT_FALSE(opacity->isEnabled());

    QImage rendered(toast->size(), QImage::Format_ARGB32_Premultiplied);
    rendered.fill(Qt::transparent);
    toast->render(&rendered);

    const QRect cardRect = fluent::overlay::visibleCardRect(toast->rect());
    const auto alphaAt = [&rendered](const QPoint& point) { return QColor::fromRgba(rendered.pixel(point)).alpha(); };
    const int topHaloAlpha = alphaAt(QPoint(cardRect.center().x(), cardRect.top() - 4));
    const int bottomShadowAlpha = alphaAt(QPoint(cardRect.center().x(), cardRect.bottom() + 8));
    EXPECT_LT(topHaloAlpha, 10);
    EXPECT_GT(bottomShadowAlpha, topHaloAlpha);
    EXPECT_LT(bottomShadowAlpha, 48);
}

TEST_F(GalleryContentPagesTest, HeatMapWorkbenchDisplaysItsCompiledSourceAndVariedMatrices)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(
        findSampleById(QStringLiteral("heat-map-chart"), QStringLiteral("heat-map-chart-interactive"), &sample));
    QFile source(QStringLiteral(":/app/samples/HeatMapWorkbenchSample.h"));
    ASSERT_TRUE(source.open(QIODevice::ReadOnly | QIODevice::Text));
    EXPECT_EQ(sample.codeSnippet.trimmed(), QString::fromUtf8(source.readAll()).trimmed());
    const auto python = fluent::gallery::galleryPythonSourceFiles(QStringLiteral("heat-map-chart"), sample.id);
    ASSERT_EQ(python.size(), 1);
    EXPECT_EQ(python.first().name, QStringLiteral("heat_map_workbench.py"));
    EXPECT_TRUE(python.first().code.contains(QStringLiteral("application.exec()")));
    EXPECT_TRUE(python.first().code.contains(QStringLiteral("size_combo.currentIndexChanged.connect(update_size)")));

    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    ASSERT_TRUE(panel && panel->layout());
    EXPECT_EQ(panel->layout()->count(), 4);
    auto* chart = panel->findChild<fluent::charts::HeatMapChart*>(QStringLiteral("heatMapInteractivePreview"));
    auto* size = panel->findChild<fluent::basicinput::ComboBox*>(QStringLiteral("heatMapSizeCombo"));
    ASSERT_TRUE(chart && chart->model() && size);
    auto* model = chart->model();
    EXPECT_TRUE(std::isnan(model->valueAt(6, 12)));
    const double first = 18 + 42 * std::exp(-14 * (0.34 * 0.34 + 0.62 * 0.62))
        + 28 * std::exp(-20 * (0.76 * 0.76 + 0.28 * 0.28));
    const QVector<QSize> dimensions{{8, 6}, {24, 18}, {128, 128}, {1000, 1000}};
    for (int i = 0; i < dimensions.size(); ++i) {
        size->setCurrentIndex(i);
        EXPECT_EQ(model->columnCount(), dimensions.at(i).width());
        EXPECT_EQ(model->rowCount(), dimensions.at(i).height());
        EXPECT_LT(model->minimumValue(), model->maximumValue());
        EXPECT_NEAR(model->valueAt(0, 0), i == 0 ? 12.0 : first, 1e-10);
    }
}

TEST_F(GalleryContentPagesTest, ReplayReflowsWithoutClippingEventsOrLosingThePlaybackRange)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("timeline", "timeline-replay", &sample));
    // Resize the embedded card without racing native top-level resize acknowledgements.
    QWidget host;
    host.resize(1200, 640);
    GallerySampleCard card(sample, &host);
    auto* root = card.previewWidget();
    ASSERT_TRUE(root);
    auto* timeline = root->findChild<fluent::collections::Timeline*>();
    auto* replay = root->findChild<fluent::collections::TimeScrubber*>();
    ASSERT_TRUE(timeline && replay);
    replay->setSelection(8000, 20000);
    replay->setPosition(9000);
    host.show();
    ASSERT_TRUE(QTest::qWaitForWindowExposed(&host));
    for (auto direction : {Qt::LeftToRight, Qt::RightToLeft}) {
        card.setLayoutDirection(direction);
        for (int width : {1200, 760, 390, 330, 1200}) {
            SCOPED_TRACE(width);
            card.resize(width, 640);
            ASSERT_TRUE(tests::support::waitForStableLayouts({&card, root}));
            ASSERT_EQ(card.width(), width);
            const auto events = timeline->geometry();
            const auto controls = replay->geometry();
            EXPECT_TRUE(root->rect().contains(events.united(controls)));
            EXPECT_TRUE(root->parentWidget()->rect().contains(root->geometry()));
            EXPECT_LE(controls.width(), 448);
            EXPECT_EQ(timeline->verticalScrollBar()->maximum(), 0);
            if (width >= 760) {
                EXPECT_LT(root->height(), events.height() + controls.height());
                if (direction == Qt::LeftToRight)
                    EXPECT_LT(events.right(), controls.left());
                else
                    EXPECT_LT(controls.right(), events.left());
            } else {
                EXPECT_LT(events.bottom(), controls.top());
            }
            EXPECT_EQ(timeline->currentIndex().row(), 0);
            EXPECT_EQ(replay->position(), 9000);
            EXPECT_EQ(replay->selectionStart(), 8000);
            EXPECT_EQ(replay->selectionEnd(), 20000);
        }
    }
}

TEST_F(GalleryContentPagesTest, ReplayAndLocalCitationsNavigateToSource)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("timeline", "timeline-replay", &sample));
    std::unique_ptr<QWidget> replaySample(sample.createPreview(nullptr));
    auto* replay = replaySample->findChild<fluent::collections::TimeScrubber*>();
    auto* timeline = replaySample->findChild<fluent::collections::Timeline*>();
    ASSERT_TRUE(replay && timeline);
    EXPECT_EQ(timeline->currentIndex().row(), 1);
    emit timeline->clicked(timeline->model()->index(2, 0));
    EXPECT_EQ(replay->position(), 26000);
    replay->setPosition(9000);
    EXPECT_EQ(timeline->currentIndex().row(), 0);
    replaySample->resize(520, 420);
    ASSERT_TRUE(tests::support::showAndFocusWidget(timeline));
    auto* window = replaySample->windowHandle();
    ASSERT_NE(window, nullptr);
    replay->setSelection(8000, 20000);
    QTest::keyClick(window, Qt::Key_Down);
    EXPECT_EQ(timeline->currentIndex().row(), 1);
    EXPECT_EQ(replay->position(), 9000);
    QTest::keyClick(window, Qt::Key_Return);
    EXPECT_EQ(replay->position(), 18000);
    EXPECT_EQ(replay->selectionStart(), 8000);
    EXPECT_EQ(replay->selectionEnd(), 20000);
    QTest::keyClick(window, Qt::Key_Down);
    EXPECT_EQ(timeline->currentIndex().row(), 2);
    QTest::keyClick(window, Qt::Key_Space);
    EXPECT_EQ(replay->position(), 26000);
    EXPECT_EQ(replay->selectionEnd(), replay->duration());
    ASSERT_TRUE(findSampleById("markdown-view", "markdown-view-citations", &sample));
    std::unique_ptr<QWidget> cited(sample.createPreview(nullptr));
    auto* report = cited->findChild<fluent::textfields::MarkdownView*>();
    auto* diff = cited->findChild<fluent::textfields::DiffView*>();
    ASSERT_TRUE(report && diff);
    auto* link = report->findChild<QLabel*>("fluentMarkdownParagraphBlock");
    ASSERT_NE(link, nullptr);
    emit link->linkActivated("cite:cfg.temp");
    EXPECT_EQ(diff->currentHunkIndex(), 1);
    emit link->linkActivated("cite:cfg.fan");
    EXPECT_EQ(diff->currentHunkIndex(), 0);
}

TEST_F(GalleryContentPagesTest, HeatMapInspectorKeepsExactMatchesAndProfilesAcrossViews)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("heat-map-chart", "heat-map-chart-inspector", &sample));
    QFile source(":/app/samples/HeatMapInspectorSample.h");
    ASSERT_TRUE(source.open(QIODevice::ReadOnly | QIODevice::Text));
    EXPECT_EQ(sample.codeSnippet.trimmed(), QString::fromUtf8(source.readAll()).trimmed());
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* chart = panel->findChild<fluent::charts::HeatMapChart*>("heatInspectorChart");
    auto* line = panel->findChild<fluent::charts::ChartView*>("heatInspectorProfile");
    auto* sizes = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorSize");
    auto* hits = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorHits");
    auto* mode = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorView");
    auto* axis = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorAxis");
    auto* range = panel->findChild<fluent::basicinput::RangeSlider*>("heatInspectorRange");
    auto* reset = panel->findChild<fluent::basicinput::Button*>("heatInspectorReset");
    auto* terrain = panel->findChild<QWidget*>("heatInspectorTerrain");
    ASSERT_TRUE(chart && line && sizes && hits && mode && axis && range && reset && terrain);
    ASSERT_EQ(hits->count(), 100);
    sizes->setCurrentIndex(1);
    ASSERT_EQ(hits->count(), 100);
    mode->setCurrentIndex(1);
    const auto contours = terrain->grab().toImage();
    ASSERT_FALSE(contours.isNull());
    mode->setCurrentIndex(2);
    EXPECT_NE(terrain->grab().toImage(), contours);
    hits->setCurrentIndex(1);
    EXPECT_EQ(mode->currentIndex(), 0);
    EXPECT_EQ(chart->visibleRowCount(), 17);
    EXPECT_EQ(chart->currentRow(), 50);
    EXPECT_EQ(chart->currentColumn(), 150);
    ASSERT_EQ(line->model()->rowCount(), 1000);
    EXPECT_EQ(line->currentRow(), 150);
    EXPECT_EQ(line->model()->pointAt(150).y(), 83);
    const auto original = chart->model()->dataSnapshot();
    const auto csv = chart->exportCsv(true);
    ASSERT_FALSE(csv.isEmpty());
    sizes->setCurrentIndex(0);
    EXPECT_EQ(chart->visibleRowCount(), 120);
    EXPECT_EQ(line->model()->rowCount(), 120);
    sizes->setCurrentIndex(1);
    EXPECT_EQ(chart->model()->dataSnapshot().rawValues(), original.rawValues());
    EXPECT_EQ(chart->visibleRowCount(), 1000);
    hits->setCurrentIndex(1);
    EXPECT_EQ(chart->exportCsv(true), csv);
    chart->resetVisibleRegion();
    ASSERT_FALSE(chart->isZoomed());
    EXPECT_EQ(hits->currentIndex(), -1);
    hits->setCurrentIndex(1);
    EXPECT_EQ(chart->visibleRowCount(), 17);
    axis->setCurrentIndex(1);
    EXPECT_EQ(line->currentRow(), 50);
    EXPECT_EQ(line->model()->pointAt(51).y(), chart->model()->valueAt(51, 150));
    range->setValues(92, 95);
    EXPECT_EQ(hits->count(), 0);
    EXPECT_FALSE(hits->isEnabled());
    range->setValues(96, 100);
    ASSERT_EQ(hits->count(), 1);
    hits->setCurrentIndex(0);
    EXPECT_EQ(chart->firstVisibleRow(), 0);
    EXPECT_EQ(chart->firstVisibleColumn(), 0);
    EXPECT_EQ(chart->currentRow(), 1);
    EXPECT_EQ(chart->currentColumn(), 1);
    reset->click();
    EXPECT_FALSE(chart->isZoomed());
    chart->setCurrentCell(425, 575);
    EXPECT_TRUE(std::isnan(line->model()->pointAt(425).y()));
}

TEST_F(GalleryContentPagesTest, HeatMapInspectorEscapeHonorsPopupAndPickerFocus)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("heat-map-chart", "heat-map-chart-inspector", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* chart = panel->findChild<fluent::charts::HeatMapChart*>("heatInspectorChart");
    auto* hits = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorHits");
    ASSERT_TRUE(chart && hits);
    panel->resize(820, 840);
    ASSERT_TRUE(tests::support::showAndFocusWidget(hits));
    auto* window = panel->windowHandle();
    ASSERT_NE(window, nullptr);
    QTest::keyClick(window, Qt::Key_Down);
    ASSERT_EQ(chart->visibleRowCount(), 17);
    hits->showPopup();
    ASSERT_TRUE(QTest::qWaitFor([&] { return QApplication::focusWidget() && !hits->hasFocus(); }));
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
    ASSERT_TRUE(QTest::qWaitFor([&] { return hits->hasFocus(); }));
    EXPECT_EQ(chart->visibleRowCount(), 17);
    QTest::keyClick(window, Qt::Key_Escape);
    EXPECT_EQ(chart->visibleRowCount(), 120);
    EXPECT_EQ(hits->currentIndex(), -1);
    QTest::keyClick(window, Qt::Key_Down);
    EXPECT_EQ(chart->visibleRowCount(), 17);
    EXPECT_EQ(hits->currentIndex(), 0);
}

TEST_F(GalleryContentPagesTest, HeatMapInspectorReusesProfilesAndRealignsTheCursor)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("heat-map-chart", "heat-map-chart-inspector", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* chart = panel->findChild<fluent::charts::HeatMapChart*>("heatInspectorChart");
    auto* line = panel->findChild<fluent::charts::ChartView*>("heatInspectorProfile");
    auto* axis = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorAxis");
    ASSERT_TRUE(chart && line && axis);
    panel->resize(860, 920);
    panel->show();
    QApplication::processEvents();
    QSignalSpy resets(line->model(), &QAbstractItemModel::modelReset);
    chart->setCurrentCell(6, 18);
    EXPECT_EQ(line->currentRow(), 18);
    EXPECT_EQ(resets.count(), 0);
    line->setCurrentPoint(0, 19);
    QTest::mouseClick(chart, Qt::LeftButton, Qt::NoModifier, chart->cellRect(6, 18).center().toPoint());
    EXPECT_EQ(line->currentRow(), 18);
    EXPECT_EQ(resets.count(), 0);
    axis->setCurrentIndex(1);
    EXPECT_EQ(resets.count(), 1);
    chart->setCurrentCell(11, 18);
    EXPECT_EQ(line->currentRow(), 11);
    EXPECT_EQ(resets.count(), 1);
    chart->setCurrentCell(11, 19);
    EXPECT_EQ(resets.count(), 2);
    EXPECT_EQ(line->model()->pointAt(11).y(), chart->model()->valueAt(11, 19));
}

TEST_F(GalleryContentPagesTest, HeatMapInspectorMarksAllCellShapesAndActivatesTheHoveredSource)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById("heat-map-chart", "heat-map-chart-inspector", &sample));
    std::unique_ptr<QWidget> panel(sample.createPreview(nullptr));
    auto* chart = panel->findChild<fluent::charts::HeatMapChart*>("heatInspectorChart");
    auto* sizes = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorSize");
    auto* hits = panel->findChild<fluent::basicinput::ComboBox*>("heatInspectorHits");
    auto* range = panel->findChild<fluent::basicinput::RangeSlider*>("heatInspectorRange");
    ASSERT_TRUE(chart && sizes && hits && range);
    panel->setAttribute(Qt::WA_DontShowOnScreen);
    panel->resize(2048, 850);
    panel->show();
    QApplication::processEvents();
    const auto wide = chart->cellRect(6, 6);
    ASSERT_GE(wide.width(), 14);
    ASSERT_LT(wide.height(), 14);
    const auto checkMarker = [&] {
        const auto marked = chart->grab().toImage();
        range->setValues(92, 95);
        EXPECT_NE(marked, chart->grab().toImage());
        range->setValues(80, 90);
    };
    checkMarker();

    panel->resize(860, 920);
    sizes->setCurrentIndex(1);
    QApplication::processEvents();
    const auto cell = chart->cellRect(50, 150);
    ASSERT_LT(cell.width(), 1);
    const QPoint pos = cell.center().toPoint() + QPoint(4, 1);
    QSignalSpy activated(chart, &fluent::charts::HeatMapChart::cellActivated);
    FLUENT_MAKE_MOUSE_EVENT(move, QEvent::MouseMove, chart, pos, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(chart, &move);
    const auto showsMatch = [&] {
        for (const auto* label : panel->findChildren<fluent::textfields::Label*>()) {
            if (label->isVisible() && label->text() == QStringLiteral("83 C"))
                return true;
        }
        return false;
    };
    EXPECT_TRUE(showsMatch());
    EXPECT_TRUE(activated.isEmpty());
    QTest::mouseClick(chart, Qt::LeftButton, Qt::NoModifier, pos);
    ASSERT_EQ(activated.count(), 1);
    EXPECT_EQ(activated.first().at(0).toInt(), 50);
    EXPECT_EQ(activated.first().at(1).toInt(), 150);
    EXPECT_EQ(chart->currentRow(), 50);
    EXPECT_EQ(chart->currentColumn(), 150);
    EXPECT_TRUE(showsMatch());
    hits->setCurrentIndex(1);
    ASSERT_GE(chart->cellRect(50, 150).height(), 14);
    checkMarker();
}

TEST_F(GalleryContentPagesTest, ChartLinkedAnalyticsWorkbenchSynchronizesGridAndCharts)
{
    fluent::gallery::GallerySample sample;
    ASSERT_TRUE(findSampleById(QStringLiteral("chart-view"), QStringLiteral("chart-view-linked-analysis"), &sample));
    std::unique_ptr<QWidget> preview(sample.createPreview(nullptr));
    preview->resize(980, 680);
    preview->show();
    QApplication::processEvents();

    auto* filter = preview->findChild<fluent::basicinput::ComboBox*>(QStringLiteral("linkedFilterCombo"));
    auto* reset = preview->findChild<fluent::basicinput::Button*>(QStringLiteral("linkedResetFilterButton"));
    auto* summary = preview->findChild<fluent::textfields::Label*>(QStringLiteral("linkedSummaryLabel"));
    auto* latencyChart = preview->findChild<fluent::charts::ChartView*>(QStringLiteral("linkedLatencyChart"));
    auto* throughputChart = preview->findChild<fluent::charts::ChartView*>(QStringLiteral("linkedThroughputChart"));
    auto* grid = preview->findChild<fluent::collections::DataGrid*>(QStringLiteral("linkedMetricsGrid"));
    ASSERT_TRUE(filter && reset && summary && latencyChart && throughputChart && grid);

    ASSERT_NE(grid->model(), nullptr);
    EXPECT_EQ(grid->model()->rowCount(), 6);
    EXPECT_FALSE(reset->isEnabled());

    grid->selectRow(2);
    grid->setCurrentIndex(grid->model()->index(2, 0));
    QApplication::processEvents();
    EXPECT_EQ(latencyChart->currentRow(), 2);
    EXPECT_EQ(throughputChart->currentRow(), 2);
    EXPECT_TRUE(summary->text().contains(QStringLiteral("Search Edge")));
    EXPECT_TRUE(reset->isEnabled());

    throughputChart->setCurrentPoint(0, 4);
    QApplication::processEvents();
    EXPECT_EQ(grid->currentIndex().row(), 4);
    EXPECT_EQ(latencyChart->currentRow(), 4);
    EXPECT_TRUE(summary->text().contains(QStringLiteral("Media CDN")));

    filter->setCurrentIndex(2); // Europe: Search Edge, Sync Worker
    QApplication::processEvents();
    EXPECT_EQ(grid->model()->rowCount(), 2);
    EXPECT_EQ(latencyChart->currentRow(), -1);
    EXPECT_EQ(throughputChart->currentRow(), -1);

    reset->click();
    QApplication::processEvents();
    EXPECT_EQ(filter->currentIndex(), 0);
    EXPECT_EQ(grid->model()->rowCount(), 6);
    EXPECT_FALSE(reset->isEnabled());
}
