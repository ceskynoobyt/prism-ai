# ADR-0002: Visual direction — fast, technical, calm; machine-world

Status: accepted (2026-12-19)

## Context
Unsed decision inputs: character words, world/material, motion, dark mode. "AI purple gradient" explicitly rejected as slop.

## Decision
- **Character**: `fast, technical, calm`. The app is an instrument panel for a game, not a toy and not a chatbot.
- **World**: machine / redstone panels — the visual language of Minecraft's technical side: precise grids, indicator lights, machined metal neutrals. Accent TBD (Q5 open): candidates are lime-green (#8bc34a–#c3e88d range), cyan, or tNT orange. Default pending user pick.
- **Chrome stays quiet**: color richness goes into ONE element per screen — the tool result card (see ADR-0005).
- **Dark mode**: follow system; both appearances hand-tuned, contrast AA minimum.
- **Motion**: tasteful animation on everything new (cards slide in, panel resizes smoothly); no gratuitous loops or pulses.
- **No sound or haptics** (desktop Linux: skip).

## Consequences
Theme work is token-driven (see unslop tokens approach): spacing rhythm first, then color, icons, copy, type.