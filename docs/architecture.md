# Architecture

The design is the one required by `AGENTS.md` §3. It is intentionally
split into a very small native add-on and a single serialized engine
process.

```text
BTextView / Terminal / WebPositive / Qt ports
        ^ B_INPUT_METHOD_EVENT (STARTED/CHANGED/STOPPED/LOCATION_REQUEST)
        |
input_server
  RimeMethod.so                     thin BInputServerMethod add-on
    key parsing -> KeyMapper
    bounded IPC request per key
    CompositionManager -> native protocol messages
        |  BMessenger + versioned bounded frame (<=256 KiB), 50 ms budget
        v
HaikuRimeEngine (BApplication, one per session)
    EngineCore: single session, request validation, generation
    Engine implementation:
      - RimeAdapter (librime C API; only when built with HAIKURIME_HAVE_RIME)
      - UnavailableEngine (default until librime is packaged)
      - FakeEngine (tests only, explicit --fake-engine)
```

## Boundaries

- The add-on (`src/platform/haiku/MethodAddOn.cpp`) never reads YAML, never
  loads Lua, never opens the user dictionary, and never blocks longer than
  the 50 ms key budget. It holds no `BMessage*` after `Filter` returns.
- `CompositionManager` is platform independent but owns the single active
  transaction. It guarantees: CHANGED only after STARTED, exactly one
  STOPPED per transaction, no commit after cancellation, no commit from a
  stale engine generation, validated UTF-8 and byte-aligned offsets.
- `EngineCore` serializes all engine calls. Sessions are engine-allocated
  tokens; a request with an old token or generation is rejected as stale.
- `EngineClient` never retries a key after a timeout. Ambiguous failures
  cancel the composition and pass the original event through.
- The real engine adapter uses only `rime_get_api()` and the public
  `RimeApi` function table, with `RIME_API_AVAILABLE` checks. It copies
  every returned string before freeing the Rime structure.

## Current implementation state

| Layer | State |
|---|---|
| Portable core, state machine, wire codec | implemented, unit tested |
| Native protocol message builder/parser | implemented, Haiku tested |
| Method add-on | compiles to `RimeMethod.so`; not loaded into input_server yet |
| Engine service | compiles; defaults to unavailable; fake engine for tests |
| librime adapter | written behind a compile-time guard; not compiled |
| Candidate window, preferences, storage, HPKG | not implemented |

## Decisions

- `docs/adr/0005-ui-ownership.md` (approved exception: UI may live in the
  engine or a dedicated UI process; inline is protocol-only)
- `docs/adr/0001-thin-addon-and-engine-process.md`
- `docs/adr/0002-ipc-protocol.md`
- `docs/adr/0003-key-mapping.md`
- `docs/adr/0004-composition-transaction.md`

## Known gaps (must be closed before G2/G3)

- Real input_server event ownership and add-on hot-unload behaviour have
  not been exercised on the target.
- `B_KEY_DOWN` field semantics are implemented from the Haiku source
  revision in `docs/dependencies.lock`; they still need a recording harness
  on the target for US/non-US layouts, AltGr, dead keys and key repeat.
- Focus loss has no public per-view signal. The add-on listens for the
  client's STOPPED message and deactivation only; cross-window commit
  safety and password-field behaviour remain open G2 gates.
- Candidate window, location display, menu actions beyond preferences and
  the real engine are not present.
