#pragma once
#include <components/openmw-mp/Packets/Worldstate/WorldSync.hpp>
#include <components/openmw-mp/Packets/Worldstate/RegionalWeather.hpp>
#include <components/openmw-mp/Packets/Worldstate/GlobalSync.hpp>
#include <components/openmw-mp/Packets/Worldstate/CellProgress.hpp>
#include <components/openmw-mp/QuestAuthority.hpp>
#include <components/openmw-mp/CoopParty.hpp>
#include <components/openmw-mp/Packets/Player/CoopParty.hpp>
#include <components/openmw-mp/Packets/Object/ContainerTransfer.hpp>
#include <components/openmw-mp/Packets/Player/PlayerJournal.hpp>
#include <components/openmw-mp/PersistentNpcs.hpp>
#include <components/openmw-mp/PersistentDynamicInventory.hpp>
#include <components/openmw-mp/PersistentDynamicAi.hpp>
#include <components/openmw-mp/PersistentNpcInventory.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <string_view>
#include <iterator>
#include <limits>

namespace mwmp
{
    using TransferReceiptKey = std::pair<RemotePlayerId, std::uint32_t>;
    using TransferReceiptHistory = std::map<TransferReceiptKey, TransferReceipt>;
    inline TransferReceiptKey receiptKey(const ContainerTransfer& request) { return {request.origin, request.sequence}; }

    inline bool newerTransferSequence(const TransferReceiptHistory& history, const ContainerTransfer& request)
    {
        const auto next = history.upper_bound({request.origin, std::numeric_limits<std::uint32_t>::max()});
        if (next == history.begin()) return true;
        const auto last = std::prev(next);
        return last->first.first != request.origin || last->first.second < request.sequence;
    }

    struct PersistentWorld
    {
        SharedWorld world;
        RegionalWeather weather;
        GlobalCheckpoint globals;
        CellProgressMap cells;
        PersistentQuests quests;
        // The original transport number is an idempotency key only. No live
        // sessions, inventory grants, timestamps or leases are restored.
        TransferReceiptHistory receipts;
        PersistentNpcCells npcs;
        PersistentNpcInventories npcInventories;
        PersistentDynamicNpcs dynamicNpcs;
        PersistentDynamicInventories dynamicInventories;
        PersistentDynamicAi dynamicAi;
        DynamicNpcRecoveryReceipts dynamicRecoveryReceipts;
        PersistentPartyArchives partyArchives;
        PartyIdentities partyIdentities;
        PersistentPartyRosters partyRosters;
        PersistentPartyWaypoints partyWaypoints;
    };
    inline bool validWaypointArchives(const PersistentWorld& state)
    {
        if (state.partyWaypoints.size() > maxPersistentParties) return false;
        for (const auto& [id, book] : state.partyWaypoints)
            if (!state.partyRosters.contains(id) || !book.valid()) return false;
        return true;
    }
    // The disk representation is still split into backwards-readable records.
    // Validate the related components as one actor archive at both boundaries.
    inline bool validUnifiedDynamicArchive(const PersistentWorld& state)
    {
        if (state.dynamicNpcs.size() > maxDynamicNpcRecords) return false;
        for (const auto& [id, record] : state.dynamicNpcs)
            if (id != record.sequence || !validDynamicNpcRecord(record)) return false;
        return validDynamicInventoryArchive(state.dynamicInventories, state.dynamicNpcs)
            && validDynamicAiArchive(state.dynamicAi, state.dynamicNpcs)
            && validDynamicRecoveryReceipts(state.dynamicRecoveryReceipts, state.dynamicInventories, state.dynamicNpcs);
    }
    using WorldStorageBytes = std::vector<unsigned char>;
    inline constexpr std::string_view worldStorageMagic = "MTWORLD1";
    inline constexpr std::uint32_t worldStorageVersion = 24;
    inline constexpr unsigned maxTransferReceipts = 16384;
    inline constexpr unsigned legacyMaxTransferReceipts = 4096;
    inline constexpr std::size_t maxWorldStorageBytes = 24u * 1024u * 1024u;
    inline constexpr unsigned maxStorageRecordBytes = std::max<unsigned>(maxJournalPacketBytes, maxNpcPacketBytes);
    enum class WorldStorageStatus { Missing, Valid, Invalid, WrongIdentity, UnsupportedVersion };

    inline bool validWorldStorageId(std::string_view id)
    {
        if (id.empty() || id.size() > 128) return false;
        for (unsigned char c : id)
            if (c < 33 || c > 126) return false;
        return true;
    }
    inline void storageU32(WorldStorageBytes& out, std::uint32_t value)
    {
        for (unsigned i = 0; i < 4; ++i) out.push_back(static_cast<unsigned char>(value >> (i * 8)));
    }
    inline bool storageReadU32(const WorldStorageBytes& in, std::size_t& pos, std::uint32_t& value)
    {
        if (pos > in.size() || in.size() - pos < 4) return false;
        value = 0;
        for (unsigned i = 0; i < 4; ++i) value |= static_cast<std::uint32_t>(in[pos++]) << (i * 8);
        return true;
    }
    inline std::uint32_t worldStorageChecksum(const WorldStorageBytes& bytes, std::size_t end)
    {
        std::uint32_t hash = 2166136261u;
        for (std::size_t i = 0; i < end; ++i) { hash ^= bytes[i]; hash *= 16777619u; }
        return hash; // accidental corruption detection, not a cryptographic signature
    }
    inline bool appendStoragePacket(WorldStorageBytes& out, RakNet::BitStream& packet)
    {
        const auto count = packet.GetNumberOfBytesUsed();
        if (!count || count > maxStorageRecordBytes || out.size() + count + 8 > maxWorldStorageBytes) return false;
        storageU32(out, count);
        out.insert(out.end(), packet.GetData(), packet.GetData() + count);
        return true;
    }
    inline bool encodePersistentWorld(const PersistentWorld& state, std::string_view identity, WorldStorageBytes& result)
    {
        if (!validWorldStorageId(identity) || state.weather.size() > maxWeatherRegions || state.cells.size() > maxProgressCells
            || state.quests.size() > maxAuthorityQuests || state.receipts.size() > maxTransferReceipts
            || state.npcs.size() > maxPersistentNpcCells || state.npcInventories.size() > maxNpcInventoryRecords
            || !validUnifiedDynamicArchive(state) || !validPartyArchives(state.partyArchives)
            || !validPartyDirectory(state.partyIdentities, state.partyRosters, state.partyArchives) || !validWaypointArchives(state)) return false;
        WorldStorageBytes out(worldStorageMagic.begin(), worldStorageMagic.end());
        storageU32(out, worldStorageVersion);
        storageU32(out, static_cast<std::uint32_t>(identity.size()));
        out.insert(out.end(), identity.begin(), identity.end());
        std::size_t partyRecords = state.partyArchives.size() + state.partyIdentities.size() + state.partyRosters.size() + state.partyWaypoints.size();
        for (const auto& [id, quests] : state.partyArchives) partyRecords += quests.size();
        storageU32(out, static_cast<std::uint32_t>(partyRecords + state.weather.size() + state.cells.size() + state.quests.size() + state.receipts.size()
             + state.npcs.size() + state.npcInventories.size() + state.dynamicNpcs.size()
            + state.dynamicInventories.size() + state.dynamicAi.size() + state.dynamicRecoveryReceipts.size()
            + (state.world.revision ? 1 : 0) + (state.globals.revision ? 1 : 0)));
        const RakNet::RakNetGUID diskGuid{};
        if (state.world.revision)
        {
            auto value = state.world; value.owner = 0;
            RakNet::BitStream packet;
            if (!writeSharedWorld(packet, diskGuid, value) || !appendStoragePacket(out, packet)) return false;
        }
        if (state.globals.revision)
        {
            auto value = state.globals; value.owner = 0;
            RakNet::BitStream packet;
            if (!writeGlobals(packet, diskGuid, value) || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, source] : state.weather)
        {
            auto value = source; value.owner = 0;
            RakNet::BitStream packet;
            if (id != value.region || !writeRegionWeather(packet, diskGuid, value) || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [cell, value] : state.cells)
        {
            RakNet::BitStream packet;
            if (cell != value.cell || !writeCellProgress(packet, diskGuid, value) || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, values] : state.quests)
        {
            RakNet::BitStream packet;
            // Journal codec reused exclusively as a disk record, never replayed as a player's journal.
            if (!validPersistentQuest(id, values) || !writeJournal(packet, diskGuid, {1, values})
                || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, quests] : state.partyArchives)
        {
            RakNet::BitStream header;
            header.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); header.Write(diskGuid);
            header.Write(id); header.Write(static_cast<std::uint8_t>(0));
            if (!appendStoragePacket(out, header)) return false;
            for (const auto& [quest, values] : quests)
            {
                RakNet::BitStream packet;
                packet.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); packet.Write(diskGuid);
                packet.Write(id); packet.Write(static_cast<std::uint8_t>(1));
                if (!writeJournal(packet, diskGuid, {1, values}) || !appendStoragePacket(out, packet)) return false;
            }
        }
        for (const auto& [id, identity] : state.partyIdentities)
        {
            RakNet::BitStream packet;
            packet.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); packet.Write(diskGuid);
            packet.Write(id); packet.Write(static_cast<std::uint8_t>(2));
            writeAppearanceId(packet, identity.key); writeAppearanceId(packet, identity.name);
            if (!appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, roster] : state.partyRosters)
        {
            RakNet::BitStream packet;
            packet.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); packet.Write(diskGuid);
            packet.Write(id); packet.Write(static_cast<std::uint8_t>(3));
            packet.Write(roster.leader); packet.Write(static_cast<std::uint8_t>(roster.members.size()));
            for (auto member : roster.members) packet.Write(member);
            if (!appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, book] : state.partyWaypoints)
        {
            RakNet::BitStream packet;
            packet.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); packet.Write(diskGuid);
            packet.Write(id); packet.Write(static_cast<std::uint8_t>(4));
            if (!writeWaypointBook(packet, book) || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [key, receipt] : state.receipts)
        {
            RakNet::BitStream packet;
            if (key != receiptKey(receipt.request)
                || (receipt.status != TransferStatus::Accepted && receipt.status != TransferStatus::Conflict)
                || !writeTransfer(packet, diskGuid, receipt.status, receipt.request)
                || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [cell, batch] : state.npcs)
        {
            RakNet::BitStream packet;
            if (cell != batch.cell || !validPersistentNpcBatch(batch)
                || !writeNpcBatch(packet, diskGuid, batch) || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [key, evidence] : state.npcInventories)
        {
            RakNet::BitStream packet;
            if (key != npcInventoryKey(evidence) || !writeNpcInventoryEvidence(packet, diskGuid, evidence)
                || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, record] : state.dynamicNpcs)
        {
            RakNet::BitStream packet;
            if (id != record.sequence || !validDynamicNpcRecord(record)
                || !writeNpcBatch(packet, diskGuid, record) || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, evidence] : state.dynamicInventories)
        {
            RakNet::BitStream packet;
            if (!writeDynamicInventory(packet, diskGuid, {id, evidence}, true) || !appendStoragePacket(out, packet))
                return false;
        }
        for (const auto& [id, ai] : state.dynamicAi)
        {
            RakNet::BitStream packet;
            if (!writeDynamicAi(packet, diskGuid, {ai}, false, true) || !appendStoragePacket(out, packet)) return false;
        }
        for (const auto& [id, receipt] : state.dynamicRecoveryReceipts)
        {
            RakNet::BitStream packet;
            if (!writeDynamicRecoveryReceipt(packet, diskGuid, id, receipt) || !appendStoragePacket(out, packet))
                return false;
        }
        storageU32(out, worldStorageChecksum(out, out.size()));
        result = std::move(out); return true;
    }

    inline WorldStorageStatus decodePersistentWorld(WorldStorageBytes& bytes, std::string_view identity, PersistentWorld& result)
    {
        using Status = WorldStorageStatus;
        if (!validWorldStorageId(identity) || bytes.size() < worldStorageMagic.size() + 16
            || bytes.size() > maxWorldStorageBytes
            || !std::equal(worldStorageMagic.begin(), worldStorageMagic.end(), bytes.begin())) return Status::Invalid;
        const auto end = bytes.size() - 4;
        std::size_t checksumPos = end;
        std::uint32_t checksum{};
        if (!storageReadU32(bytes, checksumPos, checksum) || checksum != worldStorageChecksum(bytes, end)) return Status::Invalid;
        std::size_t pos = worldStorageMagic.size();
        std::uint32_t version{}, idLength{}, count{};
        if (!storageReadU32(bytes, pos, version)) return Status::Invalid;
        if (version < 1 || version > worldStorageVersion) return Status::UnsupportedVersion;
        if (!storageReadU32(bytes, pos, idLength) || !idLength || idLength > 128 || pos > end || idLength > end - pos)
            return Status::Invalid;
        const std::string_view stored(reinterpret_cast<const char*>(bytes.data() + pos), idLength);
        if (!validWorldStorageId(stored)) return Status::Invalid;
        if (stored != identity) return Status::WrongIdentity;
        pos += idLength;
        const auto limit = maxWeatherRegions + maxProgressCells + 2 + (version >= 2 ? maxAuthorityQuests : 0)
            + (version >= 8 ? maxTransferReceipts : version >= 3 ? legacyMaxTransferReceipts : 0)
            + (version >= 9 ? maxPersistentNpcCells : 0) + (version >= 10 ? maxNpcInventoryRecords : 0)
            + (version >= 14 ? maxDynamicNpcRecords : 0) + (version >= 16 ? maxDynamicNpcRecords : 0) + (version >= 17 ? maxDynamicNpcRecords : 0) + (version >= 19 ? maxDynamicNpcRecords : 0)
            + (version >= 21 ? maxPersistentParties * (1 + maxAuthorityQuests) : 0)
            + (version >= 22 ? maxPartyIdentities + maxPersistentParties : 0)
            + (version >= 23 ? maxPersistentParties : 0);
        if (!storageReadU32(bytes, pos, count) || count > limit || pos > end) return Status::Invalid;
        PersistentWorld state;
        const RakNet::RakNetGUID diskGuid{};
        for (unsigned i = 0; i < count; ++i)
        {
            std::uint32_t length{};
            if (!storageReadU32(bytes, pos, length) || !length || length > (version >= 9 ? maxStorageRecordBytes : version >= 2 ? maxJournalPacketBytes : maxCellProgressPacketBytes)
                || pos > end || length > end - pos) return Status::Invalid;
            RakNet::BitStream in(bytes.data() + pos, length, false);
            pos += length;
            unsigned char type{}; RakNet::RakNetGUID guid;
            if (!in.Read(type) || !in.Read(guid) || guid != diskGuid) return Status::Invalid;
            if (type == ID_MT_WORLD_STATE)
            {
                if (length > maxWorldPacketBytes || state.world.revision || !readSharedWorld(in, state.world) || state.world.owner) return Status::Invalid;
            }
            else if (type == ID_MT_GLOBAL_STATE)
            {
                if (length > maxGlobalPacketBytes || state.globals.revision || !readGlobals(in, state.globals) || state.globals.owner) return Status::Invalid;
                if (version < 12 && std::any_of(state.globals.values.begin(), state.globals.values.end(),
                    [](const auto& entry) { return modSharedGlobal(entry.first); })) return Status::Invalid;
            }
            else if (type == ID_MT_REGION_WEATHER_STATE)
            {
                RegionWeatherState v;
                if (length > maxRegionWeatherPacketBytes || state.weather.size() >= maxWeatherRegions || !readRegionWeather(in, v) || v.owner) return Status::Invalid;
                const auto key = v.region;
                if (!state.weather.emplace(key, std::move(v)).second) return Status::Invalid;
            }
            else if (type == ID_MT_CELL_PROGRESS)
            {
                CellProgress v;
                if (length > maxCellProgressPacketBytes || state.cells.size() >= maxProgressCells || !readCellProgress(in, guid, v)) return Status::Invalid;
                const auto key = v.cell;
                if (!state.cells.emplace(key, std::move(v)).second) return Status::Invalid;
            }
            else if (type == ID_MT_PLAYER_JOURNAL && version >= 2)
            {
                PlayerJournal journal;
                if (state.quests.size() >= maxAuthorityQuests || length > maxJournalPacketBytes
                    || !readJournal(in, journal) || journal.revision != 1 || journal.values.quests.size() != 1)
                    return Status::Invalid;
                const auto id = journal.values.quests.begin()->first;
                if (!validPersistentQuest(id, journal.values)
                    || !state.quests.emplace(id, std::move(journal.values)).second) return Status::Invalid;
            }
            else if (type == ID_MT_COOP_PARTY && version >= 21)
            {
                std::uint64_t id{}; std::uint8_t subtype{};
                if (!in.Read(id) || !id || !in.Read(subtype) || subtype > (version >= 23 ? 4 : version >= 22 ? 3 : 1)) return Status::Invalid;
                if (!subtype)
                {
                    if (in.GetNumberOfUnreadBits() || state.partyArchives.size() >= maxPersistentParties
                        || !state.partyArchives.emplace(id, PersistentQuests{}).second) return Status::Invalid;
                }
                else if (subtype == 1)
                {
                    const auto group = state.partyArchives.find(id);
                    unsigned char nested{}; RakNet::RakNetGUID nestedGuid; PlayerJournal journal;
                    if (group == state.partyArchives.end() || group->second.size() >= maxAuthorityQuests
                        || !in.Read(nested) || nested != ID_MT_PLAYER_JOURNAL || !in.Read(nestedGuid)
                        || nestedGuid != diskGuid || !readJournal(in, journal) || journal.revision != 1
                        || journal.values.quests.size() != 1) return Status::Invalid;
                    const auto quest = journal.values.quests.begin()->first;
                    if (!validPersistentQuest(quest, journal.values)
                        || !group->second.emplace(quest, std::move(journal.values)).second) return Status::Invalid;
                }
                else if (subtype == 2)
                {
                    PartyIdentityRecord record;
                    if (state.partyIdentities.size() >= maxPartyIdentities || !readAppearanceId(in, record.key)
                        || !readAppearanceId(in, record.name) || in.GetNumberOfUnreadBits()
                        || !state.partyIdentities.emplace(id, std::move(record)).second) return Status::Invalid;
                }
                else if (subtype == 3)
                {
                    PartyRosterRecord record; std::uint8_t count{};
                    if (state.partyRosters.size() >= maxPersistentParties || !in.Read(record.leader)
                        || !in.Read(count) || count > maxPartyMembers) return Status::Invalid;
                    for (unsigned j = 0; j < count; ++j)
                    { RemotePlayerId member{}; if (!in.Read(member) || !record.members.insert(member).second) return Status::Invalid; }
                    if (in.GetNumberOfUnreadBits() || !state.partyRosters.emplace(id, std::move(record)).second) return Status::Invalid;
                }
                else
                {
                    PartyWaypointBook book;
                    if (state.partyWaypoints.size() >= maxPersistentParties || !readWaypointBook(in, book, version < 24)
                        || in.GetNumberOfUnreadBits() || !state.partyWaypoints.emplace(id, std::move(book)).second) return Status::Invalid;
                }
            }
            else if (type == ID_MT_CONTAINER_TRANSFER && version >= 3)
            {
                TransferReceipt receipt{};
                if (state.receipts.size() >= (version >= 8 ? maxTransferReceipts : legacyMaxTransferReceipts) || length > maxTransferPacketBytes
                    || !readTransfer(in, receipt.status, receipt.request)
                    || (version < 11 && npcLootOp(receipt.request.op))
                    || (receipt.status != TransferStatus::Accepted && receipt.status != TransferStatus::Conflict))
                    return Status::Invalid;
                const auto key = receiptKey(receipt.request);
                if (version < 8)
                {
                    const auto prior = state.receipts.lower_bound({key.first, 0});
                    if (prior != state.receipts.end() && prior->first.first == key.first) return Status::Invalid;
                }
                if (!state.receipts.emplace(key, std::move(receipt)).second) return Status::Invalid;
            }
            else if (type == ID_MT_NPC_SNAPSHOT && version >= 9)
            {
                NpcBatch batch;
                if (length > maxNpcPacketBytes || !readNpcBatch(in, batch)) return Status::Invalid;
                if (batch.sequence != 1)
                {
                    if (version < 14 || state.dynamicNpcs.size() >= maxDynamicNpcRecords
                        || (version < 15 && batch.cell.kind != CellKind::Interior)
                        || !validDynamicNpcRecord(batch)) return Status::Invalid;
                    const auto id = batch.sequence;
                    if (!state.dynamicNpcs.emplace(id, std::move(batch)).second) return Status::Invalid;
                }
                else
                {
                    if (state.npcs.size() >= maxPersistentNpcCells || !validPersistentNpcBatch(batch)
                        || (version < 13 && batch.actors.size() > 32)) return Status::Invalid;
                    const auto cell = batch.cell;
                    if (!state.npcs.emplace(cell, std::move(batch)).second) return Status::Invalid;
                }
            }
            else if (type == ID_MT_PLAYER_INVENTORY && version >= 10)
            {
                const auto offset = in.GetReadOffset();
                std::uint8_t marker{};
                if (!in.Read(marker)) return Status::Invalid;
                if (marker == dynamicNpcRecoveryReceiptSubtype)
                {
                    std::uint32_t id{};
                    DynamicNpcRecoveryReceipt receipt;
                    if (version < 19 || length > maxNpcInventoryRecordBytes
                        || state.dynamicRecoveryReceipts.size() >= maxDynamicNpcRecords
                        || !readDynamicRecoveryReceipt(in, id, receipt)
                        || !state.dynamicRecoveryReceipts.emplace(id, std::move(receipt)).second) return Status::Invalid;
                    continue;
                }
                if (marker == dynamicNpcAiObservationSubtype)
                {
                    DynamicAiMessage entry;
                    if (version < 17 || state.dynamicAi.size() >= maxDynamicNpcRecords
                        || length > maxDynamicAiPacketBytes || !readDynamicAi(in, entry, true, version >= 18, version >= 20)) return Status::Invalid;
                    const auto id = entry.state.id;
                    if (!state.dynamicAi.emplace(id, std::move(entry.state)).second) return Status::Invalid;
                    continue;
                }
                if (marker == dynamicNpcInventorySubtype)
                {
                    DynamicNpcInventory entry;
                    if (version < 16 || state.dynamicInventories.size() >= maxDynamicNpcRecords
                        || length > maxNpcInventoryRecordBytes || !readDynamicInventory(in, entry, true)
                        || entry.id != entry.value.reference
                        || !state.dynamicInventories.emplace(entry.id, std::move(entry.value)).second)
                        return Status::Invalid;
                    continue;
                }
                in.SetReadOffset(offset);
                NpcInventoryEvidence evidence;
                if (state.npcInventories.size() >= maxNpcInventoryRecords || length > maxNpcInventoryRecordBytes
                    || !readNpcInventoryEvidence(in, evidence)) return Status::Invalid;
                const auto key = npcInventoryKey(evidence);
                if (!state.npcInventories.emplace(key, std::move(evidence)).second) return Status::Invalid;
            }
            else return Status::Invalid;
        }
        if (pos != end || !validUnifiedDynamicArchive(state) || !validPartyArchives(state.partyArchives)
            || !validPartyDirectory(state.partyIdentities, state.partyRosters, state.partyArchives) || !validWaypointArchives(state)) return Status::Invalid;
        result = std::move(state);
        return Status::Valid;
    }

    inline std::filesystem::path storageSibling(const std::filesystem::path& path, const char* suffix)
    {
        auto result = path; result += suffix; return result;
    }
    inline WorldStorageStatus readPersistentWorld(const std::filesystem::path& path, std::string_view identity, PersistentWorld& result)
    {
        namespace fs = std::filesystem;
        if (!fs::exists(path)) return WorldStorageStatus::Missing;
        if (!fs::is_regular_file(path)) throw std::runtime_error("World storage path is not a regular file");
        const auto size = fs::file_size(path);
        if (!size || size > maxWorldStorageBytes) return WorldStorageStatus::Invalid;
        WorldStorageBytes bytes(static_cast<std::size_t>(size));
        std::ifstream in(path, std::ios::binary);
        if (!in || !in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()))
            || in.peek() != std::char_traits<char>::eof()) throw std::runtime_error("Cannot read world storage");
        return decodePersistentWorld(bytes, identity, result);
    }

    enum class WorldLoadSource { NewWorld, Primary, Backup, RecoveredTemporary, RecoveredBackupTemporary };

    inline bool incompatibleStorage(WorldStorageStatus status)
    {
        return status == WorldStorageStatus::WrongIdentity || status == WorldStorageStatus::UnsupportedVersion;
    }

    // Prefer a committed generation. Recover a verified staged file only when neither
    // committed generation is valid. Never silently overwrite another world or a future format.
    inline WorldLoadSource loadPersistentWorld(const std::filesystem::path& path, std::string_view identity,
        PersistentWorld& result, bool allowRollback = false)
    {
        namespace fs = std::filesystem;
        using Status = WorldStorageStatus;
        const auto backup = storageSibling(path, ".bak");
        const auto temporary = storageSibling(path, ".tmp");
        const auto backupTemp = storageSibling(path, ".bak.tmp");
        PersistentWorld primaryState, backupState, stagedState, stagedBackupState;
        const auto primary = readPersistentWorld(path, identity, primaryState);
        const auto previous = readPersistentWorld(backup, identity, backupState);
        const auto staged = readPersistentWorld(temporary, identity, stagedState);
        const auto stagedBackup = readPersistentWorld(backupTemp, identity, stagedBackupState);
        if (incompatibleStorage(primary) || incompatibleStorage(previous)
            || incompatibleStorage(staged) || incompatibleStorage(stagedBackup))
            throw std::runtime_error("World storage generation identity or format version mismatch");
        if (primary == Status::Valid)
        {
            result = std::move(primaryState);
            return WorldLoadSource::Primary;
        }
        if (previous == Status::Valid)
        {
            if (!allowRollback)
                throw std::runtime_error("Primary world unavailable; backup rollback requires explicit administrator approval");
            result = std::move(backupState);
            return WorldLoadSource::Backup;
        }
        if (staged == Status::Valid || stagedBackup == Status::Valid)
        {
            const bool useStaged = staged == Status::Valid;
            if (!allowRollback && (!useStaged || primary != Status::Missing
                || previous != Status::Missing || stagedBackup != Status::Missing))
                throw std::runtime_error("Ambiguous world recovery generations; explicit administrator approval required");
            // Atomic rename in the same directory; no truncation of the recovery source.
            fs::rename(useStaged ? temporary : backupTemp, path);
            result = useStaged ? std::move(stagedState) : std::move(stagedBackupState);
            return useStaged ? WorldLoadSource::RecoveredTemporary : WorldLoadSource::RecoveredBackupTemporary;
        }
        if (primary == Status::Missing && previous == Status::Missing
            && staged == Status::Missing && stagedBackup == Status::Missing)
        {
            result = {};
            return WorldLoadSource::NewWorld;
        }
        throw std::runtime_error("No valid matching world storage generation; refusing to overwrite");
    }

    // Only the configured server process may write this path. All paths stay on the same filesystem.
    inline void savePersistentWorld(const std::filesystem::path& path, std::string_view identity, const PersistentWorld& state)
    {
        namespace fs = std::filesystem;
        using Status = WorldStorageStatus;
        WorldStorageBytes bytes;
        if (!encodePersistentWorld(state, identity, bytes)) throw std::runtime_error("World storage encoding failed");
        PersistentWorld verified;
        if (decodePersistentWorld(bytes, identity, verified) != Status::Valid) throw std::runtime_error("World storage verification failed");
        const auto backup = storageSibling(path, ".bak");
        const auto temporary = storageSibling(path, ".tmp");
        const auto backupTemp = storageSibling(path, ".bak.tmp");
        const auto existing = readPersistentWorld(path, identity, verified);
        if (existing == Status::WrongIdentity || existing == Status::UnsupportedVersion)
            throw std::runtime_error("World storage identity or format version mismatch");
        const auto previous = readPersistentWorld(backup, identity, verified);
        // A valid primary must not silently overwrite an unrelated or newer backup.
        if (previous == Status::WrongIdentity || previous == Status::UnsupportedVersion)
            throw std::runtime_error("Backup identity or format version mismatch");
        if (existing != Status::Valid
            && ((existing == Status::Invalid && previous != Status::Valid) || previous == Status::Invalid))
            throw std::runtime_error("No valid matching world storage generation");
        const auto staged = readPersistentWorld(temporary, identity, verified);
        const auto stagedBackup = readPersistentWorld(backupTemp, identity, verified);
        if (incompatibleStorage(staged) || incompatibleStorage(stagedBackup))
            throw std::runtime_error("Temporary storage identity or format version mismatch");
        if (existing != Status::Valid && previous != Status::Valid
            && (staged == Status::Valid || stagedBackup == Status::Valid))
            throw std::runtime_error("Uncommitted world storage generation requires startup recovery");
        if (!path.parent_path().empty()) fs::create_directories(path.parent_path());
        {
            std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
            if (!out || !out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
                throw std::runtime_error("Cannot write world storage temporary file");
            out.flush(); out.close();
            if (!out) throw std::runtime_error("Cannot flush world storage temporary file");
        }
        WorldStorageBytes readback;
        if (readPersistentWorld(temporary, identity, verified) != Status::Valid
            || !encodePersistentWorld(verified, identity, readback) || bytes != readback)
            throw std::runtime_error("Temporary world storage verification failed");
        if (existing == Status::Valid)
        {
            fs::copy_file(path, backupTemp, fs::copy_options::overwrite_existing);
            if (readPersistentWorld(backupTemp, identity, verified) != Status::Valid) throw std::runtime_error("Backup verification failed");
            fs::rename(backupTemp, backup);
        }
        fs::rename(temporary, path);
    }
}
