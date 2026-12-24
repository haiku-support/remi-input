# haikurime 0.0.3 clean-boot VM verification

- Environment: Docker + QEMU/KVM, Haiku R1/beta6 hrev59866+101, 1280x800.
- Package: `haikurime-0.0.3-1-x86_64.hpkg`, installed with `pkgman`.
- The older user-level development add-on at
  `/boot/home/add-ons/input_server/methods/RimeMethod.so` was moved to
  `/boot/home/config/settings/AltimitR05/rime-dev-addon-backup/` before the
  reboot.  The active method after boot was the packaged
  `/boot/system/add-ons/input_server/methods/RimeMethod.so` (102784 bytes).
- The VM was powered off through Haiku's `shutdown` and restarted before the
  tests.  `input_server` and `rime_engine` were both running with fresh PIDs.

## Results

All four clients accepted the default rime-ice composition `nihao` and
committed the first candidate `你好` with key `1`:

| Client | Candidate window | Commit |
| --- | --- | --- |
| StyledEdit | anchored below the inline caret | pass |
| Terminal | system bottomline fallback | pass |
| Pe | system bottomline fallback | pass |
| WebPositive textarea | system bottomline fallback | pass |

StyledEdit reports a real caret location, so its candidate panel follows the
inline composition.  The other three clients use Haiku's non-IME-aware
bottomline fallback; the input and commit path still work.

## Known issue observed

When StyledEdit closed with an active `nihao` composition, the candidate panel
remained visible over the next application until the next key event.  The
engine and add-on both process cancellation, so this is likely a
snapshot/cancel ordering race rather than a lost cancel.  See
`stale-candidate-after-client-close.png`.  This evidence commit does not
change that path.

The `rime_engine` service also appears as a running application in the
Deskbar.  This is a separate cosmetic issue and does not affect input.

## Screenshots

- `stylededit-candidate.png`, `stylededit-committed.png`
- `terminal-candidate.png`, `terminal-committed.png`
- `pe-candidate.png`, `pe-committed.png`
- `webpositive-candidate.png`, `webpositive-committed.png`
- `stale-candidate-after-client-close.png`
