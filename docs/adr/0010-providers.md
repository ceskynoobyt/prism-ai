# ADR-0010: Providers and model picking

Status: accepted (2026-12-19)

## Decision
- Base config stays OpenAI-compatible `/chat/completions` (works with OpenAI, OpenRouter, Ollama, LM Studio).
- Settings add **provider presets**: OpenAI, Ollama (`http://localhost:11434/v1`, no key), LM Studio (`http://localhost:1234/v1`), OpenRouter, Custom.
- Model picker: on settings open (and refresh button), fetch `/models` from the endpoint; show a dropdown of reported model IDs. If the endpoint doesn't support it, fall back to free-text field. No hard-coded model list.