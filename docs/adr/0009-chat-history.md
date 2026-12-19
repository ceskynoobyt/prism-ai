# ADR-0009: Per-instance conversation history, persisted

Status: accepted (2026-12-19)

## Decision
- Conversations are keyed by instance ID and stored in `<dataroot>/ai_conversations/<instance-id>.json` as OpenAI-style message arrays.
- Switching instances in the main window swaps the visible conversation; new conversations start empty per instance.
- "Clear conversation" button wipes the current instance's history. Global history file never kept (avoids cross-instance context bleed).