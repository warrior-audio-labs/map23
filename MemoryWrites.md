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
