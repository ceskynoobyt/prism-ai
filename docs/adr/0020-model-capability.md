# ADR-0020: Model capability check, effort slider, vision support

Status: accepted (2026-12-19)

## Decision
- **Capability probe**: on settings save (and via `/models` refresh), send a tiny test completion with one tool definition. If the endpoint can't do tool calls → warning card in chat + assistant refuses tool work until a capable model is chosen.
- **Vision probe**: separate minimal image test when a screenshot is first pasted. Endpoint without vision → warn "this model can't see images" and strip image content rather than failing silently.
- **Effort slider** replaces temperature: 0 = fast/casual, 100 = thorough/cautious. Maps to prompt-hint fragments + mild temperature shift; no raw temperature exposed.