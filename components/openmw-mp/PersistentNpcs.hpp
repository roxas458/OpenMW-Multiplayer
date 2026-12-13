#pragma once
#include <components/openmw-mp/Packets/Actor/NpcSnapshot.hpp>
#include <map>
#include <utility>
#include <algorithm>

namespace mwmp
{
    // Last observed native static actors, not an active authority lease.
    // Missing actors in a partial roster do not imply deletion. A complete
    // roster describes only that cell at observation time, not global identity.
    using PersistentNpcCells = std::map<PlayerCell, NpcBatch>;
    inline constexpr unsigned maxPersistentNpcCells = 256;

    inline bool validPersistentNpcBatch(const NpcBatch& batch)
    {
        if (batch.sequence != 1 || batch.actors.empty() || !validNpcBatch(batch)) return false;
        return std::all_of(batch.actors.begin(), batch.actors.end(), [](const NpcState& actor) {
            return actor.contentFile >= 0 && !actor.targetPlayer && actor.combat == NpcCombat{}
                && actor.motion == MotionGroup::Idle && actor.motionSpeed == 1.f && !actor.grounded
                && actor.statistics.present;
        });
    }

    inline bool observePersistentNpcs(PersistentNpcCells& cells, const NpcBatch& observed)
    {
        if (!validNpcBatch(observed)) return false;
        auto old = cells.find(observed.cell);
        if (old == cells.end() && cells.size() >= maxPersistentNpcCells) return false;
        using Key = std::pair<std::int32_t, std::uint32_t>;
        std::map<Key, NpcState> actors;
        bool complete = observed.complete;
        for (auto actor : observed.actors)
        {
            if (actor.contentFile < 0 || !actor.statistics.present)
            { complete = false; continue; }
            actor.targetPlayer = 0;
            actor.combat = {};
            actor.motion = MotionGroup::Idle;
            actor.motionSpeed = 1.f;
            actor.grounded = false;
            actors.emplace(Key{actor.contentFile, actor.reference}, std::move(actor));
        }
        if (old != cells.end() && !complete)
            for (const auto& actor : old->second.actors)
                actors.try_emplace(Key{actor.contentFile, actor.reference}, actor);
        if (actors.size() > maxNpcStates) return false;
        if (actors.empty())
        {
            if (old == cells.end() || !complete) return false;
            cells.erase(old);
            return true;
        }
        NpcBatch next{1, observed.cell, {}, complete};
        for (auto& [key, actor] : actors) next.actors.push_back(std::move(actor));
        if (!validPersistentNpcBatch(next)) return false;
        if (old != cells.end() && old->second.actors == next.actors && old->second.complete == next.complete)
            return false;
        cells.insert_or_assign(next.cell, std::move(next));
        return true;
    }
}
