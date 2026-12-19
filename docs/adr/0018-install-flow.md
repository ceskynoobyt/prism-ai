# ADR-0018: Install flow — ranked version pills, gold outline on exact match

Status: accepted (2026-12-19)

## Context
Auto-installing "best match" can pick a loader build the user didn't expect (e.g. newest Forge when the instance runs an older one). User chose trust-the-user presentation with smart ranking.

## Decision
`install_mod` returns candidate **version pills** instead of installing immediately:
- Ranked best-match → worst-match by score: exact installed loader version match > release-type compatibility > MC version match > recency.
- The exact-loader-match candidate gets a **gold outline**; AI explains in one line why it's the pick.
- If NOTHING matches exactly: no gold pill — the three best-fitting candidates get a **red outline** + small caveat text ("might break on your loader version").
- Pills carry minimal info (name, version, rank). Tapping a pill = assistant acknowledges the choice and installs immediately; no extra confirmation screens for mods.
- `install_mod` splits into: `propose_install` (returns pills) + `install_version` (executes chosen version id). Destructive contexts still use confirm cards.

## Consequences
- Loader matching uses Modrinth's server-side loader filtering where available; CurseForge falls back to client-side scoring.
- Score function is pure/testable → unit tests per ADR-0028.