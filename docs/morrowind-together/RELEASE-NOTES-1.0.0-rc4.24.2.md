# OpenMW Multiplayer 1.0.0 RC4.24.2 — Real Cooperative Gameplay Validation

Source candidate. Build and retail two-PC tests pending. Windows workflow is manual-only during stabilization.

## Changes
- RC4.24.1 compiled but failed package version verification: the executable reported RC4.24.1, the regex expected RC4.24.0. Derive executable checks, archive name, release notes and metadata from Version.hpp; keep exact protocol checks.
- Reconcile committed container payloads on both orders of live snapshot and cell progress receipt. Do not synthesize missing live references, remove lease checks or bypass receipt validation.
- Prioritize publication of the player's current cell over surrounding exterior cells.
- Log MT_CONTAINER_INSPECT_WAIT with local and remote authority, archive, canonical payload and eligibility indicators. The reported two-client barrel failure is not yet reproduced and may have an additional cause.
- Extend the existing transfer regression with late snapshot reconciliation, idempotency, missing live reference and wrong identity.
- Retain the RC4.24.1 fresh profile and archive changes. Protocol 77, MTW v24. No release publication.

## Two-PC retail acceptance checklist
Use matching original Morrowind content and matching client/server builds on a private LAN; back up existing saves and world. Use a new isolated world/profile for the first pass. Do not mix builds.
1. Both players create characters and enter a location. Record successful admission and world synchronization from both logs.
2. Save both characters. Open the same ordinary barrel/chest on both clients. Take one item, wait for the receipt and save; verify the other sees the updated count. Repeat in reverse. Test empty and locked containers separately.
3. Invite and accept via F6; enable HUD. Verify names, health/magicka/fatigue and membership on both clients. Reconnect each player and restart the server; verify persisted identities and membership.
4. Have one player move to a neighboring cell while the other stays. Verify cell authority handoff and object counts without duplication. Return, then repeat with host and guest reversed.
5. Check native save/load and reconnect with the saved character. Preserve journal if a transfer remains unresolved; test exact recovery separately.
6. Observe NPC movement and companion follow across a door and exterior transition; test summon expiration and confirm no duplicate actors. Do not claim full companion persistence from snapshots alone.
7. Test a simple shared quest stage, dialogue observation and reward behavior, including reconnect/restart; confirm no replayed rewards. Keep branching quests and scripted mod behavior separate.
8. If an issue occurs, retain client/server logs, location, object name and exact action. In particular record MT_CONTAINER_INSPECT_WAIT and MT_OBJECT_AUTHORITY_* / MT_OBJECT_SNAPSHOT_ACCEPTED. Never delete an unresolved journal to force reconnection.

Mark each step passed only after actual execution. Automated fixture tests do not establish original campaign compatibility.
