"""Authentication routes: register, login, and current-user profile."""

from __future__ import annotations

import sqlite3

from fastapi import APIRouter, Depends, HTTPException, Request, status
from pydantic import BaseModel, Field

from chrono_backtest.api.auth import (
    AuthenticatedUser,
    create_access_token,
    get_current_user,
    hash_password,
    verify_password,
)
from chrono_backtest.api.storage import RunStorage

router = APIRouter(prefix="/api/auth", tags=["auth"])


class AuthRequest(BaseModel):
    email: str = Field(..., min_length=3, max_length=254)
    password: str = Field(..., min_length=8, max_length=128)


class UserDTO(BaseModel):
    user_id: str
    email: str
    role: str


class TokenResponse(BaseModel):
    access_token: str
    token_type: str = "bearer"
    user: UserDTO


def _get_storage(request: Request) -> RunStorage:
    storage: RunStorage = request.app.state.storage
    return storage


@router.post("/register", response_model=TokenResponse, status_code=status.HTTP_201_CREATED)
def register(req: AuthRequest, request: Request) -> TokenResponse:
    if "@" not in req.email or "." not in req.email.split("@")[-1]:
        raise HTTPException(status_code=422, detail="Please enter a valid email address")

    storage = _get_storage(request)
    try:
        user = storage.create_user(req.email, hash_password(req.password))
    except sqlite3.IntegrityError as exc:
        raise HTTPException(status_code=409, detail="Email is already registered") from exc

    token = create_access_token(user["user_id"], user["email"], user["role"])
    return TokenResponse(
        access_token=token,
        user=UserDTO(user_id=user["user_id"], email=user["email"], role=user["role"]),
    )


@router.post("/login", response_model=TokenResponse)
def login(req: AuthRequest, request: Request) -> TokenResponse:
    storage = _get_storage(request)
    user = storage.get_user_by_email(req.email)
    if user is None or not verify_password(req.password, str(user["password_hash"])):
        raise HTTPException(
            status_code=status.HTTP_401_UNAUTHORIZED,
            detail="Invalid email or password",
        )
    token = create_access_token(str(user["user_id"]), str(user["email"]), str(user["role"]))
    return TokenResponse(
        access_token=token,
        user=UserDTO(
            user_id=str(user["user_id"]),
            email=str(user["email"]),
            role=str(user["role"]),
        ),
    )


@router.get("/me", response_model=UserDTO)
def me(user: AuthenticatedUser = Depends(get_current_user)) -> UserDTO:  # noqa: B008
    return UserDTO(user_id=user.user_id, email=user.email, role=user.role)
