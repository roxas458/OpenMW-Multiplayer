# RC4.16.0 — Persistent Party System & Native Cooperative UI

Source candidate. No automatic build; last verified baseline RC4.11.2. Protocol 73, matching binaries required.

- World archive v21 persists independent party quest paths and reward observations for configured persistent servers (up to 64 archived party IDs; up to 128 quests per ID, within existing archive byte limits). Existing verified save/backup/checksum path is reused. Older supported archives load with empty party archives. IDs are not reused after restart.
- Do not persist transport GUIDs as authenticated account identities. After restart archives are retained but no live membership or ownership is restored. Automatic rejoin and authenticated archive reclamation are not implemented. A surviving group may invite a returning player again. Leader disconnect promotes a remaining member; explicit leader leave still disbands the party.
- Leader-only leadership transfer to an existing member; outstanding invitations are invalidated on handoff. F6 pages offer transfer and display localized invitation notifications. Stale menu selections are checked against leader/invitation/session/character.
- A rebindable cooperative-menu action is appended to the existing native input map (default F6 if free); existing input IDs remain unchanged. Bindings use OpenMW's existing input persistence. English/Russian native modal page labels follow preferred locales. This is not a new graphical tab layout.
- Regression fixtures: invalid transfers, disconnect handoff, archive round-trip, wrong world identity, checksum corruption and no restoration of live identities. Compilation and test execution pending.

Remaining: authenticated persistent player identity and reconnect, archive recovery/admin pruning, true MyGUI tabs, individual saved preferences, localization/font testing, server/client transport validation. Back up the world before upgrading; do not use v21 archives with older builds.
