# Native TCG controller

The classic campaign uses this controller through the [C interface](../classic.h).
See the [Android build and controls](../README.md) to play the campaign.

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
  Each side has LP, a hand, five monster slots, five Spell/Trap slots, a Field Spell,
  a Graveyard, banished cards and deck counts. The viewer can see their own Fusion Deck.
* Hand and Graveyard vectors use Core sequence order. On the field, position zero
  means empty. A hidden card has code and stats zero. Opposing set cards retain
  only their position. Opposing hands have the right length and blank entries.
  A search exposes only the choices offered to that player for the pending
  decision. Use card names for search results and keep internal sequence numbers
  out of the display. Look up visible passcodes in the generated catalog.
* Only `actor` sees choices, including during the other player's turn. Render each
  label and optionally highlight its `zone` (player, `LOCATION_*`, zero-based sequence).
  A place choice points to an empty slot. Position choices carry a `POS_*` value.
  Cancel local highlighting freely. Send `submit(player, choice.id)` once to commit.
  Treat IDs as opaque 64-bit values. Invalid, stale or wrong-player submissions
  return false without consuming the decision. Refresh the snapshot after success.
* A present `result` replaces the actor and choices. Winner 2 means a draw.
  Surface exceptions and discard the session on a Core or protocol error.
  The decoder covers the campaign decks, including two Tributes, Fusion Material
  selection, searches and hand-limit discards. Some prompts still raise errors,
  including selections that require more than two cards in a single response.

## Starter decks and CPU

Include `controller.h`, `starter_decks.h` and `cpu.h`. Link the corresponding
sources plus `controller_protocol.cpp`, `duel.cpp` and the pinned Core. Calling
`starterDecks()` gives the scripted trap opening. Pass a seed to shuffle both decks.

```cpp
using namespace tcg2005;
auto decks = starterDecks(20051231);
Controller game(catalog, scripts, decks[0], decks[1], 20051231);
// Call after each human choice or CPU step. Player 1 is the CPU.
auto stepCpu = [&game]() {
    auto snapshot = game.view(1);
    return snapshot.actor == 1 && game.submit(1, chooseCpu(snapshot));
};
```

The CPU uses the actor's snapshot alone. It prefers strong summons, waits for
the other side to have more monsters before using the trap and attacks weak or
unknown defenders. With both sides automated, seed `20051231` ends on **turn 9**
after 47 choices. Core reports an LP win for player 0. The test stops with an
error on an unsupported decision or after 1,024 choices without a result.

## What the pinned engine taught us

Core v11 can keep processing after `MSG_WIN`. Stop at the result and query the
field there. Clamp negative LP to zero for display. Query buffers expire on the
next query. Spell/Trap positions can be combined facing masks. Attack targets can
contain a face-down card's actual passcode, so labels use slot references. Only
empty optional chain windows pass automatically. A full monster row changes the
single-tribute response encoding.
The host suite exercises both encodings, the two-turn trap sequence and a turn-six win.
