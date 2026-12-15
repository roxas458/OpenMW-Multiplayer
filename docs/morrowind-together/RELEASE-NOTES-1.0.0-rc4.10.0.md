# OpenMW Multiplayer 1.0.0 RC4.10.0 — Advanced Cooperative Gameplay & Native Player Integration

Source candidate. RC4.9.4 remains the last automatically validated Windows package. No automatic build requested.

## Implemented
- Player publication scheduling now prioritizes cell changes, bounds retries after a failed send, and skips dependent inventory/dialogue/world/quest/NPC/object publication until the ordered player snapshot is queued successfully. This is not a server acknowledgement.
- Exact idle snapshot suppression and 500 ms heartbeat remain; failed sends no longer repeatedly trigger an immediate cell-change publication every render frame.
- On resumed player presence after expiration, discard old NPC and object snapshots and queued interaction requests; require new journal and dialogue evidence rather than treating a position update as a renewal. Unavailable cells invalidate dialogue and journal freshness.
- Smooth presentation-only body/head/leg angles while keeping current authoritative motion group, speed, combat and grounded state. Use fresh animation initialization when a detached native appearance is rebuilt, including equipment fallback.
- The opt-in native actor fixture removes invalid/out-of-cell snapshots and re-resolves the native reference after movement before rotation. Normal live player avatars are still detached native-animation render replicas, not fully integrated gameplay actors.
- Quest follow explicitly requires fresh remote presence in addition to the existing journal/authority validation; no automatic quest completion or replay of arbitrary scripts.
- Extend pose regressions for publication scheduling and angle smoothing. Preserve protocol 71, world archive v20 and save format 38.

## Remaining
Full Windows compile/test, retail two-client tests (indoor/exterior transitions, equipment, reconnect, quests and modded NPC), production native actor lifecycle and AI/combat targeting, full item exchange, general script/quest side effects, and end-to-end NPC authority migration. No claim of retail parity or confirmed runtime fixes. Manual validation only when requested.
