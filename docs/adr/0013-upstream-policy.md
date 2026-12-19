# ADR-0013: Freeze at upstream ca9f06ffb

Status: accepted (2026-12-19)

## Decision
- The fork freezes on current Prism develop (`ca9f06ffb`, 12.0.0-develop). No periodic rebases onto upstream.
- Our AI-layer edits are confined to: new `launcher/ai/` tree, small hooks in Application.cpp/MainWindow.cpp/h and CMakeLists — minimal conflict surface if we ever change our minds.