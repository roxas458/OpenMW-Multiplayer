# 1.0.0 RC4.9.3 — Advanced OpenMW Feature Parity & Mod Integration

Source candidate. Compilation and all new runtime tests remain pending.

- Restore upstream components-tests and openmw-tests in Windows validation; fail on either test executable failure, retain logs and XML reports. OpenMW-CS tests remain separate. Existing transport and software renderer checks retained.
- Add optional revision-checked Lua compare-and-set and exact decimal revision accessor; keep old API, authority and event restrictions. Native bridge regression covers stale revisions even with unchanged values, loss of authority, queue and reset. Lua VM and mod gameplay integration still require testing.
- Add a read-only SHA-256 inventory utility for ordered selected data directories, including loose Lua modules, textures, models and archives. This is separate from ordered plugin CRC handshake; it does not resolve OpenMW VFS or enforce matching resources on connection. Different cosmetic files or directory layouts can legitimately differ. Do not scan home directories or saves; exported filenames may identify installed mods.
- Native ObjectState serializer regression cases cover v37/v38, base fields, stale identity clearing, static references and invalid multiplayer identity. This is not a full native-save import test.
- Protocol 71, world archive v20 and native save format 38 unchanged; no save conversion or compatibility guarantee.
- RC4.9.2 remains the last verified Windows package.

## Resource inventory

From the extracted package, run on the host (Python 3):

```powershell
python tools/resource_inventory.py "C:\Games\Morrowind\Data Files" "C:\Mods\TamrielRebuilt" > resource-inventory.json
```

With the same configured root order, compare on the other client:

```powershell
python tools/resource_inventory.py --expected resource-inventory.json "D:\Morrowind\Data Files" "D:\Mods\TamrielRebuilt"
```

Use PowerShell 7 or UTF-8 output redirection. Also use verify_profile.py for actual enabled plugin order. Inventory is advisory; compare only trusted local files. Root paths are not exported. Exit 0 means exact match, 2 mismatch, 1 read/validation error.

## Retail validation (not executed)

Use separate disposable profiles and two independently launched full clients, not the existing render-peer simulation. Match game expansions, plugin load order and resources. First vanilla, then separate Tamriel Rebuilt / Project Tamriel profiles, with actual compatible dependencies. Verify interior/exterior movement, cell transitions, doors, dialogue and quests, dense NPC areas, authority handoff, reconnect and server restart. Record build SHA, mods and logs. Test v37 official save import from copies only; save/reload v38 and compare inventory, journal and actor state; never overwrite official saves. Compare official 0.51 graphics on the same GPU/settings (shadows, water, postprocessing, meshes and DDS). Existing Mesa test is not a hardware or retail parity test. Do not mark scenarios passed without evidence.

Seamless NPC migration, arbitrary scripted-actor state, native item exchange settlement and Tamriel Rebuilt compatibility remain unfinished/unverified. No new protocol or archive migration.

## Startup recovery follow-up

Fix missing recorded Quicksave.omwsave: resolve the existing parent under the configured saves directory instead of canonicalizing a missing file. If the original is absent and its sibling .bak matches the journal's exact recorded fingerprint, copy it back without replacing any existing file or removing the backup. Full native load, exact inventory comparison and definitive server receipt remain mandatory before the journal can clear. Missing directories, missing or different backup, legacy journal without a fingerprint, changed original and different selected save still stop recovery with actionable diagnostics. The original recorded path is logged as MT_STARTUP_RECOVERY_BASE. Never delete the journal or use an unrelated/newest save. New transactions are refused before submission if no readable base-save fingerprint exists; save the character first. Added filesystem regression coverage; native compilation and live recovery validation pending.
