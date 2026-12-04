# MIDI Mapping Module Implementation Plan (Working)

## Purpose
This document defines how to implement the accessible MIDI mapping module in code. It is a practical build plan for this project.

Follow the locked decisions in:
- `MIDI Mapping Module Design.md`
- `MIDI Mapping Module Control Spec.md`
- `Designing for Rec Access.md` (local RackAccess design reference)

## Scope (v1 code-complete target)
- Accessible VCV Rack module for MIDI-to-parameter mapping.
- 92 mapping slots, focused-slot UI.
- Streamlined learn workflow (target then MIDI, automatic MIDI capture).
- Supported message types: `CC`, `Note`, `Pitch Bend`, `14-bit CC`, `NRPN`.
- No `SysEx`.
- Patch/preset persistence.
- Export/import JSON for cross-machine mapping transfer.
- RackAccess-first controls and visible status.

## Non-negotiables
- RackAccess compatibility first.
- Accessibility, stability, reliability, cross-machine compatibility.
- No gatekeeping on user testing/runtime validation.
- No mouse-only or hidden-gesture-only critical workflow.
- No file I/O in audio thread.
- No crashes on invalid import, missing device, or missing target.

## Proposed project structure (when code work starts)

Planned VCV plugin layout (standard):

```text
VCV Rack accessible modules/
  plugin.json
  Makefile
  src/
    plugin.hpp
    plugin.cpp
    AccessibleMidiMap.cpp
    MidiMapEngine.hpp
    MidiMapEngine.cpp   (optional split if needed)
  res/                  (optional panel/assets only if needed)
  docs or root *.md     (design/spec/plan docs)
```

Notes:
- Keep code simple and split only when it improves clarity/stability.
- Avoid unnecessary custom UI assets that create inaccessible behavior.

## Core data model

### Mapping slot
Each slot stores:

- `slotIndex` (1-92)
- `enabled` (bool)
- `hasTarget` (bool)
- `targetModuleId` (int64 or VCV module id type)
- `targetParamId` (int)
- `targetModuleName` (cached string)
- `targetParamName` (cached string)
- `messageType` (enum: CC, Note, PitchBend, CC14, NRPN)
- `midiChannel` (enum/int: Omni or 1-16)
- `midiNumber` (int; meaning depends on type)
- `nrpnMsb` / `nrpnLsb` or packed NRPN number (implementation choice, but portable)
- `cc14Msb` / `cc14Lsb` or packed representation (implementation choice, but portable)
- `minValue` (float 0..1)
- `maxValue` (float 0..1)
- `slewMs` (float)
- `lastMidiValue` (runtime/display)

### Module runtime state
- `slots[92]`
- `selectedSlotIndex`
- `learnState` (`Idle`, `LearnTarget`, `LearnMidi`)
- `statusText` (visible)
- `midiDriverId` / selected driver (Rack MIDI API)
- `midiDeviceId` / selected device
- `midiChannelSetting` (if global filter is used; per-slot channel is primary)
- `lastLearnCapturedTarget` (temp)
- `lastMidiMessage` (runtime display)
- MIDI input queue/device handler state

## Learn workflow implementation

### State machine
- `IDLE`
- `LEARN_TARGET`
- `LEARN_MIDI`

### Actions
- `Learn mapping` button press:
  - if `IDLE` -> `LEARN_TARGET`, set status `Listening for target parameter`
  - if `LEARN_TARGET` or `LEARN_MIDI` -> cancel, set status `Learn canceled`, return to `IDLE`

### Target capture (RackAccess-friendly)
Implementation must use a standard, robust VCV pattern:
- While in `LEARN_TARGET`, detect the next touched/changed parameter in Rack.
- Capture the target parameter identity and display name.
- Store target in selected slot.
- Set status `Listening for MIDI` and transition to `LEARN_MIDI` automatically.

Implementation notes:
- Prefer VCV's parameter touch/change mechanisms over custom mouse hit-testing.
- Avoid global keyboard hooks.
- Ensure this works when user navigates by keyboard/RackAccess and adjusts values.
- Ignore changes originating from this module's own controls.

### MIDI capture
- While in `LEARN_MIDI`, parse incoming MIDI messages from selected device.
- On first valid supported message:
  - auto-detect message type
  - auto-fill channel and number/address
  - save mapping
  - set status `Mapped`
  - transition to `IDLE`

### Manual override
- Message type/channel/number can be edited manually at any time.
- Manual edits update selected slot immediately and are undoable where practical.

## MIDI message handling (v1)

### Supported
- `CC`
- `Note`
- `Pitch Bend`
- `14-bit CC`
- `NRPN`

### Not supported
- `SysEx` (no parsing, no UI, no storage)

### Auto-detection strategy
- `Pitch Bend` message -> `Pitch Bend`.
- `Note On/Off` -> `Note` (capture note number/channel; define velocity behavior clearly).
- NRPN sequence (CC 99/98 and data CC 6/38 patterns) -> `NRPN` (capture NRPN address).
- 14-bit CC pair (MSB in 0-31 and corresponding LSB in 32-63) -> `14-bit CC` when confidently detected.
- Fallback: single `CC` -> `CC`.

Notes:
- Detection must be deterministic.
- If 14-bit pairing is ambiguous at capture time, fall back to `CC` and allow manual selection to `14-bit CC`.
- Keep implementation simple and stable before clever.

### Mapping behavior
- Convert incoming MIDI value to normalized 0..1.
- Apply min/max scaling.
- Apply slew smoothing.
- Apply to target parameter safely.
- Respect `Slot enabled`.
- Handle missing target gracefully (no crash).

### Type-specific value normalization (planned)
- `CC`: 0-127 -> 0..1
- `Note`: velocity (or note on/off gate behavior) -> defined consistently; document final choice in code.
- `Pitch Bend`: 14-bit centered value -> 0..1
- `14-bit CC`: 0-16383 -> 0..1
- `NRPN`: 0-16383 (or defined range) -> 0..1

Implementation must choose and document one clear Note mapping rule (e.g., note-on velocity maps value; note-off optionally maps to 0 or ignored depending on target type) to avoid surprising behavior.

## Context menu actions

### MIDI setup
- Use standard Rack MIDI device/driver menu widgets/patterns.
- Labels: `MIDI driver`, `MIDI device`.

### Slot actions
- `Clear selected slot mapping`
- `Copy selected slot mapping`
- `Paste selected slot mapping`

### Bulk actions
- `Clear all slot mappings`

### Portability
- `Export mappings (JSON)...`
- `Import mappings (JSON)...`

Implementation notes:
- Use standard file dialogs/paths through Rack/VST-compatible APIs as appropriate.
- File I/O only on user action (menu), not in audio/MIDI processing loop.
- On import failure, keep existing mappings intact.

## Export/import JSON schema (planned)

Versioned schema example (conceptual):

```json
{
  "format": "AccessibleMidiMapMappings",
  "formatVersion": 1,
  "module": "Accessible MIDI Map",
  "slots": [
    {
      "slot": 1,
      "enabled": true,
      "messageType": "CC",
      "midiChannel": "Omni",
      "midiNumber": 21,
      "min": 0.0,
      "max": 1.0,
      "slewMs": 0.0
    }
  ]
}
```

Notes:
- Include only portable mapping data needed for cross-machine use.
- Do not include machine-specific absolute paths.
- Device name may be stored as optional metadata, but import must not require same hardware.
- Target parameter references in patch JSON are handled by Rack patch serialization; export/import format should be clear about whether it includes target bindings or only MIDI slot settings (decision to finalize in implementation, but document clearly).
- If target bindings are included, use stable, portable identifiers and validate on import.

## Cross-machine portability plan
- Patch save/load preserves full mappings.
- Export/import supports moving mapping sets between Macs (and other platforms where possible).
- Handle missing MIDI device by keeping mappings and showing clear status.
- Handle missing mapped target by marking slot as missing/orphaned, not crashing.

## Undo/redo and stability
- Use Rack history/undo for user actions where practical:
  - learn/capture result
  - clear slot
  - clear all
  - import mappings
  - manual field edits
- Avoid partial state commits during learn.
- Validate imported JSON schema/version/types before applying.
- Guard against out-of-range values and null targets.

## Code-complete milestones

### Milestone 1: Skeleton + UI
- Plugin builds as a VCV Rack module skeleton.
- Focused-slot controls present with exact labels and tab order.
- Status/target displays update.

### Milestone 2: Learn workflow
- `Learn mapping` state machine implemented.
- Target capture works.
- Auto-switch to MIDI listen works.
- MIDI capture auto-detects and saves mapping.

### Milestone 3: MIDI type coverage
- CC, Note, Pitch Bend, 14-bit CC, NRPN implemented.
- No SysEx code paths.
- Manual override of type/channel/number works.

### Milestone 4: Persistence and portability
- Patch JSON save/load complete.
- Export/import JSON complete and versioned.
- Copy/paste/clear actions complete.

### Milestone 5: Hardening
- Missing target/device handling.
- Invalid import handling.
- Undo/redo coverage review.
- Code cleanup and comments where useful.

## Code-complete checklist
- [ ] 92 slots via focused-slot selector.
- [ ] Standard Rack controls only for critical workflow.
- [ ] Clear labels and logical tab order.
- [ ] One-button streamlined learn workflow.
- [ ] Auto MIDI message detection.
- [ ] Manual override for message fields.
- [ ] CC/Note/Pitch Bend/14-bit CC/NRPN supported.
- [ ] No SysEx.
- [ ] Patch save/load works.
- [ ] Export/import JSON works.
- [ ] Cross-machine-safe behavior (no machine-specific path dependency).
- [ ] No audio-thread file I/O.
- [ ] No crash on invalid import/missing target/missing device.
- [ ] Undo/redo works for key actions.

## Risks to manage during implementation
- 14-bit CC and NRPN detection ambiguity: keep deterministic fallback and manual override.
- Target capture method must not depend on inaccessible custom gestures.
- Large slot count state must remain efficient and stable.
- Device naming differences across machines: mappings must remain portable.