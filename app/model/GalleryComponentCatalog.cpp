#include "GalleryComponentCatalog.h"

#include <QFile>
#include <QHash>

#include "design/Typography.h"

namespace fluent::gallery {

const QVector<GalleryComponentCategory>& galleryComponentCatalog()
{
    static const QVector<GalleryComponentCategory> catalog{
        {QStringLiteral("basic-input"), QStringLiteral("Basic input"), QStringLiteral("basicinput"),
            Typography::Icons::CheckMark,
            {{QStringLiteral("button"), QStringLiteral("Button"), Typography::Icons::Add},
                {QStringLiteral("compound-button"), QStringLiteral("CompoundButton"), Typography::Icons::Add},
                {QStringLiteral("checkbox"), QStringLiteral("CheckBox"), Typography::Icons::CheckMark},
                {QStringLiteral("color-picker"), QStringLiteral("ColorPicker"), Typography::Icons::Color},
                {QStringLiteral("combobox"), QStringLiteral("ComboBox"), Typography::Icons::ChevronDown},
                {QStringLiteral("dropdown-button"), QStringLiteral("DropDownButton"),
                    Typography::Icons::ChevronDownMed},
                {QStringLiteral("file-drop-zone"), QStringLiteral("FileDropZone"),
                    Typography::Icons::glyph(QStringLiteral("ic_fluent_arrow_upload_20_regular"))},
                {QStringLiteral("hyperlink-button"), QStringLiteral("HyperlinkButton"), Typography::Icons::Link},
                {QStringLiteral("multi-select-combobox"), QStringLiteral("MultiSelectComboBox"),
                    Typography::Icons::SelectAll},
                {QStringLiteral("radio-button"), QStringLiteral("RadioButton"), Typography::Icons::CheckmarkBadge12},
                {QStringLiteral("tree-select"), QStringLiteral("TreeSelect"), Typography::Icons::ChevronDown},
                {QStringLiteral("range-slider"), QStringLiteral("RangeSlider"), Typography::Icons::SelectAll},
                {QStringLiteral("rating-control"), QStringLiteral("RatingControl"), Typography::Icons::FavoriteStar},
                {QStringLiteral("repeat-button"), QStringLiteral("RepeatButton"), Typography::Icons::Refresh},
                {QStringLiteral("slider"), QStringLiteral("Slider"), Typography::Icons::SelectAll},
                {QStringLiteral("split-button"), QStringLiteral("SplitButton"), Typography::Icons::ChevronDown},
                {QStringLiteral("toggle-button"), QStringLiteral("ToggleButton"), Typography::Icons::Power},
                {QStringLiteral("toggle-split-button"), QStringLiteral("ToggleSplitButton"),
                    Typography::Icons::ChevronDown},
                {QStringLiteral("toggle-switch"), QStringLiteral("ToggleSwitch"), Typography::Icons::Power}}},
        {QStringLiteral("charts"), QStringLiteral("Charts"), QStringLiteral("charts"),
            Typography::Icons::glyph(QStringLiteral("ic_fluent_data_bar_vertical_20_regular")),
            {{QStringLiteral("chart-view"), QStringLiteral("ChartView"), Typography::Icons::Grid},
                {QStringLiteral("line-chart"), QStringLiteral("LineChart"), Typography::Icons::Grid},
                {QStringLiteral("area-chart"), QStringLiteral("AreaChart"), Typography::Icons::Grid},
                {QStringLiteral("bar-chart"), QStringLiteral("BarChart"), Typography::Icons::Grid},
                {QStringLiteral("horizontal-bar-chart"), QStringLiteral("HorizontalBarChart"), Typography::Icons::Grid},
                {QStringLiteral("pie-chart"), QStringLiteral("PieChart"), Typography::Icons::Grid},
                {QStringLiteral("donut-chart"), QStringLiteral("DonutChart"), Typography::Icons::Grid},
                {QStringLiteral("scatter-chart"), QStringLiteral("ScatterChart"), Typography::Icons::Grid},
                {QStringLiteral("sparkline"), QStringLiteral("Sparkline"), Typography::Icons::Grid},
                {QStringLiteral("heat-map-chart"), QStringLiteral("HeatMapChart"), Typography::Icons::Grid}}},
        {QStringLiteral("collections"), QStringLiteral("Collections"), QStringLiteral("collections"),
            Typography::Icons::Grid,
            {{QStringLiteral("data-grid"), QStringLiteral("DataGrid"), Typography::Icons::Grid},
                {QStringLiteral("drawer-view"), QStringLiteral("DrawerView"), Typography::Icons::List},
                {QStringLiteral("file-list-view"), QStringLiteral("FileListView"),
                    Typography::Icons::glyph(QStringLiteral("ic_fluent_document_20_regular"))},
                {QStringLiteral("flip-view"), QStringLiteral("FlipView"), Typography::Icons::Forward},
                {QStringLiteral("flow-view"), QStringLiteral("FlowView"), Typography::Icons::Grid},
                {QStringLiteral("grid-view"), QStringLiteral("GridView"), Typography::Icons::Grid},
                {QStringLiteral("list-view"), QStringLiteral("ListView"), Typography::Icons::List},
                {QStringLiteral("timeline"), QStringLiteral("Timeline"), Typography::Icons::Clock},
                {QStringLiteral("transfer"), QStringLiteral("Transfer"), Typography::Icons::Forward},
                {QStringLiteral("split-view"), QStringLiteral("SplitView"), Typography::Icons::BackToWindow},
                {QStringLiteral("stack-view"), QStringLiteral("StackView"), Typography::Icons::AllApps},
                {QStringLiteral("tree-view"), QStringLiteral("TreeView"), Typography::Icons::Folder}}},
        {QStringLiteral("date-time"), QStringLiteral("Date & time"), QStringLiteral("date_time"),
            Typography::Icons::Calendar,
            {{QStringLiteral("calendar-date-picker"), QStringLiteral("CalendarDatePicker"),
                 Typography::Icons::Calendar},
                {QStringLiteral("calendar-view"), QStringLiteral("CalendarView"), Typography::Icons::Calendar},
                {QStringLiteral("date-picker"), QStringLiteral("DatePicker"), Typography::Icons::Calendar},
                {QStringLiteral("date-time-range-picker"), QStringLiteral("DateTimeRangePicker"),
                    Typography::Icons::Calendar},
                {QStringLiteral("time-picker"), QStringLiteral("TimePicker"), Typography::Icons::Clock}}},
        {QStringLiteral("dialogs-flyouts"), QStringLiteral("Dialogs & flyouts"), QStringLiteral("dialogs_flyouts"),
            Typography::Icons::Message,
            {{QStringLiteral("content-dialog"), QStringLiteral("ContentDialog"), Typography::Icons::Message},
                {QStringLiteral("dialog"), QStringLiteral("Dialog"), Typography::Icons::Message},
                {QStringLiteral("flyout"), QStringLiteral("Flyout"), Typography::Icons::Message},
                {QStringLiteral("popup"), QStringLiteral("Popup"), Typography::Icons::BackToWindow},
                {QStringLiteral("teaching-tip"), QStringLiteral("TeachingTip"), Typography::Icons::Info},
                {QStringLiteral("coach-mark"), QStringLiteral("CoachMark"), Typography::Icons::Info}}},
        {QStringLiteral("layout"), QStringLiteral("Layout"), QStringLiteral("layout"), Typography::Icons::AlignLeft,
            {{QStringLiteral("accordion"), QStringLiteral("Accordion"), Typography::Icons::ChevronDown},
                {QStringLiteral("card"), QStringLiteral("Card"), Typography::Icons::BackToWindow},
                {QStringLiteral("divider"), QStringLiteral("Divider"), Typography::Icons::Hyphen},
                {QStringLiteral("expander"), QStringLiteral("Expander"), Typography::Icons::ChevronDown},
                {QStringLiteral("field"), QStringLiteral("Field"), Typography::Icons::Edit},
                {QStringLiteral("data-grid-tool-bar"), QStringLiteral("DataGridToolBar"), Typography::Icons::Grid},
                {QStringLiteral("property-panel"), QStringLiteral("PropertyPanel"), Typography::Icons::Settings},
                {QStringLiteral("list-detail-view"), QStringLiteral("ListDetailView"), Typography::Icons::AllApps},
                {QStringLiteral("flex-layout"), QStringLiteral("FlexLayout"), Typography::Icons::Grid},
                {QStringLiteral("setting-card"), QStringLiteral("SettingCard"), Typography::Icons::Settings},
                {QStringLiteral("setting-group"), QStringLiteral("SettingGroup"), Typography::Icons::AlignLeft}}},
#ifdef FLUENT_QT_HAS_PARTICLES
        {QStringLiteral("particles"), QStringLiteral("Particles"), QStringLiteral("particles"),
            Typography::Icons::Refresh,
            {{QStringLiteral("particle-backdrop"), QStringLiteral("ParticleBackdrop"), Typography::Icons::Refresh}},
            true},
#endif
#ifdef FLUENT_QT_HAS_SPATIAL
        {QStringLiteral("spatial"), QStringLiteral("Spatial"), QStringLiteral("spatial"),
            Typography::Icons::glyph(QStringLiteral("ic_fluent_layer_diagonal_20_regular")),
            {{QStringLiteral("spatial-view"), QStringLiteral("SpatialView"),
                 Typography::Icons::glyph(QStringLiteral("ic_fluent_cube_multiple_20_regular"))},
                {QStringLiteral("spatial-item"), QStringLiteral("SpatialItem"),
                    Typography::Icons::glyph(QStringLiteral("ic_fluent_cube_rotate_20_regular"))}},
            true},
#endif
#ifdef FLUENT_QT_HAS_QML_BRIDGE
        {QStringLiteral("qml-bridge"), QStringLiteral("QmlBridge"), QStringLiteral("qmlbridge"),
            Typography::Icons::glyph(QStringLiteral("ic_fluent_code_20_regular")),
            {{QStringLiteral("qml-view"), QStringLiteral("QmlView"),
                Typography::Icons::glyph(QStringLiteral("ic_fluent_code_20_regular"))}},
            true},
#endif
#ifdef FLUENT_QT_HAS_CHART_TOOLS
        {QStringLiteral("chart-tools"), QStringLiteral("ChartTools"), QStringLiteral("charttools"),
            Typography::Icons::glyph(QStringLiteral("ic_fluent_data_usage_toolbox_20_regular")),
            {{QStringLiteral("chart-tools-session"), QStringLiteral("ChartToolsSession"),
                 Typography::Icons::glyph(QStringLiteral("ic_fluent_data_trending_20_regular"))},
                {QStringLiteral("chart-dataset"), QStringLiteral("ChartDataset"),
                    Typography::Icons::glyph(QStringLiteral("ic_fluent_data_funnel_20_regular"))}},
            true},
#endif
        {QStringLiteral("web-bridge"), QStringLiteral("WebBridge"), QStringLiteral("webbridge"),
            Typography::Icons::glyph(QStringLiteral("ic_fluent_globe_20_regular")),
            {{QStringLiteral("web-view"), QStringLiteral("WebView"),
                Typography::Icons::glyph(QStringLiteral("ic_fluent_globe_desktop_20_regular"))}},
            true},
        {QStringLiteral("menus-toolbars"), QStringLiteral("Menus & toolbars"), QStringLiteral("menus_toolbars"),
            Typography::Icons::Save,
            {{QStringLiteral("menu"), QStringLiteral("Menu"), Typography::Icons::List, QStringLiteral("FluentMenu")},
                {QStringLiteral("menu-bar"), QStringLiteral("MenuBar"), Typography::Icons::Save,
                    QStringLiteral("FluentMenuBar")},
                {QStringLiteral("command-bar"), QStringLiteral("CommandBar"), Typography::Icons::More},
                {QStringLiteral("command-palette"), QStringLiteral("CommandPalette"), Typography::Icons::Search},
                {QStringLiteral("command-bar-flyout"), QStringLiteral("CommandBarFlyout"),
                    Typography::Icons::ChevronDown}}},
        {QStringLiteral("navigation"), QStringLiteral("Navigation"), QStringLiteral("navigation"),
            Typography::Icons::GlobalNav,
            {{QStringLiteral("breadcrumb"), QStringLiteral("Breadcrumb"), Typography::Icons::ChevronRight},
                {QStringLiteral("navigation-view"), QStringLiteral("NavigationView"), Typography::Icons::GlobalNav},
                {QStringLiteral("pivot"), QStringLiteral("Pivot"), Typography::Icons::AllApps},
                {QStringLiteral("selector-bar"), QStringLiteral("SelectorBar"), Typography::Icons::SelectAll},
                {QStringLiteral("stepper"), QStringLiteral("Stepper"), Typography::Icons::Forward},
                {QStringLiteral("tab-view"), QStringLiteral("TabView"), Typography::Icons::AllApps}}},
        {QStringLiteral("scrolling"), QStringLiteral("Scrolling"), QStringLiteral("scrolling"), Typography::Icons::Down,
            {{QStringLiteral("annotated-scrollbar"), QStringLiteral("AnnotatedScrollBar"), Typography::Icons::List},
                {QStringLiteral("image-viewer"), QStringLiteral("ImageViewer"),
                    Typography::Icons::glyph(QStringLiteral("ic_fluent_image_search_20_regular"))},
                {QStringLiteral("pips-pager"), QStringLiteral("PipsPager"), Typography::Icons::More},
                {QStringLiteral("scrollbar"), QStringLiteral("ScrollBar"), Typography::Icons::Down},
                {QStringLiteral("scroll-view"), QStringLiteral("ScrollView"), Typography::Icons::Down}}},
        {QStringLiteral("status-info"), QStringLiteral("Status & info"), QStringLiteral("status_info"),
            Typography::Icons::Info,
            {{QStringLiteral("avatar"), QStringLiteral("Avatar"), Typography::Icons::Contact},
                {QStringLiteral("info-badge"), QStringLiteral("InfoBadge"), Typography::Icons::Info},
                {QStringLiteral("info-bar"), QStringLiteral("InfoBar"), Typography::Icons::Info},
                {QStringLiteral("progress-bar"), QStringLiteral("ProgressBar"), Typography::Icons::Refresh},
                {QStringLiteral("progress-ring"), QStringLiteral("ProgressRing"), Typography::Icons::Refresh},
                {QStringLiteral("splash-screen"), QStringLiteral("SplashScreen"), Typography::Icons::Refresh},
                {QStringLiteral("shimmer"), QStringLiteral("Shimmer"), Typography::Icons::Refresh},
                {QStringLiteral("thought-chain"), QStringLiteral("ThoughtChain"), Typography::Icons::List},
                {QStringLiteral("toast"), QStringLiteral("Toast"), Typography::Icons::Message},
                {QStringLiteral("tooltip"), QStringLiteral("ToolTip"), Typography::Icons::Info}}},
        {QStringLiteral("text-fields"), QStringLiteral("Text fields"), QStringLiteral("textfields"),
            Typography::Icons::Edit,
            {{QStringLiteral("auto-suggest-box"), QStringLiteral("AutoSuggestBox"), Typography::Icons::Search},
                {QStringLiteral("tag-input"), QStringLiteral("TagInput"), Typography::Icons::Contact},
                {QStringLiteral("code-block"), QStringLiteral("CodeBlock"), Typography::Icons::Edit},
                {QStringLiteral("diff-view"), QStringLiteral("DiffView"), Typography::Icons::Edit},
                {QStringLiteral("markdown-view"), QStringLiteral("MarkdownView"), Typography::Icons::Edit},
                {QStringLiteral("prompt-composer"), QStringLiteral("PromptComposer"), Typography::Icons::Send},
                {QStringLiteral("label"), QStringLiteral("Label"), Typography::Icons::Font},
                {QStringLiteral("line-edit"), QStringLiteral("LineEdit"), Typography::Icons::Edit},
                {QStringLiteral("number-box"), QStringLiteral("NumberBox"), Typography::Icons::Calculator},
                {QStringLiteral("password-box"), QStringLiteral("PasswordBox"), Typography::Icons::Lock},
                {QStringLiteral("text-edit"), QStringLiteral("TextEdit"), Typography::Icons::Edit}}},
        {QStringLiteral("windowing"), QStringLiteral("Windowing"), QStringLiteral("windowing"),
            Typography::Icons::BackToWindow,
            {{QStringLiteral("title-bar"), QStringLiteral("TitleBar"), Typography::Icons::BackToWindow},
                {QStringLiteral("window"), QStringLiteral("Window"), Typography::Icons::FullScreen}}},
        // FontIcon is a visible foundation primitive. It shares the existing
        // Foundation navigation branch rather than creating a duplicate
        // "Foundation" category under Controls.
        {QStringLiteral("foundation"), QStringLiteral("Foundation"), QStringLiteral("foundation"),
            Typography::Icons::Font,
            {{QStringLiteral("font-icon"), QStringLiteral("FontIcon"), Typography::Icons::Font, QString(),
                QStringLiteral("fluent")}}}};
    return catalog;
}

GalleryComponentReference galleryComponentReference(const QString& routeId)
{
    // Qt Widgets used for runnable samples where the desktop type has no Python binding.
    // The Python Gallery contract reads the same route-to-widget mapping.
    static const QHash<QString, QString> portableWidgets{
        {QStringLiteral("web-view"), QStringLiteral("QTextBrowser")},
    };
    static const QHash<QString, QString> categoryHeaders = {
        {QStringLiteral("basicinput"), QStringLiteral("<FluentQt/BasicInput.h>")},
        {QStringLiteral("charttools"), QStringLiteral("<FluentQt/ChartTools.h>")},
        {QStringLiteral("charts"), QStringLiteral("<FluentQt/Charts.h>")},
        {QStringLiteral("collections"), QStringLiteral("<FluentQt/Collections.h>")},
        {QStringLiteral("date_time"), QStringLiteral("<FluentQt/DateTime.h>")},
        {QStringLiteral("dialogs_flyouts"), QStringLiteral("<FluentQt/DialogsFlyouts.h>")},
        {QStringLiteral("foundation"), QStringLiteral("<FluentQt/Foundation.h>")},
        {QStringLiteral("layout"), QStringLiteral("<FluentQt/Layout.h>")},
        {QStringLiteral("particles"), QStringLiteral("<FluentQt/Particles.h>")},
        {QStringLiteral("menus_toolbars"), QStringLiteral("<FluentQt/MenusToolbars.h>")},
        {QStringLiteral("navigation"), QStringLiteral("<FluentQt/Navigation.h>")},
        {QStringLiteral("qmlbridge"), QStringLiteral("<FluentQt/QmlBridge.h>")},
        {QStringLiteral("scrolling"), QStringLiteral("<FluentQt/Scrolling.h>")},
        {QStringLiteral("spatial"), QStringLiteral("<FluentQt/Spatial.h>")},
        {QStringLiteral("status_info"), QStringLiteral("<FluentQt/StatusInfo.h>")},
        {QStringLiteral("textfields"), QStringLiteral("<FluentQt/TextFields.h>")},
        {QStringLiteral("webbridge"), QStringLiteral("<FluentQt/WebBridge.h>")},
        {QStringLiteral("windowing"), QStringLiteral("<FluentQt/Windowing.h>")},
    };

    for (const GalleryComponentCategory& category : galleryComponentCatalog()) {
        for (const GalleryComponentEntry& component : category.components) {
            if (component.id != routeId)
                continue;

            const QString typeName = component.apiTypeName.isEmpty() ? component.title : component.apiTypeName;
            const QString apiNamespace = component.apiNamespace.isEmpty()
                ? QStringLiteral("fluent::%1").arg(category.sourceDirectory)
                : component.apiNamespace;
            const auto header = categoryHeaders.value(category.sourceDirectory,
                QStringLiteral("<FluentQt/FluentQt.h>"));
            const auto qualifiedType = QStringLiteral("%1::%2").arg(apiNamespace, typeName);
            const auto target = category.plugin
                ? QStringLiteral("FluentQt::%1").arg(category.title)
                : QStringLiteral("FluentQt::FluentQt");
            const QString widget = portableWidgets.value(routeId);
            if (!widget.isEmpty()) {
                return {header, qualifiedType, target, QStringLiteral("python -m pip install FluentQt-Gallery"),
                    QStringLiteral("from PySide6.QtWidgets import %1").arg(widget),
                    QStringLiteral("%1 (Gallery example only)").arg(widget)};
            }
            const auto install = QStringLiteral("python -m pip install FluentQt");
            if (category.plugin) {
                const auto setup = category.id == QStringLiteral("qml-bridge")
                    ? install
                    : QStringLiteral("Source build: FLUENT_QT_BUILD_%1=ON")
                          .arg(category.id.toUpper().replace('-', '_'));
                return {header, qualifiedType, target, setup,
                    QStringLiteral("from fluentqt.%1 import %2").arg(category.sourceDirectory, typeName), typeName};
            }
            return {header, qualifiedType, target, install, QStringLiteral("import fluentqt"),
                QStringLiteral("fluentqt.%1").arg(typeName)};
        }
    }
    return {};
}

QString galleryControlImageResource(const QString& controlTitle)
{
    static const QString placeholder = QStringLiteral(":/app/assets/control_images/Placeholder.svg");

    // Foundation topics are content routes rather than component catalog entries, and titles like "QML+"
    // are not portable filenames, so map them explicitly to ASCII resource names.
    // zh_CN: Foundation 主题不在组件目录中，且部分标题（如 "QML+"）不是合法文件名，需显式映射。
    static const QHash<QString, QString> foundationOverrides = {
        {QStringLiteral("QML+"), QStringLiteral(":/app/assets/control_images/foundation/QMLPlus.svg")},
        {QStringLiteral("Typography"), QStringLiteral(":/app/assets/control_images/foundation/Typography.svg")},
        {QStringLiteral("Color"), QStringLiteral(":/app/assets/control_images/foundation/Color.svg")},
        {QStringLiteral("Iconography"), QStringLiteral(":/app/assets/control_images/foundation/Iconography.svg")},
        {QStringLiteral("Geometry"), QStringLiteral(":/app/assets/control_images/foundation/Geometry.svg")},
        {QStringLiteral("Spacing"), QStringLiteral(":/app/assets/control_images/foundation/Spacing.svg")},
    };
    const auto foundationIt = foundationOverrides.constFind(controlTitle);
    if (foundationIt != foundationOverrides.constEnd())
        return QFile::exists(foundationIt.value()) ? foundationIt.value() : placeholder;

    // Build title-to-category map from the catalog so folder layout stays the single source of truth.
    static const QHash<QString, QString> titleToCategory = []() {
        QHash<QString, QString> map;
        for (const GalleryComponentCategory& category : galleryComponentCatalog())
            for (const GalleryComponentEntry& component : category.components)
                map.insert(component.title, category.id);
        return map;
    }();

    const auto it = titleToCategory.constFind(controlTitle);
    if (it == titleToCategory.constEnd())
        return QString();

    const QString candidate = QStringLiteral(":/app/assets/control_images/%1/%2.svg").arg(it.value(), controlTitle);
    return QFile::exists(candidate) ? candidate : QString();
}

} // namespace fluent::gallery
