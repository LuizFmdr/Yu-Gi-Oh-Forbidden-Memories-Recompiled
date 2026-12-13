# TCG 2005 in the classic Android campaign

The ARM64 campaign build uses the existing Android port, disc picker, title,
story, deck screen, 3D field, victory and defeat scenes, and collection.
The TCG controller takes over after the duel entrance in campaign and CPU
Free Duel. There is one launcher and no rules selector.

## Play

Open the game with a US Forbidden Memories disc image (SLUS-01411, raw BIN).
The image supplies the original graphics, music and story. It stays outside
the APK. Start a **new campaign in a separate save slot** and keep the bundled
December 2005 card pack enabled. An older deck can contain cards without a
2005 equivalent. The game checks the deck when a duel begins and returns
to Build Deck on confirmation if it cannot play that deck.

- Use the classic controls through the story and deck screen. Circle leaves Build Deck.
- In the Main Phase, move left or right to a playable card and press Cross.
  When several plays are legal, the card's menu opens. Choose **Attack** for
  a face-up Normal Summon or **Defense** to Set the monster face down. Special
  Summon, Activate and Set Spell/Trap appear when the card allows them.
- Use the D-pad to choose an action. Cross confirms it and Circle goes back
  to the hand. For placement, the hand moves aside. Move the cursor to an
  empty zone and press Cross to place the card.
- Outside the card menu, Circle highlights Pass, No, Cancel or End turn when
  available. Cross confirms. You can respond during either turn.
- Triangle hides the hand and pauses play for inspection. Browse with the
  D-pad and return with Triangle. You can inspect your own hand and Fusion
  Deck, the field and both Graveyards. Hidden rival cards stay concealed.
- The hand display shows up to six cards. Square turns the
  page for larger hands. Selecting a hand action also shows its card.

Use campaign saves between duels. Mid-duel emulator-style save states
cannot restore the native rules engine. Existing saves are not converted.

## Build

Use Python 3.12, curl, GNU Make, a C++17 compiler, zlib and the
[Android port toolchain](../notes/pc-build.md), including LLVM, JDK 17,
Android SDK, Build Tools and NDK r29. Run at the checkout root.

```sh
export ANDROID_SDK_ROOT="$ANDROID_HOME"
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/29.0.14206865"
python3 tcg2005/fetch.py
make -C tcg2005 -j4 campaign
```

Install `tmp/tcg2005/campaign/memories-arm64-v8a.apk`. It uses the port's
package `org.yfmredecomp.game`. Preserve existing data and use a matching
signing key if updating an installed copy. The standalone controller test
package `dev.tcg2005.board` is a separate development tool and is never
included in this APK.

## Scope of this build

The target is **December 31, 2005** with the **October 1 Advanced list**.
The catalog contains 1,843 records, of which 1,820 are eligible under the
list. The controller uses YGOPro Core's GOAT preset and a historical Brain
Control script. Loading an engine record does not establish that every
effect, timing ruling or user prompt works in the campaign.

- The campaign maps 421 original cards by identity and adds 1,422 cards.
  Find the eight-digit passwords in `tmp/tcg2005/catalog.csv`. Each addition
  costs 10 Star Chips at the Password screen. New cards reuse the disc's
  artwork and models. The original library retains 301 cards without a
  2005 match. Those cards and forbidden cards cannot enter Build Deck.
- The starter and 38 opponent decks use a tested subset of monsters, Spells
  and Traps. Duel Master K mirrors the player. Opponent decks and rank
  drops are adapted for the new rules. Rank statistics only approximate
  the original score. The story follows the original campaign.
- The classic deck screen holds 40 Main Deck cards. Owned Fusion Monsters
  go into a separate Fusion Deck up to their copy limits. The starter gets
  a Flame Wingman with Polymerization. There is no manual Fusion Deck editor.
- The catalog uses current card text in many places. Effect timing, errata,
  alternate win conditions and some complex prompts remain unverified.
  Unsupported choices can interrupt the duel and send you back to Build Deck.
  The field updates directly between decisions and skips some classic animations.
- Use this build for local testing. See the [porting notes](LEARNINGS.md)
  for source pins and distribution considerations.

## Tests

After fetching dependencies, run the host suite without a disc.

```sh
make -C tcg2005 -f test_rules.mk -j4 test rules profile campaign-test
```

The [campaign tests](test_classic.cpp) exercise the C boundary, opening hand,
inspection, a Fusion Summon, CPU decisions, invalid decks and four shuffled
games against each opponent. See [rules tests](docs/rules-and-saves.md),
[controller tests](docs/controller.md) and the
[standalone test harness](docs/android.md) for additional diagnostics.

For Android, set `ANDROID_NDK_HOME` to an installed NDK directory. The following uses NDK r29 and an example ARM64 emulator serial. The runner transfers the native duel, rules and profile tests into a fresh temporary directory on the specified emulator. It includes both script selections for comparison and removes the directory after the tests. It installs no APK.

```sh
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/29.0.14206865"
make -C tcg2005 -j4 android
tcg2005/test_android.sh emulator-5554
```

To run the [campaign replays](test_campaign_android.py), first build the campaign.
Point `MEMORIES_DISC` at the US BIN. The test runs the translated game in a
temporary emulator directory and checks both story branches, the chest
and Star Chip rewards.

```sh
MEMORIES_DISC="/path/to/SLUS-01411.bin" python3 tcg2005/test_campaign_android.py emulator-5554
```
