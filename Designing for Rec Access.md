# Designing for Rack Access

This document explains how to design VCV Rack modules so they work well with **Rack Access** (Raised Bar), the accessibility plugin that makes VCV Rack 2 usable with screen readers and keyboard.

It is written for humans and AIs. It is based on Rack Access behavior observed from its README, source code, and practical design analysis.

## What Rack Access is

Rack Access is a VCV Rack 2 plugin that:
- Builds an accessibility tree for Rack (using AccessKit).
- Describes modules, knobs, switches, buttons, inputs, outputs, and text boxes to screen readers.
- Adds keyboard navigation and editing commands.
- Supports cable creation/movement/deletion, module menus, MIDI-Map workflows, undo/redo announcements, and module arrangement.

It works on top of normal VCV Rack module UI. It works best when a module uses **standard Rack widgets and standard Rack patterns**.

## Core principle

**Design for Rack Access by designing for normal Rack semantics.**

If a blind user can reach it as a normal Rack control/port/text field/menu item, Rack Access can usually expose it. If the feature only exists inside a custom opaque drawing/widget with hidden internal state, Rack Access may not be able to see it.

## What Rack Access users already expect

From the Rack Access README, common interactions include:

- **Tab / Shift+Tab**: move through controls, text boxes, inputs, outputs in panel order.
- **Ctrl+Tab / Ctrl+Shift+Tab**: move between modules (Control+Tab on macOS too).
- **Up/Down**: change knob/switch a little.
- **Page Up/Page Down**: change a lot.
- **Home/End**: min/max.
- **F2 or Enter on knob**: type exact value.
- **Enter/Space on switch/button**: activate/step.
- **Delete/Backspace**: reset control to default, or remove cable on port.
- **Applications/Shift+F10** (or VO+Shift+M on macOS): context menu for focused control/port.
- **Ctrl+Enter**: module menu.
- **Enter/Space on port**: start/complete cable.
- **Ctrl+Z / Ctrl+Shift+Z**: undo/redo with spoken action.

Design modules so these commands make sense.

## Do this

### 1. Use standard Rack widgets
- Use normal `ParamWidget`s for knobs, sliders, switches, buttons.
- Use normal `PortWidget`s for inputs/outputs.
- Use normal text fields where text entry is needed.
- Use normal module/menu items for actions.
- Keep behavior close to standard Rack expectations.

### 2. Give everything clear names
- Every param should have a clear label.
- Every port should have a clear label and type/purpose.
- Avoid duplicate ambiguous names like “CV”, “CV”, “CV” when “Pitch CV”, “Gate CV”, “Mod CV” is possible.
- Make values meaningful: units, ranges, and display labels matter.

### 3. Keep panel/tab order logical
Rack Access tab navigation follows the module’s control order/panel layout. Put controls in a sensible order:
- top to bottom, left to right
- grouped by function
- primary controls before advanced controls
- group related controls sensibly next to each other (for example, gate controls together, length controls together). Keep functional groups contiguous in panel layout and tab order

### 4. Make state visible as params/state
If something affects behavior, expose it as a visible control/port/menu state when possible:
- mode
- range
- on/off
- selected pattern/track/step
- mute/solo

Hidden internal state is hard to discover.

### 5. Make actions undoable
Put edits through Rack’s undo/history where appropriate. Rack Access speaks undo/redo actions, so good undo labels improve usability.

### 6. Use module menus for bulk actions
For actions that don’t fit well as a single knob/switch, put them in the module context menu:
- Clear
- Randomize
- Copy/Paste
- Export/Import
- Reset pattern
- Fill

Menus are accessible in Rack Access.

### 7. Prefer explicit ports over hidden routing
If a signal can be an input/output, make it a real port. Don’t hide important patch points behind custom-only interactions.

### 8. Keep custom widgets secondary
Custom widgets are fine for visuals (grids, scopes, displays), but don’t make them the only way to edit critical data. Provide a standard-control fallback.

## Avoid this

- **Custom opaque grid as the only editor.** A screen reader user may not be able to reach individual cells.
- **Mouse-only drag interactions.** Every important action needs a keyboard-accessible path.
- **Hidden modes/gestures.** If right-drag, double-click, or hidden modifier behavior is required, provide an accessible alternative.
- **Too many tiny controls with no structure.** Large grids of per-cell params can be overwhelming. Use a focused-cell model instead.
- **Ambiguous labels.** “Button 1”, “Knob 3”, “Output” are not enough.
- **State only in visuals.** Color-only state, blinking-only state, or canvas-only text is inaccessible.

## Designing complex modules (sequencers, trackers, matrices)

Complex modules are where Rack Access-friendly design matters most.

### Focused-cell pattern (recommended)
Instead of exposing every cell as a separate control, expose the current edit cursor as standard params:

- `Track` / `Row` selector
- `Step` / `Column` selector
- `Note` / value param
- `Gate` switch
- `Velocity` param
- other fields as needed

Then provide a visual grid that reflects the selected cell. This gives:
- Tab/Shift+Tab to move fields
- Up/Down/Page/Home/End to edit values
- F2/Enter for exact entry
- Delete/Backspace for reset/clear
- Undo/redo support through normal Rack history

This is much better for Rack Access than a giant inaccessible grid.

### Bulk actions
Provide buttons/menu items for:
- Clear step
- Clear track/row
- Clear pattern
- Copy/paste
- Randomize/fill

### Display vs. editor
It’s okay to have a rich visual display. Just don’t make it the only editor.

## Shortcut workflow emulation

Do **not** expect a virack-style global shortcut layer in VCV Rack. Rack Access has its own keyboard model, and VCV modules should fit it.

Best emulation strategy:
1. Map editing to standard Rack controls.
2. Let Rack Access handle navigation/value changes/menus.
3. Add module menu actions for bulk operations.
4. Only add custom widget key handling as optional enhancement when focused.

Example mapping:

| Desired action | Rack Access-friendly implementation |
|---|---|
| Move between fields | Tab / Shift+Tab |
| Change step | `Step` param + arrows/Page/Home/End |
| Change track | `Track` param |
| Edit note | `Note` param + arrows/F2 |
| Toggle gate | `Gate` switch + Enter/Space |
| Edit velocity | `Velocity` param |
| Clear value | Delete/Backspace |
| Bulk clear/copy/paste | Module menu or buttons |
| Undo/redo | Standard Rack undo/redo |

## Tracker-specific guidance

For a VCV tracker:
- Prefer **Tracker Lite / focused-cell** design over a full dense grid-only editor.
- Expose `Pattern`, `Track`, `Step`, `Note`, `Gate`, `Velocity`, `Length`, `Run` as standard params.
- Expose clock/reset and per-track outputs as standard ports.
- Put Clear/Copy/Paste/Randomize/Export/Import in module menu.
- Keep visual grid as display/secondary aid.
- If adding custom key shortcuts, make them optional and only when widget has focus; never the only accessible path.

## Testing checklist

When testing a module for Rack Access friendliness:

- [ ] Can I reach every important control with Tab/Shift+Tab?
- [ ] Does every param have a clear name and value?
- [ ] Do arrows/Page/Home/End/F2 behave sensibly?
- [ ] Can I operate switches/buttons with Enter/Space?
- [ ] Are all inputs/outputs clearly labeled?
- [ ] Can I connect/disconnect cables using Rack Access port workflow?
- [ ] Are module menu actions available for bulk operations?
- [ ] Can I undo/redo important edits?
- [ ] Is there any feature that requires mouse-only or custom hidden gestures?
- [ ] If there’s a custom grid/display, is there a standard-control fallback?

## Notes for AIs

When generating or modifying VCV Rack module code:
- Prefer standard Rack widgets and params over custom-only interaction.
- Do not hide core editable state in internal widget-only data structures without exposing controls.
- Name params/ports explicitly.
- Preserve panel order intentionally.
- Add module menu actions for bulk operations.
- Make edits undoable.
- If the user asks for an accessible tracker/sequencer, default to the focused-cell pattern unless they explicitly request a custom grid-only design.
- Treat Rack Access compatibility as a first-class constraint, not a post-hoc patch.
