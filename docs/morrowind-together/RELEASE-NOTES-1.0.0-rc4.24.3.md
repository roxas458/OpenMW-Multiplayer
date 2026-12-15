# OpenMW Multiplayer 1.0.0 RC4.24.3 — Advanced Container & Cell Authority Stability

Source candidate. Manual-only Windows build and original game validation pending.

- Expire object leases when their owner no longer has the cell in scope or has stale presence. Remote authority requires a fresh object snapshot and current player/cell scope, not merely a timestamp.
- The first lease after restoring a persisted cell requires exact restart proof and the live item/lock fence. Once accepted, subsequent handoffs use the live fence; a rejected proof does not clear recovery status. Restarting the server reinstates the proof requirement.
- On cell transitions, schedule object publication and binding immediately after the player snapshot is sent. Keep the existing authority and replay checks.
- Guest container inspection reconciles an identity-matched canonical snapshot on demand and permits inspection only when the local inventory matches. No changes to server-side transaction authorization or receipt handling.
- Factor matching live/archive container and ground-stack identity and quantities into shared helpers. Refuse native fallback for a supported static ground stack with invalid captured state.
- Add MT_OBJECT_RECOVERY_CONFIRMED and MT_OBJECT_CELL_TRANSITION logs, retaining MT_CONTAINER_INSPECT_WAIT and authority conflict diagnostics.
- Regression assertions cover exact first recovery, safe later partial handoff, rejection of stale quantities, missing checkpoint, cross-cell container mismatch, and picked-up ground tombstones.
- Protocol 77, MTW v24, OpenMW 0.51.0. Retain RC4.24.1 startup recovery and RC4.24.2 package fix. No automated build or release publication.

Follow the RC4.24.2 two-PC acceptance checklist. In particular open the same ordinary barrel/chest with both clients, save after a confirmed transfer, move the current authority owner out of scope, verify the remaining player's access, restart the server and verify the same item counts. Collect both client logs and server log if the original barrel issue persists. No claim of retail reproduction or resolution until tested.
