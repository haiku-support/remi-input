# ADR 0004: Composition transaction

- Status: implemented and unit tested; target protocol run pending
- Date: 2026-12-12

## Protocol facts (Haiku `a116e0ca…`)

`BTextView::_HandleInputMethodChanged` requires `be:string` as UTF-8 and
interprets `be:selection` as byte offsets into that string. It inserts the
preedit, uses `be:confirmed` to commit, and feeds confirmed text through
`KeyDown` so special characters are handled. It expects a STARTED message
with `be:reply_to` before any CHANGED, and a STOPPED afterwards.
`InputServer` forwards non-IME-aware clients through `BottomlineWindow` or
the `be:inline_only`/`be:translated` branches. This tree does not use
`be:translated` yet.

## State machine

`src/platform/haiku/Composition.*`:

```
Inactive --Activate--> Idle
Idle --consumed preedit--> Composing (Started, Changed)
Composing --update--> Composing (Changed)
Composing --commit--> Idle (Changed confirmed, Stopped)
Composing --pass-through/failure--> Idle (Stopped)
Any --engine lost--> Recovering (Stopped)
Recovering --Hello ready--> Idle
Any --Deactivate--> Inactive (Stopped if composing)
```

Guarantees enforced in code and tests:

- No CHANGED without a preceding STARTED for the same transaction.
- Exactly one STOPPED per transaction, never duplicated.
- No commit after a cancellation, a stale engine generation or an invalid
  commit string.
- A commit with no visible preedit is sent as STARTED, confirmed CHANGED,
  STOPPED so the focused `BTextView` receives the text through its normal
  confirmed path.
- A client STOPPED message is honored silently (the client already removed
  the inline text); it is not echoed.
- Every transaction has a token; late responses from another token or
  generation are ignored by the caller.
- Offsets are validated as UTF-8 boundaries before use.

Clause offsets are optional in the protocol and are currently not produced:
the librime C API exposes the preedit and menu but no clause list. This is
recorded as a known gap, not hidden.

## Not yet verified on target

- Actual input_server event ownership/order for STARTED/STOPPED.
- Bottomline fallback with a real non-IME-aware BTextView.
- Focus crossing and password fields (public API has no reliable signal).
- Hot unload while a transaction is active.
