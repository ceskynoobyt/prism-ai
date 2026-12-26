# 0033. Instance-gated assistant

Date: 2026-12-26

## Status
Accepted

## Context
The user raised a real ambiguity: with two identical instances, chatting with
the AI without selecting one first leaves it unsure which instance a mod
should go to.

## Decision
The assistant panel is inert until an instance is selected: the input and send
button are disabled, the placeholder says "Select an instance to start
chatting", and a system bubble explains the gate. `onSendClicked` re-checks
the gate as defense in depth.

## Consequences
- The AI always has a concrete instance context (`setContextInstance`) before
  any request leaves the launcher.
- Conversations are per-instance by construction; the "launcher (no instance)"
  context becomes unreachable.
