# ADR-0001: Fork named "Prism AI", public on GitHub

Status: accepted (2026-12-19)

## Context
The fork adds an AI layer to Prism Launcher and will be released publicly.

## Decision
- Product name: **Prism AI**. Repository: `ceskynoobyt/prism-ai` (public), created via the connected GitHub account.
- License: stays GPL-3.0-only, matching upstream. Attribution to Prism Launcher Contributors in the About screen and README.
- No trademark reuse of "Prism" beyond fair descriptive use; upstream logo/branding gets replaced with our own identity when the restyle lands.

## Consequences
- Public repo means CI (Linux + Windows) becomes worth setting up early.
- Name change touches `BuildConfig` display strings; kept minimal to reduce merge surface.