# 1.0.0 RC4.14.0 — Advanced Cooperative Scripting & Story World Integration

Development candidate; no automatic build requested. Last verified Windows baseline RC4.11.2.

- F6 opens a native nonblocking cooperative settings dialog in a connected, synchronized loaded game, only if not assigned to a native input binding. It does not replace existing modal dialogs. Choices are routed separately from script MessageBox answers.
- Opt-in session/character-scoped journal policies: off, follow simple starts/progress, or include simple completion. Mode resets on generation changes and failed native application. Existing authority, reward, journal, content and transfer checks remain. No automatic item or script execution.
- Lua getSharedSnapshot reads one consistent copy of the confirmed opt-in globals, revision and authority. Existing revision-checked writes remain. MWScript can use existing static mt_shared_mod_story_* and mt_shared_event_* names; arbitrary vanilla globals remain excluded.
- Regression fixtures cover policy and story-global validation. Protocol 71 and existing archive format remain unchanged.

Remaining: compile and runtime validate F6, native modals and Lua; a complete graphical per-quest menu, transactional rewards, quest item transfers, arbitrary MWScript/Lua effects, native story NPC/object synchronization and actual Morrowind/Tribunal/Bloodmoon campaign testing are not implemented by this update. No build or test run.
