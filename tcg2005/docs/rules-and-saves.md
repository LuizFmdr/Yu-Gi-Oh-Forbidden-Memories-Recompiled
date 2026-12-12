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

The selection uses host symlinks and leaves the downloaded tree untouched.
No external scripts are tracked. A future client must select the historical
directory explicitly or stage the same mapping when packaging. Other errata,
priority, damage timing and token producers remain unverified.
