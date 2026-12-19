# Prism AI

**AI-infused Minecraft launcher.** A fork of [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) with an embedded **MCP server** and an in-launcher **AI assistant** that manages your mods, instances and modpacks.

Based on Prism Launcher © 2022-2026 Prism Launcher Contributors · Fork © 2026 CeskynoobYT · GPL-3.0-only

![license](https://img.shields.io/badge/license-GPL--3.0-blue) ![platforms](https://img.shields.io/badge/platforms-Linux%20%7C%20Windows-lightgrey) ![version](https://img.shields.io/badge/version-1.0.0--alpha.1-green)

## What it does

Everything Prism Launcher does — Microsoft account sign-in (online mode works), **every mod loader** (Fabric, Forge, NeoForge, Quilt, …), instance management, the built-in CurseForge/Modrinth catalog UIs — **plus**:

🤖 **Embedded MCP server** — expose the launcher to any AI client over Model Context Protocol
(`POST http://127.0.0.1:8765/mcp`, localhost-only, generated token). Tools:

| tool | what it does |
|---|---|
| `list_instances` / `get_instance_info` | inspect instances (MC version, loaders, folders) |
| `list_mods` | mods folder contents incl. enabled/disabled state |
| `search_mods` | search the Modrinth/CurseForge catalog |
| `propose_install` | ranked version candidates — **gold outline** = verified exact loader match, **red** = might break |
| `install_version` | install a chosen candidate into an instance |
| `install_modpack` | create an instance from a local pack file or Modrinth search |
| `delete_mod` / `enable_mod` / `disable_mod` | mod management (deletes are staged to a 7-day trash — undoable) |
| `import_mod` | copy a local mod file into an instance |

💬 **In-launcher AI assistant** — docked side panel (toolbar → AI Assistant, or `Ctrl+I`):
- token-by-token streaming replies from any OpenAI-compatible endpoint (OpenAI, Ollama, LM Studio, OpenRouter)
- per-instance conversation history, slash commands (`/clear`, `/models`, `/instance`, `/effort`, `/help`)
- rich result cards with undo; confirm prompts before destructive actions
- crash card: when an instance fails to launch → "Ask AI about this crash"
- effort slider + preference toggles ("prefer Modrinth", "always confirm installs")
- capability probe: warns you if the chosen model can't do tool calls

🔐 **Security**: MCP binds to 127.0.0.1 only · generated bearer token shown once in settings · per-instance AI allowlist (default on, with a trust-all master switch) · every AI/MCP action appended to `logs/ai_audit.log` (searchable viewer in settings).

## Download

Grab the latest **1.0.0-alpha.1** from [Releases](https://github.com/ceskynoobyt/prism-ai/releases): AppImage (Linux) and installer (Windows). macOS is not supported by this fork.

## Build from source

Same deps as upstream Prism (Qt6 ≥ 6.8, ECM, cmark, qrencode, libarchive, tomlplusplus, zlib):

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

CI (GitHub Actions) builds Linux and Windows artifacts automatically on tags.

## Connect an AI client

Claude Desktop via the [mcp-remote](https://github.com/geoffreyhunterclaw1/mcp-remote) bridge:

```json
{
  "mcpServers": {
    "prism-ai": {
      "command": "npx",
      "args": ["-y", "mcp-remote", "http://127.0.0.1:8765/mcp"]
    }
  }
}
```

Clients with native streamable-HTTP support can point straight at the endpoint. If you set a token, pass `Authorization: Bearer <token>`.

## Roadmap / notes

- v2 (deferred): AI-run local server from a modpack instance
- Issues welcome; PRs are reviewed manually before merging — see issues for policy.

*Built with a strict no-AI-image-generation rule: every icon and illustration in this fork is hand-drawn vector art.*
