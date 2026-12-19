# ADR-0021: App icon drawn as vector, no image generation

Status: accepted (2026-12-19)

## Context
Machine constraint: loading local image-generation models risks destabilizing the user's PC; user ordered no image-gen usage.

## Decision
Prism AI icon and all new surface imagery are hand-drawn vector assets (SVG) in the theme set — prism/triangle mark with lime-green accent, SF-Symbols-style line art for UI glyphs. Sad Steve empty state is also SVG line art.

**Hard rule (user, repeated 2026-12-19):** never run AI image generation on this machine, under any circumstances. No local diffusion models, no cloud image gen through the agent. All imagery is hand-authored vectors or code-drawn graphics. If an image seems needed: draw it.