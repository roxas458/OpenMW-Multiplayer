#pragma once
#include <components/openmw-mp/Packets/Actor/NpcSnapshot.hpp>
#include <map>
#include <limits>
#include <algorithm>
#include <set>

namespace mwmp
{
    // Disk-only identity namespace, independent of the existing live wire
    // reference. One record per ID, sequence == actor.reference == ID.
    // complete means last observed present; false means absent, NOT deleted.
    inline constexpr std::size_t maxDynamicNpcRecords = 2048;
    using PersistentDynamicNpcs = std::map<std::uint32_t, NpcBatch>;

    inline bool validDynamicNpcRecord(const NpcBatch& record)
    {
        if (record.sequence < 2 || record.cell.kind != CellKind::Interior
            || record.actors.size() != 1 || !validNpcBatch(record)) return false;
        const auto& actor = record.actors.front();
        return actor.contentFile == -1 && actor.reference == record.sequence
            && actor.statistics.present && !actor.targetPlayer && actor.combat == NpcCombat{}
            && actor.motion == MotionGroup::Idle && actor.motionSpeed == 1.f && !actor.grounded;
    }

    class DynamicNpcRegistry
    {
        // Transport GUID and native RefNum are live bindings only. They are
        // never serialized and cannot authorize a reconnect or a restore.
        using Source = std::pair<RemotePlayerId, std::uint32_t>;
        std::map<Source, std::uint32_t> mBindings;
    public:
        PersistentDynamicNpcs records;

        void release(RemotePlayerId owner)
        {
            std::erase_if(mBindings, [&](const auto& entry) { return entry.first.first == owner; });
        }

        bool observe(RemotePlayerId owner, const NpcBatch& batch)
        {
            if (!owner || batch.cell.kind != CellKind::Interior || !validNpcBatch(batch)) return false;
            bool changed = false;
            // Index once per observation rather than scanning every binding
            // for every actor. No base-ID matching is used to adopt old IDs.
            std::set<std::uint32_t> owned;
            for (const auto& [key, id] : mBindings)
                if (key.first == owner) owned.insert(id);
            std::set<std::string> blockedBases;
            for (const auto& [id, record] : records)
                if (!owned.contains(id)) blockedBases.insert(canonicalCellId(record.actors.front().baseId));
            // An unbound record with the same base may be the same actor
            // from a prior session. Do not register another until reconciled.
            for (const auto& source : batch.actors)
            {
                if (source.contentFile != -1 || !source.statistics.present) continue;
                const Source key{owner, source.reference};
                auto binding = mBindings.find(key);
                if (binding == mBindings.end())
                {
                    if (records.size() >= maxDynamicNpcRecords) continue;
                    if (blockedBases.contains(canonicalCellId(source.baseId))) continue;
                    const auto last = records.empty() ? 1u : records.rbegin()->first;
                    if (last == std::numeric_limits<std::uint32_t>::max()) continue;
                    const auto id = last + 1;
                    auto actor = source;
                    actor.reference = id;
                    actor.targetPlayer = 0; actor.combat = {}; actor.motion = MotionGroup::Idle;
                    actor.motionSpeed = 1.f; actor.grounded = false;
                    NpcBatch record{id, batch.cell, {std::move(actor)}, true};
                    if (!validDynamicNpcRecord(record)) continue;
                    records.emplace(id, std::move(record));
                    mBindings.emplace(key, id);
                    changed = true;
                    continue;
                }
                auto& record = records.at(binding->second);
                if (canonicalCellId(record.actors.front().baseId) != canonicalCellId(source.baseId))
                {
                    if (record.complete) { record.complete = false; changed = true; }
                    continue;
                }
                auto actor = source;
                actor.reference = binding->second;
                actor.targetPlayer = 0; actor.combat = {}; actor.motion = MotionGroup::Idle;
                actor.motionSpeed = 1.f; actor.grounded = false;
                NpcBatch next{binding->second, batch.cell, {std::move(actor)}, true};
                if (validDynamicNpcRecord(next) && (record.cell != next.cell || !record.complete || record.actors != next.actors))
                { record = std::move(next); changed = true; }
            }
            if (batch.complete)
                for (const auto& [key, id] : mBindings)
                {
                    if (key.first != owner) continue;
                    auto& record = records.at(id);
                    if (record.cell != batch.cell || !record.complete) continue;
                    if (std::none_of(batch.actors.begin(), batch.actors.end(), [&](const auto& actor) {
                        return actor.contentFile == -1 && actor.reference == key.second;
                    }))
                    { record.complete = false; changed = true; }
                }
            return changed;
        }
    };
}
