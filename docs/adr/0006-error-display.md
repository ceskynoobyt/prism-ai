# ADR-0006: Human-first errors with click-to-expand raw JSON

Status: accepted (2026-12-19)

## Decision
- AI/tool failures render as human sentences generated from the error object ("Couldn't find a Sodium build for 1.21.4 on Forge").
- Clicking/tapping the error expands it to show the raw JSON payload for debugging. Collapsed by default.
- Raw errors never surface as primary copy; JSON is strictly opt-in detail.