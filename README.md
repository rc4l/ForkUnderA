# ForkUnderA

[![Build](https://img.shields.io/github/actions/workflow/status/rc4l/ForkUnderA/test-and-build.yml?branch=main)](https://github.com/rc4l/ForkUnderA/actions/workflows/test-and-build.yml)
[![Release](https://img.shields.io/github/v/release/rc4l/ForkUnderA?sort=semver)](https://github.com/rc4l/ForkUnderA/releases)
[![Release date](https://img.shields.io/github/release-date/rc4l/ForkUnderA)](https://github.com/rc4l/ForkUnderA/releases/latest)
[![Tests](https://img.shields.io/endpoint?url=https://raw.githubusercontent.com/rc4l/ForkUnderA/badges/tests.json)](https://github.com/rc4l/ForkUnderA/actions)
[![License](https://img.shields.io/github/license/rc4l/ForkUnderA)](LICENSE.txt)

ForkUnderA is a GPL-compliant fork of Zandronum. You can track our [development progress here](https://commit-tracker.cantstopscrolling.net).

Modders: the [modding docs](https://commit-tracker.cantstopscrolling.net/docs/) cover what ForkUnderA adds to DECORATE, ACS, GLDEFS, MAPINFO, models and other lumps. Every download carries them in its `docs` folder.

## Building

- **macOS:** `./mac_compile.sh`
- **Linux:** `./linux_compile.sh`
- **Windows:** `.\windows_compile.ps1`
- **Windows, for developers:** [fast rebuilds with Ninja and ccache](docs/windows-ninja-build.md)

## Major Changes

- Fully GPL Compliant. You can make commercial games with this.
- In-game server browser and wad downloader.
- GZDoom base > 2.0.5
- OpenGL renderer upgraded
- Borderless Windows
- Freeform Menus (and other things ported from QZandronum)
- Full IPV6 support
- In-engine video recording
- Advanced crash reporter

## Incoming Changes

- Vulkan rendering pipeline
- MBF21 Support
