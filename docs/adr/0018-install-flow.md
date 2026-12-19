# ADR-0018: Install flow — ranked version pills, gold outline on exact match

Status: accepted (2026-12-19)

## Context
Auto-installing "best match" can pick a loader build the user didn't expect (e.g. newest Forge when the instance runs an older one). User chose trust-the-user presentation with smart ranking.

## Decision
`install_mod` returns candidate **version pills** instead of installing immediately:
- Ranked best-match → worst-match by score: exact installed loader version match > release-type compatibility > MC version match > recency.
- The exact-loader-match candidate gets a **gold outline**; AI explains in one line why it's the pick.
- User taps a pill to install; AI may also name its recommendation but never installs without a tap unless the user explicitly said "just do it" (then best-match installs directly).
- `install_mod` splits into: `propose_install` (returns pills) + `install_version` (executes chosen version id). Confirm card still applies for destructive contexts.

## Consequences
- Loader matching uses Modrinth's server-side loader filtering where available; CurseForge falls back to client-side scoring.
- Score function is pure/testable → unit tests per ADR-0028.