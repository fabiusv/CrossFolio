# CrossFolio status and roadmap

Updated 27 December 2026 for the BOOX Picco. The original keyboard review covered [`picco` at `6eb38142`](https://github.com/fabiusv/CrossFolio/commit/6eb38142b6a41b0f4a8d9f2db594ffe6cba74f4b). This page tracks the fork. [CROSSFOLIO.md](../CROSSFOLIO.md) covers controls, installation, storage formats, development commands and the work log. [ROADMAP.md](../ROADMAP.md) belongs to upstream CrossPoint.

**Hardware feedback on Todo 0.2.0.** Keep Quiet and the existing keyboard layout. The owner likes the UI and reports visible ghosting, especially after closing the keyboard. The Picco reported firmware `19333df9` during the Wi-Fi installation.

**Approved for the next hardware test.** The owner accepts a brief flash and possible delay when closing the keyboard. On Picco, the [Dessen host](../src/activities/plugins/DessenAppActivity.cpp) requests one full refresh of the next frame after OK or Back. Typing and ordinary task taps retain their existing refresh policy. The local firmware build passed emulator checks. Installation and physical testing are pending. Updating the Todo plugin alone cannot change this behavior.

The owner resumed the other apps on 27 December. [CrossFolio Home 0.1.0](../CROSSFOLIO.md#crossfolio-home-010-development-build) holds the dashboard, timer, paper and messages with mock data. It passed emulator checks and is installed on the Picco. Physical testing is pending.

On the same panel and brightness, compare saving and cancelling a title and a note. Try portrait and both keyboard rotations. Look for leftover key outlines and time the return. Check that the next checkbox tap does not trigger a second cleanup. Until the firmware is tested, the control center’s Refresh tile provides a manual comparison.

## Design decision

[Quiet](../CROSSFOLIO.md#design-direction) is the default for the project. Preserve the open space and simple controls of the Light Phone direction. Use Daybook’s glanceable information selectively. Each extra detail should help the reader decide whether to open the item. The first experiment adds due dates and note previews while showing five tasks per page. The dashboard is now the Home app.

## What is running

| Component | Evidence | Still open |
| --- | --- | --- |
| Picco firmware | The first hardware install used the Keyboard 0.2 image. The original 16 MiB flash was backed up and verified. Only the application slot changed. Serial logs confirmed Home, Library, Settings, File Browser and Frontlight. | The work log records later keyboard testing, but the latest review fixes have no confirmed device run. Identify the running build before comparing results. |
| Todo 0.2.0 | Installed Quiet over Wi-Fi on the Picco reporting firmware `19333df9`. Backed up Todo 0.1.0 first. Read back the three package files and verified both task snapshots were byte-for-byte unchanged. | Owner tested the layout. Check keyboard residue after the firmware experiment. |
| Local data | Six sample tasks, Inbox, Today, Done, notes, due dates, completion, deletion and mock sync. Two alternating snapshots give recovery from one damaged save. | Check recovery and storage limits on a disposable test card. There is no live backend. |

The firmware and Todo are separate installs. Updating Todo alone cannot change the keyboard. Keep device backups, task snapshots and build products outside Git. The app-only image starts at `0xE0000` on the checked [Picco layout](../partitions_picco.csv). Recheck the device and backup before any subsequent flash.

## What changed since Keyboard 0.2

| Revision | Change someone typing will notice |
| --- | --- |
| [`19333df9`](https://github.com/fabiusv/CrossFolio/commit/19333df9) | Wider QWERTY keys, easier border taps, umlauts through suggestions, and a rotation button for portrait and both landscape directions. Todo stays in portrait. |
| [`2a6e0ca5`](https://github.com/fabiusv/CrossFolio/commit/2a6e0ca5) | Four taller rows, digits under **?123**, swipe up for Shift and swipe left to delete. Space or **OK** can correct the last six words. Immediate backspace undoes a correction. General prediction extends to Dessen apps and bookmark names. Learning remains limited to Todo titles. |
| [`6eb38142`](https://github.com/fabiusv/CrossFolio/commit/6eb38142) | Fixes punctuation after accepting a suggestion, protects earlier editing decisions and changes the handling of **OK** during a word check. A language switch makes the next check reconsider recent words. |

The later local revision `c425b1ab` restored context-sensitive hit areas. See [keyboard behavior](../CROSSFOLIO.md#keyboard). Keep keyboard tuning on hold unless new hardware tests show repeatable misses.

## Quiet test evidence

The 480 × 800 emulator screenshots show 103 changed pixels in a checked row. The footer also changes when the save status changes. Rows keep their places across page turns. The [screen scenarios](../applications/crossfolio-todo/tests/todo.scenarios) cover the edges of rows, check and undo, multi-page lists, full storage, read-only behavior, editing and filtering. The emulator does not predict actual panel ghosting.

These figures are for Todo 0.2.0. The local build passed three Rust tests, 38 screen scenarios and the Picco keyboard integration test, including all 16 saved titles after reboot. Todo requests 96,848 bytes. The screen tests measured 22,752 bytes of peak heap and 1,684 bytes of peak stack. Keep the existing 3,072-byte stack for the first hardware test despite the Dessen warning about unused headroom. The optional screen standards flag the custom header spacing.

## Earlier keyboard review evidence and limits

- **Host.** The current keyboard unit test passed with address and undefined-behavior sanitizers. The normal project suite passed three Rust tests, 21 XPUI screen scenarios and Dessen's app checks. Todo requests 98,016 bytes. These app numbers exclude native keyboard costs.
- **Emulator.** [The integration test](../applications/ci/picco_keyboard.py) passed on the inspected Picco build. It covered typing across Shift changes, gestures, suggestions, correction and undo, punctuation, both languages, restart, learning and clearing. Seven rapid taps produced five emulated refreshes. The test verified 16 saved titles on a fresh virtual card.
- **Rotation.** In a separate emulator run, typing `mil` in the first landscape position and `ch` in the second saved `Milch` to the portrait inbox. Reopening kept the keyboard in the second landscape position. Rotating back and cancelling left the list intact. Add this to the automated suite.
- **Hardware.** Earlier injected taps spaced 69 ms apart were accepted according to the [work log](../CROSSFOLIO.md#work-log). Injection skips finger contact and touch detection. It does not establish a human typing rate or tap-to-ink latency.
- **Footprint.** The two models contain 50,806 German and 49,236 English entries. Their files total 3,709,368 bytes. [The loader](../src/extensions/keyboard/Models.cpp) tries to retain 607,256 bytes of word lists in PSRAM after first use, with a flash fallback. The inspected Picco build is 9,114,656 bytes in a 15,138,816-byte slot. The earlier packaged 0.4 image is 9,114,064 bytes and differs from this build. Record the image hash with each run.

## Next Picco session

Use synthetic tasks. Record the firmware commit or image hash, app version, language, orientation, theme and whether the input came from a finger or a replay. Repeat the same phrases in each position.

| Check | What to try | What to record |
| --- | --- | --- |
| Home | Swipe the covers, status bar and bottom row. Finish a task. Run a one-minute countdown. Open a book, Tasks, Library, Transfer and Settings and return. Pull the control center over a running countdown and close it. Leave Home open for an hour with sleep set to Never. | Wrong swipe target, a countdown that does not end, a screen left behind by an overlay, residue around the clock and the battery used. |
| First launch | Home → Tasks → **+**, or Home → Plugins → Todo → **+** without CrossFolio Home. Save, reopen, complete and look under Done. | Missing plugin, first-open delay, persistence, ability to return Home. |
| Quiet list | Check two adjacent tasks, undo the second and tap the right end of its title. Tap the selected tab again. Review Done, then reopen the first task. | Whether the other rows move, how legible the secondary text is and whether checkmark residue remains. |
| Speed and ink | Type `Hallo Welt Tag Milch Brot` three times, then type continuously for 30 seconds. Include Q, P, A, L, Shift and the number layer. | Lost, doubled or reordered taps, pauses, retained letters and full refreshes. Separate raw misses from later autocorrection. |
| Corrections | In DE type `milvh und brpt kaufrn`. Try backspace immediately after a corrected space. Accept a suggestion and add a comma. Try an uncommon name. | Expected phrase `Milch und Brot kaufen`, restored original after undo, punctuation spacing and the exact saved title. |
| Language and rotation | Switch DE ↔ EN during a word check. Try a short left swipe, a long left swipe and an upward swipe. Rotate both ways, save and cancel. | Stale corrections, unintended gestures, wrong touch coordinates or failure to restore portrait. |
| Learning | Confirm `mopiru` twice, reboot and type `mo` in the same language. Use **Clear learned words** only if willing to lose all learned words in both languages. | Whether the suggestion survives reboot and disappears after a confirmed clear. |
| Reading | Open an EPUB, turn pages, set a bookmark, sleep, wake and return to Todo. | Reading position, orientation, frontlight and any visible residue after the keyboard closes. |

## Planned work, in order

1. **Check keyboard dismissal on the Picco.** Compare residual ink and the delay from one full refresh on return. Keep the Quiet layout unchanged during the comparison.
2. **Refine the design.** Use hardware feedback to decide how much secondary information to retain. Evaluate the date picker and editing before adding recurring tasks or lists.
3. **Keep the keyboard stable.** Retest typing and rotation as part of normal app use. Revisit hit areas only if measured misses justify it.
4. **Reuse working components.** Keep native input and display work in C++ and application screens in Rust with XPUI directly on Dessen. Home shares Todo’s persistence and dates through `store.rs` and `model.rs`. Make them a crate if a third application needs them. Keep one firmware and app monorepo. Minimize changes in upstream activities by moving correction coordination into the keyboard extension.
5. **Add utilities without a server dependency.** Home 0.1.0 has a timer, a sample paper and prominent books. Check them on the device, including sleep and wake.
6. **Defer networking.** Continue with mock REST data. A later backend belongs in a separate repository. Define retries, conflicts and deletion acknowledgements before switching Todo to real sync or scheduling newspaper delivery.

## Keeping upstream mergeable

At this review the fork was six commits ahead of `crosspoint-reader/develop` at `bc9d22c6` and zero behind. The tracked Dessen and XPUI branch tips matched the [lockfile](../applications/crossfolio-todo/Cargo.lock). The FreeInk SDK pin is two commits ahead of the upstream pin for Picco touch accuracy. Return to the upstream pin once it includes `0a463016`.

The [Actions template](../applications/ci/crossfolio.yml) is inactive. Until it is enabled on the fork's default branch, run the [manual update checks](../CROSSFOLIO.md#development-and-updates) weekly and before a device build. Trial upstream merges and dependency changes on a disposable branch. Compare locked and candidate builds, UI snapshots, memory use, keyboard tests and device behavior before accepting an update. Keep the upstream remote read-only. Only the owner contributes upstream.
