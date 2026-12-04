# MIDI Mapping Module Design (Working Document)

## Purpose
Design and build an accessible VCV Rack MIDI mapping module, inspired by the workflow/value of Stoermelder MIDI-CAT XL, but designed RackAccess-first.

This document is the development guide for implementation. It is not user-facing documentation.

## Project references
- Primary local design reference: `/Users/studiomac/Documents/open code projects/VCV Rack accessible modules/Designing for Rec Access.md`
- RackAccess project: https://github.com/RaisedBar/RackAccess`
- Inspiration/reference product: https://library.vcvrack.com/Stoermelder-P1/MidiCatXl

## Non-negotiable requirements
- RackAccess compatibility is first and foremost.
- Accessibility, stability, reliability, and cross-machine compatibility are required in every feature and change.
- Do not gatekeep work on user testing or runtime validation requirements. The user is the tester and will test at the end of the full build cycle.
- Use standard VCV Rack widgets/params/ports/menus/undo patterns wherever possible.
- No mouse-only or hidden-gesture-only critical workflow.
- Clear, specific labels for params, ports, and menu items.

## Agreed product decisions
- Use a **focused-slot** front panel design (not 92 separate slot buttons).
- Total slots: **92**.
- One `Slot` selector chooses which slot is being edited.
- Main mapping workflow uses standard on-panel controls; context menu is for setup/bulk actions.
- Learn workflow is streamlined:
  1. Press `Learn mapping` on the module.
  2. Navigate to the target VCV Rack control and move/press it.
  3. Module captures the target automatically.
  4. Module automatically switches to MIDI listen mode.
  5. Move/press the MIDI controller control.
  6. Module captures the MIDI message and saves the mapping automatically.
- No separate trip back to a MIDI-learn button during the normal flow.
- No global Enter-to-confirm shortcut (conflicts with RackAccess). Confirmation is automatic in the normal flow.
- MIDI message type is detected automatically during MIDI learn.
- Message type/fields remain manually editable after capture.
- Supported MIDI message types (v1 scope): `CC`, `Note`, `Pitch Bend`, `14-bit CC`, `NRPN`.
- `SysEx` is dropped completely (not in scope).
- Mappings must be movable across machines.

## Accessibility and RackAccess design rules (apply throughout)
- Every important action must be reachable by Tab/Shift+Tab and operable with standard RackAccess keys.
- Use standard `ParamWidget`s, buttons, switches, and text displays.
- Keep panel tab order logical: top-to-bottom, left-to-right, grouped by function.
- Group related controls sensibly next to each other (for example, gate sliders together, length sliders together). Keep functional groups contiguous in both panel layout and RackAccess tab order.
- Expose state as visible params/text (slot, target, status, message type, channel, number, enabled).
- Put bulk actions in module context menu (RackAccess-accessible).
- Make mapping edits undoable through Rack history where possible.
- Avoid ambiguous labels like "Map 1" without context; use "Slot", "Learn mapping", "Mapped target", etc.
- Do not require color-only or canvas-only state.

## Proposed module identity (working)
- Working name: `Accessible MIDI Map` (final name can be decided before packaging).
- Purpose: map incoming MIDI messages to any mappable VCV Rack parameter in a RackAccess-friendly way.
- Panel size: to be determined by final control layout; keep it readable and not overcrowded.

## Front panel design (focused-slot)

### Primary controls (standard, tabbable)
Recommended top-to-bottom order:

1. **Slot** (snap knob/selector, 1-92)
   - Selects the active mapping slot being viewed/edited.
   - Value label should read clearly (e.g. "Slot 1", "Slot 92").

2. **Mapped target** (read-only text/display)
   - Shows "Empty" or a clear target name (module name + parameter name).
   - Must update when mapping changes.

3. **Mapping status** (read-only text/display)
   - States: `Idle`, `Listening for target parameter`, `Listening for MIDI`, `Mapped`, `Mapping cleared`, `Learn canceled`, `MIDI capture failed` (as needed).
   - This is the main feedback channel for learn workflow.

4. **Learn mapping** (momentary button)
   - Starts the streamlined learn workflow for the selected slot.
   - If already listening, pressing again cancels learn (toggle/cancel behavior to be implemented clearly).

5. **Clear slot mapping** (momentary button)
   - Clears the selected slot's mapping.

6. **Slot enabled** (switch)
   - Enables/disables mapping output for the selected slot.

7. **Message type** (selector)
   - Values: `CC`, `Note`, `Pitch Bend`, `14-bit CC`, `NRPN`.
   - Auto-filled during MIDI learn; manually editable.

8. **MIDI channel** (selector)
   - Values: `Omni`, `1`-`16` (or equivalent clear labels).
   - Auto-filled during MIDI learn; manually editable.

9. **MIDI number** (selector/param)
   - Meaning depends on message type:
     - CC: CC number (0-127)
     - Note: note number (0-127)
     - Pitch Bend: bend channel message (number field may be hidden/disabled or set to N/A)
     - 14-bit CC: MSB CC number (or paired number scheme; must be documented in code/UI)
     - NRPN: NRPN number/index as implemented
   - Auto-filled during MIDI learn; manually editable.

10. **MIDI value / last input** (read-only text/display or param display)
    - Shows last received value for the selected slot/message.

11. **Minimum** (param)
    - Output/value mapping minimum.

12. **Maximum** (param)
    - Output/value mapping maximum.

13. **Slew** (param, optional but recommended)
    - Smoothing for mapped value changes.

Optional (only if kept standard and clear):
- **Pickup / Soft takeover** (switch/selector)
- **MIDI input activity** indicator (simple text/state, not color-only)

### Ports (if included)
Only include ports if they add clear value and remain RackAccess-friendly. Candidate ports:
- No required CV ports for v1 unless needed.
- If added later, label clearly (e.g. `Slot value output` is ambiguous for 92 slots; avoid unless design is explicit).

Default recommendation: no CV ports in v1; focus on MIDI-to-parameter mapping.

## Learn workflow (state machine)

### States per module (or per active learn session)
- `IDLE`
- `LEARN_TARGET`
- `LEARN_MIDI`
- `MAPPED` (transient status) / return to `IDLE`
- `CANCELED` (transient status) / return to `IDLE`

### Streamlined flow (agreed)
1. User selects `Slot` (1-92).
2. User activates `Learn mapping`.
3. Module enters `LEARN_TARGET`.
   - Status: `Listening for target parameter`.
   - Previous target for slot may remain until new target is captured (implementation choice), but status must be explicit.
4. User navigates to any mappable VCV parameter and moves/presses it.
5. Module captures target parameter.
   - Stores target reference (module/param identity in patch-safe form).
   - Updates `Mapped target`.
   - Immediately enters `LEARN_MIDI`.
   - Status: `Listening for MIDI`.
6. User moves/presses MIDI controller control.
7. Module detects first valid supported MIDI message and auto-fills:
   - Message type
   - MIDI channel
   - MIDI number/data address
8. Module saves mapping for selected slot and activates it.
   - Status: `Mapped`.
   - Action is undoable.
9. Module returns to `IDLE` (status may briefly show `Mapped` then `Idle`, or remain `Mapped` until next action; be consistent).

### Cancel behavior
- Pressing `Learn mapping` while in `LEARN_TARGET` or `LEARN_MIDI` cancels learn.
- Status: `Learn canceled`.
- Existing mapping remains unchanged unless a new mapping was already committed (commit happens only after MIDI capture).

### Error/edge behavior
- If target is not mappable/invalid: keep listening or show clear status; do not crash.
- If MIDI message unsupported: ignore and keep listening.
- If MIDI device disconnected: status reflects no device/disabled input; mappings remain stored.
- If mapped target disappears (module deleted): slot becomes orphaned but preserved; status/target shows missing target clearly.

## MIDI support details (v1)

### Supported types
- `CC` (Continuous Controller)
- `Note` (Note on/off/velocity-based mapping as designed)
- `Pitch Bend`
- `14-bit CC`
- `NRPN`

### Not supported
- `SysEx` (explicitly out of scope)

### Auto-detection rules (during MIDI learn)
- Detect message type from incoming MIDI data automatically.
- Prefer specific/structured matches where applicable (e.g., NRPN/14-bit patterns) before generic CC fallback when reliable.
- Auto-fill channel and number.
- Keep detection deterministic and stable (no random remaps).
- If ambiguous, choose the safest practical default and allow manual edit.

### Controller-agnostic mapping
- Any supported MIDI message type can map to any mappable target parameter where technically valid.
- Do not restrict by physical control type (e.g., fader-only to slider-only).

## Module context menu (RackAccess-accessible)

### MIDI setup
- MIDI driver selection (standard Rack MIDI driver menu pattern)
- MIDI device selection (standard Rack MIDI device menu pattern)
- Optional: MIDI channel filter default (if needed)

### Slot actions
- Clear selected slot mapping
- Copy selected slot mapping
- Paste selected slot mapping

### Bulk actions
- Clear all slot mappings
- Export mappings to JSON file
- Import mappings from JSON file
- Initialize module settings (standard)

### Portability actions
- Export/import must be available from menu (not hidden gesture).

## Data model and portability

### Internal slot data (per slot)
- `slotIndex` (1-92)
- `enabled` (bool)
- `targetModuleId` / stable target reference
- `targetParamId`
- `targetLabelCache` (for display; refresh when possible)
- `messageType`
- `midiChannel` (omni or 1-16)
- `midiNumber` / address fields (type-dependent)
- `min`
- `max`
- `slew` (if implemented)
- `extraTypeData` (e.g. NRPN components / 14-bit pairing info)

### Patch/preset persistence
- All slot mappings must be saved in module JSON state (patch/preset).
- Loading a patch restores mappings without requiring remap.

### Export/import JSON (cross-machine)
- Provide menu actions to export/import mappings to a JSON file.
- Export format must be versioned (e.g. `formatVersion`).
- Include portable fields only; avoid machine-only paths.
- Store MIDI device name as metadata/preference when relevant, but mappings should still function when device differs.
- Import should validate schema and report clear success/failure status (and not corrupt existing mappings on failure).

### Cross-machine compatibility notes
- Do not depend on absolute machine-specific paths.
- Handle missing MIDI devices gracefully.
- Keep JSON schema stable and versioned for future compatibility.

## Rack compatibility and stability
- Use standard Rack module/param/menu APIs.
- Keep processing real-time safe (no file I/O in audio thread).
- MIDI learn/capture state changes should be lightweight and deterministic.
- Avoid crashes on malformed import files or missing targets.
- Undo/redo support for mapping changes where practical.

## Implementation milestones (code-complete targets)
Do not gatekeep on user testing/runtime validation. Mark milestones by code completion.

### Milestone 1: Module skeleton and RackAccess-friendly UI
- Create module/plugin skeleton.
- Add focused-slot panel controls with clear labels and logical tab order.
- Add status/target text displays.
- Add context menu shell actions.

### Milestone 2: Mapping engine (core)
- Implement 92-slot data model.
- Implement target learn capture.
- Implement MIDI learn capture with automatic message-type detection.
- Implement mapping application (CC/Note/Pitch Bend first pass inside supported set).

### Milestone 3: Full message type support in scope
- Add 14-bit CC support.
- Add NRPN support.
- Validate manual editing of auto-detected fields.

### Milestone 4: Portability and bulk actions
- Implement clear slot / clear all / copy-paste slot.
- Implement export/import JSON.
- Implement patch/preset persistence and schema versioning.

### Milestone 5: Hardening and polish (code-side)
- Error handling, missing target/device handling, undo labels, status clarity.
- Code cleanup and documentation updates.

## Code-complete checklist (per milestone/feature)
- [ ] Uses standard Rack widgets/params/menu patterns.
- [ ] All controls have clear labels.
- [ ] Tab order is logical.
- [ ] Learn workflow works without extra MIDI-learn button trip.
- [ ] MIDI type/channel/number auto-detect on learn.
- [ ] Manual override of message fields works.
- [ ] No SysEx code/path in v1.
- [ ] Mapping data saves/loads in patch.
- [ ] Export/import JSON implemented and versioned.
- [ ] No file I/O in audio thread.
- [ ] No crash on invalid import/missing device/missing target.
- [ ] Changes are undoable where practical.

## Open implementation notes (to resolve during coding)
- Exact VCV Rack API pattern for capturing "next touched parameter" in a RackAccess-friendly way (must be robust and standard).
- Best representation for 14-bit CC and NRPN fields in UI without confusing the user.
- Whether `MIDI number` should change label dynamically by message type (if feasible) or use a consistent generic label with clear value formatting.
- Whether to include pickup/soft-takeover in v1 or defer (keep scope stable).
