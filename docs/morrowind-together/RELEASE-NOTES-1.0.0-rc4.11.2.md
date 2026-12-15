# RC4.11.2 — Performance Optimization & Memory Stability

Source candidate. No automatic build. RC4.9.4 remains the last validated Windows package.

- Replace repeated nested archived/live NPC base matching with one normalized set of live generated bases per correction pass. Preserve the existing conservative base-ID exclusion semantics.
- Shared drop lifecycle avoids redundant reference resolution during prune, validates cheap native identity before decoding item variants, and builds the orphan-detection identity index only once per pass, adding newly spawned references to it.
- Explicitly destroy remote native animations before detaching scene nodes; register the avatar entry before attaching the scene node and roll back if attachment fails.
- Object cache freshness now requires the publisher's valid current cell scope and fresh presence, matching NPC lease checks; expired publisher objects are pruned. Persistent world archives, transfer receipts and pending recovery evidence are not evicted.
- Manual quest stage/completion commands wait for world readiness and pending inventory transfer, consistent with automatic follow guards.
- No protocol/save/archive change (71/38/20), no trading components, no new gameplay features.

## Quest synchronization audit
- ClientSession publishes native journal snapshots and receives peer journals and server authority. Engine captures journal once per second; journal records, quest stage, finished flags, topic and reward evidence can be observed.
- NativeQuestFollow is explicitly opt-in per quest and loaded character/session (/mt questfollow). Only an exact next compatible journal entry is applied; matching history, fresh owner, server authority and complete reward evidence are required. No automatic finishing.
- NativeQuestStage refuses ambiguous INFOs, result scripts and conditional selections. /mt queststages, /mt questcompletions, /mt questapply and /mt questfinish support restricted manual transitions.
- Reward observations are diagnostic only. Local scripts, arbitrary quest side effects, reward delivery, dialogue result scripts and every quest path are not automatically synchronized. Original dialogue topics/choices can be observed; no replay of another player's dialogue. Each character has its own native save.
- Real two-client quest validation still needed. Suggested matrix: simple journal quest, branched quest, scripted reward, kill objective, item objective, dialogue choice, save/reconnect, and a mod-added quest with identical load order.

No full compilation, memory profiling, leak sanitizer or benchmark executed. These changes reduce identified repeated work but no FPS/RAM improvement is measured. Existing native recovery and AI limitations remain.
