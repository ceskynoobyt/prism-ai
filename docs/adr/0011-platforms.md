# ADR-0011: Platforms — Linux and Windows only

Status: accepted (2026-12-19)

## Decision
- Supported release targets: Linux, Windows. macOS explicitly out of scope (user decision).
- CI builds both; no macOS runner spend.
- Upstream macOS-specific code paths remain but are untested by us.