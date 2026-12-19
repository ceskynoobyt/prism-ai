# Prism Launcher AI Fork — MCP Server + In-Launcher Chatbot

This fork of [Prism Launcher](https://github.com/PrismLauncher/PrismLauncher) adds an AI-control layer on top of the stock launcher.
Everything Prism already does is retained: Microsoft/Mojang account sign-in (online mode works), **every mod loader**
(Fabric, Forge, NeoForge, Quilt, LiteLoader, …), the built-in CurseForge/Modrinth catalog browsers, instance management, etc.

## What's new

| Feature | Where |
|---|---|
| Embedded **MCP server** (Streamable HTTP) | `launcher/ai/McpServer.cpp` — listens on `127.0.0.1` only |
| **In-launcher chatbox** (toolbar → “AI Assistant”) | `launcher/ai/AiChatDialog.cpp` |
| Shared **tool layer** used by both interfaces | `launcher/ai/AiTools.cpp` |
| Settings keys (`AiMcp*`, `AiApi*`) | registered in `launcher/Application.cpp` |

### Tools exposed to AI (identical for MCP clients and the chatbox)

- `list_instances` — all instances w/ MC version + loaders
- `get_instance_info` — one instance in detail
- `list_mods` — mods folder contents incl. enabled/disabled state
- `search_mods` — search the **Modrinth / CurseForge catalog** (query, provider, loader filter, limit)
- `get_mod_info`, `get_mod_versions` — project + version details from the catalog
- `install_mod` — resolve best version for the instance's MC version/loader and download it into the mods folder (reuses Prism's own `ResourceDownloadTask`, incl. checksum validation)
- `delete_mod`, `enable_mod`, `disable_mod` — mod file management (`.disabled` suffix semantics, same as the UI)
- `import_mod` — copy a local file into an instance's mods folder

## Enabling the MCP server

1. Launch the forked launcher → **⚙ AI settings** inside the AI Assistant dialog.
2. Tick **“Enable embedded MCP server”** (default port `8765`, optional bearer token).
3. The endpoint is `POST http://127.0.0.1:8765/mcp` (MCP Streamable HTTP; no SSE stream).

It also auto-starts on launcher boot when `AiMcpEnabled=true` in the Prism config file.

### Connecting external AI clients

**Claude Desktop** (via the [mcp-remote](https://github.com/geoffreyhunterclaw1/mcp-remote) bridge), in `claude_desktop_config.json`:

```json
{
  "mcpServers": {
    "prism-launcher": {
      "command": "npx",
      "args": ["-y", "mcp-remote", "http://127.0.0.1:8765/mcp"]
    }
  }
}
```

**Clients with native streamable-HTTP support** (Cursor, Windsurf, Claude Code `--mcp-config`, …):
point them at `http://127.0.0.1:8765/mcp` directly.
If you set a token, pass it as an `Authorization: Bearer <token>` header (or `X-MCP-Token`).

> The server binds to **localhost only**. It can install/delete files in your instances — treat it like a local admin API.

## In-launcher chatbot setup

Open **AI Assistant** from the main toolbar, then **⚙ AI settings**:

- **API base URL** — any OpenAI-compatible endpoint (`https://api.openai.com/v1`, Ollama `http://localhost:11434/v1`, LM Studio, OpenRouter, …)
- **Model** — must support function/tool calling for mod management (e.g. `gpt-4o-mini`); plain chat still works without it
- **API key** — stored in the Prism config INI like other Prism settings

The chatbox runs a tool-calling loop: the model asks for a tool, the launcher executes it locally and feeds the result back, up to 6 rounds per message.

## Building

Same dependencies as upstream Prism (Qt6 ≥ 6.8, ECM, cmark, qrencode, libarchive, tomlplusplus, zlib), plus:

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

Fork-specific build fixes on top of upstream:
- Java helper libs compile with `-source/-target 8` instead of `7` (JDK 21+ no longer accepts 7).

## Notes & limitations

- MCP server is stateless (no session ids required); one HTTP request per connection, `Connection: close`.
- Tool execution blocks the GUI thread while a network operation runs (nested event loop) — fine for interactive use; a second concurrent call returns a “busy” error.
- CurseForge search/install needs a configured CF API key (`getFlameAPIKey`); Modrinth needs none.
