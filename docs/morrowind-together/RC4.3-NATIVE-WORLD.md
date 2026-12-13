# RC4.3 development — native seed and NPC persistence

Development source only; not a validated release. World archive v9 accepts v1–v8 files, but older server binaries refuse v9. Keep full backups. Protocol 58 and native .omwsave are unchanged.

Experimental native seed workflow: launch the MT-enabled OpenMW client in singleplayer (without multiplayer options), load a copy of the intended host .omwsave, and run `/mt worldseed WORLD_ID` in the console. The output is mt-native-import.mtw under the configured user-data directory. A seed is created only when the target and its backup/stage siblings do not exist. WORLD_ID must match the new server's configured world-save ID. The content files and order must match manually. Inspect it offline with the server's --check-world-save command before using it as a new world, never replace an existing active world.

The conversion operates on already loaded cell stores with native state, not all cells in the game. It captures supported static object records (including eligible door/container payloads), clock, opt-in globals and static NPC observations. Unsupported objects, script state, arbitrary generated references, regional weather and quest journals are not imported. Existing server object recovery checks still apply and may refuse incompatible client state. This is not a full native world import or export.

Static NPC snapshots are historical observations, bounded to 256 cells and 32 actors per cell. They contain native reference IDs, transforms and supported statistics, not AI targets, transport owners or animation playback. Partial observations retain older missing records within the bound; historical records can refer to an actor in multiple cells, and are not an authoritative global roster. The server loads these records after restart, but does not replay them into native actors. No new item grants or NPC spawning are performed.

No automatic build or in-game validation was performed for this increment.
