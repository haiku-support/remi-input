# ADR 0005: UI ownership may move; inline is protocol-only

- Status: accepted by project owner (2026-12-13)
- Scope: narrows the absolute wording of `AGENTS.md` §3.1 for UI windows only
- Supersedes: nothing; it records an approved exception, not a new default

## Context

`AGENTS.md` §3.1 places the candidate window in the engine process. The
owner has approved relaxing that absolute constraint: candidate/toolbar UI
may live in the engine or in another UI owner, provided it respects the
project's design principles and Haiku's design philosophy.

`AGENTS.md` §3.3 and §4.5 still define the behaviour: the candidate window
must not take focus, must follow the caret, must support selection/paging,
and must have an auditable lifecycle. Inline preedit is a protocol feature:
STARTED/CHANGED/STOPPED delivered to an IME-aware client. It does not
depend on which process owns a window.

## Decision

1. **Inline is add-on protocol only.** The add-on sends native input-method
   events; it does not draw inline preedit. No window is required for inline.
2. **The add-on does not own candidate/toolbar windows.** A UI fault must
   not be able to crash input_server. This preserves the fault-domain rule
   in §3.2 even when §3.1 is relaxed.
3. **Candidate UI may stay in the engine process** (current implementation)
   or move to a dedicated UI process later. Moving into the add-on requires
   a separate ADR with crash-containment evidence.
4. **Candidate UI is optional for the inline milestone.** A build that only
   commits text without a candidate list is a valid protocol test, not a
   product release.
5. **Bottomline/popup preedit is a fallback only.** System Bottomline is
   preferred for non-IME-aware clients; a custom popup or `be:translated`
   path needs its own ADR and compatibility evidence.

## Invariants for any UI owner

- `B_AVOID_FOCUS`, `B_ALL_WORKSPACES`, `B_WILL_ACCEPT_FIRST_CLICK`;
  call `Activate(false)` after showing.
- Explicit `Show`/`Hide` tied to transaction state, not only to snapshot
  arrival; hide on commit, cancel, STOPPED, deactivate, focus loss.
- Candidate snapshots carry generation/transaction and must be discarded
  when stale.
- Caret anchoring uses validated `be:location_reply` points/heights; flip
  above when below-screen; clamp to screen; no mouse-position fallback.
- No cross-process blocking in `Filter`; the 50 ms key budget remains.
- Candidate click/paging is bound to the current transaction and candidate
  snapshot; stale indices are ignored.
- Engine or UI-process failure must leave input_server and the keyboard
  usable.

## Consequences

- The current `CandidateWindow` and `ToolbarWindow` remain in the engine
  process for now, but they are not protected by §3.1 as an absolute rule.
- The next milestone is inline without candidate UI; this isolates protocol
  correctness from window lifecycle bugs.
- A future split into a dedicated UI process is allowed without reopening
  the engine/add-on boundary.
