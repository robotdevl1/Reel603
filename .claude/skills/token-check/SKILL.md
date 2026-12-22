---
name: token-check
description: Measure where this project's Claude Code tokens went (from the session transcripts) and trim what costs most. Use when the maintainer asks about token usage, or every couple of weeks.
---
# Token check

1. Run `.claude/skills/token-check/usage.py --days 14` (totals only; run it from
   the repository's root). Never open a transcript itself: they are megabytes.
2. Compare with the baseline below and say in a few lines what got better or worse.
3. Work on the largest item only:

| Seen | Do |
|---|---|
| Much context re-read at 100k+ | sessions too long: smaller tasks, hand-over, `/clear` |
| One tool's "carried" share high | see which files (`sed`, `cat`): narrower ranges, or a small tool that prints the answer |
| Pictures high | one contact sheet, scaled down; crop to the place in question |
| First context well above 39k | `/context`: unused MCP servers, plugins, skills (the maintainer turns them off); then our own files, below |
| Compactions | the task was too big for a session: split its plan |

4. Our own files' sizes: `wc -c CLAUDE.md .claude/rules/* .claude/skills/*/SKILL.md`
   and `sed -n '/^## Current stage/,/^## Goal/p' PROGRESS.md | wc -c`.
   Limits: CLAUDE.md 9 KB, a rule 8 KB, Current stage 3 KB. Over: move detail to
   the document that owns it (TECHNICAL.md, a rule, a skill), leave a
   pointer, and move finished hand-over items to `docs/HISTORY.md`. Lose no fact.
5. Put the new figures under Baseline, with the date (keep the last three). Commit.

Keep the check itself cheap: a new session, no subagents, about ten requests.

## Baseline

- 2026-12-22, 14 days: 29 sessions, 32.4M units; cache read 58%, cache write 25%,
  output 17%. Median session 52 requests, first context 39k, peak 147k. 71% of the
  context re-read was at 100k+. `sed` 31% of what tool results carried, pictures 24%.
