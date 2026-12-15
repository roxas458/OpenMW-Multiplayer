# OpenMW Multiplayer 1.0.0 RC4.24.5 — Advanced NPC, Companion & Quest Stability / Party Dialogue Preview

Source candidate. Windows compilation and retail tests pending; manual build only.

- Capture the local native dialogue callback's latest actual response and selected topic or choice label, with NPC display name. Bounded UTF-8 fields: 128/256/2048 bytes. No script execution on spectators.
- Show a noninteractive top-right HUD preview while a party member's dialogue remains active and fresh. Up to two simultaneous conversations; latest response only, not a scrollable transcript. Long text may be clipped at small resolutions. Toggle in F6 → Settings → HUD options → Appearance.
- Server sends actual text only to sender and currently bound party members; other players receive the existing lease metadata without text. Initial replay strips text; membership changes clear client previews. No persistent transcript.
- Extend dialogue packet validation and roundtrip tests, including Cyrillic and bounded lengths. Protocol changes to 78: all peers and server must upgrade together. MTW v24 unchanged.
- Static NPC restart recovery refuses a native roster containing a live companion or summon in a matching static slot. Do not treat currently following actors as ordinary archived static NPCs.
- Existing dialogue lease, quest authority and reward protections remain unchanged. No new autonomous NPC travel, companion persistence guarantees or confirmed expansion compatibility.
- Audit targets: Tribunal and Bloodmoon original resources, scripted greetings, companion-specific windows (including Bloodmoon), escorts, transitions across doors and neighboring exterior cells, shared quest branches and reward evidence. No original-game runtime or expansion tests executed.

## Acceptance
Two matching clients join one party, open NPC dialogue, select a topic and a branching answer; observer sees current choice and NPC text without running scripts. Verify close, leave/kick, disconnect, distinct party, and UTF-8 rendering. Test both roles, simultaneous conversations, reconnect, NPC companion following, and single quest reward issuance after restart. Review original RC4.24.2 checklist and preserve recovery journals. Builds remain manual-only.
