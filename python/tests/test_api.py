"""FastAPI TestClient integration tests covering auth, authorization, and all routes."""

from __future__ import annotations

from pathlib import Path

from chrono_backtest.api.main import create_app
from fastapi.testclient import TestClient


def test_api_end_to_end_with_auth_and_isolation(tmp_path: Path) -> None:
    app = create_app(db_path=tmp_path / "test_runs.db")
    client = TestClient(app)

    # Health & datasets (public)
    r_health = client.get("/api/health")
    assert r_health.status_code == 200
    assert r_health.json()["cpp_standard"] == 20

    r_ds = client.get("/api/datasets")
    assert r_ds.status_code == 200
    assert any(d["id"] == "SPY_1d" for d in r_ds.json())

    # Protected routes reject anonymous callers
    assert client.get("/api/auth/me").status_code == 401
    assert client.get("/api/runs").status_code == 401

    # Register User A & reject duplicate
    r_reg_a = client.post(
        "/api/auth/register",
        json={"email": "alice@example.com", "password": "strongpassword1"},
    )
    assert r_reg_a.status_code == 201
    token_a = r_reg_a.json()["access_token"]
    headers_a = {"Authorization": f"Bearer {token_a}"}

    r_dup = client.post(
        "/api/auth/register",
        json={"email": "alice@example.com", "password": "strongpassword1"},
    )
    assert r_dup.status_code == 409

    # Login rejects bad password, accepts valid password
    assert (
        client.post(
            "/api/auth/login",
            json={"email": "alice@example.com", "password": "wrongpassword"},
        ).status_code
        == 401
    )
    r_login = client.post(
        "/api/auth/login",
        json={"email": "alice@example.com", "password": "strongpassword1"},
    )
    assert r_login.status_code == 200
    assert client.get("/api/auth/me", headers=headers_a).json()["email"] == "alice@example.com"

    # Single-asset backtest saved to Alice
    r_bt = client.post(
        "/api/backtest",
        headers=headers_a,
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
    run_id = r_bt.json()["run_id"]
    assert 0.0 <= r_bt.json()["dsr"]["dsr"] <= 1.0

    # Validation error (fast >= slow)
    assert (
        client.post(
            "/api/backtest",
            headers=headers_a,
            json={"dataset_id": "SPY_1d", "fast_period": 30, "slow_period": 10},
        ).status_code
        == 422
    )

    # Walk-forward sweep saved to Alice
    r_wf = client.post(
        "/api/walk-forward",
        headers=headers_a,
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
    assert len(r_wf.json()["folds"]) >= 4

    # Alice sees both of her runs
    assert len(client.get("/api/runs", headers=headers_a).json()) == 2
    assert client.get(f"/api/runs/{run_id}", headers=headers_a).status_code == 200

    # Register User B — must NOT see, read, or delete Alice's runs (IDOR check)
    r_reg_b = client.post(
        "/api/auth/register",
        json={"email": "bob@example.com", "password": "strongpassword2"},
    )
    assert r_reg_b.status_code == 201
    headers_b = {"Authorization": f"Bearer {r_reg_b.json()['access_token']}"}
    assert client.get("/api/runs", headers=headers_b).json() == []
    assert client.get(f"/api/runs/{run_id}", headers=headers_b).status_code == 404
    assert client.delete(f"/api/runs/{run_id}", headers=headers_b).status_code == 404

    # Alice can delete her own run
    assert client.delete(f"/api/runs/{run_id}", headers=headers_a).status_code == 200
    assert client.get(f"/api/runs/{run_id}", headers=headers_a).status_code == 404
