# ADR-0019: install_modpack tool

Status: accepted (2026-12-19)

## Decision
New tool `install_modpack`:
- Sources: Modrinth/CurseForge catalog search (reuses existing pack APIs) OR a local file path (.zip / .mr / .mcworld-style archives Prism already understands).
- Creates a NEW instance from the pack (via Prism's instance creation tasks) or, when `instance` given, imports into an existing allowed instance.
- Progress reported as result cards; failures surface human-readable reasons + expandable raw details (ADR-0006).