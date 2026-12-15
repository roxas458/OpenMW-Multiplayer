#pragma once
#include <components/openmw-mp/Packets/Actor/NpcSnapshot.hpp>
#include <components/openmw-mp/NpcTransform.hpp>
#include <map>
#include <utility>
#include <algorithm>
#include <set>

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
                && actor.statistics.present && !actor.companion && !actor.summoned;
        });
    }

    // Only an unambiguous complete static roster can be used as a recovery seed.
    // Identity is native content index + reference + canonical base in the same cell.
    inline bool npcRecoveryRosterMatches(const NpcBatch& seed, const NpcBatch& observed)
    {
        if (!seed.complete || !validPersistentNpcBatch(seed) || !observed.complete
            || !validNpcBatch(observed) || seed.cell != observed.cell
            || seed.actors.size() != observed.actors.size()) return false;
        for (const auto& saved : seed.actors)
        {
            const auto found = std::find_if(observed.actors.begin(), observed.actors.end(), [&](const NpcState& actor) {
                return actor.contentFile == saved.contentFile && actor.reference == saved.reference;
            });
            if (found == observed.actors.end() || canonicalCellId(found->baseId) != canonicalCellId(saved.baseId)
                || !found->statistics.present || found->companion || found->summoned) return false;
        }
        return true;
    }

    inline bool npcRecoveryActorMatches(const NpcState& saved, const NpcState& observed)
    {
        if (saved.contentFile != observed.contentFile || saved.reference != observed.reference
            || canonicalCellId(saved.baseId) != canonicalCellId(observed.baseId)
            || !saved.statistics.present || !observed.statistics.present) return false;
        for (unsigned i = 0; i < 3; ++i)
            if (std::abs(saved.position[i] - observed.position[i]) > 1.f
                || std::abs(npcAngleDelta(saved.rotation[i], observed.rotation[i])) > 0.02f) return false;
        const auto& a = saved.statistics;
        const auto& b = observed.statistics;
        if (a.dead != b.dead || a.level != b.level || a.attributes != b.attributes) return false;
        for (unsigned i = 0; i < 3; ++i)
            if (a.dynamics[i].base != b.dynamics[i].base || a.dynamics[i].modifier != b.dynamics[i].modifier
                || std::abs(a.dynamics[i].current - b.dynamics[i].current) > 0.5f) return false;
        return true;
    }

    inline bool npcRecoveryStateMatches(const NpcBatch& seed, const NpcBatch& observed)
    {
        if (!npcRecoveryRosterMatches(seed, observed)) return false;
        for (const auto& saved : seed.actors)
        {
            const auto found = std::find_if(observed.actors.begin(), observed.actors.end(), [&](const NpcState& actor) {
                return actor.contentFile == saved.contentFile && actor.reference == saved.reference;
            });
            if (!npcRecoveryActorMatches(saved, *found)) return false;
        }
        return true;
    }

    inline std::set<PlayerCell> recoverableNpcCells(const PersistentNpcCells& cells)
    {
        using Key = std::pair<std::int32_t, std::uint32_t>;
        std::map<Key, unsigned> claims;
        for (const auto& [cell, batch] : cells)
            for (const auto& actor : batch.actors) ++claims[{actor.contentFile, actor.reference}];
        std::set<PlayerCell> result;
        for (const auto& [cell, batch] : cells)
            if (batch.complete && validPersistentNpcBatch(batch)
                && std::all_of(batch.actors.begin(), batch.actors.end(), [&](const NpcState& actor) {
                    return claims.at({actor.contentFile, actor.reference}) == 1;
                })) result.insert(cell);
        return result;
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
            // A live follower belongs to its native character's save. Do not
            // turn it into an ordinary static restart seed by stripping its AI flag.
            if (actor.contentFile < 0 || !actor.statistics.present || actor.companion || actor.summoned)
            { complete = false; continue; }
            actor.targetPlayer = 0;
            actor.combat = {};
            actor.motion = MotionGroup::Idle;
            actor.motionSpeed = 1.f;
            actor.grounded = false;
             actors.emplace(Key{actor.contentFile, actor.reference}, std::move(actor));
        }
        if (old != cells.end())
        {
            // A static reference cannot silently change its base record. Keep
            // the last valid identity and invalidate completeness on conflict.
            for (const auto& actor : old->second.actors)
            {
                const Key key{actor.contentFile, actor.reference};
                const auto found = actors.find(key);
                if (found != actors.end()
                    && canonicalCellId(found->second.baseId) != canonicalCellId(actor.baseId))
                {
                    found->second = actor;
                    complete = false;
                }
            }
            if (!complete)
                for (const auto& actor : old->second.actors)
                    actors.try_emplace(Key{actor.contentFile, actor.reference}, actor);
            // Do not leave a stale complete recovery seed when a partial union
            // exceeds the archive budget. Preserve prior identities (including
            // cross-cell claims), refresh overlapping records, and quarantine
            // the roster until a complete observation fits.
            if (actors.size() > maxNpcStates)
            {
                std::map<Key, NpcState> bounded;
                for (const auto& actor : old->second.actors)
                {
                    const Key key{actor.contentFile, actor.reference};
                    bounded.emplace(key, actors.at(key));
                }
                for (const auto& [key, actor] : actors)
                {
                    if (bounded.size() >= maxNpcStates) break;
                    bounded.try_emplace(key, actor);
                }
                actors = std::move(bounded);
                complete = false;
            }
        }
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
