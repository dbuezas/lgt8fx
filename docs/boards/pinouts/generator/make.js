// Pinout diagram generator: bun make.js [board-id ...] [--debug]
// Builds an HTML page per board (photo + label rows + leader lines + legend),
// renders it to PNG with headless Chrome and reduces it to a 256-color PNG.
const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');
const { CHIPS, pcint } = require('./pinfuncs.js');
const BOARDS = require('./boards.js');
const { quantizePng } = require('./pngq.js');

const CHROME = process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
const HERE = __dirname;
const PHOTOS = path.resolve(HERE, '../..'); // docs/boards
const ROW = 30; // label row pitch (px)

const COLORS = { // [background, text]
  name: ['#a9cdf2', '#000'], num: ['#f1b5f1', '#000'], port: ['#ffd966', '#000'],
  pcint: ['#e6fa7d', '#000'], tim: ['#f4b183', '#000'], int: ['#f8cbad', '#000'],
  ser: ['#8f5cf7', '#fff'], spi: ['#11a64a', '#fff'], i2c: ['#d4d4d4', '#000'],
  ana: ['#1c6cf2', '#fff'], sys: ['#83d9cc', '#000'], pwr: ['#ee1111', '#fff'],
  gnd: ['#000', '#fff'], hc: ['#ee1111', '#fff'], led: ['#ee1111', '#fff'],
};
const LEGEND = [
  ['name', 'Pin name'], ['pcint', 'Pin change int.'], ['ser', 'Serial func.'], ['int', 'Interrupt pin'],
  ['num', 'Arduino pin no.'], ['tim', 'Timer / PWM'], ['spi', 'SPI func.'], ['i2c', 'I2C func.'],
  ['port', 'Port / pin'], ['pwr', 'Power func.'], ['ana', 'Analog func.'], ['sys', 'Reset / SWD / XTAL'],
];

const LEGEND3 = [0, 4, 8, 1, 5, 9, 2, 6, 10, 3, 7, 11].map(i => LEGEND[i]);

// Size of a PNG photo, from its IHDR chunk.
function pngSize(file) {
  const d = fs.readFileSync(file);
  return [d.readUInt32BE(16), d.readUInt32BE(20)];
}

// Photo transform: crop [x,y,w,h] (default: whole photo), rotation (0, 90, -90, 180), scale, placed at pos.
function makeTransform(b) {
  b.photoSize = b.photoSize || pngSize(path.join(PHOTOS, b.photo));
  b.crop = b.crop || [0, 0, ...b.photoSize];
  const [cx, cy, cw, ch] = b.crop, s = b.scale, r = ((b.rotate || 0) + 360) % 360;
  const rot = ([x, y]) => r === 0 ? [x, y] : r === 90 ? [-y, x] : r === 180 ? [-x, -y] : [y, -x];
  const corners = [[cx, cy], [cx + cw, cy], [cx, cy + ch], [cx + cw, cy + ch]].map(p => rot(p).map(v => v * s));
  const minX = Math.min(...corners.map(c => c[0])), minY = Math.min(...corners.map(c => c[1]));
  const tx = b.pos[0] - minX, ty = b.pos[1] - minY;
  const map = (p) => { const q = rot(p); return [q[0] * s + tx, q[1] * s + ty]; };
  const m = { 0: [1, 0, 0, 1], 90: [0, 1, -1, 0], 180: [-1, 0, 0, -1], 270: [0, -1, 1, 0] }[r].map(v => v * s);
  return { map, matrix: `matrix(${m.join(' ')} ${tx} ${ty})` };
}

// "label:spec[+LED]" -> pin description. spec: port (PD3), AC0P, pwr, gnd, nc.
function parsePin(str, chip) {
  let [label, spec] = str.split(':');
  const flags = [];
  if (spec.includes('+')) { const parts = spec.split('+'); spec = parts.shift(); flags.push(...parts); }
  const pin = { label, spec, flags };
  if (spec === 'pwr' || spec === 'gnd' || spec === 'nc') return pin;
  const funcs = chip.funcs[spec];
  if (!funcs) throw new Error(`no functions for ${spec} on ${chip.name}`);
  pin.port = /^P[B-F][0-7]$/.test(spec) ? spec : null;
  pin.num = pin.port ? chip.num[spec] : undefined;
  pin.funcs = funcs;
  return pin;
}

function boxes(pin, chip) {
  const out = [];
  if (pin.spec === 'pwr') return [['pwr', pin.label], ...(pin.extra || [])];
  if (pin.spec === 'gnd') return [['gnd', pin.label]];
  if (pin.spec === 'nc') return [['name', pin.label]];
  const pwm = pin.num !== undefined && chip.pwm.includes(pin.num) && !pin.label.includes('~');
  out.push(['name', pin.label + (pwm ? '~' : ''), 'c-name']);
  if (pin.num !== undefined) out.push(['num', String(pin.num), 'c-num']);
  if (pin.port) out.push(['port', pin.port, 'c-port']);
  if (pin.port) out.push(['pcint', pcint(pin.port), 'c-pcint']);
  // Skip a function the pin name already shows (RST, SWD, ACOP = AC0P, RESET = RST).
  const norm = t => ({ RESET: 'RST' }[t.toUpperCase()] || t.toUpperCase()).replace(/~/g, '').replace(/0/g, 'O');
  const label = norm(pin.label);
  for (const f of pin.funcs) {
    if (norm(f[1]) === label) continue;
    out.push(f);
  }
  if (pin.flags.includes('LED')) out.push(['led', 'LED']);
  return out;
}

// Spread row positions so they are at least ROW apart, keeping their mean.
function spread(ys, pitch = ROW, minY = -1e9, maxY = 1e9) {
  const idx = ys.map((y, i) => i).sort((a, b) => ys[a] - ys[b]);
  const s = idx.map(i => ys[i]);
  for (let i = 1; i < s.length; i++) s[i] = Math.max(s[i], s[i - 1] + pitch);
  let shift = (ys.reduce((a, b) => a + b, 0) - s.reduce((a, b) => a + b, 0)) / s.length;
  shift = Math.min(Math.max(shift, minY - s[0]), maxY - s[s.length - 1]);
  const out = [];
  idx.forEach((i, k) => { out[i] = s[k] + shift; });
  return out;
}

function layout(b) {
  const chip = CHIPS[b.chip];
  const T = makeTransform(b);
  const rows = []; // {side, y, boxes, leader:[points]}
  const grids = []; // callouts for inner headers
  for (const g of b.groups) {
    if (g.mode === 'grid') { grids.push(gridCallout(g, T, chip)); continue; }
    const names = g.pins;
    let pos = g.at ? g.at : names.map((_, i) => {
      const t = names.length === 1 ? 0 : i / (names.length - 1);
      return [g.from[0] + (g.to[0] - g.from[0]) * t, g.from[1] + (g.to[1] - g.from[1]) * t];
    });
    const pts = pos.map(T.map);
    const pins = names.map(n => parsePin(n, chip));
    if (g.extra) g.extra.forEach((e, i) => { if (e) pins[i].extra = e; });
    const dir = g.side === 'L' ? -1 : 1;
    // col 'auto': label column just beside the outermost pin (for stacked rows above/below the board).
    const col = g.col === 'auto' ? (g.side === 'L' ? Math.min(...pts.map(p => p[0])) - 28 : Math.max(...pts.map(p => p[0])) + 28)
      : g.col !== undefined ? g.col : g.side === 'L' ? b.colL : b.colR;
    let ys;
    if (g.mode === 'v') {
      // Stacked rows above/below the board; the pin nearest the label side gets the nearest row.
      const order = pts.map((p, i) => i).sort((a, c) => dir * (pts[c][0] - pts[a][0]));
      ys = [];
      order.forEach((i, k) => { ys[i] = g.y0 + (g.edge === 'top' ? -1 : 1) * k * (g.step || ROW); });
    } else {
      ys = g.ys || spread(pts.map(p => p[1] + (g.dy || 0)), g.step || ROW, g.minY, g.maxY);
    }
    pins.forEach((pin, i) => {
      if (g.skip && g.skip.includes(i)) return;
      const [px, py] = pts[i], ry = ys[i];
      let leader;
      if (g.mode === 'v') leader = [[px, py], [px, ry], [col, ry]];
      else {
        const ex = g.edgeX !== undefined ? g.edgeX : px + dir * 12;
        const ex2 = ex + dir * (g.fan || 24);
        leader = Math.abs(ry - py) < 1 ? [[px, py], [col, ry]] : [[px, py], [ex, py], [ex2, ry], [col, ry]];
      }
      rows.push({ side: g.side, col, y: ry, boxes: boxes(pin, chip), leader, dot: [px, py] });
    });
  }
  checkOverlap(b, T, rows, grids);
  return { T, rows, chip, grids };
}

// An inner header (pins in the middle of the board, e.g. a UART, I2C or ICSP block) as a small
// table beside the board: the pins in the same rows and columns as on the board (g.at, row by row,
// g.cols per row), one leader from the block to the table, a dot in every hole. g.box: the table's
// top-left corner on the page; g.mark: index of the pin marked as pin 1 (drawn with a triangle).
const CELL_W = 76, CELL_H = 24, GAP = 4, TITLE_H = 22;
function gridCallout(g, T, chip) {
  if (g.at.length !== g.pins.length || g.pins.length % g.cols) throw new Error(`grid "${g.title}": ${g.at.length} positions, ${g.pins.length} pins, ${g.cols} columns`);
  if (g.mark !== undefined && !(g.mark >= 0 && g.mark < g.pins.length)) throw new Error(`grid "${g.title}": mark ${g.mark} is not a pin`);
  const pts = g.at.map(T.map), rowsN = g.pins.length / g.cols;
  const cells = g.pins.map((n, i) => {
    const pin = parsePin(n, chip), cat = pin.spec === 'pwr' ? 'pwr' : pin.spec === 'gnd' ? 'gnd' : 'name';
    return { text: pin.label, cat, mark: g.mark === i };
  });
  const w = g.cols * CELL_W + (g.cols - 1) * GAP + 16 + 3, h = TITLE_H + rowsN * CELL_H + (rowsN - 1) * GAP + 12 + 3; // + borders
  const [bx, by] = g.box;
  // leader: from the block's edge facing the table to the table's nearest edge (both at mid height/width)
  const xs = pts.map(p => p[0]), ys = pts.map(p => p[1]);
  const c = [(Math.min(...xs) + Math.max(...xs)) / 2, (Math.min(...ys) + Math.max(...ys)) / 2];
  const pad = 10, near = (v, a, b) => Math.min(Math.max(v, a), b);
  const t = [near(c[0], bx, bx + w), near(c[1], by, by + h)];
  const s = [near(t[0], Math.min(...xs) - pad, Math.max(...xs) + pad), near(t[1], Math.min(...ys) - pad, Math.max(...ys) + pad)];
  const frame = [[Math.min(...xs) - pad, Math.min(...ys) - pad], [Math.max(...xs) + pad, Math.max(...ys) + pad]];
  return { title: g.title, cols: g.cols, cells, box: [bx, by, w, h], leader: [s, t], frame, dots: pts };
}

// Labels and the legend must stay off the photo: fail instead of drawing over the board.
function checkOverlap(b, T, rows, grids = []) {
  const [cx, cy, cw, ch] = b.crop;
  const pc = [[cx, cy], [cx + cw, cy], [cx, cy + ch], [cx + cw, cy + ch]].map(T.map);
  const x0 = Math.min(...pc.map(p => p[0])), x1 = Math.max(...pc.map(p => p[0]));
  const y0 = Math.min(...pc.map(p => p[1])), y1 = Math.max(...pc.map(p => p[1]));
  const bad = [];
  for (const r of rows) {
    if (r.y + 12 < y0 || r.y - 12 > y1) continue; // row above or below the photo
    if (r.side === 'L' ? r.col > x0 : r.col < x1) bad.push(`label row at y=${r.y.toFixed(0)} (col ${r.col.toFixed(0)})`);
  }
  const [lx, ly] = b.legend, lw = b.legendW || 600, lh = legendHeight(b, lw);
  if (lx < x1 && lx + lw > x0 && ly < y1 && ly + lh > y0) bad.push('legend');
  // callouts: not on the photo, the page edge, a label row (width estimated from its boxes), the legend or each other
  const hit = (a, c, m = 4) => a[0] < c[0] + c[2] + m && a[0] + a[2] + m > c[0] && a[1] < c[1] + c[3] + m && a[1] + a[3] + m > c[1];
  grids.forEach((gr, i) => {
    const r = gr.box, name = `callout "${gr.title}"`;
    if (hit(r, [x0, y0, x1 - x0, y1 - y0], 0)) bad.push(name);
    if (r[0] < 0 || r[1] < 0 || r[0] + r[2] > b.W || r[1] + r[3] > b.H) bad.push(`${name} outside the page`);
    for (const row of rows) {
      const rw = row.boxes.length * 76;
      if (hit(r, [row.side === 'L' ? row.col - rw : row.col, row.y - 12, rw, 24])) bad.push(`${name} on the label row at y=${row.y.toFixed(0)}`);
    }
    if (hit(r, [lx, ly, lw, lh])) bad.push(`${name} on the legend`);
    grids.slice(i + 1).forEach(o => { if (hit(r, o.box)) bad.push(`${name} on callout "${o.title}"`); });
  });
  if (bad.length) throw new Error(`${b.id}: on the photo (x ${x0.toFixed(0)}-${x1.toFixed(0)}, y ${y0.toFixed(0)}-${y1.toFixed(0)}): ${bad.join(', ')}`);
}

// Legend box height in px, estimated from its CSS below (a bit generous): borders and padding, title,
// subtitle, the color grid, the PWM line, the notes (wrapped at about 7.5 px per character) and the credit.
function legendHeight(b, lw) {
  const rows = Math.ceil(LEGEND.length / (b.legendCols || 4));
  const lines = n => Math.ceil(n.length * 7.5 / (lw - 24));
  const notes = (b.notes || []).reduce((h, n) => h + 7 + 19 * lines(n), 0);
  return 20 + 26 + 27 + rows * 28 + 2 * 26 + notes + 21;
}

const esc = s => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;');

function html(b, debug) {
  const { T, rows, chip, grids } = layout(b);
  const photo = 'file://' + encodeURI(path.join(PHOTOS, b.photo));
  const [cx, cy, cw, ch] = b.crop;
  const lines = rows.map(r => `<polyline points="${r.leader.map(p => p.map(v => v.toFixed(1)).join(',')).join(' ')}"/>`).join('');
  const dot = p => `<circle cx="${p[0].toFixed(1)}" cy="${p[1].toFixed(1)}" r="${debug ? 4 : 2.6}"/>`;
  const dots = rows.map(r => dot(r.dot)).join('') + grids.map(gr => gr.dots.map(dot).join('')).join('');
  const gridLines = grids.map(gr => {
    const [[ax, ay], [cx2, cy2]] = gr.frame;
    return `<rect class="frame" x="${ax.toFixed(1)}" y="${ay.toFixed(1)}" width="${(cx2 - ax).toFixed(1)}" height="${(cy2 - ay).toFixed(1)}" rx="4"/>`
      + `<polyline points="${gr.leader.map(p => p.map(v => v.toFixed(1)).join(',')).join(' ')}"/>`;
  }).join('');
  const gridHtml = grids.map(gr => {
    const [gx, gy] = gr.box;
    const cells = gr.cells.map(c => `<span class="b gc" style="background:${COLORS[c.cat][0]};color:${COLORS[c.cat][1]}">${c.mark ? '&#9656;' : ''}${esc(c.text)}</span>`).join('');
    return `<div class="grid" style="left:${gx}px;top:${gy}px"><div class="gt">${esc(gr.title)}</div><div class="gg" style="grid-template-columns:repeat(${gr.cols},${CELL_W}px)">${cells}</div></div>`;
  }).join('\n');
  const rowHtml = rows.map(r => {
    const style = r.side === 'L' ? `right:${b.W - r.col}px;flex-direction:row-reverse` : `left:${r.col}px`;
    const bx = r.boxes.map(([cat, text, cls]) => `<span class="b ${cls || ''}" style="background:${COLORS[cat][0]};color:${COLORS[cat][1]}">${esc(text)}</span>`).join('');
    return `<div class="row" style="top:${(r.y - 12).toFixed(1)}px;${style}">${bx}</div>`;
  }).join('\n');
  const L = b.legend;
  const legend = `<div class="legend" style="left:${L[0]}px;top:${L[1]}px;${b.legendW ? `width:${b.legendW}px` : ''}">
<div class="lt">${esc(b.title)}</div><div class="ls">${esc(chip.name)} &middot; Arduino numbering of the &quot;${esc(b.variant)}&quot; variant</div>
<div class="lg" style="grid-template-columns:repeat(${b.legendCols || 4},auto)">${(b.legendCols === 3 ? LEGEND3 : LEGEND).map(([c, t]) => `<span class="b" style="background:${COLORS[c][0]};color:${COLORS[c][1]}">${t}</span>`).join('')}</div>
<div class="ln">${b.chip === 'D32' ? '' : `<span class="b" style="background:${COLORS.hc[0]};color:#fff">80mA</span> high-current output &nbsp; `}~ PWM pin &nbsp; * alternative (remapped) function</div>
${b.notes ? b.notes.map(n => `<div class="ln">${esc(n)}</div>`).join('') : ''}
<div class="credit">Made with the generator in docs/boards/pinouts, based on wollewald's pinouts</div></div>`;
  return `<!DOCTYPE html><html><head><meta charset="utf-8"><style>
html,body{margin:0;background:#fff;}
#c{position:relative;width:${b.W}px;height:${b.H}px;overflow:hidden;font-family:Arial,Helvetica,sans-serif;}
svg{position:absolute;left:0;top:0;}
polyline{fill:none;stroke:#555;stroke-width:1.6;}
circle{fill:${debug ? '#0f0' : '#555'};stroke:${debug ? '#000' : 'none'};}
.row{position:absolute;display:flex;gap:4px;height:24px;white-space:nowrap;}
.b{display:inline-block;box-sizing:border-box;height:24px;line-height:22px;font-size:16px;padding:0 6px;min-width:40px;text-align:center;border:1px solid #444;border-radius:5px;}
.c-name{min-width:58px}.c-num{min-width:30px;padding:0 3px}.c-port{min-width:44px}.c-pcint{min-width:78px}
.legend{position:absolute;border:2px solid #888;background:#fff;padding:8px 12px;}
.lt{font-size:20px;font-weight:bold;}.ls{font-size:14px;color:#444;margin:2px 0 8px;}
.lg{display:grid;grid-template-columns:repeat(4,auto);gap:6px 8px;}
.lg .b{font-size:14px;line-height:20px;height:22px;}
.ln{font-size:14px;margin-top:7px;}.ln .b{font-size:14px;line-height:20px;height:22px;min-width:0;}
.credit{font-size:12px;color:#777;margin-top:6px;}
.grid{position:absolute;border:1.6px solid #555;border-radius:6px;background:#fff;padding:4px 8px 8px;}
.gt{font-size:14px;font-weight:bold;height:${TITLE_H - 4}px;line-height:${TITLE_H - 4}px;}
.gg{display:grid;gap:${GAP}px;}.gc{min-width:0;padding:0 2px;font-size:15px;white-space:nowrap;}
rect.frame{fill:none;stroke:#555;stroke-width:1.6;stroke-dasharray:4 3;}
</style></head><body><div id="c">
<svg width="${b.W}" height="${b.H}"><defs><clipPath id="clip"><rect x="${cx}" y="${cy}" width="${cw}" height="${ch}"/></clipPath></defs>
<g transform="${T.matrix}"><image href="${photo}" x="0" y="0" width="${b.photoSize[0]}" height="${b.photoSize[1]}" clip-path="url(#clip)"/></g>
${lines}${gridLines}${dots}</svg>
${rowHtml}
${gridHtml}
${legend}
</div></body></html>`;
}

function render(b, debug) {
  const work = process.env.WORK || fs.mkdtempSync(path.join(require('os').tmpdir(), 'pinout-'));
  fs.mkdirSync(work, { recursive: true });
  try { return renderIn(b, debug, work); } finally { if (!process.env.WORK && !debug) fs.rmSync(work, { recursive: true, force: true }); }
}

function renderIn(b, debug, work) {
  const htmlFile = path.join(work, b.id + '.html');
  fs.writeFileSync(htmlFile, html(b, debug));
  const shot = path.join(work, b.id + (debug ? '.debug' : '') + '.png');
  execFileSync(CHROME, ['--headless=new', '--disable-gpu', '--hide-scrollbars', '--allow-file-access-from-files',
    `--window-size=${b.W},${b.H}`, `--screenshot=${shot}`, 'file://' + encodeURI(htmlFile)], { stdio: 'ignore' });
  if (debug) return console.log(shot);
  const out = path.join(PHOTOS, b.out);
  fs.writeFileSync(out, quantizePng(fs.readFileSync(shot)));
  console.log(out, fs.statSync(out).size, 'bytes');
}

const args = process.argv.slice(2);
const debug = args.includes('--debug');
const ids = args.filter(a => !a.startsWith('--'));
const unknown = ids.filter(id => !BOARDS.some(b => b.id === id));
if (unknown.length) throw new Error(`unknown board id: ${unknown.join(', ')} (known: ${BOARDS.map(b => b.id).join(', ')})`);
for (const b of BOARDS) if (!ids.length || ids.includes(b.id)) render(b, debug);
