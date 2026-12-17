# Symbol mapping audit

The add-on does not own a second symbol table. A key is parsed from the
Haiku `B_KEY_DOWN` message, mapped by `src/platform/haiku/KeyMapper.cpp` to
the character produced by the active keymap, and passed to Rime. The
punctuation decisions therefore live in the locked rime-ice schema.

## Chinese punctuation

`rime_ice.schema.yaml` imports the half/full-shape tables from
`default.yaml`:

| Key | Half shape | Full shape |
|---|---|---|
| `,` | `，` | `，` |
| `.` | `。` | `。` |
| `:` | `：` | `：` |
| `;` | `；` | `；` |
| `?` | `？` | `？` |
| `!` | `！` | `！` |
| `(` / `)` | `（` / `）` | `（` / `）` |
| `<` / `>` | `《` / `》` | `《` / `》` |
| `[` / `]` | `【` / `】` | `「` / `」` (first candidates) |
| `\\` | `、` | `、` |
| `/` | **`/`** (upstream) | `／`, `÷` (candidates) |
| `^` | `……` | `……` |
| `_` | `——` | `——` |
| `` ` `` | `·` | `｀` |

The default `ascii_punct` switch is Chinese punctuation (`¥` state). Using
the menu item `中文/英文标点` switches to ASCII punctuation and disables the
half/full-shape substitutions. `全角/半角` selects the full-shape table.

## Symbols

rime-ice uses the **`v` prefix** for its symbol table, not `/`:

```text
vbd -> 、 。 「 」 『 』 【 】 ...
```

`/` is a punctuation key. This is why `/` does not open a symbol menu and
why upstream rime-ice maps it to an ASCII slash in half-shape mode.

Shift is handled from the character produced by the active keymap:
`Shift+/` is sent as `?` (not slash plus Shift), so Rime can map it to
`？`; `Shift+1` becomes `!`, and `Shift+;` becomes `:`. Shifted letters
keep their existing raw-letter-plus-Shift handling so the schema's
uppercase/inline-ASCII behavior is not changed.

## HaikuRime default

On startup the engine creates a user-editable default patch only when
`rime_ice.custom.yaml` does not already exist:

```yaml
patch:
  punctuator:
    half_shape:
      "/": ["、", "／", "/"]
```

Thus `/` in Chinese mode now shows a small candidate list instead of
silently committing an ASCII slash. The third candidate keeps the raw
ASCII slash available. A user's existing custom file is never overwritten.
The same behavior can be removed by deleting that custom file.

## Verified with the locked engine

```text
key `/`  -> preedit `、`, candidates `、`, `／`, `/`
key `\\` -> commit `、`
key `vbd` -> candidates `、`, `。`, `「`, ...
```

These results came from `tools/rime_smoke` against the installed
`/boot/system/data/rime-data` and are not a substitute for the full
punctuation/UAT matrix.
