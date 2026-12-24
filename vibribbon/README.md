# Vib-Ribbon for Wii, Wii U and Switch

The PAL PlayStation game, statically recompiled to C and run through the
[PSXRecomp](https://github.com/Alexbeav/psxrecomp) runtime. Controllers go
through [libwiiinput](https://github.com/quatric/libwiiinput),
[libwiiuinput](https://github.com/quatric/libwiiuinput) and
[libswitchinput](https://github.com/quatric/libswitchinput).

**Nothing from the game is in this repository or its releases.** You supply your
own disc image; the C is generated from it on your machine, so the finished
program is yours to build, not to download.

## Build

Needs devkitPro (devkitPPC + libogc for Wii; wut + `wiiu-sdl2` for Wii U;
devkitA64 + libnx + `switch-sdl2` for Switch), CMake, Ninja, Python 3, git and
curl.

```sh
scripts/gen.sh "/path/to/Vib-Ribbon (Europe) (En,Fr,De,Es,It) (Track 1).bin"
make wii        # build/wii/boot.dol
make wiiu       # build/wiiu/vibribbon.wuhb
make switch     # build/switch/vibribbon.nro
```

## Install

Copy the program plus two things from your build and disc into one folder on the
SD card:

| Console | Folder | Program |
|---|---|---|
| Wii | `sd:/apps/vibribbon/` | `boot.dol` |
| Wii U | `sd:/wiiu/apps/vibribbon/` | `vibribbon.wuhb` |
| Switch | `sd:/switch/vibribbon/` | `vibribbon.nro` |

```
openbios.bin        build/psxrecomp/bios/openbios.bin
disc/*.cue, *.bin   the whole disc image, all eight tracks
```

## Controls

| PlayStation | Wii Remote (sideways) | Classic / Pro / GamePad / Switch | GameCube |
|---|---|---|---|
| L1 (block) | D-pad left | L | L |
| D-pad down (loop) | D-pad down | D-pad down | D-pad down |
| Cross (wave) | 2 | bottom face button (B) | A |
| R1 (pit) | 1 | R | R |
| Circle / Triangle | A / B | A / X | X / Y |
| Start / Select | + / - | + / - | Start / - |

HOME leaves the game.

## Testing

```sh
make wii EXIT_SECONDS=150
DOLPHIN_NOGUI=/path/to/dolphin-emu-nogui tests/run-wii.sh "/path/to/disc folder"

make host EXIT_SECONDS=30     # headless desktop build of the shared code
build/obj-host-exit30/vibribbon-host <folder with openbios.bin and disc/>
```

The Wii test needs a [dolphin-felk](https://github.com/Felk/dolphin) build for
its scripting.

## Status

- **Shared core (desktop build):** boots from the disc image to the title and
  language screen, with sound and input.
- **Wii:** boots in dolphin-felk and draws the game's opening, but runs far
  below full speed (roughly 6 frames a second; PAL needs 50), so it is not
  playable yet. Not run on a real console.
- **Wii U and Switch:** build only. Not run on a console or an emulator.
- **Not done:** building levels from your own audio CDs, memory card saves.
