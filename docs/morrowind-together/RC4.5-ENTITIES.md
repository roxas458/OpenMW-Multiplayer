# RC4.5 development — persistent inventory evidence

Use matching development client/server and backups. Archive v10 reads older versions, but previous server binaries cannot read v10. Wire protocol 58 and native save format unchanged.

The singleplayer /mt worldseed WORLD_ID command additionally records supported already-resolved static NPC/creature inventories and equipment, including eligible corpse contents. No initialization of an untouched store, no automatic grants, no item or equipment replay. Inventory evidence is historical at seed time and may be stale; server autosaves preserve it unchanged. It is not a canonical live NPC inventory. Unknown equipment is different from empty equipment. Unsupported items or invalid equipment relationships cause the evidence to be skipped.

The existing shared-drop archive rejects a server-assigned reference beyond its cell revision, preventing collisions with future revision-derived keys. This does not establish persistent IDs for arbitrary generated objects, nor prove safe native replay of all dynamic objects.

Tests cover archive roundtrip, legacy version rejection of new records, equipment validation and invalid future drop IDs. Full live inventory synchronization, equipment replay, arbitrary generated entities, character IDs, coordinated saves and native export remain open.
