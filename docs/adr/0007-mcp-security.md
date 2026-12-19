# ADR-0007: MCP security — generated token + per-instance allowlist

Status: accepted (2026-12-19)

## Decision
- Server stays **off by default**. When enabled, a token is auto-generated on first enable and displayed once in settings (copyable); user can regenerate.
- Binding remains 127.0.0.1 only — never expose beyond localhost.
- **Per-instance allowlist**: each instance has an `AiAllowed` flag (default false). AI/MCP operations targeting a non-allowed instance return a clear refusal and the assistant tells the user to enable it in instance settings. Global setting exists to override for power users (single toggle: "allow all instances").