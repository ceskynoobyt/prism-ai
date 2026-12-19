# ADR-0030: Staged deletes with undo

Status: accepted (2026-12-19)

## Decision
`delete_mod` (and future destructive tools) move files to `<dataroot>/.trash/<timestamp>/` instead of removing them. Trash auto-purges entries older than 7 days at startup. Result cards carry an **Undo** button restoring the file in place.