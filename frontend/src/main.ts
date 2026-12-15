import "./style.css";
import { api } from "./api";
import type { CellRef, CodeAnalysisResponse, DesignState, GridName, GridState, HardwareOp, MemorySegment, MlirExample, MlirResponse, Swimlane } from "./types";

type Tool = "select" | "place" | "mte2" | "mte3" | "add" | "muls";
type Tab = "ops" | "log" | "code" | "analysis" | "mlir";
type LogLine = { time: string; text: string; error?: boolean };

const app = document.querySelector<HTMLDivElement>("#app")!;
let state: DesignState | null = null;
let tool: Tool = "select";
let pendingTile = "";
let pending: CellRef[] = [];
let selected: CellRef | null = null;
let scalar = 2;
let tab: Tab = "ops";
let code = "";
let logs: LogLine[] = [];
let mlirExamples: MlirExample[] = [];
let mlirExample = "vector_add";
let mlirN = 130000;
let mlirResult: MlirResponse | null = null;
let mlirBusy = false;
let analysisCode = "";
let analysisN = 131072;
let analysisBusy = false;
let analysisResult: CodeAnalysisResponse | null = null;
let bottomHeight = 210;
let swimZoom = 1.0;
let designPath = "C:\\Users\\aQy\\Desktop\\hardware-studio.json";
let tileFormName = "A";
let tileFormDtype = "float";
let tileFormElements = 1048576;
let tileFormN = 1;
let tileFormC = 1;
let tileFormH = 1;
let tileFormW = 1;
function tileShapeString(): string { return `${tileFormN},${tileFormC},${tileFormH},${tileFormW}`; }
let tileFormLayout = "ND";
let editingTileName = "";

const now = () => new Date().toLocaleTimeString("zh-CN", { hour12: false });
function log(text: string, error = false): void {
  logs.push({ time: now(), text, error });
}
function esc(value: string): string {
  return value.replace(/[&<>"']/g, (ch) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[ch] ?? ch));
}
function cellLabel(cell: CellRef | undefined): string {
  if (!cell) return "-";
  return `${cell.grid}[${cell.row},${cell.col}]`;
}
function address(grid: GridState, row: number, col: number): string {
  return "0x" + ((row * grid.cols + col) * grid.cellBytes).toString(16).toUpperCase().padStart(4, "0");
}
function cellTile(gridName: GridName, row: number, col: number): string {
  if (!state) return "";
  return state[gridName.toLowerCase() as "hbm" | "ub"].tiles[row]?.[col] ?? "";
}
function tileHue(tile: string): number {
  let hash = 0;
  for (const ch of tile) hash = (hash * 31 + ch.charCodeAt(0)) << 0;
  return Math.abs(hash) % 360;
}
function cellClass(gridName: GridName, row: number, col: number): string {
  const tile = cellTile(gridName, row, col);
  return tile ? "memory-cell occupied" : "memory-cell";
}
function cellStyle(gridName: GridName, row: number, col: number): string {
  const tile = cellTile(gridName, row, col);
  if (!tile) return "";
  const hue = tileHue(tile);
  return `--cell-hue:${hue};`;
}
function toolLabel(): string {
  switch (tool) {
    case "select": return "选择";
    case "place": return `放置 ${pendingTile}`;
    case "mte2": return "MTE2 · HBM → UB";
    case "mte3": return "MTE3 · UB → HBM";
    case "add": return "Vector Add";
    case "muls": return "Muls";
  }
}
function parseShape(shape?: string): number[] {
  return (shape ?? "1,1,1,1").split(",").map((part) => Number(part.trim())).filter((n) => Number.isFinite(n) && n > 0);
}

function shapeProduct(shape: string): number {
  const dims = parseShape(shape);
  return dims.length ? dims.reduce((acc, n) => acc * n, 1) : 1;
}

function blockLabelAt(grid: GridState, row: number, col: number, tile: string): string {
  const block = state?.dataBlocks.find((item) => item.name === tile);
  if (!block) return esc(tile);
  const shape = parseShape(block.shape);
  if (!shape.length) return esc(tile);
  let startCol = col;
  while (startCol > 0 && grid.tiles[row]?.[startCol - 1] === tile) startCol -= 1;
  const cellIndex = Math.max(0, col - startCol);
  const dtypeBytes = block.dtype === "float" ? 4 : block.dtype === "half" ? 2 : block.dtype === "bf16" ? 2 : 1;
  const elemIndex = Math.floor((cellIndex * grid.cellBytes) / dtypeBytes);
  const coords: number[] = new Array(shape.length).fill(0);
  const layout = (block.layout ?? "ND").toUpperCase();
  let rem = elemIndex;
  if (shape.length === 4 && layout === "NHWC") {
    const order = [0, 2, 3, 1];
    for (let k = order.length - 1; k >= 0; --k) {
      const dimIndex = order[k];
      const dim = Math.max(1, shape[dimIndex]);
      coords[dimIndex] = rem % dim;
      rem = Math.floor(rem / dim);
    }
  } else if (shape.length === 4 && layout === "5HD") {
    const [N, C, H, W] = shape;
    const c0Size = 16;
    const c1Count = Math.max(1, Math.ceil(C / c0Size));
    const c0 = rem % c0Size; rem = Math.floor(rem / c0Size);
    const w = rem % W; rem = Math.floor(rem / W);
    const h = rem % H; rem = Math.floor(rem / H);
    const c1 = rem % c1Count; rem = Math.floor(rem / c1Count);
    const n = rem % N;
    coords[0] = n;
    coords[1] = Math.min(C - 1, c1 * c0Size + c0);
    coords[2] = h;
    coords[3] = w;
  } else if (shape.length === 4 && layout === "FRACTAL_Z") {
    const [N, C, H, W] = shape;
    const hBlocks = Math.max(1, Math.ceil(H / 16));
    const wBlocks = Math.max(1, Math.ceil(W / 16));
    const h0 = rem % 16; rem = Math.floor(rem / 16);
    const w0 = rem % 16; rem = Math.floor(rem / 16);
    const w1 = rem % wBlocks; rem = Math.floor(rem / wBlocks);
    const h1 = rem % hBlocks; rem = Math.floor(rem / hBlocks);
    const c = rem % C; rem = Math.floor(rem / C);
    const n = rem % N;
    coords[0] = n;
    coords[1] = c;
    coords[2] = Math.min(H - 1, h1 * 16 + h0);
    coords[3] = Math.min(W - 1, w1 * 16 + w0);
  } else {
    for (let i = shape.length - 1; i >= 0; --i) {
      const dim = Math.max(1, shape[i]);
      coords[i] = rem % dim;
      rem = Math.floor(rem / dim);
    }
  }
  return `${esc(tile)}[${coords.map((n) => n + 1).join(",")}]`;
}

const CELL_WIDTH = 64;
const WINDOW_CELLS = 80;
const memoryScroll: Record<GridName, number> = { HBM: 0, UB: 0 };

function renderCellHtml(gridName: GridName, grid: GridState, r: number, c: number): string {
  const tile = cellTile(gridName, r, c);
  const isSelected = selected?.grid === gridName && selected.row === r && selected.col === c;
  const segments: MemorySegment[] = grid.segments?.[c] ?? [];
  let inner = "";
  if (segments.length) {
    const parts: string[] = [];
    let used = 0;
    for (const seg of segments) {
      const pct = (seg.length / grid.cellBytes) * 100;
      used += seg.length;
      parts.push(`<span class="cell-seg" style="width:${pct.toFixed(2)}%">${blockLabelAt(grid, r, c, seg.name)}</span>`);
    }
    const restPct = ((grid.cellBytes - used) / grid.cellBytes) * 100;
    if (restPct > 0.1) parts.push(`<span class="cell-seg empty-seg" style="width:${restPct.toFixed(2)}%"></span>`);
    inner = `<span class="cell-segments">${parts.join("")}</span>`;
  } else {
    inner = `<span class="tile">${tile ? blockLabelAt(grid, r, c, tile) : ""}</span>`;
  }
  return `<div class="${cellClass(gridName, r, c)} ${isSelected ? "selected" : ""}" style="${cellStyle(gridName, r, c)}" data-cell="${gridName}:${r}:${c}">
    <span class="address">${address(grid, r, c)}</span>
    ${inner}
  </div>`;
}

function renderCellsHtml(gridName: GridName, grid: GridState, r: number, start: number, end: number): string {
  let out = "";
  for (let c = start; c < end; ++c) out += renderCellHtml(gridName, grid, r, c);
  return out;
}

function renderMemoryWindow(gridName: GridName): void {
  if (!state) return;
  const scroll = document.querySelector<HTMLElement>(`.memory-scroll[data-grid="${gridName}"]`);
  const win = scroll?.querySelector<HTMLElement>(".memory-window");
  const grid = gridName === "HBM" ? state.hbm : state.ub;
  if (!scroll || !win || !grid || grid.rows !== 1) return;
  const start = Math.max(0, Math.floor(scroll.scrollLeft / CELL_WIDTH) - 2);
  const end = Math.min(grid.cols, start + WINDOW_CELLS);
  win.style.left = `${start * CELL_WIDTH}px`;
  win.innerHTML = renderCellsHtml(gridName, grid, 0, start, end);
}

function gridPanel(title: string, gridName: GridName, grid: GridState): string {
  const header = `<div class="panel-head"><span>${title}</span><span class="muted">${grid.rows}×${grid.cols} · ${grid.cellBytes / 1024}KB/cell</span></div>`;
  if (grid.rows === 1) {
    const start = Math.max(0, Math.floor(memoryScroll[gridName] / CELL_WIDTH) - 2);
    const end = Math.min(grid.cols, start + WINDOW_CELLS);
    return `<section class="memory-panel" data-grid="${gridName}">${header}
      <div class="memory-scroll" data-grid="${gridName}">
        <div class="memory-track" style="width:${grid.cols * CELL_WIDTH}px">
          <div class="memory-window" style="left:${start * CELL_WIDTH}px">${renderCellsHtml(gridName, grid, 0, start, end)}</div>
        </div>
      </div>
    </section>`;
  }
  const columns = Array.from({ length: grid.cols }, (_, c) => `<th>c${c}</th>`).join("");
  const rows = grid.tiles.map((row, r) => {
    const cells = row.map((_tile, c) => renderCellHtml(gridName, grid, r, c)).join("");
    return `<tr><th class="row-head">r${r}</th>${cells}</tr>`;
  }).join("");
  return `<section class="memory-panel">${header}<table class="memory-grid"><thead><tr><th></th>${columns}</tr></thead><tbody>${rows}</tbody></table></section>`;
}
function renderOps(): string {
  if (!state || state.ops.length === 0) return `<div class="empty">暂无操作</div>`;
  const rows = state.ops.map((op) => {
    const source = op.type === "Add" ? `${cellLabel(op.src1)} + ${cellLabel(op.src2)}` : cellLabel(op.src1);
    const parameter = op.type === "Muls" ? `scalar ${op.scalar}` : op.type;
    return `<tr><td>${esc(op.id)}</td><td>${esc(op.type)}</td><td>${esc(source)}</td><td>${esc(cellLabel(op.dst))}</td><td>${esc(parameter)}</td></tr>`;
  }).join("");
  return `<table class="ops-table"><thead><tr><th>ID</th><th>操作</th><th>源</th><th>目的</th><th>参数</th></tr></thead><tbody>${rows}</tbody></table>`;
}
function renderLog(): string {
  if (logs.length === 0) return `<div class="empty">暂无日志</div>`;
  return logs.slice(-80).map((line) => `<div class="log-line ${line.error ? "error" : ""}"><span>${line.time}</span>${esc(line.text)}</div>`).join("");
}
function renderCode(): string {
  return code ? `<pre class="code-block">${esc(code)}</pre>` : `<div class="empty">尚未生成</div>`;
}
function formatMicros(ns?: number): string {
  if (typeof ns !== "number" || !Number.isFinite(ns)) return "-";
  return `${(ns / 1000).toFixed(3)} µs`;
}
function niceStepUs(rawStep: number): number {
  const power = Math.pow(10, Math.floor(Math.log10(Math.max(rawStep, 1e-9))));
  const norm = rawStep / power;
  const nice = norm <= 1 ? 1 : norm <= 2 ? 2 : norm <= 5 ? 5 : 10;
  return nice * power;
}

function formatAxisTimeUs(us: number, stepUs: number): string {
  if (stepUs >= 1) return `${us.toFixed(2)} µs`;
  return `${Math.round(us * 1000)} ns`;
}

function renderSwimlane(swim: Swimlane): string {
  const lanes = swim.lanes.length ? swim.lanes : ["MTE2", "Vector", "MTE3", "Scalar"];
  const events = swim.events ?? [];
  const maxEnd = Math.max(1, ...events.map((e) => e.end_us));
  const laneHeight = 34;
  const topPad = 8;
  const labelWidth = 72;
  const plotX = labelWidth + 8;
  const basePlotWidth = 840;
  const plotWidth = basePlotWidth * swimZoom;
  const svgWidth = plotX + plotWidth + 10;
  const usPerPx = maxEnd / plotWidth;
  const laneY = (lane: string) => {
    const index = lanes.indexOf(lane);
    return topPad + (index < 0 ? 0 : index) * laneHeight;
  };
  const color = (lane: string) => {
    if (lane === "MTE2") return "#3b82f6";
    if (lane === "Vector") return "#22c55e";
    if (lane === "MTE3") return "#f59e0b";
    if (lane === "Sync") return "#94a3b8";
    return "#8b5cf6";
  };
  const axisHeight = 26;
  const axisY = topPad + lanes.length * laneHeight + 6;
  const svgHeight = axisY + axisHeight;
  const rows = lanes.map((lane) => {
    const y = laneY(lane);
    const bars = events
      .filter((e) => e.lane === lane)
      .map((e) => {
        const x = plotX + (e.start_us / maxEnd) * plotWidth;
        if (lane === "Sync") {
          return `<line x1="${x.toFixed(1)}" y1="${y + 4}" x2="${x.toFixed(1)}" y2="${y + laneHeight - 4}" stroke="#94a3b8" stroke-width="2"><title>${esc(e.label)} ${e.start_us.toFixed(3)} us</title></line>`;
        }
        const w = Math.max(3, (e.duration_us / maxEnd) * plotWidth);
        return `<rect x="${x.toFixed(1)}" y="${y + 4}" width="${w.toFixed(1)}" height="${laneHeight - 8}" rx="3" fill="${color(lane)}"><title>${esc(e.label)} ${e.start_us.toFixed(3)}-${e.end_us.toFixed(3)} us</title></rect>`;
      })
      .join("");
    return `<text x="${labelWidth - 8}" y="${y + 21}" text-anchor="end" class="lane-label">${esc(lane)}</text>${bars}`;
  }).join("");
  const targetTicks = Math.max(3, Math.min(10, Math.floor(plotWidth / 120)));
  const stepUs = niceStepUs(maxEnd / targetTicks);
  const tickLines: string[] = [];
  const tickLabels: string[] = [];
  const gridLines: string[] = [];
  for (let t = 0; t <= maxEnd + stepUs * 0.001; t += stepUs) {
    const x = plotX + (t / maxEnd) * plotWidth;
    tickLines.push(`<line x1="${x.toFixed(1)}" y1="${axisY}" x2="${x.toFixed(1)}" y2="${axisY + 5}" stroke="#60778b" stroke-width="1"/>`);
    tickLabels.push(`<text x="${x.toFixed(1)}" y="${axisY + 16}" text-anchor="middle" class="axis-label">${formatAxisTimeUs(t, stepUs)}</text>`);
    gridLines.push(`<line x1="${x.toFixed(1)}" y1="${topPad}" x2="${x.toFixed(1)}" y2="${axisY}" stroke="#18283a" stroke-width="1" stroke-dasharray="2 4"/>`);
  }
  const axis = `<line x1="${plotX}" y1="${axisY}" x2="${plotX + plotWidth}" y2="${axisY}" stroke="#60778b" stroke-width="1"/>`;
  const syncBands = events
    .filter((e) => e.lane === "Sync" && e.duration_us > 0)
    .map((e) => {
      const x = plotX + (e.start_us / maxEnd) * plotWidth;
      const w = Math.max(1, (e.duration_us / maxEnd) * plotWidth);
      return `<rect x="${x.toFixed(1)}" y="${topPad}" width="${w.toFixed(1)}" height="${axisY - topPad}" fill="#7c3aed" opacity="0.18"><title>sync wait ${e.start_us.toFixed(3)}-${e.end_us.toFixed(3)} us</title></rect>`;
    })
    .join("");
  const legend = lanes.map((lane) => `<span class="swim-legend"><i style="background:${color(lane)}"></i>${esc(lane)}</span>`).join("");
  const maxText = `${maxEnd.toFixed(2)} us / ${events.length} events / ${swim.tile_count ?? 0} tiles`;
  const unit = stepUs >= 1 ? "µs" : "ns";
  const zoomText = `scale ${swimZoom.toFixed(2)}x · 单位 ${unit}`;
  return `<div class="swim-wrap">
    <div class="swim-head">${esc(swim.function ?? "kernel")} · ${esc(swim.mode ?? "")} · ${maxText} · ${zoomText}</div>
    <div class="swim-legend">${legend}</div>
    <div class="swim-scroll">
      <svg viewBox="0 0 ${svgWidth} ${svgHeight}" class="swim-svg" style="width:${svgWidth}px" role="img">
        ${gridLines.join("")}
        ${syncBands}
        ${rows}
        ${axis}
        ${tickLines.join("")}
        ${tickLabels.join("")}
      </svg>
    </div>
  </div>`;
}

function renderAnalysis(): string {
  return `<div class="mlir-panel">
    <div class="mlir-form">
      <button data-command="fill-analysis-code">Use current design code</button>
      <label>Total elements N <input id="analysisNInput" type="number" value="${analysisN}" /></label>
      <button data-command="analyze-code" ${analysisBusy ? "disabled" : ""}>${analysisBusy ? "分析中" : "分析代码"}</button>
      ${analysisResult?.swimlane ? `<button data-command="export-analysis">导出分析记录</button>` : ""}
    </div>
    <textarea id="analysisCodeInput" class="analysis-code" spellcheck="false" placeholder="Paste AscendC kernel code here, or click Use current design code">${esc(analysisCode)}</textarea>
    ${analysisResult?.error ? `<div class="log-line error">${esc(analysisResult.error)}</div>` : ""}
    ${analysisResult?.swimlane ? renderSwimlane(analysisResult.swimlane) : `<div class="empty">Swimlane appears after analysis</div>`}
  </div>`;
}

function renderMlir(): string {
  const options = mlirExamples.length
    ? mlirExamples.map((item) => `<option value="${esc(item.id)}" ${item.id === mlirExample ? "selected" : ""}>${esc(item.name)}</option>`).join("")
    : `<option value="">无示例</option>`;
  const cost = mlirResult?.cost;
  const resources = cost?.resources_ns ?? {};
  const rows = cost ? [
    ["预计延迟", formatMicros(cost.estimated_ns)],
    ["串行估算", formatMicros(cost.serial_estimate_ns)],
    ["模式", cost.mode ?? "-"],
    ["搬运字节", String(cost.bytes ?? 0)],
    ["MTE2", formatMicros(resources.MTE2)],
    ["MTE3", formatMicros(resources.MTE3)],
    ["Vector", formatMicros(resources.VECTOR)]
  ].map(([key, value]) => `<div class="cost-item"><span>${esc(key)}</span><b>${esc(value)}</b></div>`).join("") : "";
  return `<div class="mlir-panel">
    <div class="mlir-form">
      <select id="mlirExampleSelect">${options}</select>
      <label>N <input id="mlirNInput" type="number" value="${mlirN}" /></label>
      <button data-command="analyze-mlir" ${mlirBusy ? "disabled" : ""}>${mlirBusy ? "分析中…" : "分析"}</button>
      ${mlirResult?.code ? `<button data-command="show-mlir-code">查看代码</button>` : ""}
    </div>
    ${mlirResult?.error ? `<div class="log-line error">${esc(mlirResult.error)}</div>` : ""}
    ${cost ? `<div class="cost-grid">${rows}</div>${cost.warnings?.length ? `<div class="muted">${cost.warnings.map(esc).join("；")}</div>` : ""}` : `<div class="empty">选择 MLIR 示例，输入运行时长度后分析</div>`}
    ${mlirResult?.swimlane ? renderSwimlane(mlirResult.swimlane) : ""}
  </div>`;
}

function render(): void {
  if (!state) {
    app.innerHTML = `<div class="loading">Loading backend…</div>`;
    return;
  }
  const pendingText = pending.length ? pending.map(cellLabel).join(" → ") : "无";
  const selectedText = selected ? `${cellLabel(selected)} · ${cellTile(selected.grid, selected.row, selected.col) || "空"}` : "未选择";
  const dataBlocks = state.dataBlocks ?? [];
  app.innerHTML = `
  <div class="studio">
    <header class="topbar">
      <div class="brand"><div class="mark">HS</div><div><h1>AscendC Hardware Studio</h1><div class="brand-sub">HBM · UB · MTE</div></div></div>
      <nav class="actions">
        <button data-command="new">新建</button>
        <button data-command="import">导入</button>
        <button data-command="export">导出</button>
        <input id="designPathInput" class="path-input" value="${esc(designPath)}" placeholder="设计 JSON 路径" />
        <button data-command="load-design">载入设计</button>
        <button data-command="validate">验证</button>
        <button class="primary" data-command="generate">生成程序</button>
      </nav>
      <div class="device">ASCEND 910B3</div>
    </header>
    <main class="workspace">
      <aside class="palette">
        <div class="side-title">数据块</div>
        <div class="tile-form">
          <input id="tileNameInput" class="tile-input" value="${esc(tileFormName)}" placeholder="名称" />
          <select id="tileDtypeInput">${["float","half","bf16","int8"].map((d) => `<option value="${d}" ${tileFormDtype === d ? "selected" : ""}>${d}</option>`).join("")}</select>
          <div class="shape-grid">
            <label>N<input id="tileNInput" type="number" min="1" value="${tileFormN}" /></label>
            <label>C<input id="tileCInput" type="number" min="1" value="${tileFormC}" /></label>
            <label>H<input id="tileHInput" type="number" min="1" value="${tileFormH}" /></label>
            <label>W<input id="tileWInput" type="number" min="1" value="${tileFormW}" /></label>
          </div>
          <select id="tileLayoutInput">${["ND","NHWC","NCHW","5HD","FRACTAL_Z"].map((l) => `<option value="${l}" ${tileFormLayout === l ? "selected" : ""}>${l}</option>`).join("")}</select>
          <div class="tile-form-actions">
            <button data-command="create-tile">新建数据块</button>
            <button data-command="update-tile" ${editingTileName ? "" : "disabled"}>更新${editingTileName ? ` ${esc(editingTileName)}` : ""}</button>
          </div>
        </div>
        ${dataBlocks.map((block) => `<div class="tile-row"><button class="tool tile-main ${tool === "place" && pendingTile === block.name ? "active" : ""}" data-tile="${esc(block.name)}"><b>${esc(block.name)}</b><span>${esc(block.layout ?? "ND")} · ${esc(block.dtype)} · ${Math.round(block.bytes / 1024)}KB</span></button><button class="mini" data-tile-edit="${esc(block.name)}">编辑</button><button class="mini danger" data-tile-delete="${esc(block.name)}">删除</button></div>`).join("")}
        <div class="side-title">搬运</div>
        <button class="tool ${tool === "mte2" ? "active" : ""}" data-tool="mte2"><b>MTE2</b><span>HBM → UB</span></button>
        <button class="tool ${tool === "mte3" ? "active" : ""}" data-tool="mte3"><b>MTE3</b><span>UB → HBM</span></button>
        <div class="side-title">计算</div>
        <button class="tool ${tool === "add" ? "active" : ""}" data-tool="add"><b>Vector Add</b><span>UB ×2 → UB</span></button>
        <button class="tool ${tool === "muls" ? "active" : ""}" data-tool="muls"><b>Muls</b><span>UB ×1 → UB</span></button>
        <div class="side-spacer"></div>
        <button class="tool ${tool === "select" ? "active" : ""}" data-tool="select">选择 / 检查</button>
      </aside>
      <section class="memory-area">
        <div class="memory-top"><h2>硬件内存</h2><span class="muted">点击格子放置或建立路径</span><label class="cell-bytes">格子单位 <input id="cellBytesInput" type="number" value="${state.hbm.cellBytes}" min="32" step="32" /></label><button data-command="set-cell-bytes">应用单位</button><label class="cell-bytes">HBM格数 <input id="hbmColsInput" type="number" value="${state.hbm.cols}" min="1" /></label><label class="cell-bytes">UB格数 <input id="ubColsInput" type="number" value="${state.ub.cols}" min="1" /></label><button data-command="apply-grid-size">应用格数</button></div>
        <div class="memory-grids">
          ${gridPanel("HBM", "HBM", state.hbm)}
          ${gridPanel("UB", "UB", state.ub)}
        </div>
      </section>
      <aside class="inspector">
        <div class="side-title">检查器</div>
        <div class="field"><label>工具</label><div class="value">${toolLabel()}</div></div>
        <div class="field"><label>选中</label><div class="value">${esc(selectedText)}</div></div>
        <div class="field"><label>待选</label><div class="value">${esc(pendingText)}</div></div>
        <div class="field"><label>Muls 标量</label><input id="scalarInput" type="number" value="${scalar}" ${tool === "muls" ? "" : "disabled"} /></div>
        <button class="wide" data-command="clearops">清空操作</button>
      </aside>
    </main>
    <div class="bottom-drag" id="bottomDrag"></div>
    <footer class="bottom" id="bottomPanel" style="height:${bottomHeight}px">
      <div class="tabs">
        <button class="${tab === "ops" ? "active" : ""}" data-tab="ops">操作</button>
        <button class="${tab === "log" ? "active" : ""}" data-tab="log">日志</button>
        <button class="${tab === "code" ? "active" : ""}" data-tab="code">代码</button>
        <button class="${tab === "analysis" ? "active" : ""}" data-tab="analysis">代码分析</button>
        <button class="${tab === "mlir" ? "active" : ""}" data-tab="mlir">MLIR 示例</button>
      </div>
      <div class="tabbody">${tab === "ops" ? renderOps() : tab === "log" ? renderLog() : tab === "analysis" ? renderAnalysis() : tab === "mlir" ? renderMlir() : renderCode()}</div>
    </footer>
  </div>
  <input id="fileInput" type="file" accept=".json,application/json" hidden />
  `;
  for (const gridName of ["HBM", "UB"] as GridName[]) {
    const scroll = document.querySelector<HTMLElement>(`.memory-scroll[data-grid="${gridName}"]`);
    if (scroll) scroll.scrollLeft = memoryScroll[gridName];
  }
}
async function act(payload: Record<string, unknown>): Promise<void> {
  const response = await api.action(payload);
  state = response;
  if (response.ok === false) {
    const message = response.error || "操作失败";
    log(message, true);
    window.alert(message);
  }
  pending = [];
  render();
}

async function handleTool(toolName: string): Promise<void> {
  if (toolName === "newtile") {
    tool = "place";
  } else if (toolName === "mte2") tool = "mte2";
  else if (toolName === "mte3") tool = "mte3";
  else if (toolName === "add") tool = "add";
  else if (toolName === "muls") tool = "muls";
  else tool = "select";
  pending = [];
  render();
}

async function handleCommand(command: string): Promise<void> {
  if (command === "retry") {
    await init();
    return;
  }
  if (command === "new") {
    await act({ action: "reset" });
    code = "";
    tab = "ops";
    log("新建设计");
    render();
    return;
  }
  if (command === "import") {
    document.querySelector<HTMLInputElement>("#fileInput")?.click();
    return;
  }
  if (command === "export") {
    const design = await api.exportDesign();
    const blob = new Blob([JSON.stringify(design, null, 2)], { type: "application/json" });
    const anchor = document.createElement("a");
    anchor.href = URL.createObjectURL(blob);
    anchor.download = "hardware-studio.json";
    anchor.click();
    URL.revokeObjectURL(anchor.href);
    log("设计已导出");
    render();
    return;
  }
  if (command === "validate") {
    const result = await api.validate();
    if (result.ok) log("结构验证通过");
    else result.errors.forEach((error) => log(error, true));
    tab = "log";
    render();
    return;
  }
  if (command === "generate") {
    const result = await api.generate();
    if (result.ok && result.code) {
      code = result.code;
      tab = "code";
      log("代码生成完成");
    } else {
      result.errors.forEach((error) => log(error, true));
      tab = "log";
    }
    render();
    return;
  }
  if (command === "analyze-mlir") {
    const select = document.querySelector<HTMLSelectElement>("#mlirExampleSelect");
    const input = document.querySelector<HTMLInputElement>("#mlirNInput");
    if (select?.value) mlirExample = select.value;
    if (input?.value) mlirN = Number(input.value) || mlirN;
    mlirBusy = true;
    tab = "mlir";
    render();
    try {
      mlirResult = await api.mlirAnalyze(mlirExample, mlirN);
      if (!mlirResult.ok) log(mlirResult.error || "MLIR 分析失败", true);
      else log(`MLIR 分析完成：${mlirResult.example}，N=${mlirResult.n}`);
    } catch (error) {
      mlirResult = { ok: false, example: mlirExample, n: mlirN, error: String(error) };
      log(String(error), true);
    } finally {
      mlirBusy = false;
      tab = "mlir";
      render();
    }
    return;
  }
  if (command === "show-mlir-code") {
    if (mlirResult?.code) {
      code = mlirResult.code;
      tab = "code";
      render();
    }
    return;
  }
  if (command === "fill-analysis-code") {
    const result = await api.generate();
    analysisCode = result.code ?? "";
    const textarea = document.querySelector<HTMLTextAreaElement>("#analysisCodeInput");
    if (textarea) textarea.value = analysisCode;
    tab = "analysis";
    render();
    return;
  }

  if (command === "analyze-code") {
    const textarea = document.querySelector<HTMLTextAreaElement>("#analysisCodeInput");
    const input = document.querySelector<HTMLInputElement>("#analysisNInput");
    if (textarea) analysisCode = textarea.value;
    if (input) analysisN = Number(input.value) || analysisN;
    analysisBusy = true;
    tab = "analysis";
    render();
    try {
      analysisResult = await api.analyzeCode(analysisCode, analysisN);
      if (!analysisResult.ok) log(analysisResult.error || "code analysis failed", true);
      else log("code analysis done");
    } catch (error) {
      analysisResult = { ok: false, error: String(error) };
      log(String(error), true);
    } finally {
      analysisBusy = false;
      tab = "analysis";
      render();
    }
    return;
  }

  if (command === "apply-grid-size") {
    const hbmInput = document.querySelector<HTMLInputElement>("#hbmColsInput");
    const ubInput = document.querySelector<HTMLInputElement>("#ubColsInput");
    const hbmCols = Number(hbmInput?.value) || 0;
    const ubCols = Number(ubInput?.value) || 0;
    try {
      if (hbmCols > 0) {
        state = await api.action({ action: "resize_grid", grid: "HBM", cols: hbmCols });
        if (state.ok === false) window.alert(state.error || "调整 HBM 格数失败");
      }
      if (ubCols > 0) {
        state = await api.action({ action: "resize_grid", grid: "UB", cols: ubCols });
        if (state.ok === false) window.alert(state.error || "调整 UB 格数失败");
      }
    } catch (error) {
      log(String(error), true);
    }
    render();
    return;
  }

  if (command === "set-cell-bytes") {
    const input = document.querySelector<HTMLInputElement>("#cellBytesInput");
    const bytes = Number(input?.value) || 1024;
    try {
      state = await api.action({ action: "set_cell_bytes", bytes });
      if (state.ok === false) {
        const message = state.error || "设置格子大小失败，请先清空 HBM 和 UB 中的所有数据块";
        log(message, true);
        window.alert(message);
      } else {
        log(`格子单位已设为 ${bytes} 字节`);
      }
    } catch (error) {
      log(String(error), true);
    }
    render();
    return;
  }

  if (command === "create-tile") {
    const nameInput = document.querySelector<HTMLInputElement>("#tileNameInput");
    const dtypeInput = document.querySelector<HTMLSelectElement>("#tileDtypeInput");
    const nInput = document.querySelector<HTMLInputElement>("#tileNInput");
    const cInput = document.querySelector<HTMLInputElement>("#tileCInput");
    const hInput = document.querySelector<HTMLInputElement>("#tileHInput");
    const wInput = document.querySelector<HTMLInputElement>("#tileWInput");
    const layoutInput = document.querySelector<HTMLSelectElement>("#tileLayoutInput");
    if (nameInput) tileFormName = nameInput.value.trim();
    if (dtypeInput) tileFormDtype = dtypeInput.value;
    if (nInput) tileFormN = Math.max(1, Number(nInput.value) || 1);
    if (cInput) tileFormC = Math.max(1, Number(cInput.value) || 1);
    if (hInput) tileFormH = Math.max(1, Number(hInput.value) || 1);
    if (wInput) tileFormW = Math.max(1, Number(wInput.value) || 1);
    if (layoutInput) tileFormLayout = layoutInput.value;
    const tileShape = tileShapeString();
    tileFormElements = shapeProduct(tileShape);
    if (!tileFormName) { log("请填写数据块名称", true); render(); return; }
    if (tileFormElements <= 0) { log("shape 不合法", true); render(); return; }
    const dtypeBytes = tileFormDtype === "float" ? 4 : tileFormDtype === "half" ? 2 : tileFormDtype === "bf16" ? 2 : 1;
    const bytes = Math.max(1, Math.round(tileFormElements * dtypeBytes));
    try {
      state = await api.action({ action: "create_tile", name: tileFormName, dtype: tileFormDtype, bytes, rows: 1, cols: Math.max(1, Math.ceil(bytes / (state?.hbm.cellBytes ?? 1024))), layout: tileFormLayout, shape: tileShape });
      if (state.ok === false) log(state.error || "新建数据块失败", true);
      else {
        tool = "place";
        pendingTile = tileFormName;
        editingTileName = tileFormName;
        log(`新建数据块 ${tileFormName}，shape=${tileShape}，layout=${tileFormLayout}`);
      }
    } catch (error) {
      log(String(error), true);
    }
    render();
    return;
  }

  if (command === "update-tile") {
    if (!editingTileName) return;
    const dtypeInput = document.querySelector<HTMLSelectElement>("#tileDtypeInput");
    const nInput = document.querySelector<HTMLInputElement>("#tileNInput");
    const cInput = document.querySelector<HTMLInputElement>("#tileCInput");
    const hInput = document.querySelector<HTMLInputElement>("#tileHInput");
    const wInput = document.querySelector<HTMLInputElement>("#tileWInput");
    const layoutInput = document.querySelector<HTMLSelectElement>("#tileLayoutInput");
    if (dtypeInput) tileFormDtype = dtypeInput.value;
    if (nInput) tileFormN = Math.max(1, Number(nInput.value) || 1);
    if (cInput) tileFormC = Math.max(1, Number(cInput.value) || 1);
    if (hInput) tileFormH = Math.max(1, Number(hInput.value) || 1);
    if (wInput) tileFormW = Math.max(1, Number(wInput.value) || 1);
    if (layoutInput) tileFormLayout = layoutInput.value;
    const tileShape = tileShapeString();
    tileFormElements = shapeProduct(tileShape);
    const dtypeBytes = tileFormDtype === "float" ? 4 : tileFormDtype === "half" ? 2 : tileFormDtype === "bf16" ? 2 : 1;
    const bytes = Math.max(1, Math.round(tileFormElements * dtypeBytes));
    try {
      state = await api.action({ action: "update_tile", name: editingTileName, dtype: tileFormDtype, bytes, layout: tileFormLayout, shape: tileShape });
      if (state.ok === false) log(state.error || "更新数据块失败", true);
      else log(`已更新数据块 ${editingTileName}`);
    } catch (error) {
      log(String(error), true);
    }
    render();
    return;
  }

  if (command === "load-design") {
    const input = document.querySelector<HTMLInputElement>("#designPathInput");
    if (input) designPath = input.value.trim() || designPath;
    try {
      state = await api.loadDesignPath(designPath);
      pending = [];
      selected = null;
      log(`已载入设计：${designPath}`);
    } catch (error) {
      log(`载入设计失败：${String(error)}`, true);
    }
    render();
    return;
  }

  if (command === "export-analysis") {
    const record = {
      kind: "ascendc-analysis-record",
      n: analysisN,
      code: analysisCode,
      swimlane: analysisResult?.swimlane ?? null
    };
    const blob = new Blob([JSON.stringify(record, null, 2)], { type: "application/json" });
    const url = URL.createObjectURL(blob);
    const anchor = document.createElement("a");
    anchor.href = url;
    anchor.download = "analysis-record.json";
    anchor.click();
    URL.revokeObjectURL(url);
    log("分析记录已导出");
    return;
  }

  if (command === "clearops") {
    await act({ action: "clear_ops" });
    log("已清空操作");
    render();
  }
}

function tileAtDesign(cell: CellRef): string {
  if (!state) return "";
  const grid = cell.grid === "HBM" ? state.hbm : state.ub;
  return grid.tiles?.[cell.row]?.[cell.col] ?? "";
}

async function handleCell(cell: CellRef): Promise<void> {
  selected = cell;
  if (tool === "select") {
    render();
    return;
  }
  if (tool === "place") {
    if (!pendingTile) return;
    const current = tileAtDesign(cell);
    if (current === pendingTile) {
      await act({ ...cell, action: "clear_cell" });
    } else {
      await act({ ...cell, action: "place", name: pendingTile });
    }
    return;
  }
  if (tool === "mte2" || tool === "mte3") {
    if (pending.length === 0) {
      if (tool === "mte2" && cell.grid !== "HBM") {
        log("MTE2 源必须是 HBM", true);
        render();
        return;
      }
      if (tool === "mte3" && cell.grid !== "UB") {
        log("MTE3 源必须是 UB", true);
        render();
        return;
      }
      pending = [cell];
      render();
      return;
    }
    const expected: GridName = tool === "mte2" ? "UB" : "HBM";
    if (cell.grid !== expected) {
      log(`目标必须是 ${expected}`, true);
      pending = [];
      render();
      return;
    }
    const src = pending[0];
    pending = [];
    await act({
      action: "transfer",
      engine: tool === "mte2" ? "MTE2" : "MTE3",
      src,
      dst: cell
    });
    return;
  }
  if (tool === "add") {
    if (cell.grid !== "UB") {
      log("Add 输入/输出必须在 UB", true);
      render();
      return;
    }
    if (pending.length < 2) {
      pending.push(cell);
      render();
      return;
    }
    const inputs = [...pending];
    pending = [];
    await act({ action: "compute", op: "Add", inputs, dst: cell, scalar });
    return;
  }
  if (tool === "muls") {
    if (cell.grid !== "UB") {
      log("Muls 输入/输出必须在 UB", true);
      render();
      return;
    }
    if (pending.length < 1) {
      pending.push(cell);
      render();
      return;
    }
    const inputs = [...pending];
    pending = [];
    await act({ action: "compute", op: "Muls", inputs, dst: cell, scalar });
  }
}

app.addEventListener("click", async (event) => {
  const target = event.target as HTMLElement;
  const deleteButton = target.closest<HTMLElement>("[data-tile-delete]");
  if (deleteButton) {
    const name = deleteButton.dataset.tileDelete || "";
    if (name && confirm(`删除数据块 ${name}？`)) {
      try {
        state = await api.action({ action: "delete_tile", name });
        if (state.ok === false) log(state.error || "删除数据块失败", true);
        else {
          log(`已删除数据块 ${name}`);
          if (pendingTile === name) pendingTile = "";
          if (editingTileName === name) editingTileName = "";
        }
      } catch (error) {
        log(String(error), true);
      }
      render();
    }
    return;
  }
  const editButton = target.closest<HTMLElement>("[data-tile-edit]");
  if (editButton) {
    const name = editButton.dataset.tileEdit || "";
    const block = state?.dataBlocks.find((item) => item.name === name);
    if (block) {
      editingTileName = name;
      tileFormName = name;
      tileFormDtype = block.dtype;
      tileFormLayout = block.layout ?? "ND";
      const dims = (block.shape ?? "1,1,1,1").split(",").map((v) => Math.max(1, Number(v) || 1));
      tileFormN = dims[0] ?? 1;
      tileFormC = dims[1] ?? 1;
      tileFormH = dims[2] ?? 1;
      tileFormW = dims[3] ?? 1;
      tileFormElements = shapeProduct(tileShapeString());
      log(`正在编辑数据块 ${name}`);
      render();
    }
    return;
  }
  const tileButton = target.closest<HTMLElement>("[data-tile]");
  if (tileButton) {
    tool = "place";
    pendingTile = tileButton.dataset.tile || "";
    pending = [];
    render();
    return;
  }
  const toolButton = target.closest<HTMLElement>("[data-tool]");
  if (toolButton) {
    await handleTool(toolButton.dataset.tool || "select");
    return;
  }
  const commandButton = target.closest<HTMLElement>("[data-command]");
  if (commandButton) {
    await handleCommand(commandButton.dataset.command || "");
    return;
  }
  const tabButton = target.closest<HTMLElement>("[data-tab]");
  if (tabButton) {
    tab = (tabButton.dataset.tab || "ops") as Tab;
    render();
    return;
  }
  const cellElement = target.closest<HTMLElement>("[data-cell]");
  if (cellElement) {
    const [grid, row, col] = (cellElement.dataset.cell || "").split(":");
    if (!grid || row === undefined || col === undefined) return;
    await handleCell({ grid: grid as GridName, row: Number(row), col: Number(col) });
  }
});

app.addEventListener("wheel", (event) => {
  const target = event.target as HTMLElement;
  if (!target.closest(".swim-wrap")) return;
  event.preventDefault();
  swimZoom *= event.deltaY < 0 ? 1.2 : 1 / 1.2;
  swimZoom = Math.min(64, Math.max(0.1, swimZoom));
  render();
}, { passive: false });

app.addEventListener("scroll", (event) => {
  const target = event.target as HTMLElement;
  if (!target.classList.contains("memory-scroll")) return;
  const gridName = target.dataset.grid as GridName;
  if (!gridName) return;
  memoryScroll[gridName] = target.scrollLeft;
  renderMemoryWindow(gridName);
}, true);

app.addEventListener("mousedown", (event) => {
  const handle = (event.target as HTMLElement).closest<HTMLElement>("#bottomDrag");
  if (!handle) return;
  event.preventDefault();
  const startY = event.clientY;
  const startHeight = bottomHeight;
  const onMove = (moveEvent: MouseEvent) => {
    const next = Math.max(120, Math.min(window.innerHeight - 150, startHeight + (startY - moveEvent.clientY)));
    bottomHeight = next;
    const footer = document.querySelector<HTMLElement>("#bottomPanel");
    if (footer) footer.style.height = `${next}px`;
  };
  const onUp = () => {
    window.removeEventListener("mousemove", onMove);
    window.removeEventListener("mouseup", onUp);
  };
  window.addEventListener("mousemove", onMove);
  window.addEventListener("mouseup", onUp);
});

app.addEventListener("change", async (event) => {
  const input = event.target as HTMLInputElement;
  if (input.id === "scalarInput") {
    scalar = Number(input.value) || 0;
    return;
  }
  if (input.id === "designPathInput") {
    designPath = input.value;
    return;
  }

  if (input.id === "analysisNInput") {
    analysisN = Number(input.value) || analysisN;
    return;
  }

  if (input.id === "mlirNInput") {
    mlirN = Number(input.value) || mlirN;
    return;
  }
  if (input.id === "mlirExampleSelect") {
    mlirExample = input.value;
    return;
  }
  if (input.id !== "fileInput" || !input.files?.[0]) return;
  try {
    const design = JSON.parse(await input.files[0].text()) as Record<string, unknown>;
    const response = await api.importDesign(design);
    state = response;
    if (response.ok === false) log(response.error || "导入失败", true);
    else log("设计已导入");
    pending = [];
    selected = null;
    render();
  } catch (error) {
    log(`导入失败：${String(error)}`, true);
    tab = "log";
    render();
  } finally {
    input.value = "";
  }
});

async function init(): Promise<void> {
  app.innerHTML = `<div class="loading">正在连接后端…</div>`;
  let lastError: unknown = null;
  for (let attempt = 0; attempt < 6; ++attempt) {
    try {
      state = await api.state();
      try {
        state = await api.loadDesignPath(designPath);
        pending = [];
        selected = null;
        log(`已载入设计：${designPath}`);
      } catch (error) {
        log(`未找到设计文件，使用空设计：${String(error)}`, true);
      }
      try {
        const examples = await api.mlirExamples();
        mlirExamples = examples.examples ?? [];
        if (!mlirExamples.some((item) => item.id === mlirExample) && mlirExamples.length) mlirExample = mlirExamples[0].id;
      } catch (error) {
        log(`MLIR 示例不可用：${String(error)}`, true);
      }
      log("已连接后端");
      render();
      return;
    } catch (error) {
      lastError = error;
      await new Promise((resolve) => setTimeout(resolve, 500));
    }
  }
  app.innerHTML = `<div class="loading"><div>无法连接后端</div><div class="muted">${esc(String(lastError))}</div><button class="actions button" data-command="retry">重试</button></div>`;
}

void init();
