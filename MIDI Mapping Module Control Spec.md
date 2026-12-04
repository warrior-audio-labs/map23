# MIDI Mapping Module Control Spec (Working)

## Purpose
This document defines the exact front-panel controls, labels, value behavior, tab order, and context menu items for the accessible MIDI mapping module.

It is a build guide. The implementation must follow RackAccess-first principles from `Designing for Rec Access.md`.

## Core UX decisions (locked)
- Focused-slot design: one selected slot is edited at a time.
- Total slots: 92.
- One `Learn mapping` button handles the full learn flow (target then MIDI).
- MIDI message type is auto-detected during MIDI learn; fields remain manually editable.
- Supported message types: `CC`, `Note`, `Pitch Bend`, `14-bit CC`, `NRPN`.
- `SysEx` is not supported.
- No global Enter-to-confirm shortcut. Use standard button behavior and visible status.

## Front panel controls (exact spec)

### Tab order (top to bottom, left to right)
The module must expose controls in this order so RackAccess tab navigation is predictable:

1. `Slot`
2. `Mapped target`
3. `Mapping status`
4. `Learn mapping`
5. `Clear slot mapping`
6. `Slot enabled`
7. `Message type`
8. `MIDI channel`
9. `MIDI number`
10. `Last MIDI value`
11. `Minimum`
12. `Maximum`
13. `Slew`

If optional controls are added later, place them after `Slew` and before any less-important controls. Do not insert new controls in the middle without updating this spec.

## Control details

### 1. Slot
- Type: standard snap knob/selector param.
- Label: `Slot`
- Range: 1 to 92 (integer).
- Default: 1.
- Value display: `Slot 1` ... `Slot 92`.
- Purpose: selects which mapping slot is being viewed and edited.
- Notes: this is the primary navigation control for 92 slots.

### 2. Mapped target
- Type: read-only text display (standard Rack-accessible text field/display pattern).
- Label: `Mapped target`
- Default text: `Empty`
- Examples: `Empty`, `VCO 1: Frequency`, `VCF: Cutoff`, `Missing target`.
- Purpose: shows the parameter currently mapped to the selected slot.
- Notes: must update immediately after learn/clear/import/load.

### 3. Mapping status
- Type: read-only text display.
- Label: `Mapping status`
- Default text: `Idle`
- Allowed values/messages (minimum set):
  - `Idle`
  - `Listening for target parameter`
  - `Listening for MIDI`
  - `Mapped`
  - `Mapping cleared`
  - `Learn canceled`
  - `No MIDI device selected`
  - `Invalid or missing target`
  - `Import failed`
  - `Import completed`
- Purpose: visible state feedback for the learn workflow and key actions.

### 4. Learn mapping
- Type: momentary button (standard param/button).
- Label: `Learn mapping`
- Behavior:
  - When idle: starts learn workflow for selected slot (`Listening for target parameter`).
  - When listening for target or MIDI: cancels learn (`Learn canceled`).
- Purpose: single entry point for streamlined mapping.

### 5. Clear slot mapping
- Type: momentary button.
- Label: `Clear slot mapping`
- Behavior: clears mapping for the selected slot only.
- Status feedback: `Mapping cleared`.
- Undo: must be undoable.

### 6. Slot enabled
- Type: switch/toggle.
- Label: `Slot enabled`
- Values: `Off`, `On`.
- Default: `On`.
- Purpose: disables mapping without deleting it.

### 7. Message type
- Type: selector param.
- Label: `Message type`
- Values:
  - `CC`
  - `Note`
  - `Pitch Bend`
  - `14-bit CC`
  - `NRPN`
- Default: `CC` (or last learned value for slot).
- Behavior:
  - Auto-set during MIDI learn.
  - Manually editable at any time.
- Notes: no `SysEx` option.

### 8. MIDI channel
- Type: selector param.
- Label: `MIDI channel`
- Values: `Omni`, `1`, `2`, ..., `16`.
- Default: `Omni`.
- Behavior:
  - Auto-set during MIDI learn.
  - Manually editable.

### 9. MIDI number
- Type: selector/param with type-aware value formatting.
- Label: `MIDI number`
- Purpose: identifies the MIDI control/note/address for the selected message type.
- Value meaning by message type:
  - `CC`: CC number `0-127` (display as `CC 0` ... `CC 127`).
  - `Note`: note number `0-127` (display as `Note 0 (C-1)` ... `Note 127 (G9)` or equivalent clear note naming).
  - `Pitch Bend`: no number needed; display `Not used` and ignore/disable edits if possible.
  - `14-bit CC`: MSB CC number `0-31` (display as `14-bit CC MSB 0` ... `MSB 31`). LSB pairing is handled internally by implementation (documented in code/plan).
  - `NRPN`: NRPN number `0-16383` (display as `NRPN 0` ... `NRPN 16383`).
- Behavior:
  - Auto-set during MIDI learn.
  - Manually editable when applicable.

### 10. Last MIDI value
- Type: read-only display/param display.
- Label: `Last MIDI value`
- Default: `None`
- Examples: `CC value 64`, `Note on 100`, `Note off`, `Pitch bend 0`, `NRPN value 1024`.
- Purpose: confirms MIDI input was received and shows last captured value.

### 11. Minimum
- Type: standard param.
- Label: `Minimum`
- Range: 0% to 100% (or normalized 0.0-1.0 displayed as percent).
- Default: 0%.
- Purpose: lower bound of mapped output range.

### 12. Maximum
- Type: standard param.
- Label: `Maximum`
- Range: 0% to 100% (or normalized 0.0-1.0 displayed as percent).
- Default: 100%.
- Purpose: upper bound of mapped output range.

### 13. Slew
- Type: standard param.
- Label: `Slew`
- Range: 0 ms to 2000 ms (or equivalent sensible range).
- Default: 0 ms.
- Purpose: smooths rapid MIDI value changes.

## Context menu (module menu)

The module context menu must be accessible via RackAccess (Ctrl+Enter on module). Menu item labels must be clear.

### MIDI setup
- `MIDI driver` (standard Rack MIDI driver submenu)
- `MIDI device` (standard Rack MIDI device submenu)

### Slot actions
- `Clear selected slot mapping`
- `Copy selected slot mapping`
- `Paste selected slot mapping`

### Bulk actions
- `Clear all slot mappings` (requires confirmation dialog if available; otherwise clear but undoable)

### Portability
- `Export mappings (JSON)...`
- `Import mappings (JSON)...`

### Standard module actions
- Standard Rack module actions remain available (Initialize, Randomize if appropriate, etc.). Do not break standard behavior.

## Learn workflow status behavior (user-visible)

### Normal flow
1. User presses `Learn mapping`.
2. Status becomes `Listening for target parameter`.
3. User moves/presses target VCV control.
4. Target is captured; `Mapped target` updates.
5. Status becomes `Listening for MIDI` automatically.
6. User moves/presses MIDI controller.
7. Message type/channel/number auto-fill; mapping saves.
8. Status becomes `Mapped` (then may return to `Idle` after next interaction, but must be clear).

### Cancel
- Press `Learn mapping` while listening.
- Status becomes `Learn canceled`.
- No partial mapping commit.

### Manual edits
- User can edit `Message type`, `MIDI channel`, and `MIDI number` directly after auto-detect.
- Manual edits do not require re-learn.

## Accessibility checklist (control spec)
- [ ] All controls are standard Rack widgets/params/displays.
- [ ] All controls have clear labels.
- [ ] Tab order matches the spec.
- [ ] Slot selection covers 1-92 without 92 separate slot buttons.
- [ ] Learn workflow requires only one module button press to start.
- [ ] Status is visible as text (not color-only).
- [ ] No SysEx control or option.
- [ ] Menu actions are reachable from module context menu.
- [ ] Export/import available via menu.