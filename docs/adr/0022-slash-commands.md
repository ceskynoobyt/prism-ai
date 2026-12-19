# ADR-0022: Slash commands in the assistant panel

Status: accepted (2026-12-19)

## Decision
v1 set: `/clear` (wipe current instance conversation), `/models` (list endpoint models, pick one), `/instance <name>` (switch context instance), `/effort <0-100>`, `/help` (shows all). Unknown commands get a friendly error listing valid ones. Commands are panel-local, never sent to the model.