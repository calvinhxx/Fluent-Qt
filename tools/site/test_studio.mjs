import fs from 'node:fs';
import path from 'node:path';
import test from 'node:test';
import assert from 'node:assert/strict';
import { evalConditionExpr } from '../../site/field-condition.mjs';
import { parseHeatMapRows } from '../../site/studio/studio-heatmap.mjs';

import {
  ANCHOR_CHILD_SCHEMA,
  auditStudioLayout,
  auditViewportIsSettling,
  ANCHOR_PROP_KEYS,
  MAX_DEPTH,
  MAX_NODES,
  STUDIO_CATALOG,
  STUDIO_CATEGORIES,
  STUDIO_TEMPLATES,
  thoughtSteps,
  buildDragPreviewDocument,
  canAcceptChild,
  cloneDoc,
  collectSharedProperties,
  computeLocalViewFraming,
  countNodes,
  createHistory,
  createNode,
  decodeShareState,
  deriveOklchAccentRamp,
  duplicateMultipleNodes,
  duplicateNode,
  encodeShareState,
  exportStudioDtcgTokens,
  findNode,
  findParent,
  generateCpp,
  generateDesignerUi,
  generateOklchTonalScale,
  generatePython,
  insertNode,
  isStudioContainerNode,
  layerSpreadOffsets,
  mapInteractionEventToProps,
  moveNode,
  removeMultipleNodes,
  removeNode,
  resetNodeProps,
  resolveAnchorPlacement,
  resolveDropTarget,
  resolveLocalViewContainerId,
  updateMultipleNodesProps,
  updateNodeProps,
  validateDocument,
  wcagContrastRatio,
} from '../../site/studio/studio-core.mjs';
import {
  AI_PROVIDER_PRESETS,
  AI_STYLE_PRESETS,
  applyRefinedSubtree,
  buildAiMessages,
  buildCatalogSummary,
  changeAiEndpoint,
  extractJsonFromText,
  generateStudioPageWithAi,
  sanitizeAiDocument,
} from '../../site/studio/studio-ai.mjs';

test('shared field conditions preserve playground null gating, aliases and expression precedence', () => {
  const values = { icon: 'Save', fluentLayout: 'IconAbove', rows: [1, 2], offset: -1.5 };
  assert.equal(evalConditionExpr('hasVisibleIcon', values), true);
  assert.equal(evalConditionExpr('hasVisibleIcon', values, null), false);
  assert.equal(evalConditionExpr('hasVisibleIcon', values, 0), true);
  assert.equal(evalConditionExpr(undefined, values, false), true);
  assert.equal(evalConditionExpr(undefined, values, null), false);
  assert.equal(evalConditionExpr(undefined, values), true);
  assert.equal(evalConditionExpr('hasIcon && !stackedIcon', values), false);
  assert.equal(evalConditionExpr('icon && stackedIcon && rows.length >= 2', values), true);
  assert.equal(evalConditionExpr('false && rows.length || offset == -1.5', values), true);
  assert.equal(evalConditionExpr('(true || rows.length) && false', values), false);
  assert.equal(evalConditionExpr('rows.length == 0', { rows: null }), true);
  assert.equal(evalConditionExpr('visible-items', { 'visible-items': true }), true);
  assert.equal(evalConditionExpr('hasVisibleIcon', { ...values, fluentLayout: 'TextOnly' }), false);
  assert.equal(evalConditionExpr('icon', { icon: 'None' }), false);
  assert.equal(evalConditionExpr("fluentLayout == 'IconAbove'", values), true);
  assert.equal(evalConditionExpr('missing || present', { present: null }), false);
});

test('3D spread follows overlapping siblings and their children without moving other branches', () => {
  const root = { id: 'root', children: [
    { id: 'card', children: [{ id: 'label' }] }, { id: 'button' }, { id: 'edge' }, { id: 'inactive' },
  ] };
  const box = { x: 10, y: 100, w: 100, h: 32, visible: true };
  const rects = {
    root: { x: 0, y: 0, w: 400, h: 320, visible: true },
    card: box, label: box, button: box, edge: { ...box, x: 110 }, inactive: { ...box, visible: false },
  };
  const offsets = layerSpreadOffsets(root, rects, new Set());
  assert.equal(offsets.get('label'), offsets.get('card'));
  assert.ok(offsets.get('button') - offsets.get('card') > box.h);
  assert.equal(offsets.get('edge'), 0);
  assert.equal(offsets.has('inactive'), false);
  const hidden = layerSpreadOffsets(root, rects, new Set(['card']));
  assert.equal(hidden.get('button'), 0);
  assert.equal(hidden.has('label'), false);
  assert.equal(rects.card.y, 100);
});

test('catalog types can be created in their registered categories', () => {
  const categoryIds = new Set(STUDIO_CATEGORIES.map((c) => c.id));
  const types = Object.keys(STUDIO_CATALOG);
  assert.equal(categoryIds.size, 13);
  for (const type of types) {
    const meta = STUDIO_CATALOG[type];
    assert.ok(categoryIds.has(meta.category), `Unknown category for ${type}`);
    const node = createNode(type);
    assert.equal(node.type, type);
    assert.ok(node.id.length > 0);
    assert.equal(typeof node.props, 'object');
  }
});

test('all built-in templates validate cleanly', () => {
  assert.deepEqual(
    Object.keys(STUDIO_TEMPLATES).sort(),
    ['account-form', 'ai-workbench', 'analytics', 'blank', 'device-monitor', 'serial-console', 'settings', 'starter'],
  );
  for (const [id, tpl] of Object.entries(STUDIO_TEMPLATES)) {
    const res = validateDocument(tpl.document);
    assert.equal(res.ok, true, `Template ${id} invalid: ${res.error}`);
    const minCount = id === 'blank' ? 1 : (id === 'starter' ? 2 : 3);
    assert.ok(res.count >= minCount, `Template ${id} unexpectedly small: ${res.count}`);
  }
  assert.equal(STUDIO_TEMPLATES.starter.document.root.type, 'AnchorBox');
  assert.equal(STUDIO_TEMPLATES.starter.document.root.children.length, 1);
  assert.equal(STUDIO_TEMPLATES.starter.document.root.children[0].id, 'button_1');
  assert.equal(STUDIO_TEMPLATES.starter.document.root.children[0].props.anchorPosition, 'Center');
  assert.equal(STUDIO_TEMPLATES.blank.document.root.type, 'AnchorBox');
});

test('industry presets validate, round-trip share tokens, and export C++, PySide6, and .ui cleanly', () => {
  const expectedControls = {
    'device-monitor': {
      cpp: ['new LineChart(', 'new AreaChart(', 'new DataGrid(', 'new NumberBox(', 'new ToggleSwitch('],
      py: ['LineChart(', 'AreaChart(', 'DataGrid(', 'NumberBox(', 'ToggleSwitch('],
      ui: ['FluentLineChart', 'FluentAreaChart', 'FluentDataGrid', 'FluentNumberBox'],
    },
    'ai-workbench': {
      cpp: ['new CodeBlock(', 'new ProgressRing(', 'new NumberBox(', 'new TextEdit('],
      py: ['CodeBlock(', 'ProgressRing(', 'NumberBox(', 'TextEdit('],
      ui: ['FluentCodeBlock', 'FluentProgressRing', 'FluentNumberBox', 'FluentTextEdit'],
    },
    'serial-console': {
      cpp: ['new LineChart(', 'new ComboBox(', 'new ListView(', 'new LineEdit('],
      py: ['LineChart(', 'ComboBox(', 'ListView(', 'LineEdit('],
      ui: ['FluentLineChart', 'FluentComboBox', 'FluentListView', 'FluentLineEdit'],
    },
  };
  for (const [id, checks] of Object.entries(expectedControls)) {
    const doc = cloneDoc(STUDIO_TEMPLATES[id].document);
    const token = encodeShareState(doc);
    const decoded = decodeShareState(`#state=${token}`);
    assert.equal(decoded.ok, true, id);
    assert.deepEqual(decoded.document, doc);

    const cpp = generateCpp(doc);
    const py = generatePython(doc);
    const ui = generateDesignerUi(doc);
    assert.doesNotMatch(ui, /\[object Array\]/);
    for (const token of checks.cpp) assert.ok(cpp.includes(token), `${id} C++ missing ${token}`);
    for (const token of checks.py) assert.ok(py.includes(token), `${id} PySide6 missing ${token}`);
    for (const token of checks.ui) assert.ok(ui.includes(token), `${id} .ui missing ${token}`);
  }
});

test('insertNode respects Field 1-child limit, MAX_NODES, and MAX_DEPTH', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  const fieldNode = createNode('Field', doc);
  let res = insertNode(doc, 'root', 0, fieldNode);
  assert.equal(res.ok, true);

  const firstChild = createNode('LineEdit', res.document);
  res = insertNode(res.document, fieldNode.id, 0, firstChild);
  assert.equal(res.ok, true);

  const insertedField = findNode(res.document.root, fieldNode.id);
  assert.equal(canAcceptChild(insertedField, 1), false);

  const secondChild = createNode('Button', res.document);
  const denied = insertNode(res.document, fieldNode.id, 1, secondChild);
  assert.equal(denied.ok, false);

  // Depth limit check
  let deepDoc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  let parentId = 'root';
  for (let d = 2; d <= MAX_DEPTH; d++) {
    const box = createNode('VBox', deepDoc);
    const step = insertNode(deepDoc, parentId, 0, box);
    assert.equal(step.ok, true, `Expected depth ${d} to succeed: ${step.error}`);
    deepDoc = step.document;
    parentId = box.id;
  }
  const tooDeep = insertNode(deepDoc, parentId, 0, createNode('Button', deepDoc));
  assert.equal(tooDeep.ok, false);

  // Max nodes check
  let wideDoc = { schemaVersion: 1, root: { id: 'root', type: 'VBox', props: { spacing: 8, padding: 8 }, children: [] } };
  while (countNodes(wideDoc.root) < MAX_NODES) {
    const step = insertNode(wideDoc, 'root', 0, createNode('Button', wideDoc));
    assert.equal(step.ok, true);
    wideDoc = step.document;
  }
  const overLimit = insertNode(wideDoc, 'root', 0, createNode('Button', wideDoc));
  assert.equal(overLimit.ok, false);
});

test('moveNode handles reordering within same parent, cross-container move, and self-cycle guard', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.settings.document);
  assert.equal(moveNode(doc, 'root', 'card_1', 0).ok, false);
  assert.equal(moveNode(doc, 'card_1', 'grid_1', 0).ok, false);

  // Forward reorder inside same parent adjusts index after splice
  const childrenBefore = doc.root.children.map((c) => c.id);
  const firstId = childrenBefore[0];
  const movedForward = moveNode(doc, firstId, 'root', 3);
  assert.equal(movedForward.ok, true);
  assert.equal(movedForward.document.root.children[2].id, firstId);

  // Cross-parent move
  const cross = moveNode(movedForward.document, 'btn_apply', 'card_1', 0);
  assert.equal(cross.ok, true);
  const info = findParent(cross.document.root, 'btn_apply');
  assert.equal(info?.parent?.id, 'card_1');
  assert.equal(info?.index, 0);
});

test('duplicateNode and removeNode maintain valid unique IDs', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.settings.document);
  const dup = duplicateNode(doc, 'card_1');
  assert.equal(dup.ok, true);
  assert.notEqual(dup.nodeId, 'card_1');
  assert.equal(validateDocument(dup.document).ok, true);
  assert.ok(countNodes(dup.document.root) > countNodes(doc.root));

  assert.equal(removeNode(doc, 'root').ok, false);
  const removed = removeNode(dup.document, dup.nodeId);
  assert.equal(removed.ok, true);
  assert.equal(countNodes(removed.document.root), countNodes(doc.root));
});

test('updateNodeProps and createHistory work cleanly without mutating old snapshots', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.settings.document);
  const history = createHistory(doc, 10);
  assert.equal(history.canUndo(), false);

  const patched = updateNodeProps(history.current(), 'btn_apply', { text: 'Ship Build' });
  assert.equal(patched.ok, true);
  history.push(patched.document);

  assert.equal(history.canUndo(), true);
  assert.equal(findNode(history.current().root, 'btn_apply').props.text, 'Ship Build');

  history.undo();
  assert.equal(findNode(history.current().root, 'btn_apply').props.text, 'Apply Settings');
  assert.equal(history.canRedo(), true);

  history.redo();
  assert.equal(findNode(history.current().root, 'btn_apply').props.text, 'Ship Build');
});

test('C++, PySide6, and Qt Designer .ui exporters emit valid code for all controls', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.analytics.document);
  const patched = updateNodeProps(doc, 'lbl_dash', { text: 'Ops <Live> & "Ready"' }).document;

  const cpp = generateCpp(patched);
  assert.match(cpp, /#include <FluentQt\/Charts\.h>/);
  assert.match(cpp, /#include <FluentQt\/Layout\.h>/);
  assert.match(cpp, /QWidget\* createStudioPage/);
  assert.match(cpp, /using namespace fluent::charts;/);
  assert.match(cpp, /new LineChart\(/);
  assert.match(cpp, /new BarChart\(/);
  assert.match(cpp, /setIsActive\(true\)/);
  assert.match(cpp, /setBackgroundVisible\(true\)/);
  assert.match(cpp, /Ops <Live> & \\"Ready\\"/);

  const py = generatePython(patched);
  assert.match(py, /from PySide6\.QtWidgets import/);
  assert.match(py, /fluentqt\.charts/);
  assert.match(py, /LineChart/);
  assert.match(py, /setIsActive\(True\)/);
  assert.match(py, /setBackgroundVisible\(True\)/);

  const ui = generateDesignerUi(patched);
  assert.match(ui, /^<\?xml version="1\.0" encoding="UTF-8"\?>/);
  assert.match(ui, /<ui version="4\.0">/);
  assert.match(ui, /Ops &lt;Live&gt; &amp; &quot;Ready&quot;/);
  assert.doesNotMatch(ui, /<string>Ops <Live>/);

  // Also verify code export across all categories including extensions, Window & AnchorBox
  let rich = cloneDoc(STUDIO_TEMPLATES.blank.document);
  for (const t of ['DataGrid', 'PieChart', 'TabView', 'CommandBar', 'ContentDialog', 'ColorPicker', 'CalendarView', 'TitleBar', 'FontIcon', 'AnchorBox', 'Window', 'ParticleBackdrop', 'SpatialView', 'SpatialItem', 'QmlView']) {
    rich = insertNode(rich, 'root', rich.root.children.length, createNode(t, rich)).document;
  }
  const anchorNode = findNode(rich.root, 'anchor_box_1');
  rich = insertNode(rich, anchorNode.id, 0, createNode('Button', rich)).document;
  const richCpp = generateCpp(rich);
  for (const cls of ['DataGrid', 'PieChart', 'TabView', 'CommandBar', 'ColorPicker', 'CalendarView', 'TitleBar', 'FontIcon', 'AnchorLayout', 'Window', 'ParticleBackdrop', 'SpatialSession', 'SpatialView', 'QmlSession']) {
    assert.match(richCpp, new RegExp(`new ${cls}\\(`));
  }
  const richPy = generatePython(rich);
  for (const pyCls of ['DataGrid', 'PieChart', 'TabView', 'CommandBar', 'ColorPicker', 'CalendarView', 'TitleBar', 'FontIcon', 'AnchorLayout', 'Window', 'ParticleBackdrop', 'SpatialSession', 'QmlSession']) {
    assert.match(richPy, new RegExp(`\\b${pyCls}\\(`));
  }
  const richUi = generateDesignerUi(rich);
  assert.match(richUi, /FluentDataGrid/);
  assert.match(richUi, /name="fluentFormHost".*<string>Window<\/string>/);
  assert.match(richUi, /FluentParticleBackdrop/);
  assert.match(richUi, /FluentSpatialView/);
  assert.match(richUi, /FluentQmlView/);

  // SpatialItem enforces 1-child capacity just like Field
  const spItem = findNode(rich.root, 'spatial_item_1');
  const spFirst = insertNode(rich, spItem.id, 0, createNode('Card', rich));
  assert.equal(spFirst.ok, true);
  assert.equal(insertNode(spFirst.document, spItem.id, 1, createNode('Button', spFirst.document)).ok, false);
});

test('share state hash encoding and decoding round-trips safely with Unicode', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES['account-form'].document);
  const withCjk = updateNodeProps(doc, 'title_form', { text: '创建中文开发者账号 🚀' }).document;

  const token = encodeShareState(withCjk);
  assert.ok(token.length > 20);
  const restored = decodeShareState(`#state=${token}`);
  assert.equal(restored.ok, true);
  assert.deepEqual(restored.document, withCjk);

  assert.equal(decodeShareState('#state=!!!not-valid-base64!!!').ok, false);
  assert.equal(decodeShareState('#other=123').ok, false);
});

test('updateNodeProps preserves null, deletes undefined, resetNodeProps preserves anchors, and exporters emit schema props', () => {
  let doc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  const anchor = createNode('AnchorBox', doc);
  doc = insertNode(doc, 'root', 0, anchor).document;
  const btn = createNode('Button', doc);
  doc = insertNode(doc, anchor.id, 0, btn).document;

  doc = updateNodeProps(doc, btn.id, {
    anchorPosition: 'BottomRight',
    icon: 'Save',
    cornerRadius: null,
    enabled: false,
  }).document;
  assert.equal(findNode(doc.root, btn.id).props.cornerRadius, null);
  doc = updateNodeProps(doc, btn.id, { enabled: undefined }).document;
  assert.equal('enabled' in findNode(doc.root, btn.id).props, false);

  // Add cornerRadius override and tickPosition on slider for codegen check
  doc = updateNodeProps(doc, btn.id, { cornerRadius: 10, checkable: true, checked: true }).document;
  const slider = createNode('Slider', doc);
  doc = insertNode(doc, 'root', 0, slider).document;
  doc = updateNodeProps(doc, slider.id, {
    tickPosition: 'TicksBothSides',
    handleSize: 22,
  }).document;

  const extraSchemas = {
    Button: {
      properties: [
        { id: 'icon', type: 'enum', default: 'None' },
        { id: 'cornerRadius', type: 'number', nullable: true, default: null },
        { id: 'checkable', property: 'checkable', setter: 'setCheckable', type: 'boolean', default: false },
        { id: 'checked', property: 'checked', setter: 'setChecked', type: 'boolean', default: false },
      ],
    },
    Slider: {
      properties: [
        { id: 'tickPosition', property: 'tickPosition', setter: 'setTickPosition', type: 'enum', cppPrefix: 'QSlider::TickPosition::', pythonPrefix: 'QSlider.TickPosition.', default: 'NoTicks' },
        { id: 'handleSize', property: 'handleSize', setter: 'setHandleSize', type: 'number', integer: true, default: 18 },
      ],
    },
  };

  const cpp = generateCpp(doc, extraSchemas);
  assert.match(cpp, /#include <FluentQt\/Design\.h>/);
  assert.match(cpp, /setIconGlyph\(Typography::Icons::Save\)/);
  assert.match(cpp, /setCornerRadii\(QMargins\(10, 10, 10, 10\)\)/);
  assert.match(cpp, /setCheckable\(true\)/);
  assert.match(cpp, /setChecked\(true\)/);
  assert.match(cpp, /#include <QSlider>/);
  assert.match(cpp, /setTickPosition\(QSlider::TickPosition::TicksBothSides\)/);
  assert.match(cpp, /setHandleSize\(22\)/);

  const py = generatePython(doc, extraSchemas);
  assert.match(py, /setIconGlyph\(Typography\.Icons\.Save\)/);
  assert.match(py, /setCornerRadii\(QMargins\(10, 10, 10, 10\)\)/);
  assert.match(py, /from PySide6\.QtWidgets import .*QSlider/);
  assert.match(py, /setTickPosition\(QSlider\.TickPosition\.TicksBothSides\)/);
  assert.match(py, /setHandleSize\(22\)/);

  const reset = resetNodeProps(doc, btn.id, ['anchorPosition', 'anchorMargin', 'anchorOffsetX', 'anchorOffsetY']);
  assert.equal(reset.ok, true);
  const resetBtnProps = findNode(reset.document.root, btn.id).props;
  assert.equal(resetBtnProps.anchorPosition, 'BottomRight');
  assert.equal(resetBtnProps.icon, undefined);
  assert.equal(resetBtnProps.cornerRadius, undefined);
});

test('resolveDropTarget handles Field ancestry, edge-escape, Grid 2D slots, and AnchorBox snapping', () => {
  const settings = cloneDoc(STUDIO_TEMPLATES.settings.document);
  const rects = {
    root: { x: 0, y: 0, w: 860, h: 640, visible: true },
    card_1: { x: 20, y: 120, w: 820, h: 220, visible: true },
    grid_1: { x: 36, y: 136, w: 788, h: 120, visible: true },
    field_theme: { x: 36, y: 136, w: 386, h: 90, visible: true },
    combo_theme: { x: 36, y: 162, w: 386, h: 32, visible: true },
    field_port: { x: 438, y: 136, w: 386, h: 90, visible: true },
    slider_scale: { x: 438, y: 162, w: 386, h: 24, visible: true },
    row_actions: { x: 20, y: 400, w: 820, h: 40, visible: true },
    btn_apply: { x: 20, y: 400, w: 120, h: 36, visible: true },
    btn_reset: { x: 152, y: 400, w: 120, h: 36, visible: true },
  };

  // Hovering leaf slider_scale inside full Field (1/1) climbs to grid_1, NOT root.
  const fieldClimb = resolveDropTarget(settings, rects, 690, 174, { kind: 'palette', type: 'Button' }, 'expanded');
  assert.equal(fieldClimb.targetParentId, 'grid_1');
  assert.equal(fieldClimb.horizontal, true);
  assert.equal(fieldClimb.before, false);

  // Outer 6px top edge of card_1 escapes to root before card_1.
  const edgeEscape = resolveDropTarget(settings, rects, 200, 124, { kind: 'palette', type: 'Button' }, 'expanded');
  assert.equal(edgeEscape.targetParentId, 'root');
  assert.equal(edgeEscape.before, true);

  // Interior of card_1 drops inside card_1.
  const insideCard = resolveDropTarget(settings, rects, 200, 290, { kind: 'palette', type: 'Button' }, 'expanded');
  assert.equal(insideCard.targetParentId, 'card_1');

  // Compact viewport switches Grid resolution to vertical stacking.
  const gridCompact = resolveDropTarget(settings, rects, 100, 210, { kind: 'palette', type: 'Button' }, 'compact');
  assert.equal(gridCompact.horizontal, false);

  // Moving btn_apply onto itself is marked isNoop; moving past btn_reset commits real index change.
  const noopMove = resolveDropTarget(settings, rects, 80, 418, { kind: 'move', nodeId: 'btn_apply' }, 'expanded');
  assert.equal(noopMove.isNoop, true);
  const reorderMove = resolveDropTarget(settings, rects, 240, 418, { kind: 'move', nodeId: 'btn_apply' }, 'expanded');
  assert.equal(reorderMove.isNoop, false);
  assert.equal(reorderMove.targetParentId, 'row_actions');

  // AnchorBox magnetic snap & offset clamping on an 860px wide canvas.
  const anchorRect = { x: 20, y: 40, w: 860, h: 220, visible: true };
  const centerSnap = resolveAnchorPlacement(anchorRect, 450, 150, 120, 36, 12);
  assert.equal(centerSnap.anchorProps.anchorPosition, 'Center');
  assert.equal(centerSnap.anchorProps.anchorOffsetX, 0);
  assert.equal(centerSnap.anchorProps.anchorOffsetY, 0);
  assert.notEqual(centerSnap.snapX, null);
  assert.notEqual(centerSnap.snapY, null);

  const unsnapped = resolveAnchorPlacement(anchorRect, 720, 205, 120, 36, 12);
  assert.equal(unsnapped.anchorProps.anchorPosition, 'BottomRight');
  assert.ok(unsnapped.anchorProps.anchorOffsetX >= -400 && unsnapped.anchorProps.anchorOffsetX <= 400);

  // AnchorBox duplication offsets (+24, +24) and Python Center codegen respects offsets.
  let starterDupDoc = cloneDoc(STUDIO_TEMPLATES.starter.document);
  const dupStarter = duplicateNode(starterDupDoc, 'button_1');
  assert.equal(dupStarter.ok, true);
  const dupBtn = findNode(dupStarter.document.root, dupStarter.nodeId);
  assert.equal(dupBtn.props.anchorPosition, 'Center');
  assert.equal(dupBtn.props.anchorOffsetX, 24);
  assert.equal(dupBtn.props.anchorOffsetY, 24);
  const pyStarter = generatePython(dupStarter.document);
  assert.match(pyStarter, /center_in=root/);
  assert.match(pyStarter, /horizontal_center=\(root, 24\), vertical_center=\(root, 24\)/);

  // buildDragPreviewDocument strips stale Anchor props when moving a node out of AnchorBox into VBox.
  let anchorDoc = { schemaVersion: 1, root: { id: 'root', type: 'VBox', props: { spacing: 12, padding: 16 }, children: [] } };
  const ab = createNode('AnchorBox', anchorDoc);
  anchorDoc = insertNode(anchorDoc, 'root', 0, ab).document;
  const childBtn = createNode('Button', anchorDoc);
  anchorDoc = insertNode(anchorDoc, ab.id, 0, childBtn).document;
  anchorDoc = updateNodeProps(anchorDoc, childBtn.id, { anchorPosition: 'BottomRight', anchorOffsetX: -12 }).document;

  const leaveTarget = {
    targetParentId: 'root',
    targetParentType: 'VBox',
    targetIndex: 1,
    anchorPlacement: null,
  };
  const leftPreview = buildDragPreviewDocument(anchorDoc, { kind: 'move', nodeId: childBtn.id }, leaveTarget);
  assert.equal(leftPreview.ok, true);
  const movedProps = findNode(leftPreview.document.root, childBtn.id).props;
  for (const k of ANCHOR_PROP_KEYS) {
    assert.equal(k in movedProps, false);
  }

  // Smart sibling snapping & grab-offset resolveDropTarget support inside AnchorBox.
  const freeRootRect = { x: 0, y: 0, w: 860, h: 540, visible: true };
  const siblingRects = [{ x: 180, y: 120, w: 120, h: 36, visible: true }];
  const sibSnap = resolveAnchorPlacement(freeRootRect, 242, 300, 120, 36, 16, siblingRects);
  assert.equal(sibSnap.snapX, 240);
  assert.equal(sibSnap.previewRect.x, 180);
  assert.equal(sibSnap.previewRect.w, 120);

  let twoNodeAnchor = cloneDoc(STUDIO_TEMPLATES.starter.document);
  const sideLabel = createNode('Label', twoNodeAnchor);
  twoNodeAnchor = insertNode(twoNodeAnchor, 'root', 1, sideLabel).document;
  twoNodeAnchor = updateNodeProps(twoNodeAnchor, sideLabel.id, { anchorPosition: 'TopLeft', anchorMargin: 16, anchorOffsetX: 164, anchorOffsetY: 104 }).document;
  const twoRects = {
    root: freeRootRect,
    button_1: { x: 380, y: 252, w: 100, h: 36, visible: true },
    [sideLabel.id]: { x: 180, y: 120, w: 120, h: 36, visible: true },
  };
  const leftEdgeGrab = resolveDropTarget(twoNodeAnchor, twoRects, 262, 300, { kind: 'move', nodeId: 'button_1' }, 'expanded', {
    anchorX: 232,
    anchorY: 300,
    dragSize: { w: 100, h: 36 },
  });
  assert.equal(leftEdgeGrab.targetParentId, 'root');
  assert.equal(leftEdgeGrab.anchorPlacement.snapX, 180);
  assert.equal(leftEdgeGrab.anchorPlacement.previewRect.x, 180);

  const centerGrab = resolveDropTarget(twoNodeAnchor, twoRects, 272, 300, { kind: 'move', nodeId: 'button_1' }, 'expanded', {
    anchorX: 242,
    anchorY: 300,
    dragSize: { w: 100, h: 36 },
  });
  assert.equal(centerGrab.anchorPlacement.snapX, 240);
  assert.equal(centerGrab.anchorPlacement.previewRect.x, 190);
});

test('history replaceCurrent and mapInteractionEventToProps synchronize Play interactions accurately', () => {
  const base = cloneDoc(STUDIO_TEMPLATES.settings.document);
  const hist = createHistory(base);
  const step1 = updateNodeProps(base, 'switch_motion', { isOn: false }).document;
  hist.push(step1);
  assert.equal(hist.canUndo(), true);
  const step1Coalesced = updateNodeProps(step1, 'slider_scale', { value: 140 }).document;
  hist.replaceCurrent(step1Coalesced);
  assert.equal(findNode(hist.current().root, 'slider_scale').props.value, 140);
  hist.undo();
  assert.equal(findNode(hist.current().root, 'switch_motion').props.isOn, true);

  assert.deepEqual(mapInteractionEventToProps({ type: 'ToggleSwitch' }, 'toggled', false), { isOn: false });
  assert.deepEqual(mapInteractionEventToProps({ type: 'CheckBox' }, 'toggled', false), { checked: false, checkState: 'Unchecked' });
  assert.deepEqual(mapInteractionEventToProps({ type: 'CheckBox' }, 'checkStateChanged', 'PartiallyChecked'), { checked: false, checkState: 'PartiallyChecked' });
  assert.deepEqual(mapInteractionEventToProps({ type: 'Slider' }, 'valueChanged', 125), { value: 125 });
  assert.deepEqual(mapInteractionEventToProps({ type: 'RangeSlider' }, 'valuesChanged', '15..85'), { lowerValue: 15, upperValue: 85 });
  assert.deepEqual(mapInteractionEventToProps({ type: 'ComboBox' }, 'currentIndexChanged', 2), { currentIndex: 2 });
  assert.deepEqual(mapInteractionEventToProps({ type: 'Expander' }, 'expandedChanged', false), { expanded: false });
  assert.deepEqual(mapInteractionEventToProps({ type: 'CodeBlock' }, 'expandedChanged', false), { expanded: false });
  assert.deepEqual(mapInteractionEventToProps({ type: 'TextEdit' }, 'textChanged', 'hello'), { plainText: 'hello' });
  assert.deepEqual(mapInteractionEventToProps({ type: 'TabView' }, 'selectedIndexChanged', 1), { selectedIndex: 1 });
  assert.deepEqual(mapInteractionEventToProps({ type: 'Stepper' }, 'stepRequested', 2), { currentIndex: 2 });
  assert.deepEqual(mapInteractionEventToProps({ type: 'PipsPager' }, 'pageChanged', 3), { selectedPageIndex: 3 });
  assert.equal(mapInteractionEventToProps({ type: 'Button' }, 'clicked', true), null);
});

test('shared documents validate typed properties and budget before import or export', () => {
  const title = 'Research <notes> & "UI"';
  const doc = cloneDoc(STUDIO_TEMPLATES.starter.document);
  const node = doc.root.children[0];
  node.props.text = title;
  assert.deepEqual(decodeShareState(encodeShareState(doc)).document, doc);
  for (const patch of [{ fluentStyle: 'not a style' }, { anchorOffsetX: 'twenty' },
                        { text: {} }, { checked: 'false' }]) {
    const bad = cloneDoc(doc);
    Object.assign(bad.root.children[0].props, patch);
    assert.equal(validateDocument(bad).ok, false);
    for (const emit of [generateCpp, generatePython, generateDesignerUi, encodeShareState]) {
      assert.throws(() => emit(bad));
    }
  }
  assert.equal(decodeShareState('v1.' + 'A'.repeat(180000)).ok, false);
  node.props.text = title.repeat(16000);
  assert.throws(() => encodeShareState(doc), /too large/);
});

test('FlexLayout and DiffView codegen produce valid C++, PySide6, and Designer .ui output', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  const flex = createNode('FlexLayout', doc);
  Object.assign(flex.props, {
    direction: 'RowReverse',
    wrap: 'Wrap',
    justifyContent: 'SpaceBetween',
    alignItems: 'Center',
    rowGap: 12,
    columnGap: 16,
  });
  flex.id = 'flex_1';
  const diff = createNode('DiffView', doc);
  Object.assign(diff.props, {
    originalTitle: 'Before',
    modifiedTitle: 'After',
    viewMode: 'Unified',
    wordDiffEnabled: true,
    originalText: 'old line',
    modifiedText: 'new line',
  });
  diff.id = 'diff_1';
  flex.children.push(diff);
  doc.root.children.push(flex);

  assert.equal(canAcceptChild(flex, 1), true);
  assert.equal(canAcceptChild(diff, 1), false);

  const cpp = generateCpp(doc);
  assert.match(cpp, /new FlexLayout/);
  assert.match(cpp, /new DiffView/);
  assert.match(cpp, /setJustifyContent\(FlexLayout::JustifyContent::SpaceBetween\)/);
  assert.match(cpp, /setViewMode\(DiffView::ViewMode::Unified\)/);

  const py = generatePython(doc);
  assert.match(py, /FlexLayout\(flex_1\)/);
  assert.match(py, /DiffView\(flex_1\)/);
  assert.match(py, /JustifyContent\.SpaceBetween/);
  assert.match(py, /DiffView\.ViewMode\.Unified/);

  const ui = generateDesignerUi(doc);
  assert.match(ui, /<widget class="FluentDiffView"/);
  assert.match(ui, /<widget class="FluentFlexLayout" name="flex_1">/);
  assert.match(ui, /<addpagemethod>addFormWidget<\/addpagemethod>/);
  assert.match(ui, /<string notr="true">RowReverse<\/string>/);
});

test('MarkdownView codegen produces valid C++, PySide6, and Designer .ui output', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  const md = createNode('MarkdownView', doc);
  Object.assign(md.props, {
    markdown: '## Plan\n\n- [x] Ready\n\n```cpp\nreturn 0;\n```',
    streaming: true,
    codeBlockMaxVisibleLines: 6,
  });
  md.id = 'md_1';
  doc.root.children.push(md);

  const cpp = generateCpp(doc);
  assert.match(cpp, /new MarkdownView/);
  assert.match(cpp, /setMarkdown\(/);
  assert.match(cpp, /setStreaming\(true\)/);

  const py = generatePython(doc);
  assert.match(py, /from fluentqt\.textfields import MarkdownView/);
  assert.match(py, /MarkdownView\(/);
  assert.match(py, /setStreaming\(True\)/);

  const ui = generateDesignerUi(doc);
  assert.match(ui, /<widget class="FluentMarkdownView"/);
});

test('PromptComposer codegen produces valid C++, PySide6, and Designer .ui output', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  const composer = createNode('PromptComposer', doc);
  Object.assign(composer.props, {
    placeholderText: 'Ask Copilot...',
    submitBehavior: 'CtrlEnterSubmits',
    generating: true,
    maxLength: 500,
    attachments: ['PromptComposer.cpp | C++'],
    modeOptions: ['Gemini 2.5 Pro', 'Claude 3.7'],
  });
  composer.id = 'pc_1';
  doc.root.children.push(composer);

  const cpp = generateCpp(doc);
  assert.match(cpp, /new PromptComposer/);
  assert.match(cpp, /PromptAttachment/);
  assert.match(cpp, /setAttachments\(/);
  assert.match(cpp, /setModeOptions\(/);
  assert.match(cpp, /CtrlEnterSubmits/);

  const py = generatePython(doc);
  assert.match(py, /from fluentqt\.textfields import PromptAttachment, PromptComposer/);
  assert.match(py, /PromptComposer\(/);
  assert.match(py, /PromptAttachment\(/);
  assert.match(py, /setGenerating\(True\)/);

  const ui = generateDesignerUi(doc);
  assert.match(ui, /<widget class="FluentPromptComposer"/);
  assert.match(ui, /name="formAttachments"[^>]*>.*att_1.*PromptComposer\.cpp.*C\+\+/);
  assert.match(ui, /name="formSubmitBehavior"[^>]*>.*CtrlEnterSubmits/);
  assert.match(ui, /name="formModeOptions"[^>]*>.*Gemini 2\.5 Pro.*Claude 3\.7/);
  assert.doesNotMatch(ui, /name="modeOptions"/);
});

test('ThoughtChain codegen produces valid C++, PySide6, and Designer .ui output', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  const chain = createNode('ThoughtChain', doc);
  Object.assign(chain.props, {
    title: 'Agent trace',
    compact: true,
    connectorLinesVisible: false,
    items: ['Analyze | Completed | 180 | Plan', 'Run tool | Running | | Tool'],
  });
  chain.id = 'tc_1';
  doc.root.children.push(chain);

  const cpp = generateCpp(doc);
  assert.match(cpp, /new ThoughtChain/);
  assert.match(cpp, /ThoughtStep/);
  assert.match(cpp, /setSteps\(/);
  assert.match(cpp, /setCompact\(true\)/);

  const py = generatePython(doc);
  assert.match(py, /from fluentqt\.status_info import ThoughtChain, ThoughtStep/);
  assert.match(py, /ThoughtChain\(/);
  assert.match(py, /ThoughtStep\(/);
  assert.match(py, /setCompact\(True\)/);

  const ui = generateDesignerUi(doc);
  assert.match(ui, /<widget class="FluentThoughtChain"/);
  assert.match(ui, /property name="formSteps"/);
  assert.match(ui, /Analyze/);
  assert.match(ui, /Run tool/);
  assert.deepEqual(thoughtSteps([]), []);
  assert.equal(thoughtSteps(undefined).length, 3);
  assert.deepEqual(thoughtSteps([' | Done | 120ms | input', 'Check | Active | 2147483648']), [
    { id: 'step_1', title: 'Step 1', status: 'Completed', durationMs: -1, badgeText: 'input' },
    { id: 'step_2', title: 'Check', status: 'Running', durationMs: -1, badgeText: '' },
  ]);
});

test('HeatMapChart codegen produces valid C++, PySide6, and Designer .ui output', () => {
  const doc = cloneDoc(STUDIO_TEMPLATES.blank.document);
  const heat = createNode('HeatMapChart', doc);
  Object.assign(heat.props, {
    title: 'Wafer thermal map',
    coordinateMode: 'Cartesian',
    colorScale: 'Viridis',
    colorBarVisible: false,
    cellValuesVisible: true,
    matrixRows: ['12, 18, 24', '20, NaN, 42'],
  });
  heat.id = 'heat_1';
  doc.root.children.push(heat);

  const cpp = generateCpp(doc);
  assert.match(cpp, /#include <limits>/);
  assert.match(cpp, /new HeatMapChart/);
  assert.match(cpp, /new HeatMapModel/);
  assert.match(cpp, /setMatrix\(\{\{12, 18, 24\}, \{20, std::numeric_limits<double>::quiet_NaN\(\), 42\}\}\)/);
  assert.match(cpp, /setCoordinateMode\(HeatMapChart::Cartesian\)/);
  assert.match(cpp, /setColorScale\(HeatMapChart::Viridis\)/);
  assert.match(cpp, /setColorBarVisible\(false\)/);
  assert.match(cpp, /setCellValuesVisible\(true\)/);

  const py = generatePython(doc);
  assert.match(py, /from fluentqt\.charts import HeatMapChart, HeatMapModel/);
  assert.match(py, /HeatMapModel\(heat_1\)/);
  assert.match(py, /setMatrix\(\[\[12, 18, 24\], \[20, float\('nan'\), 42\]\]\)/);
  assert.match(py, /setCoordinateMode\(HeatMapChart\.CoordinateMode\.Cartesian\)/);
  assert.match(py, /setColorScale\(HeatMapChart\.ColorScale\.Viridis\)/);

  const ui = generateDesignerUi(doc);
  assert.match(ui, /<widget class="FluentHeatMapChart" name="heat_1">/);
  assert.match(ui, /<property name="formMatrix" stdset="0"><string notr="true">\[\[12,18,24\],\[20,null,42\]\]<\/string><\/property>/);
  assert.match(ui, /<property name="formCoordinateMode" stdset="0"><string notr="true">Cartesian<\/string><\/property>/);
  assert.match(ui, /<property name="formColorScale" stdset="0"><string notr="true">Viridis<\/string><\/property>/);

  heat.props.matrixRows = ['2147483648, -2147483649'];
  assert.match(generatePython(doc), /setMatrix\(\[\[2147483648\.0, -2147483649\.0\]\]\)/);
});

test('heat map previews and exports use the same rectangular decimal matrices', () => {
  const fixtures = JSON.parse(fs.readFileSync(new URL('../../tests/gallery/data/heat-map-matrices.json', import.meta.url)));
  for (const entry of fixtures) {
    const props = entry.lines === undefined ? {} : { matrixRows: entry.lines };
    const doc = { schemaVersion: 1, root: { id: 'root', type: 'VBox', children: [{ id: 'heat', type: 'HeatMapChart', props }] } };
    const parsed = parseHeatMapRows(entry.lines);
    const check = validateDocument(doc);
    if (entry.matrix) {
      assert.equal(check.ok, true, entry.name);
      assert.deepEqual(parsed.rows, entry.matrix);
      const xml = generateDesignerUi(doc).match(/name="formMatrix".*?<string notr="true">(.*?)<\/string>/)[1];
      assert.deepEqual(JSON.parse(xml), entry.matrix);
      if (entry.name === 'large-integer') {
        for (const generate of [generateCpp, generatePython]) {
          assert.match(generate(doc), /100000000000000000000\.0, -100000000000000000000\.0/);
        }
      }
    } else {
      assert.equal(check.ok, false, entry.name);
      assert.deepEqual([parsed.issue.row, parsed.issue.column], [entry.row, entry.column]);
      for (const generate of [generateCpp, generatePython, generateDesignerUi]) assert.throws(() => generate(doc), /heat: Row/);
      const restored = decodeShareState('v1.' + Buffer.from(JSON.stringify(doc)).toString('base64url'));
      assert.deepEqual(restored.document, doc);
      assert.deepEqual(restored.matrixIssue, check.matrixIssue);
    }
  }
});

test('studio-ai catalog summary, JSON extraction, and sanitizer repair imperfect LLM output', () => {
  const summary = buildCatalogSummary();
  for (const type of Object.keys(STUDIO_CATALOG)) {
    assert.ok(summary.includes(type), `Catalog summary missing ${type}`);
  }

  const wrapped = 'Here is your Fluent-Qt layout:\n```json\n{"root":{"id":"bad-id","type":"PushButton","props":{"text":"Save {ok}","fluentStyle":"accent","unknownProp":42},"children":[{"id":"ignored","type":"Label"}]}}\n```\nHope it helps!';
  const extracted = extractJsonFromText(wrapped);
  assert.equal(extracted.ok, true);
  assert.equal(extracted.data.root.type, 'PushButton');
  assert.equal(extractJsonFromText('not json at all').ok, false);

  // Repair alias types, hyphenated duplicate IDs, Field >1 child, and coerced props
  const messy = {
    root: {
      id: 'page-root',
      type: 'Column',
      props: { spacing: '16', padding: 20 },
      children: [
        { id: 'dup', type: 'Heading', props: { text: 'Settings', typography: 'title' } },
        {
          id: 'dup',
          type: 'FormField',
          props: { labelText: 'Port', required: 'true' },
          children: [
            { id: 'num-1', type: 'SpinBox', props: { value: '8080', minimum: 1, maximum: 65535 } },
            { id: 'extra-child', type: 'Button', props: { text: 'Trimmed' } },
          ],
        },
        { id: 'sw-1', type: 'Switch', props: { isOn: 'true' } },
        { id: 'bad-widget', type: 'NonExistentWidget' },
      ],
    },
  };
  const sanitized = sanitizeAiDocument(messy);
  assert.equal(sanitized.ok, true, sanitized.error);
  assert.equal(sanitized.document.root.id, 'root');
  assert.equal(sanitized.document.root.type, 'VBox');
  assert.equal(sanitized.document.root.props.spacing, 16);
  const label = sanitized.document.root.children[0];
  assert.equal(label.type, 'Label');
  assert.equal(label.props.typography, 'Title');
  const field = sanitized.document.root.children[1];
  assert.equal(field.type, 'Field');
  assert.equal(field.props.required, true);
  assert.equal(field.children.length, 1);
  assert.equal(field.children[0].type, 'NumberBox');
  assert.equal(field.children[0].props.value, 8080);
  assert.equal(sanitized.document.root.children[2].type, 'ToggleSwitch');
  assert.equal(validateDocument(sanitized.document).ok, true);

  // Repair loose multi-child NavigationView into 1 VBox page and demote nested Card inside Card.
  const navLoose = sanitizeAiDocument({
    root: {
      id: 'root',
      type: 'VBox',
      children: [
        {
          id: 'nav',
          type: 'NavigationView',
          props: { items: ['Overview', 'Logs'] },
          children: [
            { id: 't1', type: 'Label', props: { text: 'Dashboard' } },
            {
              id: 'outer_card',
              type: 'Card',
              children: [
                { id: 'inner_card', type: 'Card', children: [{ id: 'b1', type: 'Button', props: { text: 'Run' } }] },
              ],
            },
          ],
        },
      ],
    },
  });
  assert.equal(navLoose.ok, true, navLoose.error);
  const navNode = findNode(navLoose.document.root, 'nav');
  assert.equal(navNode.children.length, 1);
  assert.equal(navNode.children[0].type, 'VBox');
  const outerCard = findNode(navLoose.document.root, 'outer_card');
  assert.equal(outerCard.type, 'Card');
  assert.equal(outerCard.children[0].type, 'VBox');

  // Preserve properly wrapped multi-page NavigationView containers.
  const navPaged = sanitizeAiDocument({
    root: {
      id: 'root',
      type: 'VBox',
      children: [
        {
          id: 'nav',
          type: 'NavigationView',
          props: { items: ['Page 1', 'Page 2'] },
          children: [
            { id: 'p0', type: 'VBox', children: [{ id: 'l0', type: 'Label', props: { text: 'One' } }] },
            { id: 'p1', type: 'VBox', children: [{ id: 'l1', type: 'Label', props: { text: 'Two' } }] },
          ],
        },
      ],
    },
  });
  assert.equal(navPaged.ok, true);
  assert.equal(findNode(navPaged.document.root, 'nav').children.length, 2);
  assert.equal(findNode(navPaged.document.root, 'nav').children[0].id, 'p0');
});

test('studio-ai builds desktop architect prompt and presets cleanly', () => {
  assert.ok(AI_PROVIDER_PRESETS.deepseek?.baseUrl);
  assert.ok(AI_PROVIDER_PRESETS.ollama?.baseUrl);

  const msgs = buildAiMessages({ prompt: 'Build a GPU monitor', lang: 'en' });
  assert.equal(msgs.length, 2);
  assert.equal(msgs[0].role, 'system');
  assert.match(msgs[0].content, /NavigationView/);
  assert.match(msgs[0].content, /SplitView/);
  assert.match(msgs[0].content, /DataGrid\.modelData/);
  assert.match(msgs[1].content, /create new desktop page/);
  assert.match(msgs[1].content, /Build a GPU monitor/);
});

function makeSseStreamResponse(payloadStrings) {
  const encoder = new TextEncoder();
  const stream = new ReadableStream({
    start(controller) {
      for (const item of payloadStrings) {
        controller.enqueue(encoder.encode(`data: ${item}\n\n`));
      }
      controller.close();
    },
  });
  return new Response(stream, {
    status: 200,
    headers: { 'content-type': 'text/event-stream' },
  });
}

function makeOpenAiResponsesSse({
  text,
  reasoning = '',
  model = 'gpt-6-luna',
  finishIncomplete = false,
  usage = { input_tokens: 1800, output_tokens: 240, input_tokens_details: { cached_tokens: 1440 } },
}) {
  const events = [
    JSON.stringify({
      type: 'response.created',
      response: { id: 'resp_1', created_at: 1700000000, model },
    }),
  ];
  let outIdx = 0;
  if (reasoning) {
    events.push(JSON.stringify({
      type: 'response.output_item.added',
      output_index: outIdx,
      item: { type: 'reasoning', id: 'rs_1' },
    }));
    events.push(JSON.stringify({
      type: 'response.reasoning_summary_text.delta',
      item_id: 'rs_1',
      output_index: outIdx,
      summary_index: 0,
      delta: reasoning,
    }));
    events.push(JSON.stringify({
      type: 'response.output_item.done',
      output_index: outIdx,
      item: { type: 'reasoning', id: 'rs_1' },
    }));
    outIdx++;
  }
  events.push(JSON.stringify({
    type: 'response.output_item.added',
    output_index: outIdx,
    item: { type: 'message', id: 'msg_1' },
  }));
  const mid = Math.max(1, Math.floor(text.length / 2));
  for (const part of [text.slice(0, mid), text.slice(mid)].filter(Boolean)) {
    events.push(JSON.stringify({
      type: 'response.output_text.delta',
      item_id: 'msg_1',
      output_index: outIdx,
      delta: part,
    }));
  }
  events.push(JSON.stringify({
    type: 'response.output_item.done',
    output_index: outIdx,
    item: { type: 'message', id: 'msg_1' },
  }));
  events.push(JSON.stringify({
    type: finishIncomplete ? 'response.incomplete' : 'response.completed',
    response: {
      ...(finishIncomplete ? { incomplete_details: { reason: 'max_output_tokens' } } : {}),
      usage,
    },
  }));
  return makeSseStreamResponse(events);
}

function makeChatSse({
  text,
  model = 'deepseek-chat',
  finishReason = 'stop',
  usage = { prompt_tokens: 1800, completion_tokens: 240, prompt_tokens_details: { cached_tokens: 1440 } },
}) {
  const mid = Math.max(1, Math.floor(text.length / 2));
  const chunks = [text.slice(0, mid), text.slice(mid)].filter(Boolean);
  const events = chunks.map((chunk, i) => JSON.stringify({
    id: 'chatcmpl_1',
    object: 'chat.completion.chunk',
    model,
    choices: [{
      index: 0,
      delta: i === 0 ? { role: 'assistant', content: chunk } : { content: chunk },
      finish_reason: null,
    }],
  }));
  events.push(JSON.stringify({
    id: 'chatcmpl_1',
    object: 'chat.completion.chunk',
    model,
    choices: [{ index: 0, delta: {}, finish_reason: finishReason }],
    ...(usage ? { usage } : {}),
  }));
  events.push('[DONE]');
  return makeSseStreamResponse(events);
}

test('studio-ai generateStudioPageWithAi stays honest without config, retries custom JSON, and handles worker limits', async () => {
  const unconfigured = await generateStudioPageWithAi({
    prompt: 'Create a dashboard',
    config: { provider: 'auto', workerUrl: '' },
  });
  assert.equal(unconfigured.ok, false);
  assert.equal(unconfigured.needsConfig, true);

  let customCalls = 0;
  const seenChatUrls = [];
  const customFetch = async (url) => {
    seenChatUrls.push(url);
    customCalls++;
    const content = customCalls === 1
      ? 'Not valid JSON'
      : JSON.stringify({
          schemaVersion: 1,
          root: {
            id: 'root',
            type: 'VBox',
            children: [
              { id: 'title_1', type: 'Label', props: { text: 'Remote Custom Page' } },
              { id: 'btn_1', type: 'Button', props: { text: 'Apply' } },
            ],
          },
        });
    return makeChatSse({ text: content, model: 'test-model' });
  };
  const customRes = await generateStudioPageWithAi({
    prompt: 'Build a page',
    config: { provider: 'custom', baseUrl: 'https://api.example.com/v1', model: 'test-model', apiKey: 'sk-test' },
    fetchImpl: customFetch,
  });
  assert.equal(customRes.ok, true, customRes.error);
  assert.equal(customCalls, 2);
  assert.deepEqual(seenChatUrls, [
    'https://api.example.com/v1/chat/completions',
    'https://api.example.com/v1/chat/completions',
  ]);
  assert.equal(customRes.source, 'custom');
  assert.equal(findNode(customRes.document.root, 'title_1').props.text, 'Remote Custom Page');

  // Worker route success
  const workerRes = await generateStudioPageWithAi({
    prompt: 'Create login form',
    config: { provider: 'auto', workerUrl: 'https://worker.example.dev' },
    fetchImpl: async () => ({
      ok: true,
      status: 200,
      json: async () => ({
        ok: true,
        provider: 'cloudflare-workers-ai',
        model: '@cf/meta/llama-3.1-8b-instruct',
        content: '{"root":{"type":"VBox","children":[{"id":"l1","type":"Label","props":{"text":"Worker Login"}}]}}',
      }),
    }),
  });
  assert.equal(workerRes.ok, true);
  assert.equal(workerRes.source, 'worker');
  assert.equal(workerRes.document.root.children[0].props.text, 'Worker Login');

  // Worker rate-limit reports explicit error rather than silently faking an AI response
  const limitRes = await generateStudioPageWithAi({
    prompt: 'Create a settings page',
    config: { provider: 'auto', workerUrl: 'https://worker.example.dev' },
    fetchImpl: async () => ({ ok: false, status: 429, json: async () => ({ error: 'Daily free quota reached.' }) }),
  });
  assert.equal(limitRes.ok, false);
  assert.equal(limitRes.rateLimited, true);
  assert.equal(limitRes.errorCode, 'quotaReached');
  assert.match(limitRes.error, /今日免费额度/);
});

test('studio-ai routes OpenAI Responses, Chat Completions, keyless Ollama, and formats SDK API errors', async () => {
  const responsesDoc = {
    schemaVersion: 1,
    root: {
      id: 'root',
      type: 'VBox',
      children: [
        { id: 'editor_title', type: 'Label', props: { text: 'Markdown Notes' } },
        { id: 'editor_area', type: 'TextEdit', props: { placeholderText: 'Write here...' } },
      ],
    },
  };

  // 1. Both https://api.openai.com/v1 and https://api.openai.com/v1/responses/ route cleanly to Responses API
  for (const baseUrl of ['https://api.openai.com/v1', 'https://api.openai.com/v1/responses/']) {
    let seenUrl = '';
    let seenBody = null;
    const progressEvents = [];
    const res = await generateStudioPageWithAi({
      prompt: '生成一个文本编辑器',
      lang: 'zh',
      config: {
        provider: 'custom',
        baseUrl,
        model: 'gpt-6-luna',
        apiKey: 'sk-openai-test',
      },
      fetchImpl: async (url, init) => {
        seenUrl = url;
        seenBody = JSON.parse(init.body);
        return makeOpenAiResponsesSse({
          reasoning: 'Planning layout',
          text: JSON.stringify(responsesDoc),
          usage: { input_tokens: 1920, output_tokens: 210, input_tokens_details: { cached_tokens: 1536 } },
        });
      },
      onProgress: (evt) => progressEvents.push(evt),
    });
    assert.equal(res.ok, true, res.error);
    assert.equal(seenUrl, 'https://api.openai.com/v1/responses');
    assert.equal(seenBody.temperature, undefined);
    assert.equal(seenBody.max_output_tokens, 8192);
    assert.equal(seenBody.prompt_cache_key, 'fluentqt_studio_v1');
    assert.equal(seenBody.reasoning?.effort, 'medium');
    assert.equal(seenBody.reasoning?.summary, undefined);
    assert.equal(seenBody.text?.format?.type, 'json_object');
    assert.ok(progressEvents.some((e) => e.phase === 'thinking'));
    assert.ok(progressEvents.some((e) => e.phase === 'generating' && e.widgets >= 2));
    assert.deepEqual(res.usage, {
      inputTokens: 1920,
      outputTokens: 210,
      cachedTokens: 1536,
      cacheHitRate: 80,
    });
    assert.equal(findNode(res.document.root, 'editor_area').type, 'TextEdit');
  }

  // 2. Full /chat/completions URL & localhost keyless Ollama do not double-append paths
  let seenChatUrl = '';
  let seenChatBody = null;
  const directChatRes = await generateStudioPageWithAi({
    prompt: 'Create a text editor',
    config: {
      provider: 'custom',
      baseUrl: 'https://api.example.com/v1/chat/completions',
      model: 'gpt-4o-mini',
      apiKey: 'sk-test',
    },
    fetchImpl: async (url, init) => {
      seenChatUrl = url;
      seenChatBody = JSON.parse(init.body);
      return makeChatSse({ text: JSON.stringify(responsesDoc), model: 'gpt-4o-mini' });
    },
  });
  assert.equal(directChatRes.ok, true, directChatRes.error);
  assert.equal(seenChatUrl, 'https://api.example.com/v1/chat/completions');
  assert.equal(seenChatBody.stream_options?.include_usage, true);

  let seenOllamaUrl = '';
  let ollamaAuthHeader;
  const ollamaRes = await generateStudioPageWithAi({
    prompt: 'Local page',
    config: {
      provider: 'custom',
      baseUrl: 'http://localhost:11434/v1',
      model: 'qwen2.5:7b',
      apiKey: '',
    },
    fetchImpl: async (url, init) => {
      seenOllamaUrl = url;
      ollamaAuthHeader = init.headers?.authorization ?? init.headers?.Authorization;
      return makeChatSse({ text: JSON.stringify(responsesDoc), model: 'qwen2.5:7b', usage: null });
    },
  });
  assert.equal(ollamaRes.ok, true, ollamaRes.error);
  assert.equal(seenOllamaUrl, 'http://localhost:11434/v1/chat/completions');
  assert.equal(ollamaAuthHeader, undefined);

  // 3. SDK APICallError 401 formats cleanly without retries
  let authCalls = 0;
  const authErrRes = await generateStudioPageWithAi({
    prompt: 'Create a page',
    config: {
      provider: 'custom',
      baseUrl: 'https://api.openai.com/v1',
      model: 'gpt-4o-mini',
      apiKey: 'sk-bad',
    },
    fetchImpl: async () => {
      authCalls++;
      return new Response(
        JSON.stringify({ error: { message: 'Incorrect API key provided', type: 'invalid_request_error' } }),
        { status: 401, headers: { 'content-type': 'application/json' } },
      );
    },
  });
  assert.equal(authCalls, 1);
  assert.equal(authErrRes.ok, false);
  assert.equal(authErrRes.error, 'HTTP 401: Incorrect API key provided');
});

test('studio-ai static system prompt maximizes cache hit rate, rescues stray braces, and skips truncated retries', async () => {
  const mZh = buildAiMessages({ prompt: '做一个文本编辑器', lang: 'zh' });
  const mEn = buildAiMessages({ prompt: 'Create a dashboard', lang: 'en' });
  assert.equal(mZh[0].content, mEn[0].content);
  assert.ok(mZh[0].content.length >= 4200 && mZh[0].content.length <= 9600, `Unexpected prompt length: ${mZh[0].content.length}`);
  for (const type of Object.keys(STUDIO_CATALOG)) {
    assert.ok(mZh[0].content.includes(type), `System prompt missing ${type}`);
  }

  // Design metadata, extended Button/FontIcon glyphs, DataGrid headers, and safe/unsafe SVG handling
  const designPayload = JSON.stringify({
    schemaVersion: 1,
    design: { theme: 'dark', accentColor: '#8764b8' },
    root: {
      id: 'root',
      type: 'VBox',
      props: { spacing: 12, padding: 14 },
      children: [
        { id: 'btn_cam', type: 'Button', props: { text: 'Shot', icon: 'Camera', fluentStyle: 'Accent' } },
        { id: 'fi_mus', type: 'FontIcon', props: { glyph: 'Music' } },
        {
          id: 'dg',
          type: 'DataGrid',
          props: { headers: ['Node', 'Status'], modelData: [['node-1', 'Online']] },
        },
        {
          id: 'iv_ok',
          type: 'ImageViewer',
          props: { svg: '<svg viewBox="0 0 120 80" xmlns="http://www.w3.org/2000/svg"><rect width="120" height="80" fill="#8764B8"/></svg>' },
        },
        {
          id: 'iv_xss',
          type: 'ImageViewer',
          props: {
            svg: '<svg viewBox="0 0 10 10"><script>alert(1)</script></svg>',
            imageUrl: 'https://evil.example.com/payload.png',
            mediaTheme: 'Music',
          },
        },
      ],
    },
  });
  const cleaned = sanitizeAiDocument(designPayload);
  assert.equal(cleaned.ok, true, cleaned.error);
  assert.deepEqual(cleaned.document.design, { theme: 'dark', accentColor: '#8764B8' });
  assert.equal(validateDocument(cleaned.document).ok, true);
  const ivOk = findNode(cleaned.document.root, 'iv_ok');
  const ivXss = findNode(cleaned.document.root, 'iv_xss');
  assert.match(ivOk.props.svg, /^<svg\b/);
  assert.equal(ivXss.props.svg, undefined);
  assert.equal(ivXss.props.imageUrl, undefined);
  assert.equal(ivXss.props.mediaTheme, 'Music');

  const cppOut = generateCpp(cleaned.document);
  const pyOut = generatePython(cleaned.document);
  assert.match(cppOut, /setImage\(\w+\.read\(\)\)/);
  assert.match(pyOut, /setImage\(\w+\.read\(\)\)/);
  assert.ok(cppOut.includes('viewBox=\\"0 0 120 80\\"'));
  assert.ok(pyOut.includes('viewBox=\\"0 0 120 80\\"'));
  assert.doesNotMatch(cppOut, /applyAccentOverride/);
  assert.match(cppOut, /setIconGlyph\(Typography::Icons::Camera\)/);
  assert.match(cppOut, /setHorizontalHeaderLabels\(\{QStringLiteral\("Node"\), QStringLiteral\("Status"\)\}\)/);
  assert.doesNotMatch(pyOut, /set_accent_color/);
  assert.match(pyOut, /setIconGlyph\(Typography\.Icons\.Camera\)/);
  assert.match(pyOut, /setHorizontalHeaderLabels\(\["Node", "Status"\]\)/);

  // Stray unclosed `{` in prose before valid JSON must not trigger Unclosed JSON failure
  const strayText = 'Thinking note {draft layout:\n' + JSON.stringify({
    root: { id: 'root', type: 'VBox', children: [{ id: 't1', type: 'Label', props: { text: 'Rescued' } }] },
  });
  const rescued = extractJsonFromText(strayText);
  assert.equal(rescued.ok, true);
  assert.equal(rescued.data.root.children[0].props.text, 'Rescued');

  // Truncated Chat output (finish_reason: length) must NOT make a second costly retry request
  let chatTruncCalls = 0;
  const chatTruncRes = await generateStudioPageWithAi({
    prompt: 'Build giant workspace',
    lang: 'zh',
    config: {
      provider: 'custom',
      baseUrl: 'https://api.deepseek.com/v1',
      model: 'deepseek-chat',
      apiKey: 'sk-test',
    },
    fetchImpl: async () => {
      chatTruncCalls++;
      return makeChatSse({
        text: '{"root":{"id":"root","type":"VBox"',
        finishReason: 'length',
        usage: { prompt_tokens: 1500, completion_tokens: 4096 },
      });
    },
  });
  assert.equal(chatTruncCalls, 1);
  assert.equal(chatTruncRes.ok, false);
  assert.equal(chatTruncRes.truncated, true);

  // Truncated Responses output (response.incomplete) must also skip second retry
  let respTruncCalls = 0;
  const respTruncRes = await generateStudioPageWithAi({
    prompt: 'Build giant workspace',
    lang: 'en',
    config: {
      provider: 'custom',
      baseUrl: 'https://api.openai.com/v1',
      model: 'gpt-6-luna',
      apiKey: 'sk-openai-test',
    },
    fetchImpl: async () => {
      respTruncCalls++;
      return makeOpenAiResponsesSse({
        text: '{"root":{"id":"root","type":"VBox"',
        finishIncomplete: true,
        usage: { input_tokens: 1600, output_tokens: 4096 },
      });
    },
  });
  assert.equal(respTruncCalls, 1);
  assert.equal(respTruncRes.ok, false);
  assert.equal(respTruncRes.truncated, true);
});

test('studio-ai conversational iteration, selected-node refine, and style presets keep static system prompt cached', async () => {
  const baseDoc = {
    schemaVersion: 1,
    design: { theme: 'dark', accentColor: '#00B7C3' },
    root: {
      id: 'root',
      type: 'VBox',
      props: { spacing: 12, padding: 14 },
      children: [
        { id: 'hdr_lbl', type: 'Label', props: { text: 'Agent Workbench', typography: 'Title' } },
        {
          id: 'composer_card',
          type: 'Card',
          props: { padding: 12, spacing: 8 },
          children: [
            { id: 'composer_input', type: 'TextEdit', props: { placeholderText: 'Ask anything...' } },
            { id: 'send_btn', type: 'Button', props: { text: 'Send', fluentStyle: 'Accent' } },
          ],
        },
      ],
    },
  };

  const baseSys = buildAiMessages({ prompt: 'a', lang: 'zh' })[0].content;
  for (const mode of ['create', 'iterate', 'refine']) {
    for (const preset of Object.keys(AI_STYLE_PRESETS)) {
      const msgs = buildAiMessages({
        prompt: 'Add clear button',
        lang: mode === 'refine' ? 'en' : 'zh',
        mode,
        currentDoc: baseDoc,
        targetNodeId: 'composer_card',
        stylePreset: preset,
      });
      assert.equal(msgs[0].content, baseSys);
    }
  }

  const refineMsgs = buildAiMessages({
    prompt: 'Add an attachment button next to Send',
    lang: 'en',
    mode: 'refine',
    currentDoc: baseDoc,
    targetNodeId: 'composer_card',
  });
  assert.match(refineMsgs[1].content, /Mode: refine selected node subtree/);
  assert.match(refineMsgs[1].content, /"id":"composer_card"/);

  // applyRefinedSubtree replaces only the targeted node and preserves siblings + design
  const refined = applyRefinedSubtree(baseDoc, 'composer_card', JSON.stringify({
    id: 'composer_card',
    type: 'Card',
    props: { padding: 12, spacing: 8 },
    children: [
      { id: 'composer_input', type: 'TextEdit', props: { placeholderText: 'Ask or attach...' } },
      {
        id: 'composer_actions',
        type: 'HBox',
        props: { spacing: 8, align: 'Center' },
        children: [
          { id: 'attach_btn', type: 'Button', props: { text: 'Attach', icon: 'Link' } },
          { id: 'send_btn', type: 'Button', props: { text: 'Send', icon: 'Send', fluentStyle: 'Accent' } },
        ],
      },
    ],
  }));
  assert.equal(refined.ok, true, refined.error);
  assert.equal(refined.focusNodeId, 'composer_card');
  assert.deepEqual(refined.document.design, { theme: 'dark', accentColor: '#00B7C3' });
  assert.equal(findNode(refined.document.root, 'hdr_lbl').props.text, 'Agent Workbench');
  assert.equal(findNode(refined.document.root, 'attach_btn').props.icon, 'Link');

  // Style preset applies default design when AI omits design in create mode
  let seenIterateUser = '';
  const iterateRes = await generateStudioPageWithAi({
    prompt: 'Rename title to Ops Console',
    lang: 'en',
    mode: 'iterate',
    currentDoc: baseDoc,
    config: { provider: 'custom', baseUrl: 'https://api.deepseek.com/v1', model: 'deepseek-chat', apiKey: 'sk-test' },
    fetchImpl: async (_url, init) => {
      const body = JSON.parse(init.body);
      seenIterateUser = body.messages[1].content;
      const updated = structuredClone(baseDoc);
      updated.root.children[0].props.text = 'Ops Console';
      delete updated.design;
      return new Response(
        `data: ${JSON.stringify({ id: 'c1', model: 'deepseek-chat', choices: [{ index: 0, delta: { content: JSON.stringify(updated) }, finish_reason: 'stop' }] })}\n\ndata: [DONE]\n\n`,
        { status: 200, headers: { 'content-type': 'text/event-stream' } },
      );
    },
  });
  assert.equal(iterateRes.ok, true, iterateRes.error);
  assert.match(seenIterateUser, /Mode: iterate current desktop page/);
  assert.deepEqual(iterateRes.document.design, { theme: 'dark', accentColor: '#00B7C3' });

  const createPresetRes = await generateStudioPageWithAi({
    prompt: 'Simple note card',
    lang: 'zh',
    mode: 'create',
    stylePreset: 'editorial-coral',
    config: { provider: 'custom', baseUrl: 'https://api.deepseek.com/v1', model: 'deepseek-chat', apiKey: 'sk-test' },
    fetchImpl: async () => new Response(
      `data: ${JSON.stringify({ id: 'c2', model: 'deepseek-chat', choices: [{ index: 0, delta: { content: JSON.stringify({ root: { id: 'root', type: 'VBox', children: [{ id: 'l1', type: 'Label', props: { text: '笔记' } }] } }) }, finish_reason: 'stop' }] })}\n\ndata: [DONE]\n\n`,
      { status: 200, headers: { 'content-type': 'text/event-stream' } },
    ),
  });
  assert.equal(createPresetRes.ok, true, createPresetRes.error);
  assert.deepEqual(createPresetRes.document.design, { theme: 'light', accentColor: '#D84A38' });
});

test('Worker iteration includes the current document and refinement changes only the selected subtree', async () => {
  const { default: worker } = await import('./studio-ai-worker/worker.js');
  const original = { schemaVersion: 1, design: { theme: 'light' },
    root: { id: 'root', type: 'VBox', children: [
      { id: 'save', type: 'Button', props: { text: 'Save' } },
      { id: 'heading', type: 'Label', props: { text: 'Original heading' } },
    ] } };
  const updated = structuredClone(original);
  updated.root.children[0].props.text = 'Confirm';
  updated.root.children.pop();
  let userMessage;
  let quotaCode = '';
  const fetchImpl = (_url, init) => worker.fetch(new Request('https://worker.example', {
    ...init, headers: { ...init.headers, Origin: 'https://studio.example' },
  }), {
    ALLOWED_ORIGINS: 'https://studio.example',
    STUDIO_QUOTA: { idFromName: id => id, get: () => ({
      fetch: () => quotaCode
        ? new Response('Quota unavailable', { status: 429, headers: { 'X-Studio-Error': quotaCode } })
        : new Response(''),
    }) },
    AI: { run: async (_model, { messages }) => {
      userMessage = messages[1].content;
      return { response: JSON.stringify(updated) };
    } },
  });
  const options = { currentDoc: original, prompt: 'Rename the button', lang: 'en',
    config: { provider: 'auto', workerUrl: 'https://worker.example' }, fetchImpl };
  for (const lang of ['en', 'zh', 'ja', 'zh-TW', 'ko', 'de', 'ru', 'es', 'fr']) {
    const result = await generateStudioPageWithAi({ ...options, lang });
    assert.equal(result.ok, true);
    assert.ok(userMessage.includes(`(lang=${lang})`));
  }
  for (quotaCode of ['quotaReached', 'quotaHourly', 'quotaMinute']) {
    const result = await generateStudioPageWithAi({ ...options, lang: 'ja' });
    assert.equal(result.rateLimited, true);
    assert.equal(result.errorCode, quotaCode);
  }
  quotaCode = '';
  const iteration = await generateStudioPageWithAi({ ...options, mode: 'iterate' });
  assert.ok(iteration.ok, iteration.error);
  assert.match(userMessage, /Original heading/);
  const refined = await generateStudioPageWithAi({ ...options, mode: 'refine', targetNodeId: 'save' });
  assert.ok(refined.ok, refined.error);
  assert.match(userMessage, /Target node id: "save"/);
  assert.equal(refined.document.root.children[0].props.text, 'Confirm');
  assert.deepEqual(refined.document.root.children[1], original.root.children[1]);
  assert.deepEqual(refined.document.design, original.design);
  assert.equal(applyRefinedSubtree(original, 'heading', updated).ok, false);
});

test('custom key belongs to its service origin', () => {
  const config = { baseUrl: 'https://provider.example/v1', keyOrigin: 'https://provider.example', apiKey: 'test-key' };
  changeAiEndpoint(config, 'https://provider.example/custom');
  assert.equal(config.apiKey, 'test-key');
  changeAiEndpoint(config, 'https://other.example/v1');
  assert.equal(config.apiKey, '');
  assert.equal(config.keyOrigin, 'https://other.example');
});

test('gateway quota survives a new instance and keeps rolling windows across UTC midnight', async (t) => {
  const sqlite = process.getBuiltinModule?.('node:sqlite');
  if (!sqlite) return t.skip('requires Node with built-in SQLite');

  const { StudioQuota } = await import('./studio-ai-worker/worker.js');
  const db = new sqlite.DatabaseSync(':memory:');
  t.after(() => db.close());
  const storage = {
    sql: { exec: (query, ...args) => db.prepare(query).all(...args) },
    transactionSync: (callback) => {
      db.exec('BEGIN');
      try {
        const result = callback();
        db.exec('COMMIT');
        return result;
      } catch (error) {
        db.exec('ROLLBACK');
        throw error;
      }
    },
  };
  const limits = { RATE_LIMIT_PER_MIN: 1, RATE_LIMIT_PER_HOUR: 2, MAX_DAILY_REQUESTS: 2 };
  let now = Date.UTC(2026, 0, 1, 23, 59, 30);
  t.mock.method(Date, 'now', () => now);
  let quota = new StudioQuota({ storage }, limits);
  const admit = async (ip) => {
    const response = await quota.fetch(new Request('https://quota.internal/admit', { method: 'POST', body: ip }));
    return response.headers.get('X-Studio-Error') || response.status;
  };
  assert.equal(await admit('a'), 200);
  assert.equal(await admit('b'), 200);
  quota = new StudioQuota({ storage }, limits);
  assert.equal(await admit('c'), 'quotaReached');
  now += 30_000;
  assert.equal(await admit('a'), 'quotaMinute');
  now += 30_000;
  assert.equal(await admit('a'), 200);
  now += 60_000;
  assert.equal(await admit('a'), 'quotaHourly');
  assert.equal(await admit('c'), 200);
});

test('generated Studio locale bundles cover all 7 extra languages cleanly', () => {
  const extraLocales = ['zh-TW', 'ja', 'ko', 'de', 'ru', 'es', 'fr'];
  const schemaLabels = new Set();
  for (const field of ANCHOR_CHILD_SCHEMA) {
    if (field.label?.en) schemaLabels.add(field.label.en);
  }
  for (const meta of Object.values(STUDIO_CATALOG)) {
    for (const field of meta.propSchema || []) {
      if (field.label?.en) schemaLabels.add(field.label.en);
    }
  }

  for (const lang of extraLocales) {
    const bundlePath = path.resolve(process.cwd(), 'site/studio/locales', `${lang}.json`);
    assert.ok(fs.existsSync(bundlePath), `Missing generated Studio locale bundle: ${bundlePath}`);
    const bundle = JSON.parse(fs.readFileSync(bundlePath, 'utf8'));
    assert.deepEqual(Object.keys(bundle.components).sort(), Object.keys(STUDIO_CATALOG).sort(), lang);

    for (const cat of STUDIO_CATEGORIES) {
      assert.equal(typeof bundle.categories?.[cat.id], 'string', `${lang} missing category ${cat.id}`);
      assert.ok(bundle.categories[cat.id].trim().length > 0, `${lang} empty category ${cat.id}`);
    }
    for (const type of Object.keys(STUDIO_CATALOG)) {
      assert.equal(typeof bundle.components?.[type], 'string', `${lang} missing component ${type}`);
      assert.ok(bundle.components[type].trim().length > 0, `${lang} empty component ${type}`);
    }
    for (const tid of Object.keys(STUDIO_TEMPLATES)) {
      assert.equal(typeof bundle.templates?.[tid]?.label, 'string', `${lang} missing template label ${tid}`);
      assert.equal(typeof bundle.templates?.[tid]?.description, 'string', `${lang} missing template desc ${tid}`);
      assert.ok(bundle.templates[tid].label.trim().length > 0);
      assert.ok(bundle.templates[tid].description.trim().length > 0);
    }
    for (const key of ['qtTag', 'qtTagHint', 'pluginTag', 'pluginTagHint', 'schematicBanner.text', 'schematicBanner.localHint', 'schematicBanner.dismiss']) {
      assert.equal(typeof bundle.ui?.[key], 'string', `${lang} missing ui key ${key}`);
      assert.ok(bundle.ui[key].trim().length > 0, `${lang} empty ui key ${key}`);
    }
    for (const label of schemaLabels) {
      assert.equal(typeof bundle.strings?.[label], 'string', `${lang} missing prop label ${label}`);
      assert.ok(bundle.strings[label].trim().length > 0, `${lang} empty prop label ${label}`);
    }
  }
});

test('multi-select shared properties, batch update, single-undo, duplicate, and descendant-safe delete', () => {
  const baseDoc = {
    schemaVersion: 1,
    root: {
      id: 'root',
      type: 'AnchorBox',
      props: { minHeight: 540, padding: 16 },
      children: [
        { id: 'btn_a', type: 'Button', props: { text: 'Save', fluentStyle: 'Accent', enabled: true, anchorPosition: 'TopLeft', anchorMargin: 16, anchorOffsetX: 0, anchorOffsetY: 0 } },
        { id: 'btn_b', type: 'Button', props: { text: 'Cancel', fluentStyle: 'Standard', enabled: true, anchorPosition: 'TopLeft', anchorMargin: 16, anchorOffsetX: 120, anchorOffsetY: 0 } },
        {
          id: 'card_1',
          type: 'Card',
          props: { anchorPosition: 'TopLeft', anchorMargin: 16, anchorOffsetX: 0, anchorOffsetY: 60 },
          children: [
            { id: 'nested_lbl', type: 'Label', props: { text: 'Inside card' } },
          ],
        },
      ],
    },
  };

  const sharedButtons = collectSharedProperties(baseDoc, ['btn_a', 'btn_b']);
  assert.equal(sharedButtons.commonType, 'Button');
  assert.equal(sharedButtons.values.enabled, true);
  assert.ok(sharedButtons.mixedKeys.includes('text'));
  assert.ok(sharedButtons.mixedKeys.includes('fluentStyle'));
  assert.ok(!sharedButtons.mixedKeys.includes('enabled'));
  assert.ok(sharedButtons.sharedKeys.includes('anchorOffsetX'));

  const history = createHistory(baseDoc);
  const patched = updateMultipleNodesProps(history.current(), ['btn_a', 'btn_b'], { text: 'Apply', fluentStyle: 'Accent' });
  assert.equal(patched.ok, true);
  history.push(patched.document);
  assert.equal(findNode(history.current().root, 'btn_a').props.text, 'Apply');
  assert.equal(findNode(history.current().root, 'btn_b').props.text, 'Apply');

  const afterBatch = collectSharedProperties(history.current(), ['btn_a', 'btn_b']);
  assert.ok(!afterBatch.mixedKeys.includes('text'));
  assert.equal(afterBatch.values.text, 'Apply');

  // Single undo reverts both buttons atomically
  history.undo();
  assert.equal(findNode(history.current().root, 'btn_a').props.text, 'Save');
  assert.equal(findNode(history.current().root, 'btn_b').props.text, 'Cancel');

  // Heterogeneous shared keys include anchor placement when sharing AnchorBox parent
  const sharedMixed = collectSharedProperties(baseDoc, ['btn_a', 'card_1']);
  assert.equal(sharedMixed.commonType, null);
  assert.ok(sharedMixed.sharedKeys.includes('anchorPosition'));

  // Batch duplicate offsets both AnchorBox children cleanly
  const duped = duplicateMultipleNodes(baseDoc, ['btn_a', 'btn_b']);
  assert.equal(duped.ok, true);
  assert.equal(duped.duplicatedIds.length, 2);
  assert.equal(findNode(duped.document.root, duped.duplicatedIds[0]).props.anchorOffsetX, 24);
  assert.equal(findNode(duped.document.root, duped.duplicatedIds[1]).props.anchorOffsetX, 144);

  // Batch delete prunes nested descendant of selected parent without erroring
  const removed = removeMultipleNodes(baseDoc, ['card_1', 'nested_lbl', 'btn_a', 'root']);
  assert.equal(removed.ok, true);
  assert.equal(findNode(removed.document.root, 'card_1'), null);
  assert.equal(findNode(removed.document.root, 'nested_lbl'), null);
  assert.equal(findNode(removed.document.root, 'btn_a'), null);
  assert.ok(findNode(removed.document.root, 'btn_b'));
});

test('batch edits keep checkbox states and numeric ranges consistent for each selected type', () => {
  const doc = { root: { id: 'root', type: 'VBox', children: [
    { id: 'box', type: 'CheckBox', props: { checked: false, checkState: 'Unchecked' } },
    { id: 'radio', type: 'RadioButton', props: { checked: false } },
    { id: 'slider', type: 'Slider', props: { minimum: 2, maximum: 80, value: 3 } },
    { id: 'stars', type: 'RatingControl', props: { maxRating: 5, value: 3 } },
  ] } };
  for (const ids of [['radio', 'box'], ['box', 'radio']]) {
    const checked = updateMultipleNodesProps(doc, ids, { checked: true });
    assert.equal(checked.ok, true);
    assert.deepEqual(findNode(checked.document.root, 'box').props, { checked: true, checkState: 'Checked' });
    assert.deepEqual(findNode(checked.document.root, 'radio').props, { checked: true });
    const partial = updateNodeProps(checked.document, 'box', { checkState: 'PartiallyChecked' });
    assert.deepEqual(findNode(partial.document.root, 'box').props,
      { checked: false, checkState: 'PartiallyChecked', tristate: true });
  }
  for (const ids of [['slider', 'stars'], ['stars', 'slider']]) {
    const value = collectSharedProperties(doc, ids).fields.find(field => field.id === 'value');
    assert.deepEqual([value.minimum, value.maximum, value.integer], [2, 5, true]);
    assert.equal(updateMultipleNodesProps(doc, ids, { value: 4 }).ok, true);
    assert.equal(updateMultipleNodesProps(doc, ids, { value: 6 }).ok, false);
    assert.equal(updateMultipleNodesProps(doc, ids, { value: 3.5 }).ok, false);
    assert.equal(findNode(doc.root, 'slider').props.value, 3);
  }
  const sliders = { root: { id: 'root', type: 'VBox', children: [
    { id: 'a', type: 'Slider' }, { id: 'b', type: 'NumberBox' },
  ] } };
  const loaded = { Slider: { properties: [{ id: 'maximum', type: 'number', minimum: 0, maximum: 200, integer: true }] } };
  for (const cache of [{}, loaded]) {
    for (const ids of [['a', 'b'], ['b', 'a']]) {
      const limit = collectSharedProperties(sliders, ids, cache).fields.find(field => field.id === 'maximum');
      assert.deepEqual([limit.minimum, limit.maximum], [1, 200]);
    }
  }
  for (const widget of sliders.root.children) widget.props = { minimum: 500, maximum: 800, value: 600 };
  const configured = collectSharedProperties(sliders, ['a', 'b'], loaded).fields.find(field => field.id === 'value');
  assert.deepEqual([configured.minimum, configured.maximum], [500, 800]);
  assert.equal(updateMultipleNodesProps(sliders, ['a', 'b'], { value: 700 }, loaded).ok, true);
});

test('local view container isolation resolves containers and viewport framing', () => {
  const doc = {
    schemaVersion: 1,
    root: {
      id: 'root',
      type: 'AnchorBox',
      children: [
        {
          id: 'outer_card',
          type: 'Card',
          children: [
            {
              id: 'inner_row',
              type: 'HBox',
              children: [
                { id: 'save_btn', type: 'Button', props: { text: 'Save' } },
              ],
            },
          ],
        },
        { id: 'loose_label', type: 'Label', props: { text: 'Root child' } },
      ],
    },
  };

  assert.equal(isStudioContainerNode(findNode(doc.root, 'outer_card')), true);
  assert.equal(isStudioContainerNode(findNode(doc.root, 'save_btn')), false);

  assert.equal(resolveLocalViewContainerId(doc.root, 'root'), null);
  assert.equal(resolveLocalViewContainerId(doc.root, 'loose_label'), null);
  assert.equal(resolveLocalViewContainerId(doc.root, 'outer_card'), 'outer_card');
  assert.equal(resolveLocalViewContainerId(doc.root, 'inner_row'), 'inner_row');
  assert.equal(resolveLocalViewContainerId(doc.root, 'save_btn'), 'inner_row');

  const framing = computeLocalViewFraming({ x: 120, y: 80, w: 300, h: 160 }, 900, 600);
  assert.equal(framing.originX, 120);
  assert.equal(framing.originY, 80);
  assert.equal(framing.sceneW, 300);
  assert.equal(framing.sceneH, 160);
  assert.ok(framing.zoom > 1.0 && framing.zoom <= 2.2);
});

test('SettingCard and SettingGroup enforce capacity and export C++, PySide6, and .ui cleanly', () => {
  const doc = { schemaVersion: 1, root: { id: 'root', type: 'VBox', props: {}, children: [] } };
  const group = createNode('SettingGroup', doc);
  const card = createNode('SettingCard', doc);
  const toggle = createNode('ToggleSwitch', doc);
  const expander = createNode('Expander', doc);
  card.props.title = 'Telemetry';
  card.props.clickable = true;
  card.props.layoutMode = 'Stacked';
  card.props.appearance = 'Canvas';
  card.props.iconGlyph = 'Info';
  card.children = [toggle];
  group.props.title = 'Diagnostics';
  group.props.cardSpacing = 6;
  group.children = [card, expander];
  doc.root.children.push(group);

  assert.equal(canAcceptChild(card, 1), false);
  assert.equal(canAcceptChild(group, 2), true);
  assert.equal(validateDocument(doc).ok, true);

  const invalidDoc = cloneDoc(doc);
  invalidDoc.root.children[0].children[0].children.push(createNode('Button', invalidDoc));
  assert.equal(validateDocument(invalidDoc).ok, false);

  const cpp = generateCpp(doc);
  assert.match(cpp, /new SettingGroup/);
  assert.match(cpp, /->setCardSpacing\(6\)/);
  assert.match(cpp, /new SettingCard/);
  assert.match(cpp, /->setLayoutMode\(SettingCard::LayoutMode::Stacked\)/);
  assert.match(cpp, /->setIconGlyph\(Typography::Icons::Info\)/);
  assert.match(cpp, /->setActionWidget\(/);
  assert.match(cpp, /->addCard\(/);

  const py = generatePython(doc);
  assert.match(py, /from fluentqt\.layout import .*SettingCard.*SettingGroup|SettingGroup/);
  assert.match(py, /\.setLayoutMode\(SettingCard\.LayoutMode\.Stacked\)/);
  assert.match(py, /\.setOwnedActionWidget\(/);
  assert.match(py, /\.addOwnedCard\(/);

  const ui = generateDesignerUi(doc);
  assert.match(ui, /<widget class="FluentSettingGroup"/);
  assert.match(ui, /<addpagemethod>addFormCard<\/addpagemethod>/);
  assert.match(ui, /<widget class="FluentSettingCard"/);
  assert.match(ui, /<addpagemethod>setFormPage<\/addpagemethod>/);
  assert.match(ui, /name="formLayoutMode" stdset="0"><string notr="true">Stacked/);
  assert.match(ui, /name="formAppearance" stdset="0"><string notr="true">Canvas/);
  assert.match(ui, /<property name="iconGlyph" stdset="0"><string>ic_fluent_info_20_regular<\/string><\/property>/);
});

test('deriveOklchAccentRamp, tonal scale, and Studio DTCG export satisfy WCAG contrast', () => {
  for (const seed of ['#005FB8', '#FFB900', '#8764B8', '#00B7C3']) {
    const light = deriveOklchAccentRamp(seed, false);
    assert.ok(wcagContrastRatio(light.textOnAccent, light.accentDefault) >= 4.5, `${seed} light onAccent`);
    assert.ok(wcagContrastRatio(light.textAccentPrimary, '#FFFFFF') >= 4.5, `${seed} light link white`);
    assert.ok(wcagContrastRatio(light.textAccentPrimary, '#F3F3F3') >= 4.5, `${seed} light link canvas`);

    const dark = deriveOklchAccentRamp(seed, true);
    assert.ok(wcagContrastRatio(dark.textOnAccent, dark.accentDefault) >= 4.5, `${seed} dark onAccent`);
    assert.ok(wcagContrastRatio(dark.accentDefault, '#2C2C2C') >= 4.5, `${seed} dark accent surface`);
    assert.ok(wcagContrastRatio(dark.textAccentPrimary, '#2C2C2C') >= 7.0, `${seed} dark link surface`);

    const scale = generateOklchTonalScale(seed, 11);
    assert.equal(scale.length, 11);
  }

  const shared = JSON.parse(fs.readFileSync(new URL('../../tests/components/data/adaptive-brand-colors.json', import.meta.url)));
  for (const [seed, modes] of Object.entries(shared)) {
    for (const [mode, expected] of Object.entries(modes)) {
      const ramp = deriveOklchAccentRamp(seed, mode === 'dark');
      for (const [key, value] of Object.entries(expected)) assert.equal(ramp[key], value, `${seed} ${mode} ${key}`);
    }
  }

  const dtcg = exportStudioDtcgTokens({ design: { theme: 'dark', accentColor: '#FFB900' } });
  assert.deepEqual(dtcg.brand.seed.$value, { colorSpace: 'srgb', components: [1, 185 / 255, 0] });
  assert.equal(dtcg.color.$type, 'color');
  assert.deepEqual(dtcg.color.light.textOnAccent.$value, { colorSpace: 'srgb', components: [0, 0, 0] });
  for (const design of [{}, { theme: 'light' }, { theme: 'dark' }]) {
    const inherited = exportStudioDtcgTokens({ design });
    assert.ok(!('brand' in inherited) && !('color' in inherited));
  }
  assert.match(dtcg.color.dark.accentDefault.$extensions.fluentqt.oklch, /^oklch\(/);
});

test('shared documents keep code separate from bounded view preferences', async () => {
  const {studioView, studioShareDocument} = await import('../../site/studio/studio-core.mjs');
  const {encodePreview, decodePreview} = await import('../../site/preview-share.mjs');
  const doc = cloneDoc(STUDIO_TEMPLATES.starter.document);
  const button = findNode(doc.root, 'button_1');
  button.props.text = 'Customer label';
  button.props.enabled = false;
  doc.history = {key: 'do not share'};
  button.privateNotes = 'do not share';
  const snapshot = studioShareDocument(doc);
  assert.equal(findNode(snapshot.root, 'button_1').props.enabled, false);
  assert.doesNotMatch(JSON.stringify(snapshot), /Customer label|do not share/);
  assert.match(JSON.stringify(studioShareDocument(doc, true)), /Customer label/);
  assert.doesNotMatch(JSON.stringify(studioShareDocument(doc, true)), /do not share/);
  const raw = {selection: ['button_1', 'missing'], width: 620, theme: 'dark',
    camera: {rotateX: 24, rotateY: 35, zoom: 1.2, depth: 28, spread: true, focusChain: false}};
  const view = studioView(decodePreview(encodePreview(raw)), doc);
  assert.deepEqual(view, {...raw, selection: ['button_1']});
  const safe = studioView({width: -1234, selection: [{}], camera: {depth: 90, zoom: -1}}, doc);
  assert.deepEqual([safe.width, safe.selection, safe.camera.depth, safe.camera.zoom], [860, [], 26, 0.78]);
  assert.throws(() => decodePreview('v2.xyz'));
  assert.throws(() => decodePreview('v1.' + 'A'.repeat(64), 12));
  for (const {document} of Object.values(STUDIO_TEMPLATES)) {
    assert.ok(validateDocument(studioShareDocument(document)).ok);
    const shared = studioShareDocument(document, true);
    assert.deepEqual(decodeShareState(encodeShareState(shared)).document, shared);
  }
});

test('playground sharing only accepts current public properties and excludes password data', async () => {
  const {playgroundValues} = await import('../../site/preview-share.mjs');
  const schema = {properties: [
    {id: 'password', type: 'text'}, {id: 'text', type: 'text', maximumLength: 10},
    {id: 'width', type: 'number', maximum: 100}, {id: 'visible', type: 'boolean'},
    {id: 'style', type: 'enum', options: ['Accent']},
    {id: 'rows', type: 'table', maximumRows: 2, columns: [{type: 'number'}]},
  ]};
  const values = {unknown: true, password: 'abc', text: '用户', width: 32, visible: false, style: 'Accent', rows: [[2]]};
  const safe = {width: 32, visible: false, style: 'Accent'};
  assert.deepEqual(playgroundValues(schema, values, false), safe);
  assert.deepEqual(playgroundValues(schema, values, true), {...safe, text: '用户', rows: [[2]]});
  assert.deepEqual(playgroundValues(schema, {width: 999, style: 'Unknown', rows: [[{}]]}, true), {});
  assert.deepEqual(playgroundValues(schema, {password: 'abc', text: 'a'.repeat(11), rows: [[1],[2],[3]]}, true), {});
});

test('Qt layout audit distinguishes a stale scrollbar gutter from a scrollable artboard', () => {
  const root = {id: 'root', type: 'VBox'};
  const nodes = {root: {visible: true, x: 0, y: 0, w: 400, h: 1557}};
  const report = {canvasWidth: 400, viewportWidth: 393, contentHeight: 1557, viewportHeight: 1577};
  assert.equal(auditViewportIsSettling(report), true);
  assert.equal(auditViewportIsSettling({...report, viewportHeight: 560}), false);
  assert.equal(auditViewportIsSettling({...report, viewportWidth: 400}), false);
  assert.deepEqual(auditStudioLayout(root, nodes, 400), []);
  assert.deepEqual(auditStudioLayout(root, nodes, 393), [{kind: 'overflow', id: 'root'}]);
});

test('Width checks flag actual clipping, overflow and sibling collisions without changing the document', () => {
  const root = {id: 'root', type: 'VBox', children: [
    {id: 'left'}, {id: 'right'}, {id: 'collapsed'}, {id: 'hidden'}, {id: 'unmounted'},
  ]};
  const box = {visible: true, x: 0, y: 580, w: 400, h: 40};
  const nodes = {root: box, left: {...box, w: 200, textClipped: true},
    right: {...box, x: 190, w: 220}, collapsed: {...box, h: 0}, hidden: {...box, visible: false}};
  const before = JSON.stringify([root, nodes]);
  assert.deepEqual(auditStudioLayout(root, nodes, 400), [
    {kind: 'clip', id: 'left'}, {kind: 'overflow', id: 'right'}, {kind: 'overlap', id: 'right', other: 'left'},
  ]);
  assert.equal(JSON.stringify([root, nodes]), before);
  for (const type of ['SpatialView', 'StackView', 'ScrollView', 'FlipView'])
    assert.deepEqual(auditStudioLayout({...root, type}, nodes, 400), []);
  nodes.left.textClipped = false;
  nodes.right = {...box, x: 199, w: 202};
  assert.deepEqual(auditStudioLayout(root, nodes, 400), []);
  nodes.root = {...box, w: 460};
  nodes.right = {...box, x: 200, w: 260};
  assert.deepEqual(auditStudioLayout(root, nodes, 400), [{kind: 'overflow', id: 'right'}]);
});
