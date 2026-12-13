# Native porting log

## 2026-12-12 · Classic Android campaign

[Build and play the campaign](README.md) with the port and a US disc.
The earlier touchscreen app is now a controller test harness.

- The classic port owns the story, save, collection, pre-duel shuffle and 80 staged
  card textures. The [adapter](../src/pc/cards/tcg_duel.c) starts a match after
  the entrance, projects the filtered player view into classic card objects and
  returns the result to the existing outro and rewards. Keep the camera on the
  player's side so a CPU turn cannot expose the rival's hand.
- Main Deck IDs and mod identities are different. Resolve the latter against
  the current load order. The same catalog generates Build Deck limits and the
  rules engine's validation table. The first six cards fit by using an unused
  rival hand display slot. The Fusion Deck comes from chest ownership.
- The [replay checks](test_campaign_android.py) start fresh and use ordinary game
  inputs through both branches of Simon's duel. In this Core version a Life
  Point victory has reason 1 and a deck-out has reason 2. Misreading that byte
  changes the rank adjustment even if the winner and story scene look right.
- A headless Android test process has no SDL Activity. Skip picker records in
  that process. Keep the normal document picker for the installed app.
- Card availability, historically accurate behavior and artwork are separate
  work items. The editor successfully loaded the full library using the verified
  US disc. Long names can be compressed on the original plates.

## 2026-12-12 · First live touchscreen duels

[Android Free Duel](docs/android.md) now runs the same controller and CPU as the native tests. I kept the opt-in app separate from the classic launcher and the scripted demo. This lets us test the Android interaction and engine without reading any retail files. The build and test instructions cover both the live app and the UI fixture.

* On Android 14 ARM64, I summoned Avian, set Torrential Tribute, went Home on the opponent's summon and reopened the app. Back canceled the selection and then paused the game. I resumed, passed once, then activated on the next summon. Both rows cleared and each Graveyard held two cards. Ending the following turns without defending produced a repeatable defeat on turn 8. Starting a fresh CPU match from the menu produced a first-seat win on turn 9.
* The decision owner and turn owner differ during a trap response. Scheduling the CPU based on whose turn it is would skip the player's response. Schedule only while a live nonterminal board has no human choices, and cancel pending ticks when leaving the table.
* A common prefix made four opening cards look identical on the hand rail. Preserve whole trailing words where possible, show ATK and DEF, and keep the full name in the inspector and accessibility label. The emblems are original drawings. No scans or retail artwork were used.
* Keep the engine's directory layout independent of Android packaging. The local pack uses ordinary files, a digest, a disposable staging directory and a same-directory rename. Tests rejected missing and truncated input, recovered after interrupted extraction, and started a duel after retrying on Android. The same pattern can be tested with synthetic assets for future PC disc importers. A pack checksum establishes which bytes were built. It cannot validate ownership of a disc.
* The APK's own tests replay the manual game and both seeded finishes, in addition to the native tests. We separately checked the packaged DEX and asset lists for flavor isolation. The UI fixture contains no native libraries or data pack. The live APK contains no fixture session.
* Activity recreation still discards a live match. Neither the player profile nor the optional retail-disc path is connected to the standalone app. A useful next step is to test a profile-backed deck made only from supported cards, then admit new effects one prompt type at a time.

The local debug APK tested on `Resizable_Experimental_API_34` had SHA-256 `1d8edf56e08e5cfa62d532623642d2c0fcdb8778d851e1f0da018372fe6786bd`. APK hashes can differ with the signing key. The data pack SHA-256 was `b1c1ca5d75e0060efbd671379f60ad46fbc0d31ea4d2a6d01974f6fbd5a16158`.

## 2026-12-12 · Checking rules and saves on Android

The controller and [rules and saves](docs/rules-and-saves.md) changes ran together on macOS ARM64 and an Android 14 ARM64 emulator. The shared [script selector](catalog.py) maps each logical script name to a source file. The Android [test payload](android_test_payload.py) streams ordinary files under those names, so absolute host symlinks never reach the emulator.

* The same Fusion Monster was an invalid Brain Control target with the default script and a valid target with the 2005 selection. The historical test charged 800 LP and returned the monster at the End Phase. Keep this comparison as a check that packaging picked the intended code.
* Tribute and Polymerization scenarios passed with and without the required materials. Scapegoat created four tokens. Its four helper records are outside the 1,843 release rows and cannot enter decks or inventories.
* A synthetic collection and both saved builds reloaded, then started a duel. Aborting a replacement write after 32 bytes preserved the previous profile. The synthetic classic save was unchanged. This tests native file handling in a disposable directory. Android app storage, process recovery and the player's disc remain separate checks.
* These tests use the engine directly. New prompt types still need to pass through the player-facing controller before those cards can join the interactive decks.

## 2026-12-12 · Full starter duels on two platforms

The [controller and CPU implementation](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/tree/00c24ca9b707856515738d7810ab34b8368c5d9c/tcg2005) for [#1](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/issues/1) and [#4](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/issues/4) was tested at that commit on macOS ARM64 and the Android 14 ARM64 emulator using NDK r29. Both runs initialized 1,820 allowed cards, passed the opening trap and battle scenarios, and produced the same two CPU results.

| Seed | Winner | Turn | Decisions |
| --- | --- | --- | --- |
| `20051231` | First player | 9 | 47 |
| `3` | Second player | 8 | 42 |

* Fix the shuffle algorithm as well as the seed. Standard library implementations can choose different shuffle sequences. These two games are useful regression cases for future clients.
* Feed the UI and the CPU the same player-specific view. It hides the opponent's hand and set card identities. A tap must carry its original choice ID so a delayed tap cannot answer a later prompt.
* Follow the [controller interface](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/blob/00c24ca9b707856515738d7810ab34b8368c5d9c/tcg2005/docs/controller.md) when connecting the Android board. These runs used a native test executable and the two starter decks. Live touch controls, additional prompt types and retail media still need separate checks.

## 2026-12-12 · First card import and native tests

### What worked

* The [Android release](https://github.com/krystalgamer/Yu-Gi-Oh-Forbidden-Memories-Recompiled/releases/tag/v0.3.0) already has a disc picker and mod importer. A data mod is enough to test collection changes immediately. The upstream [mod format](../notes/more-cards.md) saves added cards by identity. The preview uses the eight-digit TCG passcode in each key. A runtime slot such as 723 can change when another mod loads first.
* We compiled YGOPro Core API 11 with the Lua revision pinned by its own submodule. Lua must be compiled as C++ with the core's configuration. On Android, the core's own NDK build produced an ARM64 shared library. The test binary and library both have 16 KiB load alignment. The test uses the C API and needs no PS1 memory layout.
* A first turn starts with five cards each and a draw for player one. The engine asks about chains even with zero available responses. A client can pass those windows automatically. It must preserve the player's choice when a valid response exists.
* A deterministic test gave player one a Normal Summon and a set trap. Player two could Special Summon Cyber Dragon only after the opponent had a monster. The opponent declined the trap, then activated it on a subsequent Normal Summon. The engine cleared both monster zones and put two cards in each Graveyard.
* Five Python tests passed, including a ZIP install through the same [C importer](../src/pc/mods/import.c) used by Android and validation with the FM Editor's synthetic game data. The editor warns that the name of Gazelle the King of Mythical Beasts will be squeezed on the nameplate. We kept the full name.
* Both Apple Silicon and the Android 14 ARM64 emulator initialized all 1,820 allowed entries in batches. This proves the selected scripts loaded. It says little about whether every interaction follows its 2005 ruling. The emulator ran a native test executable. The complete Android game, a physical phone and retail saves have not been tested here.

### Where the data came from

1. A single [YGOPRODeck API](https://ygoprodeck.com/api-guide/) query for first TCG dates through 2005 returned 1,845 rows. The checked-in [snapshot](data/releases.csv) contains just numeric identities and dates. Dates are a working filter, subject to corrections for regional releases and promotions. Use the committed snapshot for reproducible builds.
2. Four non-playable World Championship prize cards were removed. A cross-check against the [Project Ignis GOAT list](https://github.com/ProjectIgnis/LFLists/blob/master/GOAT.lflist.conf) found two omissions confirmed by Konami, [Change of Heart](https://www.db.yugioh-card.com/yugiohdb/card_search.action?cid=4860&ope=2&request_locale=en) and [Anti-Spell Fragrance](https://www.db.yugioh-card.com/yugiohdb/card_search.action?cid=5008&ope=2&request_locale=en). The [Starter Deck release](https://www.db.yugioh-card.com/yugiohdb/card_calendar?dd=29&mm=3&mode=1&ope=1&page=1&request_locale=en&rp=99999&sess=1&sort=1) also corrected the year for Summoned Skull.
3. [Project Ignis BabelCDB](https://github.com/ProjectIgnis/BabelCDB) supplies numeric game data and names for the local build. The engine treats nearby aliases as alternate printings. Barrel Dragon required a separate correction. Some distant aliases are distinct cards with a shared deck limit. Collapsing the Harpie Lady variants into one script would discard their effects.
4. The [October list](https://yugipedia.com/wiki/October_2005_Lists) matches the [historical counts](https://omega.duelistsunite.org/banlist-timeline/2005-10-01) of 23 forbidden, 46 limited and 10 semi-limited. The 1,843 entries include forbidden cards for reference. The validator rejects them. The [retail table](../notes/card-catalog.csv) matched 421 by passcode or a unique name without a password. Treat the 1,422 unmatched records as candidates until alternate names have been reviewed.
5. The preview includes only the 137 unmatched Normal Monsters. Their artwork and models come from similar disc cards at runtime. No new illustrations, original effect text, retail files or engine binaries go in the ZIP. The next task for the preview is to try a real purchase, duel, save and reload in a test slot.

To investigate data changes, fetch a fresh response once, then inspect the diff before accepting it. Keep the download in the ignored build directory.

```sh
curl -fsSL 'https://db.ygoprodeck.com/api/v7/cardinfo.php?startdate=1999-01-01&enddate=2005-12-31&dateregion=tcg_date&misc=yes' -o tmp/tcg2005/input.json
python3 tcg2005/catalog.py --refresh tmp/tcg2005/input.json
git diff -- tcg2005/data/releases.csv
make -C tcg2005 test
```

### Historical accuracy and distribution

The GOAT preset supplies a starting point for mechanics. The October list and December cutoff are separate. [Konami's Time Wizard guidance](https://www.yugioh-card.com/en/play/alternate_format_tournaments/time-wizard/) also calls for the rules and card behavior from the selected date. Today's official scripts can have later errata. Add regression cases before selecting a historical replacement. Generated tokens and other helper records may require data outside the deck whitelist. Keep those records separate from deck eligibility.

Keeping player-supplied media local is one part of the distribution review. No combined application has been published. The [dependency pins](fetch.py) are for local development.

* The [port's license](../LICENSE) covers specified PC port files. It excludes the upstream decompilation, original game and game data. Keep the player's disc, assets and saves local.
* [YGOPro Core](https://github.com/edo9300/ygopro-core/blob/e7f3e9b461c09c1aca63a291883bb33ac21d6f58/LICENSE) and [CardScripts](https://github.com/ProjectIgnis/CardScripts#copyright-notice-and-license) identify AGPL version 3 or later. The local build collects the upstream notices and license in `assets/notices.txt`. Review the licensing of the whole application and the corresponding source requirements before offering any binary.
* [Lua](https://www.lua.org/license.html) uses the MIT license. The build collects the copyright and permission text from the exact Lua revision's header.
* [BabelCDB](https://github.com/ProjectIgnis/BabelCDB) supplies local display names and numeric attributes. I did not establish redistribution terms for those records from the repository documentation. Check that use, the release-date data and any branding separately before release. The APK includes neither card descriptions nor art.

### Applying this to Power of Chaos

For **Yugi the Destiny**, **Kaiba the Revenge** and **Joey the Passion**, there is no assumption that a PC disc has the same format, loader or license as this project. None of those discs has been inspected.

* Reuse the date filter, deck checks, engine message handling and scripted tests. Give each title its own release profile and player-owned data directory. Use passcodes to relate cards across releases when present.
* Start with an inventory of the user's media and supported versions. Record only file names, sizes and hashes in a compatibility manifest. Keep local imports and saves out of version control. Never overwrite the original installation or shared PC progression.
* Prototype a read-only importer with synthetic files first. Exercise incomplete imports, a second import, interrupted extraction, Android storage limits and a clean uninstall. Load assets locally only when the player has supplied them and the format is supported.
* A Windows executable alone does not supply a native ARM64 interface. Establish which source is available for adaptation and what must be implemented independently. Test one original Android duel screen before committing to the other titles. No Power of Chaos port is part of this milestone.
