---
description: Start or resume a Lullaby task from docs/PLAN.md (e.g. /start-task T1.2)
argument-hint: <task ID, e.g. T1.2>
---

Task: $ARGUMENTS

1. Read CLAUDE.md if it is not already in context.
2. Read only the section for task $ARGUMENTS in docs/PLAN.md, plus the item of docs/HARMONY-GAP.md it cites ("guia N"), if any.
3. Check docs/progress/$ARGUMENTS.md:
   - If it exists, this is a resumed task. Check out the branch it names and continue from its "next step".
   - If not, check that the task's dependencies (column "Depende de" in the PLAN.md table) are merged into the main branch, then create a branch named after the task ID in lower case plus a short name (e.g. t1.2-lipsync-audio).
4. Tell the user, in Portuguese and briefly: the task's mode (S, P or O) from the sprint table, whether the current model matches it, and the acceptance criteria.
5. Propose a short plan (steps, files, tests, and how it will be checked on Windows, Linux and macOS). Wait for approval before editing files.
