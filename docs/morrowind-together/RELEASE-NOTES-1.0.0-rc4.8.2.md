# OpenMW Multiplayer 1.0.0 RC4.8.2 — Native Dynamic Entity Restoration & Identity Synchronization

Development candidate. Static source review only; Windows compilation and native runtime validation are pending.

## Implemented
- Server-authenticated, cell-scoped recovery rosters for present, living, unbound generated actors from a recovered MTW v14 world.
- Permanent server IDs travel in a distinct NPC snapshot extension; ordinary publisher-local RefNums remain unchanged.
- Replay acknowledgement, current cell and visit sequence checks; disconnected or reloaded clients discard previous bindings.
- A separate client-native replica registry creates supported NPC/creature records through the existing OpenMW placement API and associates each permanent ID with a locally registered reference. Repeated recovery snapshots reuse the replica rather than creating another.
- Existing native actors, fresh live observations, unsupported base records, attached scripts, absent/dead records, and over-capacity cells are conservatively excluded. Archive replicas use the existing transient, non-publishing marker and are removed on cell changes or session resets.
- Regression assertions cover recovery selection, bound/absent/dead records, overflow, and packet round-trip with the visit sequence.

## Boundaries
This is experimental in-game reconstruction of transient archive replicas, not a fully authoritative dynamic actor restoration system. Existing native actors are never adopted by base ID alone. There is no live authority adoption handshake, native save-ID persistence, inventory/equipment recovery for generated actors, scripted entity replay, or generated exterior-cell restore yet. The reconstructed copies are not a replacement for the original actor's AI, dialogue or quests. Tamriel Rebuilt compatibility has not been tested; no claim of general mod compatibility is made.

Protocol remains 61: the new recovery subtype uses the existing zero-sequence NPC extension with a discriminator outside the valid cell-kind range; legacy parsers should reject it. This compatibility has not been tested in a live mixed-version session. MTW remains v14; back up archives and character saves, and use matching client/server versions.

## Validation checklist
1. Compile Windows client/server and run world-storage self-test.
2. With two clients, observe a supported generated actor in an interior, save the server archive, restart and revisit with a clean client.
3. Verify that only one replica per archived ID appears, and that native/live actors with matching bases take precedence.
4. Verify cell exit/re-entry, reconnect, rapid A/B/A transitions and no leaked replicas in native saves.
5. Check packet rejection, existing NPC inventory extensions and ordinary NPC authority.
6. Test an eligible modded interior separately with matching plugin load orders.

No binary release has been published.
