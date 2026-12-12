# ADR 0002: Local IPC protocol

- Status: accepted, implemented and unit tested
- Date: 2026-12-12

## Frame

All integers are little endian. One frame is at most 256 KiB + 48 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `'H','R','I','M'` |
| 4 | 2 | protocol version (currently 1) |
| 6 | 1 | message type |
| 7 | 1 | flags (`reply`, `urgent`) |
| 8 | 8 | request id (per client, monotonic) |
| 16 | 8 | engine generation |
| 24 | 8 | method activation generation |
| 32 | 8 | session token (engine allocated) |
| 40 | 4 | payload length |
| 44 | 4 | reserved (must be ignored, currently 0) |
| 48 | n | payload |

The decoder rejects bad magic, unknown types, unsupported versions,
inconsistent lengths, oversized payloads, trailing bytes and invalid
UTF-8. Booleans must be exactly 0 or 1. `Encode` and `Decode` are pure
functions (`src/common/Wire.cpp`) and are fuzzed through the unit suite's
malformed cases.

## Messages

- `Hello` / `HelloReply` – engine version, readiness, generation.
- `Key` / `KeyReply` – sequence, keysym, Rime modifier mask, release flag;
  reply carries consumed, commit and a bounded snapshot (preedit, menu,
  status).
- `Activate` / `Deactivate` / `Ping` / `Shutdown` – pong with error code.
- `Status` – reserved, currently not implemented.

Snapshot strings are bounded (preedit 4 KiB, commit 4 KiB, 512 candidates,
candidate text/comment 1 KiB, select keys 256 B, schema id/name 128/256 B).
Composition offsets are byte offsets; the codec clamps them to UTF-8
boundaries on both encode and decode. This matches librime's
`RimeComposition` (byte offsets, verified in `composition.cc`) and
`BTextView`'s byte-based inline offsets.

## Ordering and generations

- Every key is a separate synchronous request; input order is preserved by
  input_server and by the single engine looper.
- Engine restarts increment the generation. Replies with another
  generation are discarded (`kStale`).
- Method activation increments the method generation. Replies with another
  method generation or session token are discarded.
- Candidate clicks and paging (not implemented yet) must carry the snapshot
  generation and must never use an index from an older snapshot.

## Failure policy

- Timeout is final for that key: cancel the visible composition, drop late
  replies, pass the original event once, log only an error code/counter.
- No automatic replay of a key or a commit. Recovery creates a new engine
  generation and session only after a successful Hello.
- `EnqueueMessage` failure aborts the transaction locally; the code never
  pretends a commit was delivered.

## Why not raw BMessage fields

A typed frame gives fixed-width integers, explicit bounds, versioning,
request/generation correlation and the same tests on Linux and Haiku. The
BMessage is only an envelope (`payload` raw data), not the protocol.
