# Lullaby

Lullaby is a studio fork of Synfig Studio (GPL-3.0), aiming at Toon Boom Harmony parity for daily 2D production while staying lightweight.
It ships on Windows, Linux and macOS, like Synfig.

The full task list, order, models, sprints and acceptance criteria are in docs/PLAN.md. Always work from it.
Background on every feature (what Harmony does, how it works, how to build it on Synfig) is in docs/HARMONY-GAP.md.
Brand rules are in brand/BRAND.md.

## How to work
- One task at a time, in PLAN.md order. Start a task only when its dependencies are merged.
- One branch and one PR per task, named after the task ID (e.g. t1.2-lipsync-audio). The PR says what changed, how to test, and whether each acceptance criterion is met.
- Plugin before core: if a task can be a Python plugin over .sif files, do it that way. Touch C++ only when the task says so.
- Before C++ work, read the code of the area first and post a short design in the PR before writing code.
- Ask before costly decisions: file format changes, UI toolkit changes, deleting Synfig code, anything hard to undo after merge. PLAN.md marks these with "Antes de começar".

## Platforms
- Lullaby ships on Windows, Linux and macOS. A task is done only when it builds and passes tests on all three in CI.
- Use portable paths (pathlib in Python, the existing Synfig filesystem helpers in C++), portable process calls and libraries available on all three.
- No OS-only shortcuts. If something truly differs per OS (config folder, bundled binaries such as Rhubarb, packaging), isolate it in one place and cover each OS.

## Compatibility
- Never break the .sif/.sifz/.sfg format. Synfig 1.4 scenes must open in Lullaby; Lullaby scenes without new features must open in Synfig.
- New layers and valuenodes use the lullaby_ prefix. Keep internal synfig:: names and folder layout so upstream merges stay cheap.
- Keep Synfig copyright notices. The About screen credits Synfig Studio.

## Quality
- Every task ships tests: pytest for plugins, the project test suite for C++. Test scenes live in tests/scenes/ and stay small.
- Run bench/run.py before opening a PR (once T0.3 exists). A regression above 10% on any measure blocks the PR unless explained and approved.
- New render layers must be deterministic: the same frame renders identically on any machine, in any order.
- New UI code must also work in GTK 4: no Dialog::run(), event controllers instead of old event signals where GTK 3.24 has them, Gio actions and menus (see Fase 9 in docs/PLAN.md).
- Lullaby must run well on Linux with 4 GB of RAM, an older CPU and an older GPU or none. Every cache has a size limit, every GPU feature has a CPU path, and no build flag requires a newer CPU.

## Layout
- synfig-core/: render engine, file IO, modules (layers, valuenodes, importers, targets) in synfig-core/src/modules.
- synfig-studio/: GTK (gtkmm) UI; panels in synfig-studio/src/gui/docks.
- plugins/: Python plugins; shared library in plugins/lib/lullaby_sif.
- bench/: benchmark scenes and runner. tools/: render_split.py and pipeline scripts. flamenco/: render farm job type.
- docs/progress/: one handoff note per task in progress.

## Language
- Code, comments and commit messages in English.
- Talk to the user in Brazilian Portuguese.
- UI strings go through the existing translation system, with Portuguese and English.

## Brand
- Name Lullaby. Colors: blue #73A7B3, pink #E596C4, ink #1F3A42, cream #FFF7EE. Fonts: Fredoka (titles), Nunito (UI). Assets in brand/.

## Sessions and usage (Claude Pro plan)
- One task per session. At the start, read docs/PLAN.md and docs/progress/<task>.md if it exists.
- Default model is Sonnet. The user switches to opusplan or opus when the task's mode in PLAN.md says so; do not ask to switch.
- Plan before editing more than 2-3 files. No approval needed: follow PLAN.md order, one PR per task, merge once CI is green on all three systems. Stop at gates, studio decisions and anything hard to undo.
- Keep context small: read only the files the task needs; prefer grep and targeted reads over loading whole folders. Avoid re-reading large files.
- Do not run full builds or the full test suite in a loop; build the target you changed and run the related tests, then the full suite once before the PR.
- When the user says the session is ending (or runs /end-session), commit finished work and write docs/progress/<task>.md: what is done, what is left, next step, open questions.
