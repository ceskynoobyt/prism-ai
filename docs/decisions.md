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

- ~~Q3~~ → resolved: user-choice flow with ranked pill cards (ADR-0018)
- Accent = lime green (ADR-0002 amended)
- Side panel: main window only, right dock

## Round 2 decisions (grill session part 2, 2026-12-19)

| # | Decision | ADR |
|---|---|---|
| 29 | Install flow: AI picks best match but presents ranked version "pills" — gold outline on exact-loader-match; user taps to install. Never auto-installs ambiguous cases | [ADR-0018](adr/0018-install-flow.md) |
| 30 | New `install_modpack` tool: catalog search (Modrinth/CurseForge packs) + local .zip/.mr file import; new instance creation supported | [ADR-0019](adr/0019-modpack-tool.md) |
| 31 | Accent color locked: **lime green** | ADR-0002 amended |
| 32 | Assistant docks RIGHT, main window only (not in instance windows) | ADR-0004 amended |
| 33 | Shortcuts confirmed: Ctrl+I toggle, Enter send, Esc close, Ctrl+Shift+K clear | [ADR-0017](adr/0017-accessibility.md) amended |
| 34 | Empty state: sad **Steve** render (line-art, matches SF-Symbols icon style) | ADR-0017 amended |
| 35 | Apple-HIG restyle covers EVERYTHING: main window, instance windows, all dialogs incl. mod download dialog — full pass now | [ADR-0003](adr/0003-apple-hig-restyle.md) amended |
| 36 | New Prism AI app icon drawn as vector (no image-gen models on this machine) | ADR-0021 |
| 37 | Capability check: test endpoint at settings-save; incapable model → warning card + block tool use | [ADR-0020](adr/0020-model-capability.md) |
| 38 | "Effort" slider replaces temperature (thorough/cautious ↔ fast/casual prompt hint) | ADR-0020 |
| 39 | Slash commands: /clear, /models, /instance, /effort, + expandable list | ADR-0022 |
| 40 | Image support: paste screenshots; vision-capability detection with "no vision" warning for local models | [ADR-0020](adr/0020-model-capability.md) |
| 41 | Crash flow: error card shows crash lines + blue "Ask AI about this crash" button beside close | ADR-0023 |
| 42 | Tool-call rounds: effectively unlimited with runaway guard (hard cap 50, warn at 20) | [ADR-0024](adr/0024-round-limits.md) |
| 43 | Preferences as settings toggles (e.g. "prefer Modrinth"), injected into system prompt | ADR-0025 |
| 44 | Instance allowlist: per-instance toggle in Instance Settings → AI Assistant section, DEFAULT ON + global trust-all master switch | [ADR-0007](adr/0007-mcp-security.md) amended |
| 45 | Token shown once at generation, copy + regenerate buttons, never displayed again after leaving settings | ADR-0007 confirmed |
| 46 | Audit log: in-app viewer WITH search; MCP client identity NOT logged (noise) | [ADR-0008](adr/0008-audit-log.md) amended |
| 47 | API keys: plaintext in Prism INI cfg (same as upstream practice) | ADR-0026 |
| 48 | Repo: `ceskynoobyt/prism-ai`, public, version `1.0.0-alpha.1` | ADR-0001 amended |
| 49 | Releases: GitHub Releases now; Flathub submission later | [ADR-0012](adr/0012-packaging.md) amended |
| 50 | CI automation for AppImage + Windows builds via GitHub Actions | ADR-0012 confirmed |
| 51 | Disable upstream news feed + update checker (frozen fork); no crash reporter; zero telemetry | [ADR-0027](adr/0027-fork-hygiene.md) |
| 52 | Testing bar: headless MCP tests + manual GUI smoke test + Qt tool-layer test suite | [ADR-0028](adr/0028-testing-bar.md) |
| 53 | Solo tester (the user); issues-only contribution policy v1; PRs explained to user before accepting any | ADR-0001 amended |
| 54 | README English only | ADR-0016 confirmed |
| 55 | V2 roadmap note: AI-driven local server from modpack instance ("make a running server") — explicitly deferred | [ADR-0029](adr/0029-v2-roadmap.md) |
| 56 | Delete safety: staged delete (7-day trash folder) + undo button on destructive result cards | ADR-0030 |
| 57 | Onboarding first-run: short welcome → instance creation CTA → point at GitHub issues for help/bugs | ADR-0031 |

## Round 3 decisions (final grill answers, 2026-12-19)

| # | Decision | ADR |
|---|---|---|
| 58 | License: ship **GPL-3.0-only** (Option A) — forkers must credit + share changes by license law; no extra rules | [ADR-0032](adr/0032-license.md) |
| 59 | Round cap: hard stop at 50 with a **user prompt to continue**; assistant flags suspected tool-call spam instead of silent loops | [ADR-0024](adr/0024-round-limits.md) amended |
| 60 | Install pills: minimal info (name + version + rank); tap = acknowledge + install immediately, no extra screens | ADR-0018 confirmed |
| 61 | No exact loader match → **red outline** on the three best-fitting candidates + small "might break" caveat text; no gold pill at all | ADR-0018 amended |
| 62 | `install_modpack` local import: always create a NEW instance from the zip in v1 (no existing-instance targeting) | [ADR-0019](adr/0019-modpack-tool.md) amended |
| 63 | Persistent AI-connect nag: dismissible banner EVERY launch until endpoint configured (annoying by design, user's explicit wish) | [ADR-0031](adr/0031-onboarding.md) amended |
| 64 | Repo description: "AI-infused Minecraft launcher" | ADR-0001 amended |
| 65 | Version stamp: **1.0.0-alpha.1** (first closed test tag); alpha.1 ships with EVERYTHING incl. full Apple-HIG restyle | ADR-0001/0003 confirmed |
| 66 | PR policy detail: stranger PRs → user forwards code to assistant → assistant reviews + verdict → user manually merges | ADR-0001 amended |

## Build order for alpha.1 (frozen spec)

1. **P0 fork hygiene**: disable updater check + news feed, strip crash reporter, zero telemetry (ADR-0027)
2. **P0 app identity**: "Prism AI" display name everywhere, new vector icon set, GPL notice (ADR-0001/0021)
3. **P0 tool layer v2**: `propose_install` + `install_version` with pill scoring (gold/red logic), `install_modpack`, staged deletes w/ undo, allowlist enforcement + audit log writes (ADR-0018/0019/0030/0007/0008)
4. **P1 chat surface**: docked right side panel (main window), streaming, per-instance history, slash commands, effort slider, preference toggles, capability/vision probes, confirm cards, crash card w/ Ask-AI button, sad Steve empty state (ADR-0004/0020/0022/0023/0025/0017)
5. **P1 MCP v2**: generated token flow, tools updated for new tool layer, in-app audit log viewer w/ search (ADR-0007/0008)
6. **P2 full restyle**: Apple-HIG QSS pass over main window + instance windows + ALL dialogs incl. mod download dialog; lime accent; translucency best-effort (ADR-0003/0002)
7. **P2 ship**: GitHub repo `ceskynoobyt/prism-ai` (public, GPL), CI for Linux + Windows builds, AppImage + Flatpak manifests, tag 1.0.0-alpha.1, README w/ MCP setup guide (ADR-0011/0012)
8. **Gate**: headless MCP tests + tool-layer unit tests + user manual smoke test before tagging (ADR-0028)

## 67. Rebrand: "Citrine" (2026-12-26)
After alpha.6 shipped the bento/sidebar redesign, the user asked for a new
name + hand-drawn icon. Chosen: **Citrine** — a lime-green gem that is also a
crystal like a prism, so it keeps the light-refraction identity while being
its own name. New logo: hand-drawn SVG (dark tile, lime prism, refracted
spectral beams, sparkle) per ADR-0021's no-AI-image-gen rule. Internal theme
id stays `prism-ai` to avoid a migration break.

## 68. Rebrand #2: "Prizzle" + shatter logo (2026-12-26)
User rejected Citrine/Luma as too generic and coined PRIZZLE (P-R-I-Z-Z-L-E)
on the spot. Logo concept: "the shatter moment" — a gem exploding on purpose,
shards frozen mid-flight, in acid chartreuse #C6FF3D (a hue absent from every
logo in training data). Hand-drawn SVG per ADR-0021. Also: the AI assistant
panel now locks until an instance is selected (ADR-0033) so the AI always
knows which instance it manages — fixes the two-identical-instances ambiguity.
