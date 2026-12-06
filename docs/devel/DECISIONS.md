# Decisions

Decisions the maintainer has made, newest last, so that nobody asks again or undoes one by accident. A question answered in [QUESTIONS.md](QUESTIONS.md) moves here.

Each entry says what was decided, why, the options turned down, and how difficult the decision would be to change later.

## 1. Agents' workflow lives in AGENTS.md

Decided 2026-12-06. How agents organise, check and merge work is in [AGENTS.md](../../AGENTS.md), which `CLAUDE.md` imports. With it:

- Scripts stay checked by pyright in strict mode, as CI already does, rather than mypy and ruff. Changing it means a container rebuild, a CI job and fixes across `scripts/`.
- Worktrees live in `.worktrees/`, which isn't tied to one agent harness, rather than `.claude/worktrees/`. Easy to change.
- Developer docs live in `docs/devel/`, apart from the user guides in `docs/`, rather than flat beside them. Moving them again means updating the links to them.
