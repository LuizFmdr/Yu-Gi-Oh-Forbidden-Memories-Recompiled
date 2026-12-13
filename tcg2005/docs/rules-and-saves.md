# Porting log · December 2005 rules and saves

## 2026-12-12 · Host engine checks

Run from the checkout root with Python 3.12 and the host toolchain in the
[build notes](../README.md). No disc, Android build or save is needed.

```sh
python3 tcg2005/fetch.py
make -C tcg2005 -f test_rules.mk -j4 rules
make -C tcg2005 -j4 test
```

[The scenarios](../test_rules.cpp) use the pinned core, legal 40-card decks,
seed `20051231` and real engine prompts. Move events identify the cards and
source/destination zones. Core queries check final counts. The starting point
is [Official Rulebook v5.0](https://ms.yugipedia.com/2/25/Rulebook_v5.0.pdf)
([file dated August 15, 2005](https://yugipedia.com/wiki/File%3ARulebook_v5.0.pdf?page=17)).
The GOAT preset supplies mechanics. The release snapshot and October list
determine deck eligibility separately.

* **Tribute Summon** (p. 22). Summoned Skull `70781052` is absent from the
  Normal Summon choices on an empty field. The protocol accepts indices, so
  the test also sends an out-of-range choice and verifies `MSG_RETRY` and an
  unchanged hand and field. With Avian in play the next turn, the core offers
  Summoned Skull but still excludes Blue-Eyes `89631139`. Avian goes to the
  Graveyard, Skull enters the field and the Normal Summon is spent.
* **Fusion** (pp. 10–12). Polymerization `24094653` uses Avian `21844576`
  on the field and Burstinatrix `58932615` in hand for
  [Flame Wingman](https://www.db.yugioh-card.com/yugiohdb/card_search.action?cid=6344&ope=2&request_locale=en)
  `35809262`. The Fusion Deck empties, Wingman occupies one Monster Zone,
  and both materials and the Spell go to the first player's Graveyard.
  The second Graveyard stays empty. Removing either Burstinatrix or the Fusion
  Deck target prevents activation.
* **Scapegoat** `73915051`. The [October 3, 2005 card record](https://www.pojo.com/yu-gi-oh/COTD/2005/2005Oct/03.shtml)
  and [Konami entry](https://www.db.yugioh-card.com/yugiohdb/card_search.action?cid=4818&ope=2&request_locale=en)
  agree on four defense tokens and the Tribute Summon restriction. All four
  arrive face up. The following turn Avian is summonable but Skull is still
  unavailable. The pinned script requests `73915052` through `73915055`.
  They are zero-limit lookup rows in `duel.tsv` only. The snapshot, preview
  and list of 1,820 eligible cards exclude them. The deck test also rejects
  Stardust Dragon `44508094`, released after the cutoff.

### Passcode exception · Brain Control `87910978`

[The June 17, 2005 record of TLM-EN038](https://www.pojo.com/yu-gi-oh/COTD/2005/2005June/17.shtml)
allowed taking a face-up opposing monster. [Konami's database](https://www.db.yugioh-card.com/yugiohdb/card_search.action?cid=4803&ope=2&request_locale=en)
lists the June 1, 2005 printing but displays the updated text, which limits
targets to monsters that can be Normal Summoned or Set.

The pinned default script offers Brain Control against Avian and excludes
face-up Wingman. **The default script directory still has that mismatch.**
The rules test repeats the same Fusion using [a temporary script selection](../test_rules.py).
[The catalog](../catalog.py) links the pinned pre-errata script `c511002995.lua`
under `official/c87910978.lua` in that directory. Only the implementation changes.
The active player's passcode remains `87910978`. The core accepts Wingman,
charges 800 LP, moves control to the opponent and returns it in the End Phase.

The host tests use symlinks, leaving the downloaded tree untouched. The
[emulator runner](../test_android.sh) stages actual files with the same logical
names. It compares both script trees and uses the historical selection for
the CPU and profile tests. An app must select the same mapping when packaging.
No external scripts are tracked. Other errata,
priority, damage timing and token producers remain unverified.

## 2026-12-12 · TCG-only profile v1

Run the [profile tests](../test_profile.cpp) independently after fetching, or run
all three targets together.

```sh
make -C tcg2005 -f test_rules.mk -j4 profile
make -C tcg2005 -f test_rules.mk -j4 test rules profile
```

[Profile](../profile.h) stores one player's owned counts and named deck lists.
The caller supplies an existing private TCG directory. Only `tcg2005.profile`
is used there. There is no classic save reader or writer, automatic migration,
campaign reward logic or Android screen integration.

* **Format.** Tab-separated fields, LF endings, an initial `TCG2005` and version
  `1` on the same line, then a `collection` line. Each owned card has an
  eight-digit passcode and a positive 32-bit unsigned count. Zero copies means
  the row is absent. A `deck` line with a unique name starts each list, followed
  by one `main` and one `fusion` line with ordered passcodes, one field per
  copy. An empty Fusion Deck has just the tag. The final `end` line is mandatory.
  Disc IDs, script IDs and temporary mod slots have no place in the file.
* **Validation.** The native catalog enforces the December pool, pile placement,
  shared alias limits and [October restrictions](../data/october-2005.txt).
  A player may collect a forbidden card but cannot play it. Tokens cannot be
  owned. Within each build, every copy must be owned by exact passcode. Other
  saved builds may reuse the same copies. Rulebook v5.0 (pp. 3–5, 12) requires
  at least 40 Main cards and keeps Fusion cards separate. The tests reload
  40/1 and 61/16 builds and start a real host duel with them. No Side Deck
  or match play is modeled.
* **Failure handling.** `Profile::load` reports a missing profile.
  `Profile::read` parses and validates a new value before the caller replaces
  its current one. Duplicate entries, unknown versions, invalid counts, bad
  passcodes, incomplete piles, truncation and trailing data fail. Saving
  validates first, refuses an unrecognized header, writes and syncs a private
  sibling file, closes it and atomically renames it. A test caps the process's
  file size at 32 bytes during a replacement. The failed write leaves the old
  bytes readable and no temporary file behind. A separate synthetic classic
  save sentinel remains unchanged. Power-loss recovery on Android is untested.

### Retail identities

The catalog produces `tmp/tcg2005/retail.tsv` from the
[existing disc index](../../notes/card-catalog.csv). Each row pairs a disc ID
with an eight-digit passcode, `unmatched` or `ambiguous`. An exact password
takes priority. Only a passwordless row can use a case-insensitive exact name.
Both directions must be unique. Ambiguity stops preview generation after the
report is written. The current 722 rows yield 421 unique matches (409 passwords,
12 names), 301 unmatched and no ambiguities. These counts describe disc rows.
There are 1,422 TCG entries without disc matches.

`retailInventory` converts explicitly supplied counts into a new inventory.
It rejects an unknown, unmatched or ambiguous request, including cases where
some other rows matched successfully. Tests use synthetic counts for disc
IDs 1, 132 and 703, plus simulated collisions. The passwordless entry 703
resolves to `76232340`. Disc ID 132 becomes `00032864` with its zeros intact.

### Optional player-owned disc check · pending

1. Back up the player's local data. Use a disposable test slot and the player's
   own US `SLUS-01411` image. Follow the [preview instructions](../README.md#try-the-preview)
   to enable the local Normal Monster preview and restart.
2. Record the test slot's Star Chips and Avian count. Buy `21844576` in the
   Password shop for one chip. Check the new count and price, add the card
   to the test deck and complete a classic duel.
3. Save in the test slot, leave the preview enabled, restart and reload.
   Verify the card identity, deck and inventory after accounting for duel
   rewards. Check that any separate TCG profile is byte-for-byte unchanged.
   Keep the image, saves and generated assets local.

This checks preview persistence under the classic rules. The native profile
tests do not establish that a retail purchase, duel or reload works on device.
