# map23 Code Explanation for Humans

This document explains how `map23` works in plain language. It is meant for a human developer taking over the project.

Main source file: `src/Map23.cpp`

## Big picture

`map23` is a VCV Rack module that listens to MIDI and uses it to control other modules' parameters.

The code has two main parts:
1. **Module logic** (`struct Map23 : Module`) — stores mappings, listens to MIDI, applies mappings, saves/loads state.
2. **UI logic** (`struct Map23Widget : ModuleWidget`) — draws/places controls, handles buttons/menus/shortcut polling, updates status text fields.

There is also a small helper for read-only text fields (`ReadOnlyTextField`).

## Core data model

### One mapping slot (`SlotMapping`)
Each of the 92 slots stores:
- whether the slot is enabled
- whether it has a target (a VCV parameter somewhere in the patch)
- target module ID + parameter ID + human-readable names
- MIDI message type (CC, Note, Pitch Bend, 14-bit CC, NRPN)
- MIDI channel and number(s)
- min/max output range
- slew (smoothing) amount
- runtime values for smoothing (`lastOutputValue`, `smoothedValue`)

This is the data that gets saved/loaded and exported/imported.

### Module state (`Map23`)
Important state:
- `slots[92]` — all mapping slots
- `selectedSlot` (param) — which slot the UI is editing
- `learnState` — current learn mode state:
  - `LEARN_IDLE`
  - `LEARN_TARGET` (waiting for user to touch a VCV control)
  - `LEARN_MIDI` (waiting for MIDI / waiting to confirm pending MIDI)
- `hasPendingMidi` + `pendingMidi*` — a captured MIDI mapping waiting for confirmation
- `midiInput` — Rack MIDI input device/driver settings
- status/last MIDI display strings
- undo/history tracking (`history`, `undoRedoState`, `lastCapturedUndoState`)

## How the learn flow works

The learn flow is a small state machine.

### 1) Start learn (`startLearn()`)
- If already learning, it cancels.
- Otherwise it moves to `LEARN_TARGET`.
- It stores a snapshot of current parameter values (`captureParamSnapshot()`), used as a fallback target-detection method.
- Status becomes “Listening for target parameter”.

### 2) Capture target (`setMappedTarget(...)`)
When a target parameter is identified:
- The selected slot stores the target module/param IDs and names.
- `learnState` becomes `LEARN_MIDI`.
- Status becomes “Listening for MIDI”.
- MIDI detection state is reset.

Target capture happens from:
- `onParamChange()` (normal Rack touched-param callback), or
- `processLearnTargetScan()` fallback (UI thread scans for one changed parameter).

Self-mapping is blocked (`isOwnParam()`), so map23 cannot map its own controls.

### 3) Capture MIDI as pending (`captureMIDI(...)`)
When MIDI comes in during `LEARN_MIDI`:
- map23 parses/detects the message type.
- It stores the result in `pendingMidi*` fields.
- It sets `hasPendingMidi = true`.
- It updates status to “MIDI captured. Press Confirm mapping to save”.
- It does **not** save the mapping to the slot yet.

This is important: capture and confirm are separate steps.

### 4) Confirm mapping (`confirmPendingMapping()`)
When the user confirms:
- The pending MIDI values are copied into the selected slot.
- Slot is enabled and marked as having a target (if target exists).
- Learn state returns to idle.
- Status becomes “Mapped”.
- Undo history is committed (`markUndoCommit()`).
- A flag is set so the UI can move focus to the Status param for spoken feedback.

## How MIDI is processed

### MIDI input
`midi::InputQueue midiInput` receives MIDI messages from the selected device.

In `process()`:
- The module reads MIDI messages from the queue.
- If in MIDI-learn mode, messages are passed to `processMidiMessage(...)` for capture.
- Regardless of learn state, messages are also used to update “Last MIDI value” and to apply mappings.

### MIDI type detection
`parseMidiForLearn(...)` auto-detects:
- Note (note on/off)
- CC
- Pitch Bend
- 14-bit CC (MSB+LSB pattern)
- NRPN (CC 99/98/6/38 sequence)

There is also `detectMidiTypeFromMessage(...)` used as a simpler detector.

The code keeps some “recent CC” history to recognize 14-bit CC pairs and NRPN sequences.

## How mappings are applied to VCV params

`process()` loops through all slots every audio/process tick:
- skip disabled slots or slots with no target
- find the target module/param
- if missing, report missing-target status (when idle)
- compute target value from MIDI + min/max settings
- apply slew smoothing if enabled
- set the parameter value with `setValue()`

### Note behavior
For Note mappings:
- note-on with velocity > 0 toggles the target between min and max
- note-off is ignored for toggling

This gives “button press” behavior instead of “hold down” behavior.

### Other MIDI types
- CC / 14-bit CC / NRPN: scaled to 0..1 then mapped to min/max
- Pitch Bend: centered and scaled to min/max

## Undo/history

map23 integrates with Rack’s undo system.

- `captureUndoState()` snapshots current slot settings.
- `undo()` / `redo()` restore snapshots.
- Menu actions call history push helpers directly.
- Learn/confirm changes mark undo state as dirty and flush later from the UI thread (`flushUndoCapture()`), because some changes happen outside normal param-event paths.

## Save/load and import/export

### Patch save/load
`dataToJson()` / `dataFromJson()` store:
- selected slot
- status text
- MIDI input device settings
- all 92 slots and their mapping fields

This is how mappings travel with the patch.

### Export/import JSON
The module context menu can export/import a separate mappings JSON file:
- format id: `map23-mappings`
- `formatVersion`: 1

Import validates/clamps values and ignores bad/unknown data safely where possible.

## UI and RackAccess choices

### Why standard controls
The module uses standard Rack params/widgets/menus so RackAccess can see and navigate them.

### Status feedback
There are two status displays:
- `Status` param (standard control; value display shows status text)
- `Mapping status` read-only text field

This was done because RackAccess does not automatically speak arbitrary text changes. The Status param gives RackAccess something standard to read.

### Focus behavior (important)
A previous version moved focus to a text field on status changes and caused keyboard navigation lockups. That was removed.

Current compromise:
- no focus stealing during target/MIDI capture
- on confirm/cancel/no-pending-confirm, focus moves to the `Status` param (safe, standard param widget)

## Shortcut handling (Command+Shift+1)

The shortcut is intended to:
- start learn (when idle / no pending confirm)
- confirm mapping (when pending MIDI exists)

Implementation uses two paths:
1. key event handlers (`onHoverKey`, `onSelectKey`)
2. GLFW polling in `Map23Widget::step()` as a fallback (checks key state each frame)

Because multiple widgets can exist, a static one-frame guard (`lastShortcutFrame`) prevents the same key press from triggering twice.

### Known issue
Logs show the shortcut is intermittent in real use (sometimes triggers, sometimes not). The reliable actions are the on-screen buttons and module context menu items.

## Logging

`map23Log()` writes to:
- `~/Library/Application Support/Rack2/map23-debug.log`
- Rack `log.txt` via `INFO(...)` with `[map23]` prefix

This is the main way to debug learn/shortcut/MIDI issues without needing the user to inspect internals manually.

## Practical “gotchas” for future changes

- Do not reintroduce focus-stealing to text fields.
- Keep param names and grouping stable and clear for RackAccess.
- If you change the learn flow, update both code and docs.
- If you package a test build, verify the `.vcvplugin` actually contains your changes (extract and check strings/symbols if needed). A stale package copy happened once.
- Restart Rack after installing an updated plugin.
