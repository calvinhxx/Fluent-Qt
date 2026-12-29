#include "GalleryContentCatalog.h"

#include <QHash>

#include "GalleryComponentCatalog.h"

namespace fluent::gallery {
namespace {

/**
 * @brief Per-route page descriptions, adapted from the WinUI Gallery wording.
 * zh_CN: 每个路由的页面描述，措辞参考 WinUI Gallery。
 */
const QHash<QString, QString>& routeDescriptions()
{
    static const QHash<QString, QString> descriptions{// Foundation
        {QStringLiteral("foundation"),
            QStringLiteral("The fundamentals every FluentQt component is built on: the QML+ "
                           "runtime, type, color, icons, geometry, and spacing.")},
        {QStringLiteral("foundation-qmlplus"),
            QStringLiteral("QML+ brings anchors, reactive property binding, and "
                           "named states to plain QWidget controls.")},
        {QStringLiteral("foundation-typography"),
            QStringLiteral("The Fluent type ramp, from Caption to Display, with "
                           "sizes, line heights, and weights.")},
        {QStringLiteral("foundation-color"),
            QStringLiteral("The theme color tokens — text, fill, stroke, "
                           "background, and system colors — for light and dark.")},
        {QStringLiteral("foundation-iconography"),
            QStringLiteral("The complete searchable Fluent UI System Icons Regular "
                           "catalog bundled with FluentQt.")},
        {QStringLiteral("font-icon"),
            QStringLiteral("A theme-aware widget for bundled Fluent icons or glyphs "
                           "from an application-provided font family.")},
        {QStringLiteral("foundation-geometry"),
            QStringLiteral("Corner-radius and stroke-width tokens that define "
                           "FluentQt control shapes.")},
        {QStringLiteral("foundation-spacing"),
            QStringLiteral("The 4 px spacing scale, component padding, gaps, and "
                           "standard control heights.")},
        {QStringLiteral("transfer"),
            QStringLiteral("Search and move items between two lists without changing the source model.")},
        // Categories
        {QStringLiteral("charts"),
            QStringLiteral("Model-backed charts for trends, comparisons, distributions and proportions.")},
        {QStringLiteral("line-chart"),
            QStringLiteral("LineChart shares indexed, caller-owned models with a dedicated bounded renderer.")},
        {QStringLiteral("area-chart"),
            QStringLiteral("AreaChart shares indexed, caller-owned models with a dedicated bounded renderer.")},
        {QStringLiteral("bar-chart"),
            QStringLiteral("BarChart shares indexed, caller-owned models with a dedicated bounded renderer.")},
        {QStringLiteral("horizontal-bar-chart"),
            QStringLiteral("HorizontalBarChart shares indexed, caller-owned models with a dedicated "
                           "bounded renderer.")},
        {QStringLiteral("pie-chart"),
            QStringLiteral("PieChart shares indexed, caller-owned models with a dedicated bounded renderer.")},
        {QStringLiteral("donut-chart"),
            QStringLiteral("DonutChart shares indexed, caller-owned models with a dedicated bounded renderer.")},
        {QStringLiteral("scatter-chart"),
            QStringLiteral("ScatterChart shares indexed, caller-owned models with a dedicated bounded "
                           "renderer.")},
        {QStringLiteral("sparkline"),
            QStringLiteral("Sparkline shares indexed, caller-owned models with a dedicated bounded renderer.")},
        {QStringLiteral("heat-map-chart"),
            QStringLiteral(
                "Discrete 2D heat map backed by a caller-owned HeatMapModel with cached LUT rasterization up to 1,000 x 1,000 cells.")},
        {QStringLiteral("chart-view"),
            QStringLiteral("Native charts share caller-owned models, preserve extrema and keep "
                           "projections bounded by the viewport.")},
        {QStringLiteral("property-panel"),
            QStringLiteral(
                "Generate Fluent property editors from explicit definitions, with groups, search, reset and validation.")},
        {QStringLiteral("all-controls"), QStringLiteral("Browse the full set of FluentQt components in one place.")},
        {QStringLiteral("basic-input"), QStringLiteral("Controls that let people trigger actions and make choices.")},
        {QStringLiteral("collections"), QStringLiteral("Controls that present and organize sets of related items.")},
        {QStringLiteral("date-time"),
            QStringLiteral("Controls for picking and displaying dates, times, and calendars.")},
        {QStringLiteral("dialogs-flyouts"),
            QStringLiteral("Transient surfaces that show messages or request input "
                           "without leaving the page.")},
        {QStringLiteral("layout"),
            QStringLiteral("Surfaces and separators that group, divide, and "
                           "progressively reveal content.")},
        {QStringLiteral("menus-toolbars"),
            QStringLiteral("Surfaces that organize commands and actions for quick "
                           "invocation.")},
        {QStringLiteral("navigation"), QStringLiteral("Controls that help people move between and within app areas.")},
        {QStringLiteral("scrolling"),
            QStringLiteral("Controls that scroll, pan, and page through content "
                           "that exceeds the viewport.")},
        {QStringLiteral("status-info"),
            QStringLiteral("Controls that communicate state, progress, and "
                           "contextual information.")},
        {QStringLiteral("text-fields"),
            QStringLiteral("Controls for entering and editing text, numbers, and passwords.")},
        {QStringLiteral("windowing"),
            QStringLiteral("Window chrome building blocks: title bars and top-level windows.")},
        {QStringLiteral("chart-tools"),
            QStringLiteral("Link charts and tables, highlight readings and prepare data with ChartTools.")},
        {QStringLiteral("chart-tools-session"),
            QStringLiteral("Turn ChartTools on or off for existing charts. Compare color maps, reference lines, "
                           "annotations, linked cursors, table selection and brush zoom.")},
        {QStringLiteral("chart-dataset"),
            QStringLiteral("Map table columns to chart data, then filter, sort, aggregate or downsample the readings. "
                           "These transforms work without an active chart session.")},
        {QStringLiteral("particle-backdrop"),
            QStringLiteral("Flowing ribbons, floating dots and a starfield with pointer ripples, "
                           "theme-aware colors, and controls for motion and density.")},
        {QStringLiteral("file-drop-zone"),
            QStringLiteral("A file entry surface with drag feedback, keyboard access, and a separate "
                           "browse action.")},
        {QStringLiteral("file-list-view"),
            QStringLiteral("A model-backed file list with complete names, transfer progress, and "
                           "recovery actions.")},
        // Basic input
        {QStringLiteral("button"), QStringLiteral("A control that responds to user input and raises a click event.")},
        {QStringLiteral("compound-button"),
            QStringLiteral("A button with primary text and a second line that "
                           "explains the action.")},
        {QStringLiteral("checkbox"),
            QStringLiteral("Lets people select or clear an option, with an optional "
                           "indeterminate state.")},
        {QStringLiteral("color-picker"),
            QStringLiteral("A spectrum surface for picking a color, with RGB, hex, "
                           "and optional alpha editing.")},
        {QStringLiteral("combobox"), QStringLiteral("A drop-down list for selecting one item from a set of options.")},
        {QStringLiteral("dropdown-button"),
            QStringLiteral("A button that reveals a menu of related commands when invoked.")},
        {QStringLiteral("hyperlink-button"),
            QStringLiteral("A button styled like a hyperlink that opens a URL when clicked.")},
        {QStringLiteral("multi-select-combobox"),
            QStringLiteral("A model-backed drop-down list for selecting, filtering, "
                           "and clearing several options.")},
        {QStringLiteral("radio-button"),
            QStringLiteral("Lets people select one option from a mutually exclusive group.")},
        {QStringLiteral("tree-select"),
            QStringLiteral("Search a hierarchy and select one or more items while retaining their parent paths.")},
        {QStringLiteral("range-slider"),
            QStringLiteral("Lets people select a lower and an upper value by dragging two thumbs along a "
                           "track.")},
        {QStringLiteral("rating-control"), QStringLiteral("Lets people view, set, or clear star ratings.")},
        {QStringLiteral("repeat-button"),
            QStringLiteral("A button that raises its click event repeatedly while "
                           "it stays pressed.")},
        {QStringLiteral("slider"),
            QStringLiteral("Lets people select a value from a range by dragging a "
                           "handle along a track.")},
        {QStringLiteral("split-button"),
            QStringLiteral("A two-part button: a primary action plus a chevron that "
                           "opens a menu.")},
        {QStringLiteral("toggle-button"),
            QStringLiteral("A button that switches between checked and unchecked states.")},
        {QStringLiteral("toggle-split-button"),
            QStringLiteral("A split button whose primary half toggles on and off.")},
        {QStringLiteral("toggle-switch"), QStringLiteral("A switch that flips between on and off states.")},
        // Collections
        {QStringLiteral("timeline"),
            QStringLiteral("Presents caller-owned model rows as a timeline with text, time labels and "
                           "node states.")},
        {QStringLiteral("data-grid"),
            QStringLiteral("Sort, select and edit model-backed rows. Add DataGridEditModel to review edits "
                           "and pasted values before applying them.")},
        {QStringLiteral("drawer-view"), QStringLiteral("A panel that slides in from a window edge over the content.")},
        {QStringLiteral("flip-view"), QStringLiteral("Lets people flip through a collection of pages one at a time.")},
        {QStringLiteral("flow-view"),
            QStringLiteral("Lays out variable-sized items in wrapping rows, like a "
                           "tag cloud.")},
        {QStringLiteral("grid-view"), QStringLiteral("Presents items in a grid of uniform cells with selection.")},
        {QStringLiteral("list-view"), QStringLiteral("Presents a vertical list of interactive items with selection.")},
        {QStringLiteral("split-view"), QStringLiteral("Hosts resizable panes separated by draggable handles.")},
        {QStringLiteral("stack-view"),
            QStringLiteral("A stack-based container that pushes and pops pages with "
                           "transitions.")},
        {QStringLiteral("tree-view"),
            QStringLiteral("A control that presents hierarchical data with expandable nodes.")},
        // Date & time
        {QStringLiteral("calendar-date-picker"), QStringLiteral("A drop-down calendar for picking a single date.")},
        {QStringLiteral("calendar-view"),
            QStringLiteral("A calendar surface for browsing months and selecting dates.")},
        {QStringLiteral("date-picker"), QStringLiteral("A spinning-field picker for choosing a day, month, and year.")},
        {QStringLiteral("date-time-range-picker"),
            QStringLiteral("A compact range entry with a calendar popup, minute precision, quick "
                           "presets, and independently optional bounds.")},
        {QStringLiteral("time-picker"), QStringLiteral("A spinning-field picker for choosing a time of day.")},
        // Dialogs & flyouts
        {QStringLiteral("content-dialog"),
            QStringLiteral("A modal dialog with title, content, and up to three "
                           "commit buttons.")},
        {QStringLiteral("dialog"),
            QStringLiteral("A same-window dialog surface with configurable modality "
                           "and application-provided content.")},
        {QStringLiteral("flyout"),
            QStringLiteral("A light-dismiss container anchored to the control that "
                           "opened it.")},
        {QStringLiteral("popup"), QStringLiteral("A floating surface positioned over app content.")},
        {QStringLiteral("teaching-tip"),
            QStringLiteral("An anchored tip that draws attention to a feature "
                           "without blocking interaction.")},
        {QStringLiteral("coach-mark"),
            QStringLiteral("A same-window teaching tip that points a tail at a target "
                           "and can glide between targets.")},
        // Spatial
        {QStringLiteral("plugins"), QStringLiteral("Explore optional FluentQt plugins and their live examples.")},
        {QStringLiteral("spatial"),
            QStringLiteral("A plugin that adds perspective, tilt and depth to existing Fluent controls.")},
        {QStringLiteral("spatial-view"),
            QStringLiteral("Give existing widgets perspective and pointer tilt. Keep text editing and popups in "
                           "the normal layout; native-window and OpenGL children cannot be embedded.")},
        {QStringLiteral("spatial-item"), QStringLiteral("Position, rotate and scale a widget inside SpatialView.")},
        {QStringLiteral("qml-bridge"), QStringLiteral("Host trusted application QML alongside Fluent Widgets.")},
        {QStringLiteral("qml-view"),
            QStringLiteral("A QML surface that shares application models and Fluent theme tokens "
                           "with the surrounding Widgets.")},
        {QStringLiteral("web-bridge"), QStringLiteral("Preview local HTML and share updates with a page.")},
        {QStringLiteral("web-view"),
            QStringLiteral(
                "Read a travel journal, preview a table or share a counter with a page. "
                "The desktop C++ plugin uses a native web view. "
                "Other builds use Qt rich text without scripts.")},
        // Layout
        {QStringLiteral("accordion"),
            QStringLiteral("Coordinates a vertical group of expandable sections "
                           "with single or multiple expansion.")},
        {QStringLiteral("card"), QStringLiteral("A rounded, token-backed surface for grouping related content.")},
        {QStringLiteral("divider"),
            QStringLiteral("A DPI-aligned horizontal or vertical separator with "
                           "optional insets.")},
        {QStringLiteral("expander"),
            QStringLiteral("A disclosure surface that reveals caller-supplied "
                           "content with an optional animation.")},
        {QStringLiteral("data-grid-tool-bar"),
            QStringLiteral("Search and filter rows, then arrange DataGrid columns. Save named views to switch between "
                           "different criteria and layouts.")},
        {QStringLiteral("list-detail-view"),
            QStringLiteral("Shows a list and detail side by side, or one pane at a time in a narrow space. "
                           "The same content widgets stay alive across layout changes.")},
        {QStringLiteral("field"),
            QStringLiteral("Adds a label, required marker, helper text, and "
                           "validation feedback to any input control.")},
        {QStringLiteral("flex-layout"),
            QStringLiteral(
                "CSS Flexbox-style QLayout that arranges child widgets along a horizontal or vertical main "
                "axis with line wrapping, spacing gaps, justification modes, and per-item flexGrow weights.")},
        {QStringLiteral("setting-card"),
            QStringLiteral("A single-row Windows 11 settings card with an optional leading icon, description, "
                           "trailing action widget, clickable navigation mode, and narrow-width stacking.")},
        {QStringLiteral("setting-group"),
            QStringLiteral("Groups separated SettingCard or Expander rows beneath a section header and description "
                           "using Windows 11 4px card spacing.")},
        // Menus & toolbars
        {QStringLiteral("command-palette"),
            QStringLiteral("Search for a command and press Enter to run it or open the next step. "
                           "Only the final choice triggers an action.")},
        {QStringLiteral("menu"), QStringLiteral("A list of commands shown in a transient surface.")},
        {QStringLiteral("menu-bar"), QStringLiteral("A horizontal bar of top-level menus, each hosting commands.")},
        {QStringLiteral("command-bar"),
            QStringLiteral("A responsive command strip with primary and overflow actions.")},
        {QStringLiteral("command-bar-flyout"),
            QStringLiteral("A contextual command surface with primary and secondary actions.")},
        // Navigation
        {QStringLiteral("stepper"),
            QStringLiteral("Presents application-controlled steps with "
                           "completion, error and availability states.")},
        {QStringLiteral("breadcrumb"),
            QStringLiteral("Shows the current path and lets people return to an ancestor. "
                           "Use AddressBar to switch between a breadcrumb and an editable address.")},
        {QStringLiteral("navigation-view"),
            QStringLiteral("Arranges caller-provided navigation and content. The nested sample displays "
                           "child pages inline or in a flyout when the pane is collapsed.")},
        {QStringLiteral("pivot"),
            QStringLiteral("Header-based navigation between peer views with an "
                           "animated indicator.")},
        {QStringLiteral("selector-bar"), QStringLiteral("A row of selectable items for switching between views.")},
        {QStringLiteral("tab-view"),
            QStringLiteral("A tab strip with selection, closing and reordering; "
                           "the application hosts and switches the pages.")},
        // Scrolling
        {QStringLiteral("annotated-scrollbar"),
            QStringLiteral("A scrollbar with labels that make long content easier "
                           "to navigate.")},
        {QStringLiteral("image-viewer"),
            QStringLiteral("Lets people zoom around the pointer and pan a single image, with fit and actual-size "
                           "views.")},
        {QStringLiteral("pips-pager"), QStringLiteral("Dot-style pagination for moving through a small set of pages.")},
        {QStringLiteral("scrollbar"), QStringLiteral("A Fluent-styled scrollbar with hover expansion.")},
        {QStringLiteral("scroll-view"),
            QStringLiteral("A scrollable viewport with Fluent scrollbars and optional zoom.")},
        // Status & info
        {QStringLiteral("avatar"),
            QStringLiteral("Represents a person or identity with an image, initials "
                           "fallback, shape, size, and presence.")},
        {QStringLiteral("info-badge"), QStringLiteral("A small badge that shows counts, icons, or attention dots.")},
        {QStringLiteral("info-bar"),
            QStringLiteral("An inline bar for status messages with severity and "
                           "optional actions.")},
        {QStringLiteral("progress-bar"), QStringLiteral("Shows determinate or indeterminate progress along a line.")},
        {QStringLiteral("progress-ring"), QStringLiteral("Shows determinate or indeterminate progress around a ring.")},
        {QStringLiteral("splash-screen"),
            QStringLiteral("Cover a content area during startup, report progress, and dismiss when ready.")},
        {QStringLiteral("shimmer"), QStringLiteral("Shows a skeleton placeholder while content is loading.")},
        {QStringLiteral("thought-chain"),
            QStringLiteral("Collapsible AI reasoning and tool-call execution chain with live progress, connector rail, "
                           "and expandable Markdown or code details.")},
        {QStringLiteral("toast"),
            QStringLiteral("Shows a brief same-window notification without "
                           "interrupting the current task.")},
        {QStringLiteral("tooltip"),
            QStringLiteral("A popup label that shows extra information about a "
                           "control on hover.")},
        // Text fields
        {QStringLiteral("tag-input"),
            QStringLiteral(
                "Choose several values as compact tags with asynchronous suggestions and native text input.")},
        {QStringLiteral("code-block"),
            QStringLiteral("Read-only code with syntax colors, exact copying, folding and bounded scrolling.")},
        {QStringLiteral("diff-view"),
            QStringLiteral("Side-by-side and unified text diff viewer with addition/removal highlights, line numbers, "
                           "and hunk navigation.")},
        {QStringLiteral("markdown-view"),
            QStringLiteral("Streaming AI Markdown viewer with native headings, quotes, task checklists, tables, and "
                           "embedded syntax-highlighted code blocks.")},
        {QStringLiteral("prompt-composer"),
            QStringLiteral("Multimodal AI prompt composer with attachment chips, auto-resizing input, model selector, "
                           "character counter, and Send/Stop action bar.")},
        {QStringLiteral("auto-suggest-box"),
            QStringLiteral("A search input with local or asynchronous suggestions, loading, pagination and retry.")},
        {QStringLiteral("label"), QStringLiteral("Static text rendered with Fluent typography roles and elision.")},
        {QStringLiteral("line-edit"), QStringLiteral("A single-line text box with Fluent styling and a clear button.")},
        {QStringLiteral("number-box"),
            QStringLiteral("A numeric input with spin buttons and inline expression support.")},
        {QStringLiteral("password-box"),
            QStringLiteral("A text box that conceals input with an optional reveal button.")},
        {QStringLiteral("text-edit"), QStringLiteral("A multi-line text surface for longer-form input.")},
        // Windowing
        {QStringLiteral("title-bar"), QStringLiteral("A custom window title bar with drag regions and themed chrome.")},
        {QStringLiteral("window"), QStringLiteral("A Fluent top-level window with custom chrome and theming.")}};
    return descriptions;
}

QString descriptionFor(const QString& routeId, const QString& title)
{
    const auto it = routeDescriptions().constFind(routeId);
    if (it != routeDescriptions().constEnd())
        return it.value();
    return QStringLiteral("A %1 control from the FluentQt UI component library.").arg(title);
}

/**
 * @brief Builds the full content catalog from the component catalog.
 * zh_CN: 由组件目录生成完整内容目录。
 *
 * Every navigation route except the footer-owned Settings gets a content entry,
 * so the right pane never falls back to a placeholder for catalog routes.
 * zh_CN: 除页脚 Settings 外的所有导航路由都有内容条目，目录路由不再回退到占位页。
 */
QVector<GalleryContentEntry> buildCatalog()
{
    QVector<GalleryContentEntry> catalog;

    // Home features a curated set of controls on the landing page.
    // zh_CN: Home 在落地页精选展示一组控件。
    catalog.append({GalleryPageKind::Home, QStringLiteral("home"), QStringLiteral("Home"),
        QStringLiteral(
            "Interactive documentation for FluentQt: browse components, run live "
            "examples, and inspect focused API usage."),
        QString(),
        {QStringLiteral("button"), QStringLiteral("toggle-switch"), QStringLiteral("combobox"),
            QStringLiteral("list-view"), QStringLiteral("calendar-view"), QStringLiteral("info-bar"),
            QStringLiteral("tree-view"), QStringLiteral("slider"), QStringLiteral("tab-view")}});

    // Foundation landing: feature cards drill into one sub-page per design-token topic.
    // relatedRouteIds drives the cards, in nav order.
    // zh_CN: Foundation 落地页：特性卡片按导航顺序钻入每个设计 token 主题的子页，relatedRouteIds 驱动卡片。
    catalog.append({GalleryPageKind::Foundation, QStringLiteral("foundation"), QStringLiteral("Foundation"),
        descriptionFor(QStringLiteral("foundation"), QStringLiteral("Foundation")), QString(),
        {QStringLiteral("foundation-qmlplus"), QStringLiteral("foundation-typography"),
            QStringLiteral("foundation-color"), QStringLiteral("foundation-iconography"), QStringLiteral("font-icon"),
            QStringLiteral("foundation-geometry"), QStringLiteral("foundation-spacing")}});
    for (const QString& topicId : {QStringLiteral("foundation-qmlplus"), QStringLiteral("foundation-typography"),
             QStringLiteral("foundation-color"), QStringLiteral("foundation-iconography"),
             QStringLiteral("foundation-geometry"), QStringLiteral("foundation-spacing")}) {
        catalog.append({GalleryPageKind::FoundationTopic, topicId,
            QString(), // title comes from the nav item
            descriptionFor(topicId, topicId), QStringLiteral("foundation"), {QStringLiteral("foundation")}});
    }

    QStringList pluginModules;
    for (const auto& category : galleryComponentCatalog()) {
        if (category.plugin)
            pluginModules.append(category.id);
    }
    if (!pluginModules.isEmpty()) {
        catalog.append({GalleryPageKind::Category, QStringLiteral("plugins"), QStringLiteral("Plugins"),
            descriptionFor(QStringLiteral("plugins"), QStringLiteral("Plugins")), QStringLiteral("plugins"),
            pluginModules});
    }

    // "All" lists base components; plugin modules have their own landing page.
    // zh_CN: “All”列出基础组件，插件模块有独立的概览页。
    catalog.append({GalleryPageKind::Category, QStringLiteral("all-controls"), QStringLiteral("All controls"),
        descriptionFor(QStringLiteral("all-controls"), QStringLiteral("All controls")), QString(), {}});

    for (const GalleryComponentCategory& category : galleryComponentCatalog()) {
        if (category.id != QStringLiteral("foundation")) {
            catalog.append({GalleryPageKind::Category, category.id, category.title,
                descriptionFor(category.id, category.title), category.id, {}});
        }
        for (const GalleryComponentEntry& component : category.components) {
            catalog.append({GalleryPageKind::Component, component.id, component.title,
                descriptionFor(component.id, component.title), category.id, {category.id}});
        }
    }

    return catalog;
}

} // namespace

const QVector<GalleryContentEntry>& galleryContentCatalog()
{
    static const QVector<GalleryContentEntry> catalog = buildCatalog();
    return catalog;
}

const GalleryContentEntry* galleryContentEntry(const QString& routeId)
{
    static const QHash<QString, const GalleryContentEntry*> index = []() {
        QHash<QString, const GalleryContentEntry*> map;
        for (const GalleryContentEntry& entry : galleryContentCatalog())
            map.insert(entry.routeId, &entry);
        return map;
    }();
    return index.value(routeId, nullptr);
}

} // namespace fluent::gallery
