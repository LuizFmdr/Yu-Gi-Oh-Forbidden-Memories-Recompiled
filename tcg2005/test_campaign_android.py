"""Replay both outcomes of the first campaign duel on an ARM64 emulator."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import re
import sys
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools/pc"))
from android import device_run
from gameplay_inputs import inputs


def timeline(moves):
    # Shared new-game inputs up through Circle in Build Deck. The headless
    # game has a reproducible shuffle. Leave 310 frames for each CPU turn.
    events = [s for s in inputs(magic=True).split(",") if int(s.split(":")[0]) < 7900]
    buttons = dict(x="4000", o="2000", r="0020", l="0080", t="1000")
    frame = 8010
    for move in moves:
        if move == " ":
            frame += 310
            continue
        events.extend([f"{frame}:{buttons[move]}", f"{frame+4}:0000"])
        frame += 22
    return ",".join(events), frame + 600


def replay(build, moves, winner=None):
    sequence, stop = timeline(moves)
    log = io.StringIO()
    with patch.dict(os.environ, MEMORIES_HEADLESS="1", MEMORIES_NO_AUDIO="1",
                    MEMORIES_NO_GAMEPAD="1", MEMORIES_NO_UPDATE_CHECK="1",
                    MEMORIES_SPEED="-1", MEMORIES_TRACE_GAMEPLAY="1",
                    MEMORIES_LANGUAGE="0", MEMORIES_INPUT=sequence,
                    MEMORIES_DUMP_FRAME=str(stop),
                    MEMORIES_DUMP_PATH=device_run.REMOTE + "/run/end.ppm"):
        with redirect_stdout(log):
            result = device_run.run(build, [])
    trace = log.getvalue()
    if result or "tcg2005 error" in trace or "2144 cards (1422 added by mods)" not in trace or "Hand 6/5" not in trace:
        raise RuntimeError(f"Campaign failed to initialize or play\n{trace[-2500:]}")
    if winner is None:
        # Cancel once, select Defense, then move two columns before confirming.
        # The classic field reserves records 0-4 for the hand and starts at 5.
        if (trace.count("tcg2005: Choose action") != 2 or
                "tcg2005: Choose a zone" not in trace or "duel field= 7:" not in trace):
            raise RuntimeError(f"Missing card menu or wrong placement\n{trace[-2500:]}")
        print("Card menu reopened after Circle and placed the monster in zone 3.")
        return
    outcome = f"winner={winner}"
    scene = f"mode=c2 sub=02 scene={96 + winner} "
    after = trace.partition(outcome)[2]
    reward = r"inventory chest=0 starchips=0" if winner else r"inventory chest=1 starchips=[1-9]\d*"
    if "duel phase=800c" not in after or scene not in after or not re.search(reward, after):
        raise RuntimeError(f"Campaign replay failed for {outcome}\n{trace[-2500:]}")
    print(next(line for line in trace.splitlines() if outcome in line))
    print(scene, re.search(reward, after).group())


def main(serial):
    if not re.fullmatch("emulator-[0-9]+", serial):
        raise ValueError("Provide an explicit Android emulator serial")
    if not Path(os.environ.get("MEMORIES_DISC", "")).is_file():
        raise ValueError("Set MEMORIES_DISC to the US BIN")
    os.environ["ANDROID_SERIAL"] = serial
    build = str(ROOT / "tmp/tcg2005/campaign")
    remote = device_run.call("shell", "mktemp -d /data/local/tmp/tcg2005.XXXXXXXX").strip()
    if not re.fullmatch(r"/data/local/tmp/tcg2005\.[A-Za-z0-9]+", remote):
        raise RuntimeError("Could not create an isolated test directory")
    device_run.REMOTE = remote
    try:
        device_run.setup(build, wrappers=False)
        replay(build, "xro xrxrrx")
        # Inspect, summon, set a Trap and attack. Then take a fresh game
        # through the defeat branch by passing and discarding down to six.
        replay(build, "trtxxxxxox " + "xxxolxxxxxxxxox " * 8, 0)
        replay(build, "trt" + "ox " * 16, 1)
    finally:
        device_run.call("shell", f"rm -rf {remote}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(f"Usage: {sys.argv[0]} emulator-SERIAL")
    main(sys.argv[1])
