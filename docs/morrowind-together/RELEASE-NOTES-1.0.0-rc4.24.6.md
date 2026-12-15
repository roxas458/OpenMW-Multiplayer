# OpenMW Multiplayer 1.0.0 RC4.24.6 — Advanced Party Dialogue & Shared Quest Experience

Source candidate. Windows compilation and original-game testing pending. Manual build only.

- Record up to 32 received NPC replies from current online party members in local memory. Ignore repeated heartbeats, retain replies after conversation close, reset on connection or party roster change. F6 → Quests → Dialogue history, older/newer reply, scroll through wrapped lines. This is a history of received snapshots, not a guaranteed transcript of every rapid native callback. Each response remains bounded to 2048 UTF-8 bytes.
- Keep the live upper-right preview noninteractive and limit the displayed excerpt; longer received text is readable in history. Separate dialogue panel size (75–150%) and opacity (25–100%), toggle dialogue and quest goals at F6 → Settings → HUD options → Appearance → Dialogue panel. Old preference files retain defaults for new options.
- When no conversation occupies the right panel, show up to three party members' latest observed unfinished journal entries. Member journals also show the latest observed stage. These are not explicitly selected objectives or inferred map positions.
- Queue and coalesce changed authoritative quest stages while the GUI is open or notifications are rate limited, drop obsolete/conflicted stages, and reset on session or game change. No automatic quest grants, reward replay or script execution.
- Permit new preview text from an already acknowledged actor while an older heartbeat is awaiting acknowledgment. Preserve existing dialogue lease and exact acknowledgement checks.
- Added regression assertions for history bounds, deduplication, close/reopen, nonmember exclusion, UTF-8 wrapping, and unfinished quest evidence. Not executed.
- Protocol 78, MTW v24. No automated build.

Acceptance: matching clients, same party, rapid topics and branching answers, long Cyrillic reply, close and inspect history, reconnect and leave party, verify redaction for nonmembers, restore UI preferences, simultaneous quest changes while in menus, confirm no duplicated rewards. Test original Morrowind and expansions separately.
