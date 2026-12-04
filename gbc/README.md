# Turdtris: Call of Doody, Game Boy Color edition

A Game Boy Color port written in C with [GBDK-2020](https://github.com/gbdk-2020/gbdk-2020).
It reuses the Godot game's piece shapes, gravity table, songs, palettes and font (`tools/gen_data.py` reads `../main.gd`).

**Status: first playable, never run on hardware or in an emulator by its author.** The game logic is
checked on a PC with `make test` (stub headers, sanitizers); the graphics and sound code is the part that
still needs a real look and listen.

## What's in
- A-type game: all 7 pieces, rotation (A / B), gravity table by level, soft drop, scoring, levels every 10 lines
- Turds: brown, **L and J green, O red**, with random **corn kernels** (about 3 in 10 pieces, fixed once landed)
- Fart on every new piece (noise channel), flush on line clears
- 4 songs (Fart Fanfare, Korobeiniki, Brownsleeves, Loose Groove) plus the title theme
- Optional INSTANT PLOP (Up), toggled on the title screen

## What's not (yet)
B-type, high score saving, the win screen and rocket, the butt, ghost outline, pieces melding together, level-up chime.

## Controls
| | |
|---|---|
| D-pad left / right | move |
| D-pad down | soft drop |
| A / B | rotate |
| Up | instant plop (if ON) |
| Start | start / pause |
| Select | next song (title: toggle INSTANT PLOP) |
| Left / Right on title | choose song |

## Build
- **GitHub:** push, then download `turdtris-gbc` from the *gbc* workflow's artifacts (tagged `v*` releases get the `.gbc` attached).
- **Locally:** install GBDK-2020, then `make GBDK_HOME=/path/to/gbdk` to get `turdtris.gbc`.
- Play it in any Game Boy Color emulator (SameBoy, mGBA, BGB) or on a flash cart.
