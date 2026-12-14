# OpenMW Multiplayer 1.0.0 RC4.8.7 — Persistent AI Packages & Dynamic NPC Transactions

Development candidate. Source changes only; no automatic build or test run requested.

## Implemented
- Portable, bounded serialization of native Wander and Travel AI package sequences, including wander origin, distance, duration, remaining duration, idle chances, repeat and travel destination. The native OpenMW state serializer is used; pathfinding is recalculated rather than transmitting internal path nodes.
- Authenticated current-cell authority observations persist the supported AI state by permanent NPC ID. Sequence and visit checks reject replayed observations. A reported unsupported sequence invalidates an older portable checkpoint rather than treating unknown as empty.
- MTW v17 adds dedicated AI checkpoint records, retaining supported older archive reading. Checkpoints must match a valid dynamic record and base ID.
- During experimental archive adoption, the server sends a matching same-cell checkpoint before the grant. The frozen replica reconstructs the native sequence before enabling publication/AI. Restoration failure removes the candidate. Existing native saved actors are not overwritten.
- Inventory recovery offers now carry the exact visit and observation sequence. The client matches them to its last sent evidence, consumes the offer once, and retains existing native preflight, rollback and no-grant rules. This strengthens the recovery transaction; it is not a full player/NPC trading ledger.
- Added regression assertions for AI codec, bounded validation, MTW v17 round trip, older archive reading, wrong-base rejection and stale inventory offers.

## Limitations
- Only target-free Wander and Travel are transferred. Follow, Escort, Activate, Combat, hidden/internal travel, script-managed actors and arbitrary Lua state remain unsupported. An unsupported or unavailable checkpoint falls back to native defaults; a skipped observation can leave an older checkpoint until invalidated.
- No seamless live replica transfer without recreation, full pathfinding runtime migration, native saving of transient replicas, durable dynamic loot receipts, or actual player/NPC item exchange. Missing item grants remain disabled.
- Tamriel Rebuilt compatibility and native AI restoration are not verified. Validate with matching plugin manifests, disposable saves and vanilla Wander/Travel fixtures first, then test modded cells.
- Protocol 66; server archive MTW v17; native save format 38 unchanged. RC4.8.4 remains the last verified Windows validation. RC4.8.5 through RC4.8.7 have not been built; added tests have not run. Keep backups before upgrading.

