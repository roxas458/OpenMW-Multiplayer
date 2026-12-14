# OpenMW Multiplayer 1.0.0 RC4.8.5 — Persistent Native Saves & Dynamic NPC Inventory

Development candidate. RC4.8.4 Windows validation passed (run 49328298194). No automatic build requested for RC4.8.5.

## Implemented
- Native ESM3 save format 38 adds optional MNID/MNWS metadata for generated native actors, containing the server-confirmed permanent ID and storage world namespace. Existing native NPC and creature state continues to use OpenMW's inventory, creature stats and AI serialization. Old format 37 remains readable; old clients may not read format 38.
- Identity metadata is only a saved hint. It cannot grant a lease or adopt an archive record on reload. Copies do not inherit identity metadata or authority. Experimental managed replicas remain excluded from native save records.
- Protocol 64 includes the server storage namespace in accepted dynamic binding acknowledgements. Native identity updates require an accepted local publisher snapshot and exact native reference/base binding.
- MTW v16 adds a bounded separate dynamic inventory archive, keyed by permanent ID; old v15 archives are readable. Static inventory/loot records are unchanged. Generated inventory observations require a fresh current-cell lease, confirmed binding, matching actor and matching archive record.
- On a changed binding, retained inventory must be reconciled before replacing its checkpoint. The experimental managed actor may remove excess supported stacks and adjust equipment; no automatic missing-item grants. The target follows the permanent identity across observed cell changes, not local RefNums. Native preflight, exact observation and rollback checks are reused.
- Regression assertions cover world namespace, separate inventory codec, archive round trip, orphan rejection, downgrade rejection and no-grant restoration.

## Not yet implemented
- Reclaiming a saved hint on reconnect; saving transient adopted replicas into native saves; synchronizing arbitrary AI package state across clients; seamless cross-client or cross-cell migration without rebuilding the replica.
- Full missing-item restoration and transaction-ledger-backed dynamic loot. Unsupported item/script states are skipped. The experimental AI is not gated on inventory reconciliation and is not certified for gameplay. Lua scripts remain subject to the existing conservative exclusions.
- Tamriel Rebuilt compatibility has not been tested. First verify vanilla behavior, then test matching mod manifests, save/load, reconnection, cell changes and supported equipment on disposable saves.

## Validation
No build or automated regression run was requested. Source tests are added but not executed; native format 38 and protocol 64 require explicit validation before use. Back up the v15 archive and existing saves; use matching binaries.
