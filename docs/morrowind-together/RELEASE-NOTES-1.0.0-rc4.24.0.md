# RC4.24.0 — Advanced Cooperative NPC & Companion Systems

Source candidate. Protocol 77, MTW v24 unchanged; matching client/server required.

- Native Follow/Escort packages are observed in existing NPC snapshots. Companion movement uses the current cell-authority, pose and native-binding pipeline, not new remote AI commands. The World tab reports fresh party-published observations.
- Temporary summons identified by exact generated RefNums in the local player's and loaded same-cell casters' summon maps are flagged in live snapshots. Supported unscripted generated actors use existing transient replicas, which are cleared on lease/cell loss or complete-roster removal. Summon duration and spell ownership remain native; no spawning from durable archives.
- Server excludes flagged summons from durable generated NPC records and save-hint bindings. If a previously bound actor is identified as temporary, its record is marked absent and its binding revoked. Static and persistent ordinary actors discard observation-only companion flags before archive writing; old v24 files remain readable. Combat handoff refuses cells with observed companion packages.
- Ordinary supported generated actors retain existing identity and AI checkpoint mechanisms. No automatic transfer of a player-follow target to a new GUID, resurrection of a timed summon, shared companion inventory/commands, or arbitrary scripted/Lua companion replication.
- New regression fixtures exercise role-bit round trips, archive exclusion, revocation and replica removal. Existing ESM3 content reference checks apply to Tribunal, Bloodmoon and compatible plugins; no specific expansion campaign or mod verified.

Limits: exact summon detection is scoped to the publisher's available caster maps; previously archived unknown summons are not retroactively identified. Full companion ownership, cross-cell following, independent guest summons, scripted companions and real two-player tests remain unfinished. Windows validation requested separately; do not describe any build as successful until CI reports success. Original quest navigation is unchanged.
