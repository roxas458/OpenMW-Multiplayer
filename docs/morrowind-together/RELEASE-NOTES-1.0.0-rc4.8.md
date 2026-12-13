# OpenMW Multiplayer 1.0.0 RC4.8 — Advanced Multiplayer Gameplay & World Synchronization

Development candidate. RC4.7.2 passed Windows validation (run 49134529432). This commit series resumes gameplay work and keeps protocol 61, archive MTW v13, legacy data paths and the original OpenMW icons.

## Changes

- Track up to 4096 scanned NPC identities independently of the 96-record transmission selection; quarantine duplicate identities even after eviction from the selected roster.
- Keep prior NPC identities when partial archive merges exceed their bound, refresh overlapping supported records, mark the archive incomplete, and prevent incomplete/conflicting rosters from seeding native recovery.
- Preserve committed server-owned drops, pickup tombstones and container state if a cell archive merge exceeds limits or contains conflicting identities. Invalidate completeness and advance the revision rather than silently retain a stale complete archive.
- Preserve durable reward observations across quest ownership changes; block automatic following of unfinished stages with ambiguous reward evidence. No automatic reward grants or arbitrary script execution.
- Canonicalize dialogue actor base IDs for comparison; preserve existing cell and reference requirements.
- Normalize outgoing NPC roster ordering before change suppression; report relative mod load order independently from missing and extra files without relaxing validation.
- Add regression cases for crowded NPC and object archives, server-owned drops, quest handoffs and mod diagnostics.

## Validation and boundaries

The new code and tests have not been compiled or run. The next explicit Windows validation must run the transport and world storage tests, package checks and graphical example-suite. Real two-player tests should cover densely populated mod cells, cell exits/re-entry, reconnect and server restart, persistent drops, quest ownership change and dialogue. Generated NPC IDs remain publisher-local; persistent dynamic NPC restoration requires stable server-issued IDs and script-safe native lifecycle work. Arbitrary MWScript/Lua side effects and full campaign or Tamriel Rebuilt compatibility are not established. No automatic build or public release requested.
