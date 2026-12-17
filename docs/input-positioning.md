# Candidate positioning

## Inline clients

For clients that support `B_INPUT_METHOD_LOCATION_REQUEST` (BTextView and
native text controls), the add-on returns the caret points to the engine.
`CandidateWindow::_Place()` places the panel below the first caret point
(`anchor.y + lineHeight + 4`) and flips it above only when it would leave
the screen. It selects the screen that contains the anchor, so a
multi-monitor caret is handled without hard-coded coordinates.

## System Bottomline fallback

Terminal, Falkon and other clients that do not implement the input-method
protocol use input_server's `BottomlineWindow`. That window is created and
positioned by input_server itself; its location is a system implementation
detail (currently the lower part of the screen, 350x16). The public
`BInputServerMethod`/`BInputServerFilter` API does not expose the client's
caret or allow the add-on to move that window.

The add-on can place its own candidate panel below the location reported by
the Bottomline fallback, but it cannot move the Bottomline itself or make a
non-IME-aware client report the real text caret. Doing that would require
an input_server patch or client-side support, which the project does not
treat as a portable add-on feature.
