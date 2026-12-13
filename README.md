# map23

This is Map23, a plugin module for VCV Rack. As rack access has only very recently made VCV Rack accessible to blind users, one of the things I was struggling with was how to map a MIDI controller accessibly to modules within VCV Rack. Map23 is the plugin which allows me to do this successfully. The way it works, activate Map23, move to the module you want to control, select the particular parameter you want to control with your MIDI controller, move your MIDI controller and then click a confirmation button and Map23 maps that particular controller. This plugin is fully compatible with rack access and should be 100% usable by those blind users using screen readers. This plugin was vibe coded with AI, OpenCode specifically. I am not a software developer and I do not claim to be. If you are a user, then feel free to enjoy this plugin and submit any bug reports or errors you might find. If you are a developer and you feel that you can make a meaningful improvement to this plugin, then feel free to submit your contributions for review.

An accessible MIDI mapping module for VCV Rack, designed to work well with
RackAccess and keyboard/screen-reader use (especially VoiceOver on macOS)
using only standard Rack controls — no mouse-only gestures. map23 has 92
mapping slots, each binding one MIDI control (CC, Note, Pitch Bend, 14-bit
CC, or NRPN, auto-detected during learn) to one Rack parameter, with a
predictable learn-then-confirm flow, per-slot min/max/slew, and clear status
feedback.

## Using map23 with VoiceOver and RackAccess

Main controls:

- **Slot** — chooses which mapping slot (1–92) you are editing.
- **Status** — speaks what map23 is doing right now.
- **Learn mapping** — starts (or cancels) learning.
- **Confirm mapping** — saves the pending mapping.
- **Clear slot mapping** — clears the selected slot.

Per-slot settings for the selected slot:

- **Slot enabled** (Off/On), **Message type** (CC, Note, Pitch Bend, 14-bit
  CC, NRPN — auto-detected during learn, changeable manually),
  **MIDI channel**, **MIDI number**, **Minimum** and **Maximum** (percent),
  and **Slew** (smoothing, in milliseconds).

Read-only information fields show the mapped target, mapping status, and
last MIDI value received.

**How to map a control:**

1. Select the slot.
2. Start learn (the **Learn mapping** button or the module menu action).
3. Move/press the Rack control you want to control once; map23 then listens
   for MIDI.
4. Move/press the control on your MIDI controller. The message type is
   auto-detected and shown as a pending mapping.
5. **Confirm mapping** saves it into the slot. Pressing Learn again (or the
   menu cancel action) cancels without changes.

Note mappings toggle on note-on (press once on, again off) — handy for mute
buttons and switches. Choose your MIDI device in the module context menu.
The plain-language companion guide `map23 README for humans.md` and the
design/control/group-learn specs ship in this repository.

## Controls reference

| Control | Range | Default | Spoken value |
|---|---|---|---|
| Slot | 1–92 | 1 | slot number |
| Status | read-only | — | current state message |
| Slot enabled | Off / On | On | On/Off |
| Message type | CC / Note / Pitch Bend / 14-bit CC / NRPN | CC class (auto-detected) | type name |
| MIDI channel | Omni + 1–16 class | Omni class | channel |
| MIDI number | 0–16383 (14-bit) | 0 | number |
| Minimum / Maximum | 0–100% | 0% / 100% | percent |
| Slew | 0–2000 ms display | 0 ms | milliseconds |

## Ports

map23 has no audio or CV ports: it communicates over MIDI (device chosen in
its context menu) and Rack’s parameter system.

## Building from source

Requirements: [VCV Rack](https://vcvrack.com/) 2.x and the
[Rack SDK](https://vcvrack.com/downloads/) for your platform, plus GNU Make and a
C++11 compiler. This plugin has no extra dependencies.

```
export RACK_DIR=/path/to/Rack-SDK
make            # build plugin.dylib / plugin.dll / plugin.so
make dist       # create dist/map23-<version>-<os>-<cpu>.vcvplugin
make install    # build and install into your Rack user plugins folder
```

On Windows, build inside MSYS2 (mingw64 shell) with the Windows Rack SDK.
GitHub Actions builds all four packages (macOS x64 and ARM64, Windows x64,
Linux x64) on every push; pushing a tag such as `v2.0.0` publishes them as a
GitHub Release (the tag must match the version in `plugin.json`).

## Installation

Manual install: unzip the `.vcvplugin` package into Rack’s user plugins folder
(`Documents/Rack2/plugins-mac-arm64/` on macOS ARM64, `plugins-win-x64/` on
Windows, `plugins-lin-x64/` on Linux), then restart Rack. Or use `make install`
when building from source.

## Licence

map23 is free software under the **GNU General Public License v3.0 or later**
(see the `LICENSE` file). Original implementation; no third-party code or
content is included.
