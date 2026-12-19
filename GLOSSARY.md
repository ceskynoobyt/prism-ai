# Prism AI — Glossary

Canonical vocabulary for this codebase. Keep it clean; every term below has exactly one meaning here.

| Term | Meaning |
|---|---|
| **Fork** | This repository: upstream Prism Launcher frozen at `ca9f06ffb` plus the AI layer. Shipped as "Prism AI" |
| **AI layer** | The `launcher/ai/` subsystem: tool registry, MCP server, chat surface |
| **Tool call** | One invocation of a named tool (`install_mod`, …) with JSON arguments, executed locally by the launcher and reported back to the model |
| **Provider** | A mod catalog backend: Modrinth or CurseForge (Flame). Never "platform" — Prism calls them providers |
| **Instance** | A Prism Minecraft profile directory. Not "profile", not "instance config" — Instance |
| **Chat surface** | The docked side panel (main window) where the user converses with the assistant. Replaces "chatbox" internally |
| **Result card** | Rich inline UI element summarizing one tool call's outcome; the hero moment of the app |
| **Confirm card** | Inline yes/no prompt the AI must show before destructive tool calls |
| **Version pill** | Ranked install-candidate chip in the assistant; gold outline marks exact loader-version match |
| **Effort** | User-facing personality setting (thorough ↔ fast) mapped to prompt hints, not raw temperature |
| **Trust-all** | Master switch granting AI/MCP access to every instance; per-instance toggles override it |
| **Staged delete** | Destructive removals move files to a 7-day trash folder instead of hard-deleting; undoable from the result card |
| **MCP server** | The embedded Model Context Protocol endpoint (Streamable HTTP, localhost only) exposing tools to external AI clients |
| **Allowlist** | Per-instance opt-in list controlling which instances AI/MCP operations may touch |
| **Audit log** | Append-only plain-text record of every tool call (time, tool, args, outcome) |

Rejected words: "chatbot" (use assistant), "AI agent" (too broad — the layer is a *tool surface*), "mod platform page" (use catalog page).
