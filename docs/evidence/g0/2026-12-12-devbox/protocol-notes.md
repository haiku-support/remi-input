# Haiku input protocol notes (source revision a116e0ca)

Repository: `https://github.com/haiku/haiku`
Commit inspected: `a116e0ca14229b85b540230f44a94d12e9668106`
(2026-12-11). Local copies were downloaded under `build/ref/` during this
run and are not part of the source tree.

## BInputServerMethod / ownership

- `InputServer::EnqueueMethodMessage` adds the message to `fMethodQueue`
  under a lock; on `B_OK` the queue owns the message, on failure the caller
  must delete it. Implemented accordingly in `_EnqueueActions`.
- `InputServer::_FilterEvent`: `B_SKIP_MESSAGE` removes the event;
  `B_DISPATCH_MESSAGE` with an empty out-list keeps the event. The add-on
  therefore returns `B_DISPATCH_MESSAGE` to pass a key and uses
  `EnqueueMessage` for its own IME events.

## CHANGED

`BTextView::_HandleInputMethodChanged` (TextView.cpp):

- requires `FindString("be:string")`; empty string is allowed;
- `be:confirmed` true means the text is committed; the inline text is
  removed first and the confirmed bytes are fed through `KeyDown`;
- `be:selection` is read as two `int32` values and used as **byte**
  offsets (`SetSelectionOffset`, `SetSelectionLength`);
- `be:clause_start` / `be:clause_end` are read as parallel arrays until
  one is missing; the current BTextView does not visually use them;
- `be:inline_only`/`be:translated` are handled by `InputServer` for
  non-IME-aware views (not used by this tree yet).

## STARTED / STOPPED / location

- STARTED needs `be:reply_to` (`BMessenger`) before CHANGED is meaningful;
  otherwise BTextView ignores CHANGED.
- `BTextView::_CancelInputMethod` sends `B_INPUT_METHOD_EVENT` STOPPED to
  the method's `be:reply_to` messenger; the add-on must treat this as a
  cancellation, not as a commit.
- On LOCATION_REQUEST, BTextView replies to the method with
  `be:location_reply` (BPoint array) and `be:height_reply` (float array),
  one entry per UTF-8 character. The parser bounds the array and rejects
  non-finite values; the arrays are not yet consumed by a candidate window.

## Keyboard device fields

`KeyboardInputDevice.cpp` adds `"key"` (HID usage id), `"raw_char"` (low 7
bits of the unmodified keymap char), `"bytes"` (UTF-8 produced text),
`"modifiers"` and `"be:key_repeat"`. `Keymap.cpp` confirms keymap tables
are indexed by the HID-style keycode. These semantics drive ADR 0003.

## Gaps

- Focus loss is not delivered as a per-view public signal to the method;
  only client STOPPED and `MethodActivated(false)` are available.
- No public password-field attribute was found; must be treated as an
  explicit limitation until G2 tests prove otherwise.
