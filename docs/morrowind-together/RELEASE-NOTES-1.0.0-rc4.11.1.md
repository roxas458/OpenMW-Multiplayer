# OpenMW Multiplayer 1.0.0 RC4.11.1 — Deep Code Audit & Vanilla Compatibility

Source-only maintenance candidate. No automatic build requested.

## Audit baseline
Compared complete non-truncated Git trees at RC4.11.0 (b2a0fe8cee3e61b4dc260e457cb6c136155db8a1) and upstream OpenMW 0.51.0 (f4bec41444214a7903bebd178389ca22ca13f646). Of 3700 upstream blobs, 3620 match, 80 differ, none missing; 975 additional blobs. Reviewed the delta from the last verified Windows commit 7014c15ed0be89d4d8188e14d9d719dd79579ec8 (27 changed paths), focusing on native player presentation, object transfers, dialogue gates, remote caches, save recovery and launcher profiles. This is a targeted static review, not a proof of runtime compatibility. Checked character deletion: CharacterManager::deleteSlot receives the character pointer by reference and nulls it when removing the final slot; no dangling pointer fix was required there.

## Fixes
- Use the actual rendered appearance for remote collision sizing, not a newer network appearance while the renderer retries a model change; reinitialize motion after successful rebuild.
- Reject nonfinite opening and acknowledgement dialogue distances.
- Refuse linked or nonregular base saves and startup recovery journals; disallow adopting a linked journal and checkpointing a linked save. Add tests conditional on symlink support.
- Discard queued interactions belonging to a sender's previous cell even if the player subsequently returns before the queue is drained.
- Keep the existing motion smoothing semantics at zero or invalid elapsed time.
- Prevent a generated object replica without a usable server binding from falling through to vanilla ground pickup.
- Preserve protocol 71, native save v38, MTW v20 and original inventory UI. No player trading restored.

## Limits
No full compilation, Windows test run, runtime memory profiler, leak sanitizer, actual retail two-player test or v37 character migration test was performed. Original OpenMW mod behavior is not inferred solely from unchanged files. RC4.9.4 remains the last validated Windows build. New regression cases need execution. Existing client-side inventory recovery and NPC authority limits remain.

Follow-up: preserve occupied stage and evidence filenames even for dangling links; reject nonregular native primary/backup files and add corresponding filesystem regression cases. These checks assume the existing single-writer profile lock, not adversarial concurrent filesystem replacement.
