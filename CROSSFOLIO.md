# CrossFolio for BOOX Picco

[Current state, test results and next steps](docs/crossfolio-roadmap.md) · [First device checks](#device-checks-before-daily-use)

CrossFolio is a downstream CrossPoint fork. Keep the upstream layout. Keep the upstream submodule pins, except `freeink-sdk`: it is two commits ahead at `0a463016` for the Picco tap accuracy fix. Return to the upstream pin once it contains that commit. Work on the local picco branch. Fetch upstream/develop for compatibility checks. Only the owner publishes changes or contributes upstream.

## Design direction

**Quiet is the default for CrossFolio.** Use the Light Phone–inspired layout from the design study. Keep a clear title, generous touch targets, one visual hierarchy and steady controls. Use the existing device fonts (Home packs its own sizes of Noto Sans and Noto Serif), black text on white and a short underline for the active tab. Avoid animations, filled selection bars and changes that shift the entire list.

Borrow Daybook’s useful context. If a reader can decide what to do without another tap, show a short secondary line. Todo uses it for the due date and the beginning of a note. For a future home screen, consider book progress, an unread paper indicator, tasks due today and remaining timer minutes. Keep the clock to minutes. The [Home app](#crossfolio-home-010-development-build) follows this.

Check changed pixels in the emulator and test actual ghosting on the Picco. A small visual change alone cannot show what region the display controller refreshes.

## Keyboard

On Picco, Dessen apps and bookmark names share the native keyboard. Only Todo's **Task title** and **New title** prompts in `/plugins/crossfolio-todo/app.bin` use learned words. Todo notes and other general text fields can still be autocorrected. Native settings and search screens keep the ordinary keyboard.

Dessen API 1 has no field-purpose flag. [The prompt filter](src/extensions/keyboard/Corrector.h) selects the ordinary keyboard for recognized prompts such as `PIN`. Other prompts normally get prediction without learning.

The layout is QWERTY without umlaut keys, so ten wide keys fill each row. There is no number row: four taller rows use its height. Tap **?123** for digits. Suggestions and correction add the umlauts. Keys have 2-pixel gaps and 10 pixels of side padding on every Picco keyboard. A touch in a gap or beside the outer keys selects the nearest key. Touches are matched against the keys on the panel, so quick taps after shift or **?123** go to the key at the same position in the new layer. The other fields keep the layout chosen in the settings.

Tap the page icon at the right of the strip to rotate the keyboard: portrait, landscape clockwise, landscape counterclockwise. The choice lasts until restart. Todo itself stays in portrait. CrossPoint rotates only the reader, and nothing follows the way the device is held.

Tap **DE** or **EN** above the keys to change the prediction language until restart. This selection keeps the keys in place. The strip appears when there is room above the keys. Type at the end of the field and tap a suggestion to replace the word you are typing. After a space, the strip can suggest the next word. Rename and Edit note open empty replacement fields. Back cancels.

**Correction.** A space or **OK** checks the last six words. OK is more careful with the last word, because nobody sees the change before it is saved. The keyboard weighs the touched keys against about 50,000 words per language and the two words before each one, so several wrong letters are fine and a later word can still repair an earlier one. Deleting right after a correction brings back what was typed, and that text is then left alone. Correct words, codes, web addresses and joined German words normally stay. An unknown name can be changed, so check names before **OK**. Tapping a suggestion adds a space.

**Swipes.** On every Picco keyboard, a swipe up is Shift. A short swipe left deletes a letter, and one across half the keyboard deletes a word. The keys still work. A swipe up from the bottom row does not go Home here.

**Closing.** On Picco, OK or Back in a Dessen app makes one full refresh, so the keys leave no trace. The panel flashes briefly.

**Hit areas.** On the predictive keyboard, a tap within 10 pixels of the side of a letter or space, in its top third or in its bottom ninth can go to the neighbour. `likelyKey()` weighs the distance against how well each letter follows the last two. The middle of a key always gives that key. The other keyboards and all other keys use fixed areas: a tap in a gap goes to the nearest key. Slips on the device landed one row too low far more often than too high, so the first 12 pixels of a row belong to the row above (`PICCO_REACH`).

**Language data.** `build_model.py` in `src/extensions/keyboard` makes `de.bin` and `en.bin` and lists its inputs. Sources and licenses are in `licenses/keyboard-models.txt`. Both files are memory-mapped flash. The first use copies the two word lists, about 600 KB, to PSRAM until restart, because searching them there is faster.

### Local learning and clearing history

Pressing **OK** in an eligible field counts each word once, even if Todo later fails to save. Back cancels without learning. Words used in two confirmed titles are favoured. The typed letters and the sentence decide the order. Words with low counts are replaced first when the slots are full. The language selected at OK applies to the whole title. Suggestions only match the selected language. Both languages share the 32 slots. When a counter reaches its limit, the keyboard halves all counts to favor more recent use. The built-in words remain available offline.

In portrait, open an empty Todo title and tap **Clear learned words** above the keys, then confirm. This clears both languages, including words seen only once. It leaves tasks and the built-in dictionary alone. To check, save `mopiru` twice in German, restart, and type `mo`. Check that `mopiru` is offered, cancel the field, clear history, restart again and repeat. The suggestion should be gone.

The keyboard keeps up to 32 lowercase words, language tags and frequency counts in a 736-byte device flash record (NVS namespace `cf_keyboard`, key `words_v1`). History stores individual words. A single word can be the entire title. It does not record keystrokes. Each word must have 3 to 12 letters, at most 20 UTF-8 bytes and only A–Z, umlauts or ß. Titles over 72 bytes or containing @, a colon or a slash in either direction are skipped. Numbers and mixed codes are ignored. A name or passphrase made of ordinary words can still be learned from titles. Keep private information out of titles. Clearing removes the record logically and does not guarantee forensic erasure. If the record is unreadable, built-in suggestions still work and the clear action remains available. A failed write can lose the latest learning. No backend is involved.

## Device checks before daily use

- In portrait, alternate quick taps with two thumbs while the last character is appearing. Count missing, reversed or doubled keys. Repeat under both default and RoundedRaff themes. Test shift, symbols, long presses, umlaut suggestions and backspace. Tap Q, P, A, L and the screen border beside them.
- Hold a second letter during refresh, then swipe down. No stuck dark key should remain. Change the prefix or language during a refresh and immediately touch the old suggestion. A stale selection must never insert the new word.
- Rotate the Todo keyboard through all three positions. In each one, check strip placement, text wrapping and accurate taps. Save and cancel must both return to Todo in portrait. Also sleep and wake with the keyboard in landscape.
- Test cancellation, screen overlays, sleep and relaunch. Check that the ordinary Wi-Fi password screen never offers prediction. Compare typing latency, retained ink and missed taps with stock CrossPoint on the same panel.

## Todo 0.3.0 development build

The app uses Rust, XPUI directly, and Dessen API 1. Its panels target the Picco in portrait. It does not need a server, Wi-Fi, or an account.

1. With Dessen-enabled firmware, unpack the archive on your computer. For an upgrade, back up the existing plugin folder first. Copy only `app.bin`, `manifest.json` and `crossfolio-todo.png` into `/plugins/crossfolio-todo/` on the SD card. Create the folder for a new installation. Leave `tasks-a.dat` and `tasks-b.dat` in place.
2. Enable Plugins under Settings → Connectivity, then open Todo from Plugins. Standard Dessen builds provide the standard keyboard. The adaptive keyboard requires the CrossFolio Picco firmware.
3. Tap **+** to add a task. Tap the circle to complete or reopen it. The rest of the row opens the task, including its note and the blank space to the right. Today uses the reader's local date at launch. Enter calendar dates as YYYY-MM-DD. A missing clock disables the Today filter. Reopen Todo after a date change.
4. The bundled six tasks are mock data. Changes stay on the SD card. Mock sync acknowledges pending edits and removes deleted records locally. No network request is made. Try a change, exit to the reader and reopen Todo before and after mock sync.

The arrow in the top left corner, or a swipe right on the first page, leaves Todo.

A check saves immediately. The row stays in its slot so another tap on the same circle undoes the change. Turning a page keeps those slots. Tapping the current tab again, changing tabs, adding, deleting, syncing or reopening the app rebuilds the list. A due date change can move a task out of Today. A pending count refers to local edits waiting for mock sync.

The mock list represents GET `/v1/tasks`. Pending changes are coalesced by ID for an eventual PUT `/v1/tasks/{id}`, including a deleted flag. The only implementation is a local acknowledgement. Conflicts, authentication and background delivery are outside this build.

The prototype holds up to 24 records, including unacknowledged deletions. Titles accept up to 72 UTF-8 bytes and notes up to 120 bytes. Each save alternates between two 8 KiB snapshots in the app folder. CF01 marks the schema, followed by a little-endian checksum and JSON. On launch the newest valid revision wins. A damaged slot can mean recovery of the previous revision. If both are damaged, keep both files and investigate before resetting the app. A failed save leaves the previous in-memory list intact. This is a prototype, so keep important tasks elsewhere while testing.

## CrossFolio Home 0.1.0 development build

A home screen for the Picco with a timer, a paper and messages. All news, messages, saved articles, weather, parcel and bus times are mock data. Nothing uses the network.

1. Install the CrossFolio Picco firmware. Other firmware can run the app, but the clock then waits for a touch, a countdown cannot end by itself and every swipe acts on the covers.
2. Copy `crossfolio-home` from the archive into `/plugins/` on the SD card. It holds the app and three sample books. When building from source, add `applications/crossfolio-home/books/*.epub` to the built plugin folder. Copy the files of `crossfolio-todo` too, and leave its `tasks-a.dat` and `tasks-b.dat` in place.
3. Enable Plugins under Settings → Connectivity. Choose CrossFolio under Settings → Display → Home Launcher.

Home shows two tasks due today from Todo's own files, so finishing one there or here is the same. Tasks opens Todo. Books open in CrossPoint's reader. **Reading** opens CrossPoint's Library with your own books. Transfer and Settings are CrossPoint's screens.

On Picco, opening a file under `/plugins/crossfolio-home/articles/` in CrossPoint's reader leaves Recents unchanged. This folder is reserved for Paper downloads. Existing entries and the reader's resume behavior stay unchanged.

Swipe the covers sideways to change the item, the status bar to change the message and the bottom row for more apps. Tap the title to switch between Today, Articles, Books and Reading list. Swipe an article up to remove it. Swipe down for a large clock and the battery.

A running countdown can end up to five seconds late. It ends on the panel only in Home and Timer: open a book, Tasks or Settings and you see the result on return. While the reader sleeps nothing updates: set the sleep timeout to suit. The reader does not wake for a finished timer. To return to CrossPoint's Home, hold the top left corner.

The state is one JSON file, `home.dat`, in the plugin folder. Delete it to restore the sample data. Replies hold up to 200 bytes. Home shows characters outside its Latin set as "?". If it cannot be read, the app starts with the sample data.

Dessen has no timer event and its swipes have no position. [The host](src/activities/plugins/DessenAppActivity.cpp) sends both to this one app as long presses in the top left corner, which a finger's long press never reaches in a home app. `assets/build.py` packs the pictures and fonts and writes the sample books.

## Development and updates

Use the repository's PlatformIO setup, Dessen CLI 0.3.0 and Rust via rustup. The app's toolchain file pins the compiler and Cargo.lock pins XPUI and its backend. Run from the repository root.

```sh
bash applications/ci/test.sh
pio run -e picco
git fetch upstream develop:refs/remotes/upstream/develop
python3 applications/ci/check_dependencies.py
```

For an offline integration test, put `eink-qemu` 0.12.2 on PATH and run `python3 applications/ci/picco_keyboard.py` after both builds. It boots the full firmware with a fresh virtual SD card and exercises rapid typing, key edges, swipes, sentence correction, undo, punctuation, both languages and task persistence. It checks that a learned word survives reboot and disappears after clearing. A note edit can be corrected but must leave history empty. The script prints the run directory under the ignored app build folder. Use real hardware to measure typing speed and ghosting.

`python3 applications/ci/picco_home.py` needs the same builds. It checks Home on five emulated readers at once: gestures, tasks, a countdown, a reply and CrossPoint's own screens.

The desktop runner has an ASCII-only snapshot font. It draws boxes for non-ASCII characters. Unicode persistence and keyboard matching have separate tests. Verify actual glyphs on the device. Quiet uses its own header and touch targets in XPUI. The optional Dessen screen standards report differences in the top offset and height of the bar.

The Actions workflow is an inactive template at `applications/ci/crossfolio.yml`. To enable it, publish it as `.github/workflows/crossfolio.yml` using an account authorized for workflow changes. Monday checks require Actions enabled on the fork and the workflow present on its default branch. Use picco as that branch if keeping develop as a clean mirror. Enable notifications for failed Actions runs. The update report intentionally fails when any watched Git revision changes. A second job tries a temporary upstream merge and XPUI refresh with the same tests and firmware build. Neither job publishes or automatically accepts updates. Check release notes, render differences, heap, stack, input and real panel behavior before accepting lockfile or submodule changes. Check the Dessen CLI release separately when changing the runtime.

## Build status

The Picco development image is for the Picco app partition only. Keep an independent stock-flash backup and recovery path before testing. A Picco has been flashed and tested with injected taps. Typing with real fingers has not been measured. The test binary is built using the picco development profile with serial logging. No production release is implied.

## Work log

Add the newest entry first.

### 2026-12-27: CrossFolio Home 0.1.0 and Todo 0.3.0

- Added the home app with mock data, and the firmware's clock ticks and swipe positions for it. Todo has the same back arrow as the other apps and reads its files through `store.rs`, which Home shares.
- Added one full refresh when the keyboard closes over a Dessen app.
- The screen tests and the emulator tests passed. Installed on the Picco over USB and Wi-Fi. Only the app partition changed, and both task files read back unchanged. Home, Tasks and the reader open. The [Home checks](docs/crossfolio-roadmap.md#next-picco-session) are open.

### 2026-12-25 — Quiet in Todo 0.2.0

- Built the app separately from firmware. The five 88-pixel rows use independent 76-pixel-wide completion targets. XPUI borrows the title, due date and note from the existing task. A four-byte mask holds the positions of toggled tasks. The CF01 snapshots and keyboard prompts are unchanged.
- In the Picco emulator, checking the first sample task changed 103 pixels in the row and 644 in the footer as it switched from Demo tasks to Saved locally. The next check and its undo each changed only 103 pixels. These are differences between final frames. Verify residue, responsiveness and contrast on the physical panel.
- To reproduce, start with the six sample tasks on a disposable card. Check the first and second rows, uncheck the second, tap the far right of Call Max, then go back. Verify the parcel appears in Done. Reopen it and return to Inbox.

### 2026-12-25 — Picco installation and review through `6eb38142`

- Installed Todo 0.1.0 at `/plugins/crossfolio-todo/` on the Picco. Verified the executable, icon and manifest against the tested package. Enabled Plugins and safely ejected the drive. The Todo binary is unchanged across the three later firmware commits.
- Reviewed rotation, the new correction models and the handoff fixes. The prior keyboard's prediction-based letter edges have been replaced by geometric hit areas and word-level correction. The current commit's real-device typing results remain open.
- See the [CrossFolio roadmap](docs/crossfolio-roadmap.md) for what has been tested, what needs fixing and how to repeat the hardware checks. Older work-log entries describe the builds available at the time.

### 2026-12-25: hit areas that follow the text

- The previous keyboard version had replaced the older prediction in the gaps between letters with fixed areas. This brings it back for all four sides of a key.
- Checked with simulated fingers on 1,000 unseen sentences, with a miss pattern estimated from one screenshot: wrong taps fell from 3.4 to 1.8 in 100, and wrong words after correction from 4.9 to 3.9 in 100. It also helped for careful, sloppy and drift-free fingers and for names the dictionary lacks. About 3 in 1,000 taps that were right before are now wrong. Larger areas without prediction barely helped.
- The unit test, the Picco build and the emulator keyboard test pass. Not checked: real fingers, and no handoff review of this change.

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
