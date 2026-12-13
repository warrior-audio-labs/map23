# map23 Developer Handover

## Project
- Plugin/module: **map23** (Warrior Audio Labs)
- Repo: `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules`
- Purpose: RackAccess-first MIDI mapping module for VCV Rack (VoiceOver/macOS blind-user workflow)

## What map23 does
map23 maps incoming MIDI messages to VCV Rack parameters.

- 92 mapping slots
- One selected slot at a time (focused-slot workflow)
- Standard Rack params/ports/menus (no hidden mouse-only gestures)
- MIDI learn flow with confirm step (no auto-save on MIDI capture)
- MIDI types: CC, Note, Pitch Bend, 14-bit CC, NRPN (no SysEx)
- Note mappings toggle on note-on
- Patch JSON save/load + JSON export/import for cross-machine portability

## Build / package
Prereqs:
- VCV Rack SDK 2.x installed (this machine: `~/Rack-SDK`, Rack 2.6.6)

Build:
```bash
cd "/Users/studiomac/Documents/open code projects/VCV Rack accessible modules"
make -j4 RACK_DIR="$HOME/Rack-SDK"
```

Package:
```bash
make dist RACK_DIR="$HOME/Rack-SDK"
```

Output package:
- `dist/map23-2.0.0-mac-arm64.vcvplugin`

Test install path used in this project:
- Copy package to: `/Users/studiomac/Desktop/test builds/mac/map23/map23-mac-arm64.vcvplugin`
- Install plugin in Rack, then quit/reopen Rack (Rack loads plugins at startup)

Installed plugin location (macOS Rack 2 user dir):
- `~/Library/Application Support/Rack2/plugins-mac-arm64/map23/`

## Important workflow notes (project-specific)
- Do not gatekeep tasks on user runtime testing/validation. User tests at end of full build cycle.
- User requested no build number in filename for this test cycle.
- User requested no clean install for this test cycle.
- Always get permission before deleting/changing files (including cache cleanup).

## User-facing mapping flow
1. Select `Slot`.
2. Press `Learn mapping` (or module menu **Start/cancel learn mapping**).
3. Touch/move the target VCV parameter.
4. Move/press the MIDI control (map23 captures a **pending** mapping and auto-detects MIDI type).
5. Press `Confirm mapping` (or module menu **Confirm pending mapping**) to save.

Cancel learn by pressing learn again.

## Controls / UI
Main controls:
- `Slot` (1-92)
- `Status` (shows status text; value changes are bumped to help RackAccess announce changes)
- `Learn mapping`
- `Confirm mapping`
- `Clear slot mapping`

Per-slot mapping settings:
- `Slot enabled`
- `Message type`
- `MIDI channel`
- `MIDI number`
- `Minimum`
- `Maximum`
- `Slew`

Read-only text fields:
- `Mapped target`
- `Mapping status`
- `Last MIDI value`

Module context menu:
- MIDI device setup (`appendMidiMenu`)
- Start/cancel learn mapping
- Confirm pending mapping
- Clear selected slot mapping
- Copy selected slot mapping
- Paste selected slot mapping
- Clear all slot mappings
- Export mappings (JSON)...
- Import mappings (JSON)...

## Files to know
- `src/Map23.cpp` — main module + UI + MIDI learn/mapping logic (most of the code)
- `src/plugin.hpp` / `src/plugin.cpp` — plugin/model registration
- `res/Map23.svg` — panel
- `plugin.json` — plugin metadata
- `MemoryWrites.md` — project decisions/debug history
- `map23 README for humans.md` — plain-language user guide
- `MIDI Mapping Module Control Spec.md` / `MIDI Mapping Module Design.md` / `MIDI Mapping Module Implementation Plan.md` — design docs

## Debugging
- Dedicated debug log: `~/Library/Application Support/Rack2/map23-debug.log`
- Rack log: `~/Library/Application Support/Rack2/log.txt` (look for `[map23]`)
- Useful logged events: learn start/cancel, target captured, MIDI received/captured, mapping confirmed, shortcut triggered, export/import failures.

## Known issues / caveats
- **Command+Shift+1 shortcut is intermittent** in real Rack/RackAccess use. It sometimes fires, sometimes doesn’t. Reliable paths are buttons and module context menu actions.
- Spoken feedback is limited without causing focus traps. Current compromise: focus moves to `Status` only on confirm/cancel/no-pending-confirm.
- Target capture depends on touched-param detection plus a conservative fallback (single changed param while learning). Needs real RackAccess workflow testing.
- 14-bit CC/NRPN handling is practical but simplified in places.
- No runtime user-test cycle completed in this handover state (by project workflow).

## Safe change guidelines
- Keep controls standard Rack widgets/params.
- Preserve clear names and contiguous group order.
- Do not steal focus during learn/capture (caused keyboard lockup previously).
- Verify package contents before copying test builds (stale package copy happened once).
