# ADR-0015: Accounts and mod loaders stay stock

Status: accepted (2026-12-19)

## Decision
- Microsoft/Mojang sign-in: upstream implementation untouched — online mode and online servers work exactly as in Prism.
- Mod loader support: all loaders (Fabric/Forge/NeoForge/Quilt/etc.) via stock instance creation, which already prompts MC version + loader choice. No new loader logic added by the AI layer; `install_mod` merely reads what the instance already has.