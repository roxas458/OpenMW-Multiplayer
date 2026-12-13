-- Example global script for a mod that declares mt_shared_mod_example_stage (long)
-- and mt_shared_event_example_changed (long). No third-party data required.
local ok, mt = pcall(require, 'openmw.multiplayer')
local lastSeen
return { engineHandlers = {
    onUpdate = function()
        if not ok or not mt.isReady() then return end
        local n = mt.getShared('mt_shared_event_example_changed')
        if n == nil then return end
        -- Initialize from checkpoint; do not replay arbitrary historical effects.
        if lastSeen == nil then lastSeen = n end
        if n > lastSeen then
            lastSeen = n
            -- Refresh local presentation here, without granting items or advancing quests.
        end
        local stage = mt.getShared('mt_shared_mod_example_stage')
        if mt.isWorldAuthority() and stage == 0 then
            mt.compareAndSet('mt_shared_mod_example_stage', 0, 1)
        end
    end
} }
