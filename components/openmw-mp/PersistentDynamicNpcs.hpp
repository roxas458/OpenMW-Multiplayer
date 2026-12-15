#pragma once
#include <components/openmw-mp/Packets/Actor/NpcSnapshot.hpp>
#include <map>
#include <limits>
#include <algorithm>
#include <set>
#include <optional>
#include <chrono>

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
        return durableGeneratedNpc(actor) && !actor.companion && actor.reference == record.sequence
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

    // A server-confirmed mapping for one accepted publisher snapshot. This
    // is not a request to adopt an archived ID and does not grant AI authority.
    inline constexpr std::uint8_t dynamicNpcBindingSubtype = 254;
    static_assert(dynamicNpcBindingSubtype > static_cast<unsigned>(CellKind::Exterior));
    struct DynamicNpcBindings
    {
        std::uint32_t sequence = 0;
        PlayerCell cell;
        std::map<std::uint32_t, std::uint32_t> ids; // native RefNum -> archive ID
        std::string worldIdentity; // server storage namespace, never an authorization token
    };
    inline bool validDynamicNpcBindings(const DynamicNpcBindings& value)
    {
        if (!value.sequence || !validCell(value.cell) || value.cell.kind == CellKind::Unavailable
            || value.ids.size() > maxNpcStates || value.worldIdentity.size() > 128
            || !std::all_of(value.worldIdentity.begin(), value.worldIdentity.end(),
                [](unsigned char c) { return c >= 33 && c <= 126; })) return false;
        std::set<std::uint32_t> ids;
        for (const auto& [ref, id] : value.ids)
            if (!ref || id < 2 || !ids.insert(id).second) return false;
        return true;
    }
    inline bool dynamicNpcBindingsMatch(const DynamicNpcBindings& value, const NpcBatch& sent)
    {
        if (!validDynamicNpcBindings(value) || !validNpcBatch(sent)
            || value.sequence != sent.sequence || value.cell != sent.cell) return false;
        for (const auto& [ref, id] : value.ids)
            if (std::none_of(sent.actors.begin(), sent.actors.end(), [ref](const auto& actor) {
                return durableGeneratedNpc(actor) && actor.reference == ref;
            })) return false;
        return true;
    }
    inline bool writeDynamicNpcBindings(RakNet::BitStream& out, RakNet::RakNetGUID server,
        const DynamicNpcBindings& value)
    {
        if (!validDynamicNpcBindings(value)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_NPC_SNAPSHOT)); out.Write(server);
        out.Write(dynamicNpcRecoveryMarker); out.Write(dynamicNpcBindingSubtype);
        out.Write(value.sequence); writeCell(out, value.cell);
        out.Write(static_cast<std::uint8_t>(value.ids.size()));
        for (const auto& [ref, id] : value.ids) { out.Write(ref); out.Write(id); }
        writeAppearanceId(out, value.worldIdentity);
        return true;
    }
    inline bool readDynamicNpcBindings(RakNet::BitStream& in, DynamicNpcBindings& result)
    {
        DynamicNpcBindings value;
        std::uint8_t count{};
        if (!in.Read(value.sequence) || !readCell(in, value.cell) || !in.Read(count)
            || count > maxNpcStates) return false;
        for (unsigned i = 0; i < count; ++i)
        {
            std::uint32_t ref{}, id{};
            if (!in.Read(ref) || !in.Read(id) || !value.ids.emplace(ref, id).second) return false;
        }
        if (!readAppearanceId(in, value.worldIdentity) || in.GetNumberOfUnreadBits() || !validDynamicNpcBindings(value)) return false;
        result = std::move(value);
        return true;
    }

    // A grant is a short-lived permission to publish one restored native reference.
    // It is not proof of a successful restore; only the subsequent accepted roster
    // can commit the binding. Both directions use the same validated payload.
    inline constexpr std::uint8_t dynamicNpcAdoptionRequestSubtype = 253;
    inline constexpr std::uint8_t dynamicNpcAdoptionGrantSubtype = 252;
    static_assert(dynamicNpcAdoptionGrantSubtype > static_cast<unsigned>(CellKind::Exterior));
    inline constexpr auto dynamicNpcAdoptionTimeout = std::chrono::seconds(2);
    struct DynamicNpcAdoption
    {
        std::uint32_t visit = 0, id = 0, nativeRef = 0;
        PlayerCell cell;
        std::uint32_t nonce = 0;
        bool operator==(const DynamicNpcAdoption&) const = default;
    };
    inline bool validDynamicNpcAdoption(const DynamicNpcAdoption& value)
    {
        return value.visit && value.id >= 2 && value.nativeRef && value.nonce
            && validCell(value.cell) && value.cell.kind != CellKind::Unavailable;
    }
    inline bool writeDynamicNpcAdoption(RakNet::BitStream& out, RakNet::RakNetGUID sender,
        const DynamicNpcAdoption& value, bool grant)
    {
        if (!validDynamicNpcAdoption(value)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_NPC_SNAPSHOT)); out.Write(sender);
        out.Write(dynamicNpcRecoveryMarker);
        out.Write(grant ? dynamicNpcAdoptionGrantSubtype : dynamicNpcAdoptionRequestSubtype);
        out.Write(value.visit); out.Write(value.id); out.Write(value.nativeRef); writeCell(out, value.cell); out.Write(value.nonce);
        return true;
    }
    inline bool readDynamicNpcAdoption(RakNet::BitStream& in, DynamicNpcAdoption& result)
    {
        DynamicNpcAdoption value;
        if (!in.Read(value.visit) || !in.Read(value.id) || !in.Read(value.nativeRef)
            || !readCell(in, value.cell) || !in.Read(value.nonce) || in.GetNumberOfUnreadBits() || !validDynamicNpcAdoption(value))
            return false;
        result = std::move(value);
        return true;
    }

    // Save metadata is a claim, not a credential. Carry it atomically with
    // the native roster so a stale hint cannot attach to a later RefNum.
    inline constexpr std::uint8_t dynamicNpcSavedRosterSubtype = 249;
    struct DynamicNpcSavedHint
    {
        std::uint32_t id = 0;
        std::string world;
        bool operator==(const DynamicNpcSavedHint&) const = default;
    };
    using DynamicNpcSavedHints = std::map<std::uint32_t, DynamicNpcSavedHint>;
    inline bool validDynamicNpcSavedHints(const NpcBatch& batch, const DynamicNpcSavedHints& hints)
    {
        if (!validNpcBatch(batch) || hints.size() > maxNpcStates) return false;
        std::set<std::pair<std::string, std::uint32_t>> ids;
        for (const auto& [ref, hint] : hints)
        {
            if (!ref || hint.id < 2 || hint.world.empty() || hint.world.size() > 128
                || !std::all_of(hint.world.begin(), hint.world.end(),
                    [](unsigned char ch) { return ch >= 33 && ch <= 126; })
                || !ids.emplace(hint.world, hint.id).second
                || std::none_of(batch.actors.begin(), batch.actors.end(), [ref](const auto& actor) {
                    return durableGeneratedNpc(actor) && actor.reference == ref;
                })) return false;
        }
        return true;
    }
    inline constexpr unsigned maxDynamicNpcSavedRosterBytes = maxNpcPacketBytes + 160u * maxNpcStates;
    inline bool writeDynamicNpcSavedRoster(RakNet::BitStream& out, RakNet::RakNetGUID sender,
        const NpcBatch& batch, const DynamicNpcSavedHints& hints)
    {
        if (hints.empty() || !validDynamicNpcSavedHints(batch, hints)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_NPC_SNAPSHOT)); out.Write(sender);
        out.Write(dynamicNpcRecoveryMarker); out.Write(dynamicNpcSavedRosterSubtype);
        out.Write(static_cast<std::uint8_t>(hints.size()));
        for (const auto& [ref, hint] : hints)
        {
            out.Write(ref); out.Write(hint.id); writeAppearanceId(out, hint.world);
        }
        RakNet::BitStream nested;
        if (!writeNpcBatch(nested, sender, batch)) return false;
        out.WriteAlignedBytes(nested.GetData(), nested.GetNumberOfBytesUsed());
        return out.GetNumberOfBytesUsed() <= maxDynamicNpcSavedRosterBytes;
    }
    inline bool readDynamicNpcSavedRoster(RakNet::BitStream& in, RakNet::RakNetGUID sender,
        NpcBatch& result, DynamicNpcSavedHints& hints)
    {
        std::uint8_t count{};
        if (!in.Read(count) || !count || count > maxNpcStates) return false;
        DynamicNpcSavedHints next;
        for (unsigned i = 0; i < count; ++i)
        {
            std::uint32_t ref{};
            DynamicNpcSavedHint hint;
            if (!in.Read(ref) || !in.Read(hint.id) || !readAppearanceId(in, hint.world)
                || !next.emplace(ref, std::move(hint)).second) return false;
        }
        // The outer envelope has a separate bound; enforce the original
        // inner NPC packet limit on decoding as well as encoding.
        if (in.GetNumberOfUnreadBits() > maxNpcPacketBytes * 8u) return false;
        unsigned char type{};
        RakNet::RakNetGUID claimed;
        NpcBatch batch;
        if (!in.Read(type) || type != ID_MT_NPC_SNAPSHOT || !in.Read(claimed) || claimed != sender
            || !readNpcBatch(in, batch) || !validDynamicNpcSavedHints(batch, next)) return false;
        result = std::move(batch); hints = std::move(next);
        return true;
    }
    inline bool dynamicNpcCheckpointMatches(const NpcState& source, const NpcState& expected)
    {
        if (!durableGeneratedNpc(source) || !durableGeneratedNpc(expected) || !source.statistics.present
            || !expected.statistics.present || canonicalCellId(source.baseId) != canonicalCellId(expected.baseId))
            return false;
        for (unsigned i = 0; i < 3; ++i)
            if (std::abs(source.position[i] - expected.position[i]) > 2.f) return false;
        const auto& a = source.statistics;
        const auto& b = expected.statistics;
        if (a.level != b.level || a.dead != b.dead || a.attributes != b.attributes) return false;
        for (unsigned i = 0; i < 3; ++i)
            if (a.dynamics[i].base != b.dynamics[i].base || a.dynamics[i].modifier != b.dynamics[i].modifier
                || std::abs(a.dynamics[i].current - b.dynamics[i].current) > 0.5f) return false;
        return true;
    }

    class DynamicNpcRegistry
    {
        // Transport GUID and native RefNum are live bindings only. They are
        // never serialized and cannot authorize a reconnect or a restore.
        using Source = std::pair<RemotePlayerId, std::uint32_t>;
        std::map<Source, std::uint32_t> mBindings;
        std::map<Source, std::chrono::steady_clock::time_point> mLastObserved;
        struct Adoption
        {
            DynamicNpcAdoption request;
            std::chrono::steady_clock::time_point refreshed;
            bool committed = false;
        };
        std::map<Source, Adoption> mAdoptions;
    public:
        PersistentDynamicNpcs records;

        void release(RemotePlayerId owner)
        {
            releaseAdoptions(owner);
            std::erase_if(mBindings, [&](const auto& entry) { return entry.first.first == owner; });
            std::erase_if(mLastObserved, [&](const auto& entry) { return entry.first.first == owner; });
        }

        // Restored actors are scoped to one current cell until native save and
        // cross-cell handoff are implemented. Releasing is not a deletion.
        void releaseAdoptions(RemotePlayerId owner)
        {
            std::erase_if(mAdoptions, [&](const auto& entry) {
                if (entry.first.first != owner) return false;
                mBindings.erase(entry.first);
                mLastObserved.erase(entry.first);
                return true;
            });
        }

        template<class HasAuthority>
        void expireAdoptions(std::chrono::steady_clock::time_point now, HasAuthority&& hasAuthority)
        {
            std::erase_if(mAdoptions, [&](const auto& entry) {
                const auto& adoption = entry.second;
                if (now >= adoption.refreshed && now - adoption.refreshed < dynamicNpcAdoptionTimeout
                    && hasAuthority(entry.first.first, adoption.request.cell)) return false;
                mBindings.erase(entry.first);
                mLastObserved.erase(entry.first);
                return true;
            });
        }

        // Ordinary native references can move through adjacent cells while
        // their exact session binding is retained. Release a stranded binding
        // only after a grace period AND loss of its last observed cell lease.
        template<class HasAuthority>
        void expireNativeBindings(std::chrono::steady_clock::time_point now, HasAuthority&& hasAuthority)
        {
            std::erase_if(mBindings, [&](const auto& entry) {
                if (mAdoptions.contains(entry.first)) return false;
                const auto stamp = mLastObserved.find(entry.first);
                const auto record = records.find(entry.second);
                if (stamp != mLastObserved.end() && now >= stamp->second
                    && now - stamp->second < std::chrono::seconds(3)) return false;
                if (record != records.end() && record->second.complete && hasAuthority(entry.first.first, record->second.cell)) return false;
                mLastObserved.erase(entry.first);
                return true;
            });
        }

        // Must be called only after the server authenticates the publisher,
        // verifies its current-cell lease and checks the offer was sent to it.
        bool reserveAdoption(RemotePlayerId owner, const DynamicNpcAdoption& request,
            const NpcBatch& offered, const NpcBatch& current,
            std::chrono::steady_clock::time_point now)
        {
            if (!owner || !validDynamicNpcAdoption(request) || !validDynamicNpcRecovery(offered)
                || !validNpcBatch(current) || !current.complete || offered.cell != request.cell
                || current.cell != request.cell || current.actors.size() >= maxNpcStates) return false;
            const Source source{owner, request.nativeRef};
            const auto prior = mAdoptions.find(source);
            if (prior != mAdoptions.end())
                return prior->second.request == request && !prior->second.committed
                    && now >= prior->second.refreshed && now - prior->second.refreshed < dynamicNpcAdoptionTimeout;
            if (mBindings.contains(source) || mAdoptions.size() >= maxDynamicNpcRecords) return false;
            const auto record = records.find(request.id);
            if (record == records.end() || record->second.cell != request.cell
                || !record->second.complete || !validDynamicNpcRecord(record->second)
                || record->second.actors.front().statistics.dead) return false;
            const auto& saved = record->second.actors.front();
            if (std::none_of(offered.actors.begin(), offered.actors.end(),
                    [&](const auto& actor) { return actor == saved; })) return false;
            if (std::any_of(mBindings.begin(), mBindings.end(),
                    [&](const auto& binding) { return binding.second == request.id; })
                || std::any_of(mAdoptions.begin(), mAdoptions.end(),
                    [&](const auto& entry) { return entry.second.request.id == request.id; })) return false;
            // Do not turn another native actor or a same-base local actor into
            // an archive actor. Native creation must have supplied a new ref.
            if (std::any_of(current.actors.begin(), current.actors.end(), [&](const auto& actor) {
                    return actor.contentFile == -1 && (actor.reference == request.nativeRef
                        || canonicalCellId(actor.baseId) == canonicalCellId(saved.baseId));
                })) return false;
            mAdoptions.emplace(source, Adoption{request, now, false});
            return true;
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

        DynamicNpcBindings bindingsFor(RemotePlayerId owner, const NpcBatch& batch,
            const DynamicNpcSavedHints& hints = {}, std::string_view world = {}) const
        {
            DynamicNpcBindings result{batch.sequence, batch.cell, {}};
            if (!owner || !validNpcBatch(batch)) return result;
            for (const auto& actor : batch.actors)
            {
                if (!durableGeneratedNpc(actor)) continue;
                const auto id = boundId(owner, actor.reference);
                if (!id) continue;
                const auto hint = hints.find(actor.reference);
                if (hint != hints.end() && (hint->second.id != *id || hint->second.world != world)) continue;
                const auto record = records.find(*id);
                if (record == records.end() || !record->second.complete || record->second.cell != batch.cell
                    || !validDynamicNpcRecord(record->second)
                    || canonicalCellId(record->second.actors.front().baseId) != canonicalCellId(actor.baseId))
                    continue;
                result.ids.emplace(actor.reference, *id);
            }
            return result;
        }

        bool observe(RemotePlayerId owner, const NpcBatch& batch,
            std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now(),
            const DynamicNpcSavedHints& hints = {}, std::string_view world = {})
        {
            if (!owner || !validDynamicNpcSavedHints(batch, hints)) return false;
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
                const Source key{owner, source.reference};
                // A reference newly identified as temporary must not leave a recoverable old record.
                if (source.summoned)
                {
                    if (const auto binding = mBindings.find(key); binding != mBindings.end())
                    {
                        auto& record = records.at(binding->second);
                        if (record.complete) { record.complete = false; changed = true; }
                        mBindings.erase(binding); mLastObserved.erase(key); mAdoptions.erase(key);
                    }
                    continue;
                }
                if (!durableGeneratedNpc(source)) continue;
                auto binding = mBindings.find(key);
                const auto hint = hints.find(source.reference);
                if (hint != hints.end())
                {
                    if (world.empty() || hint->second.world != world) continue;
                    if (binding != mBindings.end() && binding->second != hint->second.id) continue;
                    if (binding == mBindings.end())
                    {
                        const auto saved = records.find(hint->second.id);
                        if (saved == records.end() || saved->second.cell != batch.cell || !saved->second.complete
                            || !validDynamicNpcRecord(saved->second)
                            || !dynamicNpcCheckpointMatches(source, saved->second.actors.front())
                            || mAdoptions.contains(key)
                            || std::any_of(mBindings.begin(), mBindings.end(), [&](const auto& entry) {
                                return entry.second == hint->second.id;
                            })
                            || std::any_of(mAdoptions.begin(), mAdoptions.end(), [&](const auto& entry) {
                                return entry.second.request.id == hint->second.id;
                            })) continue;
                        binding = mBindings.emplace(key, hint->second.id).first;
                        owned.insert(hint->second.id);
                    }
                }
                const auto adoption = mAdoptions.find(key);
                if (adoption != mAdoptions.end())
                {
                    auto& reserved = adoption->second;
                    const auto saved = records.find(reserved.request.id);
                    if (now < reserved.refreshed || now - reserved.refreshed >= dynamicNpcAdoptionTimeout
                        || batch.cell != reserved.request.cell || saved == records.end()
                        || !validDynamicNpcRecord(saved->second)
                        || canonicalCellId(saved->second.actors.front().baseId) != canonicalCellId(source.baseId))
                        continue;
                    if (!reserved.committed)
                    {
                        if (source.statistics.dead || !dynamicNpcCheckpointMatches(source, saved->second.actors.front()))
                            continue;
                        binding = mBindings.emplace(key, reserved.request.id).first;
                        reserved.committed = true;
                    }
                    reserved.refreshed = now;
                }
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
                    actor.motionSpeed = 1.f; actor.grounded = false; actor.companion = false;
                    NpcBatch record{id, batch.cell, {std::move(actor)}, true};
                    if (!validDynamicNpcRecord(record)) continue;
                    records.emplace(id, std::move(record));
                    mBindings.emplace(key, id);
                    mLastObserved.insert_or_assign(key, now);
                    changed = true;
                    continue;
                }
                auto& record = records.at(binding->second);
                if (canonicalCellId(record.actors.front().baseId) != canonicalCellId(source.baseId))
                {
                    if (record.complete) { record.complete = false; changed = true; }
                    continue;
                }
                mLastObserved.insert_or_assign(key, now);
                auto actor = source;
                actor.reference = binding->second;
                actor.targetPlayer = 0; actor.combat = {}; actor.motion = MotionGroup::Idle;
                actor.motionSpeed = 1.f; actor.grounded = false; actor.companion = false;
                NpcBatch next{binding->second, batch.cell, {std::move(actor)}, true};
                if (validDynamicNpcRecord(next) && (record.cell != next.cell || !record.complete || record.actors != next.actors))
                { record = std::move(next); changed = true; }
            }
            if (batch.complete)
                for (const auto& [key, id] : mBindings)
                {
                    if (key.first != owner) continue;
                    auto& record = records.at(id);
                    if (record.cell != batch.cell || !record.complete || mAdoptions.contains(key)) continue;
                    if (std::none_of(batch.actors.begin(), batch.actors.end(), [&](const auto& actor) {
                        return durableGeneratedNpc(actor) && actor.reference == key.second;
                    }))
                    { record.complete = false; changed = true; }
                }
            return changed;
        }
    };
}
