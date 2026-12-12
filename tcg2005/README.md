# TCG 2005 for Android

The target is single-player duels using the **December 31, 2005 TCG card pool** and the **October 1, 2005 Advanced Format list**. Classic saves and rules should remain available. This fork starts from [the original port](https://github.com/krystalgamer/Yu-Gi-Oh-Forbidden-Memories-Recompiled) at `7ed6244d1`.

Two pieces run independently today.

- **Card preview** adds 137 Normal Monsters to the existing password shop. The preview uses the original battle rules and placeholder visuals from the player's disc. It leaves opponent decks, drops and existing prices alone.
- **Native duel test** uses YGOPro Core on macOS and Android ARM64. Two fixed 40-card decks play a scripted opening through the second turn. It has no game screen or computer opponent yet.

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
make -C tcg2005 -j4 test
```

For the ZIP and searchable CSV alone, use `make -C tcg2005 cards` after fetching. Outputs in `tmp/tcg2005/` include `catalog.csv`, `tcg2005-preview.zip`, and `duel.tsv` (the compact table consumed by the native test). The ZIP contains just one manifest. The original port's build stays independent.

For Android, set `ANDROID_NDK_HOME` to an installed NDK directory. The following uses NDK r29 and an example ARM64 emulator serial. The runner requires an explicit emulator, transfers the native tests and supporting files into a fresh temporary directory, runs the tests, then removes that directory. It installs no APK.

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
| First interactive duel | Feed the two decks to a separate Free Duel mode. Show the current phase, hand, field and Graveyards. Let a player pick a summon, position, zone and trap response on a touchscreen. Reach a win or loss and return to the menu. | Next |
| Historical behavior | Test Tribute Summons, Fusion Deck and Polymerization, priority, damage timing, tokens, and pre-errata effects against 2005 evidence. Track exceptions by passcode. | Pending |
| Collection and AI | Keep separate TCG deck and collection data. Make the CPU choose only actions offered by the engine using the information it may see. Test starter decks, rewards and save round trips before enabling campaign play. | Pending |
| Android integration | Exercise import, pause, resume, storage and low-memory recovery with a local disc. Review source and asset permissions before deciding what can be distributed. | Pending |

The first integration should leave YGOPro in charge of duel state. The port can draw the board and turn touches into responses to the engine. Keep its classic duel code out of that loop to avoid two different answers to questions like whether a player has already summoned.
