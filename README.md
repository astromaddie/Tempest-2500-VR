# Tempest 2500 VR

I put Tempest 2000 and the Jaguar Virtual Light Machine on the same 60 Hz clock. The web opens around you between levels and the light synth keeps going as you fly through. It runs on Steam Frame as a native ARM64 OpenXR app. Sweep the motion-tracked right controller across the web to steer the claw.

## What you'll need

Put these files under `game/` in the checkout. The hashes are SHA-256.

| File | Source | Hash |
|---|---|---|
| `Tempest 2000 (World).j64` | Your 2 MiB Jaguar cartridge dump | `f82b80771f410b4f4cda4726f7926b07bcada728ee2c75ef4d3e8c3b20ca34ce` |
| `VirtualLightMachine.jag` | [mwenge's free v0.1 build](https://github.com/mwenge/vlm/releases/tag/v0.1) | `048c35f52a0b425a392805cb8faebffb18b04113e0fe4e561c7780a0b1a06586` |

## Build and install on Steam Frame

I use Ubuntu with Bash, curl and Docker Buildx. On x86 you'll need Linux ARM64 emulation. On Windows I use Docker Desktop with Ubuntu WSL integration and rsync. Run `.\Start-Windows.ps1` once to copy the checkout into Ubuntu and build there. From a Linux checkout, run `bash tools/build-wsl.sh`.

The script builds the Docker image and checks the cartridges and OpenXR archive. CMake fetches the pinned game sources and applies my renderer changes in the build directory. The build runs the scripted test and a desktop capture under Xvfb.

Extract `build/Tempest2500VR-arm64.tar.gz` on the Frame. Copy both files into `Tempest2500VR/game/`. Add `Tempest2500VR/LAUNCH-STEAM-FRAME.sh` as a VR shortcut in Steam with Steam Linux Runtime 4 ARM64. Face forward when you start.

## Desktop

I use CMake 3.20 or newer, Python 3.9 or newer, a C++20 compiler, SDL2 and OpenGL. On macOS run `./Play.command --stereo`. On Linux install the development packages for GLX, GLEW and X11 too. From the checkout run

```sh
bash tools/sdk.sh build-sdk
cmake -S . -B build-host -G Ninja -DCMAKE_BUILD_TYPE=Release -DT25_OPENXR_SOURCE="$PWD/build-sdk"
cmake --build build-host --target t2500
build-host/t2500 --stereo
```

Run `bash tools/check-host.sh build-host` for the host tests. For music alone, use `build-host/t2500 --stereo --music song.wav` with a 44.1 kHz, 16-bit stereo PCM WAV and the VLM file.

## Controls

Once the claw appears, sweep the right controller towards a lane. The laser lights the selected lane immediately. Its bright centre marks where the claw will stop. You can point beyond the rim and keep steering. On a loop the claw follows the direction from the centre of the web. On an open web it stops at the ends. Hold still to keep a lane as the camera pans. Use the left stick to take over or navigate menus. Release it and sweep again to resume aiming.

| Action | Keyboard | Frame or SDL gamepad |
|---|---|---|
| Move and select | Arrows | Left stick or SDL D-pad |
| Jaguar B or confirm | Space or Return | A |
| Jaguar A or C | Z or X | X or B |
| Pause | P | Menu or Start |
| Change effect | Y | Y |
| Toggle desktop stereo | V | |
| Recenter | R | View or Back |
| Quit desktop | Esc | |

I use the original game for the menus, collision detection and scoring. EEPROM writes go to `$XDG_DATA_HOME/tempest2500/cartridge.eeprom`, defaulting to `~/.local/share/tempest2500/cartridge.eeprom`. The scripted probes use a throwaway cartridge.

See [how I render the web](docs/VR_ARCHITECTURE.md).

## Credits and licence

Jeff Minter made Tempest 2000 and the original light synth. I used [mwenge's disassembly](https://github.com/mwenge/vlm) and the free build linked above. Thanks to Frogacuda and [Tempest Collection](https://github.com/jedeyesniv-art/Tempest-Collection) for the game reconstruction and picture test this builds on.

My code is [MIT](LICENSE). See [third-party notices](THIRD_PARTY.md) for the upstream code and build pins.
