# Native Free Duel controller

Build and test from the checkout root with Python 3.12 or newer and a C++17 compiler.

```sh
python3 tcg2005/fetch.py
make -C tcg2005 -j4 test
```

## UI contract

Keep the `Catalog` alive while using `Controller(catalog, scripts, first, second, seed)`.
Provide ordered decks and a nonzero Core seed. Construction runs to the first choice.
Serialize calls on one thread. The separate low-level `Duel` API remains available for rules tests.

* Call `view(player)` for a value snapshot. Player numbers are absolute, 0 and 1.
  Draw `turn`, `phase` (a Core `PHASE_*`), `turnPlayer`, and both entries of `players`.
  Each side has LP, a hand, five monster slots, five Spell/Trap slots, a Graveyard
  and counts for the Main Deck, Fusion Deck and banished cards.
* Hand and Graveyard vectors use Core sequence order. On the field, position zero
  means empty. A hidden card has code and stats zero. Opposing set cards retain
  only their position. Opposing hands have the right length and blank entries.
  Neither deck order is exposed. Look up visible passcodes in the generated catalog.
* Only `actor` sees choices, including during the other player's turn. Render each
  label and optionally highlight its `zone` (player, `LOCATION_*`, zero-based sequence).
  A place choice points to an empty slot. Position choices carry a `POS_*` value.
  Cancel local highlighting freely. Send `submit(player, choice.id)` once to commit.
  Treat IDs as opaque 64-bit values. Invalid, stale or wrong-player submissions
  return false without consuming the decision. Refresh the snapshot after success.
* A present `result` replaces the actor and choices. Winner 2 means a draw.
  Surface exceptions and discard the session on a Core or protocol error.
  The decoder covers the starter decks, including a single tribute, target or
  hand-limit discard. Unsupported prompts and multi-card selections raise errors.

## What the pinned engine taught us

Core v11 can keep processing after `MSG_WIN`. Stop at the result and query the
field there. Query buffers expire on the next query. Spell/Trap positions can be
combined facing masks. Attack targets can contain a face-down card's actual
passcode, so labels use slot references. Only empty optional chain windows pass
automatically. A full monster row changes the single-tribute response encoding.
The host suite exercises both encodings, the two-turn trap sequence and a turn-six win.
