# Android Free Duel fixture

[Issue #2](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/issues/2) runs as a separate landscape app, **Free Duel · Fixture**. It shows scripted decisions using original names and vector drawings. Its position choices, transitions and jump cuts to final scores exercise the controls. They establish no historical rulings. The app has no engine, importer, retail media, network access or connection to classic progress.

## Build and try it

Start at the checkout root with JDK 17, Android SDK platform 36 and Build Tools 36.0.0. Set `ANDROID_HOME` to the SDK directory. The wrapper and the host tests need network access on first use.

```sh
cd tcg2005/android
./gradlew clean assembleDebug testDebugUnitTest lintDebug
apk=build/outputs/apk/debug/FreeDuelFixture-debug.apk
"$ANDROID_HOME/build-tools/36.0.0/apksigner" verify --verbose "$apk"
```

Open this directory in Android Studio and run on an Android 8+ landscape emulator. For a specific running AVD, install with `adb -s "$EMULATOR_SERIAL" install -r "$apk"` and open **Free Duel · Fixture** in its launcher. The package is `dev.tcg2005.board.fixture`.

1. Tap a hand card or occupied slot for details, or either score for all pile counts. Swipe longer hands horizontally and the action list vertically. Mint outlines indicate available actions.
2. Select **Summon Kestrel**, pick any monster slot, then choose a position. Tap **Confirm** for each decision. **Cancel** or Back drops the current selection without sending it.
3. Set **Surge** in a Spell/Trap slot and end the turn. Pass once, then use Surge. Both fields clear and both Graveyards show two. Advance to Battle, inspect the concealed opposing card and skip to the sample win. Passing twice instead leads to the sample loss.
4. **New duel** resets the fixture. **Menu** and the **Fixture** button offer the opening, first trap prompt and both endings. Back from an idle board opens the menu.

## Controller handoff for [#6](https://github.com/LuizFmdr/Yu-Gi-Oh-Forbidden-Memories-Recompiled/issues/6)

* Supply [DuelTable](../android/src/main/java/dev/tcg2005/board/DuelTable.java) with a [DuelSession](../android/src/main/java/dev/tcg2005/board/DuelSession.java) and live host navigation callbacks. Keep `FixtureSession` and `TableActivity` out of the live target.
* Map the controller's player-specific view to an immutable [Board](../android/src/main/java/dev/tcg2005/board/Board.java). Filter private data **including labels** before crossing JNI. The opponent hand is a count. Rival face-down identities are also stripped defensively. A choice carries an opaque string ID, label and optional zero-based zone. Multiple choices may reference one slot.
* Keep the same snapshot object until the decision changes. Confirm sends one current ID to `submit`. Publish a new snapshot before returning, using a choice-free waiting view for asynchronous work. Call `refresh()` on the UI thread when ready. The controller owns legality, CPU play and results.
* Resume the session before the table. Pause input before pausing the session and close on replacement or destruction. Only fixture scene and placement data survive recreation. Live recovery needs controller-owned restore or a clean restart.
* Still open are the ARM64 bridge and pinned local data, opt-in launch, full live match, second duel, missing/interrupted import, device lifecycle and retail-disc checks. Review dependency and asset permissions before distribution.

## Verification and lessons · 2026-12-12

On macOS ARM64, Gradle 9.1.0 and AGP 9.0.1 built the debug APK and verified its signature. All nine host tests passed, including Robolectric API 33/34 touch dispatch, Back handler, pause, recreation and replay. Lint reported zero errors and seven warnings about SDK and manifest compatibility and programmatic view constructors. Tests write sample renders to `build/boards/`. At 480×270 through 916×412 mdpi, all 20 slots and six opening cards retained at least 48×48 touch bounds. Scrollable alternatives help on shorter screens. Guarding confirmation with snapshot identity prevents stale taps from answering a later prompt.

**Emulator verification is pending.** T3 could not boot local `Pixel_6a_API_33`. The AVD's `system-images;android-33;google_apis_playstore;arm64-v8a` image was missing. Once available, use that AVD for the sequence above, background and resume at the trap prompt, then play the other ending. No APK was installed on a device.
