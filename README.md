# Solstice Benchmark Edition

[Download the latest Windows 98 build](https://github.com/SubpixelDynamics/Solstice/releases/latest) · [Test guide](kit/README.TXT) · [Report results](https://github.com/SubpixelDynamics/Solstice/issues/new)

Solstice is a standalone ATI3DCIF benchmark for the ATI Rage Pro. A fixed 630-frame flight through the Arcade, Canal and Orrery measures how geometry, texture residency and rendering effects affect frame times. No game installation is required.

![The Orrery in Eclipse, captured in Windows 98 on an emulated Rage Pro](docs/eclipse.png)

## First run on a real card

Use Windows 98 with a working ATI3DCIF driver and 640x480 16-bit DirectDraw. Download the **Solstice-Benchmark-Win98** ZIP from Releases. Extract everything to a writable directory such as **C:\SOLBENCH**. Save your work and close other 3D applications.

| Run in order | What changes |
| --- | --- |
| FOUR.BAT | Zenith baseline for either card. 27 VQ textures, up to 512x512 |
| RGB.BAT | RGB565 textures sized to fit 4 MB |
| DUAL.BAT | Eclipse geometry and particles with two VQ sets capped at 256x256 |
| EIGHT.BAT | **8 MB only**. Full Eclipse with 54 resident maps, up to 512x512 |

Run **BENCH.EXE** for the settings panel. Choose a profile first, then adjust individual options. Use the [controlled tests](kit/README.TXT) to isolate a single variable. Eclipse uses two copies of the artwork and increases geometry and particles, so comparing its score directly with Zenith measures several changes at once.

## Share a result

Include CPU and clock, chipset, exact card and VRAM, AGP or PCI, OS and driver version. Attach a ZIP containing LOGS, CURRENT.TXT and LASTRUN.TXT after checking for machine details. Mention any corruption or missing effects, even if the run passed. If the driver hangs, stop testing and report the last visible scene and CURRENT.TXT.

FPS includes presentation and driver waits. The 1% low uses the mean duration of the slowest 1% of frames. A successful API call alone cannot establish image quality.

For emulation, avoid the original optimized 86Box build 52414745 with 8 MB. Use the [Rage Pro register mapping fix](https://github.com/SubpixelDynamics/86Box/commit/5b084e3b035ca1afeae8f3cd743c225841158917) or a build containing it. Physical cards do not need an emulator patch.

## Build

Use Python 3 on Windows and run **python release.py**. The script expects sibling VC6-SP6, ATI-SDK and DirectX-SDK trees or the CIFVSDIR, CIFSDK and CIFDX paths shown in the [workflow](.github/workflows/ci.yml). These dependencies are private. The packed artwork is included in assets/QUALITY.DAT. Run **python tools/test_bank.py** to verify it without the SDKs.

Main-branch build changes trigger a VC6 SP6 x86 build, option tests and a checked ZIP release. Pull requests run the public checks without access to the private dependencies.
