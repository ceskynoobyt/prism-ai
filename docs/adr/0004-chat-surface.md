# ADR-0004: Assistant lives in a docked, resizable side panel with streaming replies

Status: accepted (2026-12-19)

## Context
v1 implementation used a floating dialog. User chose a docked side panel in the main window: resizable, always visible.

## Decision
- Replace the floating `AiChatDialog` primary surface with a **QDockWidget-style side panel** of MainWindow (dock area right, resize grip, toggle via toolbar action + keyboard shortcut).
- The dialog class may remain as fallback for instance-window use later (open question: dock inside instance windows too).
- Replies **stream token-by-token**: consume the OpenAI-compatible SSE `stream:true` response; tool-call deltas assembled before execution; text rendered incrementally into the panel.
- Conversation state is per-instance (see ADR-0009): switching instance in the main list swaps the conversation context automatically.

## Consequences
- Streaming + tool-calling interleave needs care: finish streaming a message before executing its tool round; show "running tool" status while blocked.