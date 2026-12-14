#pragma once
#include <components/openmw-mp/Packets/Actor/NpcSnapshot.hpp>
#include <map>
#include <limits>
#include <algorithm>
#include <set>
#include <optional>

namespace mwmp
{
    // Permanent identity namespace, independent of the existing live wire
    // reference. One record per ID, sequence == actor.reference == ID.
    // complete means last observed present; false means absent, NOT deleted.
    inline constexpr std::size_t maxDynamicNpcRecords = 2048;
    using PersistentDynamicNpcs = std::map<std::uint32_t, NpcBatch>;

    inline bool validDynamicNpcRecord(const NpcBatch& record)
    {
        if (record.sequence < 2 || record.cell.kind == CellKind::Unavailable
            || record.actors.size() != 1 || !validNpcBatch(record)) return false;
        const auto& actor = record.actors.front();
        return actor.contentFile == -1 && actor.reference == record.sequence
            && actor.statistics.present && !actor.targetPlayer && actor.combat == NpcCombat{}
            && actor.motion == MotionGroup::Idle && actor.motionSpeed == 1.f && !actor.grounded;
    }

    // Sequence zero already carries NPC inventory extensions. Use a subtype
    // outside the valid CellKind range so protocol-61 inventory parsers
    // reject the new server-only envelope without confusing it with evidence.
    inline constexpr std::uint32_t dynamicNpcRecoveryMarker = 0;
    inline constexpr std::uint8_t dynamicNpcRecoverySubtype = 255;
    static_assert(dynamicNpcRecoverySubtype > static_cast<unsigned>(CellKind::Exterior));
    inline bool validDynamicNpcRecovery(const NpcBatch& batch)
    {
        if (batch.sequence != 1 || !batch.complete || batch.cell.kind == CellKind::Unavailable
            || !validNpcBatch(batch)) return false;
        for (const auto& actor : batch.actors)
            if (actor.statistics.dead || !validDynamicNpcRecord(NpcBatch{actor.reference, batch.cell, {actor}, true}))
                return false;
        return true;
    }

    inline bool writeDynamicNpcRecovery(RakNet::BitStream& out, RakNet::RakNetGUID server, std::uint32_t visitSequence, const NpcBatch& batch)
    {
        if (!visitSequence || !validDynamicNpcRecovery(batch)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_NPC_SNAPSHOT));
        out.Write(server);
        out.Write(dynamicNpcRecoveryMarker);
        out.Write(dynamicNpcRecoverySubtype);
        out.Write(visitSequence);
        return writeNpcBatch(out, server, batch);
    }

    // Outer header, marker and subtype have already been consumed. Reject a mismatched
    // inner sender, malformed batch, or any trailing bytes.
    inline bool readDynamicNpcRecovery(RakNet::BitStream& in, RakNet::RakNetGUID server, std::uint32_t& visitSequence, NpcBatch& batch)
    {
        unsigned char type{};
        RakNet::RakNetGUID claimed;
        NpcBatch candidate;
        std::uint32_t visit{};
        if (!in.Read(visit) || !visit || !in.Read(type) || type != ID_MT_NPC_SNAPSHOT || !in.Read(claimed) || claimed != server
            || !readNpcBatch(in, candidate) || !validDynamicNpcRecovery(candidate)) return false;
        visitSequence = visit;
        batch = std::move(candidate);
        return true;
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

        // Never publish records still bound to live observers. Absence is
        // not proof of deletion, so only last-observed-present actors qualify.
        // Over-capacity cells fail closed rather than returning a partial roster.
        NpcBatch recoveryBatch(const PlayerCell& cell) const
        {
            NpcBatch batch{1, cell, {}, true};
            if (cell.kind == CellKind::Unavailable || !validCell(cell)) return batch;
            std::set<std::uint32_t> bound;
            for (const auto& [source, id] : mBindings) bound.insert(id);
            for (const auto& [id, record] : records)
            {
                if (record.cell != cell || !record.complete || bound.contains(id)
                    || !validDynamicNpcRecord(record) || record.actors.front().statistics.dead) continue;
                if (batch.actors.size() == maxNpcStates)
                {
                    batch.actors.clear();
                    return batch;
                }
                batch.actors.push_back(record.actors.front());
            }
            return batch;
        }

        // Exact session-local bindings only; never infer identity from a base ID.
        std::optional<std::uint32_t> boundId(RemotePlayerId owner, std::uint32_t localReference) const
        {
            const auto it = mBindings.find({owner, localReference});
            if (it == mBindings.end()) return std::nullopt;
            return it->second;
        }

        bool observe(RemotePlayerId owner, const NpcBatch& batch)
        {
            if (!owner || !validNpcBatch(batch)) return false;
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
