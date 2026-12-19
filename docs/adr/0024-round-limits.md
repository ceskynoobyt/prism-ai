# ADR-0024: Tool-call round limits — unlimited with a runaway guard

Status: accepted (2026-12-19)

## Context
User wants multi-step goals without an artificial ceiling; truly infinite loops burn tokens/money on cloud endpoints.

## Decision
No fixed low cap during normal operation. At **50 rounds**: hard stop + prompt the user "keep going?" (continue / stop). The assistant proactively flags suspected tool-call spam rather than silently looping. User chose interactive prompting over a silent cap.