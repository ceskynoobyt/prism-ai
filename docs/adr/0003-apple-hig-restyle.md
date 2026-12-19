# ADR-0003: Apple-HIG restyle translated to desktop Linux

Status: accepted (2026-12-19)

## Context
User wants the launcher restyled by Apple HIG principles as applied to a Qt desktop app on Linux, with translucency and big type. Full custom skin (C) vs keep-stock-and-design-new-only (B) was considered; user chose full HIG-style restyle.

## Decision
- Apply HIG *principles* via Qt stylesheet/QSS + theme resources: quiet chrome, generous spacing, large readable type scale, clear single-primary-action buttons, translucent toolbars/side panels (GTK blur-aware where available, graceful fallback to solid on compositors without blur).
- **New surfaces** (AI side panel, result cards, settings additions) use SF-Symbols-style line icons drawn as SVG assets in the theme.
- Prism's existing instance/Mod pages keep their information architecture; only visual layer changes. This keeps the fork maintainable against the frozen upstream.

## Consequences
- One new QSS/theme resource set = single place to tune everything (locality).
- Blur translucency is best-effort: never let a non-compositing session look broken.