# ADR-0026: API key storage

Status: accepted (2026-12-19)

## Decision
API keys and the MCP token live in Prism's INI config as plaintext, matching upstream practice for its own secrets. No OS keyring dependency in v1; README notes the file location so users know where their key sits.