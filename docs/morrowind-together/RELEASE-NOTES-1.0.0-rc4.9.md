# OpenMW Multiplayer 1.0.0 RC4.9 — Unified NPC Persistence & World Authority

Development candidate. Source changes only; automatic build and test execution were not requested.

## Implemented
- AI and inventory observations share one server-side authority resolver, checking authenticated participant, world visit, cell lease, permanent ID, exact native reference, actor base and combat handoff exclusion. Archive read and write use unified actor-component validation; the existing independently encoded records remain backward-readable.
- FollowPlayer can resolve a registered, unique native representation of a remote player with a fresh matching session snapshot. Render-only avatars are not native targets, and this does not create remote actors. Normal gameplay currently uses visual avatars; native remote actor support remains experimental. Player-target checkpoints remain session-only.
- Native Activate packages can be observed and archived as descriptive intent. A base-only activation intent is never executed as a recovery grant, and the server blocks adoption requiring such a package. This avoids replaying script callbacks and is not synchronized activation.
- Saved-ID collision counting includes eligible scanned actors outside the bounded published roster. Permanent-ID resolution checks current cell scope. On same-cell lease loss, revoke native AI immediately; reuse the frozen object only when a matching living archive identity is explicitly reoffered. Fresh grants must restore AI again. Cross-cell or cross-client seamless migration is not complete.
- Added pure, two-inventory exchange planning with exact expected NPC inventory, player revision, bounded canonical stacks, conservation of item quantities and protection for equipped copies. No network trading endpoint or native settlement is enabled. Confirmed recovery receipts and current inventory are flushed together immediately, with retry on storage failure.
- Added regression assertions for v20 Activate intent, v19 compatibility, mismatched actor keys and exchange planning. Existing save format 38 retained.

## Remaining limitations
- Actual native activation synchronization requires exact target identity, permission checks and idempotent native/Lua event settlement. Script-owned generated NPCs remain excluded; arbitrary Lua state migration and Tamriel Rebuilt compatibility are not verified.
- Normal remote avatars, player reconnect identity, full native actor migration across clients, dynamic loot/trade settlement and crash-atomic player/NPC inventories remain unfinished.
- Audit was limited to changed persistence, native AI, authority and transaction paths. No full compilation, runtime verification or measured network/archive performance benchmark. RC4.8.4 remains last verified Windows validation.

## Validation checklist (not executed)
1. Back up v19 archives and format 38 saves; use matching content manifests and binaries. Validate v19 upgrade, malformed identity relationships, duplicate IDs, receipts after restart, and stale lease rejection.
2. Test same-cell lease loss and reoffer with exact native object identity; test conflicting owners, missing targets and movement between exteriors. Use the existing native remote actor probe for FollowPlayer; render-only targets must not resolve.
3. Check that Activate intent round-trips but is never replayed on an archive adoption. Test Lua-equipped/scripted NPCs in vanilla and Tamriel Rebuilt with identical load orders; unsupported actors must remain excluded.
4. Test pure take/deposit plans, equipped items, stale player revisions, capacity and quantity conservation before adding authenticated network/native settlement.

Protocol 69; MTW v20 (reads v19); native save format 38. RC4.8.5 through RC4.9 have not been built. Added tests have not run.
