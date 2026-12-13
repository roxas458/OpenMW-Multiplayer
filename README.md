# OpenMW Multiplayer (OMWMP)

**One world. Many adventures.**

Independent open-source multiplayer project based on OpenMW 0.51.0 and TES3MP, previously known as Morrowind Together. Our goal is cooperative exploration and quest progression in the native Morrowind engine. This is not an official OpenMW or TES3MP release.

[![Windows validation](https://github.com/roxas458/Morrowind-Together/actions/workflows/mt-windows-server.yml/badge.svg?branch=main)](https://github.com/roxas458/Morrowind-Together/actions/workflows/mt-windows-server.yml)
![Development status](https://img.shields.io/badge/status-release%20candidate-orange)
![Protocol](https://img.shields.io/badge/protocol-61-blue)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)

## Development status

| Component | Current state |
| --- | --- |
| Development candidate | 1.0.0 RC4.6.5 stability audit |
| Engine | OpenMW 0.51.0 |
| Network protocol | 61 |
| World archive | MTW v13 |
| Windows x64 | [Successful validation of pre-rebrand code](https://github.com/roxas458/Morrowind-Together/actions/runs/49112453300) |
| Public stable release | Not yet published |

## Features

- Native multiplayer client and dedicated server with player, appearance, movement and animation synchronization.
- Cell-scoped NPC authority, static reference binding, object synchronization and persistent world state.
- Server-checked inventory transfers, historical receipts and conservative recovery of supported transactions.
- Cooperative dialogue and journal mechanisms, with restrictions on script side effects.
- Ordered mod manifest verification, CRC checks and multiplayer mod manager.
- Opt-in Lua shared variables and event counters through `openmw.multiplayer`.
- Qt launcher with server profiles and server browser.

These features are implemented to varying degrees; passing automated validation is not proof of full campaign or mod compatibility. Arbitrary Lua/MWScript side effects, generated actor persistence, and Tamriel Rebuilt gameplay still require further development or testing.

## Getting started

1. Own and install the original Morrowind game and any required expansion/mod data.
2. Open [Windows validation builds](https://github.com/roxas458/Morrowind-Together/actions/workflows/mt-windows-server.yml) and download the artifact from a successful run. GitHub sign-in may be required.
3. Extract the package and read its included instructions. Configure both clients with matching game content, version and load order.
4. Launch the server and connect using the multiplayer launcher on a trusted LAN or VPN. Back up character saves and server archives before testing.

Existing RC packages use `tes3mp.exe`, `tes3mp-server.exe` and `openmw-launcher.exe`. The rebranding intentionally preserves these names and existing data paths until a validated migration is available.

## Documentation

- [Installation and two-player checks](docs/morrowind-together/RELEASE-PREPARATION-1.0.0-rc4.md)
- [Inventory recovery](docs/morrowind-together/RC4.6.2-RECOVERY.md)
- [Mod compatibility](docs/morrowind-together/RC4.6.3-MOD-COMPATIBILITY.md)
- [Lua multiplayer API](docs/morrowind-together/RC4.6.4-LUA-SYNC.md)
- [Modded world validation](docs/morrowind-together/RC4.6.5-MODDED-WORLD.md)
- [Stability audit](docs/morrowind-together/RC4.6.5-STABILITY-AUDIT.md)
- [Development history](DEVELOPMENT_PROGRESS.md)
- [Branch policy](docs/morrowind-together/BRANCHING.md)
- [Rebranding and migration](docs/morrowind-together/OMWMP-REBRANDING.md)

## Credits and licensing

Built on the work of [OpenMW](https://openmw.org/) and [TES3MP](https://tes3mp.com/), with thanks to their contributors. The original source history, copyright notices and licenses remain intact. See [AUTHORS.md](AUTHORS.md), [LICENSE](LICENSE), [LICENSE-TES3MP](LICENSE-TES3MP), [TES3MP credits](tes3mp-credits.md) and [upstream engine information](docs/morrowind-together/UPSTREAM-README.md). Original Morrowind game assets are not distributed by this project.
