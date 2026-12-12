# HaikuRime

Rime (中州韵) input method for Haiku, implemented as a native
`BInputServerMethod` add-on with an out-of-process engine service.

> **Status: experimental, not usable for daily input yet.**
> The portable core, native add-on, IPC protocol and engine service build
> and pass their own tests on Haiku x86_64 (hrev59866+101). librime 1.18.0
> now builds unmodified on this machine, its upstream suite passes (201/201
> in one run; 200/200 excluding one flaky gtest death test), and the real
> engine codes Chinese through the IPC service. **Nothing has been loaded
> into a real input_server or real applications yet.** Do not install this
> add-on on a working system. See `docs/evidence/` for what was executed.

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
scripts/build-librime.sh        # project-local librime + yaml-cpp
cmake -S . -B build/cmake -DHAIKURIME_WITH_RIME=ON   -DCMAKE_PREFIX_PATH=$PWD/build/deps/prefix
cmake --build build/cmake --parallel 2
ctest --test-dir build/cmake --output-on-failure

make test                       # dependency-free fallback build
```

Everything is written below `build/`. The CMake build (with
`HAIKURIME_WITH_RIME=ON`) links the project-local librime; the Makefile
build remains the portable fallback without librime.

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
