# OpenMW Multiplayer 1.0.0 RC4.8.4 — Authoritative NPC Restoration & Native Save Integration

Development candidate. RC4.8.3 Windows validation passed (run 49319244170). RC4.8.4 adds an opt-in experimental authority path; full native-save integration remains pending.

## Implemented
- Server-authenticated, two-phase adoption of an exact archived dynamic NPC ID. Requests must match the current player's cell visit, a sent recovery roster, a fresh accepted cell lease, an unbound living archive record, and a new local reference. Concurrent requests for one ID cannot both reserve it.
- A grant permits only frozen candidate publication. The accepted NPC snapshot must match the archived base, cell, position and statistics before the binding can be committed. A fresh server-echoed exact ID then permits local native AI. Ordinary publisher-local identity handling is unchanged.
- The client uses short runtime-only publication/AI leases. Inactive transient actors no longer fall through to autonomous AI when their motion timer expires. Active adopted actors remain managed even when the server withdraws their archive entry. The server and client release adopted authority on cell departure, disconnect or expiry. Another client may subsequently claim the still-present record; seamless cross-cell transfer is not implemented.
- Generated replicas cannot open native dialogue or loot interfaces. Runtime grants are not copied to cloned references, and the transient marker continues excluding restored actors from native save records and script startup.
- Storage/transport regression assertions cover exclusive reservations, wrong restore position, wire round trip, commitment, expiry and re-reservation.

## Experimental activation
Use matching protocol 63 client/server, a storage-backed world, a backed-up save and a controlled fixture with supported script-free generated NPCs. To enable the native authority experiment, launch the client from a PowerShell session with:
```powershell
$env:OMWMP_EXPERIMENTAL_NPC_AUTHORITY = '1'
.\openmw-mp.exe
```
Ordinary sessions leave this variable unset. This feature has not been validated in gameplay at the time of writing; do not use a primary campaign save.

## Limitations
- Only the current cell is eligible for experimental adoption. The server retains last observed state; loss of authority is not a permanent deletion.
- No native save-ID persistence, generated inventory/equipment reconstruction, seamless live handoff, or generalized Lua/MWScript side-effect synchronization. The archive is still MTW v15, and native saves intentionally omit managed transient actors. Default equipment is not a restored inventory.
- Tamriel Rebuilt runtime compatibility is unverified. Test with matching plugin manifests, first on a vanilla fixture and then on a modded exterior. No stable release is authorized.
- Protocol 63 requires matching binaries. Keep backups. Compilation and native testing of RC4.8.4 are pending.
