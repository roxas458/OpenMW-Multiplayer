# 1.0.0 RC4.12.0 — Full Cooperative Quest & World Synchronization (development milestone)

Baseline: RC4.11.2 Windows validation run 49473670840 succeeded. This candidate extends journal synchronization; the title is a development goal, not a claim of full campaign support.

- /mt questfollowfinish <id> explicitly opts one quest into simple final journal entry following; /mt questfollow <id> keeps start/advance-only behavior. Consent is character/session-local; unfollow and failures clear it.
- Native INFO validation still rejects ambiguous stages, result scripts, selects and inappropriate quest status; histories must be complete, matching prefixes and exactly one stage apart. No direct reward, item or remote script execution. Native journal notifications may still trigger installed mod handlers.
- Persisted reward evidence now protects completed as well as unfinished stages across ownership handoff. Conflicting recorded evidence freezes authority. Manual commands require a confirmed local journal and the same reward-evidence guards.
- Added transport regression cases for completion consent, duplicate or incomplete histories, reward observations, persisted final-stage reward and conflicting replacement evidence.
- Protocol 71 and world archive format remain unchanged; use matching RC4.12.0 binaries.

## Remaining work / validation
Dialogue remains native and exclusively granted; remote choices are observational, not executed. Quest item transfer, reward entitlement, arbitrary MWScript/Lua and story-world mutations are not automatically synchronized by this change. Existing shared globals, event counters and object checkpoints do not imply arbitrary quest script compatibility. Reward observations are not proof of reward absence or entitlement. No full campaign compatibility claim. Windows build and real two-player tests pending: simple start/advance/finish, divergence, disconnect, save/reload, dialogue results, quest-item ownership, vanilla expansions and modded quests. Back up saves before testing.
