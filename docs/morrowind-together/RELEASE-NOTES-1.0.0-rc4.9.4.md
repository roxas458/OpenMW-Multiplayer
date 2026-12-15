# OpenMW Multiplayer 1.0.0 RC4.9.4 — Fresh Start & Native Save Compatibility

Windows x64 automated validation passed at commit 7014c15ed0be89d4d8188e14d9d719dd79579ec8 ([run 49455786128](https://github.com/roxas458/OpenMW-Multiplayer/actions/runs/49455786128)). All ten transport tests, resource inventory, client/server/launcher build, native graphics fixture and original OpenMW regression suites passed. [Verified artifact](https://github.com/roxas458/OpenMW-Multiplayer/actions/runs/49455786128/artifacts/16843016788). Retail two-client gameplay and original-save import remain unverified.

## Fresh start and import

In Multiplayer > Join, select the existing OpenMW saves/recovery profile to continue your current world, or use New game profile to create a separate empty client data directory. Import OpenMW save creates a new isolated client profile and copies the selected .omwsave to saves/Imported/Original.omwsave. Select Load Game after joining. The launcher does not parse or certify the file; the engine's native preflight and content-order checks remain authoritative.

Profile directories are mt-client-<random UUID> beside the launcher; the selected profile is remembered and passed as --user-data. Old saves and recovery journals are not moved or cleared. Use one client process per profile; the new profile is not a server reset, account reset or transaction cancellation. Use a new named server world for a fresh campaign. Do not reconnect an old imported character to an advanced world to replay inventory transactions. For unresolved transfers, recover the original profile against the original server.

Save/overwrite of v37 or earlier creates a new native slot; quicksave rotation excludes older format slots. The v38 file is not readable by official 0.51.0. This protects the imported original from normal save operations, not deliberate deletion or external editing. Existing matching-content checks now log the first differing slot, including missing/extra content. Matching filenames/order does not prove that the original mod bytes match; use matching mod versions and the existing resource inventory tool.

Protocol 71, MTW v20 and native save format 38 unchanged.

## Retail validation still pending

Launcher self-test covers separate directories, copy preservation and --user-data arguments. Native tests from RC4.9.3 remain enabled. Test new profile with an unresolved legacy fence, resume legacy profile, import official v37 from a disposable copy, verify character level, stats, skills, spells, inventory and journal offline then on a new private server, save v38, reload, confirm source bytes unchanged, reject mismatched content order, and reconnect with two clients. Server quest/NPC world state is separate; importing one save does not migrate a single-player campaign into the shared server archive. Test real modded saves separately. No retail character transfer has yet been confirmed.

## Stability follow-up

- Exclusive OS-backed client data-directory lock prevents concurrent fork clients from writing the same saves/fence; stale marker after a crash is not a held lock. This does not lock unmodified upstream OpenMW processes. Choose separate profiles for two clients.
- Missing remembered profile no longer silently falls back to the legacy profile.
- Restrict native transaction journals to one outstanding operation because startup recovery supports one MT2 entry. After confirmed settlement, save before the next shared transfer. A failed submission or partial native rollback without a definitive outcome retains the fence and blocks checkpointing; manual review may still be required. Do not retry or discard that journal. Deleting save slots is also blocked while recovery is pending.
- Added standalone filesystem lock and single-journal regression coverage. Full Windows compilation and automated regressions subsequently passed; retail multiplayer tests remain required.

Additional CI fix: disable GoogleTest installation so upstream test development libraries are not pulled into the Windows candidate package. Save dialog now checks whether deletion is allowed before removing a slot from its list. Profile lock survives exceptional engine teardown as well as normal exit.
