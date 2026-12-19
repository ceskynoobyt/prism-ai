# Prism AI — Decision Log

All decisions made during the grill session (2026-12-19). Source repo: upstream Prism Launcher, frozen at `ca9f06ffb`. Fork build lives in this workspace.

## Visual & product identity

| # | Decision | ADR |
|---|---|---|
| 1 | Fork is named **Prism AI**, public release on GitHub (`ceskynoobyt`), GPL-3 attribution to Prism Launcher retained | [ADR-0001](adr/0001-name-and-distribution.md) |
| 2 | Character: `fast, technical, calm`. World: machine/redstone panels. No purple gradients (peak slop) | [ADR-0002](adr/0002-visual-direction.md) |
| 3 | Restyle to Apple-HIG principles translated to desktop Linux (translucency on toolbars, big type, quiet chrome); new surfaces get SF-Symbols-style line icons | [ADR-0003](adr/0003-apple-hig-restyle.md) |
| 4 | Dark mode: follow system, both tuned by hand. Accent: TBD (Q5). Motion: tasteful everywhere. No sound/haptics | [ADR-0002](adr/0002-visual-direction.md) |

## AI surfaces & behavior

| # | Decision | ADR |
|---|---|---|
| 5 | Assistant lives in a **docked, resizable side panel** of the main window; token-by-token streaming replies | [ADR-0004](adr/0004-chat-surface.md) |
| 6 | Tool transparency: rich inline result cards (mod icon, version, provider badge); hero moment of the whole app | [ADR-0005](adr/0005-tool-cards.md) |
| 7 | Destructive AI actions (`delete_mod`, …): inline yes/no confirm card before acting | [ADR-0005](adr/0005-tool-cards.md) |
| 8 | Errors speak human first ("couldn't find a Sodium build for 1.21.4"); clicking the error expands raw JSON | [ADR-0006](adr/0006-error-display.md) |
| 9 | Version matching: pick the mod version matching the instance's loader constraint; exact rule TBD (Q3 below — Forge-version nuance) | pending ADR |

## Security, state & scope

| # | Decision | ADR |
|---|---|---|
| 10 | MCP server: off by default, **generated token** shown in settings; localhost-only binding (non-negotiable) | [ADR-0007](adr/0007-mcp-security.md) |
| 11 | Per-instance allowlist: AI/MCP can only touch instances explicitly allowed | [ADR-0007](adr/0007-mcp-security.md) |
| 12 | Audit log: plain-text file on disk, one line per AI/MCP tool call, viewable in launcher | [ADR-0008](adr/0008-audit-log.md) |
| 13 | Chat history: **per-instance conversations only**, persisted across restarts, clear button available | [ADR-0009](adr/0009-chat-history.md) |
| 14 | Providers: OpenAI-compatible generic + first-class presets for OpenAI / Ollama / LM Studio; model dropdown fetched from endpoint `/v1/models` when supported | [ADR-0010](adr/0010-providers.md) |
| 15 | Platforms: Linux + Windows only. macOS explicitly dropped | [ADR-0011](adr/0011-platforms.md) |
| 16 | Packaging: AppImage + Flatpak; no build-from-source-only release | [ADR-0012](adr/0012-packaging.md) |
| 17 | Upstream policy: freeze at current version, no rebase churn | [ADR-0013](adr/0013-upstream-policy.md) |
| 18 | Catalog: MCP `search_mods` + stock Prism download dialog = enough for v1; unified catalog page deferred | [ADR-0014](adr/0014-catalog-scope.md) |
| 19 | Microsoft accounts + mod loader support: stock Prism behavior untouched; creation dialog already asks MC version + loader | [ADR-0015](adr/0015-stock-behavior.md) |
| 20 | UI copy: English only for v1 | [ADR-0016](adr/0016-i18n.md) |
| 21 | Accessibility floor (hard): keyboard-first, full tab navigation, chat shortcuts; empty state = big sad face | [ADR-0017](adr/0017-accessibility.md) |

## Open questions carried to next round

- **Q3**: exact Forge/NeoForge loader-version matching rule for `install_mod` (see chat). Decision pending → will become ADR.
- Accent color hex pick.
- Whether the side panel also docks inside instance windows (currently: main window only).
