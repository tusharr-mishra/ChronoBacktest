"""FastAPI application factory for ChronoBacktest."""

from __future__ import annotations

from pathlib import Path

from fastapi import FastAPI
from fastapi.middleware.cors import CORSMiddleware
from fastapi.staticfiles import StaticFiles

from chrono_backtest.api.routes_auth import router as auth_router
from chrono_backtest.api.routes_backtest import router as backtest_router
from chrono_backtest.api.storage import DEFAULT_DB_PATH, RunStorage
from chrono_backtest.data_loader import REPO_ROOT


def create_app(db_path: Path = DEFAULT_DB_PATH) -> FastAPI:
    """Create and configure the ChronoBacktest FastAPI app."""
    app = FastAPI(
        title="ChronoBacktest API",
        version="0.1.0",
        description="Zero-lookahead C++20 backtesting engine and walk-forward risk workbench API",
    )

    app.add_middleware(
        CORSMiddleware,
        allow_origins=["http://localhost:5173", "http://127.0.0.1:5173"],
        allow_credentials=True,
        allow_methods=["*"],
        allow_headers=["*"],
    )

    app.state.storage = RunStorage(db_path=db_path)
    app.include_router(auth_router)
    app.include_router(backtest_router)

    dist_dir = REPO_ROOT / "frontend" / "dist"
    if dist_dir.is_dir():
        app.mount("/", StaticFiles(directory=str(dist_dir), html=True), name="frontend")

    return app


app = create_app()
