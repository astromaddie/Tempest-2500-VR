# Third-party notices

My MIT licence covers my changes. The original programs and data stay with their owners. I don't include them here.

## Source inputs

I fetch [Tempest Collection](https://github.com/jedeyesniv-art/Tempest-Collection/tree/3532b9f6c291790b5760d428f57a32282e935a90) at `3532b9f6c291790b5760d428f57a32282e935a90`. The archive's SHA-256 is `a25bb754add07b2bd05ecd3e83dd040a2dd393fdbc82a585aacb280b8afbe7e8`. I found no licence for the Tempest 2000 runtime or picture test. I use Frogacuda's reconstruction, the collection's VLM layer and its picture test from the build directory. [My edits](tools/edits.py) apply to that exact revision.

I include a modified copy of the native VLM from the same revision under [MIT-0](upstream/src/vlm/LICENSE-MIT-0.txt), Copyright 2026 John. I generate the effect catalogue from the downloaded layer. [mwenge's VLM disassembly and build](https://github.com/mwenge/vlm/releases/tag/v0.1) are separate inputs.

## Linux build

The ARM64 build fetches [OpenXR SDK 1.1.63](https://github.com/KhronosGroup/OpenXR-SDK/tree/release-1.1.63) under Apache-2.0. SHA-256 `5b8dac0608f49498fe8e95f562fe6bcf0bc781e561f137348a8c251d06a88b6f`.

I use [Ubuntu 22.04](https://packages.ubuntu.com/jammy/) packages for system dependencies. The archive includes [GLEW 2.2](https://glew.sourceforge.net/), with its BSD, MIT and Khronos notices in `lib/GLEW-copyright`. The [Dockerfile](docker/linux.Dockerfile) checks the following SHA-256 hashes.

| Download | Licence | SHA-256 |
|---|---|---|
| [SDL 2.30.11](https://github.com/libsdl-org/SDL/releases/tag/release-2.30.11) | zlib | `8b8d4aef2038533da814965220f88f77d60dfa0f32685f80ead65e501337da7f` |
| [CMake 3.31.6](https://github.com/Kitware/CMake/releases/tag/v3.31.6) ARM64 | BSD-3-Clause | `b4cc788d63112b2749b40627e719eb5d3b8ed8f00c36d77189f4019cfe64bc9e` |
| CMake 3.31.6 x86-64 | BSD-3-Clause | `5a1133ff103c71eb5120e2cc3de922733e7d8a26a98ae716397e8676adb367bf` |
