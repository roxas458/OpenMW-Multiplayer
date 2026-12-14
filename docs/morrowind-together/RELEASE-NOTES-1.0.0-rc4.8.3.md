# OpenMW Multiplayer 1.0.0 RC4.8.3 — Persistent NPC Authority & Exterior World Integration

Development candidate: exterior integration and server-confirmed identity foundation. Build and runtime validation pending.

## Implemented
- Eligible generated NPCs and creatures can be captured in loaded exterior cells as well as interiors. Network validation checks coordinates against the actual exterior grid, including negative positions.
- Permanent server records track a publisher's exact local reference across cells in the same session. Conflicting publishers cannot adopt an existing archive identity by matching a base ID.
- The server sends a separate, bounded binding acknowledgement with the permanent ID for each eligible observed local reference. Client lookup requires a matching accepted snapshot and a fresh local cell authority lease. Acknowledgements cannot confer authority or change an existing record.
- Server recovery rosters and native transient replicas now support the player's current exterior cell. Other loaded exterior cells can publish observations but do not yet create remote generated replicas until visited.
- Reconnect recovery works in a storage-backed world even without a server restart. Recovered entities still defer to native/live actors and remain excluded from ordinary local publication and native saves.
- MTW v15 accepts previous supported archives including v14. A v14 archive containing exterior generated records is rejected. Protocol 62 is required because older clients reject generated exterior snapshots.
- Added storage and wire regression assertions covering negative grid coordinates, same-session movement, binding acknowledgements, stale sequences, duplicate IDs and archive migration.

## Not yet implemented
- Authoritative promotion of a restored replica into an autonomous actor; durable native save bindings and reconnect identity adoption; generated NPC inventory/equipment restoration; full cross-client authority transfer; cross-cell remote replica migration without reconstruction.
- Arbitrary scripted entities remain excluded. Tamriel Rebuilt compatibility is not verified. Do not mix protocol 61 and 62 clients or overwrite the only copy of a v14 archive.
- These source changes have not been verified by compilation or gameplay at the time of this note.

## Validation
Run Windows client/server CI, transport and world storage self-tests, then test two clients in a clean fixture. Test exterior coordinates on both sides of zero, cell transitions, reconnect, restart, duplicate avoidance and existing NPC inventory messages. Repeat in a modded exterior using matching load orders and a backed-up save. No public binary release is authorized.
