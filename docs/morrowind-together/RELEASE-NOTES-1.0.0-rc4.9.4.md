# OpenMW Multiplayer 1.0.0 RC4.9.4 — Fresh Start & Native Save Compatibility

Source candidate. RC4.9.2 is still the last validated Windows build. RC4.9.3 and RC4.9.4 need compilation and runtime validation.

## Fresh start and import

In Multiplayer > Join, select the existing OpenMW saves/recovery profile to continue your current world, or use New game profile to create a separate empty client data directory. Import OpenMW save creates a new isolated client profile and copies the selected .omwsave to saves/Imported/Original.omwsave. Select Load Game after joining. The launcher does not parse or certify the file; the engine's native preflight and content-order checks remain authoritative.

Profile directories are mt-client-<random UUID> beside the launcher; the selected profile is remembered and passed as --user-data. Old saves and recovery journals are not moved or cleared. Use one client process per profile; the new profile is not a server reset, account reset or transaction cancellation. Use a new named server world for a fresh campaign. Do not reconnect an old imported character to an advanced world to replay inventory transactions. For unresolved transfers, recover the original profile against the original server.

Save/overwrite of v37 or earlier creates a new native slot; quicksave rotation excludes older format slots. The v38 file is not readable by official 0.51.0. This protects the imported original from normal save operations, not deliberate deletion or external editing. Existing matching-content checks now log the first differing slot, including missing/extra content. Matching filenames/order does not prove that the original mod bytes match; use matching mod versions and the existing resource inventory tool.

Protocol 71, MTW v20 and native save format 38 unchanged.

## Validation pending

Launcher self-test covers separate directories, copy preservation and --user-data arguments. Native tests from RC4.9.3 remain enabled. Test new profile with an unresolved legacy fence, resume legacy profile, import official v37 from a disposable copy, verify character level, stats, skills, spells, inventory and journal offline then on a new private server, save v38, reload, confirm source bytes unchanged, reject mismatched content order, and reconnect with two clients. Server quest/NPC world state is separate; importing one save does not migrate a single-player campaign into the shared server archive. Test real modded saves separately. No retail character transfer has yet been confirmed.
