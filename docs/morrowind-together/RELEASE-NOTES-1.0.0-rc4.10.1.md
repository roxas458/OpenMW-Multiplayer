# OpenMW Multiplayer 1.0.0 RC4.10.1 — Native Actor Lifecycle & Cooperative Gameplay Expansion

Source candidate. RC4.9.4 remains the last automatically validated package. No automatic build requested.

- Per-player collision fallback: suppress detached collisions only for a resolved, enabled native fixture proxy, not every player when fixture mode is on. Detached collision bodies are withheld while the actual native appearance is unavailable or rebuilding.
- Native actor handles: generation- and reference-checked removal; retire invalid or relocated fixture references after movement instead of rotating stale pointers. Full native world actors remain experimental and fixture-only.
- Retry detached appearance construction even if the desired appearance did not change; resume animation with a fresh initialization after an animation exception. Equipment remains cosmetic, not transferable inventory.
- Reject invalid/unavailable cells in visibility checks, and clear queued remote interactions when a player enters unavailable state.
- Close an active granted dialogue when the local player dies or the actor moves out of the permitted range. Do not execute remote greetings or scripts.
- Harden read-only dynamic NPC exchange quote requests and consumption: connected and replay-ready session, no pending transfer, current acknowledged inventory revision, matching native identity, cell visit and bounded time. No item settlement, bilateral player trade or economy changes yet.
- Extend existing transport pose tests for generation-safe actor directory, visibility and stale exchange context. No new protocol messages; protocol 71, save v38, archive MTW v20 unchanged.

Pending: compile and run all automated tests; real interior/exterior traversal with two clients, equipment and collision regression checks, actual NPC authority and AI migration, quest and dialogue side effects and atomic exchange settlement. No claim of production-native remote actors or full cooperative quest compatibility.
