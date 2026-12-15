# OpenMW Multiplayer 1.0.0 RC4.9.2 — Native Remote Players & Transaction Integration

Source-only development candidate, prepared for the next Windows validation. No build or test has been executed.

## Changes
- The opt-in native remote actor probe now accepts the same loaded exterior cell in addition to interiors. It verifies exact native object identity and removes known-dead or stale proxies. This does not enable native avatars by default or provide seamless migration across cells.
- Added a bounded, authenticated read-only exchange quote protocol. The client API submits exact expected permanent NPC inventory, confirmed local reference, visit, nonce, item/count and acknowledged player inventory revision. The server checks current authority, confirmed inventory, pending recovery, player state, distance and pure exchange planning. Responses are correlated and expire; the server rate limits requests. A quote never moves items, authorizes a transfer or changes inventory revisions. No gameplay UI or live settlement endpoint has been added.
- Native inventory recovery acknowledges an offer only after explicit successful application and matching subsequent evidence. Failure and exception paths discard the application marker.
- Replica AI authority is revoked when a script attaches after creation; the native replica is removed. Unknown AI can be published before the script exclusion in the inventory path when a previously acknowledged binding remains available. This is conservative exclusion, not arbitrary Lua state migration.
- Added protocol regression assertions for quote round trips, mismatched nonces/revisions and client-supplied success rejection.

Protocol 71. MTW v20 and native save format 38 unchanged.

## Next validation
1. Run the existing Windows x64 workflow on RC4.9.2, including compile, packaging and server/client regression checks.
2. Fix all compile failures before extending features; repeat validation.
3. Test two-client vanilla saves and opt-in native actor probes, exterior cell transitions, stale and dead targets, same-cell adoption, exact recovery outcomes and malformed quotes.
4. Test equivalent load orders with Tamriel Rebuilt on disposable saves. Full trade settlement, normal remote native avatars, seamless migration and Lua compatibility remain unverified.

RC4.8.4 remains the last verified Windows validation; RC4.8.5–RC4.9.2 have not been built. Added tests are unexecuted.
