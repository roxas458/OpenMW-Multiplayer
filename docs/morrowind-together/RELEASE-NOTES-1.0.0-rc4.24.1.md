# OpenMW Multiplayer 1.0.0 RC4.24.1 — Startup Recovery & Save Compatibility Fix

Source candidate; Windows validation and two-player retail gameplay are pending.

- Distinguish definitely missing recovery saves from inaccessible, incompatible, or modified saves. Never clear a pending transaction automatically.
- The launcher has a **Start fresh local campaign** action. Close old clients and stop the server, select the old profile/world, confirm, then start the newly selected server and choose Join My Server and New Game.
- The fresh campaign uses a new native client save directory and a separate named local world. The previous profile's recovery journal is copied into its diagnostic recovery-archive folder and verified; old saves, journals, identity files and world data are retained in place. This is not a server transaction settlement or a full backup of the old world; a separate verified world snapshot is available on the Saves tab.
- The paired fresh profile is restricted by the launcher to its own managed local world, not the previous server. Other players can create their own isolated client profiles and join the new server normally.
- Startup warning and new launcher controls have Russian localization. Detailed recovery errors remain in openmw.log.
- Added regression cases for deleted character directories, retained save fences, fresh profile isolation, archived journal bytes, distinct world identity, and rejected imports into a fresh campaign.
- Protocol 77, MTW v24, OpenMW 0.51.0; receipt validation and quest reward authority are unchanged.

Run the full Windows validation workflow; only successful validation produces a downloadable candidate. Actual two-PC campaign validation remains a separate requirement.
