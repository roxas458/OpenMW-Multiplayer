# OpenMW Multiplayer 1.0.0 RC4.9.1 — Native Actor Authority & Stability Audit

Development candidate. Source-only stability pass; no build or test run requested.

## Changes
- Adoption requests and grants now carry a nonzero, monotonic session nonce. The server sends an explicit known/unknown AI checkpoint decision before the grant, correlated to the nonce, visit, actor ID and native reference. The client also checks the offered base identity. Unknown checkpoints are not saved to disk; a previously used frozen replica requires a fresh known sequence or is discarded. This changes live protocol to 70.
- Expired adoption entries and stale AI responses are pruned. AI messages received after a grant or outside the pending request window are rejected. Inventory observation entries whose native binding is no longer confirmed are pruned to bound retained state.
- Native AI restoration retains the prior sequence and rolls back on verification failure or exception. Native remote actor probe explicitly registers its native reference before binding it. Remote target selection rejects content-backed and script-owned proxies; server rejects known-dead player targets. The native actor probe is still validation-only.
- Enforce the nested NPC roster packet limit on decoding as well as encoding.
- Added regression assertions for nonzero adoption nonces, stale retry mismatch, explicit no-checkpoint messages, disk rejection of unknown checkpoints, and updated the existing grant round trip.

## Scope and compatibility
- Protocol 70 requires matching client and server binaries. MTW v20 and native save format 38 are unchanged. Keep backups. Audit is source-level only; there is no compile or runtime result, nor a measured memory benchmark.
- Native remote avatars in normal gameplay, cross-cell/cross-client seamless actor migration, authenticated item exchange settlement and arbitrary Lua migration remain unfinished. The RC4.9 exchange planner is not wired to live trading. Script-owned generated NPCs remain excluded; Activate replay stays disabled.

## Manual validation plan (not executed)
1. Build client and server from the same commit, run world storage and protocol regressions; verify malformed/truncated packets, stale nonces and unknown AI decisions.
2. With two clients, test same-cell lease expiry, retry with a new nonce, disconnect/reconnect, remote actor probe registration, death/unload, and reoffer with or without a checkpoint. Verify no duplicate native actor or stale AI resumption.
3. On disposable vanilla saves, test NPC inventory recovery with delayed offers, owner changes and repeated observations; verify quantities and equipment. Do not enable actual trading until settlement is implemented and validated.
4. Back up v20 archives and format 38 saves; test save/load and rollback. Repeat on matching Tamriel Rebuilt load orders in exterior/interior cells, including scripted actors. Verify unsupported actors remain excluded without duplicating events.
5. Measure memory/packet counts during repeated visits and long sessions before claiming performance improvement.

RC4.8.4 remains the last verified Windows validation. RC4.8.5 through RC4.9.1 have not been built. Added tests have not run.
