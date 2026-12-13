import type { CodeAnalysisResponse, DesignState, GenerateResponse, MlirExample, MlirResponse, ValidateResponse } from "./types";

function normalizeState(value: unknown): DesignState {
  if (!value || typeof value !== "object") throw new Error("后端返回了空状态");
  const state = value as Partial<DesignState>;
  if (!state.hbm || !state.ub) throw new Error("后端状态缺少 hbm/ub，请确认后端已更新并重启");
  if (!Array.isArray(state.dataBlocks)) state.dataBlocks = [];
  if (!Array.isArray(state.ops)) state.ops = [];
  return state as DesignState;
}

async function request<T>(path: string, init?: RequestInit): Promise<T> {
  let response: Response;
  try {
    response = await fetch(path, {
      ...init,
      headers: {
        "Content-Type": "application/json",
        ...(init?.headers ?? {})
      }
    });
  } catch (error) {
    throw new Error(`无法访问后端 ${path}：${String(error)}`);
  }
  const text = await response.text();
  let data: unknown;
  try {
    data = text ? JSON.parse(text) : {};
  } catch {
    throw new Error(`后端返回非 JSON（HTTP ${response.status}），请确认后端已启动且静态文件没有覆盖 /api`);
  }
  if (!response.ok) {
    const object = data as { ok?: boolean; error?: string };
    if (object?.ok === false) return data as T;
    throw new Error(object?.error || `后端请求失败（HTTP ${response.status}）`);
  }
  return data as T;
}

export const api = {
  state: async () => normalizeState(await request<unknown>("/api/state")),

  action: async (payload: Record<string, unknown>) =>
    normalizeState(await request<unknown>("/api/action", {
      method: "POST",
      body: JSON.stringify(payload)
    })),

  validate: () =>
    request<ValidateResponse>("/api/validate", { method: "POST", body: "{}" }),

  generate: () =>
    request<GenerateResponse>("/api/generate", { method: "POST", body: "{}" }),

  exportDesign: async () => {
    return request<Record<string, unknown>>("/api/export");
  },

  importDesign: async (design: Record<string, unknown>) =>
    normalizeState(await request<unknown>("/api/import", {
      method: "POST",
      body: JSON.stringify(design)
    })),

  loadDesignPath: async (path: string) =>
    normalizeState(await request<unknown>("/api/load-design", {
      method: "POST",
      body: JSON.stringify({ path })
    })),

  mlirExamples: () =>
    request<{ ok: boolean; examples: MlirExample[] }>("/api/mlir/examples"),

  mlirAnalyze: (example: string, n: number) =>
    request<MlirResponse>("/api/mlir/analyze", {
      method: "POST",
      body: JSON.stringify({ example, n })
    }),

  analyzeCode: (code: string, n: number) =>
    request<CodeAnalysisResponse>("/api/analyze-code", {
      method: "POST",
      body: JSON.stringify({ code, n })
    })
};
