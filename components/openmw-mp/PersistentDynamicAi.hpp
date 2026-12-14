#pragma once
#include <components/openmw-mp/PersistentDynamicNpcs.hpp>
#include <array>
#include <cmath>

namespace mwmp
{
    // Only portable, target-free native packages are supported. RefNums,
    // combat targets, pathfinder internals and script objects never cross peers.
    inline constexpr std::uint8_t dynamicNpcAiObservationSubtype = 248;
    inline constexpr std::uint8_t dynamicNpcAiRecoverySubtype = 247;
    inline constexpr unsigned maxDynamicAiPackages = 16;
    inline constexpr unsigned maxDynamicAiPacketBytes = 2048;
    enum class DynamicAiKind : std::uint8_t { Wander = 0, Travel = 1 };
    struct DynamicAiPackage
    {
        DynamicAiKind kind = DynamicAiKind::Wander;
        bool repeat = false, initialPosition = false;
        std::array<float, 3> position{};
        std::int16_t distance = 0, duration = 0;
        std::uint8_t timeOfDay = 0;
        std::array<std::uint8_t, 8> idle{};
        float remaining = 0.f;
        bool operator==(const DynamicAiPackage&) const = default;
    };
    using DynamicAiSequence = std::vector<DynamicAiPackage>;
    inline bool validDynamicAiSequence(const DynamicAiSequence& packages)
    {
        if (packages.size() > maxDynamicAiPackages) return false;
        for (const auto& p : packages)
        {
            for (float v : p.position)
                if (!std::isfinite(v) || std::abs(v) > 1e8f) return false;
            if (p.kind == DynamicAiKind::Travel)
            {
                if (p.initialPosition || p.distance || p.duration || p.timeOfDay || p.remaining != 0.f
                    || p.idle != std::array<std::uint8_t, 8>{}) return false;
            }
            else if (p.kind == DynamicAiKind::Wander)
            {
                if (p.distance < 0 || p.duration < 0 || p.timeOfDay > 23
                    || !std::isfinite(p.remaining) || p.remaining < 0.f || p.remaining > 32767.f
                    || (!p.initialPosition && p.position != std::array<float, 3>{})) return false;
            }
            else return false;
        }
        return true;
    }
    struct DynamicAiCheckpoint
    {
        std::uint32_t id = 0;
        PlayerCell cell;
        std::string base;
        DynamicAiSequence packages;
        bool known = true; // false invalidates a previously supported checkpoint
        bool operator==(const DynamicAiCheckpoint&) const = default;
    };
    using PersistentDynamicAi = std::map<std::uint32_t, DynamicAiCheckpoint>;
    inline bool validDynamicAiCheckpoint(const DynamicAiCheckpoint& v)
    {
        return v.id >= 2 && validCell(v.cell) && v.cell.kind != CellKind::Unavailable
            && !v.base.empty() && v.base.size() <= 128 && v.base.find('\0') == std::string::npos
            && (v.known || v.packages.empty()) && validDynamicAiSequence(v.packages);
    }
    inline bool dynamicAiMatches(const DynamicAiCheckpoint& v, const NpcBatch& record)
    {
        return validDynamicAiCheckpoint(v) && validDynamicNpcRecord(record) && record.sequence == v.id
            && canonicalCellId(v.base) == canonicalCellId(record.actors.front().baseId);
    }
    inline bool validDynamicAiArchive(const PersistentDynamicAi& entries, const PersistentDynamicNpcs& records)
    {
        if (entries.size() > maxDynamicNpcRecords) return false;
        for (const auto& [id, v] : entries)
        {
            const auto it = records.find(id);
            if (id != v.id || !v.known || it == records.end() || !dynamicAiMatches(v, it->second)) return false;
        }
        return true;
    }
    struct DynamicAiMessage
    {
        DynamicAiCheckpoint state;
        std::uint32_t visit = 0, sequence = 0, nativeRef = 0;
    };
    // Disk uses a separate inventory-record subtype; live direction is
    // determined by the outer subtype and authenticated transport sender.
    inline bool writeDynamicAi(RakNet::BitStream& out, RakNet::RakNetGUID sender,
        const DynamicAiMessage& v, bool recovery = false, bool disk = false)
    {
        if (!validDynamicAiCheckpoint(v.state) || ((disk || recovery) && !v.state.known)
            || (!disk && (!v.visit || !v.sequence || !v.nativeRef))) return false;
        out.Write(static_cast<unsigned char>(disk ? ID_MT_PLAYER_INVENTORY : ID_MT_NPC_SNAPSHOT));
        out.Write(sender);
        if (!disk) out.Write(dynamicNpcRecoveryMarker);
        out.Write(recovery ? dynamicNpcAiRecoverySubtype : dynamicNpcAiObservationSubtype);
        if (!disk) { out.Write(v.visit); out.Write(v.sequence); out.Write(v.nativeRef); }
        out.Write(v.state.id); writeCell(out, v.state.cell); writeAppearanceId(out, v.state.base);
        out.Write(static_cast<std::uint8_t>(v.state.known));
        out.Write(static_cast<std::uint8_t>(v.state.packages.size()));
        for (const auto& p : v.state.packages)
        {
            out.Write(static_cast<std::uint8_t>(p.kind));
            out.Write(static_cast<std::uint8_t>(p.repeat)); out.Write(static_cast<std::uint8_t>(p.initialPosition));
            for (float x : p.position) out.Write(x);
            out.Write(p.distance); out.Write(p.duration); out.Write(p.timeOfDay);
            for (auto idle : p.idle) out.Write(idle);
            out.Write(p.remaining);
        }
        return out.GetNumberOfBytesUsed() <= maxDynamicAiPacketBytes;
    }
    inline bool readDynamicAi(RakNet::BitStream& in, DynamicAiMessage& result, bool disk = false)
    {
        DynamicAiMessage v;
        std::uint8_t known{}, count{};
        if ((!disk && (!in.Read(v.visit) || !in.Read(v.sequence) || !in.Read(v.nativeRef)
                || !v.visit || !v.sequence || !v.nativeRef))
            || !in.Read(v.state.id) || !readCell(in, v.state.cell) || !readAppearanceId(in, v.state.base)
            || !in.Read(known) || known > 1 || (disk && !known)
            || !in.Read(count) || count > maxDynamicAiPackages) return false;
        v.state.known = known != 0;
        for (unsigned i = 0; i < count; ++i)
        {
            DynamicAiPackage p;
            std::uint8_t kind{}, repeat{}, initial{};
            if (!in.Read(kind) || kind > 1 || !in.Read(repeat) || repeat > 1
                || !in.Read(initial) || initial > 1) return false;
            p.kind = static_cast<DynamicAiKind>(kind); p.repeat = repeat != 0; p.initialPosition = initial != 0;
            for (float& x : p.position) if (!in.Read(x)) return false;
            if (!in.Read(p.distance) || !in.Read(p.duration) || !in.Read(p.timeOfDay)) return false;
            for (auto& idle : p.idle) if (!in.Read(idle)) return false;
            if (!in.Read(p.remaining)) return false;
            v.state.packages.push_back(p);
        }
        if (in.GetNumberOfUnreadBits() || !validDynamicAiCheckpoint(v.state)) return false;
        result = std::move(v);
        return true;
    }
}
