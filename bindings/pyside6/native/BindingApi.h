#ifndef FLUENTQT_PYSIDE6_BINDINGAPI_H
#define FLUENTQT_PYSIDE6_BINDINGAPI_H

#include <QFont>
#include <QMargins>
#include <QObject>
#include <QPaintEngine>
#include <QPainter>
#include <QPointer>
#include <QSizeF>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <utils/DiagnosticSession.h>

#include <components/charts/ChartValidation.h>
#include <components/charts/ChartModel.h>
#include <components/charts/ChartView.h>
#include <components/charts/LineChart.h>
#include <components/charts/AreaChart.h>
#include <components/charts/BarChart.h>
#include <components/charts/HorizontalBarChart.h>
#include <components/charts/PieChart.h>
#include <components/charts/DonutChart.h>
#include <components/charts/ScatterChart.h>
#include <components/charts/Sparkline.h>
#include <components/charts/HeatMapModel.h>
#include <components/charts/HeatMapChart.h>

#include <components/basicinput/Button.h>
#include <components/basicinput/CheckBox.h>
#include <components/basicinput/ColorPicker.h>
#include <components/basicinput/ComboBox.h>
#include <components/basicinput/CompoundButton.h>
#include <components/basicinput/DropDownButton.h>
#include <components/basicinput/FileDropZone.h>
#include <components/basicinput/HyperlinkButton.h>
#include <components/basicinput/MultiSelectComboBox.h>
#include <components/basicinput/TreeSelect.h>
#include <components/basicinput/RadioButton.h>
#include <components/basicinput/RatingControl.h>
#include <components/basicinput/RepeatButton.h>
#include <components/basicinput/RangeSlider.h>
#include <components/basicinput/Slider.h>
#include <components/basicinput/SplitButton.h>
#include <components/basicinput/ToggleButton.h>
#include <components/basicinput/ToggleSplitButton.h>
#include <components/basicinput/ToggleSwitch.h>
#include <components/collections/DataGrid.h>
#include <components/collections/DataGridEditModel.h>
#include <components/collections/DrawerView.h>
#include <components/collections/FileListView.h>
#include <components/collections/FlipView.h>
#include <components/collections/FlowView.h>
#include <components/collections/GridView.h>
#include <components/collections/ListView.h>
#include <components/collections/Timeline.h>
#include <components/collections/TimeScrubber.h>
#include <components/collections/Transfer.h>
#include <components/collections/SplitView.h>
#include <components/collections/StackView.h>
#include <components/collections/TreeView.h>
#include <components/date_time/CalendarDatePicker.h>
#include <components/date_time/CalendarView.h>
#include <components/date_time/DatePicker.h>
#include <components/date_time/DateTimeRangePicker.h>
#include <components/date_time/TimePicker.h>
#include <components/dialogs_flyouts/CoachMark.h>
#include <components/dialogs_flyouts/ContentDialog.h>
#include <components/dialogs_flyouts/Dialog.h>
#include <components/dialogs_flyouts/Flyout.h>
#include <components/dialogs_flyouts/Popup.h>
#include <components/dialogs_flyouts/TeachingTip.h>
#include <components/foundation/FluentElement.h>
#include <components/foundation/FontIcon.h>
#include <components/foundation/MotionPolicy.h>
#include <components/foundation/QMLPlus.h>
#include <components/foundation/UserTheme.h>
#include <components/layout/Accordion.h>
#include <components/layout/Card.h>
#include <components/layout/Divider.h>
#include <components/layout/Expander.h>
#include <components/layout/Field.h>
#include <components/layout/FlexLayout.h>
#include <components/layout/ListDetailView.h>
#include <components/layout/DataGridToolBar.h>
#include <components/layout/PropertyPanel.h>
#include <components/layout/SettingCard.h>
#include <components/layout/SettingGroup.h>
#include <components/foundation/FormController.h>
#include <components/menus_toolbars/CommandBar.h>
#include <components/menus_toolbars/CommandBarFlyout.h>
#include <components/menus_toolbars/CommandPalette.h>
#include <components/menus_toolbars/Menu.h>
#include <components/menus_toolbars/MenuBar.h>
#include <components/navigation/AddressBar.h>
#include <components/navigation/Breadcrumb.h>
#include <components/navigation/NavigationView.h>
#include <components/navigation/Pivot.h>
#include <components/navigation/SelectorBar.h>
#include <components/navigation/Stepper.h>
#include <components/navigation/StackContentHost.h>
#include <components/navigation/TabView.h>
#include <components/scrolling/AnnotatedScrollBar.h>
#include <components/scrolling/ImageViewer.h>
#include <components/scrolling/PipsPager.h>
#include <components/scrolling/ScrollBar.h>
#include <components/scrolling/ScrollView.h>
#include <components/status_info/Avatar.h>
#include <components/status_info/InfoBadge.h>
#include <components/status_info/InfoBar.h>
#include <components/status_info/ProgressBar.h>
#include <components/status_info/ProgressRing.h>
#include <components/status_info/Shimmer.h>
#include <components/status_info/SplashScreen.h>
#include <components/status_info/ThoughtChain.h>
#include <components/status_info/Toast.h>
#include <components/status_info/ToolTip.h>
#include <components/textfields/AutoSuggestBox.h>
#include <components/textfields/TagInput.h>
#include <components/textfields/CodeBlock.h>
#include <components/textfields/DiffView.h>
#include <components/textfields/EditingCommandRouter.h>
#include <components/textfields/Label.h>
#include <components/textfields/LineEdit.h>
#include <components/textfields/MarkdownView.h>
#include <components/textfields/PromptComposer.h>
#include <components/textfields/NumberBox.h>
#include <components/textfields/PasswordBox.h>
#include <components/textfields/TextEdit.h>
#include <components/windowing/TitleBar.h>
#include <components/windowing/Window.h>
#include <design/Typography.h>
#include "PluginBindingApi.h"
#ifdef FLUENT_QT_HAS_SPATIAL
#include <components/spatial/ParticleLayer.h>
#include <components/spatial/SpatialItem.h>
#include <components/spatial/SpatialRuntime.h>
#include <components/spatial/SpatialSession.h>
#include <components/spatial/SpatialView.h>
#endif

namespace fluent::binding {

enum class Theme { Light = 0, Dark = 1, HighContrast = 2 };

enum class MotionMode { Full = 0, Reduced = 1, Disabled = 2 };

enum class MotionKind { Transition = 0, Continuous = 1 };

enum class SelectionMode { None, Single, Multiple, Extended };

enum class BindingMode { OneWay, TwoWay };

enum class AnchorEdge { None, Left, Right, Top, Bottom, HorizontalCenter, VerticalCenter };

class AnchorLayout;
class AnchorSpecPrivate;

class AnchorSpec {
public:
    AnchorSpec();
    AnchorSpec(const AnchorSpec& other);
    AnchorSpec& operator=(const AnchorSpec& other);
    ~AnchorSpec();

    void setAnchor(AnchorEdge sourceEdge, QWidget* target, AnchorEdge targetEdge, int offset = 0);
    void setFill(const QMargins& margins = QMargins());

private:
    friend class AnchorLayout;
    friend class StateGroup;
    AnchorSpecPrivate* d_ptr;
};

class AnchorLayout : public QObject {
public:
    explicit AnchorLayout(QWidget* parent = nullptr);
    ~AnchorLayout() override;

    void addWidget(QWidget* widget, const AnchorSpec& anchors);

private:
    QPointer<fluent::AnchorLayout> m_layout;
};

class StateGroupPrivate;

class StateGroup : public QObject, public fluent::QMLPlus {
public:
    explicit StateGroup(QObject* parent = nullptr);
    ~StateGroup() override;

    bool addStateChange(const QString& name, QObject* target, const QString& propertyName, const QVariant& value);
    void clearStateDefinition(const QString& name);
    bool hasState(const QString& name) const;
    void setState(const QString& name);
    QString state() const;

    bool configureState(const QString& name,
        const QString& base,
        QObject* condition,
        const QList<QObject*>& sources,
        const QStringList& properties);
    bool addStateAnchorChange(const QString& name, QWidget* target, const AnchorSpec& anchors);
    void addStateTransition(const QString& from, const QString& to, const QStringList& properties, int duration);
    QObject* stateObserver();
    void evaluateStateConditions();

private:
    StateGroupPrivate* d_ptr;
};

class FluentWidget : public QWidget, public fluent::FluentElement, public fluent::QMLPlus {
public:
    explicit FluentWidget(QWidget* parent = nullptr);
    ~FluentWidget() override;

    QVariantMap themeTokensForBinding() const;
    QFont themeFontForBinding(Typography::FontRole role = Typography::FontRole::Body) const;
    fluent::binding::Theme effectiveThemeForBinding() const;
    void onThemeUpdated() override;
};

class ScrollViewZoomAwareWidget : public QWidget, public fluent::scrolling::ScrollViewZoomAware {
public:
    explicit ScrollViewZoomAwareWidget(QWidget* parent = nullptr);
    ~ScrollViewZoomAwareWidget() override;

    QSizeF scrollViewUnscaledSize() const override;
    void setScrollViewZoomFactor(qreal factor) override;

private:
    qreal m_zoomFactor = 1.0;
};

} // namespace fluent::binding

void prepareHighDpiApplication();

// Share native clipboard write confirmation with application-side Python code.
// zh_CN: 向 Python 应用层提供共享的原生剪贴板写入确认。
bool clipboardWriteSucceededForBinding();

// Keep the borrowed source painter inside C++; legacy Shiboken can invalidate its wrapper.
// zh_CN: 借用的源画笔仅在 C++ 内访问，避免旧版 Shiboken 使其包装对象失效。
void forwardPaintEngineClipForBinding(QPainter& target, const QPaintEngineState& state);

/** @brief Python Gallery entry to fluent::interfacezoom::isSupported().
 * zh_CN: Python Gallery 调用 fluent::interfacezoom::isSupported() 的入口。
 *
 * Application infrastructure, not public API: live zoom needs matching private GUI headers.
 * zh_CN: 属于应用基础设施而非公开 API：实时缩放需要匹配的私有 GUI 头文件。
 */
bool supportsInterfaceZoomForBinding();

/** @brief Python Gallery entry to fluent::interfacezoom::applyAnimated().
 * zh_CN: Python Gallery 调用 fluent::interfacezoom::applyAnimated() 的入口。
 */
bool applyInterfaceZoomForBinding(qreal zoom);
/** @brief Queue a Gallery command with the same interaction as the native shell.
 * zh_CN: 通过和原生窗口相同的交互逻辑合并 Gallery 缩放命令。
 */
void queueInterfaceZoomForBinding(QWidget* window, int percent, QObject* controller);
/** @brief Prepares saved Gallery zoom before QApplication construction.
 * zh_CN: 创建 QApplication 前准备 Gallery 已保存倍率。
 */
bool prepareInterfaceZoomForBinding(qreal zoom);
/** @brief Returns the Gallery zoom actually applied in this process.
 * zh_CN: 返回本进程实际生效的 Gallery 倍率。
 */
qreal appliedInterfaceZoomForBinding();
bool initializeResources();
QFont fontForRole(Typography::FontRole role);
inline QFont fontForRole(Typography::FontRole role, const QWidget* widget)
{
    for (auto* node = widget; node; node = node->parentWidget()) {
        if (const auto* element = dynamic_cast<const fluent::FluentElement*>(node))
            return element->themeFont(role).toQFont();
    }
    return fontForRole(role);
}
void setTheme(fluent::binding::Theme theme);
fluent::binding::Theme currentTheme();
bool themeUsesDarkAppearance(fluent::binding::Theme theme);
void setMotionMode(fluent::binding::MotionMode mode);
fluent::binding::MotionMode currentMotionMode();
bool shouldAnimateMotion(bool localAnimationEnabled, fluent::binding::MotionKind kind);
int resolvedMotionDuration(int fullDurationMs, bool localAnimationEnabled);
void applyUserTheme();
bool applyThemeOverridesForBinding(const QVariantMap& overrides);
bool setWidgetThemeOverridesForBinding(QWidget* widget, const QVariantMap& overrides);
QVariantMap widgetThemeOverridesForBinding(const QWidget* widget);
void setAccentColor(const QColor& color);
QColor accentColor();
QVariantMap deriveBrandOverridesForBinding(const QColor& seed);
bool applyBrandSeedForBinding(const QColor& seed);
QVariantMap exportDtcgTokensForBinding();
QVariantMap parseDtcgOverridesForBinding(const QVariantMap& dtcg);
bool applyDtcgTokensForBinding(const QVariantMap& dtcg);
qreal oklchContrastRatioForBinding(const QColor& foreground, const QColor& background);
QList<QColor> oklchTonalScaleForBinding(const QColor& seed, int steps = 11);
void resetThemeTokens();
void setFontScale(qreal scale);
qreal fontScale();
QVariantMap themeTokensForWidgetForBinding(const QWidget* widget);
void refreshWidgetThemeForBinding(QWidget* widget);
QVariantMap inspectHitRegionsForBinding(QWidget* widget);
QVariantMap inspectWidgetForBinding(QWidget* widget,
    int minimumHitWidth,
    int minimumHitHeight,
    int spacingGrid,
    bool checkClippedText,
    bool checkAccessibilityNames,
    bool checkHitAreas,
    bool checkFocusOrder,
    bool checkDuplicateActions,
    bool checkNestedScrolling,
    bool checkLayoutGrid);
bool bindProperties(QObject* source,
    const QString& sourceProperty,
    QObject* target,
    const QString& targetProperty,
    fluent::binding::BindingMode mode);

/** @brief Checks affinity without exposing a process-lifetime QThread wrapper.
 * zh_CN: 检查线程亲和性，不暴露进程生命周期的 QThread 包装对象。
 */
bool objectHasCurrentThreadAffinityForBinding(const QObject* object);

/** @brief Returns a handle over the shared native property binding runtime.
 * zh_CN: 返回共享原生属性绑定运行时的句柄。
 */
fluent::BindingHandle bindManagedProperties(QObject* source,
    const QString& sourceProperty,
    QObject* target,
    const QString& targetProperty,
    fluent::binding::BindingMode mode,
    bool deferred);
/** @brief Observes explicit inputs and reads a borrowed QObject expression property.
 * zh_CN: 观察显式输入，并读取借用的 QObject 表达式属性。
 */
fluent::BindingHandle bindComputedProperties(QObject* target,
    const QString& targetProperty,
    QObject* expression,
    const QList<QObject*>& sources,
    const QStringList& properties,
    bool deferred);
/** @brief Configures native QMLPlus Behavior on a Fluent widget.
 * zh_CN: 为 Fluent 控件配置原生 QMLPlus Behavior。
 */
bool setPropertyBehavior(QObject* target, const QString& property, int duration);
fluent::binding::SelectionMode flowViewSelectionMode(const fluent::collections::FlowView* view);
void setFlowViewSelectionMode(fluent::collections::FlowView* view, fluent::binding::SelectionMode mode);
fluent::scrolling::ScrollBar* flowViewVerticalFluentScrollBar(const fluent::collections::FlowView* view);
fluent::binding::SelectionMode dataGridSelectionMode(const fluent::collections::DataGrid* view);
void setDataGridSelectionMode(fluent::collections::DataGrid* view, fluent::binding::SelectionMode mode);
fluent::scrolling::ScrollBar* dataGridVerticalFluentScrollBar(const fluent::collections::DataGrid* view);
fluent::scrolling::ScrollBar* dataGridHorizontalFluentScrollBar(const fluent::collections::DataGrid* view);
fluent::binding::SelectionMode gridViewSelectionMode(const fluent::collections::GridView* view);
void setGridViewSelectionMode(fluent::collections::GridView* view, fluent::binding::SelectionMode mode);
fluent::scrolling::ScrollBar* gridViewVerticalFluentScrollBar(const fluent::collections::GridView* view);
fluent::binding::SelectionMode listViewSelectionMode(const fluent::collections::ListView* view);
void setListViewSelectionMode(fluent::collections::ListView* view, fluent::binding::SelectionMode mode);
fluent::scrolling::ScrollBar* listViewVerticalFluentScrollBar(const fluent::collections::ListView* view);
fluent::scrolling::ScrollBar* listViewHorizontalFluentScrollBar(const fluent::collections::ListView* view);
bool listViewSectionEnabled(const fluent::collections::ListView* view);
void setListViewSectionEnabled(fluent::collections::ListView* view, bool enabled);
void setListViewSectionKeys(fluent::collections::ListView* view, const QStringList& keys);
void clearListViewSectionKeyFunction(fluent::collections::ListView* view);
fluent::binding::SelectionMode treeViewSelectionMode(const fluent::collections::TreeView* view);
void setTreeViewSelectionMode(fluent::collections::TreeView* view, fluent::binding::SelectionMode mode);
fluent::scrolling::ScrollBar* treeViewVerticalFluentScrollBar(const fluent::collections::TreeView* view);
fluent::scrolling::ScrollBar* treeViewHorizontalFluentScrollBar(const fluent::collections::TreeView* view);
void setBreadcrumbTextItems(fluent::navigation::Breadcrumb* breadcrumb, const QStringList& items);
void setBreadcrumbMetadataItems(fluent::navigation::Breadcrumb* breadcrumb,
    const QVector<fluent::navigation::BreadcrumbItem>& items);
void setAnnotatedScrollBarDetailLabelText(fluent::scrolling::AnnotatedScrollBar* scrollBar,
    int offset,
    const QString& text);
void clearAnnotatedScrollBarDetailLabelProvider(fluent::scrolling::AnnotatedScrollBar* scrollBar);
bool annotatedScrollBarHasDetailLabelProvider(const fluent::scrolling::AnnotatedScrollBar* scrollBar);
QVariantList shimmerElementsForBinding(const fluent::status_info::Shimmer* shimmer);
bool setShimmerElementsJsonForBinding(fluent::status_info::Shimmer* shimmer, const QString& elementsJson);
void clearShimmerElementsForBinding(fluent::status_info::Shimmer* shimmer);
fluent::status_info::Toast* showToastForBinding(QWidget* host,
    QWidget* anchor,
    const QString& message,
    fluent::status_info::Toast::Severity severity,
    int durationMs,
    fluent::status_info::Toast::Placement placement,
    const QMargins& margins);
fluent::status_info::Toast* showOrUpdateToastForBinding(QWidget* host,
    QWidget* anchor,
    const QString& updateKey,
    const QString& message,
    fluent::status_info::Toast::Severity severity,
    int durationMs,
    fluent::status_info::Toast::Placement placement,
    const QMargins& margins);
int themeRevision();
QVariantMap bindingBuildInfo();

#endif // FLUENTQT_PYSIDE6_BINDINGAPI_H
