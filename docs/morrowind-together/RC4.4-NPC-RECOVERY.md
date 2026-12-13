# RC4.4 development — initial native NPC restoration

This is a development increment, not a validated release. Use matching client and server builds, and copies of all saves. Archive format 9 and wire protocol 58 remain unchanged; previous clients do not implement server-origin NPC recovery snapshots.

On restart, only complete static NPC rosters without duplicate identities elsewhere in the archive qualify. The server requires the first candidate to match all identities in that cell, then checks pose, level, death state, attributes and dynamic statistics. It sends a recovery seed if the state differs. The client preflights the existing native actors, applies supported corrections once, recaptures them and publishes the new observation. The server grants the lease only when the observed state matches within defined tolerances.

Scripted actors needing a correction, missing actors, generated actors, incompatible rosters, and resurrection are not automatically repaired. Partial/ambiguous archives remain historical only. A failed native operation may leave partial changes in memory; no atomic multi-actor rollback is available. Saves are blocked while the connected client holds an unresolved seed, but reconnect/reset clears the transient cache. Preserve backups and inspect errors; do not treat recovery as validated.

No persistent NPC inventory, global character identity, cross-peer atomic checkpoint, dynamic object persistence or native offline export is implemented here. No full build or game tests were run.
