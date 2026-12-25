"""Offline regression test for the native Picco keyboard and the Dessen Todo app."""

import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / ".pio/build/picco"
BUILD = ROOT / "applications/crossfolio-todo/build"
PLUGIN = BUILD / "plugin/crossfolio-todo"

# Portrait, 480 x 800, stock theme. The K/L gap is at x=393, where "abho" makes L likelier.
# EDGE is the last part of K that always gives K.
ADD, SAVE, SUGGEST = "95,764", "420,750", "148,442"
GAP, EDGE, BACKSPACE = "393,593", "381,593", "426,669"
ABHO = ["56,593", "286,669", "286,593", "401,517"]
# Shift, then letters while the panel still shows the previous layer.
HALLO_WELT = ["53,669", "284,593", "64,593", "416,593", "416,593", "393,517", "235,745",
              "53,669", "85,517", "129,517", "416,593", "217,517"]
LETTERS = {c: f"{x + 44 * i},{y}" for keys, x, y in (("qwertyuiop", 41, 517), ("asdfghjkl", 64, 593), ("zxcvbnm", 108, 669))
           for i, c in enumerate(keys)} | {" ": "235,745"}
CAPS, DELETE_LETTER, DELETE_WORD = "swipe:240,745,240,600", "swipe:300,593,200,593", "swipe:420,593,60,593"
SYMBOLS, COMMA = "60,745", "110,669"
ABHOLEN = [*ABHO, "424,593", "125,517", "332,669"]


def taps(*points):
    return [step for point in points for step in (f"touch:{point}", "wait-screen")]


def word(text):
    return taps(*(LETTERS[c] for c in text))


def steps():
    yield "ready"
    yield from taps(ADD, *ABHO)
    yield from ["shot:prefix", f"touch:{GAP}:850", "wait:2", "shot:hold"]
    yield from taps(BACKSPACE, GAP)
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
    yield from taps(SAVE, ADD)
    for point in HALLO_WELT:
        yield from [f"touch:{point}:60", "wait:0.065"]
    yield from ["wait:2", "shot:capitals"]
    yield from taps(SAVE, ADD)
    yield from [CAPS, "wait-screen", *word("haux"), DELETE_LETTER, "wait-screen", *word("s"), *taps(SAVE, ADD)]
    yield from [*word("milvh "), "shot:corrected", DELETE_LETTER, "wait-screen", "shot:undone", *taps(SAVE, ADD)]
    yield from [*word("abc kaufrn "), DELETE_WORD, "wait-screen", *word("brot"), *taps(SAVE, ADD)]
    yield from [*word("milvh und brpt kaufrn"), *taps(SAVE, ADD)]
    # Punctuation after a suggestion only replaces the automatic space.
    yield from [*word("abho"), *taps(SUGGEST), DELETE_LETTER, "wait-screen", *taps(SYMBOLS, COMMA, SAVE, ADD)]
    yield from taps("309,517", "286,669", SUGGEST)
    yield "shot:umlauts"
    yield from taps(SAVE, ADD, "39,439", "286,593", "125,517", "424,593")
    yield "shot:english"
    yield from taps(SUGGEST, SAVE)
    yield from ["shot:saved", "reset", "ready", "shot:reboot"]
    # A new write proves the reboot loaded the prior snapshot into the app.
    yield from taps(ADD, "56,593", SAVE)
    # "mo" and "piru": a word the dictionary lacks
    pi = [LETTERS[c] for c in "mo"]
    co = [LETTERS[c] for c in "piru"]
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
    yield from taps(*(LETTERS[c] for c in "ab abholrn"), SAVE, "74,424", ADD)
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
            stdout=log, check=True, timeout=300,
        )
    events = [json.loads(line) for line in (root / "events.jsonl").read_text().splitlines()]
    shots = {e["name"]: e["pixels_sha256"] for e in events if e.get("step") == "shot"}
    counts = {e["name"]: e["panel_refreshes"] for e in events if e.get("step") == "mark"}
    print(f"Seven quick taps, {counts['end'] - counts['start']} emulated refreshes")
    if shots["prefix"] == shots["hold"]:
        raise ValueError("A long hold between K and L must enter the nearest key")
    if shots["prefix"] in (shots["gap"], shots["edge"]):
        raise ValueError("A tap in the gap or on a key edge was lost")
    if not (shots["unknown"] == shots["once"] == shots["forgotten"] != shots["learned"]):
        raise ValueError("Check learning threshold, persistence and clearing after reboot")
    if shots["history"] != shots["cancelled"] or shots["history"] == shots["cleared"]:
        raise ValueError("Check the clear-history confirmation dialog")
    if shots["cleared"] != shots["after-note"]:
        raise ValueError("History reappeared after reboot or editing a note")
    latest = max((snapshot(run, slot) for slot in "ab"), key=lambda s: s["revision"])
    if latest["tasks"][0]["notes"] != "ab abholen":
        raise ValueError("The private note fixture was not saved")
    actual = [t["title"] for t in latest["tasks"] if t["pending"]]
    expected = ["mopiru", "mopiru", "mopiru", "A", "help", "über", "abholen,", "Milch und Brot kaufen", "ABC Brot",
                "milvh", "Haus", "Hallo Welt", "abholen", "abholen", "abhoK", "abhol"]
    if actual != expected:
        raise ValueError(f"Expected {expected} after restart, got {actual}")
    print(f"Verified the saved titles after reboot {actual}")


if __name__ == "__main__":
    main()
