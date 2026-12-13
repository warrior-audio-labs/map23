# MIDI Mapping Module Group Learn Spec (map23)

## Purpose
Add a **group learn** mode to map23 so a user can map multiple controls in one pass without returning to map23 between every mapping.

This is for faster live/performance setup. It must remain RackAccess-friendly and must not break the existing single-slot learn flow.

## Existing single learn (unchanged)
Current flow remains:
1. Select slot
2. Learn mapping
3. Touch target
4. Move MIDI control (pending)
5. Confirm mapping

Group learn is an additional mode.

## Group learn workflow (confirmed)
1. User selects a starting slot.
2. User starts **Group learn**.
3. User touches a VCV target control.
4. User moves a MIDI control.
5. map23 stores that target+MIDI pair as **staged** (in memory only, not saved yet).
6. map23 auto-advances to the next slot and waits for the next target.
7. User repeats steps 3-6 for as many controls as needed.
8. User chooses **Save group learn** to save all staged mappings at once.
9. User can choose **Cancel group learn** to discard all staged mappings.

## Context menu actions
Add module menu items:
- `Start group learn`
- `Save group learn`
- `Cancel group learn`

Notes:
- Menu actions are standard Rack context menu items (RackAccess-accessible).
- `Start group learn` starts at the current `Selected slot`.
- If group learn is already active, `Start group learn` may restart only after confirmation? (v1: treat as cancel+start is not allowed silently; show status "Group learn already active" or provide explicit cancel first. Prefer explicit cancel.)

## Auto-next-slot behavior
- First staged pair uses the selected slot (or next eligible slot from it).
- After each staged MIDI capture, advance to the next slot automatically.
- Default rule (v1): **skip slots that already have a mapping** (hasTarget=true) and use the next empty slot.
- If no empty slot is available, report status and do not stage more pairs.

## Staged vs saved
- **Staged** mappings are held in temporary memory only.
- Staged mappings are not written to slots until `Save group learn`.
- `Cancel group learn` discards staged mappings and makes no slot changes.
- `Save group learn` writes all staged mappings to their target slots in one commit.

## Status feedback (examples)
Status text must be clear after every step:
- `Group learn started. Touch target for Slot 3.`
- `Group learn: target captured (Slot 3). Move MIDI control.`
- `Group learn: staged 1 mapping (Slot 3). Touch next target (Slot 4).`
- `Group learn: staged 2 mappings. Touch next target (Slot 5).`
- `Group learn saved (2 mappings).`
- `Group learn canceled (2 staged mappings discarded).`
- `Group learn: no empty slots available.`
- `Group learn: no staged mappings to save.`

The `Status` param value should update on these changes (existing pattern) so RackAccess can read it.

## MIDI/type behavior
- Reuse existing MIDI detection/capture logic (CC, Note, Pitch Bend, 14-bit CC, NRPN).
- Reuse existing note-toggle behavior for Note mappings.
- Keep duplicate/noise filtering safeguards (do not accidentally consume multiple slots from one control wiggle).

## Undo/history
- Saving a group should create **one undo step** for the whole batch (preferred).
- Cancel creates no undo history.
- Existing single-learn undo behavior remains unchanged.

## Accessibility / RackAccess requirements
- No hidden gestures.
- All actions available from module context menu (and existing buttons remain for normal learn).
- Clear status announcements via existing status field/Status param patterns.
- No focus stealing during target/MIDI capture steps.
- Keep control names explicit.

## Safety / edge cases
- If user starts group learn while normal learn is active: cancel normal learn first or block with clear status (pick one predictable behavior; prefer block with status "Cancel normal learn first").
- If user presses Save with nothing staged: status "No staged mappings to save."
- If user changes slot manually during group learn: do not break staged list; status should continue to show next group-learn slot.
- If target is missing/invalid: ignore and keep waiting.
- If Rack MIDI device is not selected: allow target staging? Better require/notify same as normal learn (show warning when MIDI phase is needed).
- Staged mappings should be discarded on patch reload only if not saved (normal in-memory behavior).

## Suggested implementation notes (non-binding)
- Add group state: `GROUP_IDLE`, `GROUP_TARGET`, `GROUP_MIDI`.
- Store staged entries as a small struct list (slot index + mapping data).
- Reuse `setMappedTarget`/MIDI parsing/capture helpers where possible.
- Add helper to find next empty slot from index.
- Keep normal learn state machine separate and mutually exclusive with group mode.
