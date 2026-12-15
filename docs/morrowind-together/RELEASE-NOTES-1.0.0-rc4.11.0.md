# OpenMW Multiplayer 1.0.0 RC4.11.0 — Vanilla Gameplay Parity & Cooperative Stability

Source candidate. RC4.9.4 remains the last validated Windows package. No automatic build requested.

## Removal of experimental player-to-player trading
The RC4.10.2–RC4.10.4 prototype is archived at branch archive/experimental-player-trade-rc4.10.4. Restore the seven trading-modified network, console and test-registration files to their exact RC4.10.1 contents. Remove the player trade packet, planner, agreement-journal code, two dedicated tests and three superseded development notes from main. The independent RC4.10.2 equipment-motion reset remains. No Git history rewrite, no modification of existing native inventory UI, no deletion of user saves or server files. Old .trade-agreements directories, if any, are inert diagnostic data and can be retained; never remove native transfer journals or world archives.

## Targeted cooperative fixes
- Refuse a vanilla pickup fallback for a registered shared drop whose native reference or stack representation is invalid; keep original behavior for unsupported nonshared items.
- Recheck that the local player remains in the same cell before a shared container mutation.
- Refuse linked/nonregular transfer journals rather than treating a dangling symlink as a clean profile. Add an optional symlink regression where the OS supports it.
- Defer opt-in quest-follow mutations while a native container/ground transfer is pending.
- Preserve existing NPC/AI, equipment, quest, native save and mod-compatibility systems. No new NPC authority or mod support is claimed. Protocol 71, save v38, MTW v20 unchanged; removed optional trade packet was the last enum entry, so prior IDs stay unchanged.

## Validation
Source cleanup only; full Windows compilation, original OpenMW regressions, two-client retail gameplay and real v37 save import remain pending. No new automatic build.
