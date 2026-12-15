# OpenMW Multiplayer 1.0.0 RC4.9.5 — Named Client Profiles & Verified Save Import

Source candidate. Automatic Windows validation has not been requested. The last verified package is [RC4.9.4](https://github.com/roxas458/OpenMW-Multiplayer/actions/runs/49455786128).

- Create and rename client profiles using descriptive names in the Join page; the UUID and filesystem location are unchanged by renaming.
- Read schema 1 profile metadata with a bounded JSON reader. Existing RC4.9.4 profiles without metadata remain selectable; malformed metadata is flagged and is not silently rewritten.
- Show a recovery-required marker when a profile has an outstanding journal. This is informational; native engine recovery checks remain authoritative.
- Import nonempty .omwsave files through a staging directory. Compare SHA-256 of the original before and after the copy and the copied bytes. Publish the profile only after all steps succeed. Source files are never modified. The engine still validates actual save structure and content order at load time; a matching hash does not certify game compatibility.
- Extend launcher self-test for names, rename, old profile discovery, copy integrity, empty import rejection and recovery marker.
- Protocol 71, MTW v20 and native save format 38 unchanged.

No automated build started; all new tests and native validation remain pending. A real two-client campaign and v37 retail import still need verification.
