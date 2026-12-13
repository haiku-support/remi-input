# Inline minimal baseline (headless engine)

Status: partial / not a G2 pass. Date: 2026-12-13.

## Configuration

- add-on sends STARTED/CHANGED/STOPPED only
- engine started with `headless` marker; candidate/toolbar windows disabled
- `hey -o application/x-vnd.HaikuRime-engine count of Window` -> `0`
- Rime session active; `engine_ping` ready

## Observed

Owner manual test (reported in chat):

- IME-aware editor: inline preedit OK
- Terminal: falls back to system Bottomline (expected for non-IME-aware view)

Automated harness test via VNC (`InputEventInjector`):

```text
vncdo ... click harness text area
vncdo ... type "nihao"
```

harness log:

```text
view opcode=2 string="n"   sel=0,1
view opcode=2 string="ni"  sel=0,2
view opcode=2 string="ni h" ...
view opcode=2 string="ni hao" ...
```

engine log:

```text
req=3 key=110 consumed=1 preedit=1
req=3 key=97  consumed=1 preedit=5
req=3 key=111 consumed=1 preedit=6
```

No candidate/toolbar window existed (engine window count 0).

## Limitations

- Not the full app matrix (StyledEdit/Tracker/WebPositive/Qt).
- VNC selected Rime via method state; automated Deskbar-menu selection not yet implemented.
- Candidate window and toolbar are intentionally disabled; this does not validate F04/F05/F07.
- VNC screen capture does not include engine-owned overlay windows; native `screenshot -s` is required for visual candidate assertions.
