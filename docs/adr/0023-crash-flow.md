# ADR-0023: Crash error card with Ask-AI button

Status: accepted (2026-12-19)

## Decision
On launch failure, the error surface shows relevant crash lines. Two buttons beside it: **Close** and a blue-accented **"Ask AI about this crash"** which opens the assistant panel pre-loaded with the crash excerpt and asks for a fix suggestion. Crash text is truncated to the meaningful tail (stack trace + cause), never dumped raw by default.