# Qt non-IME-aware commit check (2026-12-15)

This check covers the path added by `dd5df41`: a native input method's
confirmed change must reach a client that does not implement Haiku's input
method protocol itself.

- Environment: Haiku hrev59866+101 x86_64 in the Docker/QEMU VM
- Installed package: `haikurime-0.0.1-4-x86_64.hpkg`
- Add-on: `/boot/system/add-ons/input_server/methods/RimeMethod.so`
- Client: Qt 6 `QLineEdit` (`Altimit Qt Input Test`)
- Input method: Rime, schema `rime_ice`

## Procedure

1. Focus the Qt line edit.
2. Send `nihao` through VNC.
3. Confirm the Rime bottomline shows `ni hao` and candidate `1 你好`.
4. Send `1`.

## Result

The Qt text-change log received exactly:

```text
text=<started>
text=你好
```

The Rime log recorded `result key=111 consumed=1 actions=1` while composing
and `result key=49 consumed=1 actions=2` for the committing `1`. The candidate
window and bottomline preedit are visible in `qt-preedit.png`; the committed
text is visible in `qt-commit.png`.

This confirms that the translated key event path works for a non-IME-aware
Qt widget. `BTextView`-based applications continue to use the normal
`be:string` path.

## Files

| File | Content |
| --- | --- |
| `qt-preedit.png` | bottomline preedit and candidate window |
| `qt-commit.png` | committed `你好` in the Qt line edit |
| `qt-input-test.log` | Qt `textChanged` log |
| `rime-keys-tail.log` | relevant Rime engine key results |
| `test-source/` | minimal Qt test client used for this check |
