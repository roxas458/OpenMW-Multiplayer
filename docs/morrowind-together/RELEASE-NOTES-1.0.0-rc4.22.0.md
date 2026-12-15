# RC4.22.0 — Advanced Shared Map Markers & Cooperative Journal

Source candidate, unbuilt. Protocol 76, MTW v24. Matching binaries required.

- Double-click the local map, type a title and optional description in the original note editor, explicitly choose Share with party. Ordinary OK remains private. Map clicks are planar, scoped to the current interior or nearby exterior cells in the same worldspace. Server verifies identity, permissions, party ID, revision and coordinates. No automatic quest-generated markers; no world-map click placement yet.
- UTF-8 title (64 bytes) and description (128 bytes), General/Meeting/Travel/Supply categories and distinct map colors. Existing numbered points remain compatible. Leader can move, remove, select, cycle categories and grant ordinary members creation rights; delegated creation does not change the leader's selected goal. No arbitrary editing of existing note text yet; separate category icons not implemented.
- Waypoint book persistence reads v23 coordinate-only records, defaults text/category and permissions, saves v24. Existing save rollback path is retained.
- HUD displays named goals, planar distance for map clicks and local notification once within 256 engine units of selected point. Party journal observations generate throttled progress/completion notices, without changing native quest execution or introducing new quest locations. Dialogue status remains observational; no shared dialogue voting or remote execution.
- Tests added for metadata, malformed text, bounds, permission and cross-party isolation, legacy codec, archive recovery. No test execution or automatic build. GUI, Cyrillic layout, networking and FPS require validation. Last verified baseline RC4.11.2. Back up the world before upgrade.
