# TCG 2005 for Android

The target is single-player duels using the **December 31, 2005 TCG card pool** and the **October 1, 2005 Advanced Format list**. Classic saves and rules should remain available. This fork starts from [the original port](https://github.com/krystalgamer/Yu-Gi-Oh-Forbidden-Memories-Recompiled) at `7ed6244d1`.

**[Play Free Duel on Android ARM64](docs/android.md)** in a standalone local debug build. Choose a shuffled game against the CPU, practice a fixed opening, or watch a seeded match. The app uses two 40-card starters. The larger catalog is available to the engine tests. A deck editor and campaign are still pending.

Three other pieces can be tested independently.

- **Card preview** adds 137 Normal Monsters to the existing password shop. The preview uses the original battle rules and placeholder visuals from the player's disc. It leaves opponent decks, drops and existing prices alone.
- **Native duel test** uses YGOPro Core on macOS and Android ARM64. Two 40-card starter decks can play to a result under [computer control](docs/controller.md).
- **[Rules and profile tests](docs/rules-and-saves.md)** exercise Tribute Summons, Fusions, tokens, a historical card effect and saving a collection separately from classic saves.

See [porting notes](LEARNINGS.md) for the data sources, licensing questions, test results and lessons for the Power of Chaos PC titles.

## Try the preview

Use a separate test save. In the Android port, load your own US `SLUS-01411` disc image, open **Game → Mods → Import mod**, select `tcg2005-preview.zip`, enable **TCG 2005 - Normal Monster preview** and apply the changes. The game restarts. Use the Password screen to try these cards for one Star Chip each. That price is for testing.

| Card | Password | ATK / DEF |
| --- | --- | --- |
| Elemental HERO Avian | `21844576` | 1000 / 1000 |
| Elemental HERO Burstinatrix | `58932615` | 1200 / 800 |
| Elemental HERO Clayman | `84327329` | 800 / 2000 |
| Elemental HERO Sparkman | `20721928` | 1600 / 1400 |

The generated catalog lists all preview passwords. Keep the mod enabled when loading its test save. The ZIP has been checked with the project's importer and editor fixtures. Testing the in-game shop with a retail disc is still pending.

## Build and test

Run from the checkout root. The tested host has Python 3.12, curl, GNU Make, a C++17 compiler and zlib. Fetching verifies pinned sources and uses only the ignored `tmp/tcg2005` directory. No game files are needed for the tests.

```sh
python3 tcg2005/fetch.py
make -C tcg2005 -f test_rules.mk -j4 test rules profile
```

For the ZIP and searchable CSV alone, use `make -C tcg2005 cards` after fetching. Outputs in `tmp/tcg2005/` include `catalog.csv`, `tcg2005-preview.zip`, and `duel.tsv` (the compact table consumed by the native test). The ZIP contains just one manifest. The original port's build stays independent.

For Android, set `ANDROID_NDK_HOME` to an installed NDK directory. The following uses NDK r29 and an example ARM64 emulator serial. The runner transfers the native duel, rules and profile tests into a fresh temporary directory on the specified emulator. It includes both script selections for comparison and removes the directory after the tests. It installs no APK.

```sh
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/29.0.14206865"
make -C tcg2005 -j4 android
tcg2005/test_android.sh emulator-5554
```

## Implementation plan

| Milestone | How we will know it works | State |
| --- | --- | --- |
| Catalog and preview | Join passcodes to disc identities, apply the October list and import Normal Monsters through the existing mod loader. | Automated checks pass. Disc check pending. |
| Native duel | Load the pool, reject illegal decks and exercise an optional trap across two turns on both platforms. | Passed on macOS ARM64 and an Android 14 ARM64 emulator. |
| First interactive duel | Feed the two decks to a separate Free Duel mode. Show the current phase, hand, field and Graveyards. Let a player pick a summon, position, zone and trap response on a touchscreen. Reach a win or loss and return to the menu. | Passed in the standalone ARM64 app with both starters. |
| Historical behavior | Test Tribute Summons, Fusion Deck and Polymerization, priority, damage timing, tokens, and pre-errata effects against 2005 evidence. Track exceptions by passcode. | Tribute, Fusion, Scapegoat and Brain Control pass. Priority, damage timing and other errata remain open. |
| Collection and AI | Keep separate TCG deck and collection data. Make the CPU choose only actions offered by the engine using the information it may see. Test starter decks, rewards and save round trips before enabling campaign play. | Native profile and starter CPU pass. Profile UI, rewards and campaign testing remain open. |
| Android integration | Exercise import, pause, resume, storage and low-memory recovery with a local disc. Review source and asset permissions before deciding what can be distributed. | Local pack recovery, pause, resume and rematch pass. Classic launcher integration, process recovery, retail verification and distribution review remain open. |

The [native controller](docs/controller.md) owns each decision. The [Android board](docs/android.md) displays a filtered view and sends back one choice ID. It leaves the classic duel engine, disc picker and save files alone.
