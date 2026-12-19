# ADR-0025: User preferences as settings toggles

Status: accepted (2026-12-19)

## Decision
Settings section "AI Assistant → Preferences" with toggles like `Prefer Modrinth`, `Always confirm installs`, `Suggest alternatives on failure`. Active toggles are injected as system-prompt fragments. No free-form memory storage in v1.