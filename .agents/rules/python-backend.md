---
trigger: glob
globs: "python/**, scripts/**, pyproject.toml"
---

# Python Backend Rules

- Require Python 3.12+ with complete type annotations checked by mypy.
- Use Pydantic v2 strict models for all API request/response schemas and configuration payloads.
- Format and lint exclusively with Ruff.
- Keep quantitative statistics and walk-forward aggregation helpers as pure functions without hidden global state.
- Zero silent `except:` or swallowed exception blocks — always log or re-raise with context.
