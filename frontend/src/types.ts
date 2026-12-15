export type GridName = "HBM" | "UB";

export interface CellRef {
  grid: GridName;
  row: number;
  col: number;
}

export interface HardwareOp {
  id: string;
  type: string;
  src1: CellRef;
  src2?: CellRef;
  dst: CellRef;
  scalar?: number;
}

export interface DataBlock {
  name: string;
  dtype: string;
  bytes: number;
  rows: number;
  cols: number;
  layout?: string;
  shape?: string;
}

export interface MemorySegment {
  name: string;
  offset: number;
  length: number;
}

export interface MemoryPlacement {
  name: string;
  startByte: number;
  sizeBytes: number;
}

export interface GridState {
  rows: number;
  cols: number;
  cellBytes: number;
  tiles: string[][];
  placements?: MemoryPlacement[];
  segments?: MemorySegment[][];
}

export interface DesignState {
  dataBlocks: DataBlock[];
  hbm: GridState;
  ub: GridState;
  ops: HardwareOp[];
  ok?: boolean;
  error?: string;
}

export interface MlirExample {
  id: string;
  name: string;
}

export interface MlirCost {
  mode?: string;
  estimated_ns?: number;
  estimated_us?: number;
  serial_estimate_ns?: number;
  bytes?: number;
  resources_ns?: Record<string, number>;
  warnings?: string[];
}

export interface SwimEvent {
  id: string;
  lane: string;
  label: string;
  tile: number;
  start_us: number;
  end_us: number;
  duration_us: number;
  deps: string[];
}

export interface Swimlane {
  function?: string;
  mode?: string;
  n?: number;
  tile_elems?: number;
  tile_count?: number;
  visible_tiles?: number;
  lanes: string[];
  events: SwimEvent[];
}

export interface CodeAnalysisResponse {
  ok: boolean;
  swimlane?: Swimlane;
  error?: string;
}

export interface MlirResponse {
  ok: boolean;
  example: string;
  n: number;
  cost?: MlirCost;
  swimlane?: Swimlane;
  code?: string;
  mlir?: string;
  error?: string;
}

export interface ValidateResponse {
  ok: boolean;
  errors: string[];
}

export interface GenerateResponse extends ValidateResponse {
  code?: string;
}