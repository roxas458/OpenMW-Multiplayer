# OpenMW Multiplayer (OMWMP): rebranding

The project formerly named Morrowind Together adopts OpenMW Multiplayer, abbreviated OMWMP, as its public name. It remains independent of the upstream OpenMW and TES3MP teams.

The first rebranding commit updates the README, launcher titles, multiplayer browser, mod manager, translations and default hostname for new configurations. Existing saved profile values are not rewritten. Existing source history and upstream credit are retained. The GitHub repository slug remains Morrowind-Together until the owner renames it in repository settings.

## Compatibility

This is a display/documentation migration, not a gameplay release. Keep protocol 61, MTW v13, executable names, wire IDs, save and recovery locations, legacy command names, workflow and package filenames unchanged. Do not blanket-replace TES3MP identifiers or copyright notices. Existing packages retain their original labels. A later packaging migration must update the executable consumers, tests and packaging scripts together and validate both fresh installs and upgrades.

No new build is requested in this commit. The previous Windows validation succeeded before this change. The new launcher strings require compilation and visual testing.
