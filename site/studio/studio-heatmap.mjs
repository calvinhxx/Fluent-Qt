// The editor keeps the authored row strings. Only a missing property uses the starter matrix.
export const defaultHeatMapRows = Object.freeze(['12, 18, 24, 19', '20, 35, 42, 24', '15, 28, 33, 21']);
const decimal = /^[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?$/;

// The inspector, preview and export drawer often read the same edit. Keep one parse, including across document clones.
let lastLines;
let lastMatrix;
export function parseHeatMapRows(lines = defaultHeatMapRows) {
  if (!Array.isArray(lines)) return { issue: { key: 'matrix.number', row: 1, column: 1 } };
  if (lastLines && lines.length === lastLines.length && lines.every((line, i) => line === lastLines[i]))
    return lastMatrix;
  lastLines = lines.slice();
  lastMatrix = readMatrix(lines);
  return lastMatrix;
}

function readMatrix(lines) {
  const rows = [];
  let minimum = Infinity;
  let maximum = -Infinity;
  let columns = 0;
  for (let i = 0; i < lines.length; ++i) {
    const line = lines[i];
    if (typeof line !== 'string') return { issue: { key: 'matrix.number', row: i + 1, column: 1 } };
    if (!line.trim()) continue;
    const cells = line.split(',');
    if (rows.length && cells.length !== columns)
      return { issue: { key: 'matrix.width', row: i + 1, column: Math.min(cells.length, columns) + 1, expected: columns } };
    columns = cells.length;
    if ((rows.length + 1) * columns > 16777216) return { issue: { key: 'matrix.limit' } };
    const row = [];
    for (let j = 0; j < columns; ++j) {
      const token = cells[j].trim();
      if (/^nan$/i.test(token)) {
        row.push(null);
        continue;
      }
      const value = Number(token);
      if (!decimal.test(token) || !Number.isFinite(value) || (value === 0 && /[1-9]/.test(token.split(/e/i)[0])))
        return { issue: { key: 'matrix.number', row: i + 1, column: j + 1 } };
      row.push(value);
      if (value < minimum) minimum = value;
      if (value > maximum) maximum = value;
    }
    rows.push(row);
  }
  return { rows, columns, minimum, maximum };
}

export const matrixMessages = {
  'matrix.number': 'Row {row}, column {column} needs a finite decimal number or NaN.',
  'matrix.width': 'Row {row}, column {column} does not match the expected width of {expected}.',
  'matrix.limit': 'A heat map supports up to 16,777,216 cells.',
  'matrix.empty': 'No matrix data',
  'matrix.loading': 'Preparing heat map',
};

export function matrixIssueText(issue, translate = key => matrixMessages[key]) {
  return translate(issue.key).replace(/\{(\w+)\}/g, (_, field) => String(issue[field]));
}

const thermal = [[0, '#160c33'], [.2, '#4e126e'], [.42, '#9e2a63'], [.64, '#de5438'], [.84, '#f9a41a'], [1, '#fcf3b0']];
const viridis = [[0, '#440154'], [.25, '#3b528b'], [.5, '#21918c'], [.75, '#5ec962'], [1, '#fde725']];
const rgb = hex => [1, 3, 5].map(i => parseInt(hex.slice(i, i + 2), 16));
const mix = (a, b, t) => a.map((v, i) => Math.round(v * (1 - t) + b[i] * t));
const cssColor = channels => 'rgb(' + channels.join(',') + ')';

function palette(scale, theme, accent, layer, foreground) {
  if (scale === 'Accent') {
    const a = rgb(accent);
    const surface = rgb(layer);
    if (theme === 'high-contrast') return [[0, surface], [.55, a], [1, rgb(foreground)]];
    if (theme === 'dark') return [[0, mix(surface, a, .14)], [.38, mix(surface, a, .48)], [.72, a], [1, mix(a, [255, 255, 255], .65)]];
    return [[0, mix(surface, a, .1)], [.35, mix(surface, a, .38)], [.7, a], [1, mix(a, [5, 25, 51], .52)]];
  }
  const stops = scale === 'Viridis' ? viridis : scale === 'CoolWarm'
    ? [[0, '#2166ac'], [.25, '#67a9cf'], [.5, theme === 'dark' ? '#363d46' : '#eceff2'], [.75, '#ef8a62'], [1, '#b2182b']]
    : thermal;
  return stops.map(([t, color]) => [t, rgb(color)]);
}

function luminance(channels) {
  const linear = channels.map(v => v <= 10 ? v / 3294.6 : ((v / 255 + .055) / 1.055) ** 2.4);
  return .2126 * linear[0] + .7152 * linear[1] + .0722 * linear[2];
}

const darkTextLuminance = luminance([20, 20, 20]) + .05;
const lightTextLuminance = luminance([250, 250, 250]) + .05;

function tileText(color) {
  const light = luminance(color) + .05;
  const darkRatio = light / darkTextLuminance;
  const lightRatio = lightTextLuminance / light;
  if (Math.max(darkRatio, lightRatio) >= 4.5) return darkRatio >= lightRatio ? '#141414' : '#fafafa';
  return light / .05 >= 1.05 / light ? '#000000' : '#ffffff';
}

function colorIndex(value, lo, hi) {
  if (value <= lo) return 0;
  if (value >= hi) return 1023;
  const span = hi - lo;
  const t = Number.isFinite(span) ? (value - lo) / span : (value / 2 - lo / 2) / (hi / 2 - lo / 2);
  return Math.round(t * 1023);
}

function valueLabel(value) {
  if (value === 0) return '0';
  return value.toPrecision(5).replace(/(\.\d*?[1-9])0+(?=e|$)|\.0+(?=e|$)/, '$1');
}

export function renderHeatMapPreview(host, props, matrix, style, theme, translate) {
  const add = (parent, tag, className) => {
    const element = document.createElement(tag);
    element.className = className;
    parent.appendChild(element);
    return element;
  };
  host.classList.add('sch-chart');
  const title = props.title ?? 'Sensor temperatures';
  if (title) add(host, 'div', 'sch-chart-title').textContent = title;
  if (matrix.issue || props.loading || !matrix.rows.length) {
    const status = add(host, 'div', 'sch-heat-map-status');
    status.textContent = matrix.issue ? matrixIssueText(matrix.issue, translate) : translate(props.loading ? 'matrix.loading' : 'matrix.empty');
    return;
  }
  const { rows, columns } = matrix;
  let { minimum, maximum } = matrix;
  if (minimum === maximum) {
    const delta = Math.max(Math.abs(minimum) * .05, 1);
    if (Number.isFinite(minimum - delta)) minimum -= delta;
    if (Number.isFinite(maximum + delta)) maximum += delta;
  }
  const stops = palette(props.colorScale, theme, style.getPropertyValue('--accent').trim(),
    style.getPropertyValue('--surface-elevated').trim(), style.getPropertyValue('--text').trim());
  let stop = 1;
  const lut = Array.from({ length: 1024 }, (_, index) => {
    const t = index / 1023;
    while (t > stops[stop][0]) ++stop;
    const [from, a] = stops[stop - 1];
    const [to, b] = stops[stop];
    return mix(a, b, (t - from) / (to - from));
  });
  const body = add(host, 'div', 'sch-heat-map');
  const plot = add(body, 'div', 'sch-heat-map-plot');
  const canvas = add(plot, 'canvas', 'sch-heat-map-raster');
  canvas.width = Math.min(columns, 1024);
  canvas.height = Math.min(rows.length, 512);
  canvas.setAttribute('aria-label', title + ' (' + rows.length + ' × ' + columns + ')');
  const context = canvas.getContext('2d');
  const pixels = context.createImageData(canvas.width, canvas.height);
  const cartesian = props.coordinateMode === 'Cartesian';
  for (let y = 0; y < canvas.height; ++y) {
    const r = Math.floor((y + .5) * rows.length / canvas.height);
    const row = rows[cartesian ? rows.length - 1 - r : r];
    for (let x = 0; x < canvas.width; ++x) {
      const value = row[Math.floor((x + .5) * columns / canvas.width)];
      if (value === null) continue;
      const offset = (y * canvas.width + x) * 4;
      const color = lut[colorIndex(value, minimum, maximum)];
      pixels.data[offset] = color[0];
      pixels.data[offset + 1] = color[1];
      pixels.data[offset + 2] = color[2];
      pixels.data[offset + 3] = 255;
    }
  }
  context.putImageData(pixels, 0, 0);
  plot.style.setProperty('--heat-columns', columns);
  plot.style.setProperty('--heat-rows', rows.length);
  if (props.gridLinesVisible !== false && rows.length <= 30 && columns <= 60)
    plot.classList.add('sch-heat-map-grid');
  if (props.cellValuesVisible && rows.length * columns <= 64) {
    const labels = add(plot, 'div', 'sch-heat-map-values');
    for (let y = 0; y < rows.length; ++y) {
      for (const value of rows[cartesian ? rows.length - 1 - y : y]) {
        const label = add(labels, 'span', 'sch-heat-map-value');
        if (value !== null) {
          label.textContent = valueLabel(value);
          label.style.color = tileText(lut[colorIndex(value, minimum, maximum)]);
        }
      }
    }
  }
  if (props.colorBarVisible !== false) {
    const bar = add(body, 'div', 'sch-heat-map-bar');
    bar.style.backgroundImage = 'linear-gradient(to top, ' + stops.map(([t, c]) => cssColor(c) + ' ' + t * 100 + '%').join(', ') + ')';
  }
}
