"""Offline regression test for the native Picco keyboard and the Dessen Todo app."""

import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / ".pio/build/picco"
BUILD = ROOT / "applications/crossfolio-todo/build"
PLUGIN = BUILD / "plugin/crossfolio-todo"

# Portrait, 480 x 800, stock theme. The K/L gap is at x=342..347.
ADD, SAVE, SUGGEST = "95,764", "420,750", "148,442"
GAP, EDGE = "344,630", "339,630"
ABHO = ["30,630", "260,690", "240,630", "365,568"]
ABHOLEN = [*ABHO, "366,630", "114,568", "304,690"]


def taps(*points):
    return [step for point in points for step in (f"touch:{point}", "wait-screen")]


def steps():
    yield "ready"
    yield from taps(ADD, *ABHO)
    yield from ["shot:prefix", f"touch:{GAP}:850", "wait:1", "shot:hold"]
    yield from taps(GAP)
    yield "shot:gap"
    yield from taps(SAVE, ADD, *ABHO)
    yield from [f"touch:{EDGE}:850", "wait:2", "shot:held-key"]
    yield from taps(SAVE, ADD, *ABHO, EDGE)
    yield "shot:edge"
    yield from taps(SUGGEST, SAVE, ADD)
    yield "mark:start"
    for i, point in enumerate(ABHOLEN):
        if i:
            yield "wait:0.065"
        yield f"touch:{point}:60"
    yield from ["wait:2", "mark:end", "shot:burst"]
    yield from taps(SAVE, ADD, "450,634", "408,631", "450,570", "390,694")
    yield "shot:umlauts"
    yield from taps(SAVE, ADD, "39,439", "240,630", "114,568", "366,630")
    yield "shot:english"
    yield from taps(SUGGEST, SAVE)
    yield from ["shot:saved", "reset", "ready", "shot:reboot"]
    # A new write proves the reboot loaded the prior snapshot into the app.
    yield from taps(ADD, "30,630", SAVE)
    pi = ("408,568", "325,568")
    co = ("178,690", "365,568")
    yield from taps(ADD, *pi)
    yield "shot:unknown"
    yield from taps(*co, SAVE, ADD, *pi)
    yield "shot:once"
    yield from taps(*co, SAVE)
    yield from ["reset", "ready"]
    yield from taps(ADD, *pi)
    yield "shot:learned"
    yield from taps(SUGGEST, SAVE, ADD)
    yield "shot:history"
    yield from taps(SUGGEST)
    yield "shot:confirm"
    # Back out without erasing, then explicitly confirm in the dialog.
    yield from taps("35,60")
    yield "shot:cancelled"
    yield from taps(SUGGEST, "240,500")
    yield "shot:cleared"
    yield from ["reset", "ready"]
    # Save a synthetic note, then reopen a title. A single learned word
    # would already make the history action reappear on the empty field.
    yield from taps("115,182", "259,203")
    yield "shot:private"
    yield from taps("72,630", "72,630", "72,630", SAVE, "74,424", ADD)
    yield "shot:after-note"
    yield from taps(*pi)
    yield "shot:forgotten"


def snapshot(run, slot):
    name = f"tasks-{slot}.dat"
    subprocess.run(
        ["eink-qemu", "sd", "get", run / "card.img",
         f"/plugins/crossfolio-todo/{name}", run / name],
        check=True, timeout=30,
    )
    data = (run / name).read_bytes()
    checksum = 2166136261
    for byte in data[8:]:
        checksum = ((checksum ^ byte) * 16777619) & 0xFFFFFFFF
    if data[:4] != b"CF01" or data[4:8] != checksum.to_bytes(4, "little"):
        raise ValueError(f"Invalid Todo snapshot in {name}")
    return json.loads(data[8:])


def main():
    if not (FIRMWARE / "firmware.bin").exists() or not (PLUGIN / "app.bin").exists():
        raise SystemExit("Run bash applications/ci/test.sh and pio run -e picco first.")
    root = Path(tempfile.mkdtemp(prefix="keyboard-", dir=BUILD))
    run = root / "run"
    print(f"Emulator logs and screenshots in {run}", flush=True)
    config = root / ".crosspoint"
    config.mkdir()
    (config / "settings.json").write_text(json.dumps({
        "customHomeApp": "/plugins/crossfolio-todo/app.bin", "pluginsEnabled": 1,
    }))
    with (root / "events.jsonl").open("w") as log:
        subprocess.run(
            ["eink-qemu", "run", FIRMWARE, "--machine", "picco", "--out", run,
             "--input-quiet", "0", "--put", f"{PLUGIN}=/plugins",
             "--put", f"{config}=/", *steps()],
            stdout=log, check=True, timeout=180,
        )
    events = [json.loads(line) for line in (root / "events.jsonl").read_text().splitlines()]
    shots = {e["name"]: e["pixels_sha256"] for e in events if e.get("step") == "shot"}
    counts = {e["name"]: e["panel_refreshes"] for e in events if e.get("step") == "mark"}
    print(f"Seven quick taps, {counts['end'] - counts['start']} emulated refreshes")
    if shots["prefix"] != shots["hold"]:
        raise ValueError("A long hold between K and L changed the screen")
    if shots["gap"] != shots["edge"] or shots["prefix"] == shots["gap"]:
        raise ValueError("Gap and key edge did not produce the same new text")
    if not (shots["unknown"] == shots["once"] == shots["forgotten"] != shots["learned"]):
        raise ValueError("Check learning threshold, persistence and clearing after reboot")
    if shots["history"] != shots["cancelled"] or shots["history"] == shots["cleared"]:
        raise ValueError("Check the clear-history confirmation dialog")
    if shots["cleared"] != shots["after-note"]:
        raise ValueError("History reappeared after reboot or editing a note")
    latest = max((snapshot(run, slot) for slot in "ab"), key=lambda s: s["revision"])
    if latest["tasks"][0]["notes"] != "aaa":
        raise ValueError("The private note fixture was not saved")
    actual = [t["title"] for t in latest["tasks"] if t["pending"]]
    expected = ["pico", "pico", "pico", "a", "hello", "äöüß", "abholen", "abholen", "abhoK", "abhol"]
    if actual != expected:
        raise ValueError(f"Expected {expected} after restart, got {actual}")
    print(f"Verified the saved titles after reboot {actual}")


if __name__ == "__main__":
    main()
