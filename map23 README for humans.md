# map23 (Warrior Audio Labs) — README for humans

This is a plain-language guide to **map23**, a MIDI mapping module for VCV Rack.

map23 was designed to work well with **RackAccess** and keyboard/screen-reader use (especially VoiceOver on macOS). It uses standard Rack controls so it can be navigated and used without mouse-only gestures.

## What map23 does

map23 lets you control VCV Rack parameters with a MIDI controller.

You can map things like:
- Knobs and sliders (CC, Pitch Bend, 14-bit CC, NRPN)
- Buttons/switches/mutes (MIDI notes, toggled on note-on)

The module has **92 mapping slots**. Each slot can hold one MIDI mapping.

## The basic idea

map23 uses a simple “learn then confirm” flow:

1. Pick a slot.
2. Tell map23 to start learning.
3. Touch the VCV control you want to control.
4. Move the MIDI control you want to use.
5. Confirm the mapping.

This keeps the mapping process predictable and avoids accidental changes.

## Controls (what you will find in the module)

Main controls:
- **Slot**: chooses which mapping slot you are editing (1 to 92).
- **Status**: shows the current status message (useful for RackAccess).
- **Learn mapping**: starts or cancels learning.
- **Confirm mapping**: saves the pending MIDI mapping.
- **Clear slot mapping**: clears the selected slot.

Mapping settings for the selected slot:
- **Slot enabled**: turns the selected mapping on or off.
- **Message type**: MIDI type (CC, Note, Pitch Bend, 14-bit CC, NRPN). This is auto-detected during learn, but you can change it manually.
- **MIDI channel**
- **MIDI number**
- **Minimum**
- **Maximum**
- **Slew**: smoothing amount (in milliseconds)

Read-only information fields:
- **Mapped target**: shows what VCV control the selected slot is mapped to.
- **Mapping status**: shows what map23 is doing right now.
- **Last MIDI value**: shows the last MIDI value map23 received.

## How to map a control (step by step)

1. **Select the slot** you want to use.
2. Start learn:
   - press **Learn mapping**, or
   - use the module menu action **Start/cancel learn mapping**.
3. Go to the VCV control you want to map and move/press it once.
   - map23 should show that it is now listening for MIDI.
4. Move/press the control on your MIDI controller.
   - map23 captures the MIDI message and shows a “pending” mapping.
   - The MIDI message type is auto-detected.
5. Confirm the mapping:
   - press **Confirm mapping**, or
   - use the module menu action **Confirm pending mapping**.

After confirming, the mapping is saved in the selected slot.

## Canceling learn

If you started learn by mistake, press **Learn mapping** again (or use **Start/cancel learn mapping** in the module menu) to cancel.

## Notes and buttons vs note messages

- **Note mappings toggle** on note-on (press once to turn on, press again to turn off).
- This is useful for mute buttons and switches.

## MIDI device setup

Use the module’s context menu (Rack menu for the module) to choose your MIDI device:
- Open the module menu
- Go to **MIDI setup**
- Select your MIDI device

If no MIDI device is selected, map23 cannot receive MIDI.

## Context menu actions

The map23 module context menu includes:
- **MIDI setup** (device selection)
- **Start/cancel learn mapping**
- **Confirm pending mapping**
- **Clear selected slot mapping**
- **Copy selected slot mapping**
- **Paste selected slot mapping**
- **Clear all slot mappings**
- **Export mappings (JSON)...**
- **Import mappings (JSON)...**

These menu actions are useful for keyboard and RackAccess workflows.

## Keyboard shortcut (best-effort)

map23 includes a shortcut:
- **Command+Shift+1** (macOS): start learn, or confirm a pending mapping

Important note:
- This shortcut has been **intermittent** in testing (sometimes it fires, sometimes it does not).
- The **Learn mapping** / **Confirm mapping** buttons and the **module context menu actions** are the reliable options.

## Saving and moving mappings to another machine

There are two ways mappings are saved:

1. **Normal VCV patch save**
   - Mappings are saved in the patch like normal module settings.

2. **Export/import JSON** (recommended for moving setups)
   - Use **Export mappings (JSON)...** to save a mappings file.
   - Use **Import mappings (JSON)...** to load it on another machine.

This is useful for moving the same MIDI setup between Macs.

## Status and feedback

map23 shows status in:
- the **Status** control
- the **Mapping status** text field

For accessibility:
- The **Status** control is a normal Rack control so RackAccess can read it.
- During this test cycle, focus may move to **Status** when a mapping is confirmed/canceled (so the status can be spoken). It does not jump during target/MIDI capture.

## Debug log (for troubleshooting)

map23 writes debug messages to:
- `~/Library/Application Support/Rack2/map23-debug.log`

It also writes matching `[map23]` lines to the normal Rack log:
- `~/Library/Application Support/Rack2/log.txt`

This helps diagnose problems like missing MIDI input or shortcut issues.

## Known limits (current test build)

- Command+Shift+1 shortcut is not fully reliable yet.
- Spoken feedback is limited by how RackAccess announces changes; the current design avoids focus trapping/lockups.
- The module has been code-complete but still needs full real-world user testing in Rack/RackAccess.

## Quick troubleshooting

- **No MIDI being learned:** check MIDI device selection in the module menu.
- **Shortcut didn’t work:** use the Learn/Confirm buttons or the module context menu actions.
- **Need to confirm what happened:** check `map23-debug.log`.
