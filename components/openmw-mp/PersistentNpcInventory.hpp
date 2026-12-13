#pragma once
#include <components/openmw-mp/ContainerSnapshot.hpp>
#include <components/openmw-mp/Packets/Player/PlayerSnapshot.hpp>
#include <map>
#include <array>
#include <set>

namespace mwmp
{
    // Offline native evidence, never authority to grant an item or equip it.
    inline constexpr unsigned npcEquipmentSlots = 19;
    inline constexpr unsigned maxNpcInventoryRecords = 2048;
    inline constexpr unsigned maxNpcInventoryRecordBytes = 8192;
    struct NpcInventoryEvidence
    {
        PlayerCell cell;
        std::int32_t contentFile = -1;
        std::uint32_t reference = 0;
        std::string base;
        ContainerSnapshot contents;
        bool equipmentKnown = false;
        std::array<std::string, npcEquipmentSlots> equipment{};
        bool operator==(const NpcInventoryEvidence&) const = default;
    };
    using NpcInventoryKey = std::pair<std::int32_t, std::uint32_t>;
    using PersistentNpcInventories = std::map<NpcInventoryKey, NpcInventoryEvidence>;

    inline NpcInventoryKey npcInventoryKey(const NpcInventoryEvidence& v) { return {v.contentFile, v.reference}; }
    inline bool validNpcInventoryEvidence(const NpcInventoryEvidence& v)
    {
        if (!validCell(v.cell) || v.cell.kind == CellKind::Unavailable || v.contentFile < 0
            || v.contentFile >= 1000 || !v.reference || v.base.empty() || v.base.size() > 128
            || v.base.find('\0') != std::string::npos || !v.contents.present
            || !validContainerSnapshot(v.contents)) return false;
        std::map<std::string, unsigned> used;
        for (const auto& key : v.equipment)
        {
            if (key.empty()) continue;
            const auto found = v.contents.items.find(key);
            if (!v.equipmentKnown || found == v.contents.items.end() || ++used[key] > found->second) return false;
        }
        return true;
    }

    // Recovery is a separate operation from live evidence. The plan is pure:
    // native item/slot compatibility and the server's authority must still be checked
    // before applying any delta to an actual actor.
    struct NpcInventoryRecoveryPlan
    {
        ContainerDelta delta;
        bool equipmentChanged = false;
        std::array<std::string, npcEquipmentSlots> equipment{};
    };
    inline std::optional<NpcInventoryRecoveryPlan> planNpcInventoryRecovery(
        const NpcInventoryEvidence& local, const NpcInventoryEvidence& saved)
    {
        if (!validNpcInventoryEvidence(local) || !validNpcInventoryEvidence(saved)
            || npcInventoryKey(local) != npcInventoryKey(saved) || local.cell != saved.cell
            || canonicalCellId(local.base) != canonicalCellId(saved.base)
            || local.equipmentKnown != saved.equipmentKnown) return std::nullopt;
        auto delta = planContainerDelta(local.contents, saved.contents);
        if (!delta) return std::nullopt;
        return NpcInventoryRecoveryPlan{std::move(*delta), local.equipment != saved.equipment, saved.equipment};
    }

    // Until native recovery is available, a recovered record is immutable
    // until the authoritative client actually observes its saved state.
    // Unknown or mismatching observations must never replace the checkpoint.
    struct NpcInventoryRecoveryFence
    {
        std::set<NpcInventoryKey> pending;
        void reset(const PersistentNpcInventories& archive)
        {
            pending.clear();
            for (const auto& [key, value] : archive)
                pending.insert(key);
        }
        bool confirm(const PersistentNpcInventories& archive, const NpcInventoryEvidence& observed)
        {
            const auto key = npcInventoryKey(observed);
            if (!validNpcInventoryEvidence(observed)) return false;
            if (!pending.contains(key)) return true;
            const auto saved = archive.find(key);
            if (saved == archive.end()) return false;
            const auto plan = planNpcInventoryRecovery(observed, saved->second);
            if (!plan || !plan->delta.empty() || plan->equipmentChanged) return false;
            pending.erase(key);
            return true;
        }
    };

    // Disk uses its existing inventory tag. Live evidence is a client-only
    // NPC snapshot extension: sequence zero is forbidden for ordinary snapshots.
    inline constexpr std::uint32_t npcInventoryEvidenceMarker = 0;
    inline bool writeNpcInventoryEvidence(RakNet::BitStream& out, RakNet::RakNetGUID diskGuid,
        const NpcInventoryEvidence& v, bool live = false)
    {
        if (!validNpcInventoryEvidence(v)) return false;
        out.Write(static_cast<unsigned char>(live ? ID_MT_NPC_SNAPSHOT : ID_MT_PLAYER_INVENTORY)); out.Write(diskGuid);
        if (live) out.Write(npcInventoryEvidenceMarker);
        writeCell(out, v.cell); out.Write(v.contentFile); out.Write(v.reference); writeAppearanceId(out, v.base);
        out.Write(static_cast<std::uint8_t>(v.contents.items.size()));
        for (const auto& [key, count] : v.contents.items)
        { writeAppearanceId(out, key); out.Write(count); }
        out.Write(static_cast<std::uint8_t>(v.equipmentKnown));
        if (v.equipmentKnown)
            for (const auto& key : v.equipment) writeAppearanceId(out, key);
        return out.GetNumberOfBytesUsed() <= maxNpcInventoryRecordBytes;
    }

    inline bool readNpcInventoryEvidence(RakNet::BitStream& in, NpcInventoryEvidence& result)
    {
        NpcInventoryEvidence v;
        std::uint8_t count{}, known{};
        if (!readCell(in, v.cell) || !in.Read(v.contentFile) || !in.Read(v.reference)
            || !readAppearanceId(in, v.base) || !in.Read(count) || count > maxContainerEntries) return false;
        v.contents.present = true;
        for (unsigned i = 0; i < count; ++i)
        {
            std::string key; std::uint32_t amount{};
            if (!readAppearanceId(in, key) || !in.Read(amount) || !v.contents.items.emplace(std::move(key), amount).second)
                return false;
        }
        if (!in.Read(known) || known > 1) return false;
        v.equipmentKnown = known != 0;
        if (v.equipmentKnown)
            for (auto& key : v.equipment) if (!readAppearanceId(in, key)) return false;
        if (in.GetNumberOfUnreadBits() || !validNpcInventoryEvidence(v)) return false;
        result = std::move(v);
        return true;
    }
}
