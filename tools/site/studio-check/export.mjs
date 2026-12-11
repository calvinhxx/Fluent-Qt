import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { STUDIO_TEMPLATES, generateCpp, generatePython, generateDesignerUi, updateMultipleNodesProps } from '../../../site/studio/studio-core.mjs';

const directory = process.argv[2];
mkdirSync(directory, { recursive: true });
const roots = {};

function exportPage(id, document) {
  for (const [ext, generate] of Object.entries({ cpp: generateCpp, py: generatePython, ui: generateDesignerUi })) {
    writeFileSync(join(directory, `${id}.${ext}`), generate(document) + '\n');
  }
  roots[id] = document.root;
}

for (const [id, { document }] of Object.entries(STUDIO_TEMPLATES)) exportPage(id, document);

// The C++ exporter places a stretch alongside the row's two direct widgets.
exportPage('aligned-row', {
  root: {
    id: 'root', type: 'HBox', props: { align: 'Center' },
    children: [
      { id: 'caption', type: 'Label', props: { text: 'Name' } },
      { id: 'actions', type: 'VBox', children: [{ id: 'apply', type: 'Button', props: { text: 'Apply' } }] },
    ],
  },
});
// A plain child is valid in Studio; native Accordion owns Expander sections.
exportPage('accordion-pickers', {
  root: { id: 'root', type: 'VBox', children: [
    { id: 'sections', type: 'Accordion', children: [
      { id: 'caption', type: 'Label', props: { text: 'Release Notes' } },
      { id: 'caption_section', type: 'Expander', props: { headerText: 'Details', expanded: true },
        children: [{ id: 'details', type: 'Label', props: { text: 'Version' } }] },
    ] },
    { id: 'empty_date', type: 'DatePicker' }, { id: 'empty_time', type: 'TimePicker' },
    { id: 'chosen_date', type: 'DatePicker', props: { date: '2031-03-14' } },
    { id: 'chosen_time', type: 'TimePicker', props: { time: '16:12' } },
  ] },
});
exportPage('zoned-range', {
  root: { id: 'root', type: 'VBox', children: [
    { id: 'range', type: 'DateTimeRangePicker', props: {
      startDateTime: '2031-03-14T22:10:00+05:30', endDateTime: '2031-03-15T10:20:00Z',
    } },
  ] },
});
exportPage('prompt-input', {
  root: { id: 'root', type: 'VBox', children: [
    { id: 'custom', type: 'PromptComposer', props: {
      attachments: ['plan.md | MD | Draft <&>', ' | ignored', 'settings.py | Code'],
      modeOptions: [' Local ', 'Review', 'Local'], submitBehavior: 'CtrlEnterSubmits',
    } },
    { id: 'empty', type: 'PromptComposer', props: { attachments: [], modeOptions: [] } },
    { id: 'defaults', type: 'PromptComposer', props: {} },
  ] },
});
exportPage('markdown-steps', {
  root: { id: 'root', type: 'VBox', children: [
    { id: 'notes', type: 'MarkdownView', props: { markdown: '## Release notes\n\nReady.' } },
    { id: 'progress', type: 'ThoughtChain', props: { title: 'Progress', compact: true,
      items: ['Read | Done | 120 | Input', 'Check | Active | 250 | Test'] } },
    { id: 'empty', type: 'ThoughtChain', props: { title: 'Empty', items: [] } },
  ] },
});
exportPage('diff-line-endings', {
  root: { id: 'root', type: 'VBox', children: [
    { id: 'diff', type: 'DiffView', props: {
      originalText: '\ralpha\r\nbeta\rgamma\n', modifiedText: 'alpha\r\n雪<&>\r\rgamma\r', viewMode: 'Unified',
    } },
  ] },
});
exportPage('flex-wrap', {
  root: { id: 'root', type: 'FlexLayout',
    props: { direction: 'RowReverse', wrap: 'Wrap', justifyContent: 'SpaceBetween', alignItems: 'Center',
      rowGap: 13, columnGap: 17, padding: 12, minHeight: 140 },
    children: [
      { id: 'first', type: 'Button', props: { text: 'First document action' } },
      { id: 'second', type: 'Button', props: { text: 'Second document action' } },
    ],
  },
});
exportPage('heat-map', {
  root: { id: 'root', type: 'VBox', children: [
    { id: 'heat', type: 'HeatMapChart', props: {
      coordinateMode: 'Cartesian',
      colorScale: 'Viridis',
      cellValuesVisible: true,
      colorBarVisible: false,
      matrixRows: ['12, 18, 24', '20, NaN, 42'],
    } },
  ] },
});
exportPage('heat-map-export-edges', {
  root: { id: 'root', type: 'VBox', children: [
    { id: 'heatModel', type: 'VBox', children: [
      { id: 'heat_model', type: 'VBox', children: [
        { id: 'heat', type: 'HeatMapChart', props: { matrixRows: ['1e20,-1e20,5e-309,2147483648,-2147483649'] } },
      ] },
    ] },
  ] },
});
const checks = updateMultipleNodesProps({ root: { id: 'root', type: 'VBox', children: [
  { id: 'alpha', type: 'CheckBox', props: { text: 'Alpha', checked: false, checkState: 'Unchecked' } },
  { id: 'beta', type: 'CheckBox', props: { text: 'Beta', checked: false } },
  { id: 'mixed', type: 'CheckBox', props: { text: 'Mixed', tristate: true, checkState: 'PartiallyChecked' } },
] } }, ['alpha', 'beta'], { checked: true });
if (!checks.ok) throw new Error(checks.error);
exportPage('batch-checks', checks.document);
writeFileSync(join(directory, 'templates.json'), JSON.stringify(roots));
