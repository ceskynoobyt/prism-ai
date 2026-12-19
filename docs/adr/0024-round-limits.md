# ADR-0024: Tool-call round limits — unlimited with a runaway guard

Status: accepted (2026-12-19)

## Context
User wants multi-step goals without an artificial ceiling; truly infinite loops burn tokens/money on cloud endpoints.

## Decision
No fixed low cap. Hard safety limit of 50 rounds per message with a visible warning at 20 ("this is getting long — continue?"). The assistant may finish chains of many tool calls for goals like "install X, Y and Z".