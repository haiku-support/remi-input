# ADR 0001: Thin add-on and one engine process

- Status: accepted (project default), implemented as a skeleton
- Date: 2026-12-12

## Context

Linking librime, Lua and a dictionary database directly into the
input_server add-on is the smallest prototype, but a crash, a blocking
deploy, Lua code or dictionary I/O would take down system-wide input.
AGENTS.md §3.2 requires a thin add-on and a single engine process for the
first release, while allowing a direct-link CLI/spike for G1.

## Decision

1. `RimeMethod.so` is a native `BInputServerMethod` that only maps keys,
   performs bounded IPC, and drives the `B_INPUT_METHOD_EVENT` protocol.
2. `HaikuRimeEngine` is a native `BApplication` that owns the only Rime
   session and all maintenance operations.
3. Transport is `BMessenger` carrying one bounded, versioned wire frame.
4. A key request has a 50 ms total budget. The add-on never waits for
   deployment, engine startup or a lock. On timeout/unavailability the
   composition is cancelled and the original event is passed through once.
5. The engine is discovered by MIME signature
   `application/x-vnd.HaikuRime-engine`; a missing service means normal
   keyboard behaviour with retry backoff (1 s doubling to 30 s).

## Consequences

- Two processes and one protocol must be maintained; IPC must stay small.
- The engine can restart without reloading the add-on.
- The method generation and engine generation must be carried in every
  request so late replies cannot commit into a new transaction.
- Lua is still same-user code: process isolation limits crashes but is not
  a sandbox. This is documented rather than claimed as security.

## Alternatives considered

- Direct link in the add-on: rejected for the release architecture
  (failure domain), kept possible for a G1 CLI spike.
- One process per application: rejected (multiple sessions and user DB
  ownership conflicts; no public focus identity).
- D-Bus/X11 style bus: rejected (not native, extra dependency).
