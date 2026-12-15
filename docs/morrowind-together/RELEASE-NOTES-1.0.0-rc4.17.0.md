# RC4.17.0 — Persistent Player Identity & Advanced Party Recovery

Source candidate, unbuilt. Protocol 74, archive format MTW v22. Matching server/client required.

- Native client profiles generate a random UUID credential per exact endpoint. Stable server IDs are separate from transport GUIDs and names. Duplicate live claims are refused. Keep mt-party-identity.txt and server world archives private: the existing transport is not encrypted and credentials are bearer secrets, not public account authentication. Use only trusted networks/servers. A profile identity is not a unique character identity.
- Persistent servers save party member IDs, leader, credential directory and quest archives. Recovery rebinds stable IDs to live GUIDs; no old live sessions are restored. v21 archives have no credentials or rosters and cannot be automatically reclaimed. Session-only servers cannot recover after restart. Offline leaders remain offline when no other member is online; an online member can inherit leadership on disconnect.
- Menu F6 lists offline members; leader can remove online/offline members. Invitation expiry is two minutes. Invitations are not persisted. Server validates membership, leadership and current credential binding.
- Explicit menu setting saves local Off/Progress preference; permission to complete automatically still requires fresh consent after character/session change.
- English/Russian native modal text extended. Full graphical MyGUI tab layout remains future work.
- Regression fixtures cover duplicate keys, same-name players, reconnect with new GUID, isolated membership, archive round-trip, offline leadership and removal, request/state codec. Not executed.

Back up world and profile before upgrade. Limits remain 64 archived parties and 512 identity records; no administrative pruning, credential revocation, secure public-account system or character-specific identity yet. Automatic builds not requested or started.
