# ADR-0028: Testing bar for release

Status: accepted (2026-12-19)

## Decision
Release gate = all three:
1. Headless MCP smoke tests (handshake, tools/list, representative tool calls).
2. Qt test suite for the pure layer: version-pill scoring, file staging/undo, allowlist logic.
3. One manual GUI smoke test by the user (solo tester) before tagging.