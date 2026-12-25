# CrossFolio for BOOX Picco

CrossFolio is a downstream CrossPoint fork. Keep the upstream layout. Keep the upstream submodule pins, except `freeink-sdk`: it is two commits ahead at `0a463016` for the Picco tap accuracy fix. Return to the upstream pin once it contains that commit. Work on the local picco branch. Fetch upstream/develop for compatibility checks. Only the owner publishes changes or contributes upstream.

## Keyboard

On Picco, every Dessen app and the bookmark names share one predictive keyboard. `profileFor()` in `src/extensions/keyboard/Corrector.h` sets the weights per app: Todo titles favour task words and learn from saved titles, other apps get the general profile. Dessen API 1 has no sensitivity flag, so prompts that mention a password, user, account, address, code or date in English or German get the ordinary keyboard. `profileFor()` lists the exact words. Native settings and search screens also keep it, because several password screens use plain text fields. Give a new app's credential prompt such a name.

The layout is QWERTY without umlaut keys, so ten wide keys fill each row. There is no number row: four taller rows use its height. Tap **?123** for digits. Suggestions and correction add the umlauts. Keys have 2-pixel gaps and 10 pixels of side padding on every Picco keyboard. A touch in a gap or beside the outer keys selects the nearest key. Touches are matched against the keys on the panel, so quick taps after shift or **?123** go to the key at the same position in the new layer. The other fields keep the layout chosen in the settings.

Tap the page icon at the right of the strip to rotate the keyboard: portrait, landscape clockwise, landscape counterclockwise. The choice lasts until restart. Todo itself stays in portrait. CrossPoint rotates only the reader, and nothing follows the way the device is held.

Tap **DE** or **EN** above the keys to change the prediction language until restart. This selection keeps the keys in place. The strip appears when there is room above the keys. Type at the end of the field and tap a suggestion to replace the word you are typing. After a space, the strip can suggest the next word. Rename and Edit note open empty replacement fields. Back cancels.

**Correction.** A space or **OK** checks the last six words. OK is more careful with the last word, because nobody sees the change before it is saved. The keyboard weighs the touched keys against about 50,000 words per language and the two words before each one, so several wrong letters are fine and a later word can still repair an earlier one. Deleting right after a correction brings back what was typed, and that text is then left alone. Correct words, codes, web addresses and joined German words normally stay. An unknown name can be changed, so check names before **OK**. Tapping a suggestion adds a space.

**Swipes.** On every Picco keyboard, a swipe up is Shift. A short swipe left deletes a letter, and one across half the keyboard deletes a word. The keys still work. A swipe up from the bottom row does not go Home here.

**Hit areas.** Taps in a gap go to the nearest key. Slips on the device landed one row too low far more often than too high, so the first 12 pixels of a row belong to the row above (`PICCO_REACH`).

**Language data.** `build_model.py` in `src/extensions/keyboard` makes `de.bin` and `en.bin` and lists its inputs. Sources and licenses are in `licenses/keyboard-models.txt`. Both files are memory-mapped flash. The first use copies the two word lists, about 600 KB, to PSRAM until restart, because searching them there is faster.

### Keyboard 0.2 and privacy

Pressing **OK** in an eligible field counts each word once, even if Todo later fails to save. Back cancels without learning. Words used in two confirmed titles are favoured. The typed letters and the sentence decide the order. Words with low counts are replaced first when the slots are full. The language selected at OK applies to the whole title. Suggestions only match the selected language. Both languages share the 32 slots. When a counter reaches its limit, the keyboard halves all counts to favor more recent use. The built-in words remain available offline.

In portrait, open an empty Todo title and tap **Clear learned words** above the keys, then confirm. This clears both languages, including words seen only once. It leaves tasks and the built-in dictionary alone. To check, save `mopiru` twice in German, restart, and type `mo`. Check that `mopiru` is offered, cancel the field, clear history, restart again and repeat. The suggestion should be gone.

The keyboard keeps up to 32 lowercase words, language tags and frequency counts in a 736-byte device flash record (NVS namespace `cf_keyboard`, key `words_v1`). History stores individual words. A single word can be the entire title. It does not record keystrokes. Each word must have 3 to 12 letters, at most 20 UTF-8 bytes and only A–Z, umlauts or ß. Titles over 72 bytes or containing @, a colon or a slash in either direction are skipped. Numbers and mixed codes are ignored. A name or passphrase made of ordinary words can still be learned from titles. Keep private information out of titles. Clearing removes the record logically and does not guarantee forensic erasure. If the record is unreadable, built-in suggestions still work and the clear action remains available. A failed write can lose the latest learning. No backend is involved.

## Device checks before daily use

- In portrait, alternate quick taps with two thumbs while the last character is appearing. Count missing, reversed or doubled keys. Repeat under both default and RoundedRaff themes. Test shift, symbols, long presses, umlaut suggestions and backspace. Tap Q, P, A, L and the screen border beside them.
- Hold a second letter during refresh, then swipe down. No stuck dark key should remain. Change the prefix or language during a refresh and immediately touch the old suggestion. A stale selection must never insert the new word.
- Rotate the Todo keyboard through all three positions. In each one, check strip placement, text wrapping and accurate taps. Save and cancel must both return to Todo in portrait. Also sleep and wake with the keyboard in landscape.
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

For an offline integration test, put `eink-qemu` 0.12.2 on PATH and run `python3 applications/ci/picco_keyboard.py` after both builds. It boots the full firmware with a fresh virtual SD card, checks short taps and holds between K and L, types a burst without waiting for each repaint, then checks both languages and task persistence. The second half verifies that a word appears after two confirmations, survives reboot and disappears after clearing. A note edit must leave history empty. The script prints the run directory under the ignored app build folder. Its screenshots and refresh counts help catch regressions. Use real hardware to measure typing speed and ghosting.

The desktop runner has an ASCII-only snapshot font. It draws boxes for non-ASCII characters. Unicode persistence and keyboard matching have separate tests. Verify actual glyphs on the device. XPUI's standard navigation bar differs from the optional Dessen bar spacing guideline. The snapshots use the standard XPUI layout.

The Actions workflow is an inactive template at `applications/ci/crossfolio.yml`. To enable it, publish it as `.github/workflows/crossfolio.yml` using an account authorized for workflow changes. Monday checks require Actions enabled on the fork and the workflow present on its default branch. Use picco as that branch if keeping develop as a clean mirror. Enable notifications for failed Actions runs. The update report intentionally fails when any watched Git revision changes. A second job tries a temporary upstream merge and XPUI refresh with the same tests and firmware build. Neither job publishes or automatically accepts updates. Check release notes, render differences, heap, stack, input and real panel behavior before accepting lockfile or submodule changes. Check the Dessen CLI release separately when changing the runtime.

## Build status

The Picco development image is for the Picco app partition only. Keep an independent stock-flash backup and recovery path before testing. A Picco has been flashed and tested with injected taps. Typing with real fingers has not been measured. The test binary is built using the picco development profile with serial logging. No production release is implied.

## Work log

Add the newest entry first.

### 2026-12-25: fixes from the handoff reviews

- The four reviews covered both keyboard commits after `5399691a`.
- Fixed: punctuation removed a letter after a suggestion and a deletion. A suggestion after a comma or full stop had no space before it. OK during a word check could make two tasks use the same text. Edits near the start removed the protection of later words. Address, date and joined German prompts were not recognised.
- Checked: the unit test, the Picco and default builds, and the emulator keyboard test pass. Pressing OK during a word check ten times in the emulator caused no restart. Not checked: this version on the Picco.
- Deferred: moving the correction code out of `KeyboardEntryActivity`, which would make upstream merges easier.

### 2026-12-25: sentence correction and swipes

- Changed: the 416-word prefix list became a language model with typo correction, sentence context, undo, swipes and app profiles.
- Checked on unseen sentences with simulated slips: about half of the words wrong before, 8 to 9 in 100 after. Correct input: under 1 word in 100 changed by mistake. Real names the dictionary lacks: 9 (German) to 16 (English) in 100 changed; before tuning it was about 80. The evaluation script is not in the repository.
- Checked on the Picco with injected taps at 69 ms per key: none refused, the main loop answered within 15 ms, a word check took 50 to 230 ms in the background.
- Checked in the emulator: swipes, undo, learning, restart. Not checked: real fingers.

### 2026-12-25: taps lost while typing quickly

- Reproduced in the emulator with one finger: `Hallo Welt Tag Milch Brot` was saved as `Hllo Et A Mlch Bot`. After a capital, the panel still showed uppercase keys until its refresh ended. Taps in that window were looked up in the lowercase layer and dropped.
- Changed: taps resolve by key position across layers, gaps select the nearest key, no number row on the Todo keyboard, and the SDK's newer Picco touch driver.
- The earlier emulator failure for a hold between K and L was a wrong test coordinate, not a firmware fault.

### 2026-12-25: keyboard fixes after the first device check

- The owner tested on a Picco. QWERTZ keys were too narrow, keys near the border often missed, and rotation did nothing.
- Rotation was never implemented outside the reader. It was not a Picco hardware fault.
- Changed: QWERTY, thinner gaps, side padding, border touches, umlaut matching and a rotate button.
- Checked: the keyboard unit test and the Picco firmware build pass. Key positions were computed with the SDK layout code: letter keys grew from 36 to 44 pixels in portrait and are 76 pixels in landscape. Not run: the emulator test, the device checks and the handoff reviews.
- Next: repeat the device checks above, run the emulator test with its new key positions, and complete the firmware handoff reviews. Automatic checks and real sync are still open.
