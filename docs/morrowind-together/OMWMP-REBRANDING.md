# OpenMW Multiplayer (OMWMP): rebranding and migration

Formerly Morrowind Together, this independent project is now hosted at https://github.com/roxas458/OpenMW-Multiplayer. Upstream history, author credits and licenses remain intact.

## RC4.7 binary and package naming

| Component | New name |
|---|---|
| Client output | openmw-mp.exe |
| Dedicated server output | openmw-mp-server.exe |
| Qt launcher | openmw-launcher.exe |
| Windows package | OMWMP-1.0.0-rc4.8.6-Windows-x64 |
| Display version | 1.0.0-rc4.8.6 |
| Network protocol | 65 |
| World archive | MTW v16 |

CMake target identifiers and legacy build options remain compatible. The OMWMP display version is centralized in Version.hpp for server output and discovery. Existing Lua tes3mp API, wire IDs, handshake identity, user-data paths, server config filenames, logs, recovery journals and save files remain unchanged. RC4.7.1 preserves the original OpenMW client and launcher icons, including Qt window icons and the launcher header. The dedicated server uses the original OpenMW icon with a small network badge (16, 32 and 48 px). The previous experimental OMWMP emblem remains in historical documentation but is not used as the application icon. Stock OpenMW resource selection remains unchanged.

MTW v16 adds separate dynamic inventory records. Older servers cannot read v16 archives; keep a verified v15 backup for downgrade. Native save format 38 adds optional identity metadata; keep format 37 backups. Protocol 65 requires matching client and server builds. Extract the new package into a clean directory, keep the old installation and backups, copy only required user configuration/game content as appropriate, and use matching client/server builds. Existing custom scripts or shortcuts that reference tes3mp.exe or tes3mp-server.exe must be updated. Do not mix old and new binaries. RC4.8.4 Windows validation passed. RC4.8.5–RC4.8.6 remain unvalidated until explicitly built; no public release is authorized.
