# RC4.23.0 — Advanced Cooperative Journal & Native Dialogue Integration

Source candidate, unbuilt. Protocol 76 and MTW v24 unchanged. Use matching RC4.23.0 binaries.

- F6 → Quests → Member journals shows current bounded quest snapshots and known dialogue topic IDs of fresh online party members. Missing local topics are indicated only with an available complete local snapshot. No automatic topic grants.
- Conversations view shows the active NPC record ID, cell, observed topic, choice count and last selected choice ID. This is observation of native conversations, not replicated dialogue text or remote control. Localized notifications also observe topic and choice changes, with existing rate limit.
- Quest details compares complete exact journal paths (not started, behind, matched, ahead, divergent, unknown), shows blocked authority and allows local opt-in/exclusion per quest. No new quest coordinates, markers, skipped stages or reward grants. Fresh profiles default to Off; existing saved preferences are retained.
- Native automatic following is suspended during local or fresh same-party active conversations. Server party authority conservatively persists incomplete reward evidence from any exact-path reporter and blocks automatic replay after owner handoff/restart. Global legacy authority keeps its prior behavior. This is not a guarantee against all duplicate rewards from ordinary vanilla scripts.
- Regression fixtures cover path comparisons, topic observations, party-scoped dialogue fencing, incomplete reward evidence and restoration.

Limitations: no synchronized dialogue text, remote choices, script-result execution or automatic quest item/reward distribution. Journal limits remain 80 quests/topics and 64 history records; incomplete history remains observation-only. No automatic builds or tests executed; last validated Windows baseline RC4.11.2. Native UI, original quest scripts, two-client runtime and accumulated source changes require validation.
