"""SQLite WAL persistence for users and per-user backtest run history."""

from __future__ import annotations

import json
import sqlite3
from datetime import UTC, datetime
from pathlib import Path
from typing import Any
from uuid import uuid4

from chrono_backtest.data_loader import DATA_DIR

DEFAULT_DB_PATH = DATA_DIR / "chrono_runs.db"


class RunStorage:
    """Thread-safe parameterized SQLite repository using WAL journal mode."""

    def __init__(self, db_path: Path = DEFAULT_DB_PATH) -> None:
        self.db_path = Path(db_path)
        self.db_path.parent.mkdir(parents=True, exist_ok=True)
        self._init_schema()

    def _connect(self) -> sqlite3.Connection:
        conn = sqlite3.connect(self.db_path, timeout=10.0)
        conn.row_factory = sqlite3.Row
        conn.execute("PRAGMA journal_mode=WAL;")
        conn.execute("PRAGMA synchronous=NORMAL;")
        return conn

    def _init_schema(self) -> None:
        with self._connect() as conn:
            conn.execute(
                """
                CREATE TABLE IF NOT EXISTS users (
                    user_id TEXT PRIMARY KEY,
                    email TEXT UNIQUE NOT NULL,
                    password_hash TEXT NOT NULL,
                    role TEXT NOT NULL DEFAULT 'user',
                    created_at TEXT NOT NULL
                )
                """
            )
            conn.execute(
                """
                CREATE TABLE IF NOT EXISTS runs (
                    run_id TEXT PRIMARY KEY,
                    user_id TEXT,
                    run_type TEXT NOT NULL,
                    dataset_id TEXT NOT NULL,
                    strategy TEXT NOT NULL,
                    engine_execution_ms REAL NOT NULL,
                    created_at TEXT NOT NULL,
                    config_json TEXT NOT NULL,
                    metrics_json TEXT NOT NULL,
                    payload_json TEXT NOT NULL
                )
                """
            )
            # Safe migration for existing Part 2 SQLite databases without user_id.
            cols = {row["name"] for row in conn.execute("PRAGMA table_info(runs)").fetchall()}
            if "user_id" not in cols:
                conn.execute("ALTER TABLE runs ADD COLUMN user_id TEXT")
            conn.execute(
                "CREATE INDEX IF NOT EXISTS idx_runs_created_at ON runs(created_at DESC)"
            )
            conn.execute("CREATE INDEX IF NOT EXISTS idx_runs_user_id ON runs(user_id)")

    def create_user(self, email: str, password_hash: str, role: str = "user") -> dict[str, str]:
        user_id = uuid4().hex[:12]
        created_at = datetime.now(tz=UTC).isoformat()
        normalized_email = email.strip().lower()
        with self._connect() as conn:
            conn.execute(
                """
                INSERT INTO users (user_id, email, password_hash, role, created_at)
                VALUES (?, ?, ?, ?, ?)
                """,
                (user_id, normalized_email, password_hash, role, created_at),
            )
        return {
            "user_id": user_id,
            "email": normalized_email,
            "role": role,
            "created_at": created_at,
        }

    def get_user_by_email(self, email: str) -> dict[str, Any] | None:
        normalized_email = email.strip().lower()
        with self._connect() as conn:
            row = conn.execute(
                """
                SELECT user_id, email, password_hash, role, created_at
                FROM users
                WHERE email = ?
                """,
                (normalized_email,),
            ).fetchone()
        return dict(row) if row is not None else None

    def save_run(
        self,
        run_type: str,
        dataset_id: str,
        strategy: str,
        engine_execution_ms: float,
        config: dict[str, Any],
        metrics: dict[str, Any],
        payload: dict[str, Any],
        user_id: str | None = None,
    ) -> tuple[str, str]:
        run_id = uuid4().hex[:12]
        created_at = datetime.now(tz=UTC).isoformat()
        with self._connect() as conn:
            conn.execute(
                """
                INSERT INTO runs (
                    run_id, user_id, run_type, dataset_id, strategy,
                    engine_execution_ms, created_at,
                    config_json, metrics_json, payload_json
                ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                """,
                (
                    run_id,
                    user_id,
                    run_type,
                    dataset_id,
                    strategy,
                    float(engine_execution_ms),
                    created_at,
                    json.dumps(config),
                    json.dumps(metrics),
                    json.dumps(payload),
                ),
            )
        return run_id, created_at

    def list_runs(self, user_id: str, limit: int = 50) -> list[dict[str, Any]]:
        safe_limit = max(1, min(int(limit), 500))
        with self._connect() as conn:
            rows = conn.execute(
                """
                SELECT run_id, run_type, dataset_id, strategy,
                       engine_execution_ms, created_at, metrics_json
                FROM runs
                WHERE user_id = ?
                ORDER BY created_at DESC
                LIMIT ?
                """,
                (user_id, safe_limit),
            ).fetchall()

        return [
            {
                "run_id": row["run_id"],
                "run_type": row["run_type"],
                "dataset_id": row["dataset_id"],
                "strategy": row["strategy"],
                "engine_execution_ms": row["engine_execution_ms"],
                "created_at": row["created_at"],
                "metrics": json.loads(row["metrics_json"]),
            }
            for row in rows
        ]

    def get_run(self, run_id: str, user_id: str) -> dict[str, Any] | None:
        with self._connect() as conn:
            row = conn.execute(
                """
                SELECT run_id, run_type, dataset_id, strategy,
                       engine_execution_ms, created_at,
                       config_json, metrics_json, payload_json
                FROM runs
                WHERE run_id = ? AND user_id = ?
                """,
                (run_id, user_id),
            ).fetchone()
        if row is None:
            return None
        return {
            "run_id": row["run_id"],
            "run_type": row["run_type"],
            "dataset_id": row["dataset_id"],
            "strategy": row["strategy"],
            "engine_execution_ms": row["engine_execution_ms"],
            "created_at": row["created_at"],
            "config": json.loads(row["config_json"]),
            "metrics": json.loads(row["metrics_json"]),
            "payload": json.loads(row["payload_json"]),
        }

    def delete_run(self, run_id: str, user_id: str) -> bool:
        with self._connect() as conn:
            cursor = conn.execute(
                "DELETE FROM runs WHERE run_id = ? AND user_id = ?",
                (run_id, user_id),
            )
            return cursor.rowcount > 0
