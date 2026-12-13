# OpenMW Multiplayer 1.0.0 RC4.7.1 — Advanced Branding & Launcher Modernization

Development candidate; Windows validation pending.

- Original OpenMW Windows and Qt icons for the multiplayer client and launcher. Dedicated server icon derived from the original 32-bit OpenMW icon with a small network badge (16, 32 and 48 px).
- OMWMP main menu title and version subtitle; original background, buttons, localization and controller handling retained. Loading screen adds a noninteractive brand label without modifying progress or important status messages.
- Restored the pre-modernization Morrowind-style launcher palette and original OpenMW header; retained OMWMP window title and public version label.
- Updated remaining inventory and interaction console display names.
- Synchronized public version, discovery test, package name and workflow artifact name.
- No changes to protocol 61, MTW v13, legacy wire identity, config names, or game data paths.

Test a clean Windows package: verify executable icons in Explorer, launch the Qt UI at normal and small sizes, enter and exit multiplayer menu, start the dedicated server and run discovery tests, verify main menu on a real game installation at 720p and 1080p, check loading and important messages, save and reconnect. Verify stock OpenMW retains its own icons and branding. Native UI changes have not yet been compiled or visually tested. Do not mix builds or publish an unvalidated release.
