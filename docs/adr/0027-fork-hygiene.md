# ADR-0027: Fork hygiene — disable upstream network chatter

Status: accepted (2026-12-19)

## Decision
- Update checker disabled (fork is frozen; update prompts would point at upstream builds).
- News feed silenced.
- No crash reporter, no telemetry of any kind.
- External endpoints contacted by the fork: user-configured AI endpoint, Modrinth/CurseForge APIs (user-initiated), translation index (can disable with news if desired).