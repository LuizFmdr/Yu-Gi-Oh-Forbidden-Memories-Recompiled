# Standalone controller test app

For the game with the classic campaign, use the [Android campaign build](../README.md).
The following instructions are for testing the controller in isolation.

**TCG 2005 · Free Duel** is a standalone Android ARM64 debug app for [#6](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/issues/6). It plays through YGOPro Core using two [40-card starter decks](../starter_decks.cpp), a landscape touchscreen and original vector symbols. It has no network permission and uses no retail media. The classic launcher, disc picker and save files stay separate.

## Build and run

Start at the repository root with Python 3.12, curl, GNU Make, JDK 17, Android SDK platform 36, Build Tools 36.0.0, platform tools and NDK r29. Set `ANDROID_HOME` to your SDK. The first build downloads development dependencies. The Android app runs offline.

```sh
python3 tcg2005/fetch.py
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/29.0.14206865"
cd tcg2005/android
./gradlew assembleLiveDebug
apk=build/outputs/apk/live/debug/FreeDuel-live-debug.apk
"$ANDROID_HOME/build-tools/36.0.0/apksigner" verify --verbose "$apk"
"$ANDROID_HOME/build-tools/36.0.0/zipalign" -c -P 16 4 "$apk"
serial=emulator-5554
adb -s "$serial" install -r "$apk"
```

Choose a running **ARM64** emulator and adjust the example serial as needed. Open **TCG 2005 · Free Duel** from the launcher. Its package is `dev.tcg2005.board`. The live build runs `make -C tcg2005 live` from the repository root as part of Gradle preparation. Point `ANDROID_NDK_HOME` to the actual NDK directory if installed elsewhere.

* **Play vs CPU** shuffles both decks. Tap a mint-outlined card for legal moves, tap a move and confirm. Choose a highlighted slot when prompted. Tap either score for pile counts. Scroll the right panel for more choices.
* **Practice opening** keeps the starting order fixed. The engine resolves every decision. Try the trap sequence below.
* **Watch CPU duel** runs both seats through the same controller using seed `20051231`. The result is shown from the first seat.
* **Back** cancels a pending selection, then opens the pause menu. Resume returns to the pending decision. End duel abandons the match. From a result, choose **Menu** or start a **New duel** in the same mode.

## Reproduce the checks

From `tcg2005/android`, with the same NDK, APK and emulator as above, run the host tests and install the instrumentation tests beside the app.

```sh
./gradlew testFixtureDebugUnitTest testLiveDebugUnitTest lintLiveDebug assembleLiveDebugAndroidTest
adb -s "$serial" install -r build/outputs/apk/androidTest/live/debug/FreeDuel-live-debug-androidTest.apk
adb -s "$serial" shell am instrument -w dev.tcg2005.board.test/androidx.test.runner.AndroidJUnitRunner
```

The [instrumentation suite](../android/src/androidTestLive/java/dev/tcg2005/board/LiveSessionTest.java) uses the engine and pack inside the installed application. It replays the practice duel, rejects expired choices, checks both CPU results and retries after a missing pack and a simulated interrupted extraction. Expected output is `OK (3 tests)`. The [host import suite](../android/src/testLive/java/dev/tcg2005/board/DuelDataTest.java) also checks truncated data, interrupted copies, repair of a missing script and preservation of the last good install.

### Manual regression on Android 14

1. Choose **Practice opening**. Expect six cards in your hand and five in the rival's. Normal Summon Avian to monster slot 1, set Torrential Tribute in Spell/Trap slot 1 and end the turn.
2. After Cyber Dragon appears, press Home and reopen the app. Verify the same trap prompt is still waiting. Select Activate, press Back to cancel, then Back again to pause. Tap Resume.
3. Pass on that first summon. Activate the trap on the next summon. Both monster rows clear and both Graveyards contain two cards.
4. End turns 3, 5 and 7. Discard hand card 1 when prompted on turn 7. The rival wins on turn 8 with 8,000 LP.
5. Choose Menu and Watch CPU duel. It starts with fresh hands, empty rows and 8,000 LP each. The first seat wins on turn 9. Return to the menu and open a shuffled game.

On December 12, 2026 the ARM64 Android 14 emulator `Resizable_Experimental_API_34` passed these checks. The debug build used AGP 9.0.1, Gradle 9.1.0, JDK 17 and NDK 29.0.14206865. All 12 Android project host tests and all three instrumentation tests passed. Live lint reported zero errors and ten warnings about tool versions, Android compatibility and programmatic views. The live APK passed signature and 16 KiB ZIP alignment checks. See the [porting log](../LEARNINGS.md) for build fingerprints.

## Runtime boundaries

[LiveSession](../android/src/live/java/dev/tcg2005/board/LiveSession.java) reads the first player's filtered board from the [native bridge](../android/src/live/cpp/bridge.cpp). Rival hands cross JNI as counts. Rival set cards have no identity or stats. An accepted human move submits one current ID. A CPU tick uses only the acting player's view. The actor can differ from the turn owner during a response. Both results and legal choices come from the [controller](controller.md).

The build [packs](../stage_android.py) numeric data, display names and the historical Lua selection into a local ZIP. [DuelData](../android/src/live/java/dev/tcg2005/board/DuelData.java) checks its SHA-256 before extraction, stages files in app-private storage and atomically renames the completed directory. A new build with identical data reuses the directory. A failed install offers Retry. The classic mod importer never sees this ZIP.

The app supports the starter decks' decisions. The full 1,820-card initialization test runs separately. A live deck editor, collection UI, process-death recovery and an entry inside the classic app remain open. Backgrounding pauses CPU moves while the activity survives. Recreating the activity returns to the menu. The [retail-disc check](rules-and-saves.md#optional-player-owned-disc-check--pending) still requires the player's local media. Review the [dependency notes](../LEARNINGS.md#historical-accuracy-and-distribution) before considering distribution.

## Standalone UI fixture

The original [#2](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/issues/2) demo uses scripted sample boards. Build it independently with `./gradlew assembleFixtureDebug testFixtureDebugUnitTest`. Its package is `dev.tcg2005.board.fixture`. No NDK or duel pack is required. The fixture and live APKs have separate launchers and source sets. Robolectric API 33/34 tests cover touch handling, both endings, pause, Back, recreation and touch bounds down to 480×270 mdpi.
