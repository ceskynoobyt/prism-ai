# ADR-0031: First-run onboarding

Status: accepted (2026-12-19)

## Decision
First launch with no instances shows the sad-Steve empty state + a create-instance CTA. Welcome flow (one screen): what the assistant can do → optional AI settings quick-start → "report issues on GitHub" pointer.

**Persistent nag (explicit user request)**: until an AI endpoint is configured, EVERY launch shows a dismissible banner pushing the user to connect the assistant. Dismissible per-launch (returns next start), never modal-blocking. Annoying by design — that's what was asked for.