# OpenMW Multiplayer 1.0.0 RC4.8.9 — Cross-Cell AI & Advanced Actor Persistence

Development candidate. Source changes only; no automatic build or test run requested.

## Implemented
- Follow/Escort target resolution now accepts an adjacent exterior cell in the same worldspace. Both the source and target need valid server-confirmed mappings and fresh cell leases under the same publisher. Native lookup uses the exact registered local RefNum from the confirmed mapping, not a base-only search. Ambiguous mappings are rejected. No cells are loaded for target resolution.
- Experimental FollowPlayer preserves a non-commanded Follow package targeting the publisher's own local player while the same connection remains active. A session GUID is never persisted as a durable identity. The server keeps player-target sequences in a separate volatile map, checks the publisher and scope, and clears them on disconnect. Other players and reconnect persistence remain unsupported.
- AI checkpoint migration also covers session-local sequences across same-worldspace exterior movement.
- MTW v19 stores the last confirmed dynamic inventory recovery receipt for each persistent actor, with a saturating revision counter and exact resulting inventory/equipment. Receipt and current inventory are stored together in the periodic world archive. Pending operations and connection tokens are not restored. This is an audit checkpoint, not a complete exchange ledger or proof of crash-safe native settlement.
- Fixed the saved-ID roster encoder to enforce the inner NPC packet size independently of its outer envelope; regression assertions updated for adjacent targets and added for volatile player targets and v19 recovery receipts.

## Remaining work and audit limitations
- Activate still performs native object activation callbacks and can invoke scripts; it is deliberately not replayed across clients without an idempotent activation mechanism and exact object identity. Follow of remote players, cross-session player identity, full native actor migration without recreation, full item trading and arbitrary Lua/MWScript state are not implemented.
- Current-cell replica lifecycle and opt-in authority restrictions remain in effect. Adjacent target resolution is not migration of the actual actor object. Live target resolution requires a current acknowledged mapping; unloaded or differently owned targets are not accepted.
- Review was source-level and focused on the changed AI, archive and roster paths. No full compile or runtime audit of RC4.8.5–RC4.8.8 has been performed.
- Tamriel Rebuilt / Lua validation: use matching manifests and disposable saves, test adjacent exterior targets, different owners, target unload/death, return to interior cells, session disconnect, same-base duplicates, receipt persistence and v18 upgrade. Scripted actors remain excluded. No compatibility certification is claimed.

Protocol 68; MTW v19 (reads v18); native save format 38 unchanged. Keep v18 archive backups. RC4.8.4 remains the last verified Windows validation; RC4.8.5–RC4.8.9 have not been built. Added tests have not run.
