# MemoryWrites - map23 Project

## Purpose
Persistent memory for the map23 (Warrior Audio Labs) VCV Rack accessible module project.
This file records what has been done so far and the current project state.

## Session/setup actions completed
- Renamed this OpenCode session to: `VCV Rack accessible modules`.
- Moved the session working directory to: `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules`.
- Did not touch or move files in the previous project directory (`/Users/studiomac/Documents/open code projects/computer tasks`).

## Project context (from AGENTS.md)
- User is a totally blind VoiceOver user running macOS.
- User runs VCV Rack with the RackAccess plugin.
- Project purpose: design and build accessible VCV Rack modules that adhere to and conform to the RackAccess design philosophy.
- RackAccess compatibility is first and foremost.
- Accessibility, stability, reliability, and cross-machine compatibility are required.
- Do not gatekeep tasks on user testing/runtime validation requirements. User will test at the end of the full build cycle.
- Group related controls sensibly next to each other (for example, gate controls together, length controls together). Keep functional groups contiguous in both panel layout and RackAccess tab order.

## Required references
- Local design reference: `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules/Designing for Rec Access.md`
- RackAccess project: https://github.com/RaisedBar/RackAccess

## Files created/updated
- Created `AGENTS.md` in project root.
- Updated `AGENTS.md` with testing/validation workflow rule.
- Updated `AGENTS.md` and `Designing for Rec Access.md` and `MIDI Mapping Module Design.md` with control-grouping rule.
- Created `MIDI Mapping Module Design.md`.
- Created `MIDI Mapping Module Control Spec.md`.
- Created `MIDI Mapping Module Implementation Plan.md`.
- Created plugin skeleton files:
  - `.gitignore`
  - `plugin.json`
  - `Makefile`
  - `src/plugin.hpp`
  - `src/plugin.cpp`
  - `src/Map23.cpp`
  - `res/Map23.svg`
- Created this `MemoryWrites.md`.

## Confirmed module identity
- Brand: `Warrior Audio Labs`
- Plugin name: `map23`
- Plugin slug: `map23`
- Module name: `map23`
- Module slug: `Map23`

## Agreed design decisions (map23 MIDI mapper)
- Inspired by Stoermelder MIDI-CAT XL workflow/value, but RackAccess-first.
- Focused-slot front panel design (not 92 separate slot buttons).
- Total slots: 92.
- One `Slot` selector chooses which slot is edited.
- Streamlined learn workflow:
  1. Press `Learn mapping` on module.
  2. Navigate to target VCV Rack control and move/press it.
  3. Module captures target automatically.
  4. Module automatically switches to MIDI listen mode.
  5. Move/press MIDI controller control.
  6. Module captures MIDI and saves mapping automatically.
- No separate trip back to MIDI-learn button.
- No global Enter-to-confirm shortcut (conflicts with RackAccess).
- MIDI message type is auto-detected during MIDI learn; fields remain manually editable.
- Supported MIDI message types (v1): `CC`, `Note`, `Pitch Bend`, `14-bit CC`, `NRPN`.
- `SysEx` is dropped completely.
- Mappings must be movable across machines (patch/preset JSON + export/import JSON).

## Toolchain/setup checks and actions
- Checked Mac toolchain (read-only): arm64 Mac, VCV Rack 2 Free 2.6.6 installed at `/Applications/VCV Rack 2 Free.app`, Rack user dir at `~/Library/Application Support/Rack2` (includes `plugins-mac-arm64` and `rack-access-log.txt`), build tools present (`make`, `clang`, `clang++`, `git`, `cmake`, `jq`, `zip`, `unzip`, Xcode tools at `/Applications/Xcode.app/Contents/Developer`).
- `RACK_DIR` was not set and no Rack SDK was found initially.
- Downloaded official SDK: `https://vcvrack.com/downloads/Rack-SDK-2.6.6-mac-arm64.zip`.
- Extracted SDK to: `/Users/studiomac/Rack-SDK` (`~/Rack-SDK`).
- Added to `~/.zshrc`:
  - `# VCV Rack SDK`
  - `export RACK_DIR="$HOME/Rack-SDK"`

## Git
- Initialized local Git repo in project folder.
- Configured local repo identity (local only):
  - `user.name = Warrior Audio Labs`
  - `user.email = local@localhost`
- Commits:
  - `eb2a01b` Initial map23 plugin skeleton and design docs
  - `ecef58e` Make status and target displays tabbable read-only text fields
  - `baf4cbf` Improve MIDI learn/runtime handling and add JSON export/import
  - `57ac7c3` Tidy target learn fallback code
  - `94b8a9d` Harden NRPN/14-bit handling and add slot copy-paste
  - `d6fbf5e` Add control-grouping rule to agents and design docs
  - `f7c25cf` Add control-grouping rule to Rack Access design reference

## Build status
- `make -j4 RACK_DIR="$HOME/Rack-SDK"` compiles and links successfully (`plugin.dylib` produced).
- Known warning: libc++ platform support warning from SDK/toolchain setup (no build error).

## Current code implementation status (map23)
Implemented (code-complete, not user-tested):
- 92-slot focused-slot data model.
- Standard Rack params with clear labels: `Slot`, `Learn mapping`, `Clear slot mapping`, `Slot enabled`, `Message type`, `MIDI channel`, `MIDI number`, `Minimum`, `Maximum`, `Slew`.
- Tabbable read-only text fields for `Mapped target`, `Mapping status`, and `Last MIDI value` (in tab order).
- Streamlined learn state machine (target listen -> MIDI listen -> auto-save mapping; cancel by pressing Learn again).
- MIDI input device selection via context menu (`appendMidiMenu`).
- Target capture using touched parameter (standard Rack touched-param path).
- MIDI auto-detect/capture for CC/Note/Pitch Bend/14-bit CC/NRPN (with fallbacks/manual override).
- MIDI-to-parameter mapping application with min/max/slew.
- Patch JSON save/load for mappings and MIDI input settings.
- Export/import mappings JSON (`map23-mappings` formatVersion 1) via context menu.
- Context menu actions: clear selected slot, copy selected slot, paste selected slot, clear all slots, export/import JSON.
- Undo/history integration:
  - Menu actions (clear/copy/paste/import/clear-all) push ModuleChange history.
  - Learn-capture MIDI mapping commits capture undo state and are flushed from UI thread.
  - On-panel clear button uses the same undo capture path.
- Missing-target feedback: selected slot shows `(missing)` in mapped target text and status reports `Missing target` when target module/param no longer exists.
- Control grouping/layout pass: controls grouped as slot/navigation, status feedback, learn/clear actions, MIDI mapping settings, output range/smoothing.

## Known gaps / remaining work
- Target capture robustness may still need refinement for some RackAccess keyboard workflows because it relies on touched-parameter detection.
- NRPN 14-bit data handling is improved but still simplified in some cases.
- 14-bit CC learn falls back to plain CC when no LSB follows (safe fallback; manual override available).
- Panel visual layout completed (functional grouped layout aligned to controls; can still be refined after user testing).
- No user runtime testing has been performed (by design; user tests at end of full build cycle).

## Latest commits
- `9f33f41` Harden undo/history, missing-target feedback, and add last MIDI value field
- `758dc11` Add conservative keyboard-friendly target-learn fallback
- `0ef5a3c` Complete visual panel layout and align control positions
- `0f5bc4d` Move target learn to UI thread and harden learn snapshot fallback

## Sweep/fixes completed before test build
- Moved target-learn touched-param/snapshot scanning from engine thread to UI thread (stability fix).
- Added `needsLearnSnapshot` flag so snapshot capture happens in UI thread.
- Kept conservative single-parameter-change fallback for keyboard workflows.
- Verified build passes after sweep.

## Test build
- `dist/map23-build2-mac-arm64.vcvplugin` (build 2, mac-arm64)

## Next recommended step
User end-of-cycle test in VCV Rack + RackAccess. Then fix issues found from real feedback.

## Update (2026-12-04, later test cycle)

### User workflow/decision updates
- Learn flow changed from auto-save to confirm step:
  1. Select slot.
  2. Press `Learn mapping` (or shortcut) to start target learn.
  3. Touch target VCV control.
  4. Move MIDI control; mapping is captured as **pending** (not saved yet), MIDI type auto-detected.
  5. Press `Confirm mapping` (or shortcut) to save mapping.
  6. Pressing learn again while learning cancels.
- User requested shortcut: started as Command+L, changed to **Command+Shift+1** (Command+L was not firing; also not a standard VCV Rack shortcut).
- Shortcut intended behavior: start learn when idle/not pending-confirm, confirm when MIDI is pending.
- Shortcut scope decision: should work while map23 is in learn mode (even if on another module). Current implementation is global for the map23 module widget instance (best-effort).
- Spoken feedback compromise accepted: on **confirm/cancel/no-pending-confirm** only, focus moves to `Status` param so RackAccess can speak it; focus stays there (no auto-return). No focus jumping during target/MIDI capture.
- User said this test cycle is **not a clean install** and test build filename should have **no build number**.

### Code changes made (this cycle)
- `src/Map23.cpp`:
  - Added confirm-step learn flow (`confirmPendingMapping`, `hasPendingMidi`, pending MIDI state fields).
  - Note mappings toggle on note-on (momentary-hold issue fixed in code; needs user validation).
  - Added `Status` param (`STATUS_PARAM`) that exposes status text via `StatusParamQuantity::getDisplayValueString()` and bumps value on status changes to help RackAccess announce value changes.
  - Added debug logging to `~/Library/Application Support/Rack2/map23-debug.log` and Rack `log.txt` with `[map23]` prefix (`map23Log`).
  - Removed focus-stealing to status text field (caused keyboard navigation lockup). Read-only text field is non-trapping.
  - Added focus move to `Status` param only on confirm/cancel/no-pending-confirm (`focusStatusParamOnChange` flag).
  - Blocked self-map23 target capture (`isOwnParam` checks module/model).
  - Shortcut handling: `onHoverKey`/`onSelectKey` + GLFW polling fallback in `Map23Widget::step()`; logs `Command+Shift+1 shortcut triggered...` with moduleId/slot/learnState/pending.
  - Added one-frame global shortcut guard (`lastShortcutFrame`) to avoid double-trigger across multiple map23 widgets.
  - Added module context menu actions: `Start/cancel learn mapping` and `Confirm pending mapping`.
- `res/Map23.svg`: added Status label/control position.
- `plugin.json`: module/plugin identity already set to `map23` / `Map23`.

### Debug/log findings
- Log path: `~/Library/Application Support/Rack2/map23-debug.log` (also mirrored to Rack log as `[map23]`).
- Confirmed from logs: target capture works, MIDI learn/capture works, confirm works, note toggling uses note-on values.
- Command+L was not firing (no trigger log lines). Command+Shift+1 fires intermittently in real use; logs show some triggers for learn/confirm but misses too. Root cause not fully resolved (likely Rack/RackAccess key routing/focus timing). Buttons/menu actions are reliable.
- One observed bug: map23 captured its own Status param as target; fixed by blocking self-map23 targets.

### Build/package/install notes (important)
- Working build command: `make -j4 RACK_DIR="$HOME/Rack-SDK"`.
- Package command: `make dist RACK_DIR="$HOME/Rack-SDK"` (creates `dist/map23-2.0.0-mac-arm64.vcvplugin`).
- Test build copy target used by user: `/Users/studiomac/Desktop/test builds/mac/map23/map23-mac-arm64.vcvplugin` (no build number in filename, per user request).
- **Mistake found 2026-12-04:** a stale package was copied to Desktop once; the desktop `.vcvplugin` did not contain new menu strings even though source/build had them. Before copying, verify package contents, e.g. extract and `strings map23/plugin.dylib | grep "Start/cancel learn mapping"`.
- Installed Rack plugin path on this machine: `~/Library/Application Support/Rack2/plugins-mac-arm64/map23/` (contains `plugin.dylib`, `plugin.json`, `res/`). Copying only to Desktop does NOT update the installed Rack plugin.
- Rack must be quit/reopened after installing updated plugin (dylib is loaded at startup).
- Latest copied package (verified): `/Users/studiomac/Desktop/test builds/mac/map23/map23-mac-arm64.vcvplugin` (hash `c242cf35329f8fadb65c32c9e758e3647922f203`, contains new context menu strings).

### Current status
- Mapping flow works (user reports generally happy).
- Reliable controls: `Learn mapping` button, `Confirm mapping` button, module context menu actions.
- Intermittent: Command+Shift+1 shortcut.
- Spoken feedback: no automatic speech while moving around modules; Status param/focus-on-confirm-cancel compromise is in place but limited.
- User still needs to install the verified test build and restart Rack to see new context menu items.

## 2026-12-05 - Group learn idea (design agreed, not implemented)

### User-proposed workflow (preferred)
- Activate group learn.
- Select/touch a VCV target, make a MIDI move, store as staged (in memory).
- Repeat target -> MIDI -> staged for multiple controls.
- Then save all staged mappings at once.
- Cancel discards staged mappings.

### Confirmed details
- Auto-advance to next slot after each staged pair (recommended/confirmed by user).
- Context-menu actions are acceptable (like existing learn/confirm menu actions).
- Normal single learn must remain unchanged.

### Notes for future implementation
- Needs staged mapping state (not committed until save).
- Needs clear status feedback (e.g. "Staged 2 mappings. Touch next target..." / "Waiting for MIDI...").
- Needs safe cancel and one undo commit for the whole saved batch.
- Must remain RackAccess-friendly (standard menu items/params, no hidden gestures).

### Spec doc
- Added `MIDI Mapping Module Group Learn Spec.md` with confirmed workflow (target -> MIDI -> staged, auto-next-slot, save all/cancel, context menu actions).

- User confirmed agreement with group learn spec (2026-12-05).

## 2026-12-05 - Group learn implemented (code-complete)

### Implemented
- Context menu actions: `Start group learn`, `Save group learn`, `Cancel group learn`.
- Flow: target -> MIDI -> staged (in memory), auto-advance to next empty slot, repeat; save commits all staged mappings at once; cancel discards.
- Group learn is mutually exclusive with normal single learn.
- Skips already-mapped slots when auto-advancing.
- One undo history entry for saved batch.
- Status/focus-status updates for group learn steps.

### Files changed
- `src/Map23.cpp` (group learn state machine, menu, MIDI/target integration)
- `MIDI Mapping Module Group Learn Spec.md` (spec)
- `MemoryWrites.md`

### Build
- `make -j4 RACK_DIR="$HOME/Rack-SDK"` passes after implementation.
- Test build copied to `/Users/studiomac/Desktop/test builds/mac/map23/map23-mac-arm64.vcvplugin` (2026-12-05, no build number, no clean install).
- Deferred possible task (2026-12-10, do not implement without explicit future user go-ahead): opt-in spoken MIDI-move feedback without moving focus, via macOS accessibility announcement from a throttled worker thread (default Off, appended param). User declined for now: any crash risk is unacceptable in a live environment, and the existing Status-focus announcement approach already proved unreliable in map23. Full risk/design note recorded in the main workspace MemoryWrites.md (2026-12-10 entry on deferred ConFlyp/Map23 spoken MIDI feedback).
