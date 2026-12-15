# OpenMW Multiplayer (OMWMP)

<img src="files/launcher/images/openmw.png" width="96" alt="Original OpenMW emblem">

**One world. Many adventures.**

Independent open-source multiplayer project based on OpenMW 0.51.0 and TES3MP, previously known as Morrowind Together. Our goal is cooperative exploration and quest progression in the native Morrowind engine. This is not an official OpenMW or TES3MP release.

[![Windows validation](https://github.com/roxas458/OpenMW-Multiplayer/actions/workflows/mt-windows-server.yml/badge.svg?branch=main)](https://github.com/roxas458/OpenMW-Multiplayer/actions/workflows/mt-windows-server.yml)
![Development status](https://img.shields.io/badge/status-release%20candidate-orange)
![Protocol](https://img.shields.io/badge/protocol-78-blue)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)

## Development status

| Component | Current state |
| --- | --- |
| Development candidate | 1.0.0 RC4.24.7 cooperative stability and pre-build audit (source candidate; validation pending) |
| Engine | OpenMW 0.51.0 |
| Network protocol | 78 (matching RC4.24.7 client/server required) |
| World archive | MTW v24 (reads v23 and older supported archives; back up before upgrade) |
| Windows x64 | Last verified: [RC4.11.2 validation](https://github.com/roxas458/OpenMW-Multiplayer/actions/runs/49473670840) |
| Public stable release | Not yet published |

## Features

- Native multiplayer client and dedicated server with player, appearance, movement and animation synchronization.
- Cell-scoped NPC authority, static reference binding, object synchronization and persistent world state.
- Server-checked inventory transfers, historical receipts and conservative recovery of supported transactions.
- Cooperative dialogue and journal mechanisms, with restrictions on script side effects.
- Ordered mod manifest verification, CRC checks and multiplayer mod manager.
- Opt-in Lua shared variables and event counters through `openmw.multiplayer`.
- Qt launcher with server profiles and server browser.

These features are implemented to varying degrees; passing automated validation is not proof of full campaign or mod compatibility. RC4.9.2 adds authenticated read-only exchange quotes, explicit successful inventory recovery acknowledgement and same-cell exterior native remote probes. Transient native saves, seamless live replica migration, normal remote-avatar targeting, Activate replay, full item exchange, arbitrary Lua/MWScript side effects and Tamriel Rebuilt gameplay still require further development or testing.

## Getting started

1. Own and install the original Morrowind game and any required expansion/mod data.
2. Open [Windows validation builds](https://github.com/roxas458/OpenMW-Multiplayer/actions/workflows/mt-windows-server.yml) and download the artifact from a successful run. GitHub sign-in may be required.
3. Extract the package and read its included instructions. Configure both clients with matching game content, version and load order.
4. Launch the server and connect using the multiplayer launcher on a trusted LAN or VPN. Back up character saves and server archives before testing.

RC4.7 changes the multiplayer client and server to `openmw-mp.exe` and `openmw-mp-server.exe`. The launcher remains `openmw-launcher.exe`. Use a fresh extracted package; do not mix binaries from different builds. Pre-RC4.7 packages still use the legacy TES3MP filenames. Existing save and configuration formats are unchanged by this rename.

During connected gameplay, press F6 (if not bound) for the native MyGUI window with Overview, Players, Quests, World and Settings tabs. Create a party, invite another player and have them accept. Compatible journal progress defaults to on for party members; simple completion is opt-in. Party membership and quest archives can be restored using a private per-profile, per-endpoint credential on configured persistent servers. The existing transport is not encrypted: use trusted servers only, keep identity files and world archives private. Completion consent remains session-local. The cooperative menu key can be rebound in Controls; menu language follows preferred locales. Console commands remain diagnostic. Party HUD shows last-known dynamic statistics, distance in engine units and active dialogue status. Toggle HUD, local/global-map markers, distance and journal/dialogue notifications via F6 → Settings → HUD options. Appearance provides nameplates, compass direction, size and opacity. F6 → World → Waypoints: leader creates or moves numbered points at their current server-observed position, selects a goal or deletes points. All members see the party points and selected goal. Double-click the local map and choose Share with party to explicitly publish a user note; regular OK remains private. First line is a name (64 UTF-8 bytes), rest is description (128 bytes). Leader can enable member creation and change categories in Waypoints → Manage. No automatic quest markers.

If startup recovery reports a deleted character, do not remove the journal to rejoin the old world. Close the game and stop the managed server, then use Multiplayer → Start fresh local campaign. The launcher creates an empty client profile and an independent local world, copies the previous recovery journal into a diagnostic archive, and retains the original saves and server data in place. Start the new server and choose Join My Server → New Game. The original profile remains fenced until exact recovery is possible; use the Saves tab for a separate verified server snapshot.

Windows multiplayer validation is manual-only while RC4.24.7 is being stabilized. See the [two-PC retail checklist](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.2.md) for reproduction and acceptance steps. Automated transport and fixture tests are not retail campaign validation.

Choose F6 → Settings → Language / Язык → Русский, English or Auto. The override is stored with HUD preferences, separately from the native game language. Auto follows OpenMW's preferred locales (default en). Dialogue text still uses the speaking player's installed game language.

## Documentation

- [Installation and two-player checks](docs/morrowind-together/RELEASE-PREPARATION-1.0.0-rc4.md)
- [Inventory recovery](docs/morrowind-together/RC4.6.2-RECOVERY.md)
- [OpenMW 0.51 feature parity and mod compatibility audit](docs/morrowind-together/OPENMW-0.51-FEATURE-PARITY-AUDIT.md)
- [Mod compatibility](docs/morrowind-together/RC4.6.3-MOD-COMPATIBILITY.md)
- [Lua multiplayer API](docs/morrowind-together/RC4.6.4-LUA-SYNC.md)
- [Modded world validation](docs/morrowind-together/RC4.6.5-MODDED-WORLD.md)
- [RC4.24.7 cooperative stability and language selection](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.7.md)
- [RC4.24.6 party dialogue history and shared quests](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.6.md)
- [RC4.24.5 party dialogue preview and NPC recovery](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.5.md)
- [RC4.24.4 inventory and cooperative interaction stability](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.4.md)
- [RC4.24.3 container and cell authority stability](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.3.md)
- [RC4.24.2 cooperative gameplay validation](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.2.md)
- [RC4.24.1 startup recovery and fresh campaigns](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.1.md)
- [RC4.24.0 cooperative NPC and companion snapshots](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.24.0.md)
- [RC4.23.0 cooperative journal and dialogue observations](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.23.0.md)
- [RC4.22.0 manual map notes and journal notifications](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.22.0.md)
- [RC4.21.0 shared party waypoints](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.21.0.md)
- [RC4.20.0 party nameplates and global map](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.20.0.md)
- [RC4.19.0 party HUD and local-map integration](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.19.0.md)
- [RC4.18.0 native MyGUI party window](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.18.0.md)
- [RC4.17.0 persistent party identity and recovery](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.17.0.md)
- [RC4.16.0 party archive and native interface](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.16.0.md)
- [RC4.15.0 party-scoped cooperative interface](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.15.0.md)
- [RC4.14.0 cooperative settings and story-script integration](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.14.0.md)
- [RC4.13.0 cooperative dialogue and reward evidence](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.13.0.md)
- [RC4.12.0 cooperative quest synchronization](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.12.0.md)
- [RC4.11.2 performance optimization and memory stability](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.11.2.md)
- [RC4.11.1 deep code audit and vanilla compatibility](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.11.1.md)
- [RC4.11.0 vanilla gameplay parity and cooperative stability](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.11.0.md)
- [RC4.10.1 native actor lifecycle and cooperative gameplay expansion](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.10.1.md)
- [RC4.10.0 cooperative gameplay and native player integration](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.10.0.md)
- [RC4.9.5 named client profiles and verified save import](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.9.5.md)
- [RC4.9.4 fresh start and native save compatibility](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.9.4.md)
- [RC4.9.3 feature parity and mod integration](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.9.3.md)
- [RC4.9.2 native remote players and transaction integration](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.9.2.md)
- [RC4.9.1 native actor authority and stability audit](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.9.1.md)
- [RC4.9 unified NPC persistence and world authority](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.9.md)
- [RC4.8.9 cross-cell AI and recovery receipts](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.9.md)
- [RC4.8.8 targeted AI and migration foundation](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.8.md)
- [RC4.8.7 portable AI and inventory recovery](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.7.md)
- [RC4.8.6 native rebinding and migration foundation](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.6.md)
- [RC4.8.5 native identities and inventory checkpoints](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.5.md)
- [RC4.8.4 experimental authoritative restoration](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.4.md)
- [RC4.8.3 exterior NPC integration](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.3.md)
- [RC4.8.2 experimental dynamic NPC recovery](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.2.md)
- [RC4.8.1 dynamic entity persistence](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.1.md)
- [RC4.8 world synchronization and validation notes](docs/morrowind-together/RELEASE-NOTES-1.0.0-rc4.8.md)
- [Stability audit](docs/morrowind-together/RC4.6.5-STABILITY-AUDIT.md)
- [Development history](DEVELOPMENT_PROGRESS.md)
- [Branch policy](docs/morrowind-together/BRANCHING.md)
- [Rebranding and migration](docs/morrowind-together/OMWMP-REBRANDING.md)

## Credits and licensing

Built on the work of [OpenMW](https://openmw.org/) and [TES3MP](https://tes3mp.com/), with thanks to their contributors. The original source history, copyright notices and licenses remain intact. See [AUTHORS.md](AUTHORS.md), [LICENSE](LICENSE), [LICENSE-TES3MP](LICENSE-TES3MP), [TES3MP credits](tes3mp-credits.md) and [upstream engine information](docs/morrowind-together/UPSTREAM-README.md). Original Morrowind game assets are not distributed by this project.
