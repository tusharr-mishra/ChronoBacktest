import type {
  BacktestRequest,
  BacktestResponse,
  BarDTO,
  DatasetResponse,
  HealthResponse,
  RunDetailDTO,
  RunSummaryDTO,
  TokenResponse,
  UserDTO,
  WalkForwardRequest,
  WalkForwardResponse,
} from "./types";

const TOKEN_KEY = "chrono_auth_token";

export function getStoredToken(): string | null {
  try {
    return window.localStorage.getItem(TOKEN_KEY);
  } catch {
    return null;
  }
}

export function setStoredToken(token: string | null): void {
  try {
    if (token) {
      window.localStorage.setItem(TOKEN_KEY, token);
    } else {
      window.localStorage.removeItem(TOKEN_KEY);
    }
  } catch {
    // Ignore storage quota / privacy mode errors.
  }
}

export class ApiError extends Error {
  readonly status: number;

  constructor(status: number, message: string) {
    super(message);
    this.name = "ApiError";
    this.status = status;
  }
}

async function requestJson<T>(
  path: string,
  options?: RequestInit,
): Promise<T> {
  const token = getStoredToken();
  const authHeader: Record<string, string> = token
    ? { Authorization: `Bearer ${token}` }
    : {};

  const response = await fetch(path, {
    ...options,
    headers: {
      "Content-Type": "application/json",
      ...authHeader,
      ...options?.headers,
    },
  });

  if (!response.ok) {
    let detail = `${response.status} ${response.statusText}`;
    try {
      const payload = (await response.json()) as { detail?: unknown };
      if (typeof payload.detail === "string") {
        detail = payload.detail;
      } else if (Array.isArray(payload.detail)) {
        detail = payload.detail
          .map((item: { msg?: string }) => item.msg ?? JSON.stringify(item))
          .join("; ");
      }
    } catch {
      // Keep HTTP status message when response body is not JSON.
    }
    throw new ApiError(response.status, detail);
  }

  return (await response.json()) as T;
}

export const apiClient = {
  register(email: string, password: string): Promise<TokenResponse> {
    return requestJson<TokenResponse>("/api/auth/register", {
      method: "POST",
      body: JSON.stringify({ email, password }),
    });
  },

  login(email: string, password: string): Promise<TokenResponse> {
    return requestJson<TokenResponse>("/api/auth/login", {
      method: "POST",
      body: JSON.stringify({ email, password }),
    });
  },

  getMe(signal?: AbortSignal): Promise<UserDTO> {
    return requestJson<UserDTO>("/api/auth/me", { signal });
  },

  getHealth(signal?: AbortSignal): Promise<HealthResponse> {
    return requestJson<HealthResponse>("/api/health", { signal });
  },

  getDatasets(signal?: AbortSignal): Promise<DatasetResponse[]> {
    return requestJson<DatasetResponse[]>("/api/datasets", { signal });
  },

  getDatasetBars(
    datasetId: string,
    maxPoints = 2000,
    signal?: AbortSignal,
  ): Promise<BarDTO[]> {
    const query = new URLSearchParams({ max_points: String(maxPoints) });
    return requestJson<BarDTO[]>(
      `/api/datasets/${encodeURIComponent(datasetId)}/bars?${query.toString()}`,
      { signal },
    );
  },

  runBacktest(
    payload: BacktestRequest,
    signal?: AbortSignal,
  ): Promise<BacktestResponse> {
    return requestJson<BacktestResponse>("/api/backtest", {
      method: "POST",
      body: JSON.stringify(payload),
      signal,
    });
  },

  runWalkForward(
    payload: WalkForwardRequest,
    signal?: AbortSignal,
  ): Promise<WalkForwardResponse> {
    return requestJson<WalkForwardResponse>("/api/walk-forward", {
      method: "POST",
      body: JSON.stringify(payload),
      signal,
    });
  },

  getRuns(limit = 50, signal?: AbortSignal): Promise<RunSummaryDTO[]> {
    return requestJson<RunSummaryDTO[]>(`/api/runs?limit=${limit}`, { signal });
  },

  getRunDetail(runId: string, signal?: AbortSignal): Promise<RunDetailDTO> {
    return requestJson<RunDetailDTO>(`/api/runs/${encodeURIComponent(runId)}`, {
      signal,
    });
  },

  deleteRun(runId: string): Promise<{ deleted: boolean; run_id: string }> {
    return requestJson<{ deleted: boolean; run_id: string }>(
      `/api/runs/${encodeURIComponent(runId)}`,
      { method: "DELETE" },
    );
  },
};
