# OpenMW Multiplayer (OMWMP): rebranding and migration

Formerly Morrowind Together, this independent project is now hosted at https://github.com/roxas458/OpenMW-Multiplayer. Upstream history, author credits and licenses remain intact.

## RC4.7 binary and package naming

| Component | New name |
|---|---|
| Client output | openmw-mp.exe |
| Dedicated server output | openmw-mp-server.exe |
| Qt launcher | openmw-launcher.exe |
| Windows package | OMWMP-1.0.0-rc4.7-Windows-x64 |
| Display version | 1.0.0-rc4.7 |
| Network protocol | 61 |
| World archive | MTW v13 |

CMake target identifiers and legacy build options remain compatible. The OMWMP display version is centralized in Version.hpp for server output and discovery. Existing Lua tes3mp API, wire IDs, handshake identity, user-data paths, server config filenames, logs, recovery journals and save files remain unchanged. The new Qt emblem is generated at runtime and an SVG is provided for project branding. Windows executable resource icons have not yet been replaced.

Extract the new package into a clean directory, keep the old installation and backups, copy only required user configuration/game content as appropriate, and use matching client/server builds. Existing custom scripts or shortcuts that reference tes3mp.exe or tes3mp-server.exe must be updated. Do not mix old and new binaries. The previous RC4.6.5 validation passed; RC4.7 requires its own Windows and upgrade validation. No automatic release or build is requested.
