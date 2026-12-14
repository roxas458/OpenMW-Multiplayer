# OpenMW Multiplayer 1.0.0 RC4.8.6 — Native NPC Rebinding & Seamless Authority Migration

Development candidate. Source changes only; no automatic build or test run requested.

## Implemented
- Native generated actor save metadata is included with its actual outgoing NPC snapshot using a bounded, directional envelope. The server validates the world namespace, exact reference and archive identity, cell, base, position and statistics before rebinding an unowned record. The saved ID is not a credential and never overrides a current binding.
- Duplicate save identities in a cell are omitted rather than assigned arbitrarily. Rejected saved claims are not forwarded as live generated actors on storage-backed servers; static observations remain available, with an incomplete roster. A conflicting ID is not silently written over in a native save.
- Ordinary native bindings survive observed movement between cells for the same owner. Stranded bindings expire after a grace period and loss of a usable lease, or an absent record. A subsequent client with matching native checkpoint evidence may reclaim the released identity without creating a new archive ID. This is not a seamless live handoff.
- Dynamic inventory observations carry a current-visit ID and monotonic session sequence. Server-side watermarks reject stale or repeated observations; existing ownership checks, inventory reconciliation and no-grant rules remain. Disk records stay MTW v16.
- Added regression assertions for packet round trips, incorrect world and position, duplicate claims, competing owners, movement, release and rebind, stale inventory messages and existing archive compatibility.

## Still pending
- Transfer of complete AI packages and script state between clients, seamless migration of the actual native replica, and fully durable native saves of experimental managed replicas.
- Dynamic loot/player inventory transactions and durable transfer receipts; no automatic missing-item grants. The new inventory sequence fence is not a transaction ledger.
- Scripted and unsupported generated actors remain excluded. Tamriel Rebuilt and Lua runtime compatibility are unverified. Experimental authority restrictions remain in effect.
- Rebinding deliberately requires a close checkpoint match; divergent save positions/stats may be rejected. Ordinary local native AI is not globally frozen pending the rebind, and this feature does not authenticate ownership from save data alone beyond existing server participation and cell authority checks.

## Validation
Protocol 65, MTW v16, native save format 38. Use matching binaries and disposable backed-up saves. RC4.8.4 is the last verified Windows validation; RC4.8.5 and RC4.8.6 have not been built. Tests added in this revision were not executed.
