# ADR-0008: Plain-text audit log on disk

Status: accepted (2026-12-19)

## Decision
- Every AI/MCP tool call appends one line to `<dataroot>/logs/ai_audit.log` in plain text: ISO timestamp, caller (chat | mcp:<client>), tool name, JSON args, outcome ok/error.
- No rotation for v1; user can view via a settings action that opens the file. Size grows slowly (tool calls are human-paced).