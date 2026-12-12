# Compatibility status

Every entry below is marked with what was actually verified. "not_run" is
not a pass. No feature is claimed complete until it has target evidence in
`docs/evidence/`.

## Features (AGENTS.md §2)

| ID | Feature | Status | Evidence / gap |
|---|---|---|---|
| F01 | input_server registration, activation, coexistence, English passthrough | not_run | add-on compiles; never loaded |
| F02 | full pinyin, abbreviations, sentences, learning | not_run | luna_pinyin smoke commits `你`; no session/app integration or learning UAT |
| F03 | double pinyin, Wubi, OpenCC, punctuation | not_run | requires schemas/Lua/OpenCC |
| F04 | inline preedit, selection, paging, candidate click | not_run | state machine + protocol tests only |
| F05 | schema menu, options, custom key bindings | not_run | not implemented |
| F06 | YAML, patches, OpenCC, Lua | not_run | not built |
| F07 | native settings, redeploy, backup, sync | not_run | preferences application absent |
| F08 | offline first run, persistence, import, recovery | not_run | storage layer absent |
| F09 | non-inline clients, focus/workspace, layouts, Unicode | not_run | mapper unit tests only |
| F10 | safe bypass, no plaintext logs | partial | bypass path implemented and unit tested; no target run |

## Schemas / data

| Item | Status | Note |
|---|---|---|
| 朙月拼音 | partial | deployed from source data; `ni` + space commits `你` in the smoke test |
| 雾凇拼音 + Lua | not_run | Lua plugin not built |
| 小鹤双拼 | not_run | not built |
| 五笔 | not_run | not built |
| OpenCC | not_run | not built |

## Applications

All application rows are `not_run`; no test client or real application
has been driven through this add-on.

- StyledEdit
- Tracker
- Terminal
- WebPositive
- Mail
- a Qt port
- native test client (not written yet)

## Platform protocol facts verified by source inspection

- CHANGED field names and byte-offset selection semantics (Haiku
  `a116e0ca…`): see `docs/evidence/g0/2026-12-12-devbox/protocol-notes.md`.
- Method message ownership in `EnqueueMethodMessage`: verified.
- Keyboard message fields and HID-style keycodes: verified from source.
- `instantiate_input_method` symbol name: verified against BeCJK and the
  input_server binary.

## Gates

| Gate | Status |
|---|---|
| G0 dependency/target lock | partial: environment and protocol sources pinned; package set incomplete |
| G1 librime build + tests | pass (project-local, unmodified 1.18.0; 201/201 once, 1 death test flaky) | `docs/evidence/g1/2026-12-12-librime/` |
| G2 system protocol | not_run |
| G3 daily features | not_run |
| G4 productization | not_run |
| G5 release | not_run |
