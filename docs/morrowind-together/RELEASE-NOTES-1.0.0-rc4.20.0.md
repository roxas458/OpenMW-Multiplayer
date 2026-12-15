# RC4.20.0 — Advanced Party Nameplates & World Map Integration

Source candidate, unbuilt. Protocol 74 and MTW v22 unchanged. Use matching RC4.20.0 binaries.

- Party-only screen-space nameplates with optional last-known health bar above actual interpolated native remote avatars. Bound-derived height, maximum 2500 engine units, clip-space rejection and a rendering ray visibility check ignoring actors. Reuse up to seven widgets; refresh every 100 ms. Occlusion and alignment require gameplay verification.
- Green global-map markers for fresh exterior party positions in the default ESM3 worldspace. Bounds checks and zoom updates; no modifications to persistent map notes or explored terrain. Local map and minimap keep their fog-of-war checks. No global marker for interiors.
- Cardinal direction in the HUD when players share a coordinate space. F6 HUD Appearance offers nameplates, direction, row dimensions (75/100/125%) and opacity (25/50/75/100%); existing four-field preferences remain readable. Size changes affect row geometry, not the global UI font.
- Fresh same-party dialogue opening observations can trigger localized, rate-limited notifications. Existing journal notice toggle applies; no remote script execution or dialogue participation.
- Regression fixtures for clip-space points, invalid projection, compass directions and global-map eligibility. No new network messages. No actual tests or compilation run.

Not implemented: shared map-note editing and authoritative shared waypoints, dialogue voting/participation, controller/layout validation and bandwidth/FPS measurements. No automatic builds started. Last verified Windows baseline RC4.11.2.
