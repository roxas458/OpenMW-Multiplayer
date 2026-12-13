# OpenMW Multiplayer 1.0.0 RC4.8.1 — Persistent Dynamic Entities & Advanced NPC Lifecycle

Development candidate. Last verified Windows build is RC4.7.2. RC4.8 and RC4.8.1 code have not yet been compiled.

## Implemented

- Server-side monotonic IDs (2 and above) for observed generated NPCs in supported interior cells. IDs are distinct from native publisher-local RefNums; up to 2048 retained records.
- Store last observed base, cell, position, rotation and supported statistics in MTW v14. Existing static NPC archive and server-owned item drops remain separate.
- Update the same record during a supported same-session interior move. Complete omission marks absence; partial omission does not imply deletion. Records are not erased or reused.
- Disconnect or unavailable-world transition discards live bindings. Reload restores records, not transport GUIDs. New registration is conservatively blocked for a base that has unbound or differently owned records; it never guesses which individual actor is represented.
- Mark native NPC and item/activator replicas before placement, skip local script/OnActive startup in the replica insertion path, validate exact target cell and remove misplaced transient NPC copies. This is not a complete sandbox for arbitrary global mod scripts.
- Disk round trip, absence/partial snapshot, owner release, restart identity quarantine and v13/v14 compatibility regressions.

## Important boundaries

This is a persistence and identity foundation, not full dynamic NPC restoration. Disk IDs are not yet sent to clients or saved as client-native bindings. Archived generated actors are never automatically spawned on restart; identity reconciliation must be implemented first. Existing live snapshot and replica behavior is retained. The registry does not prevent every live-world duplicate or guarantee arbitrary generated actor identity after save loads. Generated exterior actors, dynamic record definitions, inventory/equipment of generated actors and general scripted entities are not persisted by this change. Server-owned ground drops continue using the existing durable transaction path. Protocol 61 is unchanged; old servers cannot read MTW v14. Keep a v13 backup and use matching builds. No new build or release requested.

## Validation

Run transport tests, world storage self-test, Windows package and graphical example-suite validation. Then test real two-player interior transitions, same-base actors, disconnect/rejoin and restart with mods. Verify replicas do not start native/local Lua scripts and that persistent drops and static NPC recovery remain unchanged.
