#pragma once
#include "NativeNpcBinding.hpp"
#include <components/openmw-mp/PersistentNpcs.hpp>

namespace mwmp
{
    // One attempt per server seed/session. Preflight every reference before
    // changing any native object. No generated actors, scripted corrections,
    // inventory grants, cross-cell moves or replay of AI/combat commands.
    inline bool applyNativeNpcRecovery(MWBase::World& world, MWBase::MechanicsManager& mechanics,
        const MWWorld::Ptr& player, MWWorld::CellStore* store, const NpcBatch& seed)
    {
        if (!store || !seed.complete || !validPersistentNpcBatch(seed)) return false;
        bool complete = false;
        const auto current = captureNpcs(world, player, store, complete);
        const NpcBatch observed{1, seed.cell, current, complete};
        if (!npcRecoveryRosterMatches(seed, observed)) return false;
        if (npcRecoveryStateMatches(seed, observed)) return true;

        std::vector<std::pair<MWWorld::Ptr, NpcState>> changes;
        bool supported = true;
        const auto summary = bindNativeNpcs(player, store, seed, [&](const MWWorld::Ptr& ptr, const NpcState& saved) {
            const auto local = std::find_if(current.begin(), current.end(), [&](const NpcState& actor) {
                return actor.contentFile == saved.contentFile && actor.reference == saved.reference;
            });
            if (local == current.end()) { supported = false; return; }
            if (npcRecoveryActorMatches(saved, *local)) return;
            if (!ptr.isInCell() || ptr.getCell() != store || !ptr.getRefData().getBaseNode()
                || ptr.getRefData().getMtRemotePlayer() || ptr.getRefData().isMtObjectReplica()
                || !ptr.getClass().getScript(ptr).empty() || ptr.getRefData().getLuaScripts()
                || (!saved.statistics.dead && local->statistics.dead))
            { supported = false; return; }
            changes.emplace_back(ptr, saved);
        });
        if (!supported || summary.matched != seed.actors.size() || summary.missing
            || summary.mismatched || summary.ambiguous) return false;
        for (const auto& [ptr, saved] : changes)
        {
            auto moved = world.moveObject(ptr, store,
                osg::Vec3f(saved.position[0], saved.position[1], saved.position[2]), true);
            if (moved.isEmpty() || !moved.isInCell() || moved.getCell() != store) return false;
            world.rotateObject(moved, osg::Vec3f(saved.rotation[0], saved.rotation[1], saved.rotation[2]));
            if (!applyNpcStatistics(mechanics, moved, saved.statistics)) return false;
        }
        return true; // Actual recapture and server verification are still required.
    }
}
