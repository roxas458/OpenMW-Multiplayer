# OpenMW Multiplayer 1.0.0 RC4.24.7 — Full Cooperative Stability & Pre-Build Audit

Source candidate. Manual-only build. No compilation or executed regression tests are claimed for this revision.

## Changes
- F6 → Settings → Language / Язык → Auto, Русский, English. The language override is stored as a backward-compatible optional suffix in the existing HUD preferences. Automatic selection recognizes case, region and encoding suffixes, retaining preferred locale ordering. The original game's settings and installed localization are not changed. Localize native multiplayer dialogue-gate notices as well.
- Use native hyperlink display names instead of raw topic-link markup when capturing NPC replies. Refresh dialogue history while its page is open. Avoid rebuilding an unchanged HUD caption and suppress duplicate conversation notices while the dialogue panel is enabled.
- Guest container inspection validates the matching live/archive object, mirrors only confirmed lock/trap metadata, verifies native contents and lock state before showing the window, and refuses access during a pending transfer. Reject mismatched transfer lock metadata and verify rollback of reserved container deposits. No new authorization or bypass of the existing server transaction fence.
- Added language-selection regression assertions for the preference order, explicit overrides and invalid settings.

## Targeted source review
- RC4.24.1: startup recovery, clean local profile/archive, checkpoint preservation; unresolved journals must still block the original profile. Validate launcher with the original missing-save scenario.
- RC4.24.2–4: inventory exact acknowledgement, live/archive matching, cell lease handoff, package metadata from Version.hpp. Do not clear an unresolved journal following a failed reservation/send; exact recovery remains required. Confirm real container access on both clients; the RC4.24.0 barrel problem has not been reproduced.
- RC4.24.5–6: protocol 78, UTF-8 bounded preview, membership filtering, 32-entry local history, HUD preferences, quest notices. Conversation snapshots are not a complete transcript. No change to reward authority.
- Protocol 78 and MTW v24 unchanged. Previous saves require backups and validation. No new network compression or measured traffic improvement: existing acknowledgement/heartbeat suppression retained.
- Source review covers these changed paths, not a proof of all C++/Qt/MyGUI compilation or every game path.

## Manual validation order
1. Run Windows workflow_dispatch for this revision. It checks version/protocol consistency before compilation; do not skip transport or runtime tests. Verify client/server/launcher build and package/version checks.
2. Start a new isolated local campaign and confirm recovery with the old deleted-character journal without losing evidence. Preserve old profiles.
3. Two matching clients: F6 language overrides (including reopening and relaunch), Cyrillic HUD and long reply history, leave/rejoin and disconnect.
4. Open ordinary barrels and chests; transfer simultaneously, save, change cell owner, restart server and verify item counts and quest rewards. Keep both client logs and server log.
5. Verify native campaign, Tribunal and Bloodmoon separately before any stable release.

## Build-request audit
- Require complete journal history before displaying an unfinished quest as a recent goal. Add a partial-history regression.
- Require fresh local lease grants as well as a matching live/archive snapshot before local shared-container or static pickup access. Preserve existing server authority checks.
- Exclude active static followers from restart seed observations instead of stripping their follower flag, and mark the resulting roster incomplete. Add a mixed-resident/follower test. Native saves still own follower AI.
- Display current observed reply text on the conversation page with wrapped lines; verify world replay and freshness before adding incoming replies to party history.
- Explicit RC4.24.7 Windows build requested through a dedicated request file; normal source changes remain excluded. All build and runtime gates retained. Results pending.
