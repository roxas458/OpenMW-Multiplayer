# RC4.5 development — persistent inventory evidence

Use matching development client/server and backups. Archive v10 reads older versions, but previous server binaries cannot read v10. Wire protocol number 58 and native save format unchanged; the optional client-to-server observation extension uses the existing NPC snapshot ID and reserved invalid sequence zero. No new byte-sized message ID is allocated; use matching builds.

The singleplayer /mt worldseed WORLD_ID command additionally records supported already-resolved static NPC/creature inventories and equipment, including eligible corpse contents. No initialization of an untouched store, no automatic grants, no item or equipment replay. Inventory evidence may be stale. The active current-cell NPC publisher additionally captures supported stores every five seconds; the server checks handshake, world replay, live lease, matching identity and ambiguity, and limits update rate before saving. Unsupported or absent samples never clear prior evidence. It is not a canonical live NPC inventory. Unknown equipment is different from empty equipment. Unsupported items or invalid equipment relationships cause the evidence to be skipped.

The existing shared-drop archive rejects a server-assigned reference beyond its cell revision, preventing collisions with future revision-derived keys. This does not establish persistent IDs for arbitrary generated objects, nor prove safe native replay of all dynamic objects.

Tests cover archive roundtrip, legacy version rejection of new records, equipment validation and invalid future drop IDs. Full guest-side inventory synchronization, equipment replay, arbitrary generated entities, character IDs, coordinated saves and native export remain open.
