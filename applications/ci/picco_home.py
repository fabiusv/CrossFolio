"""Offline test of the home app on the emulated Picco: every app it opens, the clock tick and saved state."""

from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
FIRMWARE = ROOT / ".pio/build/picco"
HOME = ROOT / "applications/crossfolio-home"
TODO = ROOT / "applications/crossfolio-todo/build/plugin/crossfolio-todo"
NEXT, BACK = "swipe:380,300,100,300", "47,60"


def same(name, other, shots, also=""):
    """Compare two shots below the clock and the status bar, which change with the minute."""
    return f"expect-shot:{name}={shots / other}.png@0,0,480,145{also}"


def show(name, *actions):
    for action in actions:
        yield from [action if action.startswith("swipe") else f"touch:{action}", "wait-screen"]
    yield f"shot:{name}"


def dashboard(shots):
    """Where a swipe begins decides what it moves."""
    yield from show("status", "swipe:380,90,100,90")
    yield from show("carousel", NEXT)
    yield from show("dock", "swipe:380,710,100,710")
    yield from show("edge", "swipe:40,710,380,710")
    yield from show("panel", "swipe:240,300,240,600")
    yield from show("closed", "swipe:240,600,240,300")
    yield from ["swipe:240,620,240,500", "wait:2", "shot:no-remove", same("no-remove", "closed", shots)]


def tasks(shots):
    """A task finished here is done in the Tasks app, whose arrow leads back."""
    yield from show("completed", "53,532")
    yield from show("tasks", "80,700")
    yield from show("done", "400,144")
    yield from show("back", BACK)
    yield from ["reset", "ready", "shot:reboot", same("reboot", "back", shots)]


def timer(shots):
    """One minute must end by itself, on the screen and in the status bar."""
    yield from show("five", "240,700", "69,492")
    yield from show("one", *["55,310"] * 4)
    yield from show("running", "240,620")
    yield from ["wait:68", "shot:finished"]
    yield from show("again", "240,620")
    yield from show("counting", BACK)
    yield from ["wait:68", "shot:rang"]


def crosspoint(shots):
    """The reader, library, settings and transfer are CrossPoint's own screens."""
    yield from ["touch:240,300", "wait:8", "shot:reader", "swipe:240,798,240,500", "wait:6", "shot:returned"]
    yield from show("settings", "272,780", "80,700")
    yield from ["swipe:5,300,300,300", "wait:4", "shot:left-settings"]
    yield from show("library", "240,780", "240,700")
    yield from ["swipe:5,300,300,300", "wait:4", "shot:left-library"]
    yield from show("transfer", "240,780", "400,700")


def messages(shots):
    """A reply typed on the native keyboard lands in the chat; the edge swipe leads back."""
    yield from show("chat", "400,700", "240,200")
    yield from show("keyboard", "240,745")
    yield from show("typed", "129,517", "217,517")
    yield from show("sent", "420,750")
    # 205 letters are more than a reply holds: the chat stays as it is and says so.
    yield from ["touch:240,745", "wait-screen", "repeat:205", "touch:217,517", "wait:0.2", "end"]
    yield from show("too-long", "420,750")
    yield from show("list", "swipe:5,300,300,300")
    yield from show("left", BACK)
    yield from [same("left", "home", shots, "@425,680,10,10")]  # the unread dot


# Each part runs on its own emulated reader, with the pairs of screens that must differ.
PARTS = {
    dashboard: "home status, status carousel, carousel dock, dock edge, edge panel, panel closed",
    tasks: "home completed, completed tasks, tasks done, done back, back home",
    timer: "home five, five one, running finished, counting rang",
    messages: "home chat, chat keyboard, keyboard typed, typed sent, chat sent, sent too-long, sent list",
    crosspoint: "home reader, reader returned, returned settings, settings left-settings, left-settings library, "
                "library left-library, left-library transfer",
}


def check(part, root, card, config):
    out = root / part.__name__
    log = root / f"{part.__name__}.jsonl"
    with log.open("w") as stream:
        subprocess.run(
            ["eink-qemu", "run", FIRMWARE, "--machine", "picco", "--out", out, "--input-quiet", "0",
             "--put", f"{card}=/plugins", "--put", f"{TODO}=/plugins", "--put", f"{config}=/",
             "ready", "shot:home", *part(out / "shots")],
            stdout=stream, check=True, timeout=300)
    events = [json.loads(line) for line in log.read_text().splitlines()]
    shots = {e["name"]: e["pixels_sha256"] for e in events if e.get("step") == "shot"}
    for pair in PARTS[part].split(", "):
        a, b = pair.split()
        if shots[a] == shots[b]:
            raise ValueError(f"{part.__name__}: nothing changed between {a} and {b}")
    return part.__name__


def main():
    plugin = HOME / "build/plugin/crossfolio-home"
    if not (FIRMWARE / "firmware.bin").exists() or not (plugin / "app.bin").exists():
        raise SystemExit("Run bash applications/ci/test.sh and pio run -e picco first.")
    root = Path(tempfile.mkdtemp(prefix="home-", dir=HOME / "build"))
    print(f"Emulator logs and screenshots in {root}", flush=True)
    card = root / "crossfolio-home"
    shutil.copytree(plugin, card)
    for book in (HOME / "books").glob("*.epub"):
        shutil.copy(book, card)
    config = root / ".crosspoint"
    config.mkdir()
    (config / "settings.json").write_text(json.dumps({
        "customHomeApp": "/plugins/crossfolio-home/app.bin", "pluginsEnabled": 1,
    }))
    with ThreadPoolExecutor() as pool:
        for name in pool.map(lambda part: check(part, root, card, config), PARTS):
            print(f"{name}: passed", flush=True)


if __name__ == "__main__":
    main()
