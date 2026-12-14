#pragma once
#include <components/openmw-mp/PersistentDynamicNpcs.hpp>
#include <components/openmw-mp/PersistentNpcInventory.hpp>

namespace mwmp
{
    // Generated IDs have a separate namespace and never enter static NPC
    // inventory or loot receipts. On disk reference is the permanent ID;
    // on the wire reference is the authenticated publisher's native RefNum.
    inline constexpr std::uint8_t dynamicNpcInventorySubtype = 251;
    inline constexpr std::uint8_t dynamicNpcInventoryOfferSubtype = 250;
    using PersistentDynamicInventories = std::map<std::uint32_t, NpcInventoryEvidence>;
    struct DynamicNpcInventory
    {
        std::uint32_t id = 0;
        NpcInventoryEvidence value;
        std::uint32_t visit = 0, sequence = 0; // live only; disk records retain the v16 format
        std::uint32_t appliedOffer = 0; // exact recovery observation acknowledged by resulting evidence
    };
    struct DynamicNpcInventoryOffer
    {
        std::uint32_t id = 0;
        NpcInventoryRecoveryOffer value;
        std::uint32_t visit = 0, sequence = 0;
    };

    inline bool validDynamicInventory(const DynamicNpcInventory& v)
    {
        return v.id >= 2 && validNpcInventoryEvidence(v.value, true);
    }
    inline bool dynamicInventoryBelongs(const NpcInventoryEvidence& v, const NpcBatch& record)
    {
        return validNpcInventoryEvidence(v, true) && validDynamicNpcRecord(record)
            && canonicalCellId(v.base) == canonicalCellId(record.actors.front().baseId);
    }
    inline bool validDynamicInventoryArchive(const PersistentDynamicInventories& inventories,
        const PersistentDynamicNpcs& records)
    {
        if (inventories.size() > maxDynamicNpcRecords) return false;
        for (const auto& [id, value] : inventories)
        {
            const auto record = records.find(id);
            if (value.reference != id || record == records.end()
                || !dynamicInventoryBelongs(value, record->second)) return false;
        }
        return true;
    }
    // Durable last recovery receipt, not a live grant. Never persist a
    // connection GUID, visit token or pending native mutation.
    inline constexpr std::uint8_t dynamicNpcRecoveryReceiptSubtype = 246;
    struct DynamicNpcRecoveryReceipt
    {
        std::uint32_t revision = 0;
        NpcInventoryEvidence result;
        bool operator==(const DynamicNpcRecoveryReceipt&) const = default;
    };
    using DynamicNpcRecoveryReceipts = std::map<std::uint32_t, DynamicNpcRecoveryReceipt>;
    inline bool validDynamicRecoveryReceipts(const DynamicNpcRecoveryReceipts& receipts,
        const PersistentDynamicInventories& inventories, const PersistentDynamicNpcs& records)
    {
        if (receipts.size() > maxDynamicNpcRecords) return false;
        for (const auto& [id, receipt] : receipts)
        {
            const auto actor = records.find(id);
            if (!receipt.revision || receipt.result.reference != id || !inventories.contains(id)
                || actor == records.end() || !dynamicInventoryBelongs(receipt.result, actor->second)) return false;
        }
        return true;
    }
    inline bool writeDynamicRecoveryReceipt(RakNet::BitStream& out, RakNet::RakNetGUID diskGuid,
        std::uint32_t id, const DynamicNpcRecoveryReceipt& receipt)
    {
        if (id < 2 || !receipt.revision || receipt.result.reference != id
            || !validNpcInventoryEvidence(receipt.result, true)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_PLAYER_INVENTORY)); out.Write(diskGuid);
        out.Write(dynamicNpcRecoveryReceiptSubtype); out.Write(id); out.Write(receipt.revision);
        return writeNpcInventoryPayload(out, receipt.result, true)
            && out.GetNumberOfBytesUsed() <= maxNpcInventoryRecordBytes;
    }
    inline bool readDynamicRecoveryReceipt(RakNet::BitStream& in, std::uint32_t& id, DynamicNpcRecoveryReceipt& result)
    {
        DynamicNpcRecoveryReceipt receipt;
        std::uint32_t key{};
        if (!in.Read(key) || key < 2 || !in.Read(receipt.revision) || !receipt.revision
            || !readNpcInventoryPayload(in, receipt.result, true) || receipt.result.reference != key
            || in.GetNumberOfUnreadBits()) return false;
        id = key; result = std::move(receipt); return true;
    }
    inline bool writeDynamicInventory(RakNet::BitStream& out, RakNet::RakNetGUID sender,
        const DynamicNpcInventory& v, bool disk = false)
    {
        if (!validDynamicInventory(v) || (disk ? v.id != v.value.reference : !v.visit || !v.sequence
            || v.appliedOffer >= v.sequence)) return false;
        out.Write(static_cast<unsigned char>(disk ? ID_MT_PLAYER_INVENTORY : ID_MT_NPC_SNAPSHOT));
        out.Write(sender);
        if (!disk) out.Write(dynamicNpcRecoveryMarker);
        out.Write(dynamicNpcInventorySubtype);
        out.Write(v.id);
        if (!disk) { out.Write(v.visit); out.Write(v.sequence); out.Write(v.appliedOffer); }
        return writeNpcInventoryPayload(out, v.value, true)
            && out.GetNumberOfBytesUsed() <= maxNpcInventoryRecordBytes;
    }
    inline bool readDynamicInventory(RakNet::BitStream& in, DynamicNpcInventory& result, bool disk = false)
    {
        DynamicNpcInventory v;
        if (!in.Read(v.id) || (!disk && (!in.Read(v.visit) || !in.Read(v.sequence) || !in.Read(v.appliedOffer)
            || !v.visit || !v.sequence || v.appliedOffer >= v.sequence))
            || !readNpcInventoryPayload(in, v.value, true)
            || in.GetNumberOfUnreadBits() || !validDynamicInventory(v)) return false;
        result = std::move(v);
        return true;
    }
    // Reliable delivery does not make an old observation current. Bind the
    // monotonic sequence to the authenticated session and current cell visit.
    inline bool freshDynamicInventoryObservation(const DynamicNpcInventory& v,
        std::uint32_t currentVisit, std::uint32_t previousSequence)
    {
        return v.visit && v.visit == currentVisit && v.sequence > previousSequence;
    }
    // A recovery transaction may only consume the exact observation that
    // produced its plan. Retrying after a new observation requires a new offer.
    inline bool dynamicInventoryOfferMatches(const DynamicNpcInventoryOffer& offer, const DynamicNpcInventory& sent)
    {
        return offer.id == sent.id && offer.visit && offer.visit == sent.visit
            && offer.sequence && offer.sequence == sent.sequence && offer.value.expected == sent.value;
    }
    inline bool dynamicInventoryCommitMatches(const DynamicNpcInventoryOffer& offer, const DynamicNpcInventory& actual)
    {
        return offer.id == actual.id && offer.visit && offer.visit == actual.visit
            && offer.sequence && offer.sequence == actual.appliedOffer
            && actual.sequence > offer.sequence && offer.value.target == actual.value;
    }
    inline bool writeDynamicInventoryOffer(RakNet::BitStream& out, RakNet::RakNetGUID server,
        const DynamicNpcInventoryOffer& v)
    {
        if (v.id < 2 || !v.visit || !v.sequence || !planNpcInventoryRecovery(v.value.expected, v.value.target, true)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_NPC_SNAPSHOT)); out.Write(server);
        out.Write(dynamicNpcRecoveryMarker); out.Write(dynamicNpcInventoryOfferSubtype); out.Write(v.id);
        out.Write(v.visit); out.Write(v.sequence);
        return writeNpcInventoryPayload(out, v.value.expected, true)
            && writeNpcInventoryPayload(out, v.value.target, true)
            && out.GetNumberOfBytesUsed() <= maxNpcInventoryOfferBytes;
    }
    inline bool readDynamicInventoryOffer(RakNet::BitStream& in, DynamicNpcInventoryOffer& result)
    {
        DynamicNpcInventoryOffer v;
        if (!in.Read(v.id) || v.id < 2 || !in.Read(v.visit) || !v.visit || !in.Read(v.sequence) || !v.sequence
            || !readNpcInventoryPayload(in, v.value.expected, true)
            || !readNpcInventoryPayload(in, v.value.target, true) || in.GetNumberOfUnreadBits()
            || !planNpcInventoryRecovery(v.value.expected, v.value.target, true)) return false;
        result = std::move(v);
        return true;
    }

    // Return a target in the *current* native namespace. Retain the checkpoint
    // across cell changes; its location is historical evidence, not identity.
    inline std::optional<NpcInventoryEvidence> dynamicInventoryTarget(const NpcInventoryEvidence& saved,
        const NpcInventoryEvidence& observed, std::uint32_t id)
    {
        if (id < 2 || saved.reference != id || !validNpcInventoryEvidence(saved, true)
            || !validNpcInventoryEvidence(observed, true)
            || canonicalCellId(saved.base) != canonicalCellId(observed.base)) return std::nullopt;
        auto target = saved;
        target.reference = observed.reference;
        target.cell = observed.cell;
        if (!planNpcInventoryRecovery(observed, target, true)) return std::nullopt;
        return target;
    }
}
