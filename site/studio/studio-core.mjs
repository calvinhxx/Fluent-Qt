import { canShareValue, decodePreview, encodePreview } from '../preview-share.mjs';
import { defaultHeatMapRows, matrixIssueText, parseHeatMapRows } from './studio-heatmap.mjs';
import { isSafeStudioSvg, isStudioPhotoUrl } from './studio-media.mjs';
import { designerClasses, playgroundFields, qmlScenes } from './studio-metadata.mjs';

export const STUDIO_SCHEMA_VERSION = 1;
export const MAX_NODES = 160;
export const MAX_DEPTH = 12;

// Qt can lay out the content at full width one frame before removing the old scrollbar gutter.
export function auditViewportIsSettling({canvasWidth, viewportWidth, contentHeight, viewportHeight}) {
  return viewportWidth < canvasWidth && contentHeight <= viewportHeight;
}

// Inspect visible siblings in canvas coordinates. The viewport scrolls vertically by design.
export function auditStudioLayout(root, nodes, width) {
  const issues = [];
  const epsilon = 1; // Allow integer rounding at fractional display scales.
  const outside = rect => rect.x < -epsilon || rect.x + rect.w > width + epsilon;
  const visit = (node, parent) => {
    const rect = nodes[node.id];
    if (!rect?.visible || rect.w <= 0 || rect.h <= 0) return null;
    const escapes = parent && (rect.x < parent.x - epsilon || rect.x + rect.w > parent.x + parent.w + epsilon
      || rect.y < parent.y - epsilon || rect.y + rect.h > parent.y + parent.h + epsilon);
    if (rect.textClipped) issues.push({kind: 'clip', id: node.id});
    // These surfaces deliberately transform, crop or stack their content.
    const opaque = ['SpatialView', 'ScrollView', 'FlipView', 'StackView'].includes(node.type);
    const previous = [];
    for (const child of opaque ? [] : node.children || []) {
      const r = visit(child, rect);
      if (!r) continue;
      // Only report the first collision per child, even for a stack of coincident nodes.
      const other = previous.find(({box}) =>
        Math.min(r.x + r.w, box.x + box.w) - Math.max(r.x, box.x) > epsilon
        && Math.min(r.y + r.h, box.y + box.h) - Math.max(r.y, box.y) > epsilon);
      if (other) issues.push({kind: 'overlap', id: child.id, other: other.id});
      previous.push({id: child.id, box: r});
    }
    // A child can force the whole Qt layout wider. Point at the clipped control first.
    if (escapes || (outside(rect) && !previous.some(({box}) => outside(box))))
      issues.push({kind: 'overflow', id: node.id});
    return rect;
  };
  visit(root, null);
  return issues;
}

export const STUDIO_CATEGORIES = [
  { id: 'layout', label: { zh: '布局与容器', en: 'Layout' } },
  { id: 'basic-input', label: { zh: '基础输入', en: 'Basic input' } },
  { id: 'text-fields', label: { zh: '文本输入', en: 'Text fields' } },
  { id: 'date-time', label: { zh: '日期与时间', en: 'Date & time' } },
  { id: 'navigation', label: { zh: '导航', en: 'Navigation' } },
  { id: 'menus-toolbars', label: { zh: '菜单与工具栏', en: 'Menus & toolbars' } },
  { id: 'status-info', label: { zh: '状态与信息', en: 'Status & info' } },
  { id: 'collections', label: { zh: '集合视图', en: 'Collections' } },
  { id: 'charts', label: { zh: '图表', en: 'Charts' } },
  { id: 'scrolling', label: { zh: '滚动与媒体', en: 'Scrolling' } },
  { id: 'dialogs-flyouts', label: { zh: '对话框与浮层', en: 'Dialogs & flyouts' } },
  { id: 'windowing-foundation', label: { zh: '窗口与基础', en: 'Windowing & Foundation' } },
  { id: 'extensions', label: { zh: '扩展 · 粒子 / 3D / QML', en: 'Extensions · Particles / 3D / QML' } },
];

export const ANCHOR_CHILD_SCHEMA = [
  {
    key: 'anchorPosition',
    kind: 'select',
    options: ['TopLeft', 'TopCenter', 'TopRight', 'Center', 'BottomLeft', 'BottomCenter', 'BottomRight', 'TopBar', 'BottomBar', 'LeftDock', 'RightDock', 'Fill'],
    label: { zh: '锚点位置', en: 'Anchor Position' },
  },
  { key: 'anchorMargin', kind: 'number', min: 0, max: 96, label: { zh: '边缘边距', en: 'Anchor Margin' } },
  { key: 'anchorOffsetX', kind: 'number', min: -1200, max: 1200, label: { zh: '水平偏移 X', en: 'Offset X' } },
  { key: 'anchorOffsetY', kind: 'number', min: -1200, max: 1200, label: { zh: '垂直偏移 Y', en: 'Offset Y' } },
];

export const ANCHOR_PROP_KEYS = ['anchorPosition', 'anchorMargin', 'anchorOffsetX', 'anchorOffsetY'];

const CHART_SCHEMA = [
  { key: 'title', kind: 'text', label: { zh: '图表标题', en: 'Title' } },
  { key: 'seriesName', kind: 'text', label: { zh: '序列名称', en: 'Series Name' } },
  { key: 'values', kind: 'numlist', label: { zh: '数值（逗号分隔）', en: 'Values (comma-separated)' } },
  { key: 'minHeight', kind: 'number', min: 64, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
];

const OVERLAY_TRIGGER_SCHEMA = [
  { key: 'text', kind: 'text', label: { zh: '触发按钮文案', en: 'Trigger Button Text' } },
  { key: 'title', kind: 'text', label: { zh: '标题', en: 'Title' } },
  { key: 'message', kind: 'text', label: { zh: '展示内容', en: 'Message' } },
  { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
];

function def(type, category, zh, en, cppHeader, cppClass, pyModule, pyClass, defaultProps = {}, propSchema = [], extra = {}) {
  return {
    type,
    category,
    container: Boolean(extra.container),
    maxChildren: extra.maxChildren ?? null,
    label: { zh: `${zh} ${type}`, en },
    cppClass,
    cppHeader,
    pyClass: pyClass || type,
    pyModule,
    designerClass: designerClasses[type] || 'QWidget',
    defaultProps,
    propSchema,
  };
}

export const STUDIO_CATALOG = {
  // === Layout (11) ===
  VBox: def('VBox', 'layout', '纵向布局', 'VBox Layout', '<QVBoxLayout>', 'QWidget', 'PySide6.QtWidgets', 'QVBoxLayout',
    { spacing: 12, padding: 16 },
    [
      { key: 'spacing', kind: 'number', min: 0, max: 48, label: { zh: '子项间距', en: 'Spacing' } },
      { key: 'padding', kind: 'number', min: 0, max: 48, label: { zh: '内边距', en: 'Padding' } },
    ],
    { container: true }),
  HBox: def('HBox', 'layout', '横向布局', 'HBox Row', '<QHBoxLayout>', 'QWidget', 'PySide6.QtWidgets', 'QHBoxLayout',
    { spacing: 12, padding: 0, align: 'Stretch' },
    [
      { key: 'spacing', kind: 'number', min: 0, max: 48, label: { zh: '子项间距', en: 'Spacing' } },
      { key: 'padding', kind: 'number', min: 0, max: 48, label: { zh: '内边距', en: 'Padding' } },
      { key: 'align', kind: 'select', options: ['Stretch', 'Start', 'Center', 'End'], label: { zh: '对齐方式', en: 'Align' } },
    ],
    { container: true }),
  Grid: def('Grid', 'layout', '网格布局', 'Grid Layout', '<QGridLayout>', 'QWidget', 'PySide6.QtWidgets', 'QGridLayout',
    { columns: 2, spacing: 12, padding: 0 },
    [
      { key: 'columns', kind: 'number', min: 1, max: 4, label: { zh: '列数', en: 'Columns' } },
      { key: 'spacing', kind: 'number', min: 0, max: 48, label: { zh: '网格间距', en: 'Spacing' } },
      { key: 'padding', kind: 'number', min: 0, max: 48, label: { zh: '内边距', en: 'Padding' } },
    ],
    { container: true }),
  AnchorBox: def('AnchorBox', 'layout', '锚布局容器', 'AnchorLayout', '<FluentQt/Foundation.h>', 'fluent::AnchorLayout', 'fluentqt.foundation', 'AnchorLayout',
    { minHeight: 220, padding: 12 },
    [
      { key: 'minHeight', kind: 'number', min: 80, max: 1600, label: { zh: '最小高度', en: 'Min Height' } },
      { key: 'padding', kind: 'number', min: 0, max: 48, label: { zh: '默认边距', en: 'Default Margin' } },
    ],
    { container: true }),
  Card: def('Card', 'layout', '卡片容器', 'Card', '<FluentQt/Layout.h>', 'fluent::layout::Card', 'fluentqt.layout', 'Card',
    { appearance: 'Layer', borderVisible: true, spacing: 10, padding: 16 },
    [
      { key: 'appearance', kind: 'select', options: ['Layer', 'LayerAlt', 'Canvas'], label: { zh: '表面层级', en: 'Appearance' } },
      { key: 'borderVisible', kind: 'boolean', label: { zh: '显示边框', en: 'Border Visible' } },
      { key: 'spacing', kind: 'number', min: 0, max: 48, label: { zh: '内部间距', en: 'Spacing' } },
      { key: 'padding', kind: 'number', min: 4, max: 48, label: { zh: '内边距', en: 'Padding' } },
    ],
    { container: true }),
  Expander: def('Expander', 'layout', '展开面板', 'Expander', '<FluentQt/Layout.h>', 'fluent::layout::Expander', 'fluentqt.layout', 'Expander',
    { headerText: 'Advanced Settings', expanded: true },
    [
      { key: 'headerText', kind: 'text', label: { zh: '标题文本', en: 'Header Text' } },
      { key: 'expanded', kind: 'boolean', label: { zh: '默认展开', en: 'Expanded' } },
    ],
    { container: true }),
  Accordion: def('Accordion', 'layout', '折叠面板组', 'Accordion', '<FluentQt/Layout.h>', 'fluent::layout::Accordion', 'fluentqt.layout', 'Accordion',
    { expansionMode: 'Single' },
    [
      { key: 'expansionMode', kind: 'select', options: ['Single', 'Multiple'], label: { zh: '展开模式', en: 'Expansion Mode' } },
    ],
    { container: true }),
  Field: def('Field', 'layout', '表单字段', 'Field (1 slot)', '<FluentQt/Layout.h>', 'fluent::layout::Field', 'fluentqt.layout', 'Field',
    { labelText: 'Field label', helperText: '', required: false, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
    [
      { key: 'labelText', kind: 'text', label: { zh: '字段标签', en: 'Label' } },
      { key: 'helperText', kind: 'text', label: { zh: '辅助说明', en: 'Helper Text' } },
      { key: 'required', kind: 'boolean', label: { zh: '必填星标', en: 'Required' } },
      { key: 'labelPosition', kind: 'select', options: ['Top', 'Leading'], label: { zh: '标签位置', en: 'Label Position' } },
      { key: 'validationState', kind: 'select', options: ['None', 'Error', 'Warning', 'Success', 'Validating'], label: { zh: '校验状态', en: 'Validation State' } },
      { key: 'validationMessage', kind: 'text', label: { zh: '校验提示', en: 'Validation Msg' } },
    ],
    { container: true, maxChildren: 1 }),
  Divider: def('Divider', 'layout', '分隔线', 'Divider', '<FluentQt/Layout.h>', 'fluent::layout::Divider', 'fluentqt.layout', 'Divider',
    { orientation: 'Horizontal' },
    [{ key: 'orientation', kind: 'select', options: ['Horizontal', 'Vertical'], label: { zh: '方向', en: 'Orientation' } }]),
  DataGridToolBar: def('DataGridToolBar', 'layout', '表格工具栏', 'DataGridToolBar', '<FluentQt/Layout.h>', 'fluent::layout::DataGridToolBar', 'fluentqt.layout', 'DataGridToolBar',
    { searchText: '', items: ['Active', 'Queued', 'Done'] },
    [
      { key: 'searchText', kind: 'text', label: { zh: '默认搜索词', en: 'Search Text' } },
      { key: 'items', kind: 'list', label: { zh: '状态筛选项', en: 'Filter Options' } },
    ]),
  PropertyPanel: def('PropertyPanel', 'layout', '属性面板', 'PropertyPanel', '<FluentQt/Layout.h>', 'fluent::layout::PropertyPanel', 'fluentqt.layout', 'PropertyPanel',
    { layoutMode: 'Automatic', readOnly: false },
    [
      { key: 'layoutMode', kind: 'select', options: ['Automatic', 'Stacked', 'Inline'], label: { zh: '布局模式', en: 'Layout Mode' } },
      { key: 'readOnly', kind: 'boolean', label: { zh: '只读模式', en: 'Read Only' } },
    ]),
  ListDetailView: def('ListDetailView', 'layout', '列表详情视图', 'ListDetailView', '<FluentQt/Layout.h>', 'fluent::layout::ListDetailView', 'fluentqt.layout', 'ListDetailView',
    { listPaneWidth: 220, minHeight: 200 },
    [
      { key: 'listPaneWidth', kind: 'number', min: 140, max: 420, label: { zh: '列表栏宽度', en: 'List Pane Width' } },
      { key: 'minHeight', kind: 'number', min: 150, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ],
    { container: true }),
  FlexLayout: def('FlexLayout', 'layout', '弹性布局', 'FlexLayout', '<FluentQt/Layout.h>', 'fluent::layout::FlexLayout', 'fluentqt.layout', 'FlexLayout',
    { direction: 'Row', wrap: 'Wrap', justifyContent: 'FlexStart', alignItems: 'Stretch', rowGap: 8, columnGap: 8, padding: 12, minHeight: 140 },
    [
      { key: 'direction', kind: 'select', options: ['Row', 'RowReverse', 'Column', 'ColumnReverse'], label: { zh: '主轴方向', en: 'Direction' } },
      { key: 'wrap', kind: 'select', options: ['NoWrap', 'Wrap', 'WrapReverse'], label: { zh: '自动换行', en: 'Wrap' } },
      { key: 'justifyContent', kind: 'select', options: ['FlexStart', 'FlexEnd', 'Center', 'SpaceBetween', 'SpaceAround', 'SpaceEvenly'], label: { zh: '主轴对齐', en: 'Justify Content' } },
      { key: 'alignItems', kind: 'select', options: ['Stretch', 'FlexStart', 'FlexEnd', 'Center'], label: { zh: '交叉轴对齐', en: 'Align Items' } },
      { key: 'rowGap', kind: 'number', min: 0, max: 48, label: { zh: '行间距', en: 'Row Gap' } },
      { key: 'columnGap', kind: 'number', min: 0, max: 48, label: { zh: '列间距', en: 'Column Gap' } },
      { key: 'padding', kind: 'number', min: 0, max: 48, label: { zh: '内边距', en: 'Padding' } },
      { key: 'minHeight', kind: 'number', min: 80, max: 640, label: { zh: '最小高度', en: 'Min Height' } },
    ],
    { container: true }),
  SettingCard: def('SettingCard', 'layout', '设置卡片', 'SettingCard', '<FluentQt/Layout.h>', 'fluent::layout::SettingCard', 'fluentqt.layout', 'SettingCard',
    {
      title: 'Animations',
      description: 'Play smooth Fluent transitions across views.',
      iconGlyph: 'Settings',
      clickable: false,
      layoutMode: 'Automatic',
      stackThreshold: 520,
      appearance: 'Layer',
      borderVisible: true,
    },
    [
      { key: 'title', kind: 'text', label: { zh: '标题', en: 'Title' } },
      { key: 'description', kind: 'text', label: { zh: '说明', en: 'Description' } },
      {
        key: 'iconGlyph',
        kind: 'select',
        options: ['None', 'Settings', 'Home', 'Search', 'Mail', 'Document', 'Info', 'Warning', 'FavoriteStar'],
        label: { zh: '图标字形', en: 'Glyph' },
      },
      { key: 'clickable', kind: 'boolean', label: { zh: '可点击导航', en: 'Clickable' } },
      { key: 'layoutMode', kind: 'select', options: ['Automatic', 'Inline', 'Stacked'], label: { zh: '布局模式', en: 'Layout Mode' } },
      { key: 'stackThreshold', kind: 'number', min: 240, max: 680, label: { zh: '折行阈值', en: 'Stack threshold' } },
      { key: 'appearance', kind: 'select', options: ['Layer', 'LayerAlt', 'Canvas'], label: { zh: '表面层级', en: 'Appearance' } },
      { key: 'borderVisible', kind: 'boolean', label: { zh: '显示边框', en: 'Border Visible' } },
    ],
    { container: true, maxChildren: 1 }),
  SettingGroup: def('SettingGroup', 'layout', '设置分组', 'SettingGroup', '<FluentQt/Layout.h>', 'fluent::layout::SettingGroup', 'fluentqt.layout', 'SettingGroup',
    { title: 'Appearance', description: 'Theme and motion preferences.', cardSpacing: 4 },
    [
      { key: 'title', kind: 'text', label: { zh: '标题', en: 'Title' } },
      { key: 'description', kind: 'text', label: { zh: '说明', en: 'Description' } },
      { key: 'cardSpacing', kind: 'number', min: 0, max: 24, label: { zh: '卡片间距', en: 'Card spacing' } },
    ],
    { container: true }),

  // === Basic input (19) ===
  Button: def('Button', 'basic-input', '按钮', 'Button', '<FluentQt/BasicInput.h>', 'fluent::basicinput::Button', 'fluentqt.basicinput', 'Button',
    { text: 'Save Changes', fluentStyle: 'Accent', fluentSize: 'StandardSize', enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '按钮文本', en: 'Text' } },
      { key: 'fluentStyle', kind: 'select', options: ['Standard', 'Accent', 'Subtle'], label: { zh: '样式', en: 'Style' } },
      { key: 'fluentSize', kind: 'select', options: ['Small', 'StandardSize', 'Large'], label: { zh: '尺寸', en: 'Size' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  CompoundButton: def('CompoundButton', 'basic-input', '复合按钮', 'CompoundButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::CompoundButton', 'fluentqt.basicinput', 'CompoundButton',
    { text: 'Build Artifacts', secondaryText: 'Compile release binaries and verify checksums', enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '主标题', en: 'Primary Text' } },
      { key: 'secondaryText', kind: 'text', label: { zh: '副标题', en: 'Secondary Text' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  ToggleButton: def('ToggleButton', 'basic-input', '切换按钮', 'ToggleButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::ToggleButton', 'fluentqt.basicinput', 'ToggleButton',
    { text: 'Pin Panel', checked: false, enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '文本', en: 'Text' } },
      { key: 'checked', kind: 'boolean', label: { zh: '选中', en: 'Checked' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  DropDownButton: def('DropDownButton', 'basic-input', '下拉按钮', 'DropDownButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::DropDownButton', 'fluentqt.basicinput', 'DropDownButton',
    { text: 'Export', items: ['C++17 Header', 'PySide6 Script', 'Qt Designer .ui'], enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '按钮文本', en: 'Text' } },
      { key: 'items', kind: 'list', label: { zh: '菜单项（每行一项）', en: 'Menu Items' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  SplitButton: def('SplitButton', 'basic-input', '分裂按钮', 'SplitButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::SplitButton', 'fluentqt.basicinput', 'SplitButton',
    { text: 'Build', items: ['Build Debug', 'Build Release', 'Build WASM'], enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '主操作文本', en: 'Primary Action' } },
      { key: 'items', kind: 'list', label: { zh: '子菜单项', en: 'Menu Items' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  ToggleSplitButton: def('ToggleSplitButton', 'basic-input', '切换分裂按钮', 'ToggleSplitButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::ToggleSplitButton', 'fluentqt.basicinput', 'ToggleSplitButton',
    { text: 'Live Sync', checked: true, items: ['150 ms', '500 ms', 'Manual'], enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '按钮文本', en: 'Text' } },
      { key: 'checked', kind: 'boolean', label: { zh: '激活', en: 'Checked' } },
      { key: 'items', kind: 'list', label: { zh: '选项', en: 'Menu Items' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  HyperlinkButton: def('HyperlinkButton', 'basic-input', '链接按钮', 'HyperlinkButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::HyperlinkButton', 'fluentqt.basicinput', 'HyperlinkButton',
    { text: 'View documentation', enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '文本', en: 'Text' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  RepeatButton: def('RepeatButton', 'basic-input', '重复按钮', 'RepeatButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::RepeatButton', 'fluentqt.basicinput', 'RepeatButton',
    { text: 'Hold to Increment', delay: 250, interval: 60, enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '按钮文本', en: 'Text' } },
      { key: 'delay', kind: 'number', min: 50, max: 2000, label: { zh: '触发延迟 (ms)', en: 'Delay (ms)' } },
      { key: 'interval', kind: 'number', min: 20, max: 1000, label: { zh: '重复间隔 (ms)', en: 'Interval (ms)' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  CheckBox: def('CheckBox', 'basic-input', '复选框', 'CheckBox', '<FluentQt/BasicInput.h>', 'fluent::basicinput::CheckBox', 'fluentqt.basicinput', 'CheckBox',
    { text: 'Enable diagnostic logging', checked: true, enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '标签', en: 'Text' } },
      { key: 'checked', kind: 'boolean', label: { zh: '勾选', en: 'Checked' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  RadioButton: def('RadioButton', 'basic-input', '单选按钮', 'RadioButton', '<FluentQt/BasicInput.h>', 'fluent::basicinput::RadioButton', 'fluentqt.basicinput', 'RadioButton',
    { text: 'Option A', checked: false, enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '标签', en: 'Text' } },
      { key: 'checked', kind: 'boolean', label: { zh: '选中', en: 'Checked' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  ToggleSwitch: def('ToggleSwitch', 'basic-input', '开关', 'ToggleSwitch', '<FluentQt/BasicInput.h>', 'fluent::basicinput::ToggleSwitch', 'fluentqt.basicinput', 'ToggleSwitch',
    { isOn: true, onContent: 'On', offContent: 'Off', enabled: true },
    [
      { key: 'isOn', kind: 'boolean', label: { zh: '开启状态', en: 'Is On' } },
      { key: 'onContent', kind: 'text', label: { zh: '开启文案', en: 'On Text' } },
      { key: 'offContent', kind: 'text', label: { zh: '关闭文案', en: 'Off Text' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  ComboBox: def('ComboBox', 'basic-input', '下拉选择框', 'ComboBox', '<FluentQt/BasicInput.h>', 'fluent::basicinput::ComboBox', 'fluentqt.basicinput', 'ComboBox',
    { items: ['Windows 11 Mica', 'macOS Vibrancy', 'Linux Wayland'], currentIndex: 0, enabled: true },
    [
      { key: 'items', kind: 'list', label: { zh: '选项（每行一项）', en: 'Items (one per line)' } },
      { key: 'currentIndex', kind: 'number', min: 0, max: 20, label: { zh: '默认索引', en: 'Selected Index' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  MultiSelectComboBox: def('MultiSelectComboBox', 'basic-input', '多选下拉框', 'MultiSelectComboBox', '<FluentQt/BasicInput.h>', 'fluent::basicinput::MultiSelectComboBox', 'fluentqt.basicinput', 'MultiSelectComboBox',
    { placeholderText: 'Select modules...', items: ['Core', 'Charts', 'Spatial', 'QmlBridge'], searchEnabled: true, enabled: true },
    [
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'items', kind: 'list', label: { zh: '可选项（每行一项）', en: 'Items' } },
      { key: 'searchEnabled', kind: 'boolean', label: { zh: '允许搜索', en: 'Searchable' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  TreeSelect: def('TreeSelect', 'basic-input', '树形选择器', 'TreeSelect', '<FluentQt/BasicInput.h>', 'fluent::basicinput::TreeSelect', 'fluentqt.basicinput', 'TreeSelect',
    { placeholderText: 'Select category...', items: ['Buttons', 'Navigation', 'Charts'], enabled: true },
    [
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'items', kind: 'list', label: { zh: '叶子节点', en: 'Tree Items' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  Slider: def('Slider', 'basic-input', '滑块', 'Slider', '<FluentQt/BasicInput.h>', 'fluent::basicinput::Slider', 'fluentqt.basicinput', 'Slider',
    { minimum: 0, maximum: 100, value: 45, enabled: true },
    [
      { key: 'minimum', kind: 'number', min: -1000, max: 1000, label: { zh: '最小值', en: 'Minimum' } },
      { key: 'maximum', kind: 'number', min: 1, max: 10000, label: { zh: '最大值', en: 'Maximum' } },
      { key: 'value', kind: 'number', min: -1000, max: 10000, label: { zh: '当前值', en: 'Value' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  RangeSlider: def('RangeSlider', 'basic-input', '区间滑块', 'RangeSlider', '<FluentQt/BasicInput.h>', 'fluent::basicinput::RangeSlider', 'fluentqt.basicinput', 'RangeSlider',
    { minimum: 0, maximum: 100, lowerValue: 20, upperValue: 75, enabled: true },
    [
      { key: 'minimum', kind: 'number', min: -1000, max: 1000, label: { zh: '最小值', en: 'Minimum' } },
      { key: 'maximum', kind: 'number', min: 2, max: 10000, label: { zh: '最大值', en: 'Maximum' } },
      { key: 'lowerValue', kind: 'number', min: -1000, max: 10000, label: { zh: '下限值', en: 'Lower Value' } },
      { key: 'upperValue', kind: 'number', min: -1000, max: 10000, label: { zh: '上限值', en: 'Upper Value' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  RatingControl: def('RatingControl', 'basic-input', '评分控件', 'RatingControl', '<FluentQt/BasicInput.h>', 'fluent::basicinput::RatingControl', 'fluentqt.basicinput', 'RatingControl',
    { maxRating: 5, value: 4, enabled: true },
    [
      { key: 'maxRating', kind: 'number', min: 1, max: 10, label: { zh: '最大星数', en: 'Max Stars' } },
      { key: 'value', kind: 'number', min: 0, max: 10, step: 0.5, label: { zh: '评分', en: 'Rating' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  ColorPicker: def('ColorPicker', 'basic-input', '颜色选择器', 'ColorPicker', '<FluentQt/BasicInput.h>', 'fluent::basicinput::ColorPicker', 'fluentqt.basicinput', 'ColorPicker',
    { color: '#0062B0', alphaEnabled: false, enabled: true },
    [
      { key: 'color', kind: 'text', label: { zh: '十六进制颜色', en: 'Hex Color' } },
      { key: 'alphaEnabled', kind: 'boolean', label: { zh: '透明通道', en: 'Alpha Channel' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  FileDropZone: def('FileDropZone', 'basic-input', '文件拖放区', 'FileDropZone', '<FluentQt/BasicInput.h>', 'fluent::basicinput::FileDropZone', 'fluentqt.basicinput', 'FileDropZone',
    { title: 'Drop files here', description: 'PNG, SVG, or .ui design files', hintText: 'Max 25 MB per file', browseText: 'Browse files', enabled: true },
    [
      { key: 'title', kind: 'text', label: { zh: '标题', en: 'Title' } },
      { key: 'description', kind: 'text', label: { zh: '描述', en: 'Description' } },
      { key: 'hintText', kind: 'text', label: { zh: '限制提示', en: 'Hint Text' } },
      { key: 'browseText', kind: 'text', label: { zh: '按钮文本', en: 'Browse Button' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),

  // === Text fields (8) ===
  Label: def('Label', 'text-fields', '文本标签', 'Label', '<FluentQt/TextFields.h>', 'fluent::textfields::Label', 'fluentqt.textfields', 'Label',
    { text: 'Section Heading', typography: 'Subtitle', colorRole: 'Default', wordWrap: true },
    [
      { key: 'text', kind: 'text', label: { zh: '文本内容', en: 'Text' } },
      { key: 'typography', kind: 'select', options: ['Caption', 'Body', 'BodyStrong', 'BodyLarge', 'BodyLargeStrong', 'Subtitle', 'Title', 'TitleLarge', 'Display'], label: { zh: '字体层级', en: 'Typography' } },
      { key: 'colorRole', kind: 'select', options: ['Default', 'Primary', 'Secondary', 'Tertiary', 'Accent', 'Critical'], label: { zh: '语义色彩', en: 'Color Role' } },
      { key: 'wordWrap', kind: 'boolean', label: { zh: '自动换行', en: 'Word Wrap' } },
    ]),
  LineEdit: def('LineEdit', 'text-fields', '单行输入框', 'LineEdit', '<FluentQt/TextFields.h>', 'fluent::textfields::LineEdit', 'fluentqt.textfields', 'LineEdit',
    { text: '', placeholderText: 'Enter value...', enabled: true },
    [
      { key: 'text', kind: 'text', label: { zh: '文本', en: 'Text' } },
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  PasswordBox: def('PasswordBox', 'text-fields', '密码输入框', 'PasswordBox', '<FluentQt/TextFields.h>', 'fluent::textfields::PasswordBox', 'fluentqt.textfields', 'PasswordBox',
    { header: '', placeholderText: 'Enter secret token...', enabled: true },
    [
      { key: 'header', kind: 'text', label: { zh: '标题', en: 'Header' } },
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  NumberBox: def('NumberBox', 'text-fields', '数值输入框', 'NumberBox', '<FluentQt/TextFields.h>', 'fluent::textfields::NumberBox', 'fluentqt.textfields', 'NumberBox',
    { header: '', minimum: 0, maximum: 1000, value: 24, enabled: true },
    [
      { key: 'header', kind: 'text', label: { zh: '标题', en: 'Header' } },
      { key: 'minimum', kind: 'number', min: -100000, max: 100000, label: { zh: '最小值', en: 'Minimum' } },
      { key: 'maximum', kind: 'number', min: 1, max: 100000, label: { zh: '最大值', en: 'Maximum' } },
      { key: 'value', kind: 'number', min: -100000, max: 100000, step: 0.5, label: { zh: '数值', en: 'Value' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  TextEdit: def('TextEdit', 'text-fields', '多行输入框', 'TextEdit', '<FluentQt/TextFields.h>', 'fluent::textfields::TextEdit', 'fluentqt.textfields', 'TextEdit',
    { plainText: '', placeholderText: 'Multi-line notes...', minVisibleLines: 3, enabled: true },
    [
      { key: 'plainText', kind: 'textarea', label: { zh: '默认文本', en: 'Text' } },
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'minVisibleLines', kind: 'number', min: 2, max: 12, label: { zh: '最小行数', en: 'Min Lines' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  AutoSuggestBox: def('AutoSuggestBox', 'text-fields', '建议输入框', 'AutoSuggestBox', '<FluentQt/TextFields.h>', 'fluent::textfields::AutoSuggestBox', 'fluentqt.textfields', 'AutoSuggestBox',
    { header: '', placeholderText: 'Search components...', suggestions: ['Button', 'DataGrid', 'NavigationView', 'ChartView'], enabled: true },
    [
      { key: 'header', kind: 'text', label: { zh: '标题', en: 'Header' } },
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'suggestions', kind: 'list', label: { zh: '候选项（每行一项）', en: 'Suggestions' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  TagInput: def('TagInput', 'text-fields', '标签输入框', 'TagInput', '<FluentQt/TextFields.h>', 'fluent::textfields::TagInput', 'fluentqt.textfields', 'TagInput',
    { placeholderText: 'Add tag...', items: ['C++17', 'Qt 6', 'FluentUI'], enabled: true },
    [
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'items', kind: 'list', label: { zh: '初始标签（每行一项）', en: 'Tags' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  CodeBlock: def('CodeBlock', 'text-fields', '代码块', 'CodeBlock', '<FluentQt/TextFields.h>', 'fluent::textfields::CodeBlock', 'fluentqt.textfields', 'CodeBlock',
    { headerText: 'Snippet', language: 'cpp', code: 'auto* btn = new Button("Save", card);\nbtn->setFluentStyle(Button::Accent);', expanded: true },
    [
      { key: 'headerText', kind: 'text', label: { zh: '标题', en: 'Header' } },
      { key: 'language', kind: 'select', options: ['cpp', 'python', 'qml'], label: { zh: '语言', en: 'Language' } },
      { key: 'code', kind: 'textarea', label: { zh: '代码内容', en: 'Code' } },
      { key: 'expanded', kind: 'boolean', label: { zh: '默认展开', en: 'Expanded' } },
    ]),
  DiffView: def('DiffView', 'text-fields', '差异对比视图', 'DiffView', '<FluentQt/TextFields.h>', 'fluent::textfields::DiffView', 'fluentqt.textfields', 'DiffView',
    { originalTitle: 'Original', modifiedTitle: 'Modified', language: 'cpp', viewMode: 'SideBySide', wordDiffEnabled: true, originalText: 'int timeout = 30;\nbool retry = false;', modifiedText: 'int timeout = 120;\nbool retry = true;\nlogReady();', minHeight: 200 },
    [
      { key: 'originalTitle', kind: 'text', label: { zh: '左侧标题', en: 'Original Title' } },
      { key: 'modifiedTitle', kind: 'text', label: { zh: '右侧标题', en: 'Modified Title' } },
      { key: 'language', kind: 'select', options: ['cpp', 'python', 'qml', 'plain'], label: { zh: '语言', en: 'Language' } },
      { key: 'viewMode', kind: 'select', options: ['SideBySide', 'Unified'], label: { zh: '对比视图', en: 'View Mode' } },
      { key: 'wordDiffEnabled', kind: 'boolean', label: { zh: '词级高亮', en: 'Word Diff' } },
      { key: 'originalText', kind: 'textarea', label: { zh: '原始文本', en: 'Original Text' } },
      { key: 'modifiedText', kind: 'textarea', label: { zh: '修改文本', en: 'Modified Text' } },
      { key: 'minHeight', kind: 'number', min: 140, max: 640, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  MarkdownView: def('MarkdownView', 'text-fields', 'Markdown 视图', 'MarkdownView', '<FluentQt/TextFields.h>', 'fluent::textfields::MarkdownView', 'fluentqt.textfields', 'MarkdownView',
    {
      markdown: '## Streaming Analysis\n\n> Native Fluent Markdown with live fenced code.\n\n- [x] OKLCH accent adaptation\n- [ ] Agent stream integration\n\n```cpp\nauto* md = new MarkdownView(this);\n```',
      streaming: false,
      scrollable: true,
      frameVisible: true,
      codeBlockWordWrap: true,
      codeBlockMaxVisibleLines: 8,
      minHeight: 220,
    },
    [
      { key: 'markdown', kind: 'textarea', label: { zh: 'Markdown 内容', en: 'Markdown' } },
      { key: 'streaming', kind: 'boolean', label: { zh: '流式状态', en: 'Streaming' } },
      { key: 'scrollable', kind: 'boolean', label: { zh: '内部滚动', en: 'Scrollable' } },
      { key: 'frameVisible', kind: 'boolean', label: { zh: '显示外框', en: 'Frame Visible' } },
      { key: 'codeBlockWordWrap', kind: 'boolean', label: { zh: '代码自动换行', en: 'Code Word Wrap' } },
      { key: 'codeBlockMaxVisibleLines', kind: 'number', min: 2, max: 32, label: { zh: '代码最大行数', en: 'Code Max Lines' } },
      { key: 'minHeight', kind: 'number', min: 140, max: 640, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  PromptComposer: def('PromptComposer', 'text-fields', '提示词输入框', 'PromptComposer', '<FluentQt/TextFields.h>', 'fluent::textfields::PromptComposer', 'fluentqt.textfields', 'PromptComposer',
    {
      placeholderText: 'Ask anything...',
      text: '',
      attachments: ['PromptComposer.cpp | C++', 'ThemeColors.h | Context'],
      modeOptions: ['Gemini 2.5 Pro', 'Claude 3.7', 'Local Qwen'],
      submitBehavior: 'EnterSubmits',
      generating: false,
      readOnly: false,
      attachButtonVisible: true,
      frameVisible: true,
      footerHintVisible: true,
      maxLength: 500,
      minHeight: 156,
    },
    [
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'text', kind: 'textarea', label: { zh: '提示词内容', en: 'Prompt Text' } },
      { key: 'attachments', kind: 'list', label: { zh: '附件标签（名称 | 徽标 | 说明）', en: 'Attachments (Label | Badge | Detail)' } },
      { key: 'modeOptions', kind: 'list', label: { zh: '模式选项（每行一项）', en: 'Modes (one per line)' } },
      { key: 'submitBehavior', kind: 'select', options: ['EnterSubmits', 'CtrlEnterSubmits'], label: { zh: '提交快捷键', en: 'Submit Behavior' } },
      { key: 'generating', kind: 'boolean', label: { zh: '生成中', en: 'Generating' } },
      { key: 'readOnly', kind: 'boolean', label: { zh: '只读', en: 'Read Only' } },
      { key: 'attachButtonVisible', kind: 'boolean', label: { zh: '附件按钮', en: 'Attach Button' } },
      { key: 'frameVisible', kind: 'boolean', label: { zh: '显示外框', en: 'Frame Visible' } },
      { key: 'footerHintVisible', kind: 'boolean', label: { zh: '底部提示', en: 'Footer Hint' } },
      { key: 'maxLength', kind: 'number', min: 0, max: 4000, label: { zh: '最大字数', en: 'Max Length' } },
      { key: 'minHeight', kind: 'number', min: 110, max: 640, label: { zh: '最小高度', en: 'Min Height' } },
    ]),

  // === Date & time (5) ===
  DatePicker: def('DatePicker', 'date-time', '日期选择器', 'DatePicker', '<FluentQt/DateTime.h>', 'fluent::date_time::DatePicker', 'fluentqt.date_time', 'DatePicker',
    { enabled: true }, [{ key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } }]),
  TimePicker: def('TimePicker', 'date-time', '时间选择器', 'TimePicker', '<FluentQt/DateTime.h>', 'fluent::date_time::TimePicker', 'fluentqt.date_time', 'TimePicker',
    { enabled: true }, [{ key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } }]),
  CalendarDatePicker: def('CalendarDatePicker', 'date-time', '日历日期选择器', 'CalendarDatePicker', '<FluentQt/DateTime.h>', 'fluent::date_time::CalendarDatePicker', 'fluentqt.date_time', 'CalendarDatePicker',
    { placeholderText: 'Pick a date', enabled: true },
    [
      { key: 'placeholderText', kind: 'text', label: { zh: '占位提示', en: 'Placeholder' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  CalendarView: def('CalendarView', 'date-time', '日历视图', 'CalendarView', '<FluentQt/DateTime.h>', 'fluent::date_time::CalendarView', 'fluentqt.date_time', 'CalendarView',
    { enabled: true }, [{ key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } }]),
  DateTimeRangePicker: def('DateTimeRangePicker', 'date-time', '日期时间范围选择器', 'DateTimeRangePicker', '<FluentQt/DateTime.h>', 'fluent::date_time::DateTimeRangePicker', 'fluentqt.date_time', 'DateTimeRangePicker',
    { timeEnabled: true, presetsVisible: true, enabled: true },
    [
      { key: 'timeEnabled', kind: 'boolean', label: { zh: '包含时间选择', en: 'Include Time' } },
      { key: 'presetsVisible', kind: 'boolean', label: { zh: '显示快捷范围', en: 'Show Presets' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),

  // === Navigation (6) ===
  Breadcrumb: def('Breadcrumb', 'navigation', '面包屑导航', 'Breadcrumb', '<FluentQt/Navigation.h>', 'fluent::navigation::Breadcrumb', 'fluentqt.navigation', 'Breadcrumb',
    { items: ['Home', 'Settings', 'Appearance'] },
    [{ key: 'items', kind: 'list', label: { zh: '路径节点（每行一项）', en: 'Items (one per line)' } }]),
  Stepper: def('Stepper', 'navigation', '步骤导航', 'Stepper', '<FluentQt/Navigation.h>', 'fluent::navigation::Stepper', 'fluentqt.navigation', 'Stepper',
    { items: ['Account', 'Profile', 'Confirm'], currentIndex: 1 },
    [
      { key: 'items', kind: 'list', label: { zh: '步骤名称（每行一项）', en: 'Steps (one per line)' } },
      { key: 'currentIndex', kind: 'number', min: 0, max: 20, label: { zh: '当前步骤索引', en: 'Active Index' } },
    ]),
  Pivot: def('Pivot', 'navigation', '枢轴导航', 'Pivot', '<FluentQt/Navigation.h>', 'fluent::navigation::Pivot', 'fluentqt.navigation', 'Pivot',
    { items: ['Overview', 'Metrics', 'Logs'], selectedIndex: 0 },
    [
      { key: 'items', kind: 'list', label: { zh: '分栏标题', en: 'Headers' } },
      { key: 'selectedIndex', kind: 'number', min: 0, max: 20, label: { zh: '默认索引', en: 'Selected Index' } },
    ]),
  SelectorBar: def('SelectorBar', 'navigation', '选择栏', 'SelectorBar', '<FluentQt/Navigation.h>', 'fluent::navigation::SelectorBar', 'fluentqt.navigation', 'SelectorBar',
    { items: ['All', 'Active', 'Archived'], selectedIndex: 0 },
    [
      { key: 'items', kind: 'list', label: { zh: '选项（每行一项）', en: 'Items' } },
      { key: 'selectedIndex', kind: 'number', min: 0, max: 20, label: { zh: '默认索引', en: 'Selected Index' } },
    ]),
  TabView: def('TabView', 'navigation', '标签页视图', 'TabView', '<FluentQt/Navigation.h>', 'fluent::navigation::TabView', 'fluentqt.navigation', 'TabView',
    { items: ['main.cpp', 'studio.json', 'CMakeLists.txt'], selectedIndex: 0, tabsClosable: true },
    [
      { key: 'items', kind: 'list', label: { zh: '标签页列表', en: 'Tabs' } },
      { key: 'selectedIndex', kind: 'number', min: 0, max: 20, label: { zh: '当前索引', en: 'Selected Index' } },
      { key: 'tabsClosable', kind: 'boolean', label: { zh: '显示关闭按钮', en: 'Closable' } },
    ]),
  NavigationView: def('NavigationView', 'navigation', '导航视图', 'NavigationView', '<FluentQt/Navigation.h>', 'fluent::navigation::NavigationView', 'fluentqt.navigation', 'NavigationView',
    { displayMode: 'Left', paneOpen: true, items: ['Home', 'Analytics', 'Settings'], minHeight: 240 },
    [
      { key: 'displayMode', kind: 'select', options: ['Left', 'LeftCompact', 'Top', 'Auto'], label: { zh: '导航模式', en: 'Display Mode' } },
      { key: 'paneOpen', kind: 'boolean', label: { zh: '展开侧栏', en: 'Pane Open' } },
      { key: 'items', kind: 'list', label: { zh: '导航项', en: 'Nav Items' } },
      { key: 'minHeight', kind: 'number', min: 180, max: 460, label: { zh: '最小高度', en: 'Min Height' } },
    ],
    { container: true }),

  // === Menus & toolbars (5) ===
  MenuBar: def('MenuBar', 'menus-toolbars', '菜单栏', 'MenuBar', '<FluentQt/MenusToolbars.h>', 'fluent::menus_toolbars::FluentMenuBar', 'fluentqt.menus_toolbars', 'FluentMenuBar',
    { items: ['File', 'Edit', 'View', 'Help'], enabled: true },
    [
      { key: 'items', kind: 'list', label: { zh: '顶级菜单项', en: 'Top Menus' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  CommandBar: def('CommandBar', 'menus-toolbars', '命令栏', 'CommandBar', '<FluentQt/MenusToolbars.h>', 'fluent::menus_toolbars::CommandBar', 'fluentqt.menus_toolbars', 'CommandBar',
    { items: ['New', 'Save', 'Share', 'Settings'], labelPosition: 'Right', enabled: true },
    [
      { key: 'items', kind: 'list', label: { zh: '主命令项', en: 'Primary Actions' } },
      { key: 'labelPosition', kind: 'select', options: ['Right', 'Collapsed'], label: { zh: '文本显示', en: 'Label Position' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  Menu: def('Menu', 'menus-toolbars', '菜单', 'Menu', '<FluentQt/MenusToolbars.h>', 'fluent::menus_toolbars::FluentMenu', 'fluentqt.menus_toolbars', 'FluentMenu',
    { text: 'Open FluentMenu', title: 'Context Menu', message: 'Copy / Duplicate', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  CommandBarFlyout: def('CommandBarFlyout', 'menus-toolbars', '浮动命令栏', 'CommandBarFlyout', '<FluentQt/MenusToolbars.h>', 'fluent::menus_toolbars::CommandBarFlyout', 'fluentqt.menus_toolbars', 'CommandBarFlyout',
    { text: 'Open CommandBarFlyout', title: 'Quick Actions', message: 'Cut / Copy / Properties', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  CommandPalette: def('CommandPalette', 'menus-toolbars', '命令面板', 'CommandPalette', '<FluentQt/MenusToolbars.h>', 'fluent::menus_toolbars::CommandPalette', 'fluentqt.menus_toolbars', 'CommandPalette',
    { text: 'Open CommandPalette', title: 'Command Palette', message: 'Search actions...', enabled: true }, OVERLAY_TRIGGER_SCHEMA),

  // === Status & info (10) ===
  InfoBar: def('InfoBar', 'status-info', '信息栏', 'InfoBar', '<FluentQt/StatusInfo.h>', 'fluent::status_info::InfoBar', 'fluentqt.status_info', 'InfoBar',
    { title: 'Heads up', message: 'Settings synced with workspace.', severity: 'Informational', isClosable: false },
    [
      { key: 'title', kind: 'text', label: { zh: '标题', en: 'Title' } },
      { key: 'message', kind: 'text', label: { zh: '正文', en: 'Message' } },
      { key: 'severity', kind: 'select', options: ['Informational', 'Success', 'Warning', 'Error'], label: { zh: '级别', en: 'Severity' } },
      { key: 'isClosable', kind: 'boolean', label: { zh: '可关闭', en: 'Closable' } },
    ]),
  InfoBadge: def('InfoBadge', 'status-info', '信息徽章', 'InfoBadge', '<FluentQt/StatusInfo.h>', 'fluent::status_info::InfoBadge', 'fluentqt.status_info', 'InfoBadge',
    { value: 5, status: 'Informational', displayMode: 'Value' },
    [
      { key: 'value', kind: 'number', min: 0, max: 999, label: { zh: '数值', en: 'Value' } },
      { key: 'status', kind: 'select', options: ['Informational', 'Attention', 'Caution', 'Success', 'Critical'], label: { zh: '状态', en: 'Status' } },
      { key: 'displayMode', kind: 'select', options: ['Auto', 'Dot', 'Value'], label: { zh: '显示模式', en: 'Display Mode' } },
    ]),
  Avatar: def('Avatar', 'status-info', '头像', 'Avatar', '<FluentQt/StatusInfo.h>', 'fluent::status_info::Avatar', 'fluentqt.status_info', 'Avatar',
    { name: 'Ada Lovelace', avatarSize: 'Medium', presence: 'Available' },
    [
      { key: 'name', kind: 'text', label: { zh: '名称', en: 'Name' } },
      { key: 'avatarSize', kind: 'select', options: ['Small', 'Medium', 'Large', 'ExtraLarge'], label: { zh: '尺寸', en: 'Size' } },
      { key: 'presence', kind: 'select', options: ['None', 'Available', 'Away', 'Busy', 'DoNotDisturb', 'Offline'], label: { zh: '在线状态', en: 'Presence' } },
    ]),
  ProgressBar: def('ProgressBar', 'status-info', '进度条', 'ProgressBar', '<FluentQt/StatusInfo.h>', 'fluent::status_info::ProgressBar', 'fluentqt.status_info', 'ProgressBar',
    { minimum: 0, maximum: 100, value: 64 },
    [
      { key: 'minimum', kind: 'number', min: 0, max: 1000, label: { zh: '最小值', en: 'Min' } },
      { key: 'maximum', kind: 'number', min: 1, max: 1000, label: { zh: '最大值', en: 'Max' } },
      { key: 'value', kind: 'number', min: 0, max: 1000, label: { zh: '当前值', en: 'Value' } },
    ]),
  ProgressRing: def('ProgressRing', 'status-info', '进度环', 'ProgressRing', '<FluentQt/StatusInfo.h>', 'fluent::status_info::ProgressRing', 'fluentqt.status_info', 'ProgressRing',
    { minimum: 0, maximum: 100, value: 68 },
    [
      { key: 'minimum', kind: 'number', min: 0, max: 1000, label: { zh: '最小值', en: 'Min' } },
      { key: 'maximum', kind: 'number', min: 1, max: 1000, label: { zh: '最大值', en: 'Max' } },
      { key: 'value', kind: 'number', min: 0, max: 1000, label: { zh: '当前值', en: 'Value' } },
    ]),
  Shimmer: def('Shimmer', 'status-info', '加载占位', 'Shimmer', '<FluentQt/StatusInfo.h>', 'fluent::status_info::Shimmer', 'fluentqt.status_info', 'Shimmer',
    { shimmerTemplate: 'AvatarTextRow', active: true },
    [
      { key: 'shimmerTemplate', kind: 'select', options: ['AvatarTextRow', 'ImageCard', 'TextBlock'], label: { zh: '骨架模板', en: 'Template' } },
      { key: 'active', kind: 'boolean', label: { zh: '启用扫光', en: 'Active' } },
    ]),
  ThoughtChain: def('ThoughtChain', 'status-info', '思维链', 'ThoughtChain', '<FluentQt/StatusInfo.h>', 'fluent::status_info::ThoughtChain', 'fluentqt.status_info', 'ThoughtChain',
    {
      title: 'Thought process',
      subtitle: '',
      items: ['Analyze prompt | Completed | 180 | Plan', 'Search symbols | Running | | Tool', 'Verify patch | Pending | | Verify'],
      expanded: true,
      collapsible: true,
      compact: false,
      frameVisible: true,
      connectorLinesVisible: true,
      autoExpandRunning: false,
    },
    [
      { key: 'title', kind: 'text', label: { zh: '标题', en: 'Title' } },
      { key: 'subtitle', kind: 'text', label: { zh: '副标题', en: 'Subtitle' } },
      { key: 'items', kind: 'list', label: { zh: '步骤名称（每行一项）', en: 'Steps (one per line)' } },
      { key: 'expanded', kind: 'boolean', label: { zh: '默认展开', en: 'Expanded' } },
      { key: 'collapsible', kind: 'boolean', label: { zh: '可折叠', en: 'Collapsible' } },
      { key: 'compact', kind: 'boolean', label: { zh: '紧凑', en: 'Compact' } },
      { key: 'frameVisible', kind: 'boolean', label: { zh: '边框与底板', en: 'Frame Visible' } },
      { key: 'connectorLinesVisible', kind: 'boolean', label: { zh: '连接线', en: 'Connector Lines' } },
      { key: 'autoExpandRunning', kind: 'boolean', label: { zh: '自动展开运行步骤', en: 'Auto Expand Running' } },
    ]),
  Toast: def('Toast', 'status-info', '轻提示', 'Toast', '<FluentQt/StatusInfo.h>', 'fluent::status_info::Toast', 'fluentqt.status_info', 'Toast',
    { text: 'Show Toast', title: 'Toast Notice', message: 'Studio Toast notification', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  ToolTip: def('ToolTip', 'status-info', '工具提示', 'ToolTip', '<FluentQt/StatusInfo.h>', 'fluent::status_info::ToolTip', 'fluentqt.status_info', 'ToolTip',
    { text: 'Fluent ToolTip preview', title: 'ToolTip', message: 'Hover helper text', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  SplashScreen: def('SplashScreen', 'status-info', '启动屏幕', 'SplashScreen', '<FluentQt/StatusInfo.h>', 'fluent::status_info::SplashScreen', 'fluentqt.status_info', 'SplashScreen',
    { title: 'Fluent-Qt', subtitle: 'Initializing UI workspace...', minHeight: 190 },
    [
      { key: 'title', kind: 'text', label: { zh: '主标题', en: 'Title' } },
      { key: 'subtitle', kind: 'text', label: { zh: '副标题', en: 'Subtitle' } },
      { key: 'minHeight', kind: 'number', min: 140, max: 360, label: { zh: '最小高度', en: 'Min Height' } },
    ]),

  // === Collections (12) ===
  ListView: def('ListView', 'collections', '列表视图', 'ListView', '<FluentQt/Collections.h>', 'fluent::collections::ListView', 'fluentqt.collections', 'ListView',
    { items: ['Design tokens', 'Adaptive layout', 'Native C++ UILib'], minHeight: 156 },
    [
      { key: 'items', kind: 'list', label: { zh: '列表项（每行一项）', en: 'Rows (one per line)' } },
      { key: 'minHeight', kind: 'number', min: 96, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  GridView: def('GridView', 'collections', '网格视图', 'GridView', '<FluentQt/Collections.h>', 'fluent::collections::GridView', 'fluentqt.collections', 'GridView',
    { headerText: 'Tiles', items: ['Alpha', 'Beta', 'Gamma', 'Delta'], minHeight: 170 },
    [
      { key: 'headerText', kind: 'text', label: { zh: '标题', en: 'Header' } },
      { key: 'items', kind: 'list', label: { zh: '条目', en: 'Items' } },
      { key: 'mediaTheme', kind: 'select', options: ['None', 'Landscape', 'Coffee', 'Architecture', 'City', 'Portrait', 'Technology', 'Abstract', 'Music'], label: { zh: '摄影主题', en: 'Media Theme' } },
      { key: 'minHeight', kind: 'number', min: 120, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  TreeView: def('TreeView', 'collections', '树形视图', 'TreeView', '<FluentQt/Collections.h>', 'fluent::collections::TreeView', 'fluentqt.collections', 'TreeView',
    { items: ['src/', 'app/', 'tests/'], minHeight: 175 },
    [
      { key: 'items', kind: 'list', label: { zh: '子节点（每行一项）', en: 'Nodes' } },
      { key: 'minHeight', kind: 'number', min: 120, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  DataGrid: def('DataGrid', 'collections', '数据表格', 'DataGrid', '<FluentQt/Collections.h>', 'fluent::collections::DataGrid', 'fluentqt.collections', 'DataGrid',
    { minHeight: 190 },
    [
      { key: 'headers', kind: 'list', label: { zh: '表头列名', en: 'Headers' } },
      { key: 'minHeight', kind: 'number', min: 140, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  Timeline: def('Timeline', 'collections', '时间线', 'Timeline', '<FluentQt/Collections.h>', 'fluent::collections::Timeline', 'fluentqt.collections', 'Timeline',
    { items: ['Queued', 'Compiling WASM', 'Published'], minHeight: 200 },
    [
      { key: 'items', kind: 'list', label: { zh: '节点阶段', en: 'Milestones' } },
      { key: 'minHeight', kind: 'number', min: 140, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  Transfer: def('Transfer', 'collections', '双栏选择', 'Transfer', '<FluentQt/Collections.h>', 'fluent::collections::Transfer', 'fluentqt.collections', 'Transfer',
    { sourceHeader: 'Available', targetHeader: 'Selected', items: ['Alpha', 'Beta', 'Gamma', 'Delta'], minHeight: 220 },
    [
      { key: 'sourceHeader', kind: 'text', label: { zh: '左栏标题', en: 'Source Header' } },
      { key: 'targetHeader', kind: 'text', label: { zh: '右栏标题', en: 'Target Header' } },
      { key: 'items', kind: 'list', label: { zh: '候选条目', en: 'Items' } },
      { key: 'minHeight', kind: 'number', min: 180, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  FlipView: def('FlipView', 'collections', '翻页视图', 'FlipView', '<FluentQt/Collections.h>', 'fluent::collections::FlipView', 'fluentqt.collections', 'FlipView',
    { showButtons: true, showIndicator: true, minHeight: 170 },
    [
      { key: 'showButtons', kind: 'boolean', label: { zh: '翻页按钮', en: 'Nav Buttons' } },
      { key: 'showIndicator', kind: 'boolean', label: { zh: '页码指示点', en: 'Indicator Dots' } },
      { key: 'minHeight', kind: 'number', min: 120, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ],
    { container: true }),
  FlowView: def('FlowView', 'collections', '流式视图', 'FlowView', '<FluentQt/Collections.h>', 'fluent::collections::FlowView', 'fluentqt.collections', 'FlowView',
    { headerText: 'Flow Tags', items: ['Tokens', 'Animation', 'Widgets', 'WebAssembly'], minHeight: 150 },
    [
      { key: 'headerText', kind: 'text', label: { zh: '标题', en: 'Header' } },
      { key: 'items', kind: 'list', label: { zh: '流式条目', en: 'Items' } },
      { key: 'minHeight', kind: 'number', min: 110, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  SplitView: def('SplitView', 'collections', '分隔视图', 'SplitView', '<FluentQt/Collections.h>', 'fluent::collections::SplitView', 'fluentqt.collections', 'SplitView',
    { orientation: 'Horizontal', minHeight: 180 },
    [
      { key: 'orientation', kind: 'select', options: ['Horizontal', 'Vertical'], label: { zh: '分隔方向', en: 'Orientation' } },
      { key: 'minHeight', kind: 'number', min: 120, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ],
    { container: true }),
  StackView: def('StackView', 'collections', '堆叠视图', 'StackView', '<FluentQt/Collections.h>', 'fluent::collections::StackView', 'fluentqt.collections', 'StackView',
    { minHeight: 150 },
    [{ key: 'minHeight', kind: 'number', min: 120, max: 420, label: { zh: '最小高度', en: 'Min Height' } }],
    { container: true }),
  DrawerView: def('DrawerView', 'collections', '抽屉视图', 'DrawerView', '<FluentQt/Collections.h>', 'fluent::collections::DrawerView', 'fluentqt.collections', 'DrawerView',
    { text: 'Open DrawerView', title: 'Drawer Panel', message: 'Slide-out Fluent drawer', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  FileListView: def('FileListView', 'collections', '文件列表', 'FileListView', '<FluentQt/Collections.h>', 'fluent::collections::FileListView', 'fluentqt.collections', 'FileListView',
    { items: ['FluentQt.wasm', 'design-tokens.json'], minHeight: 150 },
    [
      { key: 'items', kind: 'list', label: { zh: '文件名列表', en: 'Files' } },
      { key: 'minHeight', kind: 'number', min: 120, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
    ]),

  // === Charts (10) ===
  LineChart: def('LineChart', 'charts', '折线图', 'LineChart', '<FluentQt/Charts.h>', 'fluent::charts::LineChart', 'fluentqt.charts', 'LineChart',
    { title: 'Latency (ms)', seriesName: 'P95', values: [24, 38, 32, 54, 48, 72], minHeight: 200 }, CHART_SCHEMA),
  AreaChart: def('AreaChart', 'charts', '面积图', 'AreaChart', '<FluentQt/Charts.h>', 'fluent::charts::AreaChart', 'fluentqt.charts', 'AreaChart',
    { title: 'Memory Footprint (MB)', seriesName: 'RSS', values: [28, 34, 42, 39, 51, 47], minHeight: 200 }, CHART_SCHEMA),
  BarChart: def('BarChart', 'charts', '柱状图', 'BarChart', '<FluentQt/Charts.h>', 'fluent::charts::BarChart', 'fluentqt.charts', 'BarChart',
    { title: 'Monthly Active', seriesName: 'Users', values: [18, 34, 46, 52, 68, 79], minHeight: 200 }, CHART_SCHEMA),
  HorizontalBarChart: def('HorizontalBarChart', 'charts', '条形图', 'HorizontalBarChart', '<FluentQt/Charts.h>', 'fluent::charts::HorizontalBarChart', 'fluentqt.charts', 'HorizontalBarChart',
    { title: 'Coverage (%)', seriesName: 'Modules', values: [88, 92, 76, 95, 84], minHeight: 200 }, CHART_SCHEMA),
  PieChart: def('PieChart', 'charts', '饼图', 'PieChart', '<FluentQt/Charts.h>', 'fluent::charts::PieChart', 'fluentqt.charts', 'PieChart',
    { title: 'Target Split', seriesName: 'Targets', values: [42, 28, 18, 12], minHeight: 200 }, CHART_SCHEMA),
  DonutChart: def('DonutChart', 'charts', '环形图', 'DonutChart', '<FluentQt/Charts.h>', 'fluent::charts::DonutChart', 'fluentqt.charts', 'DonutChart',
    { title: 'Build Mix', seriesName: 'Platforms', values: [45, 30, 25], minHeight: 200 }, CHART_SCHEMA),
  ScatterChart: def('ScatterChart', 'charts', '散点图', 'ScatterChart', '<FluentQt/Charts.h>', 'fluent::charts::ScatterChart', 'fluentqt.charts', 'ScatterChart',
    { title: 'Frame Distribution', seriesName: 'Samples', values: [14, 42, 26, 58, 35, 69], minHeight: 200 }, CHART_SCHEMA),
  Sparkline: def('Sparkline', 'charts', '迷你趋势图', 'Sparkline', '<FluentQt/Charts.h>', 'fluent::charts::Sparkline', 'fluentqt.charts', 'Sparkline',
    { title: 'CPU Trend', seriesName: 'Load', values: [12, 19, 14, 24, 21, 31], minHeight: 76 }, CHART_SCHEMA),
  HeatMapChart: def('HeatMapChart', 'charts', '热力图', 'HeatMapChart', '<FluentQt/Charts.h>', 'fluent::charts::HeatMapChart', 'fluentqt.charts', 'HeatMapChart',
    {
      title: 'Sensor temperatures',
      coordinateMode: 'Matrix',
      colorScale: 'Thermal',
      colorBarVisible: true,
      gridLinesVisible: true,
      cellValuesVisible: false,
      matrixRows: defaultHeatMapRows,
      minHeight: 220,
    },
    [
      { key: 'title', kind: 'text', label: { zh: '图表标题', en: 'Title' } },
      { key: 'coordinateMode', kind: 'select', options: ['Matrix', 'Cartesian'], label: { zh: '坐标系', en: 'Coordinates' } },
      { key: 'colorScale', kind: 'select', options: ['Thermal', 'Viridis', 'Accent', 'CoolWarm'], label: { zh: '色阶', en: 'Color Scale' } },
      { key: 'colorBarVisible', kind: 'boolean', label: { zh: '色标', en: 'Color bar' } },
      { key: 'gridLinesVisible', kind: 'boolean', label: { zh: '网格线', en: 'Grid lines' } },
      { key: 'cellValuesVisible', kind: 'boolean', label: { zh: '单元格数值', en: 'Cell values' } },
      { key: 'matrixRows', kind: 'list', label: { zh: '矩阵行（逗号分隔）', en: 'Matrix Rows' } },
      { key: 'minHeight', kind: 'number', min: 140, max: 640, label: { zh: '最小高度', en: 'Min Height' } },
    ]),
  ChartView: def('ChartView', 'charts', '图表视图', 'ChartView', '<FluentQt/Charts.h>', 'fluent::charts::ChartView', 'fluentqt.charts', 'ChartView',
    { title: 'Unified ChartView', seriesName: 'Metric', chartType: 'Line', values: [22, 36, 44, 41, 58, 66], minHeight: 200 },
    [
      { key: 'chartType', kind: 'select', options: ['Line', 'Area', 'Bar', 'Pie', 'Donut'], label: { zh: '图表类型', en: 'Chart Type' } },
      ...CHART_SCHEMA,
    ]),

  // === Scrolling (5) ===
  ScrollView: def('ScrollView', 'scrolling', '滚动视图', 'ScrollView', '<FluentQt/Scrolling.h>', 'fluent::scrolling::ScrollView', 'fluentqt.scrolling', 'ScrollView',
    { minHeight: 180 },
    [{ key: 'minHeight', kind: 'number', min: 120, max: 420, label: { zh: '最小高度', en: 'Min Height' } }],
    { container: true }),
  PipsPager: def('PipsPager', 'scrolling', '圆点分页器', 'PipsPager', '<FluentQt/Scrolling.h>', 'fluent::scrolling::PipsPager', 'fluentqt.scrolling', 'PipsPager',
    { pages: 6 },
    [{ key: 'pages', kind: 'number', min: 2, max: 20, label: { zh: '总页数', en: 'Page Count' } }]),
  ImageViewer: def('ImageViewer', 'scrolling', '图片查看器', 'ImageViewer', '<FluentQt/Scrolling.h>', 'fluent::scrolling::ImageViewer', 'fluentqt.scrolling', 'ImageViewer',
    { minHeight: 180 },
    [
      { key: 'minHeight', kind: 'number', min: 140, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
      { key: 'mediaTheme', kind: 'select', options: ['Landscape', 'Coffee', 'Architecture', 'City', 'Portrait', 'Technology', 'Abstract', 'Music'], label: { zh: '摄影主题', en: 'Media Theme' } },
      { key: 'svg', kind: 'textarea', label: { zh: '矢量插画 SVG', en: 'Inline SVG' } },
      { key: 'imageUrl', kind: 'text', label: { zh: '图片链接', en: 'Image URL' } },
    ]),
  ScrollBar: def('ScrollBar', 'scrolling', '滚动条', 'ScrollBar', '<FluentQt/Scrolling.h>', 'fluent::scrolling::ScrollBar', 'fluentqt.scrolling', 'ScrollBar',
    { orientation: 'Horizontal' },
    [{ key: 'orientation', kind: 'select', options: ['Horizontal', 'Vertical'], label: { zh: '方向', en: 'Orientation' } }]),
  AnnotatedScrollBar: def('AnnotatedScrollBar', 'scrolling', '标注滚动条', 'AnnotatedScrollBar', '<FluentQt/Scrolling.h>', 'fluent::scrolling::AnnotatedScrollBar', 'fluentqt.scrolling', 'AnnotatedScrollBar',
    { enabled: true }, [{ key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } }]),

  // === Dialogs & flyouts (6) ===
  ContentDialog: def('ContentDialog', 'dialogs-flyouts', '内容对话框', 'ContentDialog', '<FluentQt/DialogsFlyouts.h>', 'fluent::dialogs_flyouts::ContentDialog', 'fluentqt.dialogs_flyouts', 'ContentDialog',
    { text: 'Open ContentDialog', title: 'Confirm Action', message: 'Triggered from Page Studio canvas.', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  Dialog: def('Dialog', 'dialogs-flyouts', '对话框', 'Dialog', '<FluentQt/DialogsFlyouts.h>', 'fluent::dialogs_flyouts::Dialog', 'fluentqt.dialogs_flyouts', 'Dialog',
    { text: 'Open Dialog', title: 'Fluent Dialog', message: 'Click outside or press Esc to close.', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  Flyout: def('Flyout', 'dialogs-flyouts', '浮出面板', 'Flyout', '<FluentQt/DialogsFlyouts.h>', 'fluent::dialogs_flyouts::Flyout', 'fluentqt.dialogs_flyouts', 'Flyout',
    { text: 'Open Flyout', title: 'Flyout', message: 'Anchored Fluent Flyout', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  Popup: def('Popup', 'dialogs-flyouts', '弹出层', 'Popup', '<FluentQt/DialogsFlyouts.h>', 'fluent::dialogs_flyouts::Popup', 'fluentqt.dialogs_flyouts', 'Popup',
    { text: 'Open Popup', title: 'Popup', message: 'Fluent Popup surface', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  TeachingTip: def('TeachingTip', 'dialogs-flyouts', '教学提示', 'TeachingTip', '<FluentQt/DialogsFlyouts.h>', 'fluent::dialogs_flyouts::TeachingTip', 'fluentqt.dialogs_flyouts', 'TeachingTip',
    { text: 'Open TeachingTip', title: 'TeachingTip', message: 'Contextual onboarding guidance.', enabled: true }, OVERLAY_TRIGGER_SCHEMA),
  CoachMark: def('CoachMark', 'dialogs-flyouts', '引导标记', 'CoachMark', '<FluentQt/DialogsFlyouts.h>', 'fluent::dialogs_flyouts::CoachMark', 'fluentqt.dialogs_flyouts', 'CoachMark',
    { text: 'Open CoachMark', title: 'CoachMark', message: 'CoachMark spotlight anchored to control', enabled: true }, OVERLAY_TRIGGER_SCHEMA),

  // === Windowing & Foundation (3) ===
  Window: def('Window', 'windowing-foundation', '主窗口', 'Window', '<FluentQt/Windowing.h>', 'fluent::windowing::Window', 'fluentqt.windowing', 'Window',
    { title: 'Fluent Window', backdropEffect: 'Mica', minHeight: 260, padding: 16, spacing: 12 },
    [
      { key: 'title', kind: 'text', label: { zh: '窗口标题', en: 'Window Title' } },
      { key: 'backdropEffect', kind: 'select', options: ['Solid', 'Mica', 'Acrylic'], label: { zh: '背景材质', en: 'Backdrop Effect' } },
      { key: 'minHeight', kind: 'number', min: 180, max: 640, label: { zh: '最小高度', en: 'Min Height' } },
      { key: 'padding', kind: 'number', min: 4, max: 48, label: { zh: '内边距', en: 'Padding' } },
      { key: 'spacing', kind: 'number', min: 0, max: 48, label: { zh: '内部间距', en: 'Spacing' } },
    ],
    { container: true }),
  TitleBar: def('TitleBar', 'windowing-foundation', '标题栏', 'TitleBar', '<FluentQt/Windowing.h>', 'fluent::windowing::TitleBar', 'fluentqt.windowing', 'TitleBar',
    { title: 'Fluent Studio Window', enabled: true },
    [
      { key: 'title', kind: 'text', label: { zh: '窗口标题', en: 'Window Title' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
  FontIcon: def('FontIcon', 'windowing-foundation', '字体图标', 'FontIcon', '<FluentQt/Foundation.h>', 'fluent::FontIcon', 'fluentqt.foundation', 'FontIcon',
    { glyph: 'Settings', iconSize: 24 },
    [
      { key: 'glyph', kind: 'select', options: ['Settings', 'Home', 'Search', 'Save', 'Edit', 'Add', 'Share', 'Info', 'Document'], label: { zh: '图标字形', en: 'Glyph' } },
      { key: 'iconSize', kind: 'number', min: 12, max: 64, label: { zh: '图标尺寸', en: 'Icon Size' } },
    ]),

  // === Extensions: Particles / Spatial 3D / QmlBridge (4) ===
  ParticleBackdrop: def('ParticleBackdrop', 'extensions', '粒子动态背景', 'ParticleBackdrop', '<FluentQt/Particles.h>', 'fluent::particles::ParticleBackdrop', 'fluentqt.particles', 'ParticleBackdrop',
    { effect: 'FlowingRibbons', backgroundMode: 'Solid', particleCount: 180, animationEnabled: true, interactive: true, minHeight: 200, padding: 16, spacing: 10 },
    [
      { key: 'effect', kind: 'select', options: ['FlowingRibbons', 'FloatingDots', 'Starfield'], label: { zh: '粒子预设', en: 'Effect' } },
      { key: 'backgroundMode', kind: 'select', options: ['Solid', 'Transparent'], label: { zh: '背景模式', en: 'Background Mode' } },
      { key: 'particleCount', kind: 'number', min: 0, max: 960, label: { zh: '粒子数量', en: 'Particle Count' } },
      { key: 'animationEnabled', kind: 'boolean', label: { zh: '启用动画', en: 'Animation Enabled' } },
      { key: 'interactive', kind: 'boolean', label: { zh: '鼠标交互', en: 'Interactive' } },
      { key: 'minHeight', kind: 'number', min: 120, max: 560, label: { zh: '最小高度', en: 'Min Height' } },
    ],
    { container: true }),
  SpatialView: def('SpatialView', 'extensions', '3D 空间视图', 'SpatialView', '<FluentQt/Spatial.h>', 'fluent::spatial::SpatialView', 'fluentqt.spatial', 'SpatialView',
    { spatialEnabled: true, cameraDistance: 1000, zoom: 100, pointerTrackingEnabled: true, renderMode: 'Raster', minHeight: 260 },
    [
      { key: 'spatialEnabled', kind: 'boolean', label: { zh: '启用 3D 透视', en: 'Spatial Enabled' } },
      { key: 'cameraDistance', kind: 'number', min: 200, max: 4000, label: { zh: '相机距离', en: 'Camera Distance' } },
      { key: 'zoom', kind: 'number', min: 25, max: 250, label: { zh: '缩放 (%)', en: 'Zoom (%)' } },
      { key: 'pointerTrackingEnabled', kind: 'boolean', label: { zh: '指针视差', en: 'Pointer Tracking' } },
      { key: 'renderMode', kind: 'select', options: ['Raster', 'Auto', 'OpenGL'], label: { zh: '渲染后端', en: 'Render Mode' } },
      { key: 'minHeight', kind: 'number', min: 160, max: 640, label: { zh: '最小高度', en: 'Min Height' } },
    ],
    { container: true }),
  SpatialItem: def('SpatialItem', 'extensions', '3D 变换条目', 'SpatialItem (1 slot)', '<FluentQt/Spatial.h>', 'fluent::spatial::SpatialItem', 'fluentqt.spatial', 'SpatialItem',
    { posX: 0, posY: 0, posZ: 40, rotX: 6, rotY: -16, rotZ: 0, scale: 100, surfaceIntensity: 75, hoverLift: 6 },
    [
      { key: 'posX', kind: 'number', min: -600, max: 600, label: { zh: '位置 X', en: 'Position X' } },
      { key: 'posY', kind: 'number', min: -600, max: 600, label: { zh: '位置 Y', en: 'Position Y' } },
      { key: 'posZ', kind: 'number', min: -400, max: 400, label: { zh: '深度 Z', en: 'Depth Z' } },
      { key: 'rotX', kind: 'number', min: -60, max: 60, label: { zh: '绕 X 旋转 (°)', en: 'Rotation X (°)' } },
      { key: 'rotY', kind: 'number', min: -60, max: 60, label: { zh: '绕 Y 旋转 (°)', en: 'Rotation Y (°)' } },
      { key: 'rotZ', kind: 'number', min: -60, max: 60, label: { zh: '绕 Z 旋转 (°)', en: 'Rotation Z (°)' } },
      { key: 'scale', kind: 'number', min: 25, max: 250, label: { zh: '缩放 (%)', en: 'Scale (%)' } },
      { key: 'surfaceIntensity', kind: 'number', min: 0, max: 100, label: { zh: '表面高光 (%)', en: 'Surface Intensity (%)' } },
      { key: 'hoverLift', kind: 'number', min: 0, max: 16, label: { zh: '悬停抬升', en: 'Hover Lift' } },
    ],
    { container: true, maxChildren: 1 }),
  QmlView: def('QmlView', 'extensions', 'QML 桥接视图', 'QmlView', '<FluentQt/QmlBridge.h>', 'fluent::qmlbridge::QmlView', 'fluentqt.qmlbridge', 'QmlView',
    { sample: 'Basic', contextText: 'Shared Fluent-Qt title', minHeight: 160, enabled: true },
    [
      { key: 'sample', kind: 'select', options: ['Basic', 'Theme', 'Context', 'Action'], label: { zh: 'QML 示例页', en: 'QML Sample' } },
      { key: 'contextText', kind: 'text', label: { zh: '上下文标题', en: 'Context Text' } },
      { key: 'minHeight', kind: 'number', min: 96, max: 420, label: { zh: '最小高度', en: 'Min Height' } },
      { key: 'enabled', kind: 'boolean', label: { zh: '启用', en: 'Enabled' } },
    ]),
};

export const STUDIO_TEMPLATES = {
  starter: {
    id: 'starter',
    label: { zh: '自由画布', en: 'Free Canvas' },
    description: { zh: '空白锚点画布与居中按钮，适合自由拖拽起点', en: 'Centered button on an AnchorBox canvas for freeform layout' },
    document: {
      schemaVersion: 1,
      root: {
        id: 'root',
        type: 'AnchorBox',
        props: { minHeight: 540, padding: 16 },
        children: [
          {
            id: 'button_1',
            type: 'Button',
            props: {
              text: 'Button',
              fluentStyle: 'Accent',
              fluentSize: 'StandardSize',
              enabled: true,
              anchorPosition: 'Center',
              anchorMargin: 16,
              anchorOffsetX: 0,
              anchorOffsetY: 0,
            },
          },
        ],
      },
    },
  },
  'device-monitor': {
    id: 'device-monitor',
    label: { zh: '工业上位机监控', en: 'Device Telemetry Monitor' },
    description: { zh: '暗青监控台 · 网关状态、双波形图与 DataGrid 设备表', en: 'Dark cyan telemetry console with KPIs, dual charts, and DataGrid' },
    document: {
      schemaVersion: 1,
      design: { theme: 'dark', accentColor: '#00B7C3' },
      root: {
        id: 'root',
        type: 'VBox',
        props: { spacing: 12, padding: 18 },
        children: [
          {
            id: 'dm_hdr',
            type: 'HBox',
            props: { spacing: 12, padding: 0, align: 'Center' },
            children: [
              { id: 'dm_title', type: 'Label', props: { text: 'Device telemetry', typography: 'Title', colorRole: 'Default', wordWrap: true } },
              { id: 'dm_badge', type: 'InfoBadge', props: { value: 8, status: 'Success', displayMode: 'Value' } },
              { id: 'dm_rack', type: 'ComboBox', props: { items: ['All Nodes', 'Rack A · Edge', 'Rack B · PLC'], currentIndex: 0, enabled: true } },
              { id: 'dm_capture', type: 'Button', props: { text: 'Start Capture', fluentStyle: 'Accent', fluentSize: 'StandardSize', enabled: true } },
            ],
          },
          { id: 'dm_info', type: 'InfoBar', props: { title: 'Gateway Online', message: '8 edge controllers streaming at 250 Hz · Zero packet loss', severity: 'Success', isClosable: false } },
          {
            id: 'dm_kpis',
            type: 'Grid',
            props: { columns: 3, spacing: 12, padding: 0 },
            children: [
              {
                id: 'dm_kpi_bus',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 8, padding: 14 },
                children: [
                  { id: 'dm_bus_lbl', type: 'Label', props: { text: 'Bus Utilization', typography: 'BodyStrong', colorRole: 'Secondary', wordWrap: true } },
                  { id: 'dm_bus_bar', type: 'ProgressBar', props: { minimum: 0, maximum: 100, value: 62 } },
                ],
              },
              {
                id: 'dm_kpi_rate',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 8, padding: 14 },
                children: [
                  { id: 'dm_rate_lbl', type: 'Label', props: { text: 'Sampling Rate (Hz)', typography: 'BodyStrong', colorRole: 'Secondary', wordWrap: true } },
                  { id: 'dm_rate_num', type: 'NumberBox', props: { minimum: 10, maximum: 1000, value: 250, enabled: true } },
                ],
              },
              {
                id: 'dm_kpi_guard',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 8, padding: 14 },
                children: [
                  { id: 'dm_guard_lbl', type: 'Label', props: { text: 'Auto-Threshold Guard', typography: 'BodyStrong', colorRole: 'Secondary', wordWrap: true } },
                  { id: 'dm_guard_sw', type: 'ToggleSwitch', props: { isOn: true, onContent: 'Armed', offContent: 'Manual', enabled: true } },
                ],
              },
            ],
          },
          {
            id: 'dm_charts',
            type: 'Grid',
            props: { columns: 2, spacing: 14, padding: 0 },
            children: [
              { id: 'dm_latency', type: 'LineChart', props: { title: 'Bus Latency (ms)', seriesName: 'P95', values: [14, 18, 16, 23, 19, 17, 21], minHeight: 200 } },
              { id: 'dm_throughput', type: 'AreaChart', props: { title: 'Frame Throughput (k/s)', seriesName: 'RX', values: [42, 48, 51, 47, 56, 61, 59], minHeight: 200 } },
            ],
          },
          {
            id: 'dm_grid',
            type: 'DataGrid',
            props: {
              headers: ['Device', 'Bus', 'Latency', 'Status'],
              modelData: [
                ['plc-edge-01', 'CAN-0', '14 ms', 'Online'],
                ['daq-rack-04', 'RS485', '21 ms', 'Healthy'],
                ['motor-ctl-09', 'EtherCAT', '18 ms', 'Healthy'],
                ['sensor-hub-2', 'Modbus', '39 ms', 'Warning'],
              ],
              minHeight: 190,
            },
          },
        ],
      },
    },
  },
  'ai-workbench': {
    id: 'ai-workbench',
    label: { zh: '本地 AI 工作台', en: 'Local AI Workbench' },
    description: { zh: '暗紫模型台 · 参数调控、显存进度环、Prompt 与代码块', en: 'Dark violet LLM console with tuning controls, VRAM ring, and CodeBlock' },
    document: {
      schemaVersion: 1,
      design: { theme: 'dark', accentColor: '#8764B8' },
      root: {
        id: 'root',
        type: 'VBox',
        props: { spacing: 12, padding: 18 },
        children: [
          {
            id: 'aiw_hdr',
            type: 'HBox',
            props: { spacing: 12, padding: 0, align: 'Center' },
            children: [
              { id: 'aiw_avatar', type: 'Avatar', props: { name: 'Local LLM', avatarSize: 'Medium', presence: 'Available' } },
              { id: 'aiw_title', type: 'Label', props: { text: 'Local Inference Studio', typography: 'Title', colorRole: 'Default', wordWrap: true } },
              { id: 'aiw_model', type: 'ComboBox', props: { items: ['qwen2.5-coder:14b', 'deepseek-r1:14b', 'llama3.3:8b'], currentIndex: 0, enabled: true } },
              { id: 'aiw_stream', type: 'ToggleSwitch', props: { isOn: true, onContent: 'Stream', offContent: 'Batch', enabled: true } },
            ],
          },
          {
            id: 'aiw_top',
            type: 'Grid',
            props: { columns: 2, spacing: 14, padding: 0 },
            children: [
              {
                id: 'aiw_params',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 10, padding: 14 },
                children: [
                  {
                    id: 'aiw_fld_temp',
                    type: 'Field',
                    props: { labelText: 'Temperature', helperText: 'Sampling randomness (x0.01)', required: false, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
                    children: [{ id: 'aiw_temp', type: 'Slider', props: { minimum: 0, maximum: 100, value: 30, enabled: true } }],
                  },
                  {
                    id: 'aiw_fld_tok',
                    type: 'Field',
                    props: { labelText: 'Max Tokens', helperText: 'Response length limit', required: false, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
                    children: [{ id: 'aiw_tokens', type: 'NumberBox', props: { minimum: 256, maximum: 8192, value: 2048, enabled: true } }],
                  },
                ],
              },
              {
                id: 'aiw_vram',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 10, padding: 14 },
                children: [
                  { id: 'aiw_vram_lbl', type: 'Label', props: { text: 'VRAM Budget · 9.2 / 12.0 GB', typography: 'BodyStrong', colorRole: 'Secondary', wordWrap: true } },
                  { id: 'aiw_vram_ring', type: 'ProgressRing', props: { minimum: 0, maximum: 100, value: 74 } },
                  { id: 'aiw_pin_chk', type: 'CheckBox', props: { text: 'Keep model pinned in GPU memory', checked: true, enabled: true } },
                ],
              },
            ],
          },
          {
            id: 'aiw_code',
            type: 'CodeBlock',
            props: {
              headerText: 'Generated C++17 Snippet',
              language: 'cpp',
              code: 'auto* chart = new fluent::charts::LineChart(parent);\nchart->setTitle(QStringLiteral("Latency (ms)"));',
              expanded: true,
            },
          },
          {
            id: 'aiw_prompt_card',
            type: 'Card',
            props: { appearance: 'Layer', borderVisible: true, spacing: 10, padding: 14 },
            children: [
              { id: 'aiw_prompt', type: 'TextEdit', props: { plainText: '', placeholderText: 'Ask the local model to build or refactor a Fluent-Qt screen...', minVisibleLines: 3, enabled: true } },
              {
                id: 'aiw_actions',
                type: 'HBox',
                props: { spacing: 10, padding: 0, align: 'Start' },
                children: [
                  { id: 'aiw_run', type: 'Button', props: { text: 'Run Inference', fluentStyle: 'Accent', fluentSize: 'StandardSize', enabled: true } },
                  { id: 'aiw_clear', type: 'Button', props: { text: 'Clear Session', fluentStyle: 'Standard', fluentSize: 'StandardSize', enabled: true } },
                ],
              },
            ],
          },
        ],
      },
    },
  },
  'serial-console': {
    id: 'serial-console',
    label: { zh: '串口调试助手', en: 'Serial Instrument Console' },
    description: { zh: '硬件连接工具栏、实时通道波形与收发帧日志', en: 'Serial port bar, live voltage waveform, and TX/RX frame log' },
    document: {
      schemaVersion: 1,
      design: { theme: 'light', accentColor: '#0067C0' },
      root: {
        id: 'root',
        type: 'VBox',
        props: { spacing: 12, padding: 18 },
        children: [
          {
            id: 'sc_bar',
            type: 'HBox',
            props: { spacing: 10, padding: 0, align: 'Center' },
            children: [
              { id: 'sc_port', type: 'ComboBox', props: { items: ['/dev/ttyUSB0', 'COM3', 'COM5'], currentIndex: 0, enabled: true } },
              { id: 'sc_baud', type: 'ComboBox', props: { items: ['9600', '115200', '921600'], currentIndex: 1, enabled: true } },
              { id: 'sc_hex', type: 'ToggleSwitch', props: { isOn: false, onContent: 'HEX', offContent: 'ASCII', enabled: true } },
              { id: 'sc_connect', type: 'Button', props: { text: 'Connect Port', fluentStyle: 'Accent', fluentSize: 'StandardSize', enabled: true } },
            ],
          },
          {
            id: 'sc_main',
            type: 'Grid',
            props: { columns: 2, spacing: 14, padding: 0 },
            children: [
              { id: 'sc_wave', type: 'LineChart', props: { title: 'Channel A Voltage (mV)', seriesName: 'CH1', values: [3290, 3304, 3298, 3312, 3305, 3301, 3308], minHeight: 200 } },
              {
                id: 'sc_tx_card',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 10, padding: 14 },
                children: [
                  {
                    id: 'sc_fld_cmd',
                    type: 'Field',
                    props: { labelText: 'Command Frame', helperText: 'AT or Modbus RTU frame payload', required: false, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
                    children: [{ id: 'sc_cmd_edit', type: 'LineEdit', props: { text: 'AT+STAT?', placeholderText: 'Enter ASCII or HEX payload...', enabled: true } }],
                  },
                  { id: 'sc_crlf', type: 'CheckBox', props: { text: 'Append CR+LF', checked: true, enabled: true } },
                  {
                    id: 'sc_tx_btns',
                    type: 'HBox',
                    props: { spacing: 10, padding: 0, align: 'Start' },
                    children: [
                      { id: 'sc_send', type: 'Button', props: { text: 'Send Frame', fluentStyle: 'Accent', fluentSize: 'StandardSize', enabled: true } },
                      { id: 'sc_clear', type: 'Button', props: { text: 'Clear Log', fluentStyle: 'Standard', fluentSize: 'StandardSize', enabled: true } },
                    ],
                  },
                ],
              },
            ],
          },
          {
            id: 'sc_log',
            type: 'ListView',
            props: {
              items: [
                '[14:02:01.104] TX > AT+STAT?',
                '[14:02:01.119] RX < OK VDD=3.305V TEMP=34.2C',
                '[14:02:02.104] TX > AT+READ=CH1',
                '[14:02:02.121] RX < CH1=3308mV CRC=9F',
              ],
              minHeight: 156,
            },
          },
          { id: 'sc_rx_bar', type: 'ProgressBar', props: { minimum: 0, maximum: 100, value: 28 } },
        ],
      },
    },
  },
  settings: {
    id: 'settings',
    label: { zh: '系统设置页', en: 'App Settings' },
    description: { zh: '经典表单设置布局、双列控件网格与开关操作栏', en: 'Two-column settings grid, switches, expander, and action bar' },
    document: {
      schemaVersion: 1,
      root: {
        id: 'root',
        type: 'VBox',
        props: { spacing: 14, padding: 20 },
        children: [
          { id: 'crumb_1', type: 'Breadcrumb', props: { items: ['Home', 'Settings', 'Appearance'] } },
          { id: 'title_1', type: 'Label', props: { text: 'Workspace Preferences', typography: 'Title', colorRole: 'Default', wordWrap: true } },
          { id: 'info_1', type: 'InfoBar', props: { title: 'Fluent-Qt Live Canvas', message: 'Every widget here is rendered by real C++ Qt Widgets.', severity: 'Informational', isClosable: false } },
          {
            id: 'card_1',
            type: 'Card',
            props: { appearance: 'Layer', borderVisible: true, spacing: 12, padding: 16 },
            children: [
              {
                id: 'grid_1',
                type: 'Grid',
                props: { columns: 2, spacing: 14, padding: 0 },
                children: [
                  {
                    id: 'field_theme',
                    type: 'Field',
                    props: { labelText: 'Default Density', helperText: 'Choose control sizing preset', required: false, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
                    children: [{ id: 'combo_density', type: 'ComboBox', props: { items: ['Compact', 'Standard', 'Touch Friendly'], currentIndex: 1, enabled: true } }],
                  },
                  {
                    id: 'field_port',
                    type: 'Field',
                    props: { labelText: 'Render Scale (%)', helperText: 'Adjust backing-store scale factor', required: false, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
                    children: [{ id: 'slider_scale', type: 'Slider', props: { minimum: 50, maximum: 200, value: 100, enabled: true } }],
                  },
                ],
              },
              {
                id: 'row_switch',
                type: 'HBox',
                props: { spacing: 12, padding: 0, align: 'Center' },
                children: [
                  { id: 'lbl_motion', type: 'Label', props: { text: 'Enable smooth hardware motion', typography: 'BodyStrong', colorRole: 'Default', wordWrap: true } },
                  { id: 'switch_motion', type: 'ToggleSwitch', props: { isOn: true, onContent: 'Enabled', offContent: 'Reduced', enabled: true } },
                ],
              },
            ],
          },
          {
            id: 'exp_1',
            type: 'Expander',
            props: { headerText: 'Diagnostic & Sync', expanded: true },
            children: [
              { id: 'chk_diag', type: 'CheckBox', props: { text: 'Collect anonymous layout performance metrics', checked: true, enabled: true } },
              { id: 'prog_sync', type: 'ProgressBar', props: { minimum: 0, maximum: 100, value: 72 } },
            ],
          },
          {
            id: 'row_actions',
            type: 'HBox',
            props: { spacing: 10, padding: 0, align: 'Start' },
            children: [
              { id: 'btn_apply', type: 'Button', props: { text: 'Apply Settings', fluentStyle: 'Accent', fluentSize: 'StandardSize', enabled: true } },
              { id: 'btn_reset', type: 'Button', props: { text: 'Reset Defaults', fluentStyle: 'Standard', fluentSize: 'StandardSize', enabled: true } },
            ],
          },
        ],
      },
    },
  },
  'account-form': {
    id: 'account-form',
    label: { zh: '注册表单向导', en: 'Onboarding Form' },
    description: { zh: '分步条引导、必填校验框与提交确认页', en: 'Multi-step onboarding form with Stepper and required fields' },
    document: {
      schemaVersion: 1,
      root: {
        id: 'root',
        type: 'VBox',
        props: { spacing: 14, padding: 20 },
        children: [
          { id: 'title_form', type: 'Label', props: { text: 'Create Developer Account', typography: 'Title', colorRole: 'Default', wordWrap: true } },
          { id: 'step_form', type: 'Stepper', props: { items: ['Credentials', 'Profile', 'Review'], currentIndex: 1 } },
          {
            id: 'card_form',
            type: 'Card',
            props: { appearance: 'Layer', borderVisible: true, spacing: 12, padding: 16 },
            children: [
              {
                id: 'fld_user',
                type: 'Field',
                props: { labelText: 'Display Name', helperText: 'Visible across projects', required: true, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
                children: [{ id: 'edt_user', type: 'LineEdit', props: { text: '', placeholderText: 'Ada Lovelace', enabled: true } }],
              },
              {
                id: 'fld_bio',
                type: 'Field',
                props: { labelText: 'Project Summary', helperText: 'Optional application context', required: false, labelPosition: 'Top', validationState: 'None', validationMessage: '' },
                children: [{ id: 'txt_bio', type: 'TextEdit', props: { plainText: '', placeholderText: 'Desktop workbench for telemetry...', minVisibleLines: 3, enabled: true } }],
              },
              { id: 'chk_agree', type: 'CheckBox', props: { text: 'Agree to MIT & third-party license terms', checked: true, enabled: true } },
            ],
          },
          {
            id: 'row_form_btn',
            type: 'HBox',
            props: { spacing: 10, padding: 0, align: 'Start' },
            children: [
              { id: 'btn_next', type: 'Button', props: { text: 'Create Workspace', fluentStyle: 'Accent', fluentSize: 'StandardSize', enabled: true } },
              { id: 'btn_cancel', type: 'HyperlinkButton', props: { text: 'Back to templates', enabled: true } },
            ],
          },
        ],
      },
    },
  },
  analytics: {
    id: 'analytics',
    label: { zh: '监控仪表盘', en: 'Analytics Dashboard' },
    description: { zh: '通用运维指标卡片、折线/柱状图与状态列表', en: 'KPI metrics, line and bar charts, and runtime event list' },
    document: {
      schemaVersion: 1,
      root: {
        id: 'root',
        type: 'VBox',
        props: { spacing: 14, padding: 20 },
        children: [
          {
            id: 'hdr_row',
            type: 'HBox',
            props: { spacing: 12, padding: 0, align: 'Center' },
            children: [
              { id: 'av_owner', type: 'Avatar', props: { name: 'Fluent Ops', avatarSize: 'Large', presence: 'Available' } },
              { id: 'lbl_dash', type: 'Label', props: { text: 'Production Runtime Overview', typography: 'Title', colorRole: 'Default', wordWrap: true } },
              { id: 'badge_live', type: 'InfoBadge', props: { value: 12, status: 'Success', displayMode: 'Value' } },
            ],
          },
          {
            id: 'kpi_grid',
            type: 'Grid',
            props: { columns: 2, spacing: 14, padding: 0 },
            children: [
              {
                id: 'kpi_card_1',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 8, padding: 14 },
                children: [
                  { id: 'kpi_lbl_1', type: 'Label', props: { text: 'Frame Budget Utilization', typography: 'BodyStrong', colorRole: 'Secondary', wordWrap: true } },
                  { id: 'kpi_ring', type: 'ProgressRing', props: { minimum: 0, maximum: 100, value: 38 } },
                ],
              },
              {
                id: 'kpi_card_2',
                type: 'Card',
                props: { appearance: 'Layer', borderVisible: true, spacing: 8, padding: 14 },
                children: [
                  { id: 'kpi_lbl_2', type: 'Label', props: { text: 'User Satisfaction Score', typography: 'BodyStrong', colorRole: 'Secondary', wordWrap: true } },
                  { id: 'kpi_rate', type: 'RatingControl', props: { maxRating: 5, value: 4.5, enabled: true } },
                ],
              },
            ],
          },
          {
            id: 'charts_grid',
            type: 'Grid',
            props: { columns: 2, spacing: 14, padding: 0 },
            children: [
              { id: 'chart_line', type: 'LineChart', props: { title: 'Latency (ms)', seriesName: 'P95', values: [18, 22, 19, 31, 26, 21], minHeight: 200 } },
              { id: 'chart_bar', type: 'BarChart', props: { title: 'Daily Builds', seriesName: 'CI Jobs', values: [42, 55, 48, 71, 86, 94], minHeight: 200 } },
            ],
          },
          { id: 'list_events', type: 'ListView', props: { items: ['Build queued for the main branch', 'Build completed', 'Latency report refreshed'], minHeight: 132 } },
        ],
      },
    },
  },
  blank: {
    id: 'blank',
    label: { zh: '空白画布', en: 'Blank Page' },
    description: { zh: '空无一物的 AnchorBox 画布，从零搭建布局', en: 'Empty AnchorBox canvas ready to compose from scratch' },
    document: {
      schemaVersion: 1,
      root: {
        id: 'root',
        type: 'AnchorBox',
        props: { minHeight: 540, padding: 16 },
        children: [],
      },
    },
  },
};

export function cloneDoc(doc) {
  return JSON.parse(JSON.stringify(doc));
}

export function collectIds(node, set = new Set()) {
  if (!node || typeof node !== 'object') return set;
  if (node.id) set.add(node.id);
  for (const child of node.children || []) collectIds(child, set);
  return set;
}

export function createNode(type, doc = null) {
  const meta = STUDIO_CATALOG[type];
  if (!meta) throw new Error(`Unsupported studio component type: ${type}`);
  const used = doc?.root ? collectIds(doc.root) : new Set();
  const slug = type.replace(/([a-z0-9])([A-Z])/g, '$1_$2').toLowerCase();
  let seq = 1;
  while (used.has(`${slug}_${seq}`)) seq++;
  const node = {
    id: `${slug}_${seq}`,
    type,
    props: structuredClone(meta.defaultProps || {}),
  };
  if (meta.container) node.children = [];
  return node;
}

export function findNode(node, id) {
  if (!node || !id) return null;
  if (node.id === id) return node;
  for (const child of node.children || []) {
    const match = findNode(child, id);
    if (match) return match;
  }
  return null;
}

export function findParent(node, targetId, parent = null) {
  if (!node || !targetId) return null;
  if (node.id === targetId) return { node, parent, index: parent ? parent.children.indexOf(node) : -1 };
  for (const child of node.children || []) {
    const match = findParent(child, targetId, node);
    if (match) return match;
  }
  return null;
}

export function countNodes(node) {
  if (!node || typeof node !== 'object') return 0;
  let total = 1;
  for (const child of node.children || []) total += countNodes(child);
  return total;
}

export function subtreeHeight(node) {
  if (!node || !(node.children || []).length) return 1;
  let deepest = 0;
  for (const child of node.children) {
    deepest = Math.max(deepest, subtreeHeight(child));
  }
  return 1 + deepest;
}

export function nodeDepth(root, targetId, depth = 1) {
  if (!root) return -1;
  if (root.id === targetId) return depth;
  for (const child of root.children || []) {
    const found = nodeDepth(child, targetId, depth + 1);
    if (found > 0) return found;
  }
  return -1;
}

export function canAcceptChild(parentNode, deltaCount = 1) {
  if (!parentNode) return false;
  const meta = STUDIO_CATALOG[parentNode.type];
  if (!meta || !meta.container) return false;
  if (meta.maxChildren === null) return true;
  const current = (parentNode.children || []).length;
  return current + deltaCount <= meta.maxChildren;
}

const MAX_DOCUMENT_BYTES = 128 * 1024;
const safeKey = key => /^[A-Za-z_][A-Za-z_0-9]*$/.test(key) && !Object.hasOwn(Object.prototype, key)
  && key !== 'prototype';
const record = value => value !== null && typeof value === 'object' && !Array.isArray(value);
const validText = value => typeof value === 'string' && !/[\u0000-\u0008\u000b\u000c\u000e-\u001f]/.test(value);

const VALID_DESIGN_THEMES = new Set(['light', 'dark']);
const HEX_COLOR_RE = /^#[0-9a-fA-F]{6}$/;
function validProperty(meta, key, value) {
  if (!safeKey(key)) return false;
  const field = meta.propSchema.find(f => f.key === key) || ANCHOR_CHILD_SCHEMA.find(f => f.key === key);
  const extra = playgroundFields[meta.type]?.[key];
  const kind = field?.kind || extra?.type || typeof meta.defaultProps[key];
  const options = field?.options || extra?.options;
  if (value === null) return Boolean(extra?.nullable || key === 'cornerRadius');
  if (meta.type === 'ImageViewer' && key === 'svg') {
    return value === '' || isSafeStudioSvg(value);
  }
  if (meta.type === 'ImageViewer' && key === 'imageUrl') {
    return validText(value) && value.length <= 512 && (value === '' || isStudioPhotoUrl(value));
  }
  switch (kind) {
    case 'number': return Number.isFinite(value);
    case 'boolean': return typeof value === 'boolean';
    case 'select': case 'enum':
      if (key === 'icon' || key === 'glyph') {
        return typeof value === 'string' && value.length <= 80 && safeKey(value);
      }
      return typeof value === 'string' && (options ? options.includes(value) : safeKey(value));
    case 'numlist': return Array.isArray(value) && value.every(Number.isFinite);
    case 'multi-enum': return Array.isArray(value) && value.every(v => options?.includes(v));
    case 'list': case 'string-list': return Array.isArray(value) && value.every(validText);
    case 'table': return Array.isArray(value) && value.every(row => Array.isArray(row)
      && row.every(v => v === null || validText(v) || Number.isFinite(v) || typeof v === 'boolean'));
    case 'text': case 'textarea': case 'string': case 'color': case 'date': case 'time': case 'datetime':
      return validText(value);
    default: return false;
  }
}

function requireValidDocument(doc) {
  const check = validateDocument(doc);
  if (!check.ok) throw new TypeError(check.error);
}

export function validateDocument(doc, { allowMatrixDraft = false } = {}) {
  if (!doc || typeof doc !== 'object' || !doc.root || typeof doc.root !== 'object') {
    return { ok: false, error: 'Document must contain a root container object.' };
  }
  if (doc.schemaVersion !== undefined && doc.schemaVersion !== STUDIO_SCHEMA_VERSION) {
    return { ok: false, error: `Unsupported schemaVersion: ${doc.schemaVersion}` };
  }
  if (doc.design !== undefined) {
    if (!record(doc.design)) {
      return { ok: false, error: 'Document design must be an object.' };
    }
    for (const [dk, dv] of Object.entries(doc.design)) {
      if (!['theme', 'accentColor'].includes(dk)) {
        return { ok: false, error: `Unsupported design property: ${dk}` };
      }
      if (dk === 'theme' && (typeof dv !== 'string' || !VALID_DESIGN_THEMES.has(dv))) {
        return { ok: false, error: 'Document design.theme must be "light" or "dark".' };
      }
      if (dk === 'accentColor' && (typeof dv !== 'string' || !HEX_COLOR_RE.test(dv))) {
        return { ok: false, error: 'Document design.accentColor must be a #RRGGBB hex color.' };
      }
    }
  }
  const seen = new Set();
  let count = 0;

  function walk(node, depth) {
    if (!node || typeof node !== 'object') return 'Node must be an object.';
    if (depth > MAX_DEPTH) return `Maximum nesting depth (${MAX_DEPTH}) exceeded.`;
    count++;
    if (count > MAX_NODES) return `Maximum node count (${MAX_NODES}) exceeded.`;
    if (typeof node.id !== 'string' || node.id.length > 128 || !safeKey(node.id)) return 'Every node requires a string id.';
    if (seen.has(node.id)) return `Duplicate node id: ${node.id}`;
    seen.add(node.id);
    const meta = typeof node.type === 'string' && Object.hasOwn(STUDIO_CATALOG, node.type) && STUDIO_CATALOG[node.type];
    if (!meta) return `Unsupported component type: ${node.type}`;
    if (node.props !== undefined && (!record(node.props)
        || !Object.entries(node.props).every(([k, v]) => validProperty(meta, k, v)))) {
      return `Invalid properties for ${node.type}.`;
    }
    const children = node.children ?? [];
    if (!Array.isArray(children)) return `Node ${node.id} children must be an array.`;
    if (!meta.container && children.length > 0) return `${node.type} cannot contain child nodes.`;
    if (meta.maxChildren !== null && children.length > meta.maxChildren) {
      return `${node.type} accepts at most ${meta.maxChildren} child.`;
    }
    for (const child of children) {
      const err = walk(child, depth + 1);
      if (err) return err;
    }
    return null;
  }

  const error = walk(doc.root, 1);
  if (error) return { ok: false, error };
  const matrixIssue = !allowMatrixDraft && findHeatMapIssue(doc.root);
  if (matrixIssue) return { ok: false, error: matrixIssue.nodeId + ': ' + matrixIssueText(matrixIssue), matrixIssue };
  return { ok: true, count };
}

export function findHeatMapIssue(node) {
  if (node.type === 'HeatMapChart') {
    const result = parseHeatMapRows(node.props?.matrixRows);
    return result.issue ? { ...result.issue, nodeId: node.id } : null;
  }
  for (const child of node.children || []) {
    const issue = findHeatMapIssue(child);
    if (issue) return issue;
  }
  return null;
}

export function insertNode(doc, parentId, index, newNode) {
  const next = cloneDoc(doc);
  const parent = findNode(next.root, parentId);
  if (!parent) return { ok: false, error: 'Target container not found.' };
  if (!canAcceptChild(parent, 1)) return { ok: false, error: `${parent.type} cannot accept another child.` };
  const addedCount = countNodes(newNode);
  if (countNodes(next.root) + addedCount > MAX_NODES) {
    return { ok: false, error: `Maximum ${MAX_NODES} nodes reached.` };
  }
  const depthOfParent = nodeDepth(next.root, parentId);
  if (depthOfParent + subtreeHeight(newNode) > MAX_DEPTH) {
    return { ok: false, error: `Maximum depth (${MAX_DEPTH}) exceeded.` };
  }
  parent.children = parent.children || [];
  const clamped = Math.max(0, Math.min(parent.children.length, index ?? parent.children.length));
  parent.children.splice(clamped, 0, newNode);
  const check = validateDocument(next, { allowMatrixDraft: true });
  if (!check.ok) return check;
  return { ok: true, document: next, nodeId: newNode.id };
}

export function moveNode(doc, nodeId, targetParentId, targetIndex) {
  if (!nodeId || nodeId === doc.root?.id) return { ok: false, error: 'Cannot move the root container.' };
  const next = cloneDoc(doc);
  const found = findParent(next.root, nodeId);
  if (!found || !found.parent) return { ok: false, error: 'Source node not found.' };
  if (nodeId === targetParentId || findNode(found.node, targetParentId)) {
    return { ok: false, error: 'Cannot move a container inside itself.' };
  }
  const targetParent = findNode(next.root, targetParentId);
  if (!targetParent) return { ok: false, error: 'Target container not found.' };

  const sameParent = found.parent.id === targetParentId;
  if (!sameParent && !canAcceptChild(targetParent, 1)) {
    return { ok: false, error: `${targetParent.type} cannot accept another child.` };
  }
  const depthTarget = nodeDepth(next.root, targetParentId);
  if (depthTarget + subtreeHeight(found.node) > MAX_DEPTH) {
    return { ok: false, error: `Maximum depth (${MAX_DEPTH}) exceeded.` };
  }

  found.parent.children.splice(found.index, 1);
  targetParent.children = targetParent.children || [];
  let insertAt = targetIndex ?? targetParent.children.length;
  if (sameParent && found.index < insertAt) insertAt--;
  insertAt = Math.max(0, Math.min(targetParent.children.length, insertAt));
  targetParent.children.splice(insertAt, 0, found.node);
  return { ok: true, document: next, nodeId };
}

export function removeNode(doc, nodeId) {
  if (!nodeId || nodeId === doc.root?.id) return { ok: false, error: 'Cannot delete the root container.' };
  const next = cloneDoc(doc);
  const found = findParent(next.root, nodeId);
  if (!found || !found.parent) return { ok: false, error: 'Node not found.' };
  found.parent.children.splice(found.index, 1);
  const siblings = found.parent.children;
  const fallback = siblings[Math.min(found.index, siblings.length - 1)]?.id || found.parent.id;
  return { ok: true, document: next, nextSelectedId: fallback };
}

export function duplicateNode(doc, nodeId) {
  if (!nodeId || nodeId === doc.root?.id) return { ok: false, error: 'Cannot duplicate root container.' };
  const found = findParent(doc.root, nodeId);
  if (!found || !found.parent) return { ok: false, error: 'Node not found.' };
  const used = collectIds(doc.root);
  function reid(src) {
    const slug = src.type.replace(/([a-z0-9])([A-Z])/g, '$1_$2').toLowerCase();
    let seq = 1;
    while (used.has(`${slug}_${seq}`)) seq++;
    const freshId = `${slug}_${seq}`;
    used.add(freshId);
    const copy = { id: freshId, type: src.type, props: structuredClone(src.props || {}) };
    if (src.children) copy.children = src.children.map(reid);
    return copy;
  }
  const clone = reid(found.node);
  if (found.parent.type === 'AnchorBox') {
    const pos = clone.props.anchorPosition || 'TopLeft';
    if (!['Fill', 'TopBar', 'BottomBar', 'LeftDock', 'RightDock'].includes(pos)) {
      if (!clone.props.anchorPosition) clone.props.anchorPosition = pos;
      if (clone.props.anchorMargin === undefined) {
        clone.props.anchorMargin = found.parent.props?.padding ?? 12;
      }
      const baseOy = found.node.props?.anchorOffsetY
        ?? (!found.node.props?.anchorPosition && pos === 'TopLeft' ? found.index * 44 : 0);
      clone.props.anchorOffsetX = clampNum((clone.props.anchorOffsetX ?? 0) + 24, -1200, 1200);
      clone.props.anchorOffsetY = clampNum(baseOy + 24, -1200, 1200);
    }
  }
  return insertNode(doc, found.parent.id, found.index + 1, clone);
}

export function checkboxState(props) {
  return props.checkState ?? (props.checked ? 'Checked' : 'Unchecked');
}

function applyNodePropPatch(target, patch) {
  const meta = STUDIO_CATALOG[target.type];
  const changes = { ...patch };
  for (const [key, val] of Object.entries(changes)) {
    if (!safeKey(key) || (val !== undefined && !validProperty(meta, key, val))) {
      return { ok: false, error: `Invalid ${target.type} property: ${key}` };
    }
  }
  if (target.type === 'CheckBox') {
    if (changes.checkState !== undefined) {
      changes.checked = changes.checkState === 'Checked';
      if (changes.checkState === 'PartiallyChecked') changes.tristate = true;
    } else if (typeof changes.checked === 'boolean') {
      changes.checkState = changes.checked ? 'Checked' : 'Unchecked';
    } else if (changes.tristate === false && target.props?.checkState === 'PartiallyChecked') {
      changes.checkState = 'Unchecked';
      changes.checked = false;
    }
  }
  const props = target.props ||= {};
  for (const [key, val] of Object.entries(changes)) {
    if (val === undefined) delete props[key];
    else props[key] = val;
  }
  return { ok: true, patch: changes };
}

export function updateNodeProps(doc, nodeId, patch) {
  const next = cloneDoc(doc);
  const target = findNode(next.root, nodeId);
  if (!target) return { ok: false, error: 'Node not found.' };
  const result = applyNodePropPatch(target, patch);
  return result.ok ? { ...result, document: next } : result;
}

export function resetNodeProps(doc, nodeId, preserveKeys = []) {
  const next = cloneDoc(doc);
  const target = findNode(next.root, nodeId);
  if (!target) return { ok: false, error: 'Node not found.' };
  const meta = STUDIO_CATALOG[target.type];
  const restored = cloneDoc(meta?.defaultProps || {});
  const prev = target.props || {};
  for (const key of preserveKeys) {
    if (Object.prototype.hasOwnProperty.call(prev, key)) restored[key] = prev[key];
  }
  target.props = restored;
  return { ok: true, document: next };
}

function topLevelSelectedIds(root, nodeIds) {
  const raw = new Set((nodeIds || []).filter((id) => id && id !== root?.id && findNode(root, id)));
  return [...raw].filter((id) => {
    let cur = findParent(root, id)?.parent;
    while (cur) {
      if (raw.has(cur.id)) return false;
      cur = findParent(root, cur.id)?.parent;
    }
    return true;
  });
}

function batchNumberBounds(node, key, field, props = node.props || {}) {
  const meta = STUDIO_CATALOG[node.type];
  const spec = meta.propSchema.find(f => f.key === key);
  const numeric = playgroundFields[node.type]?.[key];
  const setting = id => props[id] ?? meta.defaultProps[id];
  let min = Math.max(spec?.min ?? -Infinity, numeric?.minimum ?? -Infinity, field?.minimum ?? field?.min ?? -Infinity);
  let max = Math.min(spec?.max ?? Infinity, numeric?.maximum ?? Infinity, field?.maximum ?? field?.max ?? Infinity);
  if (key === 'value' || key === 'lowerValue' || key === 'upperValue') {
    // A document can configure a larger range than the Gallery playground's example.
    min = Math.max(spec?.min ?? -Infinity, setting('minimum') ?? min);
    max = Math.min(spec?.max ?? Infinity, setting('maximum') ?? setting('maxRating') ?? max);
  }
  if (node.type === 'RangeSlider') {
    if (key === 'lowerValue') max = Math.min(max, setting('upperValue') - 1);
    if (key === 'upperValue') min = Math.max(min, setting('lowerValue') + 1);
  }
  const step = numeric?.step ?? field?.step ?? spec?.step ?? 1;
  const integer = numeric?.integer ?? field?.integer ?? (Number.isInteger(step) && step >= 1);
  return { min, max, integer, step };
}

export function collectSharedProperties(doc, nodeIds, extraSchemas = {}) {
  const uniqueIds = [];
  const seen = new Set();
  for (const id of nodeIds || []) {
    if (!id || id === doc?.root?.id || seen.has(id)) continue;
    const node = findNode(doc?.root, id);
    if (!node) continue;
    seen.add(id);
    uniqueIds.push(id);
  }
  const nodes = uniqueIds.map((id) => findNode(doc.root, id)).filter(Boolean);
  if (!nodes.length) {
    return { nodeIds: [], nodes: [], commonType: null, allInAnchorBox: false, sharedKeys: [], fields: [], values: {}, mixedKeys: [] };
  }

  const commonType = nodes.every((n) => n.type === nodes[0].type) ? nodes[0].type : null;
  const infos = nodes.map((n) => findParent(doc.root, n.id));
  const allInAnchorBox = infos.every((i) => i?.parent?.type === 'AnchorBox');
  const anchorPadding = infos[0]?.parent?.props?.padding ?? 12;

  const fieldListForNode = (node) => {
    const meta = STUDIO_CATALOG[node.type];
    const schema = extraSchemas?.[node.type];
    const out = [];
    const seenKeys = new Set();
    if (Array.isArray(schema?.properties)) {
      for (const f of schema.properties) {
        if (!f?.id || seenKeys.has(f.id)) continue;
        seenKeys.add(f.id);
        out.push({ id: f.id, field: { ...f, source: 'playground' } });
      }
    }
    for (const sf of meta?.propSchema || []) {
      if (!sf?.key || seenKeys.has(sf.key)) continue;
      seenKeys.add(sf.key);
      out.push({ id: sf.key, field: sf });
    }
    if (allInAnchorBox) {
      for (const af of ANCHOR_CHILD_SCHEMA) {
        if (seenKeys.has(af.key)) continue;
        seenKeys.add(af.key);
        out.push({
          id: af.key,
          field: {
            ...af,
            anchor: true,
            default: af.key === 'anchorMargin' ? anchorPadding : (af.key === 'anchorPosition' ? 'TopLeft' : 0),
          },
        });
      }
    }
    return out;
  };

  const lists = nodes.map(fieldListForNode);
  const firstFields = lists[0];
  const byId = lists.map(list => new Map(list.map(({ id, field }) => [id, field])));
  const compatKind = (f) => {
    const k = f.kind || f.type || 'text';
    return k === 'select' ? 'enum' : (k === 'list' ? 'string-list' : k);
  };
  const fields = [];
  for (const item of firstFields) {
    const peers = byId.map(map => map.get(item.id));
    if (peers.some(peer => !peer)) continue;
    const k0 = compatKind(peers[0]);
    if (!peers.every((p) => compatKind(p) === k0)) continue;
    if (k0 === 'enum' && peers[0].options && !peers.every((p) => JSON.stringify(p.options) === JSON.stringify(peers[0].options))) {
      continue;
    }
    if (k0 === 'number') {
      const bounds = nodes.map((node, i) => batchNumberBounds(node, item.id, peers[i]));
      const min = Math.max(...bounds.map(b => b.min));
      const max = Math.min(...bounds.map(b => b.max));
      if (min > max) continue;
      const field = { ...item.field };
      if (Number.isFinite(min)) field.minimum = field.min = min;
      if (Number.isFinite(max)) field.maximum = field.max = max;
      field.integer = bounds.some(b => b.integer);
      field.step = field.integer ? 1 : Math.max(...bounds.map(b => Number(b.step) || 0.05));
      fields.push({ id: item.id, field });
    } else {
      fields.push(item);
    }
  }

  const effVal = (node, id, fieldDef) => {
    if (node.type === 'CheckBox' && (id === 'checkState' || (id === 'checked' && node.props?.checkState))) {
      const state = checkboxState(node.props || {});
      return id === 'checkState' ? state : state === 'Checked';
    }
    if (node.props && Object.prototype.hasOwnProperty.call(node.props, id) && node.props[id] !== undefined) {
      return node.props[id];
    }
    const meta = STUDIO_CATALOG[node.type];
    if (meta?.defaultProps && Object.prototype.hasOwnProperty.call(meta.defaultProps, id)) {
      return meta.defaultProps[id];
    }
    if (fieldDef?.default !== undefined) return fieldDef.default;
    if (id === 'anchorPosition') return 'TopLeft';
    if (id === 'anchorMargin') return anchorPadding;
    if (id === 'anchorOffsetX' || id === 'anchorOffsetY') return 0;
    return undefined;
  };

  const values = {};
  const mixedKeys = [];
  for (const { id, field } of fields) {
    const firstVal = effVal(nodes[0], id, field);
    const same = nodes.slice(1).every((n) => JSON.stringify(effVal(n, id, field)) === JSON.stringify(firstVal));
    if (same) {
      values[id] = firstVal;
    } else {
      mixedKeys.push(id);
      values[id] = undefined;
    }
  }

  return {
    nodeIds: uniqueIds,
    nodes,
    commonType,
    allInAnchorBox,
    sharedKeys: fields.map((f) => f.id),
    fields: fields.map((f) => ({ id: f.id, ...f.field })),
    values,
    mixedKeys,
  };
}

export function updateMultipleNodesProps(doc, nodeIds, patch, schemas = {}) {
  const next = cloneDoc(doc);
  const updatedIds = [];
  const seen = new Set();
  for (const nodeId of nodeIds || []) {
    if (!nodeId || seen.has(nodeId)) continue;
    const target = findNode(next.root, nodeId);
    if (!target) return { ok: false, error: 'Node not found.' };
    seen.add(nodeId);
    const result = applyNodePropPatch(target, patch);
    if (!result.ok) return result;
    for (const [key, value] of Object.entries(result.patch)) {
      if (typeof value !== 'number') continue;
      const field = schemas[target.type]?.properties?.find(f => f.id === key);
      const { min, max, integer } = batchNumberBounds(target, key, field);
      if (value < min || value > max || (integer && !Number.isInteger(value))) {
        return { ok: false, error: `Value outside the range for ${target.type}.${key}.` };
      }
    }
    updatedIds.push(nodeId);
  }
  if (!updatedIds.length) return { ok: false, error: 'No target nodes specified.' };
  return { ok: true, document: next, updatedIds };
}

export function removeMultipleNodes(doc, nodeIds) {
  const topIds = topLevelSelectedIds(doc?.root, nodeIds);
  if (!topIds.length) return { ok: false, error: 'Cannot delete the root container.' };
  const next = cloneDoc(doc);
  let fallback = next.root.id;
  for (const id of topIds) {
    const found = findParent(next.root, id);
    if (!found || !found.parent) continue;
    found.parent.children.splice(found.index, 1);
    const siblings = found.parent.children;
    fallback = siblings[Math.min(found.index, siblings.length - 1)]?.id || found.parent.id;
  }
  return { ok: true, document: next, removedIds: topIds, nextSelectedId: fallback };
}

export function duplicateMultipleNodes(doc, nodeIds) {
  const topIds = topLevelSelectedIds(doc?.root, nodeIds);
  if (!topIds.length) return { ok: false, error: 'Cannot duplicate root container.' };
  const next = cloneDoc(doc);
  const used = collectIds(next.root);
  const reid = (src) => {
    const slug = src.type.replace(/([a-z0-9])([A-Z])/g, '$1_$2').toLowerCase();
    let seq = 1;
    while (used.has(`${slug}_${seq}`)) seq++;
    const freshId = `${slug}_${seq}`;
    used.add(freshId);
    const copy = { id: freshId, type: src.type, props: structuredClone(src.props || {}) };
    if (src.children) copy.children = src.children.map(reid);
    return copy;
  };
  const duplicatedIds = [];
  for (const id of topIds) {
    const found = findParent(next.root, id);
    if (!found || !found.parent) return { ok: false, error: 'Node not found.' };
    if (!canAcceptChild(found.parent, 1)) {
      return { ok: false, error: `${found.parent.type} cannot accept another child.` };
    }
    const clone = reid(found.node);
    if (countNodes(next.root) + countNodes(clone) > MAX_NODES) {
      return { ok: false, error: `Maximum ${MAX_NODES} nodes reached.` };
    }
    if (nodeDepth(next.root, found.parent.id) + subtreeHeight(clone) > MAX_DEPTH) {
      return { ok: false, error: `Maximum depth (${MAX_DEPTH}) exceeded.` };
    }
    if (found.parent.type === 'AnchorBox') {
      const pos = clone.props.anchorPosition || 'TopLeft';
      if (!['Fill', 'TopBar', 'BottomBar', 'LeftDock', 'RightDock'].includes(pos)) {
        if (!clone.props.anchorPosition) clone.props.anchorPosition = pos;
        if (clone.props.anchorMargin === undefined) {
          clone.props.anchorMargin = found.parent.props?.padding ?? 12;
        }
        const baseOy = found.node.props?.anchorOffsetY
          ?? (!found.node.props?.anchorPosition && pos === 'TopLeft' ? found.index * 44 : 0);
        clone.props.anchorOffsetX = clampNum((clone.props.anchorOffsetX ?? 0) + 24, -1200, 1200);
        clone.props.anchorOffsetY = clampNum(baseOy + 24, -1200, 1200);
      }
    }
    found.parent.children.splice(found.index + 1, 0, clone);
    duplicatedIds.push(clone.id);
  }
  const check = validateDocument(next, { allowMatrixDraft: true });
  if (!check.ok) return check;
  return { ok: true, document: next, duplicatedIds };
}

export function dateTimeOffsetSuffix(value) {
  return value.match(/T.*?(Z|[+-]\d{2}(?::?\d{2})?)$/i)?.[1] || '';
}

export function mapInteractionEventToProps(node, eventName, value) {
  if (!node || !eventName) return null;
  const toBool = (v) => (typeof v === 'string' ? (v !== 'false' && v !== '0' && v !== '') : Boolean(v));
  const toFiniteNum = (v) => {
    if (v === '' || v === null || v === undefined || typeof v === 'boolean') return null;
    const n = Number(v);
    return Number.isFinite(n) ? n : null;
  };
  const toFiniteInt = (v) => {
    const n = toFiniteNum(v);
    return n === null ? null : Math.trunc(n);
  };
  const type = node.type;
  if (type === 'ToggleSwitch' && eventName === 'toggled') {
    return { isOn: toBool(value) };
  }
  if (type === 'CheckBox' && eventName === 'toggled') {
    const on = toBool(value);
    return { checked: on, checkState: on ? 'Checked' : 'Unchecked' };
  }
  if (type === 'CheckBox' && eventName === 'checkStateChanged') {
    const key = String(value);
    if (!['Unchecked', 'PartiallyChecked', 'Checked'].includes(key)) return null;
    return { checked: key === 'Checked', checkState: key };
  }
  if ((type === 'RadioButton' || type === 'ToggleButton' || type === 'ToggleSplitButton' || type === 'Button')
      && eventName === 'toggled') {
    return { checked: toBool(value) };
  }
  if ((type === 'Slider' || type === 'NumberBox' || type === 'RatingControl') && eventName === 'valueChanged') {
    const num = toFiniteNum(value);
    return num === null ? null : { value: num };
  }
  if (type === 'RangeSlider' && eventName === 'valuesChanged') {
    const parts = String(value ?? '').split('..');
    if (parts.length !== 2) return null;
    const lo = toFiniteNum(parts[0]);
    const hi = toFiniteNum(parts[1]);
    return (lo !== null && hi !== null) ? { lowerValue: lo, upperValue: hi } : null;
  }
  if ((type === 'ComboBox' || type === 'FlipView') && eventName === 'currentIndexChanged') {
    const idx = toFiniteInt(value);
    return idx === null ? null : { currentIndex: idx };
  }
  if ((type === 'Expander' || type === 'CodeBlock') && eventName === 'expandedChanged') {
    return { expanded: Boolean(value) };
  }
  if ((type === 'LineEdit' || type === 'AutoSuggestBox') && eventName === 'textChanged') {
    return { text: String(value ?? '') };
  }
  if (type === 'TextEdit' && eventName === 'textChanged') {
    return { plainText: String(value ?? '') };
  }
  if (type === 'ColorPicker' && eventName === 'colorChanged') {
    return { color: String(value ?? '') };
  }
  if ((type === 'DatePicker' || type === 'CalendarDatePicker') && eventName === 'dateChanged') {
    return { date: value ? String(value) : null };
  }
  if (type === 'TimePicker' && eventName === 'timeChanged') return { time: value ? String(value) : null };
  if (type === 'DateTimeRangePicker' && ['startDateTimeChanged', 'endDateTimeChanged'].includes(eventName)) {
    return { [eventName === 'startDateTimeChanged' ? 'startDateTime' : 'endDateTime']: value ? String(value) : null };
  }
  if (type === 'CalendarView' && eventName === 'selectedDateChanged') {
    return { selectedDate: String(value ?? '') };
  }
  if ((type === 'Pivot' || type === 'SelectorBar' || type === 'TabView') && eventName === 'selectedIndexChanged') {
    const idx = toFiniteInt(value);
    return idx === null ? null : { selectedIndex: idx };
  }
  if (type === 'Stepper' && eventName === 'stepRequested') {
    const idx = toFiniteInt(value);
    return idx === null ? null : { currentIndex: idx };
  }
  if (type === 'PipsPager' && eventName === 'pageChanged') {
    const idx = toFiniteInt(value);
    return idx === null ? null : { selectedPageIndex: idx };
  }
  if (type === 'DataGridToolBar' && eventName === 'searchTextChanged') {
    return { searchText: String(value ?? '') };
  }
  return null;
}

export function createHistory(initialDocument, maxEntries = 60) {
  let states = [cloneDoc(initialDocument)];
  let cursor = 0;
  return {
    current: () => states[cursor],
    canUndo: () => cursor > 0,
    canRedo: () => cursor < states.length - 1,
    push(doc) {
      states = states.slice(0, cursor + 1);
      states.push(cloneDoc(doc));
      if (states.length > maxEntries) states.shift();
      cursor = states.length - 1;
      return states[cursor];
    },
    replaceCurrent(doc) {
      states = states.slice(0, cursor + 1);
      states[cursor] = cloneDoc(doc);
      return states[cursor];
    },
    undo() {
      if (cursor > 0) cursor--;
      return states[cursor];
    },
    redo() {
      if (cursor < states.length - 1) cursor++;
      return states[cursor];
    },
    reset(doc) {
      states = [cloneDoc(doc)];
      cursor = 0;
      return states[0];
    },
  };
}

function hasRowStretch(node) {
  return node.type === 'HBox' && ['Start', 'Center', 'End'].includes(node.props?.align);
}

function tableContents(props) {
  const headers = Array.isArray(props.headers) ? props.headers.map(String) : [];
  const items = Array.isArray(props.items) ? props.items : ['Row 1', 'Row 2'];
  const rows = Array.isArray(props.modelData) && props.modelData.length ? props.modelData : items;
  return { headers, rows: rows.map(row => (Array.isArray(row) ? row : [row]).map(cell => String(cell ?? ''))) };
}

// Large decimal integers need a floating literal in C++ and in PySide versions that convert Python ints via C long.
function heatCellLiteral(value, missing) {
  if (value === null) return missing;
  const text = String(value);
  return (value < -2147483648 || value > 2147483647) && /^-?\d+$/.test(text) ? text + '.0' : text;
}

function cppStr(str) {
  const escaped = String(str ?? '')
    .replace(/\\/g, '\\\\')
    .replace(/"/g, '\\"')
    .replace(/\r/g, '\\r')
    .replace(/\n/g, '\\n');
  return `QStringLiteral("${escaped}")`;
}

function cppIconExpr(name) {
  return /^[A-Z]/.test(name) ? `Typography::Icons::${name}` : `Typography::Icons::glyph(${cppStr(name)})`;
}

function pyIconExpr(name) {
  return /^[A-Z]/.test(name) ? `Typography.Icons.${name}` : `Typography.Icons.glyph(${pyStr(name)})`;
}

function safeIdent(id, usedVars) {
  const clean = String(id || 'item').replace(/[^a-zA-Z0-9_]/g, '_').replace(/^([0-9])/, '_$1');
  let name = clean || 'item';
  let n = 2;
  while (usedVars.has(name)) name = `${clean}_${n++}`;
  usedVars.add(name);
  return name;
}

export function accordionSectionTitle(node) {
  return [node.props?.headerText, node.props?.title, node.props?.text, node.type]
    .find(value => typeof value === 'string' && value.trim())?.trim() || 'Section';
}

const implicitSection = Symbol('implicit Accordion section');

function parseThoughtStepLine(raw, index = 0) {
  const parts = String(raw || '').split('|').map((s) => s.trim());
  const title = parts[0] || `Step ${index + 1}`;
  const rawStatus = (parts[1] || 'Pending').toLowerCase();
  const status = rawStatus === 'completed' || rawStatus === 'done' ? 'Completed'
    : rawStatus === 'running' || rawStatus === 'active' ? 'Running'
    : rawStatus === 'warning' ? 'Warning'
    : rawStatus === 'error' ? 'Error'
    : rawStatus === 'skipped' ? 'Skipped'
    : 'Pending';
  const parsed = /^[+-]?[0-9]+$/.test(parts[2] || '') ? Number(parts[2]) : NaN;
  const durationMs = parsed >= 0 && parsed <= 2147483647 ? parsed : -1;
  const badgeText = parts[3] || '';
  return { id: `step_${index + 1}`, title, status, durationMs, badgeText };
}

export function promptAttachments(items) {
  const source = items ?? STUDIO_CATALOG.PromptComposer.defaultProps.attachments;
  return source.flatMap((row, index) => {
    const [label, badgeText = '', detail = ''] = row.split('|').map(part => part.trim());
    return label ? [{ id: `att_${index + 1}`, label, badgeText, detail }] : [];
  });
}

export function promptModes(options) {
  const source = options ?? STUDIO_CATALOG.PromptComposer.defaultProps.modeOptions;
  return [...new Set(source.map(option => option.trim()).filter(Boolean))];
}

export function thoughtSteps(items) {
  return (items ?? STUDIO_CATALOG.ThoughtChain.defaultProps.items).map(parseThoughtStepLine);
}

// Runtime Accordion accepts Expander sections. Keep the authored child and its id inside the exported section.
function documentForExport(doc) {
  requireValidDocument(doc);
  const ids = collectIds(doc.root);
  function visit(node) {
    if (node.type === 'DiffView')
      return { ...node, props: { ...STUDIO_CATALOG.DiffView.defaultProps, ...node.props } };
    if (node.type === 'MarkdownView')
      return { ...node, props: { ...STUDIO_CATALOG.MarkdownView.defaultProps, ...node.props } };
    if (node.type === 'PromptComposer')
      return { ...node, props: { ...STUDIO_CATALOG.PromptComposer.defaultProps, ...node.props, modeOptions: promptModes(node.props?.modeOptions) } };
    if (node.type === 'ThoughtChain')
      return { ...node, props: { ...STUDIO_CATALOG.ThoughtChain.defaultProps, ...node.props } };
    if (node.type === 'HeatMapChart')
      return { ...node, props: { ...STUDIO_CATALOG.HeatMapChart.defaultProps, ...node.props } };
    if (!node.children?.length) return node;
    const children = node.children.map(child => {
      const content = visit(child);
      if (node.type !== 'Accordion' || child.type === 'Expander') return content;
      return { id: safeIdent(child.id + '_section', ids), type: 'Expander', [implicitSection]: true,
        props: { headerText: accordionSectionTitle(child), expanded: false }, children: [content] };
    });
    return { ...node, children };
  }
  return { ...doc, root: visit(doc.root) };
}

function schemaValuesEqual(a, b) {
  if (a === b) return true;
  if (Array.isArray(a) && Array.isArray(b)) {
    return a.length === b.length && a.every((v, idx) => v === b[idx]);
  }
  return false;
}

function collectPendingSchemaFields(node, schema, emittedKeys) {
  const props = node?.props || {};
  // A page can be exported before the live inspector has supplied a schema.
  const schemaFields = Array.isArray(schema?.properties) ? [...schema.properties] : [];
  for (const id of Object.keys(props)) {
    const field = playgroundFields[node.type]?.[id];
    if (field && ['date', 'time', 'datetime'].includes(field.type) && !schemaFields.some(f => f.id === id)) {
      schemaFields.push({ ...field, id });
    }
  }
  const pending = [];
  const handledAxisProps = new Set();

  for (const field of schemaFields) {
    const id = field.id;
    if (!id || emittedKeys.has(id) || field.snapshotOnly || field.previewOnly || field.adapter) continue;
    if (['focusVisual', 'isOpen', 'open'].includes(id)) continue;

    if (field.sizeAxis || field.pointAxis || field.pointFAxis || field.vectorAxis) {
      const groupKey = field.property || (id.startsWith('iconOffset') ? 'iconOffset' : id);
      if (handledAxisProps.has(groupKey)) continue;
      const peers = schemaFields.filter((f) => (f.property || (f.id.startsWith('iconOffset') ? 'iconOffset' : f.id)) === groupKey);
      const anyModified = peers.some((f) => {
        if (!Object.prototype.hasOwnProperty.call(props, f.id) || props[f.id] === undefined) return false;
        return f.default === undefined || !schemaValuesEqual(props[f.id], f.default);
      });
      if (!anyModified) continue;
      handledAxisProps.add(groupKey);
      pending.push({ kind: 'axis-group', property: groupKey, setter: field.setter, peers });
      continue;
    }

    if (!Object.prototype.hasOwnProperty.call(props, id)) continue;
    const val = props[id];
    if (val === undefined) continue;
    if (field.default !== undefined && schemaValuesEqual(val, field.default)) continue;
    if (val === null && id !== 'cornerRadius') continue;
    pending.push({ kind: 'field', field, val });
  }
  return pending;
}

function toSetterName(propName) {
  if (!propName) return '';
  return `set${propName[0].toUpperCase()}${propName.slice(1)}`;
}

const CHART_TYPES = new Set(['LineChart', 'AreaChart', 'BarChart', 'HorizontalBarChart', 'PieChart', 'DonutChart', 'ScatterChart', 'Sparkline', 'ChartView']);
const OVERLAY_TYPES = new Set(['Menu', 'CommandBarFlyout', 'CommandPalette', 'Toast', 'ToolTip', 'DrawerView', 'ContentDialog', 'Dialog', 'Flyout', 'Popup', 'TeachingTip', 'CoachMark']);

export function generateCpp(doc, extraSchemas = {}) {
  doc = documentForExport(doc);
  const headers = new Set(['<QWidget>', '<QVBoxLayout>']);
  const namespaces = new Set();
  const lines = [];
  const usedVars = new Set(['parent']);

  function resolveCppEnumPrefix(prefix) {
    if (!prefix) return '';
    for (const ns of namespaces) {
      const token = `${ns}::`;
      if (prefix.startsWith(token)) return prefix.slice(token.length);
    }
    if (prefix.startsWith('Q') && prefix.includes('::') && !prefix.startsWith('Qt::')) {
      const head = prefix.slice(0, prefix.indexOf('::'));
      headers.add(`<${head}>`);
    }
    return prefix;
  }

  function emitSchemaPropsCpp(v, node, emittedKeys) {
    const schema = extraSchemas?.[node.type];
    const pending = collectPendingSchemaFields(node, schema, emittedKeys);
    const p = node.props || {};
    for (const item of pending) {
      if (item.kind === 'axis-group') {
        const setter = item.setter || toSetterName(item.property);
        if (!setter) continue;
        const axisVal = (axisKey) => {
          const peer = item.peers.find((f) => (f.pointAxis || f.sizeAxis || f.pointFAxis || f.vectorAxis || (f.id.endsWith('X') ? 'x' : 'y')) === axisKey);
          if (!peer) return 0;
          return p[peer.id] ?? peer.default ?? 0;
        };
        const first = item.peers[0];
        if (first.sizeAxis) {
          headers.add('<QSize>');
          lines.push(`${v}->${setter}(QSize(${Math.round(axisVal('width'))}, ${Math.round(axisVal('height'))}));`);
        } else if (first.pointFAxis) {
          headers.add('<QPointF>');
          lines.push(`${v}->${setter}(QPointF(${Number(axisVal('x'))}, ${Number(axisVal('y'))}));`);
        } else if (first.vectorAxis) {
          headers.add('<QVector3D>');
          lines.push(`${v}->${setter}(QVector3D(${Number(axisVal('x'))}, ${Number(axisVal('y'))}, ${Number(axisVal('z'))}));`);
        } else {
          headers.add('<QPoint>');
          lines.push(`${v}->${setter}(QPoint(${Math.round(axisVal('x'))}, ${Math.round(axisVal('y'))}));`);
        }
        continue;
      }

      const { field, val } = item;
      const id = field.id;
      if (id === 'icon') {
        if (typeof val === 'string' && safeKey(val) && val !== 'None') {
          headers.add('<FluentQt/Design.h>');
          lines.push(`${v}->setIconGlyph(${cppIconExpr(val)});`);
        }
        continue;
      }
      if (id === 'cornerRadius') {
        if (val !== null) {
          const r = Math.round(Number(val) || 0);
          headers.add('<QMargins>');
          lines.push(`${v}->setCornerRadii(QMargins(${r}, ${r}, ${r}, ${r}));`);
        }
        continue;
      }

      const setter = field.setter || toSetterName(field.property || id);
      if (!setter) continue;
      if ((field.glyphEnum || field.type === 'enum') && !safeKey(String(val))) continue;
      if (field.glyphEnum) {
        if (typeof val === 'string' && safeKey(val) && val !== 'None') {
          headers.add('<FluentQt/Design.h>');
          lines.push(`${v}->${setter}(${cppIconExpr(val)});`);
        }
      } else if (field.type === 'enum') {
        const prefix = resolveCppEnumPrefix(field.cppPrefix || '');
        lines.push(`${v}->${setter}(${prefix}${val});`);
      } else if (field.type === 'boolean') {
        lines.push(`${v}->${setter}(${val ? 'true' : 'false'});`);
      } else if (field.type === 'number') {
        const num = field.integer ? Math.round(Number(val)) : Number(val);
        if (Number.isFinite(num)) lines.push(`${v}->${setter}(${num});`);
      } else if (field.type === 'text') {
        lines.push(`${v}->${setter}(${cppStr(val)});`);
      } else if (field.type === 'color') {
        headers.add('<QColor>');
        lines.push(`${v}->${setter}(QColor(${cppStr(val)}));`);
      } else if (field.type === 'date') {
        headers.add('<QDate>');
        lines.push(`${v}->${setter}(QDate::fromString(${cppStr(val)}, Qt::ISODate));`);
      } else if (field.type === 'time') {
        headers.add('<QTime>');
        lines.push(`${v}->${setter}(QTime::fromString(${cppStr(val)}, Qt::ISODate));`);
      } else if (field.type === 'datetime') {
        headers.add('<QDateTime>');
        lines.push(`${v}->${setter}(QDateTime::fromString(${cppStr(val)}, Qt::ISODate));`);
      } else if (field.type === 'string-list' && Array.isArray(val) && !field.itemList) {
        headers.add('<QStringList>');
        lines.push(`${v}->${setter}(QStringList{${val.map(cppStr).join(', ')}});`);
      }
    }
  }

  function registerMeta(meta) {
    if (meta.cppHeader) headers.add(meta.cppHeader);
    if (meta.cppClass && meta.cppClass.includes('::')) {
      namespaces.add(meta.cppClass.slice(0, meta.cppClass.lastIndexOf('::')));
    } else if (meta.cppClass === 'fluent::FontIcon') {
      namespaces.add('fluent');
    }
  }

  function scanAndEmit(node, varParent, addExpr = null) {
    const meta = STUDIO_CATALOG[node.type];
    const p = node.props || {};
    const v = varParent || safeIdent(node.id, usedVars);
    registerMeta(meta);
    const parentArg = addExpr ? `${addExpr.parentArg}` : 'parent';

    if (node.type === 'VBox' || node.type === 'HBox' || node.type === 'Grid') {
      const layVar = `${v}Layout`;
      const layCls = node.type === 'VBox' ? 'QVBoxLayout' : (node.type === 'HBox' ? 'QHBoxLayout' : 'QGridLayout');
      headers.add(`<${layCls}>`);
      const pad = p.padding ?? (node.type === 'VBox' ? 16 : 0);
      const spacing = p.spacing ?? 12;
      lines.push(`auto* ${v} = new QWidget(${parentArg});`);
      lines.push(`auto* ${layVar} = new ${layCls}(${v});`);
      lines.push(`${layVar}->setContentsMargins(${pad}, ${pad}, ${pad}, ${pad});`);
      lines.push(`${layVar}->setSpacing(${spacing});`);
      (node.children || []).forEach((child, idx) => {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: v });
        if (node.type === 'Grid') {
          const cols = Math.max(1, Math.min(4, p.columns ?? 2));
          lines.push(`${layVar}->addWidget(${cv}, ${Math.floor(idx / cols)}, ${idx % cols});`);
        } else {
          lines.push(`${layVar}->addWidget(${cv});`);
        }
      });
      if (hasRowStretch(node)) lines.push(`${layVar}->addStretch(1);`);
      return v;
    }

    if (node.type === 'AnchorBox') {
      headers.add('<QMargins>');
      const layVar = `${v}Layout`;
      const pad = p.padding ?? 12;
      lines.push(`auto* ${v} = new QWidget(${parentArg});`);
      lines.push(`${v}->setMinimumHeight(${p.minHeight ?? 220});`);
      lines.push(`auto* ${layVar} = new AnchorLayout(${v});`);
      (node.children || []).forEach((child, idx) => {
        const cv = safeIdent(child.id, usedVars);
        const cp = child.props || {};
        scanAndEmit(child, cv, { parentArg: v });
        const aVar = `${cv}Anchors`;
        const m = cp.anchorMargin ?? pad;
        const ox = cp.anchorOffsetX ?? 0;
        const pos = cp.anchorPosition || ((idx === 0 && (child.type === 'ParticleBackdrop' || child.type === 'Card')) ? 'Fill' : 'TopLeft');
        const oy = cp.anchorOffsetY ?? ((pos === 'TopLeft' && !cp.anchorPosition) ? idx * 44 : 0);
        lines.push(`AnchorLayout::Anchors ${aVar};`);
        if (pos === 'Fill') {
          lines.push(`${aVar}.fill = true;`);
          lines.push(`${aVar}.fillMargins = QMargins(${m}, ${m}, ${m}, ${m});`);
        } else if (pos === 'TopCenter') {
          lines.push(`${aVar}.top = {${v}, AnchorLayout::Edge::Top, ${m + oy}};`);
          lines.push(`${aVar}.horizontalCenter = {${v}, AnchorLayout::Edge::HCenter, ${ox}};`);
        } else if (pos === 'TopRight') {
          lines.push(`${aVar}.top = {${v}, AnchorLayout::Edge::Top, ${m + oy}};`);
          lines.push(`${aVar}.right = {${v}, AnchorLayout::Edge::Right, ${-m + ox}};`);
        } else if (pos === 'Center') {
          lines.push(`${aVar}.horizontalCenter = {${v}, AnchorLayout::Edge::HCenter, ${ox}};`);
          lines.push(`${aVar}.verticalCenter = {${v}, AnchorLayout::Edge::VCenter, ${oy}};`);
        } else if (pos === 'BottomLeft') {
          lines.push(`${aVar}.bottom = {${v}, AnchorLayout::Edge::Bottom, ${-m + oy}};`);
          lines.push(`${aVar}.left = {${v}, AnchorLayout::Edge::Left, ${m + ox}};`);
        } else if (pos === 'BottomCenter') {
          lines.push(`${aVar}.bottom = {${v}, AnchorLayout::Edge::Bottom, ${-m + oy}};`);
          lines.push(`${aVar}.horizontalCenter = {${v}, AnchorLayout::Edge::HCenter, ${ox}};`);
        } else if (pos === 'BottomRight') {
          lines.push(`${aVar}.bottom = {${v}, AnchorLayout::Edge::Bottom, ${-m + oy}};`);
          lines.push(`${aVar}.right = {${v}, AnchorLayout::Edge::Right, ${-m + ox}};`);
        } else if (pos === 'TopBar') {
          lines.push(`${aVar}.top = {${v}, AnchorLayout::Edge::Top, ${m + oy}};`);
          lines.push(`${aVar}.left = {${v}, AnchorLayout::Edge::Left, ${m}};`);
          lines.push(`${aVar}.right = {${v}, AnchorLayout::Edge::Right, ${-m}};`);
        } else if (pos === 'BottomBar') {
          lines.push(`${aVar}.bottom = {${v}, AnchorLayout::Edge::Bottom, ${-m + oy}};`);
          lines.push(`${aVar}.left = {${v}, AnchorLayout::Edge::Left, ${m}};`);
          lines.push(`${aVar}.right = {${v}, AnchorLayout::Edge::Right, ${-m}};`);
        } else if (pos === 'LeftDock') {
          lines.push(`${aVar}.left = {${v}, AnchorLayout::Edge::Left, ${m + ox}};`);
          lines.push(`${aVar}.top = {${v}, AnchorLayout::Edge::Top, ${m}};`);
          lines.push(`${aVar}.bottom = {${v}, AnchorLayout::Edge::Bottom, ${-m}};`);
        } else if (pos === 'RightDock') {
          lines.push(`${aVar}.right = {${v}, AnchorLayout::Edge::Right, ${-m + ox}};`);
          lines.push(`${aVar}.top = {${v}, AnchorLayout::Edge::Top, ${m}};`);
          lines.push(`${aVar}.bottom = {${v}, AnchorLayout::Edge::Bottom, ${-m}};`);
        } else {
          lines.push(`${aVar}.top = {${v}, AnchorLayout::Edge::Top, ${m + oy}};`);
          lines.push(`${aVar}.left = {${v}, AnchorLayout::Edge::Left, ${m + ox}};`);
        }
        lines.push(`${layVar}->addAnchoredWidget(${cv}, ${aVar});`);
      });
      return v;
    }

    if (node.type === 'FlexLayout') {
      const layVar = `${v}Layout`;
      const pad = p.padding ?? 12;
      lines.push(`auto* ${v} = new QWidget(${parentArg});`);
      if (p.minHeight !== undefined) lines.push(`${v}->setMinimumHeight(${p.minHeight});`);
      lines.push(`auto* ${layVar} = new FlexLayout(${v});`);
      lines.push(`${layVar}->setContentsMargins(${pad}, ${pad}, ${pad}, ${pad});`);
      lines.push(`${layVar}->setDirection(FlexLayout::Direction::${p.direction || 'Row'});`);
      lines.push(`${layVar}->setWrap(FlexLayout::Wrap::${p.wrap || 'Wrap'});`);
      lines.push(`${layVar}->setJustifyContent(FlexLayout::JustifyContent::${p.justifyContent || 'FlexStart'});`);
      lines.push(`${layVar}->setAlignItems(FlexLayout::AlignItems::${p.alignItems || 'Stretch'});`);
      lines.push(`${layVar}->setRowGap(${p.rowGap ?? 8});`);
      lines.push(`${layVar}->setColumnGap(${p.columnGap ?? 8});`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: v });
        lines.push(`${layVar}->addWidget(${cv});`);
      }
      return v;
    }

    if (node.type === 'Window') {
      const bodyVar = `${v}Body`;
      const layVar = `${v}Layout`;
      const pad = p.padding ?? 16;
      lines.push(`auto* ${v} = new Window(${parentArg});`);
      lines.push(`${v}->setWindowTitle(${cppStr(p.title ?? 'Fluent Window')});`);
      if (p.backdropEffect && p.backdropEffect !== 'Mica') {
        lines.push(`${v}->setBackdropEffect(BackdropEffect::${p.backdropEffect});`);
      }
      lines.push(`auto* ${bodyVar} = new QWidget(${v});`);
      lines.push(`auto* ${layVar} = new QVBoxLayout(${bodyVar});`);
      lines.push(`${layVar}->setContentsMargins(${pad}, ${pad}, ${pad}, ${pad});`);
      lines.push(`${layVar}->setSpacing(${p.spacing ?? 12});`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: bodyVar });
        lines.push(`${layVar}->addWidget(${cv});`);
      }
      lines.push(`${v}->setContentWidget(${bodyVar});`);
      emitSchemaPropsCpp(v, node, new Set(['title', 'backdropEffect', 'minHeight', 'padding', 'spacing']));
      return v;
    }

    if (node.type === 'ParticleBackdrop') {
      const layVar = `${v}Layout`;
      const pad = p.padding ?? 16;
      lines.push(`auto* ${v} = new ParticleBackdrop(${parentArg});`);
      if (p.effect) lines.push(`${v}->setEffect(ParticleBackdrop::${p.effect});`);
      if (p.backgroundMode) lines.push(`${v}->setBackgroundMode(ParticleBackdrop::${p.backgroundMode});`);
      lines.push(`${v}->setParticleCount(${p.particleCount ?? 180});`);
      if (p.animationEnabled === false) lines.push(`${v}->setAnimationEnabled(false);`);
      if (p.interactive === false) lines.push(`${v}->setInteractive(false);`);
      lines.push(`${v}->setMinimumHeight(${p.minHeight ?? 200});`);
      lines.push(`auto* ${layVar} = new QVBoxLayout(${v});`);
      lines.push(`${layVar}->setContentsMargins(${pad}, ${pad}, ${pad}, ${pad});`);
      lines.push(`${layVar}->setSpacing(${p.spacing ?? 10});`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: v });
        lines.push(`${layVar}->addWidget(${cv});`);
      }
      emitSchemaPropsCpp(v, node, new Set(['effect', 'backgroundMode', 'particleCount', 'animationEnabled', 'interactive', 'minHeight', 'padding', 'spacing']));
      return v;
    }

    if (node.type === 'SpatialView' || node.type === 'SpatialItem') {
      headers.add('<FluentQt/Foundation.h>');
      headers.add('<QVector3D>');
      const sessVar = `${v}Session`;
      const viewVar = v;
      lines.push(`auto* ${sessVar} = new SpatialSession(${parentArg}, ${parentArg});`);
      lines.push(`${sessVar}->activate();`);
      lines.push(`auto* ${viewVar} = ${sessVar}->isActive() ? ${sessVar}->createView(${parentArg}) : new SpatialView(${parentArg});`);
      if (node.type === 'SpatialView') {
        const zoomNum = Number(p.zoom ?? 100);
        const normZoom = zoomNum <= 4 ? zoomNum : (zoomNum / 100);
        lines.push(`${viewVar}->setSpatialEnabled(${p.spatialEnabled !== false ? 'true' : 'false'});`);
        lines.push(`${viewVar}->setCameraDistance(${p.cameraDistance ?? 1000});`);
        lines.push(`${viewVar}->setZoom(${normZoom.toFixed(2)});`);
        lines.push(`${viewVar}->setPointerTrackingEnabled(${p.pointerTrackingEnabled !== false ? 'true' : 'false'});`);
        lines.push(`${viewVar}->setMinimumHeight(${p.minHeight ?? 260});`);
        (node.children || []).forEach((child) => {
          if (child.type === 'SpatialItem') {
            const inner = (child.children || [])[0];
            const cv = safeIdent(`${child.id}_content`, usedVars);
            const itemVar = safeIdent(child.id, usedVars);
            if (inner) scanAndEmit(inner, cv, { parentArg: 'nullptr' });
            else lines.push(`auto* ${cv} = new Card;`);
            const cp = child.props || {};
            const rawScale = Number(cp.scale ?? 100);
            const rawSurf = Number(cp.surfaceIntensity ?? 75);
            lines.push(`auto* ${itemVar} = ${viewVar}->addWidget(${cv}, fluent::WidgetOwnership::Owned);`);
            lines.push(`${itemVar}->setPosition(QVector3D(${cp.positionX ?? cp.posX ?? 0}, ${cp.positionY ?? cp.posY ?? 0}, ${cp.positionZ ?? cp.posZ ?? 40}));`);
            lines.push(`${itemVar}->setRotation(QVector3D(${cp.rotationX ?? cp.rotX ?? 6}, ${cp.rotationY ?? cp.rotY ?? -16}, ${cp.rotationZ ?? cp.rotZ ?? 0}));`);
            lines.push(`${itemVar}->setScale(${(rawScale <= 4 ? rawScale : (rawScale / 100)).toFixed(2)});`);
            lines.push(`${itemVar}->setSurfaceIntensity(${(rawSurf <= 1 ? rawSurf : (rawSurf / 100)).toFixed(2)});`);
            lines.push(`${itemVar}->setHoverLift(${cp.hoverLift ?? 6});`);
            emitSchemaPropsCpp(itemVar, child, new Set(['posX', 'posY', 'posZ', 'rotX', 'rotY', 'rotZ', 'positionX', 'positionY', 'positionZ', 'rotationX', 'rotationY', 'rotationZ', 'scale', 'surfaceIntensity', 'hoverLift']));
          } else {
            const cv = safeIdent(child.id, usedVars);
            const itemVar = `${cv}Item`;
            scanAndEmit(child, cv, { parentArg: 'nullptr' });
            lines.push(`auto* ${itemVar} = ${viewVar}->addWidget(${cv}, fluent::WidgetOwnership::Owned);`);
            lines.push(`${itemVar}->setSurfaceIntensity(0.75);`);
          }
        });
        emitSchemaPropsCpp(viewVar, node, new Set(['spatialEnabled', 'cameraDistance', 'zoom', 'pointerTrackingEnabled', 'minHeight']));
      } else {
        const inner = (node.children || [])[0];
        const cv = safeIdent(`${node.id}_content`, usedVars);
        const item = safeIdent(`${node.id}_item`, usedVars);
        if (inner) scanAndEmit(inner, cv, { parentArg: 'nullptr' });
        else lines.push(`auto* ${cv} = new Card;`);
        const rawScale = Number(p.scale ?? 100);
        const rawSurf = Number(p.surfaceIntensity ?? 75);
        lines.push(`auto* ${item} = ${viewVar}->addWidget(${cv}, fluent::WidgetOwnership::Owned);`);
        lines.push(`${item}->setPosition(QVector3D(${p.positionX ?? p.posX ?? 0}, ${p.positionY ?? p.posY ?? 0}, ${p.positionZ ?? p.posZ ?? 40}));`);
        lines.push(`${item}->setRotation(QVector3D(${p.rotationX ?? p.rotX ?? 6}, ${p.rotationY ?? p.rotY ?? -16}, ${p.rotationZ ?? p.rotZ ?? 0}));`);
        lines.push(`${item}->setScale(${(rawScale <= 4 ? rawScale : (rawScale / 100)).toFixed(2)});`);
        lines.push(`${item}->setSurfaceIntensity(${(rawSurf <= 1 ? rawSurf : (rawSurf / 100)).toFixed(2)});`);
        lines.push(`${item}->setHoverLift(${p.hoverLift ?? 6});`);
        emitSchemaPropsCpp(item, node, new Set(['posX', 'posY', 'posZ', 'rotX', 'rotY', 'rotZ', 'positionX', 'positionY', 'positionZ', 'rotationX', 'rotationY', 'rotationZ', 'scale', 'surfaceIntensity', 'hoverLift']));
        return viewVar;
      }
      return viewVar;
    }

    if (node.type === 'Card') {
      const layVar = `${v}Layout`;
      lines.push(`auto* ${v} = new Card(${parentArg});`);
      if (p.appearance && p.appearance !== 'Layer') lines.push(`${v}->setAppearance(Card::${p.appearance});`);
      if (p.borderVisible === false) lines.push(`${v}->setBorderVisible(false);`);
      emitSchemaPropsCpp(v, node, new Set(['appearance', 'borderVisible', 'spacing', 'padding']));
      lines.push(`auto* ${layVar} = new QVBoxLayout(${v});`);
      const pad = p.padding ?? 16;
      lines.push(`${layVar}->setContentsMargins(${pad}, ${pad}, ${pad}, ${pad});`);
      lines.push(`${layVar}->setSpacing(${p.spacing ?? 10});`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: v });
        lines.push(`${layVar}->addWidget(${cv});`);
      }
      return v;
    }

    if (node.type === 'Expander') {
      headers.add('<FluentQt/Foundation.h>');
      const bodyVar = `${v}Body`;
      const layVar = `${v}Layout`;
      lines.push(`auto* ${v} = new Expander(${parentArg});`);
      lines.push(`${v}->setHeaderText(${cppStr(p.headerText ?? 'Section')});`);
      lines.push(`${v}->setExpanded(${p.expanded !== false ? 'true' : 'false'});`);
      emitSchemaPropsCpp(v, node, new Set(['headerText', 'expanded']));
      if (node[implicitSection]) {
        const child = node.children[0];
        const control = safeIdent(child.id, usedVars);
        scanAndEmit(child, control, { parentArg: v });
        lines.push(`${v}->setContentWidget(${control}, fluent::WidgetOwnership::Owned);`);
        return v;
      }
      lines.push(`auto* ${bodyVar} = new QWidget;`);
      lines.push(`auto* ${layVar} = new QVBoxLayout(${bodyVar});`);
      lines.push(`${layVar}->setContentsMargins(16, 12, 16, 14);`);
      lines.push(`${layVar}->setSpacing(10);`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: bodyVar });
        lines.push(`${layVar}->addWidget(${cv});`);
      }
      lines.push(`${v}->setContentWidget(${bodyVar}, fluent::WidgetOwnership::Owned);`);
      return v;
    }

    if (node.type === 'Field') {
      headers.add('<FluentQt/Foundation.h>');
      lines.push(`auto* ${v} = new Field(${parentArg});`);
      lines.push(`${v}->setLabelText(${cppStr(p.labelText ?? 'Field')});`);
      if (p.helperText) lines.push(`${v}->setHelperText(${cppStr(p.helperText)});`);
      if (p.required) lines.push(`${v}->setRequired(true);`);
      if (p.labelPosition === 'Leading') lines.push(`${v}->setLabelPosition(Field::LabelPosition::Leading);`);
      if (p.validationState && p.validationState !== 'None') lines.push(`${v}->setValidationState(Field::ValidationState::${p.validationState});`);
      if (p.validationMessage) lines.push(`${v}->setValidationMessage(${cppStr(p.validationMessage)});`);
      emitSchemaPropsCpp(v, node, new Set(['labelText', 'helperText', 'required', 'labelPosition', 'validationState', 'validationMessage']));
      if ((node.children || []).length > 0) {
        const ed = node.children[0];
        const edVar = safeIdent(ed.id, usedVars);
        scanAndEmit(ed, edVar, { parentArg: 'nullptr' });
        lines.push(`${v}->setEditor(${edVar}, fluent::WidgetOwnership::Owned);`);
      }
      return v;
    }

    if (node.type === 'SettingCard') {
      headers.add('<FluentQt/Foundation.h>');
      lines.push(`auto* ${v} = new SettingCard(${parentArg});`);
      lines.push(`${v}->setTitle(${cppStr(p.title ?? '')});`);
      if (p.description) lines.push(`${v}->setDescription(${cppStr(p.description)});`);
      if (typeof p.iconGlyph === 'string' && safeKey(p.iconGlyph) && p.iconGlyph !== 'None') {
        headers.add('<FluentQt/Design.h>');
        lines.push(`${v}->setIconGlyph(${cppIconExpr(p.iconGlyph)});`);
      }
      if (p.clickable) lines.push(`${v}->setClickable(true);`);
      if (p.layoutMode && p.layoutMode !== 'Automatic') {
        lines.push(`${v}->setLayoutMode(SettingCard::LayoutMode::${p.layoutMode});`);
      }
      if (p.stackThreshold !== undefined && Number(p.stackThreshold) !== 520) {
        lines.push(`${v}->setStackThreshold(${Math.max(0, Math.round(Number(p.stackThreshold)))});`);
      }
      if (p.appearance && p.appearance !== 'Layer') {
        lines.push(`${v}->setAppearance(SettingCard::${p.appearance});`);
      }
      if (p.borderVisible === false) lines.push(`${v}->setBorderVisible(false);`);
      emitSchemaPropsCpp(v, node, new Set(['title', 'description', 'iconGlyph', 'clickable', 'layoutMode', 'stackThreshold', 'appearance', 'borderVisible']));
      if ((node.children || []).length > 0) {
        const action = node.children[0];
        const av = safeIdent(action.id, usedVars);
        scanAndEmit(action, av, { parentArg: 'nullptr' });
        lines.push(`${v}->setActionWidget(${av}, fluent::WidgetOwnership::Owned);`);
      }
      return v;
    }

    if (node.type === 'SettingGroup') {
      headers.add('<FluentQt/Foundation.h>');
      lines.push(`auto* ${v} = new SettingGroup(${parentArg});`);
      lines.push(`${v}->setTitle(${cppStr(p.title ?? '')});`);
      if (p.description) lines.push(`${v}->setDescription(${cppStr(p.description)});`);
      if (p.cardSpacing !== undefined && Number(p.cardSpacing) !== 4) {
        lines.push(`${v}->setCardSpacing(${Math.max(0, Math.round(Number(p.cardSpacing)))});`);
      }
      emitSchemaPropsCpp(v, node, new Set(['title', 'description', 'cardSpacing']));
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: 'nullptr' });
        lines.push(`${v}->addCard(${cv}, fluent::WidgetOwnership::Owned);`);
      }
      return v;
    }

    if (node.type === 'Accordion' || node.type === 'ScrollView' || node.type === 'SplitView' || node.type === 'FlipView' || node.type === 'StackView') {
      headers.add('<FluentQt/Foundation.h>');
      lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
      if (node.type === 'Accordion' && p.expansionMode) lines.push(`${v}->setExpansionMode(Accordion::ExpansionMode::${p.expansionMode});`);
      if (node.type === 'SplitView' && p.orientation === 'Vertical') lines.push(`${v}->setOrientation(Qt::Vertical);`);
      emitSchemaPropsCpp(v, node, new Set(['expansionMode', 'orientation', 'minHeight']));
      const children = node.children || [];
      if (node.type === 'ScrollView') {
        const inner = `${v}Content`;
        const ilay = `${v}Layout`;
        lines.push(`auto* ${inner} = new QWidget;`);
        lines.push(`auto* ${ilay} = new QVBoxLayout(${inner});`);
        for (const child of children) {
          const cv = safeIdent(child.id, usedVars);
          scanAndEmit(child, cv, { parentArg: inner });
          lines.push(`${ilay}->addWidget(${cv});`);
        }
        lines.push(`${v}->setContentWidget(${inner}, fluent::WidgetOwnership::Owned);`);
      } else {
        children.forEach((child, idx) => {
          const cv = safeIdent(child.id, usedVars);
          scanAndEmit(child, cv, { parentArg: v });
          if (node.type === 'Accordion') lines.push(`${v}->addItem(${cv}, fluent::WidgetOwnership::Owned);`);
          else if (node.type === 'SplitView') lines.push(`${v}->addPane(${cv}, fluent::WidgetOwnership::Owned);`);
          else if (node.type === 'FlipView') lines.push(`${v}->addPage(${cv}, fluent::WidgetOwnership::Owned);`);
          else if (idx === 0) lines.push(`${v}->setInitialItem(${cv}, fluent::WidgetOwnership::Owned);`);
          else lines.push(`${v}->push(${cv}, fluent::WidgetOwnership::Owned);`);
        });
      }
      return v;
    }

    if (node.type === 'ListDetailView' || node.type === 'NavigationView') {
      headers.add('<FluentQt/Foundation.h>');
      lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
      if (node.type === 'ListDetailView') {
        lines.push(`${v}->setListPaneWidth(${p.listPaneWidth ?? 220});`);
      } else {
        if (p.displayMode) lines.push(`${v}->setDisplayMode(NavigationView::DisplayMode::${p.displayMode});`);
      }
      emitSchemaPropsCpp(v, node, new Set(['listPaneWidth', 'displayMode', 'items', 'minHeight']));
      (node.children || []).forEach((child, idx) => {
        const cv = safeIdent(child.id, usedVars);
        scanAndEmit(child, cv, { parentArg: v });
        if (node.type === 'NavigationView') lines.push(`${v}->contentHost()->insertPage(${idx}, ${cv}, fluent::WidgetOwnership::Owned);`);
      });
      if (node.type === 'NavigationView' && (node.children || []).length > 0) {
        lines.push(`${v}->contentHost()->setCurrentIndex(0, 0, false);`);
      }
      return v;
    }

    if (CHART_TYPES.has(node.type)) {
      headers.add('<QPointF>');
      const mv = safeIdent(`${v}Model`, usedVars);
      const vals = (p.values || [24, 42, 38, 64]).map((n, i) => `QPointF(${i + 1}, ${Number(n) || 0})`).join(', ');
      lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
      if (node.type === 'ChartView' && p.chartType) lines.push(`${v}->setChartType(ChartView::${p.chartType});`);
      lines.push(`auto* ${mv} = new ChartModel(${v});`);
      lines.push(`${mv}->setName(${cppStr(p.seriesName ?? 'Series')});`);
      lines.push(`${mv}->setDataSnapshot(ChartData::fromPoints({${vals}}));`);
      lines.push(`${v}->setModel(${mv});`);
      if (p.title) lines.push(`${v}->setTitle(${cppStr(p.title)});`);
      lines.push(`${v}->setMinimumHeight(${p.minHeight ?? (node.type === 'Sparkline' ? 76 : 200)});`);
      emitSchemaPropsCpp(v, node, new Set(['chartType', 'seriesName', 'values', 'title', 'minHeight']));
      return v;
    }

    if (node.type === 'HeatMapChart') {
      const matrix = parseHeatMapRows(p.matrixRows).rows;
      if (matrix.some((row) => row.some((cell) => cell === null))) headers.add('<limits>');
      const mv = safeIdent(`${v}Model`, usedVars);
      const rowsCpp = matrix
        .map((row) => `{${row.map(cell => heatCellLiteral(cell, 'std::numeric_limits<double>::quiet_NaN()')).join(', ')}}`)
        .join(', ');
      lines.push(`auto* ${v} = new HeatMapChart(${parentArg});`);
      lines.push(`auto* ${mv} = new HeatMapModel(${v});`);
      lines.push(`${mv}->setMatrix({${rowsCpp}});`);
      lines.push(`${v}->setModel(${mv});`);
      if (p.title) lines.push(`${v}->setTitle(${cppStr(p.title)});`);
      if (p.coordinateMode) lines.push(`${v}->setCoordinateMode(HeatMapChart::${p.coordinateMode});`);
      if (p.colorScale) lines.push(`${v}->setColorScale(HeatMapChart::${p.colorScale});`);
      if (p.colorBarVisible !== undefined) lines.push(`${v}->setColorBarVisible(${p.colorBarVisible ? 'true' : 'false'});`);
      if (p.gridLinesVisible !== undefined) lines.push(`${v}->setGridLinesVisible(${p.gridLinesVisible ? 'true' : 'false'});`);
      if (p.cellValuesVisible !== undefined) lines.push(`${v}->setCellValuesVisible(${p.cellValuesVisible ? 'true' : 'false'});`);
      lines.push(`${v}->setMinimumHeight(${p.minHeight ?? 220});`);
      emitSchemaPropsCpp(v, node, new Set(['title', 'coordinateMode', 'colorScale', 'colorBarVisible', 'gridLinesVisible', 'cellValuesVisible', 'matrixRows', 'minHeight']));
      return v;
    }

    if (OVERLAY_TYPES.has(node.type)) {
      headers.add('<FluentQt/BasicInput.h>');
      namespaces.add('fluent::basicinput');
      lines.push(`auto* ${v} = new Button(${cppStr(p.text ?? `Open ${node.type}`)}, ${parentArg});`);
      lines.push(`QObject::connect(${v}, &Button::clicked, ${v}, [${v}]() { /* Open ${node.type} */ });`);
      return v;
    }

    const emitted = new Set(['enabled']);
    switch (node.type) {
      case 'Divider':
        lines.push(`auto* ${v} = new Divider(${p.orientation === 'Vertical' ? 'Qt::Vertical, ' : ''}${parentArg});`);
        emitted.add('orientation');
        break;
      case 'Button':
      case 'ToggleButton':
      case 'HyperlinkButton':
      case 'RepeatButton':
        lines.push(`auto* ${v} = new ${node.type}(${cppStr(p.text ?? node.type)}, ${parentArg});`);
        emitted.add('text');
        if (node.type === 'Button' && p.fluentStyle && p.fluentStyle !== 'Standard') lines.push(`${v}->setFluentStyle(Button::${p.fluentStyle});`);
        if (node.type === 'Button' && p.fluentSize && p.fluentSize !== 'StandardSize') lines.push(`${v}->setFluentSize(Button::${p.fluentSize});`);
        if (node.type === 'Button' && typeof p.icon === 'string' && safeKey(p.icon) && p.icon !== 'None') {
          headers.add('<FluentQt/Design.h>');
          lines.push(`${v}->setIconGlyph(${cppIconExpr(p.icon)});`);
        }
        emitted.add('fluentStyle');
        emitted.add('fluentSize');
        emitted.add('icon');
        if (node.type === 'ToggleButton') {
          if (p.checked) lines.push(`${v}->setChecked(true);`);
          emitted.add('checked');
        }
        break;
      case 'CompoundButton':
        lines.push(`auto* ${v} = new CompoundButton(${cppStr(p.text ?? 'Action')}, ${cppStr(p.secondaryText ?? '')}, ${parentArg});`);
        emitted.add('text');
        emitted.add('secondaryText');
        break;
      case 'DropDownButton':
      case 'SplitButton':
      case 'ToggleSplitButton': {
        headers.add('<FluentQt/MenusToolbars.h>');
        namespaces.add('fluent::menus_toolbars');
        const mv = `${v}Menu`;
        lines.push(`auto* ${v} = new ${node.type}(${cppStr(p.text ?? node.type)}, ${parentArg});`);
        lines.push(`auto* ${mv} = new FluentMenu(QString(), ${v});`);
        for (const item of p.items || ['Action 1', 'Action 2']) lines.push(`${mv}->addAction(${cppStr(item)});`);
        lines.push(`${v}->setMenu(${mv});`);
        emitted.add('text');
        emitted.add('items');
        break;
      }
      case 'CheckBox': {
        const state = checkboxState(p);
        lines.push(`auto* ${v} = new CheckBox(${cppStr(p.text ?? 'CheckBox')}, ${parentArg});`);
        if (p.tristate) lines.push(`${v}->setTristate(true);`);
        if (state === 'PartiallyChecked') lines.push(`${v}->setCheckState(Qt::PartiallyChecked);`);
        else if (state === 'Checked') lines.push(`${v}->setChecked(true);`);
        emitted.add('text');
        emitted.add('checked');
        emitted.add('checkState');
        emitted.add('tristate');
        break;
      }
      case 'RadioButton':
        lines.push(`auto* ${v} = new RadioButton(${cppStr(p.text ?? node.type)}, ${parentArg});`);
        if (p.checked) lines.push(`${v}->setChecked(true);`);
        emitted.add('text');
        emitted.add('checked');
        break;
      case 'ToggleSwitch':
        lines.push(`auto* ${v} = new ToggleSwitch(${parentArg});`);
        if (p.onContent && p.onContent !== 'On') lines.push(`${v}->setOnContent(${cppStr(p.onContent)});`);
        if (p.offContent && p.offContent !== 'Off') lines.push(`${v}->setOffContent(${cppStr(p.offContent)});`);
        if (p.isOn) lines.push(`${v}->setIsOn(true);`);
        emitted.add('onContent');
        emitted.add('offContent');
        emitted.add('isOn');
        break;
      case 'ComboBox':
        lines.push(`auto* ${v} = new ComboBox(${parentArg});`);
        lines.push(`${v}->addItems({${(p.items || ['Option A', 'Option B']).map(cppStr).join(', ')}});`);
        if (p.currentIndex !== undefined && p.currentIndex !== 0) lines.push(`${v}->setCurrentIndex(${p.currentIndex});`);
        emitted.add('items');
        emitted.add('currentIndex');
        break;
      case 'Slider':
      case 'RangeSlider':
        lines.push(`auto* ${v} = new ${node.type}(${p.orientation === 'Vertical' ? 'Qt::Vertical' : 'Qt::Horizontal'}, ${parentArg});`);
        lines.push(`${v}->setRange(${p.minimum ?? 0}, ${p.maximum ?? 100});`);
        if (node.type === 'Slider') lines.push(`${v}->setValue(${p.value ?? 45});`);
        else lines.push(`${v}->setValues(${p.lowerValue ?? 20}, ${p.upperValue ?? 75});`);
        emitted.add('orientation');
        emitted.add('minimum');
        emitted.add('maximum');
        emitted.add('value');
        emitted.add('lowerValue');
        emitted.add('upperValue');
        break;
      case 'RatingControl':
        lines.push(`auto* ${v} = new RatingControl(${parentArg});`);
        if (p.maxRating !== undefined) lines.push(`${v}->setMaxRating(${p.maxRating});`);
        emitted.add('maxRating');
        lines.push(`${v}->setValue(${p.value ?? 4});`);
        emitted.add('value');
        break;
      case 'ColorPicker':
        headers.add('<QColor>');
        lines.push(`auto* ${v} = new ColorPicker(${parentArg});`);
        lines.push(`${v}->setColor(QColor(${cppStr(p.color ?? '#0062B0')}));`);
        emitted.add('color');
        break;
      case 'FileDropZone':
        lines.push(`auto* ${v} = new FileDropZone(${parentArg});`);
        if (p.title) lines.push(`${v}->setTitle(${cppStr(p.title)});`);
        if (p.description) lines.push(`${v}->setDescription(${cppStr(p.description)});`);
        emitted.add('title');
        emitted.add('description');
        break;
      case 'Label': {
        lines.push(`auto* ${v} = new Label(${cppStr(p.text ?? 'Label')}, ${parentArg});`);
        if (typeof p.wordWrap === 'boolean') {
          lines.push(`${v}->setWordWrap(${p.wordWrap});`);
          emitted.add('wordWrap');
        }
        const typo = p.fluentTypography || p.typography;
        if (typo && typo !== 'Body') {
          headers.add('<FluentQt/Design.h>');
          lines.push(`${v}->setFluentTypography(Typography::FontRole::${typo});`);
        }
        if (p.colorRole && p.colorRole !== 'Default') lines.push(`${v}->setTextColorRole(Label::TextColorRole::${p.colorRole});`);
        emitted.add('text');
        emitted.add('typography');
        emitted.add('fluentTypography');
        emitted.add('colorRole');
        break;
      }
      case 'LineEdit':
      case 'PasswordBox':
      case 'AutoSuggestBox':
        lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
        if (p.header) lines.push(`${v}->setHeader(${cppStr(p.header)});`);
        if (p.placeholderText) lines.push(`${v}->setPlaceholderText(${cppStr(p.placeholderText)});`);
        if (node.type === 'LineEdit' && p.text) lines.push(`${v}->setText(${cppStr(p.text)});`);
        if (node.type === 'AutoSuggestBox') lines.push(`${v}->setSuggestions({${(p.suggestions || []).map(cppStr).join(', ')}});`);
        emitted.add('header');
        emitted.add('placeholderText');
        emitted.add('text');
        emitted.add('suggestions');
        break;
      case 'NumberBox':
        lines.push(`auto* ${v} = new NumberBox(${parentArg});`);
        lines.push(`${v}->setRange(${p.minimum ?? 0}, ${p.maximum ?? 1000});`);
        lines.push(`${v}->setValue(${p.value ?? 24});`);
        emitted.add('minimum');
        emitted.add('maximum');
        emitted.add('value');
        break;
      case 'ThoughtChain': {
        lines.push(`auto* ${v} = new ThoughtChain(${cppStr(p.title ?? 'Thought process')}, ${parentArg});`);
        if (p.subtitle) lines.push(`${v}->setSubtitle(${cppStr(p.subtitle)});`);
        if (typeof p.expanded === 'boolean') lines.push(`${v}->setExpanded(${p.expanded});`);
        if (typeof p.collapsible === 'boolean') lines.push(`${v}->setCollapsible(${p.collapsible});`);
        if (typeof p.compact === 'boolean') lines.push(`${v}->setCompact(${p.compact});`);
        if (typeof p.frameVisible === 'boolean') lines.push(`${v}->setFrameVisible(${p.frameVisible});`);
        if (typeof p.connectorLinesVisible === 'boolean') lines.push(`${v}->setConnectorLinesVisible(${p.connectorLinesVisible});`);
        if (typeof p.autoExpandRunning === 'boolean') lines.push(`${v}->setAutoExpandRunning(${p.autoExpandRunning});`);
        const stepVars = [];
        thoughtSteps(p.items).forEach((parsed, idx) => {
          const sv = safeIdent(`${v}Step${idx + 1}`, usedVars);
          stepVars.push(sv);
          lines.push(`ThoughtStep ${sv}(${cppStr(parsed.title)}, ThoughtChain::StepStatus::${parsed.status});`);
          lines.push(`${sv}.id = ${cppStr(parsed.id)};`);
          if (parsed.durationMs >= 0) lines.push(`${sv}.durationMs = ${parsed.durationMs};`);
          if (parsed.badgeText) lines.push(`${sv}.badgeText = ${cppStr(parsed.badgeText)};`);
        });
        if (stepVars.length) lines.push(`${v}->setSteps({${stepVars.join(', ')}});`);
        if (p.minHeight !== undefined) lines.push(`${v}->setMinimumHeight(${p.minHeight});`);
        ['title', 'subtitle', 'expanded', 'collapsible', 'compact', 'frameVisible', 'connectorLinesVisible', 'autoExpandRunning', 'items', 'minHeight'].forEach((k) => emitted.add(k));
        break;
      }
      case 'TextEdit':
        lines.push(`auto* ${v} = new TextEdit(${parentArg});`);
        if (p.placeholderText) lines.push(`${v}->setPlaceholderText(${cppStr(p.placeholderText)});`);
        if (p.plainText) lines.push(`${v}->setPlainText(${cppStr(p.plainText)});`);
        emitted.add('placeholderText');
        emitted.add('plainText');
        break;
      case 'TagInput':
        lines.push(`auto* ${v} = new TagInput(${parentArg});`);
        for (const item of p.items || []) lines.push(`${v}->addItem(${cppStr(item.toLowerCase())}, ${cppStr(item)});`);
        emitted.add('items');
        break;
      case 'CodeBlock':
        lines.push(`auto* ${v} = new CodeBlock(${cppStr(p.code ?? '')}, ${parentArg});`);
        if (p.headerText) lines.push(`${v}->setHeaderText(${cppStr(p.headerText)});`);
        if (p.language) lines.push(`${v}->setLanguage(${cppStr(p.language)});`);
        emitted.add('code');
        emitted.add('headerText');
        emitted.add('language');
        break;
      case 'DiffView':
        lines.push(`auto* ${v} = new DiffView(${parentArg});`);
        lines.push(`${v}->setOriginalTitle(${cppStr(p.originalTitle ?? 'Original')});`);
        lines.push(`${v}->setModifiedTitle(${cppStr(p.modifiedTitle ?? 'Modified')});`);
        if (p.language) lines.push(`${v}->setLanguage(${cppStr(p.language)});`);
        if (p.viewMode) lines.push(`${v}->setViewMode(DiffView::ViewMode::${p.viewMode});`);
        if (typeof p.wordDiffEnabled === 'boolean') lines.push(`${v}->setWordDiffEnabled(${p.wordDiffEnabled});`);
        lines.push(`${v}->setOriginalText(${cppStr(p.originalText ?? '')});`);
        lines.push(`${v}->setModifiedText(${cppStr(p.modifiedText ?? '')});`);
        if (p.minHeight !== undefined) lines.push(`${v}->setMinimumHeight(${p.minHeight});`);
        emitted.add('originalTitle');
        emitted.add('modifiedTitle');
        emitted.add('language');
        emitted.add('viewMode');
        emitted.add('wordDiffEnabled');
        emitted.add('originalText');
        emitted.add('modifiedText');
        emitted.add('minHeight');
        break;
      case 'MarkdownView':
        lines.push(`auto* ${v} = new MarkdownView(${parentArg});`);
        lines.push(`${v}->setMarkdown(${cppStr(p.markdown ?? '')});`);
        if (typeof p.streaming === 'boolean') lines.push(`${v}->setStreaming(${p.streaming});`);
        if (typeof p.scrollable === 'boolean') lines.push(`${v}->setScrollable(${p.scrollable});`);
        if (typeof p.frameVisible === 'boolean') lines.push(`${v}->setFrameVisible(${p.frameVisible});`);
        if (typeof p.codeBlockWordWrap === 'boolean') lines.push(`${v}->setCodeBlockWordWrap(${p.codeBlockWordWrap});`);
        if (p.codeBlockMaxVisibleLines !== undefined) lines.push(`${v}->setCodeBlockMaxVisibleLines(${p.codeBlockMaxVisibleLines});`);
        if (p.minHeight !== undefined) lines.push(`${v}->setMinimumHeight(${p.minHeight});`);
        emitted.add('markdown');
        emitted.add('streaming');
        emitted.add('scrollable');
        emitted.add('frameVisible');
        emitted.add('codeBlockWordWrap');
        emitted.add('codeBlockMaxVisibleLines');
        emitted.add('minHeight');
        break;
      case 'PromptComposer': {
        lines.push(`auto* ${v} = new PromptComposer(${cppStr(p.placeholderText ?? 'Ask anything...')}, ${parentArg});`);
        if (p.text) lines.push(`${v}->setText(${cppStr(p.text)});`);
        if (p.submitBehavior) lines.push(`${v}->setSubmitBehavior(PromptComposer::SubmitBehavior::${p.submitBehavior});`);
        if (typeof p.generating === 'boolean') lines.push(`${v}->setGenerating(${p.generating});`);
        if (typeof p.readOnly === 'boolean') lines.push(`${v}->setReadOnly(${p.readOnly});`);
        if (typeof p.attachButtonVisible === 'boolean') lines.push(`${v}->setAttachButtonVisible(${p.attachButtonVisible});`);
        if (typeof p.frameVisible === 'boolean') lines.push(`${v}->setFrameVisible(${p.frameVisible});`);
        if (typeof p.footerHintVisible === 'boolean') lines.push(`${v}->setFooterHintVisible(${p.footerHintVisible});`);
        if (p.maxLength !== undefined) lines.push(`${v}->setMaxLength(${p.maxLength});`);
        const modes = promptModes(p.modeOptions);
        if (modes.length) lines.push(`${v}->setModeOptions({${modes.map(cppStr).join(', ')}});`);
        const attachments = promptAttachments(p.attachments);
        if (attachments.length) {
          const records = attachments.map(a =>
            `PromptAttachment(${[a.label, a.badgeText, a.detail, a.id].map(cppStr).join(', ')})`);
          lines.push(`${v}->setAttachments({`, ...records.map(record => `    ${record},`), '});');
        }
        if (p.minHeight !== undefined) lines.push(`${v}->setMinimumHeight(${p.minHeight});`);
        ['placeholderText', 'text', 'attachments', 'modeOptions', 'submitBehavior', 'generating', 'readOnly', 'attachButtonVisible', 'frameVisible', 'footerHintVisible', 'maxLength', 'minHeight'].forEach((k) => emitted.add(k));
        break;
      }
      case 'InfoBar':
        lines.push(`auto* ${v} = new InfoBar(${parentArg});`);
        lines.push(`${v}->setTitle(${cppStr(p.title ?? 'Status')});`);
        lines.push(`${v}->setMessage(${cppStr(p.message ?? '')});`);
        if (p.severity && p.severity !== 'Informational') lines.push(`${v}->setSeverity(InfoBar::${p.severity});`);
        if (typeof p.isClosable === 'boolean') lines.push(`${v}->setIsClosable(${p.isClosable});`);
        emitted.add('isClosable');
        lines.push(`${v}->setIsOpen(true);`);
        emitted.add('title');
        emitted.add('message');
        emitted.add('severity');
        break;
      case 'InfoBadge':
        lines.push(`auto* ${v} = new InfoBadge(${parentArg});`);
        lines.push(`${v}->setValue(${p.value ?? 5});`);
        if (p.status && p.status !== 'Informational') lines.push(`${v}->setStatus(InfoBadge::InfoBadgeStatus::${p.status});`);
        if (p.displayMode && p.displayMode !== 'Auto') lines.push(`${v}->setDisplayMode(InfoBadge::InfoBadgeDisplayMode::${p.displayMode});`);
        emitted.add('value');
        emitted.add('status');
        emitted.add('displayMode');
        break;
      case 'Avatar':
        lines.push(`auto* ${v} = new Avatar(${parentArg});`);
        lines.push(`${v}->setName(${cppStr(p.name ?? 'User')});`);
        if (p.avatarSize && p.avatarSize !== 'Medium') lines.push(`${v}->setAvatarSize(Avatar::AvatarSize::${p.avatarSize});`);
        if (p.presence && p.presence !== 'None') lines.push(`${v}->setPresence(Avatar::PresenceStatus::${p.presence});`);
        emitted.add('name');
        emitted.add('avatarSize');
        emitted.add('presence');
        break;
      case 'ProgressBar':
      case 'ProgressRing':
        lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
        lines.push(`${v}->setMinimum(${Math.round(p.minimum ?? 0)});`);
        lines.push(`${v}->setMaximum(${Math.round(p.maximum ?? 100)});`);
        lines.push(`${v}->setValue(${Math.round(p.value ?? 64)});`);
        if (node.type === 'ProgressRing') {
          lines.push(`${v}->setIsIndeterminate(false);`);
          lines.push(`${v}->setIsActive(true);`);
          lines.push(`${v}->setBackgroundVisible(true);`);
        }
        emitted.add('minimum');
        emitted.add('maximum');
        emitted.add('value');
        break;
      case 'Breadcrumb':
        lines.push(`auto* ${v} = new Breadcrumb(${parentArg});`);
        lines.push(`${v}->setItems({${(p.items || ['Home']).map(cppStr).join(', ')}});`);
        emitted.add('items');
        break;
      case 'Stepper':
        lines.push(`auto* ${v} = new Stepper(${parentArg});`);
        for (const step of p.items || ['Step 1', 'Step 2']) lines.push(`${v}->addItem(${cppStr(step)});`);
        lines.push(`${v}->setCurrentIndex(${p.currentIndex ?? 0});`);
        emitted.add('items');
        emitted.add('currentIndex');
        break;
      case 'Pivot':
      case 'SelectorBar':
        lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
        for (const item of p.items || ['Tab 1', 'Tab 2']) lines.push(`${v}->addItem(${cppStr(item)});`);
        lines.push(`${v}->setSelectedIndex(${p.selectedIndex ?? 0});`);
        emitted.add('items');
        emitted.add('selectedIndex');
        break;
      case 'TabView':
        lines.push(`auto* ${v} = new TabView(${parentArg});`);
        for (const item of p.tabs || p.items || ['Tab 1', 'Tab 2']) lines.push(`${v}->addTab(${cppStr(item)});`);
        lines.push(`${v}->setSelectedIndex(${p.selectedIndex ?? 0});`);
        emitted.add('items');
        emitted.add('tabs');
        emitted.add('selectedIndex');
        break;
      case 'MenuBar':
        lines.push(`auto* ${v} = new FluentMenuBar(${parentArg});`);
        for (const item of p.items || ['File', 'Edit']) lines.push(`${v}->addMenu(new FluentMenu(${cppStr(item)}, ${v}));`);
        emitted.add('items');
        break;
      case 'CommandBar':
        headers.add('<QAction>');
        lines.push(`auto* ${v} = new CommandBar(${parentArg});`);
        for (const item of p.items || ['New', 'Save']) lines.push(`${v}->addPrimaryAction(new QAction(${cppStr(item)}, ${v}));`);
        emitted.add('items');
        break;
      case 'ImageViewer': {
        lines.push(`auto* ${v} = new ImageViewer(${parentArg});`);
        if (p.svg) {
          headers.add('<QBuffer>');
          headers.add('<QImageReader>');
          const buffer = safeIdent(`${v}Svg`, usedVars);
          const reader = safeIdent(`${v}Reader`, usedVars);
          lines.push(`QBuffer ${buffer};`,
            `${buffer}.setData(${cppStr(p.svg)}.toUtf8());`,
            `${buffer}.open(QIODevice::ReadOnly);`,
            `QImageReader ${reader}(&${buffer}, "svg");`,
            `${reader}.setScaledSize(${reader}.size().scaled(QSize(640, 380), Qt::KeepAspectRatio));`,
            `${v}->setImage(${reader}.read());`);
        }
        break;
      }
      case 'DataGrid': {
        headers.add('<QStandardItemModel>');
        headers.add('<QStandardItem>');
        const mv = safeIdent(`${v}Model`, usedVars);
        lines.push(`auto* ${v} = new DataGrid(${parentArg});`);
        lines.push(`auto* ${mv} = new QStandardItemModel(${v});`);
        if (p.minHeight !== undefined) lines.push(`${v}->setMinimumHeight(${p.minHeight});`);
        emitted.add('minHeight');
        const table = tableContents(p);
        if (table.headers.length) {
          lines.push(`${mv}->setHorizontalHeaderLabels({${table.headers.map(cppStr).join(', ')}});`);
        }
        headers.add('<QList>');
        for (const row of table.rows) {
          const cells = row.map(cell => `new QStandardItem(${cppStr(cell)})`).join(', ');
          lines.push(`${mv}->appendRow(QList<QStandardItem*>{${cells}});`);
        }
        lines.push(`${v}->setModel(${mv});`);
        emitted.add('headers');
        emitted.add('modelData');
        emitted.add('items');
        break;
      }
      case 'ListView':
      case 'GridView':
      case 'FlowView':
      case 'TreeView':
      case 'Timeline':
      case 'Transfer':
      case 'FileListView':
      case 'MultiSelectComboBox':
      case 'TreeSelect': {
        headers.add('<QStandardItemModel>');
        headers.add('<QStandardItem>');
        const mv = safeIdent(`${v}Model`, usedVars);
        lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
        lines.push(`auto* ${mv} = new QStandardItemModel(${v});`);
        for (const item of p.items || ['Row 1', 'Row 2']) lines.push(`${mv}->appendRow(new QStandardItem(${cppStr(item)}));`);
        lines.push(`${v}->setModel(${mv});`);
        emitted.add('items');
        break;
      }
      case 'TitleBar':
        headers.add('<FluentQt/TextFields.h>');
        namespaces.add('fluent::textfields');
        lines.push(`auto* ${v} = new TitleBar(${parentArg});`);
        lines.push(`${v}->setContentWidget(new Label(${cppStr(p.title ?? 'Fluent Window')}, ${v}));`);
        emitted.add('title');
        break;
      case 'FontIcon':
        headers.add('<FluentQt/Design.h>');
        lines.push(`auto* ${v} = new FontIcon(${cppIconExpr(p.glyph || 'Settings')}, ${parentArg});`);
        lines.push(`${v}->setIconSize(${p.iconSize ?? 24});`);
        emitted.add('glyph');
        emitted.add('iconSize');
        break;
      case 'QmlView': {
        headers.add('<QUrl>');
        const sessVar = `${v}Session`;
        lines.push(`auto* ${sessVar} = new QmlSession(${parentArg}, ${parentArg});`);
        lines.push(`${sessVar}->activate();`);
        lines.push(`auto* ${v} = ${sessVar}->isActive() ? ${sessVar}->createView(${parentArg}) : new QmlView(${parentArg});`);
        lines.push(`${v}->setMinimumHeight(${p.minHeight ?? 160});`);
        const sample = p.sample || 'Basic';
        if (sample === 'Context' || sample === 'Action') {
          const contextType = sample === 'Context' ? 'QLineEdit' : 'QSpinBox';
          headers.add(`<${contextType}>`);
          lines.push(`auto* ${v}Context = new ${contextType}(${v});`, `${v}Context->hide();`);
          if (sample === 'Context') lines.push(`${v}Context->setText(${cppStr(p.contextText)});`);
          lines.push(`${v}->setContextObject(${cppStr(sample === 'Context' ? 'widgetInput' : 'widgetProgress')}, ${v}Context);`);
        }
        lines.push(`${v}->load(QUrl(${cppStr(qmlScenes[sample])}));`);
        emitted.add('sample');
        emitted.add('minHeight');
        break;
      }
      default:
        lines.push(`auto* ${v} = new ${node.type}(${parentArg});`);
        break;
    }
    emitSchemaPropsCpp(v, node, emitted);
    if (p.enabled === false) lines.push(`${v}->setEnabled(false);`);
    return v;
  }

  const rootVar = scanAndEmit(doc.root, 'root', null);
  const sortedHeaders = [...headers].sort();
  const usingLines = [...namespaces].sort().map((ns) => `using namespace ${ns};`);

  return [
    ...sortedHeaders.map((h) => `#include ${h}`),
    '',
    'QWidget* createStudioPage(QWidget* parent = nullptr)',
    '{',
    ...usingLines.map((u) => `    ${u}`),
    '',
    ...lines.map((l) => `    ${l}`),
    `    return ${rootVar};`,
    '}',
  ].join('\n');
}

function pyStr(str) {
  return JSON.stringify(String(str ?? ''));
}

export function generatePython(doc, extraSchemas = {}) {
  doc = documentForExport(doc);
  const fluentImports = new Map();
  const qtWidgets = new Set(['QWidget']);
  const qtCore = new Set();
  const qtGui = new Set();
  const lines = [];
  const usedVars = new Set(['parent']);

  function needFluent(mod, cls) {
    if (!fluentImports.has(mod)) fluentImports.set(mod, new Set());
    fluentImports.get(mod).add(cls);
  }

  function resolvePythonEnumPrefix(prefix) {
    if (!prefix) return '';
    if (prefix.startsWith('Qt.')) {
      qtCore.add('Qt');
    } else if (prefix.startsWith('Q')) {
      const cls = prefix.slice(0, prefix.indexOf('.'));
      if (cls) qtWidgets.add(cls);
    } else if (prefix.startsWith('fluentqt.')) {
      const parts = prefix.split('.');
      if (parts.length >= 3) {
        if (['Button', 'CheckBox', 'RadioButton', 'ToggleSwitch', 'ComboBox', 'Slider', 'RangeSlider', 'RatingControl', 'ColorPicker', 'FileDropZone', 'MultiSelectComboBox', 'TreeSelect', 'Label', 'LineEdit', 'PasswordBox', 'NumberBox', 'TextEdit', 'AutoSuggestBox', 'TagInput', 'CodeBlock', 'DiffView', 'MarkdownView', 'PromptComposer', 'FlexLayout', 'SettingCard', 'HeatMapChart', 'SelectionMode'].includes(parts[1])) {
          needFluent('fluentqt', parts[1]);
        } else {
          needFluent(`${parts[0]}.${parts[1]}`, parts[2]);
        }
      }
    }
    return prefix;
  }

  function emitSchemaPropsPython(v, node, emittedKeys) {
    const schema = extraSchemas?.[node.type];
    const pending = collectPendingSchemaFields(node, schema, emittedKeys);
    const p = node.props || {};
    for (const item of pending) {
      if (item.kind === 'axis-group') {
        const setter = item.setter || toSetterName(item.property);
        if (!setter) continue;
        const axisVal = (axisKey) => {
          const peer = item.peers.find((f) => (f.pointAxis || f.sizeAxis || f.pointFAxis || f.vectorAxis || (f.id.endsWith('X') ? 'x' : 'y')) === axisKey);
          if (!peer) return 0;
          return p[peer.id] ?? peer.default ?? 0;
        };
        const first = item.peers[0];
        if (first.sizeAxis) {
          qtCore.add('QSize');
          lines.push(`${v}.${setter}(QSize(${Math.round(axisVal('width'))}, ${Math.round(axisVal('height'))}))`);
        } else if (first.pointFAxis) {
          qtCore.add('QPointF');
          lines.push(`${v}.${setter}(QPointF(${Number(axisVal('x'))}, ${Number(axisVal('y'))}))`);
        } else if (first.vectorAxis) {
          qtGui.add('QVector3D');
          lines.push(`${v}.${setter}(QVector3D(${Number(axisVal('x'))}, ${Number(axisVal('y'))}, ${Number(axisVal('z'))}))`);
        } else {
          qtCore.add('QPoint');
          lines.push(`${v}.${setter}(QPoint(${Math.round(axisVal('x'))}, ${Math.round(axisVal('y'))}))`);
        }
        continue;
      }

      const { field, val } = item;
      const id = field.id;
      if (id === 'icon') {
        if (typeof val === 'string' && safeKey(val) && val !== 'None') {
          needFluent('fluentqt.design', 'Typography');
          lines.push(`${v}.setIconGlyph(${pyIconExpr(val)})`);
        }
        continue;
      }
      if (id === 'cornerRadius') {
        if (val !== null) {
          const r = Math.round(Number(val) || 0);
          qtCore.add('QMargins');
          lines.push(`${v}.setCornerRadii(QMargins(${r}, ${r}, ${r}, ${r}))`);
        }
        continue;
      }

      const setter = field.setter || toSetterName(field.property || id);
      if (!setter) continue;
      if ((field.glyphEnum || field.type === 'enum') && !safeKey(String(val))) continue;
      if (field.glyphEnum) {
        if (typeof val === 'string' && safeKey(val) && val !== 'None') {
          needFluent('fluentqt.design', 'Typography');
          lines.push(`${v}.${setter}(${pyIconExpr(val)})`);
        }
      } else if (field.type === 'enum') {
        const prefix = resolvePythonEnumPrefix(field.pythonPrefix || '');
        lines.push(`${v}.${setter}(${prefix}${val})`);
      } else if (field.type === 'boolean') {
        lines.push(`${v}.${setter}(${val ? 'True' : 'False'})`);
      } else if (field.type === 'number') {
        const num = field.integer ? Math.round(Number(val)) : Number(val);
        if (Number.isFinite(num)) lines.push(`${v}.${setter}(${num})`);
      } else if (field.type === 'text') {
        lines.push(`${v}.${setter}(${pyStr(val)})`);
      } else if (field.type === 'color') {
        qtGui.add('QColor');
        lines.push(`${v}.${setter}(QColor(${pyStr(val)}))`);
      } else if (field.type === 'date') {
        qtCore.add('QDate');
        qtCore.add('Qt');
        lines.push(`${v}.${setter}(QDate.fromString(${pyStr(val)}, Qt.DateFormat.ISODate))`);
      } else if (field.type === 'time') {
        qtCore.add('QTime');
        qtCore.add('Qt');
        lines.push(`${v}.${setter}(QTime.fromString(${pyStr(val)}, Qt.DateFormat.ISODate))`);
      } else if (field.type === 'datetime') {
        qtCore.add('QDateTime');
        qtCore.add('Qt');
        lines.push(`${v}.${setter}(QDateTime.fromString(${pyStr(val)}, Qt.DateFormat.ISODate))`);
      } else if (field.type === 'string-list' && Array.isArray(val) && !field.itemList) {
        lines.push(`${v}.${setter}(${JSON.stringify(val)})`);
      }
    }
  }

  function emitNode(node, fixedVar, parentExpr) {
    const p = node.props || {};
    const v = fixedVar || safeIdent(node.id, usedVars);
    const parentArg = parentExpr ?? 'parent';

    if (node.type === 'VBox' || node.type === 'HBox' || node.type === 'Grid') {
      const layCls = node.type === 'VBox' ? 'QVBoxLayout' : (node.type === 'HBox' ? 'QHBoxLayout' : 'QGridLayout');
      qtWidgets.add(layCls);
      const layVar = `${v}_layout`;
      const pad = p.padding ?? (node.type === 'VBox' ? 16 : 0);
      lines.push(`${v} = QWidget(${parentArg})`);
      lines.push(`${layVar} = ${layCls}(${v})`);
      lines.push(`${layVar}.setContentsMargins(${pad}, ${pad}, ${pad}, ${pad})`);
      lines.push(`${layVar}.setSpacing(${p.spacing ?? 12})`);
      (node.children || []).forEach((child, idx) => {
        const cv = safeIdent(child.id, usedVars);
        emitNode(child, cv, v);
        if (node.type === 'Grid') {
          const cols = Math.max(1, Math.min(4, p.columns ?? 2));
          lines.push(`${layVar}.addWidget(${cv}, ${Math.floor(idx / cols)}, ${idx % cols})`);
        } else {
          lines.push(`${layVar}.addWidget(${cv})`);
        }
      });
      if (hasRowStretch(node)) lines.push(`${layVar}.addStretch(1)`);
      return v;
    }

    const meta = STUDIO_CATALOG[node.type];
    needFluent(meta.pyModule, meta.pyClass);

    if (node.type === 'AnchorBox') {
      needFluent('fluentqt.foundation', 'anchors');
      const layVar = `${v}_layout`;
      const pad = p.padding ?? 12;
      lines.push(`${v} = QWidget(${parentArg})`);
      lines.push(`${v}.setMinimumHeight(${p.minHeight ?? 220})`);
      lines.push(`${layVar} = AnchorLayout(${v})`);
      (node.children || []).forEach((child, idx) => {
        const cv = safeIdent(child.id, usedVars);
        const cp = child.props || {};
        emitNode(child, cv, v);
        const m = cp.anchorMargin ?? pad;
        const ox = cp.anchorOffsetX ?? 0;
        const pos = cp.anchorPosition || ((idx === 0 && (child.type === 'ParticleBackdrop' || child.type === 'Card')) ? 'Fill' : 'TopLeft');
        const oy = cp.anchorOffsetY ?? ((pos === 'TopLeft' && !cp.anchorPosition) ? idx * 44 : 0);
        let specExpr = `top=(${v}, ${m + oy}), left=(${v}, ${m + ox})`;
        if (pos === 'Fill') specExpr = `fill=${m}`;
        else if (pos === 'TopCenter') specExpr = `top=(${v}, ${m + oy}), horizontal_center=(${v}, ${ox})`;
        else if (pos === 'TopRight') specExpr = `top=(${v}, ${m + oy}), right=(${v}, ${-m + ox})`;
        else if (pos === 'Center') {
          specExpr = (ox === 0 && oy === 0)
            ? `center_in=${v}`
            : `horizontal_center=(${v}, ${ox}), vertical_center=(${v}, ${oy})`;
        }
        else if (pos === 'BottomLeft') specExpr = `bottom=(${v}, ${-m + oy}), left=(${v}, ${m + ox})`;
        else if (pos === 'BottomCenter') specExpr = `bottom=(${v}, ${-m + oy}), horizontal_center=(${v}, ${ox})`;
        else if (pos === 'BottomRight') specExpr = `bottom=(${v}, ${-m + oy}), right=(${v}, ${-m + ox})`;
        else if (pos === 'TopBar') specExpr = `top=(${v}, ${m + oy}), left=(${v}, ${m}), right=(${v}, ${-m})`;
        else if (pos === 'BottomBar') specExpr = `bottom=(${v}, ${-m + oy}), left=(${v}, ${m}), right=(${v}, ${-m})`;
        else if (pos === 'LeftDock') specExpr = `left=(${v}, ${m + ox}), top=(${v}, ${m}), bottom=(${v}, ${-m})`;
        else if (pos === 'RightDock') specExpr = `right=(${v}, ${-m + ox}), top=(${v}, ${m}), bottom=(${v}, ${-m})`;
        lines.push(`${layVar}.addWidget(${cv}, anchors(${specExpr}))`);
      });
      return v;
    }

    if (node.type === 'FlexLayout') {
      const layVar = `${v}_layout`;
      const pad = p.padding ?? 12;
      lines.push(`${v} = QWidget(${parentArg})`);
      if (p.minHeight !== undefined) lines.push(`${v}.setMinimumHeight(${p.minHeight})`);
      lines.push(`${layVar} = FlexLayout(${v})`);
      lines.push(`${layVar}.setContentsMargins(${pad}, ${pad}, ${pad}, ${pad})`);
      lines.push(`${layVar}.setDirection(FlexLayout.Direction.${p.direction || 'Row'})`);
      lines.push(`${layVar}.setWrap(FlexLayout.Wrap.${p.wrap || 'Wrap'})`);
      lines.push(`${layVar}.setJustifyContent(FlexLayout.JustifyContent.${p.justifyContent || 'FlexStart'})`);
      lines.push(`${layVar}.setAlignItems(FlexLayout.AlignItems.${p.alignItems || 'Stretch'})`);
      lines.push(`${layVar}.setRowGap(${p.rowGap ?? 8})`);
      lines.push(`${layVar}.setColumnGap(${p.columnGap ?? 8})`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        emitNode(child, cv, v);
        lines.push(`${layVar}.addWidget(${cv})`);
      }
      return v;
    }

    if (node.type === 'Window') {
      qtWidgets.add('QVBoxLayout');
      const bodyVar = `${v}_body`;
      const layVar = `${v}_layout`;
      const pad = p.padding ?? 16;
      lines.push(`${v} = Window(${parentArg})`);
      lines.push(`${v}.setWindowTitle(${pyStr(p.title ?? 'Fluent Window')})`);
      lines.push(`${bodyVar} = QWidget(${v})`);
      lines.push(`${layVar} = QVBoxLayout(${bodyVar})`);
      lines.push(`${layVar}.setContentsMargins(${pad}, ${pad}, ${pad}, ${pad})`);
      lines.push(`${layVar}.setSpacing(${p.spacing ?? 12})`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        emitNode(child, cv, bodyVar);
        lines.push(`${layVar}.addWidget(${cv})`);
      }
      lines.push(`${v}.setContentWidget(${bodyVar})`);
      emitSchemaPropsPython(v, node, new Set(['title', 'minHeight', 'padding', 'spacing']));
      return v;
    }

    if (node.type === 'ParticleBackdrop') {
      qtWidgets.add('QVBoxLayout');
      const layVar = `${v}_layout`;
      const pad = p.padding ?? 16;
      lines.push(`${v} = ParticleBackdrop(${parentArg})`);
      if (p.effect) lines.push(`${v}.setEffect(ParticleBackdrop.Effect.${p.effect})`);
      if (p.backgroundMode) lines.push(`${v}.setBackgroundMode(ParticleBackdrop.BackgroundMode.${p.backgroundMode})`);
      lines.push(`${v}.setParticleCount(${p.particleCount ?? 180})`);
      lines.push(`${v}.setMinimumHeight(${p.minHeight ?? 200})`);
      lines.push(`${layVar} = QVBoxLayout(${v})`);
      lines.push(`${layVar}.setContentsMargins(${pad}, ${pad}, ${pad}, ${pad})`);
      lines.push(`${layVar}.setSpacing(${p.spacing ?? 10})`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        emitNode(child, cv, v);
        lines.push(`${layVar}.addWidget(${cv})`);
      }
      emitSchemaPropsPython(v, node, new Set(['effect', 'backgroundMode', 'particleCount', 'minHeight', 'padding', 'spacing']));
      return v;
    }

    if (node.type === 'SpatialView' || node.type === 'SpatialItem') {
      needFluent('fluentqt.spatial', 'SpatialSession');
      needFluent('fluentqt.spatial', 'SpatialView');
      qtGui.add('QVector3D');
      const sessVar = `${v}_session`;
      const viewVar = v;
      lines.push(`${sessVar} = SpatialSession(${parentArg}, ${parentArg})`);
      lines.push(`${sessVar}.activate()`);
      lines.push(`${viewVar} = ${sessVar}.createView(${parentArg}) or SpatialView(${parentArg})`);
      if (node.type === 'SpatialView') {
        const zoomNum = Number(p.zoom ?? 100);
        const normZoom = zoomNum <= 4 ? zoomNum : (zoomNum / 100);
        lines.push(`${viewVar}.setCameraDistance(${p.cameraDistance ?? 1000})`);
        lines.push(`${viewVar}.setZoom(${normZoom.toFixed(2)})`);
        lines.push(`${viewVar}.setMinimumHeight(${p.minHeight ?? 260})`);
        for (const child of node.children || []) {
          if (child.type === 'SpatialItem') {
            const inner = (child.children || [])[0];
            const cv = safeIdent(`${child.id}_content`, usedVars);
            const itemVar = safeIdent(child.id, usedVars);
            if (inner) emitNode(inner, cv, 'None');
            else {
              needFluent('fluentqt.layout', 'Card');
              lines.push(`${cv} = Card()`);
            }
            const cp = child.props || {};
            const rawScale = Number(cp.scale ?? 100);
            const rawSurf = Number(cp.surfaceIntensity ?? 75);
            lines.push(`${itemVar} = ${viewVar}.addOwnedWidget(${cv})`);
            lines.push(`${itemVar}.setPosition(QVector3D(${cp.positionX ?? cp.posX ?? 0}, ${cp.positionY ?? cp.posY ?? 0}, ${cp.positionZ ?? cp.posZ ?? 40}))`);
            lines.push(`${itemVar}.setRotation(QVector3D(${cp.rotationX ?? cp.rotX ?? 6}, ${cp.rotationY ?? cp.rotY ?? -16}, ${cp.rotationZ ?? cp.rotZ ?? 0}))`);
            lines.push(`${itemVar}.setScale(${(rawScale <= 4 ? rawScale : (rawScale / 100)).toFixed(2)})`);
            lines.push(`${itemVar}.setSurfaceIntensity(${(rawSurf <= 1 ? rawSurf : (rawSurf / 100)).toFixed(2)})`);
            emitSchemaPropsPython(itemVar, child, new Set(['posX', 'posY', 'posZ', 'rotX', 'rotY', 'rotZ', 'positionX', 'positionY', 'positionZ', 'rotationX', 'rotationY', 'rotationZ', 'scale', 'surfaceIntensity']));
          } else {
            const cv = safeIdent(child.id, usedVars);
            emitNode(child, cv, 'None');
            lines.push(`${viewVar}.addOwnedWidget(${cv})`);
          }
        }
        emitSchemaPropsPython(viewVar, node, new Set(['cameraDistance', 'zoom', 'minHeight']));
      } else {
        const inner = (node.children || [])[0];
        const cv = safeIdent(`${node.id}_content`, usedVars);
        const item = safeIdent(`${node.id}_item`, usedVars);
        if (inner) emitNode(inner, cv, 'None');
        else {
          needFluent('fluentqt.layout', 'Card');
          lines.push(`${cv} = Card()`);
        }
        const rawScale = Number(p.scale ?? 100);
        const rawSurf = Number(p.surfaceIntensity ?? 75);
        lines.push(`${item} = ${viewVar}.addOwnedWidget(${cv})`);
        lines.push(`${item}.setPosition(QVector3D(${p.positionX ?? p.posX ?? 0}, ${p.positionY ?? p.posY ?? 0}, ${p.positionZ ?? p.posZ ?? 40}))`);
        lines.push(`${item}.setRotation(QVector3D(${p.rotationX ?? p.rotX ?? 6}, ${p.rotationY ?? p.rotY ?? -16}, ${p.rotationZ ?? p.rotZ ?? 0}))`);
        lines.push(`${item}.setScale(${(rawScale <= 4 ? rawScale : (rawScale / 100)).toFixed(2)})`);
        lines.push(`${item}.setSurfaceIntensity(${(rawSurf <= 1 ? rawSurf : (rawSurf / 100)).toFixed(2)})`);
        emitSchemaPropsPython(item, node, new Set(['posX', 'posY', 'posZ', 'rotX', 'rotY', 'rotZ', 'positionX', 'positionY', 'positionZ', 'rotationX', 'rotationY', 'rotationZ', 'scale', 'surfaceIntensity']));
        return viewVar;
      }
      return viewVar;
    }

    if (node.type === 'Card') {
      qtWidgets.add('QVBoxLayout');
      const layVar = `${v}_layout`;
      const pad = p.padding ?? 16;
      lines.push(`${v} = Card(${parentArg})`);
      if (p.appearance && p.appearance !== 'Layer') lines.push(`${v}.setAppearance(Card.Appearance.${p.appearance})`);
      if (p.borderVisible === false) lines.push(`${v}.setBorderVisible(False)`);
      emitSchemaPropsPython(v, node, new Set(['appearance', 'borderVisible', 'spacing', 'padding']));
      lines.push(`${layVar} = QVBoxLayout(${v})`);
      lines.push(`${layVar}.setContentsMargins(${pad}, ${pad}, ${pad}, ${pad})`);
      lines.push(`${layVar}.setSpacing(${p.spacing ?? 10})`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        emitNode(child, cv, v);
        lines.push(`${layVar}.addWidget(${cv})`);
      }
      return v;
    }

    if (node.type === 'Expander') {
      qtWidgets.add('QVBoxLayout');
      const bodyVar = `${v}_body`;
      const layVar = `${v}_layout`;
      lines.push(`${v} = Expander(${parentArg})`);
      lines.push(`${v}.setHeaderText(${pyStr(p.headerText ?? 'Section')})`);
      lines.push(`${v}.setExpanded(${p.expanded !== false ? 'True' : 'False'})`);
      emitSchemaPropsPython(v, node, new Set(['headerText', 'expanded']));
      if (node[implicitSection]) {
        const child = node.children[0];
        const control = safeIdent(child.id, usedVars);
        emitNode(child, control, v);
        lines.push(`${v}.setOwnedContentWidget(${control})`);
        return v;
      }
      lines.push(`${bodyVar} = QWidget()`);
      lines.push(`${layVar} = QVBoxLayout(${bodyVar})`);
      lines.push(`${layVar}.setContentsMargins(16, 12, 16, 14)`);
      lines.push(`${layVar}.setSpacing(10)`);
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        emitNode(child, cv, bodyVar);
        lines.push(`${layVar}.addWidget(${cv})`);
      }
      lines.push(`${v}.setOwnedContentWidget(${bodyVar})`);
      return v;
    }

    if (node.type === 'Field') {
      lines.push(`${v} = Field(${parentArg})`);
      lines.push(`${v}.setLabelText(${pyStr(p.labelText ?? 'Field')})`);
      if (p.helperText) lines.push(`${v}.setHelperText(${pyStr(p.helperText)})`);
      if (p.required) lines.push(`${v}.setRequired(True)`);
      if (p.labelPosition === 'Leading') lines.push(`${v}.setLabelPosition(Field.LabelPosition.Leading)`);
      if (p.validationState && p.validationState !== 'None') lines.push(`${v}.setValidationState(Field.ValidationState.${p.validationState})`);
      emitSchemaPropsPython(v, node, new Set(['labelText', 'helperText', 'required', 'labelPosition', 'validationState']));
      if ((node.children || []).length > 0) {
        const ed = node.children[0];
        const ev = safeIdent(ed.id, usedVars);
        emitNode(ed, ev, 'None');
        lines.push(`${v}.setOwnedEditor(${ev})`);
      }
      return v;
    }

    if (node.type === 'SettingCard') {
      lines.push(`${v} = SettingCard(${parentArg})`);
      lines.push(`${v}.setTitle(${pyStr(p.title ?? '')})`);
      if (p.description) lines.push(`${v}.setDescription(${pyStr(p.description)})`);
      if (typeof p.iconGlyph === 'string' && safeKey(p.iconGlyph) && p.iconGlyph !== 'None') {
        needFluent('fluentqt.design', 'Typography');
        lines.push(`${v}.setIconGlyph(${pyIconExpr(p.iconGlyph)})`);
      }
      if (p.clickable) lines.push(`${v}.setClickable(True)`);
      if (p.layoutMode && p.layoutMode !== 'Automatic') {
        lines.push(`${v}.setLayoutMode(SettingCard.LayoutMode.${p.layoutMode})`);
      }
      if (p.stackThreshold !== undefined && Number(p.stackThreshold) !== 520) {
        lines.push(`${v}.setStackThreshold(${Math.max(0, Math.round(Number(p.stackThreshold)))})`);
      }
      if (p.appearance && p.appearance !== 'Layer') {
        lines.push(`${v}.setAppearance(SettingCard.Appearance.${p.appearance})`);
      }
      if (p.borderVisible === false) lines.push(`${v}.setBorderVisible(False)`);
      emitSchemaPropsPython(v, node, new Set(['title', 'description', 'iconGlyph', 'clickable', 'layoutMode', 'stackThreshold', 'appearance', 'borderVisible']));
      if ((node.children || []).length > 0) {
        const action = node.children[0];
        const av = safeIdent(action.id, usedVars);
        emitNode(action, av, 'None');
        lines.push(`${v}.setOwnedActionWidget(${av})`);
      }
      return v;
    }

    if (node.type === 'SettingGroup') {
      lines.push(`${v} = SettingGroup(${parentArg})`);
      lines.push(`${v}.setTitle(${pyStr(p.title ?? '')})`);
      if (p.description) lines.push(`${v}.setDescription(${pyStr(p.description)})`);
      if (p.cardSpacing !== undefined && Number(p.cardSpacing) !== 4) {
        lines.push(`${v}.setCardSpacing(${Math.max(0, Math.round(Number(p.cardSpacing)))})`);
      }
      emitSchemaPropsPython(v, node, new Set(['title', 'description', 'cardSpacing']));
      for (const child of node.children || []) {
        const cv = safeIdent(child.id, usedVars);
        emitNode(child, cv, 'None');
        lines.push(`${v}.addOwnedCard(${cv})`);
      }
      return v;
    }

    if (meta.container) {
      lines.push(`${v} = ${meta.pyClass}(${parentArg})`);
      emitSchemaPropsPython(v, node, new Set(['items', 'minHeight']));
      if (node.type === 'ScrollView') {
        qtWidgets.add('QVBoxLayout');
        const inner = `${v}_content`;
        const ilay = `${v}_layout`;
        lines.push(`${inner} = QWidget()`);
        lines.push(`${ilay} = QVBoxLayout(${inner})`);
        for (const child of node.children || []) {
          const cv = safeIdent(child.id, usedVars);
          emitNode(child, cv, inner);
          lines.push(`${ilay}.addWidget(${cv})`);
        }
        lines.push(`${v}.setOwnedContentWidget(${inner})`);
      } else {
        (node.children || []).forEach((child, idx) => {
          const cv = safeIdent(child.id, usedVars);
          emitNode(child, cv, v);
          if (node.type === 'Accordion') lines.push(`${v}.addOwnedItem(${cv})`);
          else if (node.type === 'SplitView') lines.push(`${v}.addOwnedPane(${cv})`);
          else if (node.type === 'FlipView') lines.push(`${v}.addOwnedPage(${cv})`);
          else if (node.type === 'StackView') lines.push(idx === 0 ? `${v}.setInitialOwnedItem(${cv})` : `${v}.pushOwnedItem(${cv})`);
        });
      }
      return v;
    }

    const parentComma = parentArg ? `, ${parentArg}` : '';
    if (CHART_TYPES.has(node.type)) {
      needFluent('fluentqt.charts', 'ChartModel');
      needFluent('fluentqt.charts', 'ChartData');
      qtCore.add('QPointF');
      const mv = safeIdent(`${v}_model`, usedVars);
      const pts = (p.values || [24, 42, 38, 64]).map((n, i) => `QPointF(${i + 1}, ${Number(n) || 0})`).join(', ');
      lines.push(`${v} = ${meta.pyClass}(${parentArg})`);
      if (node.type === 'ChartView' && p.chartType) lines.push(`${v}.setChartType(ChartView.ChartType.${p.chartType})`);
      lines.push(`${mv} = ChartModel(${v})`);
      lines.push(`${mv}.setName(${pyStr(p.seriesName ?? 'Series')})`);
      lines.push(`${mv}.setDataSnapshot(ChartData.fromPoints([${pts}]))`);
      lines.push(`${v}.setModel(${mv})`);
      if (p.title) lines.push(`${v}.setTitle(${pyStr(p.title)})`);
      lines.push(`${v}.setMinimumHeight(${p.minHeight ?? (node.type === 'Sparkline' ? 76 : 200)})`);
      emitSchemaPropsPython(v, node, new Set(['chartType', 'seriesName', 'values', 'title', 'minHeight']));
      return v;
    }

    if (node.type === 'HeatMapChart') {
      needFluent('fluentqt.charts', 'HeatMapModel');
      const matrix = parseHeatMapRows(p.matrixRows).rows;
      const mv = safeIdent(`${v}_model`, usedVars);
      const rowsPy = matrix
        .map((row) => `[${row.map(cell => heatCellLiteral(cell, "float('nan')")).join(', ')}]`)
        .join(', ');
      lines.push(`${v} = ${meta.pyClass}(${parentArg})`);
      lines.push(`${mv} = HeatMapModel(${v})`);
      lines.push(`${mv}.setMatrix([${rowsPy}])`);
      lines.push(`${v}.setModel(${mv})`);
      if (p.title) lines.push(`${v}.setTitle(${pyStr(p.title)})`);
      if (p.coordinateMode) lines.push(`${v}.setCoordinateMode(HeatMapChart.CoordinateMode.${p.coordinateMode})`);
      if (p.colorScale) lines.push(`${v}.setColorScale(HeatMapChart.ColorScale.${p.colorScale})`);
      if (p.colorBarVisible !== undefined) lines.push(`${v}.setColorBarVisible(${p.colorBarVisible ? 'True' : 'False'})`);
      if (p.gridLinesVisible !== undefined) lines.push(`${v}.setGridLinesVisible(${p.gridLinesVisible ? 'True' : 'False'})`);
      if (p.cellValuesVisible !== undefined) lines.push(`${v}.setCellValuesVisible(${p.cellValuesVisible ? 'True' : 'False'})`);
      lines.push(`${v}.setMinimumHeight(${p.minHeight ?? 220})`);
      emitSchemaPropsPython(v, node, new Set(['title', 'coordinateMode', 'colorScale', 'colorBarVisible', 'gridLinesVisible', 'cellValuesVisible', 'matrixRows', 'minHeight']));
      return v;
    }

    if (OVERLAY_TYPES.has(node.type)) {
      needFluent('fluentqt.basicinput', 'Button');
      lines.push(`${v} = Button(${pyStr(p.text ?? `Open ${node.type}`)}${parentComma})`);
      lines.push(`# Trigger ${meta.pyClass} when ${v}.clicked is emitted`);
      return v;
    }

    const pyEmitted = new Set(['enabled']);
    switch (node.type) {
      case 'SplitButton':
      case 'ToggleSplitButton':
      case 'Button':
      case 'ToggleButton':
      case 'HyperlinkButton':
      case 'RepeatButton':
      case 'CheckBox':
      case 'RadioButton':
        lines.push(`${v} = ${meta.pyClass}(${pyStr(p.text ?? node.type)}${parentComma})`);
        pyEmitted.add('text');
        if (node.type === 'Button' && p.fluentStyle && p.fluentStyle !== 'Standard') lines.push(`${v}.setFluentStyle(Button.ButtonStyle.${p.fluentStyle})`);
        if (node.type === 'Button' && p.fluentSize && p.fluentSize !== 'StandardSize') lines.push(`${v}.setFluentSize(Button.ButtonSize.${p.fluentSize})`);
        if (node.type === 'Button' && typeof p.icon === 'string' && safeKey(p.icon) && p.icon !== 'None') {
          needFluent('fluentqt.design', 'Typography');
          lines.push(`${v}.setIconGlyph(${pyIconExpr(p.icon)})`);
        }
        pyEmitted.add('fluentStyle');
        pyEmitted.add('fluentSize');
        pyEmitted.add('icon');
        if (node.type === 'CheckBox') {
          const state = checkboxState(p);
          if (p.tristate) lines.push(`${v}.setTristate(True)`);
          if (state === 'PartiallyChecked') {
            qtCore.add('Qt');
            lines.push(`${v}.setCheckState(Qt.CheckState.PartiallyChecked)`);
          } else if (state === 'Checked') {
            lines.push(`${v}.setChecked(True)`);
          }
          pyEmitted.add('checked');
          pyEmitted.add('checkState');
          pyEmitted.add('tristate');
        } else if (node.type === 'ToggleButton' || node.type === 'RadioButton') {
          if (p.checked) lines.push(`${v}.setChecked(True)`);
          pyEmitted.add('checked');
        }
        break;
      case 'CompoundButton':
        lines.push(`${v} = CompoundButton(${pyStr(p.text ?? 'Action')}, ${pyStr(p.secondaryText ?? '')}${parentComma})`);
        pyEmitted.add('text');
        pyEmitted.add('secondaryText');
        break;
      case 'ToggleSwitch':
        lines.push(`${v} = ToggleSwitch(${parentArg})`);
        if (p.onContent) lines.push(`${v}.setOnContent(${pyStr(p.onContent)})`);
        if (p.offContent) lines.push(`${v}.setOffContent(${pyStr(p.offContent)})`);
        pyEmitted.add('onContent');
        pyEmitted.add('offContent');
        if (p.isOn) lines.push(`${v}.setIsOn(True)`);
        pyEmitted.add('isOn');
        break;
      case 'ComboBox':
        lines.push(`${v} = ComboBox(${parentArg})`);
        lines.push(`${v}.addItems(${JSON.stringify(p.items || ['Option A', 'Option B'])})`);
        pyEmitted.add('items');
        break;
      case 'Slider':
      case 'RangeSlider':
        qtCore.add('Qt');
        lines.push(`${v} = ${node.type}(${p.orientation === 'Vertical' ? 'Qt.Orientation.Vertical' : 'Qt.Orientation.Horizontal'}${parentComma})`);
        lines.push(`${v}.setRange(${p.minimum ?? 0}, ${p.maximum ?? 100})`);
        if (node.type === 'Slider') lines.push(`${v}.setValue(${p.value ?? 45})`);
        else lines.push(`${v}.setValues(${p.lowerValue ?? 20}, ${p.upperValue ?? 75})`);
        pyEmitted.add('orientation');
        pyEmitted.add('minimum');
        pyEmitted.add('maximum');
        pyEmitted.add('value');
        pyEmitted.add('lowerValue');
        pyEmitted.add('upperValue');
        break;
      case 'RatingControl':
        lines.push(`${v} = RatingControl(${parentArg})`);
        if (p.maxRating !== undefined) lines.push(`${v}.setMaxRating(${p.maxRating})`);
        lines.push(`${v}.setValue(${p.value ?? 4})`);
        pyEmitted.add('maxRating');
        pyEmitted.add('value');
        break;
      case 'Label': {
        lines.push(`${v} = Label(${pyStr(p.text ?? 'Label')}${parentComma})`);
        if (typeof p.wordWrap === 'boolean') {
          lines.push(`${v}.setWordWrap(${p.wordWrap ? 'True' : 'False'})`);
          pyEmitted.add('wordWrap');
        }
        const typo = p.fluentTypography || p.typography;
        if (typo && typo !== 'Body') {
          needFluent('fluentqt.design', 'Typography');
          lines.push(`${v}.setFluentTypography(Typography.FontRole.${typo})`);
        }
        pyEmitted.add('text');
        pyEmitted.add('typography');
        pyEmitted.add('fluentTypography');
        break;
      }
      case 'ProgressBar':
      case 'ProgressRing':
        lines.push(`${v} = ${meta.pyClass}(${parentArg})`);
        lines.push(`${v}.setMinimum(${p.minimum ?? 0})`);
        lines.push(`${v}.setMaximum(${p.maximum ?? 100})`);
        lines.push(`${v}.setValue(${p.value ?? 64})`);
        if (node.type === 'ProgressRing') {
          lines.push(`${v}.setIsIndeterminate(False)`);
          lines.push(`${v}.setIsActive(True)`);
          lines.push(`${v}.setBackgroundVisible(True)`);
        }
        pyEmitted.add('minimum');
        pyEmitted.add('maximum');
        pyEmitted.add('value');
        break;
      case 'ImageViewer': {
        lines.push(`${v} = ImageViewer(${parentArg})`);
        if (p.svg) {
          qtCore.add('QBuffer');
          qtCore.add('QIODevice');
          qtCore.add('QSize');
          qtCore.add('Qt');
          qtGui.add('QImageReader');
          const buffer = safeIdent(`${v}_svg`, usedVars);
          const reader = safeIdent(`${v}_reader`, usedVars);
          lines.push(`${buffer} = QBuffer()`,
            `${buffer}.setData(${pyStr(p.svg)}.encode("utf-8"))`,
            `${buffer}.open(QIODevice.OpenModeFlag.ReadOnly)`,
            `${reader} = QImageReader(${buffer}, b"svg")`,
            `${reader}.setScaledSize(${reader}.size().scaled(QSize(640, 380), Qt.AspectRatioMode.KeepAspectRatio))`,
            `${v}.setImage(${reader}.read())`);
        }
        break;
      }
      case 'DiffView': {
        lines.push(`${v} = DiffView(${parentArg})`);
        lines.push(`${v}.setOriginalTitle(${pyStr(p.originalTitle ?? 'Original')})`);
        lines.push(`${v}.setModifiedTitle(${pyStr(p.modifiedTitle ?? 'Modified')})`);
        if (p.language) lines.push(`${v}.setLanguage(${pyStr(p.language)})`);
        if (p.viewMode) lines.push(`${v}.setViewMode(DiffView.ViewMode.${p.viewMode})`);
        if (typeof p.wordDiffEnabled === 'boolean') lines.push(`${v}.setWordDiffEnabled(${p.wordDiffEnabled ? 'True' : 'False'})`);
        lines.push(`${v}.setOriginalText(${pyStr(p.originalText ?? '')})`);
        lines.push(`${v}.setModifiedText(${pyStr(p.modifiedText ?? '')})`);
        if (p.minHeight !== undefined) lines.push(`${v}.setMinimumHeight(${p.minHeight})`);
        ['originalTitle', 'modifiedTitle', 'language', 'viewMode', 'wordDiffEnabled', 'originalText', 'modifiedText', 'minHeight'].forEach((k) => pyEmitted.add(k));
        break;
      }
      case 'MarkdownView': {
        lines.push(`${v} = MarkdownView(${parentArg})`);
        lines.push(`${v}.setMarkdown(${pyStr(p.markdown ?? '')})`);
        if (typeof p.streaming === 'boolean') lines.push(`${v}.setStreaming(${p.streaming ? 'True' : 'False'})`);
        if (typeof p.scrollable === 'boolean') lines.push(`${v}.setScrollable(${p.scrollable ? 'True' : 'False'})`);
        if (typeof p.frameVisible === 'boolean') lines.push(`${v}.setFrameVisible(${p.frameVisible ? 'True' : 'False'})`);
        if (typeof p.codeBlockWordWrap === 'boolean') lines.push(`${v}.setCodeBlockWordWrap(${p.codeBlockWordWrap ? 'True' : 'False'})`);
        if (p.codeBlockMaxVisibleLines !== undefined) lines.push(`${v}.setCodeBlockMaxVisibleLines(${p.codeBlockMaxVisibleLines})`);
        if (p.minHeight !== undefined) lines.push(`${v}.setMinimumHeight(${p.minHeight})`);
        ['markdown', 'streaming', 'scrollable', 'frameVisible', 'codeBlockWordWrap', 'codeBlockMaxVisibleLines', 'minHeight'].forEach((k) => pyEmitted.add(k));
        break;
      }
      case 'PromptComposer': {
        needFluent('fluentqt.textfields', 'PromptAttachment');
        lines.push(`${v} = PromptComposer(${pyStr(p.placeholderText ?? 'Ask anything...')}, ${parentArg})`);
        if (p.text) lines.push(`${v}.setText(${pyStr(p.text)})`);
        if (p.submitBehavior) lines.push(`${v}.setSubmitBehavior(PromptComposer.SubmitBehavior.${p.submitBehavior})`);
        if (typeof p.generating === 'boolean') lines.push(`${v}.setGenerating(${p.generating ? 'True' : 'False'})`);
        if (typeof p.readOnly === 'boolean') lines.push(`${v}.setReadOnly(${p.readOnly ? 'True' : 'False'})`);
        if (typeof p.attachButtonVisible === 'boolean') lines.push(`${v}.setAttachButtonVisible(${p.attachButtonVisible ? 'True' : 'False'})`);
        if (typeof p.frameVisible === 'boolean') lines.push(`${v}.setFrameVisible(${p.frameVisible ? 'True' : 'False'})`);
        if (typeof p.footerHintVisible === 'boolean') lines.push(`${v}.setFooterHintVisible(${p.footerHintVisible ? 'True' : 'False'})`);
        if (p.maxLength !== undefined) lines.push(`${v}.setMaxLength(${p.maxLength})`);
        const modes = promptModes(p.modeOptions);
        if (modes.length) lines.push(`${v}.setModeOptions([${modes.map(pyStr).join(', ')}])`);
        const attachments = promptAttachments(p.attachments);
        if (attachments.length) {
          const records = attachments.map(a =>
            `PromptAttachment(${[a.label, a.badgeText, a.detail, a.id].map(pyStr).join(', ')})`);
          lines.push(`${v}.setAttachments([`, ...records.map(record => `    ${record},`), '])');
        }
        if (p.minHeight !== undefined) lines.push(`${v}.setMinimumHeight(${p.minHeight})`);
        ['placeholderText', 'text', 'attachments', 'modeOptions', 'submitBehavior', 'generating', 'readOnly', 'attachButtonVisible', 'frameVisible', 'footerHintVisible', 'maxLength', 'minHeight'].forEach((k) => pyEmitted.add(k));
        break;
      }
      case 'ThoughtChain': {
        needFluent('fluentqt.status_info', 'ThoughtStep');
        lines.push(`${v} = ThoughtChain(${pyStr(p.title ?? 'Thought process')}, ${parentArg})`);
        if (p.subtitle) lines.push(`${v}.setSubtitle(${pyStr(p.subtitle)})`);
        if (typeof p.expanded === 'boolean') lines.push(`${v}.setExpanded(${p.expanded ? 'True' : 'False'})`);
        if (typeof p.collapsible === 'boolean') lines.push(`${v}.setCollapsible(${p.collapsible ? 'True' : 'False'})`);
        if (typeof p.compact === 'boolean') lines.push(`${v}.setCompact(${p.compact ? 'True' : 'False'})`);
        if (typeof p.frameVisible === 'boolean') lines.push(`${v}.setFrameVisible(${p.frameVisible ? 'True' : 'False'})`);
        if (typeof p.connectorLinesVisible === 'boolean') lines.push(`${v}.setConnectorLinesVisible(${p.connectorLinesVisible ? 'True' : 'False'})`);
        if (typeof p.autoExpandRunning === 'boolean') lines.push(`${v}.setAutoExpandRunning(${p.autoExpandRunning ? 'True' : 'False'})`);
        const stepVars = [];
        thoughtSteps(p.items).forEach((parsed, idx) => {
          const sv = safeIdent(`${v}_step_${idx + 1}`, usedVars);
          stepVars.push(sv);
          lines.push(`${sv} = ThoughtStep(${pyStr(parsed.title)}, ThoughtChain.StepStatus.${parsed.status})`);
          lines.push(`${sv}.id = ${pyStr(parsed.id)}`);
          if (parsed.durationMs >= 0) lines.push(`${sv}.durationMs = ${parsed.durationMs}`);
          if (parsed.badgeText) lines.push(`${sv}.badgeText = ${pyStr(parsed.badgeText)}`);
        });
        if (stepVars.length) lines.push(`${v}.setSteps([${stepVars.join(', ')}])`);
        if (p.minHeight !== undefined) lines.push(`${v}.setMinimumHeight(${p.minHeight})`);
        ['title', 'subtitle', 'expanded', 'collapsible', 'compact', 'frameVisible', 'connectorLinesVisible', 'autoExpandRunning', 'items', 'minHeight'].forEach((k) => pyEmitted.add(k));
        break;
      }
      case 'InfoBadge':
      case 'CodeBlock':
      case 'TextEdit': {
        lines.push(`${v} = ${meta.pyClass}(${parentArg})`);
        // These template fields map directly to Qt properties even without a live inspector schema.
        for (const field of meta.propSchema) {
          const value = p[field.key];
          if (pyEmitted.has(field.key) || !['number', 'string', 'boolean'].includes(typeof value)) continue;
          const literal = typeof value === 'boolean' ? (value ? 'True' : 'False') : JSON.stringify(value);
          lines.push(`${v}.setProperty(${pyStr(field.key)}, ${literal})`);
          pyEmitted.add(field.key);
        }
        break;
      }
      case 'DataGrid': {
        qtGui.add('QStandardItemModel');
        qtGui.add('QStandardItem');
        const mv = safeIdent(`${v}_model`, usedVars);
        lines.push(`${v} = DataGrid(${parentArg})`);
        lines.push(`${mv} = QStandardItemModel(${v})`);
        if (p.minHeight !== undefined) lines.push(`${v}.setMinimumHeight(${p.minHeight})`);
        pyEmitted.add('minHeight');
        const table = tableContents(p);
        if (table.headers.length) {
          lines.push(`${mv}.setHorizontalHeaderLabels([${table.headers.map(pyStr).join(', ')}])`);
        }
        for (const row of table.rows) {
          const cells = row.map(cell => `QStandardItem(${pyStr(cell)})`).join(', ');
          lines.push(`${mv}.appendRow([${cells}])`);
        }
        lines.push(`${v}.setModel(${mv})`);
        pyEmitted.add('headers');
        pyEmitted.add('modelData');
        pyEmitted.add('items');
        break;
      }
      case 'ListView':
      case 'GridView':
      case 'FlowView':
      case 'TreeView':
      case 'Timeline':
      case 'Transfer':
      case 'FileListView':
      case 'MultiSelectComboBox':
      case 'TreeSelect': {
        qtGui.add('QStandardItemModel');
        qtGui.add('QStandardItem');
        const mv = safeIdent(`${v}_model`, usedVars);
        lines.push(`${v} = ${meta.pyClass}(${parentArg})`);
        lines.push(`${mv} = QStandardItemModel(${v})`);
        for (const item of p.items || ['Row 1', 'Row 2']) lines.push(`${mv}.appendRow(QStandardItem(${pyStr(item)}))`);
        lines.push(`${v}.setModel(${mv})`);
        pyEmitted.add('items');
        break;
      }
      case 'FontIcon':
        needFluent('fluentqt.design', 'Typography');
        lines.push(`${v} = FontIcon(${pyIconExpr(p.glyph || 'Settings')}${parentComma})`);
        lines.push(`${v}.setIconSize(${p.iconSize ?? 24})`);
        pyEmitted.add('glyph');
        pyEmitted.add('iconSize');
        break;
      case 'QmlView': {
        needFluent('fluentqt.qmlbridge', 'QmlSession');
        qtCore.add('QUrl');
        const sessVar = `${v}_session`;
        lines.push(`${sessVar} = QmlSession(${parentArg}, ${parentArg})`);
        lines.push(`${sessVar}.activate()`);
        lines.push(`${v} = ${sessVar}.createView(${parentArg}) or QmlView(${parentArg})`);
        lines.push(`${v}.setMinimumHeight(${p.minHeight ?? 160})`);
        const sample = p.sample || 'Basic';
        if (sample === 'Context' || sample === 'Action') {
          const contextType = sample === 'Context' ? 'QLineEdit' : 'QSpinBox';
          qtWidgets.add(contextType);
          lines.push(`${v}_context = ${contextType}(${v})`, `${v}_context.hide()`);
          if (sample === 'Context') lines.push(`${v}_context.setText(${pyStr(p.contextText)})`);
          lines.push(`${v}.setContextObject(${pyStr(sample === 'Context' ? 'widgetInput' : 'widgetProgress')}, ${v}_context)`);
        }
        lines.push(`${v}.load(QUrl(${pyStr(qmlScenes[sample])}))`);
        pyEmitted.add('sample');
        pyEmitted.add('minHeight');
        break;
      }
      default:
        lines.push(`${v} = ${meta.pyClass}(${parentArg})`);
        if (p.title && ['SplashScreen', 'FileDropZone'].includes(node.type)) {
          lines.push(`${v}.setTitle(${pyStr(p.title)})`);
          pyEmitted.add('title');
        }
        if (node.type === 'InfoBar') {
          lines.push(`${v}.setTitle(${pyStr(p.title ?? 'Status')})`);
          lines.push(`${v}.setMessage(${pyStr(p.message ?? '')})`);
          if (p.severity) lines.push(`${v}.setSeverity(InfoBar.InfoBarSeverity.${p.severity})`);
          if (typeof p.isClosable === 'boolean') lines.push(`${v}.setIsClosable(${p.isClosable ? 'True' : 'False'})`);
          lines.push(`${v}.setIsOpen(True)`);
          pyEmitted.add('severity');
          pyEmitted.add('isClosable');
          pyEmitted.add('title');
          pyEmitted.add('message');
        }
        if (node.type === 'Avatar') { lines.push(`${v}.setName(${pyStr(p.name ?? 'User')})`); pyEmitted.add('name'); }
        if (node.type === 'Breadcrumb') { lines.push(`${v}.setItems(${JSON.stringify(p.items || ['Home'])})`); pyEmitted.add('items'); }
        if (node.type === 'Stepper' || node.type === 'Pivot' || node.type === 'SelectorBar') {
          for (const item of p.items || ['Step 1', 'Step 2']) lines.push(`${v}.addItem(${pyStr(item)})`);
          pyEmitted.add('items');
        }
        if (node.type === 'TabView') {
          for (const item of p.tabs || p.items || ['Tab 1', 'Tab 2']) lines.push(`${v}.addTab(${pyStr(item)})`);
          pyEmitted.add('items');
          pyEmitted.add('tabs');
        }
        break;
    }
    emitSchemaPropsPython(v, node, pyEmitted);
    if (p.enabled === false) lines.push(`${v}.setEnabled(False)`);
    return v;
  }

  const rootVar = emitNode(doc.root, 'root', 'parent');
  const importLines = [];
  if (qtCore.size) importLines.push(`from PySide6.QtCore import ${[...qtCore].sort().join(', ')}`);
  if (qtGui.size) importLines.push(`from PySide6.QtGui import ${[...qtGui].sort().join(', ')}`);
  importLines.push(`from PySide6.QtWidgets import ${[...qtWidgets].sort().join(', ')}`);
  for (const mod of [...fluentImports.keys()].sort()) {
    importLines.push(`from ${mod} import ${[...fluentImports.get(mod)].sort().join(', ')}`);
  }

  return [
    ...importLines,
    '',
    'def create_studio_page(parent=None):',
    ...lines.map((l) => `    ${l}`),
    `    return ${rootVar}`,
  ].join('\n');
}

function xmlEscape(value) {
  return String(value ?? '')
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;');
}

function xmlProp(name, kind, value, indent) {
  return `${indent}<property name="${xmlEscape(name)}"><${kind}>${xmlEscape(value)}</${kind}></property>`;
}

export function generateDesignerUi(doc) {
  doc = documentForExport(doc);
  const customWidgets = new Map();
  const lines = [
    '<?xml version="1.0" encoding="UTF-8"?>',
    '<ui version="4.0">',
    ' <class>StudioPage</class>',
    ' <widget class="QWidget" name="StudioPage">',
    '  <property name="geometry"><rect><x>0</x><y>0</y><width>880</width><height>640</height></rect></property>',
  ];

  const layoutTypes = ['VBox', 'HBox', 'Grid', 'AnchorBox'];
  const hostForms = ['Window', 'Dialog', 'ContentDialog', 'SpatialItem'];
  const pageMethods = {FlexLayout: 'addFormWidget', Accordion: 'addFormSection', Field: 'setFormPage', SettingCard: 'setFormPage', SettingGroup: 'addFormCard', Expander: 'setFormPage', ScrollView: 'setFormPage'};
  const studioIconCatalog = {
    Settings: 'ic_fluent_settings_20_regular',
    Home: 'ic_fluent_home_20_regular',
    Search: 'ic_fluent_search_20_regular',
    Mail: 'ic_fluent_mail_20_regular',
    Document: 'ic_fluent_document_20_regular',
    Info: 'ic_fluent_info_20_regular',
    Warning: 'ic_fluent_warning_20_regular',
    FavoriteStar: 'ic_fluent_star_20_regular',
  };
  const aliases = {minHeight: 'minimumHeight', typography: 'fluentTypography', colorRole: 'textColorRole'};

  function property(name, value, indent, translatable = true) {
    if (Array.isArray(value)) {
      const entries = value.map(v => `<string>${xmlEscape(v)}</string>`).join('');
      const flags = translatable ? '' : ' notr="true"';
      lines.push(`${indent}<property name="${name}" stdset="0"><stringlist${flags}>${entries}</stringlist></property>`);
    } else if (typeof value === 'boolean' || typeof value === 'number' || typeof value === 'string') {
      const tag = typeof value === 'boolean' ? 'bool'
        : typeof value === 'number' ? (Number.isInteger(value) ? 'number' : 'double') : 'string';
      lines.push(`${indent}<property name="${name}" stdset="0"><${tag}>${xmlEscape(value)}</${tag}></property>`);
    }
  }

  function emitLayout(node, indent, margins) {
    const p = node.props || {};
    const anchored = node.type === 'AnchorBox';
    const grid = node.type === 'Grid';
    const cls = anchored || grid ? 'QGridLayout' : node.type === 'HBox' ? 'QHBoxLayout' : 'QVBoxLayout';
    lines.push(`${indent}<layout class="${cls}" name="layout_${node.id}">`);
    property('spacing', anchored ? 0 : p.spacing ?? 12, indent + ' ');
    for (const [index, side] of ['left', 'top', 'right', 'bottom'].entries()) {
      const fallback = node.type === 'VBox' ? 16 : 0;
      lines.push(xmlProp(side + 'Margin', 'number', margins?.[index] ?? (anchored ? 0 : p.padding ?? fallback), indent + ' '));
    }
    const cols = Math.max(1, Math.min(4, p.columns ?? 2));
    (node.children || []).forEach((child, index) => {
      if (anchored) {
        emitAnchored(child, index, p.padding ?? 12, indent + ' ');
        return;
      }
      const cell = grid ? ` row="${Math.floor(index / cols)}" column="${index % cols}"` : '';
      lines.push(`${indent} <item${cell}>`);
      emitWidget(child, indent + '  ');
      lines.push(`${indent} </item>`);
    });
    if (hasRowStretch(node)) {
      lines.push(`${indent} <item><spacer name="stretch_${node.id}">`,
        xmlProp('orientation', 'enum', 'Qt::Horizontal', indent + '  '),
        `${indent}  <property name="sizeHint"><size><width>0</width><height>0</height></size></property>`,
        `${indent} </spacer></item>`);
    }
    lines.push(`${indent}</layout>`);
  }

  function emitAnchored(child, index, padding, indent) {
    const p = child.props || {};
    const pos = p.anchorPosition || (index === 0 && ['ParticleBackdrop', 'Card'].includes(child.type) ? 'Fill' : 'TopLeft');
    const x = p.anchorOffsetX ?? 0;
    const y = p.anchorOffsetY ?? (p.anchorPosition ? 0 : index * 44);
    const m = p.anchorMargin ?? padding;
    const centerX = pos.includes('Center'), centerY = pos === 'Center';
    const left = pos.includes('Left'), right = pos.includes('Right');
    const top = pos.includes('Top'), bottom = pos.includes('Bottom');
    const horizontal = centerX ? 'HCenter' : left ? 'Left' : right ? 'Right' : '';
    const vertical = centerY ? 'VCenter' : top ? 'Top' : bottom ? 'Bottom' : '';
    const align = [horizontal, vertical].filter(Boolean).map(v => 'Qt::Align' + v).join('|');
    const margins = [
      centerX ? Math.max(0, 2*x) : right ? 0 : m + (left ? x : 0),
      centerY ? Math.max(0, 2*y) : bottom ? 0 : m + (top ? y : 0),
      centerX ? Math.max(0, -2*x) : left ? 0 : m - (right ? x : 0),
      centerY ? Math.max(0, -2*y) : top ? 0 : m - (bottom ? y : 0),
    ];
    lines.push(`${indent}<item row="0" column="0">`);
    lines.push(`${indent} <layout class="QGridLayout" name="anchorLayout_${child.id}">`);
    ['leftMargin','topMargin','rightMargin','bottomMargin'].forEach((side,i) =>
      lines.push(xmlProp(side, 'number', Math.max(0,margins[i]), indent + '  ')));
    lines.push(`${indent}  <item row="0" column="0"${align ? ` alignment="${align}"` : ''}>`);
    emitWidget(child, indent + '   ');
    lines.push(`${indent}  </item></layout></item>`);
  }

  function emitWidget(node, indent, margins) {
    const p = node.props || {};
    const isLayout = layoutTypes.includes(node.type), isHost = hostForms.includes(node.type);
    const cls = STUDIO_CATALOG[node.type].designerClass;
    if (!cls) throw new Error(`Missing Designer registration for ${node.type}`);
    const pageMethod = pageMethods[node.type];
    if (cls !== 'QWidget') customWidgets.set(cls, {
      extendsClass: node.type === 'ComboBox' ? 'QComboBox' : 'QWidget',
      isContainer: node.type === 'Card' || Boolean(pageMethod), pageMethod,
    });
    lines.push(`${indent}<widget class="${cls}" name="${node.id}">`);
    if (isHost) {
      property('fluentFormHost', node.type, indent);
      property('windowTitle', p.title ?? node.type, indent);
      if (node.type === 'SpatialItem') {
        property('fluentItemScale', (p.scale ?? 100) / 100, indent);
        property('fluentItemRotationY', p.rotY ?? -16, indent);
      }
    }
    if (node.type === 'InfoBar') property('isOpen', true, indent);
    if (node.type === 'ImageViewer' && p.svg) {
      lines.push(`${indent} <!-- To display the illustration in Designer, add the SVG to a .qrc and set the pixmap property. -->`);
    }
    if (node.type === 'ComboBox') {
      for (const item of p.items || []) lines.push(`${indent} <item>${xmlProp('text','string',item,'')}</item>`);
    }
    if (node.type === 'DataGrid') {
      const data = xmlEscape(JSON.stringify(tableContents(p)));
      lines.push(`${indent}<property name="formTable" stdset="0"><string notr="true">${data}</string></property>`);
    }
    if (CHART_TYPES.has(node.type)) property('formSeries', [p.seriesName || 'Series', ...(p.values || [])], indent);
    if (node.type === 'HeatMapChart') {
      const data = xmlEscape(JSON.stringify(parseHeatMapRows(p.matrixRows).rows));
      lines.push(`${indent}<property name="formMatrix" stdset="0"><string notr="true">${data}</string></property>`);
    }
    if (node.type === 'PromptComposer') {
      const data = xmlEscape(JSON.stringify(promptAttachments(p.attachments)));
      lines.push(`${indent}<property name="formAttachments" stdset="0"><string notr="true">${data}</string></property>`);
      // Qt 6.2 uic emits C++ QStringList expressions in Python, even for untranslated lists.
      const modes = xmlEscape(JSON.stringify(promptModes(p.modeOptions)));
      lines.push(`${indent}<property name="formModeOptions" stdset="0"><string notr="true">${modes}</string></property>`);
    }
    if (node.type === 'ThoughtChain') {
      const data = xmlEscape(JSON.stringify(thoughtSteps(p.items)));
      lines.push(`${indent}<property name="formSteps" stdset="0"><string notr="true">${data}</string></property>`);
    }
    if (['ListView','Stepper','Breadcrumb','Pivot','SelectorBar'].includes(node.type) && p.items) {
      property('formItems', p.items, indent);
    }
    if (node.type === 'FlexLayout') {
      const options = { ...STUDIO_CATALOG.FlexLayout.defaultProps, ...p };
      for (const key of ['direction', 'wrap', 'justifyContent', 'alignItems']) {
        lines.push(`${indent}<property name="${key}" stdset="0"><string notr="true">${xmlEscape(options[key])}</string></property>`);
      }
      for (const key of ['rowGap', 'columnGap', 'padding']) property(key, options[key], indent);
    }
    if (node.type === 'RatingControl') {
      if (p.maxRating !== undefined) property('maxRating', p.maxRating, indent);
      property('value', p.value ?? 4, indent);
    }
    if (node.type === 'CheckBox') {
      const state = checkboxState(p);
      if (p.tristate !== undefined || state === 'PartiallyChecked') {
        property('tristate', Boolean(p.tristate || state === 'PartiallyChecked'), indent);
      }
      if (state === 'PartiallyChecked') property('formCheckState', 1, indent);
      else property('checked', state === 'Checked', indent);
    }
    for (const [key, value] of Object.entries(p)) {
      if (node.type === 'CheckBox' && ['checked', 'checkState', 'tristate'].includes(key)) continue;
      if (node.type === 'RatingControl' && ['maxRating', 'value'].includes(key)) continue;
      if (node.type === 'SettingCard' && key === 'iconGlyph') {
        property('iconGlyph', value === 'None' ? '' : (studioIconCatalog[value] || value), indent);
        continue;
      }
      if (node.type === 'FlexLayout' && key !== 'minHeight') continue;
      if (node.type === 'DiffView' && key === 'viewMode') {
        property('formUnified', value === 'Unified', indent);
        continue;
      }
      // XML and uic normalize carriage returns in ordinary string properties.
      if (node.type === 'DiffView' && (key === 'originalText' || key === 'modifiedText')
          && typeof value === 'string' && value.includes('\r')) {
        const parts = key === 'originalText' ? 'formOriginalTextParts' : 'formModifiedTextParts';
        property(parts, value.split('\r'), indent, false);
        continue;
      }
      if ((node.type === 'HeatMapChart' && (key === 'coordinateMode' || key === 'colorScale'))
          || (node.type === 'SettingCard' && (key === 'appearance' || key === 'layoutMode'))
          || (node.type === 'PromptComposer' && key === 'submitBehavior')) {
        const formKey = 'form' + key[0].toUpperCase() + key.slice(1);
        lines.push(`${indent}<property name="${formKey}" stdset="0"><string notr="true">${xmlEscape(value)}</string></property>`);
        continue;
      }
      if (['seriesName', 'values', 'matrixRows', 'items', 'headers', 'modelData', 'attachments', 'modeOptions'].includes(key)) continue;
      if (key.startsWith('anchor') || ['padding','align','spacing','columns'].includes(key)) continue;
      if (isLayout && key !== 'minHeight') continue;
      if (isHost && ['title','posX','posY','posZ','rotX','rotY','rotZ','scale'].includes(key)) continue;
      if (cls.endsWith('Button') && (OVERLAY_TYPES.has(node.type) || node.type === 'SplashScreen')) {
        if (['text', 'enabled'].includes(key)) property(key, value, indent);
        else if (key === 'message' || (node.type === 'SplashScreen' && key === 'title')) property('surfaceText', value, indent);
        continue;
      }
      const fieldType = playgroundFields[node.type]?.[key]?.type;
      if (fieldType === 'date' || fieldType === 'time' || fieldType === 'datetime') {
        if (!value) continue;
        // Designer's native datetime element stores wall-clock fields only.
        if (node.type === 'DateTimeRangePicker' && (key === 'startDateTime' || key === 'endDateTime')
            && dateTimeOffsetSuffix(value)) {
          const name = key === 'startDateTime' ? 'formStartDateTime' : 'formEndDateTime';
          lines.push(`${indent}<property name="${name}" stdset="0"><string notr="true">${xmlEscape(value)}</string></property>`);
          continue;
        }
        const [day, clock] = fieldType === 'time' ? ['', value] : value.split('T');
        const parts = [];
        if (day) {
          const [year, month, date] = day.split('-').map(Number);
          if (![year, month, date].every(Number.isInteger)) continue;
          parts.push(`<year>${year}</year><month>${month}</month><day>${date}</day>`);
        }
        if (clock) {
          const match = /^(\d{2}):(\d{2})(?::(\d{2}))?/.exec(clock);
          if (!match) continue;
          parts.push(`<hour>${Number(match[1])}</hour><minute>${Number(match[2])}</minute><second>${Number(match[3] || 0)}</second>`);
        }
        lines.push(`${indent}<property name="${playgroundFields[node.type][key].property || key}"><${fieldType}>${parts.join('')}</${fieldType}></property>`);
        continue;
      }
      property(aliases[key] || key, value, indent);
    }
    if (isLayout || node.type === 'Card' || isHost) {
      emitLayout(node, indent + ' ', margins);
    } else if (pageMethod && node.children?.length) {
      if (node.type === 'Accordion' || node.type === 'FlexLayout' || node.type === 'SettingGroup') node.children.forEach(child => emitWidget(child, indent + ' '));
      else if (node.type === 'Field' || node.type === 'SettingCard' || node[implicitSection]) emitWidget(node.children[0], indent + ' ');
      else if (node.type === 'Expander') emitWidget({ id: node.id + '_body', type: 'VBox', props: { spacing: 10 }, children: node.children }, indent + ' ', [16, 12, 16, 14]);
      else emitWidget({id: node.id + '_body', type: 'VBox', props: {padding: 0}, children: node.children}, indent + ' ');
    } else if (node.children?.length) {
      emitLayout(node, indent + ' ');
    }
    lines.push(`${indent}</widget>`);
  }

  if (hostForms.includes(doc.root.type)) {
    property('fluentFormHost', doc.root.type, '  ');
    property('windowTitle', doc.root.props?.title || doc.root.type, '  ');
    if (doc.root.type === 'SpatialItem') {
      property('fluentItemScale', (doc.root.props?.scale ?? 100) / 100, '  ');
      property('fluentItemRotationY', doc.root.props?.rotY ?? -16, '  ');
    }
    emitLayout(doc.root, '  ');
  } else if (layoutTypes.includes(doc.root.type)) {
    if (doc.root.props?.minHeight) property('minimumHeight', doc.root.props.minHeight, '  ');
    emitLayout(doc.root, '  ');
  } else {
    emitLayout({id: 'studioPage', type: 'VBox', props: {padding: 0}, children: [doc.root]}, '  ');
  }
  lines.push(' </widget>');
  if (customWidgets.size > 0) {
    lines.push(' <customwidgets>');
    for (const [cls, info] of customWidgets.entries()) {
      lines.push('  <customwidget>');
      lines.push(`   <class>${xmlEscape(cls)}</class>`);
      lines.push(`   <extends>${info.extendsClass}</extends>`);
      lines.push('   <header>fluentqt_designer.h</header>');
      if (info.pageMethod) lines.push(`   <addpagemethod>${info.pageMethod}</addpagemethod>`);
      if (info.isContainer) lines.push('   <container>1</container>');
      lines.push('  </customwidget>');
    }
    lines.push(' </customwidgets>');
  }
  lines.push(' <resources/>');
  lines.push(' <connections/>');
  lines.push('</ui>');
  return lines.join('\n');
}

export function encodeShareState(doc) {
  requireValidDocument(doc);
  return encodePreview(doc, MAX_DOCUMENT_BYTES);
}

export function decodeShareState(hashOrToken) {
  try {
    let raw = String(hashOrToken || '').trim();
    if (raw.startsWith('#')) raw = raw.slice(1);
    if (raw.startsWith('state=')) raw = raw.slice(6);
    if (!raw.startsWith('v1.')) return { ok: false, error: 'Unsupported state token prefix.' };
    if (raw.length - 3 > Math.ceil(MAX_DOCUMENT_BYTES * 4 / 3)) return { ok: false, error: 'Studio document is too large.' };
    const doc = decodePreview(raw, MAX_DOCUMENT_BYTES);
    const check = validateDocument(doc);
    if (!check.ok) return check.matrixIssue ? { ...check, document: doc } : check;
    return { ok: true, document: doc };
  } catch (err) {
    return { ok: false, error: err instanceof Error ? err.message : 'Invalid state payload.' };
  }
}

function clampNum(value, min, max) {
  return Math.max(min, Math.min(max, value));
}

function quantizeStep(value, step = 4) {
  return Math.round(value / step) * step;
}

function subtreeDepth(node) {
  const children = node?.children || [];
  if (!children.length) return 1;
  let maxChild = 0;
  for (const child of children) maxChild = Math.max(maxChild, subtreeDepth(child));
  return 1 + maxChild;
}

function pickAnchorSnap(rawVal, candidates) {
  let best = null;
  let bestDist = Infinity;
  for (const cand of candidates) {
    const dist = Math.abs(rawVal - cand.target);
    if (dist > cand.threshold) continue;
    const isBetter = dist < bestDist - 0.5
      || (Math.abs(dist - bestDist) <= 0.5 && cand.kind !== 'sibling' && best?.kind === 'sibling');
    if (isBetter) {
      best = cand;
      bestDist = dist;
    }
  }
  return best;
}

export function resolveAnchorPlacement(parentRect, x, y, childW = 120, childH = 36, padding = 12, siblingRects = []) {
  const pr = parentRect || { x: 0, y: 0, w: 320, h: 220 };
  const pw = Math.max(1, pr.w);
  const ph = Math.max(1, pr.h);
  const cw = Math.max(24, Number(childW) || 120);
  const ch = Math.max(20, Number(childH) || 36);
  const parsedPad = Number(padding);
  const m = clampNum(Math.round(Number.isFinite(parsedPad) ? parsedPad : 12), 0, 96);
  const relX = clampNum(x - pr.x, 0, pw);
  const relY = clampNum(y - pr.y, 0, ph);

  const xCandidates = [
    { target: pw / 2, threshold: 10, guide: pr.x + pw / 2, kind: 'center' },
    { target: m + cw / 2, threshold: 10, guide: pr.x + m, kind: 'left' },
    { target: pw - m - cw / 2, threshold: 10, guide: pr.x + pw - m, kind: 'right' },
  ];
  const yCandidates = [
    { target: ph / 2, threshold: 10, guide: pr.y + ph / 2, kind: 'center' },
    { target: m + ch / 2, threshold: 10, guide: pr.y + m, kind: 'top' },
    { target: ph - m - ch / 2, threshold: 10, guide: pr.y + ph - m, kind: 'bottom' },
  ];

  for (const sr of siblingRects || []) {
    if (!sr || !Number.isFinite(sr.x) || !Number.isFinite(sr.y) || sr.w <= 0 || sr.h <= 0) continue;
    const srLeft = sr.x - pr.x;
    const srCenterX = srLeft + sr.w / 2;
    const srRight = srLeft + sr.w;
    xCandidates.push(
      { target: srCenterX, threshold: 6, guide: pr.x + srCenterX, kind: 'sibling' },
      { target: srLeft + cw / 2, threshold: 6, guide: pr.x + srLeft, kind: 'sibling' },
      { target: srRight - cw / 2, threshold: 6, guide: pr.x + srRight, kind: 'sibling' },
    );

    const srTop = sr.y - pr.y;
    const srCenterY = srTop + sr.h / 2;
    const srBottom = srTop + sr.h;
    yCandidates.push(
      { target: srCenterY, threshold: 6, guide: pr.y + srCenterY, kind: 'sibling' },
      { target: srTop + ch / 2, threshold: 6, guide: pr.y + srTop, kind: 'sibling' },
      { target: srBottom - ch / 2, threshold: 6, guide: pr.y + srBottom, kind: 'sibling' },
    );
  }

  const snapMatchX = pickAnchorSnap(relX, xCandidates);
  const snapMatchY = pickAnchorSnap(relY, yCandidates);
  const snappedRelX = snapMatchX ? clampNum(snapMatchX.target, 0, pw) : relX;
  const snappedRelY = snapMatchY ? clampNum(snapMatchY.target, 0, ph) : relY;
  const snapX = snapMatchX ? Math.round(snapMatchX.guide) : null;
  const snapY = snapMatchY ? Math.round(snapMatchY.guide) : null;
  const snappedXKind = snapMatchX?.kind || null;
  const snappedYKind = snapMatchY?.kind || null;

  const ratioX = snappedRelX / pw;
  const ratioY = snappedRelY / ph;

  let hZone = 'Center';
  if (snappedXKind === 'center') hZone = 'Center';
  else if (snappedXKind === 'left') hZone = 'Left';
  else if (snappedXKind === 'right') hZone = 'Right';
  else if (ratioX < 0.33) hZone = 'Left';
  else if (ratioX > 0.67) hZone = 'Right';

  let vZone = 'Center';
  if (snappedYKind === 'center') vZone = 'Center';
  else if (snappedYKind === 'top') vZone = 'Top';
  else if (snappedYKind === 'bottom') vZone = 'Bottom';
  else if (ratioY < 0.33) vZone = 'Top';
  else if (ratioY > 0.67) vZone = 'Bottom';

  let ox = 0;
  if (hZone === 'Left') {
    if (snappedXKind === 'left') {
      ox = 0;
    } else {
      const rawX = snappedRelX - (m + cw / 2);
      ox = clampNum(snapX !== null ? Math.round(rawX) : quantizeStep(rawX, 2), -1200, 1200);
    }
  } else if (hZone === 'Right') {
    if (snappedXKind === 'right') {
      ox = 0;
    } else {
      const rawX = snappedRelX - (pw - m - cw / 2);
      ox = clampNum(snapX !== null ? Math.round(rawX) : quantizeStep(rawX, 2), -1200, 1200);
    }
  } else if (snappedXKind === 'center') {
    ox = 0;
  } else {
    const rawX = snappedRelX - pw / 2;
    ox = clampNum(snapX !== null ? Math.round(rawX) : quantizeStep(rawX, 2), -1200, 1200);
  }

  let anchorPosition = 'Center';
  let oy = 0;
  if (vZone === 'Top') {
    anchorPosition = `Top${hZone}`;
    if (snappedYKind === 'top') {
      oy = 0;
    } else {
      const rawY = snappedRelY - (m + ch / 2);
      oy = clampNum(snapY !== null ? Math.round(rawY) : quantizeStep(rawY, 2), -1200, 1200);
    }
  } else if (vZone === 'Bottom') {
    anchorPosition = `Bottom${hZone}`;
    if (snappedYKind === 'bottom') {
      oy = 0;
    } else {
      const rawY = snappedRelY - (ph - m - ch / 2);
      oy = clampNum(snapY !== null ? Math.round(rawY) : quantizeStep(rawY, 2), -1200, 1200);
    }
  } else if (hZone === 'Center') {
    anchorPosition = 'Center';
    if (snappedYKind === 'center') {
      oy = 0;
    } else {
      const rawY = snappedRelY - ph / 2;
      oy = clampNum(snapY !== null ? Math.round(rawY) : quantizeStep(rawY, 2), -1200, 1200);
    }
  } else {
    // AnchorLayout has no CenterLeft/CenterRight preset; anchor relative to TopLeft/TopRight.
    anchorPosition = `Top${hZone}`;
    const rawY = snappedRelY - (m + ch / 2);
    oy = clampNum(snapY !== null ? Math.round(rawY) : quantizeStep(rawY, 2), -1200, 1200);
  }

  return {
    anchorProps: {
      anchorPosition,
      anchorMargin: m,
      anchorOffsetX: ox,
      anchorOffsetY: oy,
    },
    snapX,
    snapY,
    previewRect: {
      x: Math.round(pr.x + snappedRelX - cw / 2),
      y: Math.round(pr.y + snappedRelY - ch / 2),
      w: Math.round(cw),
      h: Math.round(ch),
    },
  };
}

export function resolveDropTarget(doc, rects, x, y, payload, viewportTier = 'expanded', options = {}) {
  if (!doc?.root || !payload) return null;
  const parentMap = new Map();
  const depthMap = new Map();

  function indexTree(node, parent, index, depth) {
    parentMap.set(node.id, { node, parent, index, depth });
    depthMap.set(node.id, depth);
    (node.children || []).forEach((child, i) => indexTree(child, node, i, depth + 1));
  }
  indexTree(doc.root, null, 0, 1);

  const srcInfo = payload.kind === 'move' ? parentMap.get(payload.nodeId) : null;
  if (payload.kind === 'move' && !srcInfo) return null;
  const movingSubtreeDepth = payload.kind === 'move' ? subtreeDepth(srcInfo.node) : 1;

  function canDropInto(targetParentId) {
    const parentEntry = parentMap.get(targetParentId);
    if (!parentEntry) return false;
    const targetParent = parentEntry.node;
    if (payload.kind === 'palette') {
      return canAcceptChild(targetParent, 1) && parentEntry.depth + 1 <= MAX_DEPTH;
    }
    if (payload.kind === 'move') {
      if (payload.nodeId === targetParentId || findNode(srcInfo.node, targetParentId)) return false;
      const sameParent = srcInfo.parent?.id === targetParentId;
      if (!sameParent && !canAcceptChild(targetParent, 1)) return false;
      return parentEntry.depth + movingSubtreeDepth <= MAX_DEPTH;
    }
    return false;
  }

  const matches = [];
  let docOrder = 0;
  function walkHits(node, parent, index, depth) {
    if (payload.kind === 'move' && node.id === payload.nodeId) return;
    const order = docOrder++;
    const r = rects?.[node.id];
    if (r && r.visible && x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) {
      matches.push({ node, parent, index, depth, order, rect: r });
    }
    (node.children || []).forEach((child, i) => walkHits(child, node, i, depth + 1));
  }
  walkHits(doc.root, null, 0, 0);

  matches.sort((a, b) => (b.depth - a.depth) || (b.order - a.order));
  const rootRect = rects?.[doc.root.id] || { x: 0, y: 0, w: 860, h: 540, visible: true };
  const hit = matches[0] || { node: doc.root, parent: null, index: 0, depth: 0, order: 0, rect: rootRect };

  function resolveSlotInParent(parentNode, preferredChild = null) {
    const children = parentNode.children || [];
    const parentRect = rects?.[parentNode.id] || rootRect;
    const sameParent = Boolean(srcInfo && srcInfo.parent?.id === parentNode.id);

    if (parentNode.type === 'AnchorBox') {
      const padding = Number(parentNode.props?.padding ?? 12);
      const dragRect = payload.kind === 'move' ? rects?.[payload.nodeId] : null;
      const childW = options?.dragSize?.w || dragRect?.w || 120;
      const childH = options?.dragSize?.h || dragRect?.h || 36;
      const ax = Number.isFinite(options?.anchorX) ? options.anchorX : x;
      const ay = Number.isFinite(options?.anchorY) ? options.anchorY : y;
      const siblingRects = [];
      for (const ch of children) {
        if (payload.kind === 'move' && ch.id === payload.nodeId) continue;
        const sr = rects?.[ch.id];
        if (sr && sr.visible) siblingRects.push(sr);
      }
      const anchorPlacement = resolveAnchorPlacement(parentRect, ax, ay, childW, childH, padding, siblingRects);
      const targetIndex = sameParent ? srcInfo.index : children.length;
      let isNoop = false;
      if (sameParent) {
        const cur = srcInfo.node.props || {};
        const ap = anchorPlacement.anchorProps;
        isNoop = (cur.anchorPosition || 'TopLeft') === ap.anchorPosition
          && (cur.anchorMargin ?? padding) === ap.anchorMargin
          && (cur.anchorOffsetX ?? 0) === ap.anchorOffsetX
          && (cur.anchorOffsetY ?? 0) === ap.anchorOffsetY;
      }
      const ap = anchorPlacement.anchorProps;
      return {
        targetParentId: parentNode.id,
        targetParentType: parentNode.type,
        targetIndex,
        parentRect,
        horizontal: false,
        anchorChildRect: null,
        before: false,
        isEmptyContainer: children.length === 0,
        anchorPlacement,
        isNoop,
        placementKey: `${parentNode.id}:anchor:${ap.anchorPosition}:${ap.anchorMargin}:${ap.anchorOffsetX}:${ap.anchorOffsetY}`,
      };
    }

    const visiblePeers = [];
    for (let i = 0; i < children.length; i++) {
      const ch = children[i];
      if (payload.kind === 'move' && ch.id === payload.nodeId) continue;
      const r = rects?.[ch.id];
      if (r && r.visible) visiblePeers.push({ child: ch, origIdx: i, rect: r });
    }

    const horizontalGrid = parentNode.type === 'Grid' && viewportTier !== 'compact';
    const horizontalBox = parentNode.type === 'HBox' && viewportTier !== 'compact';

    if (!visiblePeers.length) {
      const onlyMovingSelf = sameParent && children.length === 1;
      return {
        targetParentId: parentNode.id,
        targetParentType: parentNode.type,
        targetIndex: sameParent ? srcInfo.index : children.length,
        parentRect,
        horizontal: horizontalGrid || horizontalBox,
        anchorChildRect: null,
        before: false,
        isEmptyContainer: true,
        anchorPlacement: null,
        isNoop: onlyMovingSelf,
        placementKey: `${parentNode.id}:empty`,
      };
    }

    let targetIndex = children.length;
    let anchorChildRect = visiblePeers[visiblePeers.length - 1].rect;
    let before = false;

    if (horizontalGrid && visiblePeers.length > 0) {
      const rows = [];
      for (const item of visiblePeers) {
        const r = item.rect;
        const lastRow = rows[rows.length - 1];
        if (lastRow) {
          const overlap = Math.min(lastRow.bottom, r.y + r.h) - Math.max(lastRow.top, r.y);
          if (overlap > Math.min(lastRow.maxH, r.h) * 0.2 || Math.abs((r.y + r.h / 2) - lastRow.centerY) <= 14) {
            lastRow.items.push(item);
            lastRow.top = Math.min(lastRow.top, r.y);
            lastRow.bottom = Math.max(lastRow.bottom, r.y + r.h);
            lastRow.maxH = Math.max(lastRow.maxH, r.h);
            lastRow.centerY = (lastRow.top + lastRow.bottom) / 2;
            continue;
          }
        }
        rows.push({ top: r.y, bottom: r.y + r.h, maxH: r.h, centerY: r.y + r.h / 2, items: [item] });
      }
      for (const row of rows) row.items.sort((a, b) => a.rect.x - b.rect.x);

      let chosenRow = rows[0];
      if (y > rows[rows.length - 1].bottom) {
        chosenRow = rows[rows.length - 1];
      } else {
        let bestDist = Infinity;
        for (const row of rows) {
          if (y >= row.top && y <= row.bottom) { chosenRow = row; break; }
          const dist = Math.abs(y - row.centerY);
          if (dist < bestDist) { bestDist = dist; chosenRow = row; }
        }
      }

      if (preferredChild && chosenRow.items.some((it) => it.child.id === preferredChild.id)) {
        const item = chosenRow.items.find((it) => it.child.id === preferredChild.id);
        before = x < item.rect.x + item.rect.w / 2;
        targetIndex = before ? item.origIdx : item.origIdx + 1;
        anchorChildRect = item.rect;
      } else {
        let matched = null;
        for (const item of chosenRow.items) {
          if (x < item.rect.x + item.rect.w / 2) {
            matched = item;
            break;
          }
        }
        if (matched) {
          before = true;
          targetIndex = matched.origIdx;
          anchorChildRect = matched.rect;
        } else {
          const lastItem = chosenRow.items[chosenRow.items.length - 1];
          before = false;
          targetIndex = lastItem.origIdx + 1;
          anchorChildRect = lastItem.rect;
        }
      }
    } else if (preferredChild && visiblePeers.some((it) => it.child.id === preferredChild.id)) {
      const peer = visiblePeers.find((it) => it.child.id === preferredChild.id);
      const center = horizontalBox ? peer.rect.x + peer.rect.w / 2 : peer.rect.y + peer.rect.h / 2;
      before = (horizontalBox ? x : y) < center;
      targetIndex = before ? peer.origIdx : peer.origIdx + 1;
      anchorChildRect = peer.rect;
    } else {
      let matched = null;
      for (const peer of visiblePeers) {
        const center = horizontalBox ? peer.rect.x + peer.rect.w / 2 : peer.rect.y + peer.rect.h / 2;
        if ((horizontalBox ? x : y) < center) {
          matched = peer;
          break;
        }
      }
      if (matched) {
        before = true;
        targetIndex = matched.origIdx;
        anchorChildRect = matched.rect;
      } else {
        const lastPeer = visiblePeers[visiblePeers.length - 1];
        before = false;
        targetIndex = lastPeer.origIdx + 1;
        anchorChildRect = lastPeer.rect;
      }
    }

    let isNoop = false;
    if (sameParent) {
      let effectiveIdx = targetIndex;
      if (srcInfo.index < effectiveIdx) effectiveIdx--;
      effectiveIdx = clampNum(effectiveIdx, 0, Math.max(0, children.length - 1));
      isNoop = effectiveIdx === srcInfo.index;
    }

    return {
      targetParentId: parentNode.id,
      targetParentType: parentNode.type,
      targetIndex,
      parentRect,
      horizontal: horizontalGrid || horizontalBox,
      anchorChildRect,
      before,
      isEmptyContainer: false,
      anchorPlacement: null,
      isNoop,
      placementKey: `${parentNode.id}:${targetIndex}`,
    };
  }

  const hitMeta = STUDIO_CATALOG[hit.node.type];
  if (hitMeta?.container && hit.node.id !== doc.root.id && (hit.node.children || []).length > 0 && hit.parent && canDropInto(hit.parent.id)) {
    const hr = hit.rect;
    const parentHoriz = (hit.parent.type === 'HBox' || hit.parent.type === 'Grid') && viewportTier !== 'compact';
    const edgeLimit = parentHoriz ? Math.min(10, Math.floor(hr.w * 0.18)) : Math.min(10, Math.floor(hr.h * 0.18));
    const nearEdge = edgeLimit >= 4 && (parentHoriz
      ? ((x - hr.x <= edgeLimit) || ((hr.x + hr.w) - x <= edgeLimit))
      : ((y - hr.y <= edgeLimit) || ((hr.y + hr.h) - y <= edgeLimit)));
    if (nearEdge) {
      return resolveSlotInParent(hit.parent, hit.node);
    }
  }

  if (hitMeta?.container && canDropInto(hit.node.id)) {
    return resolveSlotInParent(hit.node, null);
  }

  let branch = hit.node;
  let anc = hit.parent;
  while (anc) {
    if (canDropInto(anc.id)) {
      return resolveSlotInParent(anc, branch);
    }
    branch = anc;
    anc = parentMap.get(anc.id)?.parent || null;
  }

  if (canDropInto(doc.root.id)) {
    return resolveSlotInParent(doc.root, null);
  }
  return null;
}

export function buildDragPreviewDocument(baseDoc, payload, target, previewNode = null) {
  if (!baseDoc?.root || !payload || !target) return { ok: false, error: 'Invalid preview arguments.' };
  const targetParent = findNode(baseDoc.root, target.targetParentId);
  if (!targetParent) return { ok: false, error: 'Target parent not found.' };

  if (payload.kind === 'palette') {
    const fresh = previewNode ? cloneDoc(previewNode) : createNode(payload.type, baseDoc);
    if (targetParent.type === 'AnchorBox' && target.anchorPlacement?.anchorProps) {
      fresh.props = { ...(fresh.props || {}), ...target.anchorPlacement.anchorProps };
    }
    return insertNode(baseDoc, target.targetParentId, target.targetIndex, fresh);
  }

  if (payload.kind === 'move') {
    const moved = moveNode(baseDoc, payload.nodeId, target.targetParentId, target.targetIndex);
    if (!moved.ok) return moved;
    if (targetParent.type === 'AnchorBox' && target.anchorPlacement?.anchorProps) {
      return {
        ...updateNodeProps(moved.document, payload.nodeId, target.anchorPlacement.anchorProps),
        nodeId: payload.nodeId,
      };
    }
    const stripPatch = {};
    for (const k of ANCHOR_PROP_KEYS) stripPatch[k] = undefined;
    return {
      ...updateNodeProps(moved.document, payload.nodeId, stripPatch),
      nodeId: payload.nodeId,
    };
  }

  return { ok: false, error: 'Unsupported drag kind.' };
}

export function isStudioContainerNode(node, catalog = STUDIO_CATALOG) {
  if (!node) return false;
  return Boolean(node.children?.length) || Boolean(catalog[node.type]?.container);
}

export function resolveLocalViewContainerId(root, selectedId, catalog = STUDIO_CATALOG) {
  if (!root || !selectedId || selectedId === root.id) return null;
  const info = findParent(root, selectedId);
  if (!info) return null;
  const { node, parent } = info;
  if (isStudioContainerNode(node, catalog)) return node.id;
  return parent && parent !== root ? parent.id : null;
}

// Spread each connected set of intersecting siblings in the inspection plane.
// Descendants inherit their parent's offset so a card moves with its contents.
export function layerSpreadOffsets(root, rects, hiddenIds) {
  const offsets = new Map();
  function visit(parent, inherited) {
    const remaining = new Set((parent.children || []).filter(node =>
      !hiddenIds.has(node.id) && rects[node.id]?.visible));
    while (remaining.size) {
      const group = [remaining.values().next().value];
      remaining.delete(group[0]);
      for (const node of group) {
        const a = rects[node.id];
        for (const candidate of remaining) {
          const b = rects[candidate.id];
          if (a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h) {
            group.push(candidate);
            remaining.delete(candidate);
          }
        }
      }
      group.sort((a, b) => rects[a.id].y - rects[b.id].y);
      // Keep long stacks within reach. The layer picker remains available at any density.
      const gaps = group.length - 1;
      const step = gaps ? Math.min(100, 260 / gaps, Math.max(...group.map(n => rects[n.id].h)) + 34) : 0;
      const minY = rects[group[0].id].y;
      const last = rects[group[gaps].id];
      const maxY = last.y + last.h;
      const viewport = rects[root.id];
      let start = -gaps * step / 2;
      if (gaps && viewport && maxY - minY + gaps * step <= viewport.h) {
        start = Math.max(viewport.y - minY, Math.min(start, viewport.y + viewport.h - maxY - gaps * step));
      }
      group.forEach((node, i) => {
        const offset = inherited + start + i * step;
        offsets.set(node.id, offset);
        if (node.children?.length) visit(node, offset);
      });
    }
  }
  visit(root, 0);
  return offsets;
}

export function computeLocalViewFraming(containerRect, shellW = 860, shellH = 540) {
  const safeShellW = Math.max(360, Number(shellW) || 860);
  const safeShellH = Math.max(320, Number(shellH) || 540);
  const originX = Math.max(0, Number(containerRect?.x) || 0);
  const originY = Math.max(0, Number(containerRect?.y) || 0);
  const sceneW = Math.max(120, Math.round(Number(containerRect?.w) || 320));
  const sceneH = Math.max(80, Math.round(Number(containerRect?.h) || 200));
  const fit = Math.min((safeShellW * 0.78) / sceneW, (safeShellH * 0.72) / sceneH);
  const zoom = Number(Math.max(0.55, Math.min(2.2, fit)).toFixed(2));
  return { originX, originY, sceneW, sceneH, zoom };
}

function srgbToLinear(c) {
  return c <= 0.04045 ? (c / 12.92) : Math.pow((c + 0.055) / 1.055, 2.4);
}

function linearToSrgb(c) {
  const clamped = clampNum(c, 0, 1);
  return clamped <= 0.0031308 ? (12.92 * clamped) : (1.055 * Math.pow(clamped, 1 / 2.4) - 0.055);
}

function parseHexRgb(hex) {
  if (typeof hex !== 'string') return null;
  const m = /^#([0-9a-fA-F]{6})$/.exec(hex.trim());
  if (!m) return null;
  const v = parseInt(m[1], 16);
  return { r: (v >> 16) & 0xff, g: (v >> 8) & 0xff, b: v & 0xff };
}

function rgbToHex({ r, g, b }) {
  const byte = (n) => clampNum(Math.round(n), 0, 255).toString(16).padStart(2, '0').toUpperCase();
  return `#${byte(r)}${byte(g)}${byte(b)}`;
}

function normalizeHueDeg(deg) {
  let h = deg % 360;
  if (h < 0) h += 360;
  return h >= 360 ? 0 : h;
}

function rgbToOklch(rgb) {
  const r = srgbToLinear(rgb.r / 255);
  const g = srgbToLinear(rgb.g / 255);
  const b = srgbToLinear(rgb.b / 255);
  const l_ = Math.cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
  const m_ = Math.cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
  const s_ = Math.cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
  const okL = clampNum(0.2104542553 * l_ + 0.7936177850 * m_ - 0.0040720468 * s_, 0, 1);
  const okA = 1.9779984951 * l_ - 2.4285922050 * m_ + 0.4505937099 * s_;
  const okB = 0.0259040371 * l_ + 0.7827717662 * m_ - 0.8086757660 * s_;
  const c = Math.hypot(okA, okB);
  const h = c > 1e-7 ? normalizeHueDeg(Math.atan2(okB, okA) * (180 / Math.PI)) : 0;
  return { l: okL, c: c > 1e-7 ? c : 0, h };
}

function oklchToLinear(l, c, hDeg) {
  const rad = hDeg * (Math.PI / 180);
  const a = c * Math.cos(rad);
  const b = c * Math.sin(rad);
  const l_ = l + 0.3963377774 * a + 0.2158037573 * b;
  const m_ = l - 0.1055613458 * a - 0.0638541728 * b;
  const s_ = l - 0.0894841775 * a - 1.2914855480 * b;
  const ll = l_ * l_ * l_;
  const mm = m_ * m_ * m_;
  const ss = s_ * s_ * s_;
  return {
    r: +4.0767416621 * ll - 3.3077115913 * mm + 0.2309699292 * ss,
    g: -1.2684380046 * ll + 2.6097574011 * mm - 0.3413193965 * ss,
    b: -0.0041960863 * ll - 0.7034186147 * mm + 1.7076147010 * ss,
  };
}

function inLinearGamut(rgb, eps = 1e-6) {
  return rgb.r >= -eps && rgb.r <= 1 + eps && rgb.g >= -eps && rgb.g <= 1 + eps && rgb.b >= -eps && rgb.b <= 1 + eps;
}

function oklchToHex({ l, c, h }) {
  const safeL = clampNum(l, 0, 1);
  const safeC = Math.max(0, c);
  const safeH = normalizeHueDeg(h);
  if (safeL <= 0) return '#000000';
  if (safeL >= 1) return '#FFFFFF';
  let rgb = oklchToLinear(safeL, safeC, safeH);
  if (!inLinearGamut(rgb)) {
    let lo = 0;
    let hi = safeC;
    for (let i = 0; i < 20; i++) {
      const mid = 0.5 * (lo + hi);
      const probe = oklchToLinear(safeL, mid, safeH);
      if (inLinearGamut(probe)) {
        lo = mid;
        rgb = probe;
      } else {
        hi = mid;
      }
    }
    rgb = oklchToLinear(safeL, lo, safeH);
  }
  return rgbToHex({
    r: linearToSrgb(rgb.r) * 255,
    g: linearToSrgb(rgb.g) * 255,
    b: linearToSrgb(rgb.b) * 255,
  });
}

function formatOklchCss({ l, c, h }) {
  return `oklch(${clampNum(l, 0, 1).toFixed(4)} ${Math.max(0, c).toFixed(4)} ${normalizeHueDeg(h).toFixed(2)})`;
}

function hexRelativeLuminance(hex) {
  const rgb = parseHexRgb(hex);
  if (!rgb) return 0;
  return 0.2126 * srgbToLinear(rgb.r / 255) + 0.7152 * srgbToLinear(rgb.g / 255) + 0.0722 * srgbToLinear(rgb.b / 255);
}

export function wcagContrastRatio(fgHex, bgHex) {
  if (!parseHexRgb(fgHex) || !parseHexRgb(bgHex)) return 1.0;
  const l1 = hexRelativeLuminance(fgHex);
  const l2 = hexRelativeLuminance(bgHex);
  return (Math.max(l1, l2) + 0.05) / (Math.min(l1, l2) + 0.05);
}

function accessibleForegroundHex(bgHex) {
  return wcagContrastRatio('#000000', bgHex) >= wcagContrastRatio('#FFFFFF', bgHex) ? '#000000' : '#FFFFFF';
}

function binarySearchOklchContrast(base, bgHex, minContrast, upward) {
  const startL = clampNum(base.l, 0, 1);
  const extremeL = upward ? 1 : 0;
  const extremeHex = oklchToHex({ l: extremeL, c: base.c, h: base.h });
  if (wcagContrastRatio(extremeHex, bgHex) < minContrast) return null;
  let lo = startL;
  let hi = extremeL;
  let best = extremeHex;
  for (let i = 0; i < 24; i++) {
    const mid = 0.5 * (lo + hi);
    const cand = oklchToHex({ l: mid, c: base.c, h: base.h });
    if (wcagContrastRatio(cand, bgHex) >= minContrast) {
      best = cand;
      hi = mid;
    } else {
      lo = mid;
    }
  }
  return best;
}

function adjustHexForContrast(hex, bgHex, minContrast = 4.5, preferLighter = false) {
  if (wcagContrastRatio(hex, bgHex) >= minContrast) return hex.toUpperCase();
  const base = rgbToOklch(parseHexRgb(hex));
  const preferred = binarySearchOklchContrast(base, bgHex, minContrast, preferLighter);
  if (preferred) return preferred;
  const fallback = binarySearchOklchContrast(base, bgHex, minContrast, !preferLighter);
  if (fallback) return fallback;
  const w = oklchToHex({ l: 1, c: base.c, h: base.h });
  const k = oklchToHex({ l: 0, c: base.c, h: base.h });
  return wcagContrastRatio(w, bgHex) >= wcagContrastRatio(k, bgHex) ? w : k;
}

function shiftStateHex(base, deltaL, textOnAccent, surfaceHex, minSurfaceContrast, preferLighterFallback) {
  const shifted = oklchToHex({ l: clampNum(base.l + deltaL, 0.18, 0.90), c: base.c, h: base.h });
  if (wcagContrastRatio(shifted, textOnAccent) >= 4.5 && wcagContrastRatio(shifted, surfaceHex) >= minSurfaceContrast) {
    return shifted;
  }
  const safe = adjustHexForContrast(shifted, textOnAccent, 4.5, preferLighterFallback);
  return wcagContrastRatio(safe, surfaceHex) >= minSurfaceContrast ? safe : oklchToHex(base);
}

export function deriveOklchAccentRamp(seedHex, dark = false) {
  const rgb = parseHexRgb(seedHex);
  if (!rgb) {
    return dark
      ? { accentDefault: '#60CDFF', accentSecondary: '#54BDEB', accentTertiary: '#47ACDA', textAccentPrimary: '#99EBFF', textOnAccent: '#000000' }
      : { accentDefault: '#005FB8', accentSecondary: '#00529E', accentTertiary: '#004585', textAccentPrimary: '#003E92', textOnAccent: '#FFFFFF' };
  }
  const base = rgbToOklch(rgb);
  if (!dark) {
    const surface = '#FFFFFF';
    const canvas = '#F3F3F3';
    let accentDefault = oklchToHex({ l: clampNum(base.l, 0.24, 0.84), c: base.c, h: base.h });
    if (wcagContrastRatio(accentDefault, surface) < 1.8) {
      accentDefault = adjustHexForContrast(accentDefault, surface, 1.8, false);
    }
    const textOnAccent = accessibleForegroundHex(accentDefault);
    const resolved = rgbToOklch(parseHexRgb(accentDefault));
    const whiteText = textOnAccent === '#FFFFFF';
    const canLightenSafely = whiteText
      && wcagContrastRatio(oklchToHex({ l: Math.min(0.90, resolved.l + 0.08), c: resolved.c, h: resolved.h }), textOnAccent) >= 4.5;
    const step1 = (whiteText && !canLightenSafely) ? -0.04 : (whiteText ? 0.04 : -0.045);
    const step2 = (whiteText && !canLightenSafely) ? -0.08 : (whiteText ? 0.08 : -0.09);
    const accentSecondary = shiftStateHex(resolved, step1, textOnAccent, surface, 1.8, !whiteText);
    const accentTertiary = shiftStateHex(resolved, step2, textOnAccent, surface, 1.8, !whiteText);
    let textAccentPrimary = adjustHexForContrast(rgbToHex(rgb), surface, 4.8, false);
    if (wcagContrastRatio(textAccentPrimary, canvas) < 4.8) {
      textAccentPrimary = adjustHexForContrast(textAccentPrimary, canvas, 4.8, false);
    }
    return { accentDefault, accentSecondary, accentTertiary, textAccentPrimary, textOnAccent, oklch: formatOklchCss(resolved) };
  }

  const surface = '#2C2C2C';
  const targetL = base.l < 0.74 ? 0.78 : Math.min(base.l, 0.84);
  const targetC = Math.min(base.c, 0.19);
  let accentDefault = oklchToHex({ l: targetL, c: targetC, h: base.h });
  if (wcagContrastRatio(accentDefault, surface) < 4.5) {
    accentDefault = adjustHexForContrast(accentDefault, surface, 4.5, true);
  }
  const textOnAccent = accessibleForegroundHex(accentDefault);
  const resolved = rgbToOklch(parseHexRgb(accentDefault));
  const accentSecondary = shiftStateHex(resolved, -0.045, textOnAccent, surface, 3.0, true);
  const accentTertiary = shiftStateHex(resolved, -0.09, textOnAccent, surface, 3.0, true);
  const linkStart = oklchToHex({ l: clampNum(resolved.l + 0.06, 0.84, 0.92), c: Math.min(base.c, 0.18), h: base.h });
  const textAccentPrimary = adjustHexForContrast(linkStart, surface, 7.0, true);
  return { accentDefault, accentSecondary, accentTertiary, textAccentPrimary, textOnAccent, oklch: formatOklchCss(resolved) };
}

export function generateOklchTonalScale(seedHex, steps = 11) {
  const rgb = parseHexRgb(seedHex);
  const count = Math.trunc(Number(steps) || 0);
  if (!rgb || !Number.isSafeInteger(count) || count <= 0) return [];
  if (count === 1) return [rgbToHex(rgb)];
  const base = rgbToOklch(rgb);
  const out = [];
  for (let i = 0; i < count; i++) {
    const t = i / (count - 1);
    const l = 0.97 + t * (0.18 - 0.97);
    let env = 1.0;
    if (l > 0.85) env = Math.max(0.18, (1.0 - l) / 0.15);
    else if (l < 0.30) env = Math.max(0.30, l / 0.30);
    out.push(oklchToHex({ l, c: base.c * env, h: base.h }));
  }
  return out;
}

export function exportStudioDtcgTokens(doc) {
  const tokens = {
    $description: 'Fluent-Qt Page Studio brand overrides (DTCG 2025.10)',
  };
  const seed = parseHexRgb(doc?.design?.accentColor);
  if (!seed) return tokens;

  const colorValue = ({ r, g, b }) => ({ colorSpace: 'srgb', components: [r / 255, g / 255, b / 255] });
  tokens.brand = { seed: { $type: 'color', $value: colorValue(seed) } };
  const modeTokens = (dark) => {
    const ramp = deriveOklchAccentRamp(rgbToHex(seed), dark);
    return Object.fromEntries(['accentDefault', 'accentSecondary', 'accentTertiary', 'textAccentPrimary', 'textOnAccent']
      .map((key) => {
        const rgb = parseHexRgb(ramp[key]);
        return [key, { $value: colorValue(rgb), $extensions: { fluentqt: { oklch: formatOklchCss(rgbToOklch(rgb)) } } }];
      }));
  };
  tokens.color = { $type: 'color', light: modeTokens(false), dark: modeTokens(true) };
  return tokens;
}

// Keep inspection preferences outside design data and all code generators.
export function studioShareDocument(doc, includeContent = false) {
  requireValidDocument(doc);
  function visit(node) {
    const meta = STUDIO_CATALOG[node.type];
    const props = {};
    for (const [key, value] of Object.entries(node.props || {})) {
      const field = meta.propSchema.find(f => f.key === key) || ANCHOR_CHILD_SCHEMA.find(f => f.key === key)
        || playgroundFields[node.type]?.[key] || (Object.hasOwn(meta.defaultProps, key) && {});
      if (canShareValue(key, value, field, includeContent && node.type !== 'PasswordBox')) {
        props[key] = value;
      } else if (Object.hasOwn(meta.defaultProps, key)) {
        props[key] = meta.defaultProps[key];
      }
    }
    return {id: node.id, type: node.type, props, children: (node.children || []).map(visit)};
  }
  const snapshot = {schemaVersion: STUDIO_SCHEMA_VERSION, root: visit(doc.root)};
  if (doc.design) snapshot.design = {...doc.design};
  requireValidDocument(snapshot);
  return snapshot;
}

export function studioView(raw, doc) {
  const bounded = (v, min, max, fallback) => Number.isFinite(v) && v >= min && v <= max ? v : fallback;
  const ids = Array.isArray(raw?.selection) ? raw.selection.slice(0, MAX_NODES) : [];
  const view = {
    width: [400, 620, 860].includes(raw?.width) ? raw.width : 860,
    selection: ids.filter(id => typeof id === 'string' && findNode(doc.root, id)),
    theme: ['dark', 'light', 'high-contrast'].includes(raw?.theme) ? raw.theme : null,
  };
  if (raw?.exactWidth === true) view.exactWidth = true;
  if (raw?.camera && typeof raw.camera === 'object') {
    const {rotateX, rotateY, zoom, depth, spread, focusChain} = raw.camera;
    view.camera = {
      rotateX: bounded(rotateX, -70, 70, -24), rotateY: Number.isFinite(rotateY) ? rotateY % 360 : 26,
      zoom: bounded(zoom, 0.1, 4, 0.78), depth: Math.round(bounded(depth, 8, 64, 26)),
      spread: spread === true, focusChain: focusChain === true,
    };
  }
  return view;
}
