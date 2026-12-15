# RC4.21.0 — Shared Party Waypoints & Cooperative Navigation

Source candidate, unbuilt. Protocol 75, MTW v23. Matching client/server binaries required.

- Server-authoritative books hold up to eight numbered points per party. Leader can create at their server-observed position, move to current position, delete and select an active goal. Requests include party ID and expected revision; stale revisions and cross-party edits are rejected. IDs are not reused inside a book. Successful mutation is broadcast via existing reliable party state; failed disk save rolls back mutation. Disband removes the live book. Configured persistent servers restore books with rosters; v22 archives load without waypoints.
- F6 → World → Waypoints exposes numbered points and leader actions. Green markers remain players; gold marks the shared goal; purple marks other party points. Local map obeys existing fog checks, global map supports default exterior worldspace. Active goal shows distance and compass direction in compatible coordinate space. Goal uses one HUD row; remaining rows fit the existing screen capacity. Waypoint changes emit a localized notification when enabled.
- Regression fixtures cover creation, move, deletion, stale revision, ID reuse prevention, isolated parties, codec and archived recovery. No compilation or tests executed.
- Not implemented: free-text names/notes, placing points by clicking the map, importing private markers, actual cooperative dialogue participation or expanded quest-stage notifications. Existing dialogue and quest notifications remain; new notification concerns waypoints. No performance measurements. Existing unencrypted transport remains for trusted servers only.

Back up the server archive before updating. No automatic builds started; last verified baseline RC4.11.2.
