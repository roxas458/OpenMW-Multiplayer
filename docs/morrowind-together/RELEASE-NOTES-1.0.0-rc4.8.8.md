# OpenMW Multiplayer 1.0.0 RC4.8.8 — Advanced AI Synchronization & Persistent Actor Migration

Development candidate. Source changes only; no automatic build or test run requested.

## Implemented
- Portable Follow and Escort packages extend the existing Wander/Travel sequence codec. Target identity is a permanent generated NPC ID and matching base, never a remote native RefNum. Native restoration resolves a unique, living, confirmed local actor in the same loaded cell. Commanded Follow, player targets, static targets and unresolved targets are not supported.
- Server checks target archive identity, presence and current publisher binding before accepting a targeted AI observation or granting adoption of an actor with a matching targeted checkpoint. Recovery still reconstructs a frozen experimental replica, not a seamless live migration.
- Accepted same-worldspace exterior movement updates the saved AI checkpoint cell without replacing its packages. Cross-coordinate-space movement invalidates old coordinate-dependent checkpoints pending a fresh observation. Targeted restoration still requires the target to be present in the new cell.
- Dynamic inventory recovery now tracks an outstanding offer per permanent ID and authenticated owner. A resulting observation can acknowledge the exact visit/offer sequence only when its inventory and equipment equal the offered target. Pending state is cleared on visit changes, loss of binding or disconnection. No missing-item grants or player/NPC exchange were enabled; the pending journal is session-only.
- MTW v18 adds targeted AI records and retains the v17 Wander/Travel wire layout on disk. Protocol 67 changes live inventory observations. Save format 38 unchanged.
- Regression assertions cover targeted archive round trip, missing/self/wrong-base targets, old format reading, exterior migration, and mismatched inventory commit evidence.

## Limitations
- Only same-cell, already bound generated NPC targets are supported. Dependencies without an available target, including cyclic adoption dependencies, can delay recovery. Native Follow/Escort behavior has not been tested.
- Actual seamless live actor migration, cross-cell target resolution, native saves of transient replicas, durable inventory receipts and item exchange remain pending.
- Arbitrary Lua/MWScript-owned generated actors are still excluded; no new Lua runtime compatibility is claimed.

## Manual validation plan (not executed)
1. Use matching content manifests and disposable copies of v17 archives and format 38 saves. First verify vanilla Wander and Travel recovery.
2. With two eligible generated actors, verify Follow and Escort after reconnect, target death/unload, duplicate base IDs and missing target. Check that authority is not granted to a candidate whose targeted checkpoint cannot be resolved.
3. Move actors across adjacent exteriors of the same worldspace, then across an interior boundary. Check retained IDs, AI checkpoint cell and inventory; ensure incompatible coordinate checkpoints are not replayed.
4. Exercise inventory recovery with delayed, repeated and wrong-visit offers and exact post-recovery evidence. Confirm no items are granted or duplicated.
5. For Lua and Tamriel Rebuilt, use identical plugin/load order and script configuration on both clients. Repeat the above in modded cells, including scripted/unsupported actors; verify they remain excluded rather than being duplicated. Capture logs, permanent IDs and archive backups.

RC4.8.4 remains the last verified Windows validation. RC4.8.5–RC4.8.8 have not been built. Added tests have not run.
