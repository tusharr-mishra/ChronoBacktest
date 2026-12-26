"""FastAPI TestClient integration tests covering every ChronoBacktest route."""

from __future__ import annotations

from pathlib import Path

from chrono_backtest.api.main import create_app
from fastapi.testclient import TestClient


def test_api_end_to_end(tmp_path: Path) -> None:
    app = create_app(db_path=tmp_path / "test_runs.db")
    client = TestClient(app)

    # Health
    r_health = client.get("/api/health")
    assert r_health.status_code == 200
    health = r_health.json()
    assert health["status"] == "ok"
    assert health["cpp_standard"] == 20

    # Datasets
    r_ds = client.get("/api/datasets")
    assert r_ds.status_code == 200
    datasets = r_ds.json()
    assert any(d["id"] == "SPY_1d" for d in datasets)

    # Single-asset backtest
    r_bt = client.post(
        "/api/backtest",
        json={
            "dataset_id": "SPY_1d",
            "strategy": "dual_ema_atr",
            "initial_capital": 100000.0,
            "fast_period": 10,
            "slow_period": 30,
            "monte_carlo_sims": 200,
        },
    )
    assert r_bt.status_code == 200
    bt = r_bt.json()
    run_id = bt["run_id"]
    assert bt["engine_execution_ms"] >= 0.0
    assert len(bt["equity_curve"]) > 0
    assert 0.0 <= bt["dsr"]["dsr"] <= 1.0

    # Validation error (fast >= slow)
    r_bad = client.post(
        "/api/backtest",
        json={"dataset_id": "SPY_1d", "fast_period": 30, "slow_period": 10},
    )
    assert r_bad.status_code == 422

    # Walk-forward sweep
    r_wf = client.post(
        "/api/walk-forward",
        json={
            "dataset_id": "SPY_1d",
            "strategy": "dual_ema_atr",
            "is_bars": 250,
            "oos_bars": 100,
            "step_bars": 100,
            "fast_periods": [5, 10],
            "slow_periods": [25, 40],
        },
    )
    assert r_wf.status_code == 200
    wf = r_wf.json()
    assert len(wf["folds"]) >= 4
    assert wf["trials_tested"] == len(wf["folds"]) * 4

    # Run history CRUD
    r_list = client.get("/api/runs")
    assert r_list.status_code == 200
    assert len(r_list.json()) == 2

    r_get = client.get(f"/api/runs/{run_id}")
    assert r_get.status_code == 200
    assert r_get.json()["run_id"] == run_id

    r_del = client.delete(f"/api/runs/{run_id}")
    assert r_del.status_code == 200
    assert client.get(f"/api/runs/{run_id}").status_code == 404
