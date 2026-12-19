# ADR-0005: Rich inline result cards + yes/no confirm before destructive actions

Status: accepted (2026-12-19)

## Context
Tool transparency options considered; user picked rich inline cards, and inline confirmation for destructive operations. This card is designated the app's hero moment.

## Decision
- Every successful tool call renders a **result card**: mod icon (from catalog logo), name, version string, provider badge (Modrinth/CurseForge), target instance, and outcome. Failure variant: red-accented card with human-readable reason + expandable raw JSON (ADR-0006).
- Destructive tools (`delete_mod`, any future destructive tool) must pause: the assistant posts a **confirm card** with Yes / No; execution proceeds only on Yes. Enforced in the chat layer; MCP clients get the same semantics via an `await_confirm` pattern (tool returns `needs_confirmation`).
- Install cards support **undo** where feasible (re-move to `.disabled`, or keep last-installed path for revert).

## Consequences
- Cards are new widgets in the theme set (ADR-0003); they carry the color richness while chrome stays quiet.