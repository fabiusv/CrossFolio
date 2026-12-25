# CrossFolio for BOOX Picco

CrossFolio is a downstream CrossPoint fork. Keep the upstream layout and submodule pins. Work on the local picco branch. Fetch upstream/develop for compatibility checks. Only the owner publishes changes or contributes upstream.

## Keyboard

On Picco, Dessen packages in folders beginning with `crossfolio-` use the shared native text keyboard. Keep the package folder name when copying it to the card. Other packages and the firmware's network and password screens keep their ordinary keyboard.

The layout is German QWERTZ with dedicated ä, ö, ü and ß keys. Tap **DE** or **EN** above the keys to change the prediction language until restart. This selection keeps the keys in place. The strip appears when there is room above the keys. Type at the end of the field and tap a suggestion to append its missing letters. Pressing space leaves your word unchanged. Rename and Edit note open empty replacement fields. Back cancels.

For example, type `abho` in German. The suggestion should be `abholen`. A touch just inside the right edge of K can produce L. The middle of K should always type K. Short taps between lowercase A–Z keys normally pick the nearer key. When the strip is visible and you type at the end, the keyboard can favor a neighboring letter in the gap or just inside a key edge. This starts after two letters or one umlaut, and only if every matching longer word continues with that letter. Holding the gap should enter nothing. The gaps beside controls and umlauts stay inactive. Prediction uses a small offline task vocabulary. It does not learn from typing. The app receives the entered text.

## Device checks before daily use

- In portrait, alternate quick taps with two thumbs while the last character is appearing. Count missing, reversed or doubled keys. Repeat under both default and RoundedRaff themes. Test shift, symbols, long presses, umlauts and backspace.
- Hold a second letter during refresh, then swipe away. No stuck dark key should remain. Change the prefix or language during a refresh and immediately touch the old suggestion. A stale selection must never insert the new word.
- Open the keyboard in each reader orientation. Check strip placement, text wrapping and accurate taps. A keyboard-only rotation switch is deferred.
- Test cancellation, screen overlays, sleep and relaunch. Check that the ordinary Wi-Fi password screen never offers prediction. Compare typing latency, retained ink and missed taps with stock CrossPoint on the same panel.

## Todo 0.1.0 development build

The app uses Rust, XPUI directly, and Dessen API 1. Its panels target the Picco in portrait. It does not need a server, Wi-Fi, or an account.

1. With Dessen-enabled firmware, extract the Todo archive at the SD root. Check for `/plugins/crossfolio-todo/app.bin` and `manifest.json`. Back up existing app data before upgrading and keep the two task snapshots. Do not copy the Picco firmware into the plugin directory.
2. Enable Plugins under Settings → Connectivity, then open Todo from Plugins. Standard Dessen builds provide the standard keyboard. The adaptive keyboard requires the CrossFolio Picco firmware.
3. Tap the square to toggle completion, or the title to edit. Today uses the reader's local date at launch. Enter calendar dates as YYYY-MM-DD. A missing clock disables the Today filter. Reopen Todo after a date change.
4. The bundled six tasks are mock data. Changes stay on the SD card. Mock sync acknowledges pending edits and removes deleted records locally. No network request is made. Try a change, exit to the reader and reopen Todo before and after mock sync.

The mock list represents GET `/v1/tasks`. Pending changes are coalesced by ID for an eventual PUT `/v1/tasks/{id}`, including a deleted flag. The only implementation is a local acknowledgement. Conflicts, authentication and background delivery are outside this build.

The prototype holds up to 24 records, including unacknowledged deletions. Titles accept up to 72 UTF-8 bytes and notes up to 120 bytes. Each save alternates between two 8 KiB snapshots in the app folder. CF01 marks the schema, followed by a little-endian checksum and JSON. On launch the newest valid revision wins. A damaged slot can mean recovery of the previous revision. If both are damaged, keep both files and investigate before resetting the app. A failed save leaves the previous in-memory list intact. This is a prototype, so keep important tasks elsewhere while testing.

## Development and updates

Use the repository's PlatformIO setup, Dessen CLI 0.3.0 and Rust via rustup. The app's toolchain file pins the compiler and Cargo.lock pins XPUI and its backend. Run from the repository root.

```sh
bash applications/ci/test.sh
pio run -e picco
git fetch upstream develop:refs/remotes/upstream/develop
python3 applications/ci/check_dependencies.py
```

For an offline integration test, put `eink-qemu` 0.12.2 on PATH and run `python3 applications/ci/picco_keyboard.py` after both builds. It boots the full firmware with a fresh virtual SD card, checks short taps and holds between K and L, types a burst without waiting for each repaint, then checks both languages, task persistence and a new save after reboot. The script prints the run directory under the ignored app build folder. Its screenshots and refresh counts help catch regressions. Use real hardware to measure typing speed and ghosting.

The desktop runner has an ASCII-only snapshot font. It draws boxes for non-ASCII characters. Unicode persistence and keyboard matching have separate tests. Verify actual glyphs on the device. XPUI's standard navigation bar differs from the optional Dessen bar spacing guideline. The snapshots use the standard XPUI layout.

The Actions workflow is an inactive template at `applications/ci/crossfolio.yml`. To enable it, publish it as `.github/workflows/crossfolio.yml` using an account authorized for workflow changes. Monday checks require Actions enabled on the fork and the workflow present on its default branch. Use picco as that branch if keeping develop as a clean mirror. Enable notifications for failed Actions runs. The update report intentionally fails when any watched Git revision changes. A second job tries a temporary upstream merge and XPUI refresh with the same tests and firmware build. Neither job publishes or automatically accepts updates. Check release notes, render differences, heap, stack, input and real panel behavior before accepting lockfile or submodule changes. Check the Dessen CLI release separately when changing the runtime.

## Build status

The Picco development image is for the Picco app partition only. Keep an independent stock-flash backup and recovery path before testing. No device has been flashed or measured. The test binary is built using the picco development profile with serial logging. No production release is implied.
