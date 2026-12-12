# HaikuRime

Rime (中州韵) input method for Haiku, implemented as a native
`BInputServerMethod` add-on with an out-of-process engine service.

> **Status: experimental skeleton, not usable for daily input yet.**
> The portable core, the native method add-on, the IPC protocol and the
> engine service skeleton build and pass their own tests on Haiku
> x86_64 (hrev59866+101). The real librime engine is **not built or
> tested** on this machine: cmake and the librime dependency set are not
> installed. Nothing in this tree has been validated against a real
> input_server or real applications yet. Do not install this add-on on a
> working system. See `docs/evidence/` for what was actually executed.

## What exists

- `src/common/` – value types, strict UTF-8 helpers, bounded wire protocol,
  bounded/coalescing queues.
- `src/platform/haiku/KeyMapper.*` – table driven Haiku (USB HID usage id +
  `raw_char` + `bytes` + modifier mask) to Rime keysym/modifier mapping.
- `src/platform/haiku/Composition.*` – the inline composition transaction
  state machine (STARTED/CHANGED/STOPPED, UTF-8 byte offsets, commit and
  cancellation invariants, generation handling).
- `src/platform/haiku/Protocol.*` – builds and parses the native
  `B_INPUT_METHOD_EVENT` messages (field names verified against the Haiku
  source revision recorded in `docs/dependencies.lock`).
- `src/ipc/` – typed, versioned engine client with request/generation
  validation and no retry after ambiguous timeouts.
- `src/engine/` – engine interface, serialized `EngineCore`, deterministic
  test engine, engine service skeleton, and the guarded librime adapter.
- `src/platform/haiku/MethodAddOn.cpp` – the thin add-on: activation,
  bounded per-key IPC (50 ms), failure bypass, key press/release pairing,
  native menu, reply looper for client STOPPED and location replies.
- `tests/` – 46 portable tests (319 checks) and 6 Haiku protocol tests
  (78 checks), all currently passing.

## Build and test (current machine)

```sh
make test
```

This builds inside `build/` only. It produces `build/RimeMethod.so`,
`build/rime_engine` and runs both test suites. The canonical CMake build
(`CMakeLists.txt`) exists but has not been executed on this machine
because cmake is not installed.

## Layout

See `AGENTS.md` §6.2 and `docs/architecture.md`. The add-on never parses
YAML, never loads Lua and never touches the user dictionary; the engine
process owns the single Rime session and all maintenance operations.

## Safety

- No installation, no packagefs writes, no system configuration changes
  are performed by the build or tests.
- Nothing is logged from user input by the code in this tree.
- Real installation, rollback and UAT are blocked until the G2 gates are
  met; see `docs/build.md` and `docs/compatibility.md`.
