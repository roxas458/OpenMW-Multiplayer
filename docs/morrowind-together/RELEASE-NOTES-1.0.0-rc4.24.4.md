# OpenMW Multiplayer 1.0.0 RC4.24.4 — Advanced Inventory & Cooperative Interaction Stability

Source candidate. Manual-only Windows build and original game validation pending.

- Inventory publication keeps one unacknowledged revision and retries its identical snapshot. The server echoes exact duplicates to the originating client without applying another inventory update; different counts at the same revision remain rejected. Transfers require the exact acknowledged native inventory.
- Shared container operations require matching live and archived inventory and lock/trap metadata; stale concurrent requests remain rejected by cell and inventory revision checks. Players must refresh before retrying.
- Verify native inventory after a failed ground-drop reservation rollback. The original journal remains fenced if the outcome is unresolved.
- Discard queued door/activator requests on player cell transition; the server rejects stale door direction requests. Existing restrictions on scripts, locks and authority remain.
- Verify the byte-for-byte recovery evidence copy and unchanged nonempty journal before clearing the live fence after a confirmed save. Existing receipt and reward authority remain unchanged.
- Add regression assertions for exact acknowledgements, mismatched contents, a second player's refreshed transfer, lock mismatch, previous checkpoint preservation and empty recovery journal refusal. Tests have not been executed.
- Protocol 77, MTW v24, OpenMW 0.51.0. Keep prior startup recovery, packaging and cell-authority fixes. No automatic build or release publication.

## Two-PC validation additions
Use both clients on the same matching build and private test world. Open the same barrel, take the same stack concurrently, confirm that only the valid revision is accepted, refresh and save each confirmed character. Test deposits, pickups and drops in both directions. Check ordinary doors and script-free activators during cell transitions. Restart and verify counts, receipts and saved characters. Record MT_TRANSFER_STATE_CONFLICT and MT_CONTAINER_INSPECT_WAIT for unresolved issues; never delete an unresolved journal to force reconnection. These are acceptance steps, not completed retail tests.
