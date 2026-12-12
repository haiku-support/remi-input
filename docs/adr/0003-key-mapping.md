# ADR 0003: Haiku key to Rime key mapping

- Status: implemented, target instrumentation still required
- Date: 2026-12-12

## Evidence

`src/add-ons/input_server/devices/keyboard/KeyboardInputDevice.cpp`
(Haiku master `a116e0ca…`, see `docs/dependencies.lock`) builds
`B_KEY_DOWN`/`B_KEY_UP` with:

- `"key"`: Haiku keycode (USB HID usage id; e.g. 0x04 = A, 0x50 = Left).
- `"raw_char"`: low 7 bits of the unmodified keymap character.
- `"bytes"`: UTF-8 text produced by the active keymap and modifiers,
  including dead-key composition; absent for unmapped keys.
- `"modifiers"`: `B_SHIFT_KEY`, `B_CONTROL_KEY`, `B_OPTION_KEY`,
  `B_COMMAND_KEY`, `B_CAPS_LOCK`, `B_NUM_LOCK`, plus left/right bits.
- `"be:key_repeat"`: repeat counter.

`raw_char` is only 7 bits, so for non-ASCII layouts it is not a character;
the produced `"bytes"` must be authoritative. `key` is required to
disambiguate navigation/function keys from control characters produced by
Control combinations.

## Rules

1. Command/Option-less printable ASCII: send the unmodified character
   (`raw_char`) plus Shift/Lock mask. Shift+1 therefore arrives as `'1' +
   Shift`, letting Rime apply schema punctuation rules, and CapsLock does
   not turn pinyin into uppercase input.
2. Non-ASCII produced text (dead keys, accented layouts): send the produced
   code point as the keysym; clear Shift/Lock and any layout modifiers.
   Latin-1 code points use their X11 keysym value, others use
   `0x01000000 | codePoint`.
3. AltGr / Control+Alt naming: if the produced text is printable and differs
   from `raw_char`, drop Control/Alt/Super; the character already includes
   them. If it is a control byte, fall back to `raw_char + modifiers`
   (Ctrl+C → `'c' + Control`).
4. Command (Super) combinations are never sent to the engine; Cmd+C/V/X/A,
   Cmd+Tab etc. always pass to the focused application.
5. Function, arrow, navigation, keypad and modifier keys come from the HID
   usage table. Keypad digits use the produced text when printable
   (NumLock on) and navigation keysyms when NumLock is off.
6. Modifier keys are mapped for bookkeeping but never consumed.
7. A key-up is consumed only if its matching key-down was consumed, so
   modifier state cannot get stuck and no key release is swallowed
   spuriously.

## Open points for G2

- The mapping must be recorded from a real input_server for US, German and
  French layouts, AltGr, dead keys, CapsLock+Shift, numpad and repeat.
- The exact `B_OPTION_KEY` versus AltGr behaviour on Haiku must be verified
  before claiming non-US layout support.
- `B_INPUT_METHOD_LOCATION_REQUEST` replies and candidate placement are
  parsed but not yet used by a candidate window.
