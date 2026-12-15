# RC4.19.0 — Advanced Party HUD & Cooperative Gameplay Integration

Source candidate, unbuilt. Protocol 74 and MTW v22 unchanged.

- Native HUD uses up to seven reusable rows, standard red/blue/green energy bar skins, offline and pending-presence states. Values are last-known statistics, not authoritative predictions; asterisk marks these values. Small screens limit visible rows. Display follows normal HUD visibility and is suppressed in GUI modes.
- Distance in engine units requires compatible interior/worldspace and finite coordinates. Local map and minimap display green markers for confirmed party members only, inside the active map grid and respecting fog of war. Markers do not create or alter saved map notes.
- Display active dialogue status for fresh party observations. No remote conversation activation, dialogue-script replay or reward execution.
- F6 Settings → HUD options independently toggles panel, map markers, distance and successful journal notices. Preferences are stored in mt-party-hud.txt.
- Refresh every 250 ms with reusable widgets, no additional network packets. Clear rows when disconnected, outside confirmed membership or loading. Regression fixtures cover clamping, invalid statistics, same/different spaces and finite distances.

Remaining: real compilation and multiplayer/GUI testing, nameplates above 3D models, global world-map markers, actual performance measurements, richer dialogue participation, precise statistics freshness. The existing transport is unencrypted. No automatic build or test run.
