#include <components/openmw-mp/NpcLoot.hpp>
#include <components/openmw-mp/StartupTransferRecovery.hpp>
#pragma once
#include <components/openmw-mp/WorldStorage.hpp>
#include <source_location>
#include "RecoveryAudit.hpp"

namespace mwmp
{
    inline void requireWorldStorageTest(bool value, const std::source_location location = std::source_location::current())
    {
        if (!value) throw std::runtime_error("World storage self-test assertion failed at line "
            + std::to_string(location.line()));
    }

    inline void testWorldStorage(const std::filesystem::path& directory)
    {
        namespace fs = std::filesystem;
        using Status = WorldStorageStatus;
        if (!fs::create_directory(directory)) throw std::runtime_error("Self-test requires a new directory");
        const auto path = directory / "fixture.mtw";
        const std::string identity = "mt-storage-fixture";
        PersistentWorld state;
        state.world = {4, 17, {12, 8.f, 30.f, 1, 2, 0.25f}};
        state.weather.emplace("bitter coast region", RegionWeatherState{3, 17, "bitter coast region", 4});
        state.globals = {2, 17, {{"mt_shared_short", {'s', 2}}, {"mt_shared_long", {'l', 12345}},
            {"mt_shared_float", {'f', 1.25}}}};
        const auto cell = PlayerCell::interior("mt-storage-fixture");
        ObjectState item{0, 99, "fixture-item", ObjectKind::GroundItem, true, 0};
        state.cells.emplace(cell, CellProgress{2, cell, 1, ObjectBatch{1, cell, {item}, true}});
        JournalValues quest;
        quest.quests.emplace("fixture-quest", QuestProgress{20, true});
        quest.history = {{"fixture-quest", "info-10", 10}, {"fixture-quest", "info-20", 20}};
        quest.rewards.push_back({quest.history.back(), {{"gold_001", 100}}});
        QuestAuthorityRegistry registry;
        PlayerJournal report{1, quest};
        requireWorldStorageTest(registry.refresh({{17, &report}}) && registry.storageChanged);
        ++report.revision;
        requireWorldStorageTest(registry.refresh({{17, &report}}) && !registry.storageChanged);
        QuestAuthorityRegistry disputed;
        PlayerJournal divergent = report;
        divergent.values.history.back().info = "different-info";
        divergent.values.rewards.clear();
        // RC2.10 publishes an initial conflict for diagnostics without committing
        // either branch to disk. A changed snapshot is not a storage mutation.
        requireWorldStorageTest(disputed.refresh({{17, &report}, {18, &divergent}})
            && !disputed.storageChanged && disputed.tracks.empty()
            && disputed.persistentQuests().empty() && validQuestAuthority(disputed.snapshot));
        const auto& conflict = disputed.snapshot.entries.at("fixture-quest");
        requireWorldStorageTest(conflict.status == QuestAuthorityStatus::Conflict
            && !conflict.owner && !conflict.journalRevision && !conflict.rewardObserved);
        requireWorldStorageTest(!disputed.refresh({{17, &report}, {18, &divergent}})
            && !disputed.storageChanged && disputed.persistentQuests().empty());
        state.quests = registry.persistentQuests();
        requireWorldStorageTest(state.quests.size() == 1 && state.quests.at("fixture-quest") == quest);
        PersistentWorld loaded;
        requireWorldStorageTest(readPersistentWorld(path, identity, loaded) == Status::Missing);
        savePersistentWorld(path, identity, state);
        requireWorldStorageTest(readPersistentWorld(path, identity, loaded) == Status::Valid);
        requireWorldStorageTest(loaded.world.revision == 4 && !loaded.world.owner && loaded.world.values == state.world.values
            && loaded.globals.revision == 2 && !loaded.globals.owner && loaded.globals.values == state.globals.values
            && loaded.weather.size() == 1 && !loaded.weather.begin()->second.owner && loaded.weather.begin()->second.target == 4
            && loaded.cells.size() == 1 && loaded.cells.at(cell).archive
            && loaded.cells.at(cell).archive->objects == state.cells.at(cell).archive->objects
            && loaded.quests == state.quests);
        QuestAuthorityRegistry restored;
        requireWorldStorageTest(restored.restore(loaded.quests));
        const auto& frozen = restored.snapshot.entries.at("fixture-quest");
        requireWorldStorageTest(!frozen.owner && !frozen.journalRevision && !frozen.rewardObserved
            && frozen.status == QuestAuthorityStatus::Frozen && frozen.finished && frozen.stage.index == 20);
        PlayerJournal stale{1, {}};
        stale.values.quests.emplace("fixture-quest", QuestProgress{10, false});
        stale.values.history.push_back(quest.history.front());
        restored.refresh({{18, &stale}});
        requireWorldStorageTest(restored.snapshot.entries.at("fixture-quest").status != QuestAuthorityStatus::Active
            && restored.persistentQuests() == state.quests);
        PlayerJournal compatible{2, quest};
        compatible.values.rewards.clear();
        requireWorldStorageTest(restored.refresh({{18, &compatible}}) && !restored.storageChanged);
        requireWorldStorageTest(restored.snapshot.entries.at("fixture-quest").owner == 18
            && restored.snapshot.entries.at("fixture-quest").status == QuestAuthorityStatus::Active
            && restored.persistentQuests() == state.quests);
        ++compatible.revision;
        compatible.values.rewards = quest.rewards;
        compatible.values.rewards.front().gains.at("gold_001") = 101;
        requireWorldStorageTest(restored.refresh({{18, &compatible}}));
        const auto conflicting = restored.persistentQuests().at("fixture-quest");
        requireWorldStorageTest(restored.storageChanged && !conflicting.rewardHistoryComplete && conflicting.rewards == quest.rewards
            && !restored.snapshot.entries.at("fixture-quest").rewardObserved);
        auto invalid = quest; invalid.rewards.front().stage.index = 30;
        requireWorldStorageTest(!validPersistentQuest("fixture-quest", invalid));
        state.world.revision = 5; state.world.values.hour = 9.f;
        savePersistentWorld(path, identity, state);
        requireWorldStorageTest(readPersistentWorld(path, identity, loaded) == Status::Valid && loaded.world.values.hour == 9.f);
        const auto backup = storageSibling(path, ".bak");
        requireWorldStorageTest(readPersistentWorld(backup, identity, loaded) == Status::Valid && loaded.world.values.hour == 8.f);
        requireWorldStorageTest(readPersistentWorld(path, "different-profile", loaded) == Status::WrongIdentity);
        bool refused = false;
        try { savePersistentWorld(path, "different-profile", state); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused);
        {
            std::ofstream corrupt(path, std::ios::binary | std::ios::trunc);
            corrupt << "invalid fixture";
        }
        requireWorldStorageTest(readPersistentWorld(path, identity, loaded) == Status::Invalid
            && readPersistentWorld(backup, identity, loaded) == Status::Valid);
        savePersistentWorld(path, identity, loaded);
        requireWorldStorageTest(readPersistentWorld(path, identity, loaded) == Status::Valid && loaded.world.values.hour == 8.f
            && readPersistentWorld(backup, identity, loaded) == Status::Valid && loaded.world.values.hour == 8.f);
        WorldStorageBytes bytes;
        requireWorldStorageTest(encodePersistentWorld(state, identity, bytes));
        bytes.back() ^= 1;
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        requireWorldStorageTest(encodePersistentWorld(state, identity, bytes));
        // A v1 save has no quest records and remains readable.
        auto legacy = state; legacy.quests.clear();
        requireWorldStorageTest(encodePersistentWorld(legacy, identity, bytes));
        bytes[worldStorageMagic.size()] = 1;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.quests.empty() && loaded.world.values == state.world.values);
        requireWorldStorageTest(encodePersistentWorld(state, identity, bytes));
        // V2 contains the journal history but no transaction receipts.
        bytes[worldStorageMagic.size()] = 2;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.quests == state.quests && loaded.receipts.empty());
        bytes[worldStorageMagic.size()] = worldStorageVersion + 1;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::UnsupportedVersion);
        // RC4.2 preserves multiple exact receipts for the same transport origin.
        auto history = state;
        ContainerTransfer first{17, 1, cell, {0, 99}, "fixture-item", 2, 1, ContainerOp::GroundTake, "fixture-item", 1};
        auto second = first; second.sequence = 2; second.cellRevision = 3;
        requireWorldStorageTest(validTransfer(first) && validTransfer(second));
        history.receipts.emplace(receiptKey(first), TransferReceipt{first, TransferStatus::Accepted, {}});
        history.receipts.emplace(receiptKey(second), TransferReceipt{second, TransferStatus::Conflict, {}});
        requireWorldStorageTest(!newerTransferSequence(history.receipts, first) && !newerTransferSequence(history.receipts, second));
        auto third = second; third.sequence = 3;
        requireWorldStorageTest(newerTransferSequence(history.receipts, third));
        const auto historyPath = directory / "receipt-history.mtw";
        savePersistentWorld(historyPath, identity, history);
        requireWorldStorageTest(readPersistentWorld(historyPath, identity, loaded) == Status::Valid
            && loaded.receipts.size() == 2 && lookupTransfer(loaded.receipts.at(receiptKey(first)), first) == TransferStatus::Accepted
            && lookupTransfer(loaded.receipts.at(receiptKey(second)), second) == TransferStatus::Conflict);
        const auto record = std::string("MT2 17 1 2 ") + ClientSaveFence::hex(
            "server localhost 25565\nbase-save \n" + recoveryRequestFields(first));
        requireWorldStorageTest(matchRecoveryLine(record, loaded.receipts) == RecoveryMatch::Accepted);
        requireWorldStorageTest(matchRecoveryLine("MT1 17 1 2", loaded.receipts) == RecoveryMatch::LegacyUnverified);
        requireWorldStorageTest(matchRecoveryLine("MT1 17 99 2", loaded.receipts) == RecoveryMatch::Missing);
        requireWorldStorageTest(matchRecoveryLine("MT2 17 1 2 zz", loaded.receipts) == RecoveryMatch::Malformed);
        auto different = first; different.count = 2;
        requireWorldStorageTest(matchRecoveryLine(std::string("MT2 17 1 2 ") + ClientSaveFence::hex(
            "server localhost 25565\nbase-save \n" + recoveryRequestFields(different)), loaded.receipts) == RecoveryMatch::Mismatch);
        // Old format supports one receipt per origin; duplicate origins are not a valid v7 archive.
        requireWorldStorageTest(encodePersistentWorld(history, identity, bytes));
        bytes[worldStorageMagic.size()] = 7;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        history.receipts.erase(receiptKey(second));
        requireWorldStorageTest(encodePersistentWorld(history, identity, bytes));
        bytes[worldStorageMagic.size()] = 7;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid && loaded.receipts.size() == 1);
        // RC4.3: static NPC archive, no transport target or animation on disk.
        auto npcWorld = state;
        NpcState npc{0, 100, "fixture-npc"};
        npc.statistics.present = true;
        npc.statistics.dynamics[0] = {10.f, 0.f, 10.f};
        npc.statistics.dynamics[1] = {10.f, 0.f, 10.f};
        auto another = npc; another.reference = 101;
        NpcBatch live{42, cell, {npc, another}, true};
        requireWorldStorageTest(observePersistentNpcs(npcWorld.npcs, live));
        requireWorldStorageTest(npcWorld.npcs.at(cell).sequence == 1);
        const auto seed = npcWorld.npcs.at(cell);
        requireWorldStorageTest(recoverableNpcCells(npcWorld.npcs).contains(cell)
            && npcRecoveryRosterMatches(seed, live) && npcRecoveryStateMatches(seed, live));
        auto staleNpc = live;
        staleNpc.actors[0].position[0] += 100.f;
        requireWorldStorageTest(npcRecoveryRosterMatches(seed, staleNpc)
            && !npcRecoveryStateMatches(seed, staleNpc));
        staleNpc = live; staleNpc.actors[0].statistics.dynamics[0].current = 5.f;
        requireWorldStorageTest(!npcRecoveryStateMatches(seed, staleNpc));
        staleNpc = live; staleNpc.actors[0].baseId = "wrong-npc";
        requireWorldStorageTest(!npcRecoveryRosterMatches(seed, staleNpc));
        staleNpc = live; staleNpc.complete = false;
        requireWorldStorageTest(!npcRecoveryRosterMatches(seed, staleNpc));
        auto duplicate = npcWorld.npcs;
        auto elsewhere = seed; elsewhere.cell = PlayerCell::interior("other-room");
        duplicate.emplace(elsewhere.cell, elsewhere);
        requireWorldStorageTest(recoverableNpcCells(duplicate).empty());
        npc.statistics.dead = true; npc.statistics.dynamics[0].current = 0.f;
        NpcBatch partial{43, cell, {npc}, false};
        requireWorldStorageTest(observePersistentNpcs(npcWorld.npcs, partial)
            && npcWorld.npcs.at(cell).actors.size() == 2 && !npcWorld.npcs.at(cell).complete);
        requireWorldStorageTest(!observePersistentNpcs(npcWorld.npcs, partial));
        const auto npcPath = directory / "npc-world.mtw";
        savePersistentWorld(npcPath, identity, npcWorld);
        requireWorldStorageTest(readPersistentWorld(npcPath, identity, loaded) == Status::Valid
            && loaded.npcs.at(cell).actors == npcWorld.npcs.at(cell).actors
            && loaded.npcs.at(cell).actors.front().statistics.dead);
        requireWorldStorageTest(encodePersistentWorld(npcWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 8;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        requireWorldStorageTest(observePersistentNpcs(npcWorld.npcs, NpcBatch{44, cell, {}, true})
            && npcWorld.npcs.empty());
        // RC4.5: disk-only inventory/equipment evidence, distinct from a grant.
        auto inventoryWorld = state;
        NpcInventoryEvidence evidence{cell, 0, 100, "fixture-npc", {true, {{"gold_001", 7}, {"fixture-item", 1}}}, true};
        evidence.equipment[0] = "fixture-item";
        requireWorldStorageTest(validNpcInventoryEvidence(evidence));
        // RC4.6: pure recovery planning and checkpoint overwrite protection.
        auto localInventory = evidence;
        localInventory.contents.items["gold_001"] = 3;
        localInventory.contents.items["extra-item"] = 2;
        localInventory.equipment[0].clear();
        const auto recoveryPlan = planNpcInventoryRecovery(localInventory, evidence);
        requireWorldStorageTest(recoveryPlan && recoveryPlan->equipmentChanged
            && recoveryPlan->equipment == evidence.equipment
            && recoveryPlan->delta == ContainerDelta{{"extra-item", -2}, {"gold_001", 4}});
        const auto alreadyRestored = planNpcInventoryRecovery(evidence, evidence);
        requireWorldStorageTest(alreadyRestored && alreadyRestored->delta.empty() && !alreadyRestored->equipmentChanged);
        auto wrongActor = localInventory; ++wrongActor.reference;
        requireWorldStorageTest(!planNpcInventoryRecovery(wrongActor, evidence));
        wrongActor = localInventory; wrongActor.base = "other-npc";
        requireWorldStorageTest(!planNpcInventoryRecovery(wrongActor, evidence));
        wrongActor = localInventory; wrongActor.cell = PlayerCell::interior("other cell");
        requireWorldStorageTest(!planNpcInventoryRecovery(wrongActor, evidence));
        wrongActor = localInventory; wrongActor.contents = {};
        requireWorldStorageTest(!planNpcInventoryRecovery(wrongActor, evidence));
        wrongActor = localInventory; wrongActor.equipmentKnown = false;
        requireWorldStorageTest(!planNpcInventoryRecovery(wrongActor, evidence));
        PersistentNpcInventories recoveredInventories{{npcInventoryKey(evidence), evidence}};
        NpcInventoryRecoveryFence fence;
        fence.reset(recoveredInventories);
        requireWorldStorageTest(!fence.confirm(recoveredInventories, localInventory)
            && fence.pending.contains(npcInventoryKey(evidence))
            && recoveredInventories.at(npcInventoryKey(evidence)) == evidence);
        auto equipmentOnly = evidence; equipmentOnly.equipment[0].clear();
        requireWorldStorageTest(!fence.confirm(recoveredInventories, equipmentOnly));
        requireWorldStorageTest(fence.confirm(recoveredInventories, evidence) && fence.pending.empty());
        requireWorldStorageTest(fence.confirm(recoveredInventories, localInventory));
        fence.reset(recoveredInventories);
        requireWorldStorageTest(!fence.confirm(recoveredInventories, localInventory));
        RakNet::BitStream liveEvidence;
        requireWorldStorageTest(writeNpcInventoryEvidence(liveEvidence, RakNet::RakNetGUID{}, evidence, true));
        unsigned char evidenceType{}; RakNet::RakNetGUID evidenceGuid;
        NpcInventoryEvidence decodedEvidence;
        std::uint32_t evidenceMarker = 1;
        requireWorldStorageTest(liveEvidence.Read(evidenceType) && evidenceType == ID_MT_NPC_SNAPSHOT
            && liveEvidence.Read(evidenceGuid) && liveEvidence.Read(evidenceMarker)
            && evidenceMarker == npcInventoryEvidenceMarker && readNpcInventoryEvidence(liveEvidence, decodedEvidence)
            && decodedEvidence == evidence);
        RakNet::BitStream recoveryOffer;
        requireWorldStorageTest(writeNpcInventoryRecoveryOffer(recoveryOffer, RakNet::RakNetGUID{}, {localInventory, evidence}));
        NpcInventoryRecoveryOffer decodedOffer;
        requireWorldStorageTest(recoveryOffer.Read(evidenceType) && evidenceType == ID_MT_NPC_SNAPSHOT
            && recoveryOffer.Read(evidenceGuid) && recoveryOffer.Read(evidenceMarker)
            && evidenceMarker == npcInventoryEvidenceMarker && readNpcInventoryRecoveryOffer(recoveryOffer, decodedOffer)
            && decodedOffer.expected == localInventory && decodedOffer.target == evidence);
        requireWorldStorageTest(!npcInventoryRecoveryWithoutGrants(*recoveryPlan));
        auto excess = evidence; excess.contents.items["gold_001"] += 4;
        const auto removeExcess = planNpcInventoryRecovery(excess, evidence);
        requireWorldStorageTest(removeExcess && npcInventoryRecoveryWithoutGrants(*removeExcess));
        RakNet::BitStream rejectedOffer;
        requireWorldStorageTest(!writeNpcInventoryRecoveryOffer(rejectedOffer, RakNet::RakNetGUID{}, {wrongActor, evidence}));
        CellProgress corpseProgress{7, cell, 1, std::nullopt};
        PlayerInventory looter{4, {{"gold_001", 2}}};
        ContainerTransfer loot{44, 9, cell, npcInventoryKey(evidence), evidence.base, 7, 4,
            ContainerOp::NpcTake, "fixture-item", 1};
        const auto lootPlan = planNpcLoot(loot, corpseProgress, evidence, looter);
        requireWorldStorageTest(lootPlan && !lootPlan->target.contents.items.contains("fixture-item")
            && lootPlan->target.equipment[0].empty()
            && lootPlan->settlement.inventory.items.at("fixture-item") == 1
            && settlementCredits(loot, lootPlan->settlement, TransferStatus::Accepted)
                == std::optional<ContainerDelta>(ContainerDelta{{"fixture-item", 1}}));
        auto nextProgress = corpseProgress; ++nextProgress.revision;
        requireWorldStorageTest(!planNpcLoot(loot, nextProgress, lootPlan->target, looter));
        auto secondLoot = loot; ++secondLoot.cellRevision;
        requireWorldStorageTest(!planNpcLoot(secondLoot, nextProgress, lootPlan->target, looter));
        auto takeAllNpc = loot; takeAllNpc.op = ContainerOp::NpcTakeAll; takeAllNpc.item.clear(); takeAllNpc.count = 0;
        const auto allLoot = planNpcLoot(takeAllNpc, corpseProgress, evidence, looter);
        requireWorldStorageTest(allLoot && allLoot->target.contents.items.empty()
            && allLoot->settlement.inventory.items.at("gold_001") == 9);
        auto badEquipment = evidence; badEquipment.equipment[1] = "fixture-item";
        requireWorldStorageTest(!validNpcInventoryEvidence(badEquipment));
        badEquipment = evidence; badEquipment.equipmentKnown = false;
        requireWorldStorageTest(!validNpcInventoryEvidence(badEquipment));
        inventoryWorld.npcInventories.emplace(npcInventoryKey(evidence), evidence);
        const auto inventoryPath = directory / "npc-inventory.mtw";
        savePersistentWorld(inventoryPath, identity, inventoryWorld);
        requireWorldStorageTest(readPersistentWorld(inventoryPath, identity, loaded) == Status::Valid
            && loaded.npcInventories == inventoryWorld.npcInventories);
        requireWorldStorageTest(encodePersistentWorld(inventoryWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 9;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        auto npcTransactionWorld = inventoryWorld;
        npcTransactionWorld.npcInventories.at(npcInventoryKey(evidence)) = lootPlan->target;
        npcTransactionWorld.cells.at(cell).revision = nextProgress.revision;
        npcTransactionWorld.receipts.insert_or_assign(receiptKey(loot), TransferReceipt{loot, TransferStatus::Accepted, {}});
        const auto npcLootPath = directory / "npc-loot-transaction.mtw";
        savePersistentWorld(npcLootPath, identity, npcTransactionWorld);
        requireWorldStorageTest(readPersistentWorld(npcLootPath, identity, loaded) == Status::Valid
            && loaded.npcInventories == npcTransactionWorld.npcInventories
            && loaded.receipts.at(receiptKey(loot)).request == loot
            && loaded.receipts.at(receiptKey(loot)).status == TransferStatus::Accepted
            && !planNpcLoot(loot, loaded.cells.at(cell), loaded.npcInventories.at(npcInventoryKey(evidence)), looter));
        requireWorldStorageTest(encodePersistentWorld(npcTransactionWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 10;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        StartupTransferRecovery startup;
        startup.request = {44, 1, cell, {sharedDropFile, 8}, "gold_001", 7, 4,
            ContainerOp::GroundDrop, "gold_001", 1, {1.f, 2.f, 3.f}};
        // Use the fixture's interior cell; interior position is unrestricted.
        startup.before = {{"gold_001", 88}};
        startup.delta = {{"gold_001", -1}};
        const auto recoveredBag = recoveryInventoryTarget(startup, TransferStatus::Accepted);
        requireWorldStorageTest(recoveredBag && recoveredBag->at("gold_001") == 87
            && recoveryInventoryTarget(startup, TransferStatus::Conflict) == std::optional<InventoryItems>(startup.before)
            && !recoveryInventoryTarget(startup, TransferStatus::Unknown));
        std::ostringstream startupDetails;
        startupDetails << "server " << ClientSaveFence::hex("127.0.0.1") << " 25565\nbase-save "
            << ClientSaveFence::hex("fixture.omwsave") << '\n' << recoveryRequestFields(startup.request)
            << "before " << ClientSaveFence::hex("gold_001") << " 88\ndelta "
            << ClientSaveFence::hex("gold_001") << " -1\n";
        const auto startupLine = "MT2 44 1 7 " + ClientSaveFence::hex(startupDetails.str());
        const auto decodedStartup = parseStartupTransferRecovery(startupLine);
        requireWorldStorageTest(decodedStartup && decodedStartup->request == startup.request
            && decodedStartup->before == startup.before && decodedStartup->delta == startup.delta);
        requireWorldStorageTest(!parseStartupTransferRecovery(startupLine + " extra"));
        startup.request.op = ContainerOp::Take;
        startup.request.key = {0, 3};
        startup.request.dropPosition = {};
        startup.delta = {{"gold_001", 1}};
        requireWorldStorageTest(!recoveryInventoryTarget(startup, TransferStatus::Accepted));
        startup.baseFingerprint = std::pair<std::uint64_t, std::uint64_t>{1, 2};
        const auto credit = recoveryInventoryTarget(startup, TransferStatus::Accepted);
        requireWorldStorageTest(credit && credit->at("gold_001") == 89);
        requireWorldStorageTest(!parseStartupTransferRecovery(startupLine + std::string(1, '\0')));
        auto invalidStartup = startup;
        invalidStartup.delta = {{"gold_001", 2}};
        requireWorldStorageTest(!recoveryInventoryTarget(invalidStartup, TransferStatus::Accepted));
        invalidStartup = startup; invalidStartup.before.clear(); invalidStartup.delta = {{"gold_001", -1}};
        requireWorldStorageTest(!recoveryInventoryTarget(invalidStartup, TransferStatus::Accepted));
        // RC4.8.1: stable disk-only generated identity, same-session movement,
        // absence vs partial observation and fail-closed restart binding.
        DynamicNpcRegistry dynamic;
        auto generated = seed.actors.front();
        generated.contentFile = -1; generated.reference = 77;
        NpcBatch generatedBatch{1, cell, {generated}, true};
        requireWorldStorageTest(dynamic.observe(17, generatedBatch) && dynamic.records.size() == 1);
        const auto dynamicId = dynamic.records.begin()->first;
        requireWorldStorageTest(dynamicId >= 2 && !dynamic.observe(17, generatedBatch));
        requireWorldStorageTest(!dynamic.observe(17, NpcBatch{2, cell, {}, false}));
        requireWorldStorageTest(dynamic.observe(17, NpcBatch{3, cell, {}, true})
            && !dynamic.records.at(dynamicId).complete);
        generatedBatch.cell = PlayerCell::interior("dynamic-other-room");
        requireWorldStorageTest(dynamic.observe(17, generatedBatch) && dynamic.records.size() == 1
            && dynamic.records.at(dynamicId).cell == generatedBatch.cell && dynamic.records.at(dynamicId).complete);
        requireWorldStorageTest(dynamic.recoveryBatch(generatedBatch.cell).actors.empty());
        dynamic.release(17);
        requireWorldStorageTest(!dynamic.observe(18, generatedBatch) && dynamic.records.size() == 1);
        auto dynamicWorld = state;
        dynamicWorld.dynamicNpcs = dynamic.records;
        const auto dynamicPath = directory / "dynamic-npc-world.mtw";
        savePersistentWorld(dynamicPath, identity, dynamicWorld);
        requireWorldStorageTest(readPersistentWorld(dynamicPath, identity, loaded) == Status::Valid
            && loaded.dynamicNpcs.size() == 1 && loaded.dynamicNpcs.at(dynamicId).cell == generatedBatch.cell);
        requireWorldStorageTest(encodePersistentWorld(dynamicWorld, identity, bytes));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicNpcs.size() == 1
            && loaded.dynamicNpcs.at(dynamicId).actors == dynamic.records.at(dynamicId).actors);
        DynamicNpcRegistry restarted;
        restarted.records = loaded.dynamicNpcs;
        const auto recovered = restarted.recoveryBatch(generatedBatch.cell);
        requireWorldStorageTest(validDynamicNpcRecovery(recovered) && recovered.actors.size() == 1
            && recovered.actors.front().reference == dynamicId);
        requireWorldStorageTest(dynamic.recoveryBatch(cell).actors.empty());
        auto absent = restarted;
        absent.records.at(dynamicId).complete = false;
        requireWorldStorageTest(absent.recoveryBatch(generatedBatch.cell).actors.empty());
        auto invalidRecovery = recovered;
        invalidRecovery.complete = false;
        requireWorldStorageTest(!validDynamicNpcRecovery(invalidRecovery));
        invalidRecovery = recovered;
        invalidRecovery.actors.front().contentFile = 0;
        requireWorldStorageTest(!validDynamicNpcRecovery(invalidRecovery));
        invalidRecovery = recovered;
        invalidRecovery.actors.front().statistics.dead = true;
        invalidRecovery.actors.front().statistics.dynamics[0].current = 0.f;
        requireWorldStorageTest(!validDynamicNpcRecovery(invalidRecovery));
        auto overflowRecovery = restarted;
        for (std::uint32_t i = 0; i <= maxNpcStates; ++i)
        {
            auto record = restarted.records.at(dynamicId);
            record.sequence = dynamicId + i;
            record.actors.front().reference = record.sequence;
            overflowRecovery.records.insert_or_assign(record.sequence, std::move(record));
        }
        requireWorldStorageTest(overflowRecovery.recoveryBatch(generatedBatch.cell).actors.empty());
        RakNet::BitStream recoveryPacket;
        const RakNet::RakNetGUID server{};
        requireWorldStorageTest(writeDynamicNpcRecovery(recoveryPacket, server, 42, recovered));
        unsigned char recoveryType{};
        RakNet::RakNetGUID recoverySender;
        std::uint32_t recoveryMarker{}, recoveryVisit{};
        std::uint8_t recoverySubtype{};
        NpcBatch decodedRecovery;
        requireWorldStorageTest(recoveryPacket.Read(recoveryType) && recoveryType == ID_MT_NPC_SNAPSHOT
            && recoveryPacket.Read(recoverySender) && recoverySender == server
            && recoveryPacket.Read(recoveryMarker) && recoveryMarker == dynamicNpcRecoveryMarker
            && recoveryPacket.Read(recoverySubtype) && recoverySubtype == dynamicNpcRecoverySubtype
            && readDynamicNpcRecovery(recoveryPacket, server, recoveryVisit, decodedRecovery) && recoveryVisit == 42
            && decodedRecovery.actors == recovered.actors && decodedRecovery.cell == recovered.cell);
        requireWorldStorageTest(!restarted.observe(17, generatedBatch));
        auto otherGenerated = generatedBatch;
        otherGenerated.actors.front().baseId = "different-dynamic-base";
        requireWorldStorageTest(restarted.observe(18, otherGenerated)
            && restarted.records.rbegin()->first > dynamicId);
        bytes[worldStorageMagic.size()] = 13;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        // A v14 archive without dynamic records can use the existing v13
        // layout. Verify the upgrade reader rather than accepting a new
        // dynamic record disguised as an old version.
        requireWorldStorageTest(encodePersistentWorld(state, identity, bytes));
        bytes[worldStorageMagic.size()] = 13;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicNpcs.empty());
        // RC4.8.3: one session-local identity follows generated actors
        // between exterior cells, including negative grid coordinates.
        DynamicNpcRegistry exteriorRegistry;
        const auto west = PlayerCell::exterior("sys::default", -1, 0);
        const auto east = PlayerCell::exterior("sys::default", 0, 0);
        auto exteriorActor = generated;
        exteriorActor.position = {-1.f, 1.f, 0.f};
        NpcBatch westBatch{1, west, {exteriorActor}, true};
        requireWorldStorageTest(exteriorRegistry.observe(17, westBatch));
        const auto exteriorId = exteriorRegistry.boundId(17, exteriorActor.reference);
        requireWorldStorageTest(exteriorId.has_value() && !exteriorRegistry.boundId(18, exteriorActor.reference));
        requireWorldStorageTest(exteriorRegistry.recoveryBatch(west).actors.empty());
        auto mapping = exteriorRegistry.bindingsFor(17, westBatch);
        mapping.worldIdentity = "fixture-world";
        requireWorldStorageTest(dynamicNpcBindingsMatch(mapping, westBatch)
            && mapping.ids.at(exteriorActor.reference) == *exteriorId
            && exteriorRegistry.bindingsFor(18, westBatch).ids.empty());
        RakNet::BitStream bindingPacket;
        requireWorldStorageTest(writeDynamicNpcBindings(bindingPacket, server, mapping));
        unsigned char bindingType{};
        RakNet::RakNetGUID bindingSender;
        std::uint32_t bindingMarker{};
        std::uint8_t bindingSubtype{};
        DynamicNpcBindings decodedBindings;
        requireWorldStorageTest(bindingPacket.Read(bindingType) && bindingType == ID_MT_NPC_SNAPSHOT
            && bindingPacket.Read(bindingSender) && bindingSender == server
            && bindingPacket.Read(bindingMarker) && bindingMarker == dynamicNpcRecoveryMarker
            && bindingPacket.Read(bindingSubtype) && bindingSubtype == dynamicNpcBindingSubtype
            && readDynamicNpcBindings(bindingPacket, decodedBindings)
            && decodedBindings.ids == mapping.ids && decodedBindings.worldIdentity == mapping.worldIdentity
            && dynamicNpcBindingsMatch(decodedBindings, westBatch));
        auto invalidScope = mapping;
        invalidScope.worldIdentity = "bad world";
        requireWorldStorageTest(!validDynamicNpcBindings(invalidScope));
        auto staleBinding = mapping;
        ++staleBinding.sequence;
        requireWorldStorageTest(!dynamicNpcBindingsMatch(staleBinding, westBatch));
        staleBinding = mapping;
        staleBinding.ids.emplace(exteriorActor.reference + 1, *exteriorId);
        requireWorldStorageTest(!validDynamicNpcBindings(staleBinding));
        auto eastBatch = westBatch;
        eastBatch.sequence = 2;
        eastBatch.cell = east;
        eastBatch.actors.front().position[0] = 1.f;
        requireWorldStorageTest(exteriorRegistry.observe(17, eastBatch)
            && exteriorRegistry.boundId(17, exteriorActor.reference) == exteriorId
            && exteriorRegistry.records.size() == 1
            && exteriorRegistry.records.at(*exteriorId).cell == east);
        requireWorldStorageTest(!exteriorRegistry.observe(17, NpcBatch{3, west, {}, true}));
        requireWorldStorageTest(!exteriorRegistry.observe(18, eastBatch));
        exteriorRegistry.release(17);
        requireWorldStorageTest(!exteriorRegistry.boundId(17, exteriorActor.reference)
            && exteriorRegistry.recoveryBatch(west).actors.empty());
        const auto exteriorRecovery = exteriorRegistry.recoveryBatch(east);
        requireWorldStorageTest(validDynamicNpcRecovery(exteriorRecovery)
            && exteriorRecovery.actors.size() == 1
            && exteriorRecovery.actors.front().reference == *exteriorId);
        // RC4.8.4: an offered persistent identity is not yet a binding.
        // Exactly one fresh reservation may commit a matching local reference.
        const auto adoptionNow = std::chrono::steady_clock::now();
        DynamicNpcRegistry adoptionRegistry;
        adoptionRegistry.records = exteriorRegistry.records;
        const NpcBatch emptyLocal{9, east, {}, true};
        const DynamicNpcAdoption claim{7, *exteriorId, 900, east, 1};
        requireWorldStorageTest(validDynamicNpcAdoption(claim)
            && adoptionRegistry.reserveAdoption(21, claim, exteriorRecovery, emptyLocal, adoptionNow)
            && !adoptionRegistry.boundId(21, claim.nativeRef));
        requireWorldStorageTest(!adoptionRegistry.reserveAdoption(22, claim, exteriorRecovery, emptyLocal, adoptionNow));
        auto wrongClaim = claim;
        wrongClaim.nativeRef = 901;
        requireWorldStorageTest(!adoptionRegistry.reserveAdoption(21, wrongClaim, exteriorRecovery, emptyLocal, adoptionNow));
        RakNet::BitStream adoptionPacket;
        requireWorldStorageTest(writeDynamicNpcAdoption(adoptionPacket, server, claim, true));
        unsigned char adoptionType{};
        RakNet::RakNetGUID adoptionSender;
        std::uint32_t adoptionMarker{};
        std::uint8_t adoptionSubtype{};
        DynamicNpcAdoption decodedAdoption;
        requireWorldStorageTest(adoptionPacket.Read(adoptionType) && adoptionType == ID_MT_NPC_SNAPSHOT
            && adoptionPacket.Read(adoptionSender) && adoptionSender == server
            && adoptionPacket.Read(adoptionMarker) && adoptionMarker == dynamicNpcRecoveryMarker
            && adoptionPacket.Read(adoptionSubtype) && adoptionSubtype == dynamicNpcAdoptionGrantSubtype
            && readDynamicNpcAdoption(adoptionPacket, decodedAdoption) && decodedAdoption == claim);
        auto restoredActor = exteriorRecovery.actors.front();
        restoredActor.reference = claim.nativeRef;
        NpcBatch restoredBatch{10, east, {restoredActor}, true};
        auto wrongRestore = restoredBatch;
        wrongRestore.actors.front().position[0] += 10.f;
        requireWorldStorageTest(!adoptionRegistry.observe(21, wrongRestore, adoptionNow)
            && !adoptionRegistry.boundId(21, claim.nativeRef));
        adoptionRegistry.observe(21, restoredBatch, adoptionNow);
        requireWorldStorageTest(adoptionRegistry.boundId(21, claim.nativeRef) == claim.id
            && adoptionRegistry.records.size() == 1
            && adoptionRegistry.recoveryBatch(east).actors.empty()
            && adoptionRegistry.bindingsFor(21, restoredBatch).ids.at(claim.nativeRef) == claim.id);
        adoptionRegistry.expireAdoptions(adoptionNow + dynamicNpcAdoptionTimeout,
            [](RemotePlayerId, const PlayerCell&) { return true; });
        requireWorldStorageTest(!adoptionRegistry.boundId(21, claim.nativeRef)
            && adoptionRegistry.recoveryBatch(east).actors.size() == 1);
        requireWorldStorageTest(adoptionRegistry.reserveAdoption(22, wrongClaim, exteriorRecovery, emptyLocal,
            adoptionNow + dynamicNpcAdoptionTimeout));
        adoptionRegistry.releaseAdoptions(22);
        requireWorldStorageTest(adoptionRegistry.reserveAdoption(23, claim, exteriorRecovery, emptyLocal,
            adoptionNow + dynamicNpcAdoptionTimeout));
        adoptionRegistry.expireAdoptions(adoptionNow + dynamicNpcAdoptionTimeout,
            [](RemotePlayerId, const PlayerCell&) { return false; });
        requireWorldStorageTest(adoptionRegistry.reserveAdoption(24, claim, exteriorRecovery, emptyLocal,
            adoptionNow + dynamicNpcAdoptionTimeout));

        // RC4.8.6: saved hints must rebind exactly one archive ID, not allocate
        // another ID or revive a concurrent owner.
        DynamicNpcRegistry reboundRegistry;
        reboundRegistry.records = exteriorRegistry.records;
        auto savedRoster = restoredBatch;
        const DynamicNpcSavedHints savedHints{{claim.nativeRef, {*exteriorId, "fixture-world"}}};
        requireWorldStorageTest(validDynamicNpcSavedHints(savedRoster, savedHints));
        RakNet::BitStream savedRosterPacket;
        requireWorldStorageTest(writeDynamicNpcSavedRoster(savedRosterPacket, server, savedRoster, savedHints));
        unsigned char savedRosterType{};
        RakNet::RakNetGUID savedRosterSender;
        std::uint32_t savedRosterMarker{};
        std::uint8_t savedRosterTag{};
        NpcBatch decodedSavedRoster;
        DynamicNpcSavedHints decodedSavedHints;
        requireWorldStorageTest(savedRosterPacket.Read(savedRosterType) && savedRosterType == ID_MT_NPC_SNAPSHOT
            && savedRosterPacket.Read(savedRosterSender) && savedRosterSender == server
            && savedRosterPacket.Read(savedRosterMarker) && savedRosterMarker == dynamicNpcRecoveryMarker
            && savedRosterPacket.Read(savedRosterTag) && savedRosterTag == dynamicNpcSavedRosterSubtype
            && readDynamicNpcSavedRoster(savedRosterPacket, server, decodedSavedRoster, decodedSavedHints)
            && decodedSavedRoster.actors == savedRoster.actors && decodedSavedHints == savedHints);
        requireWorldStorageTest(!reboundRegistry.observe(31, savedRoster, adoptionNow, savedHints, "wrong-world")
            && !reboundRegistry.boundId(31, claim.nativeRef) && reboundRegistry.records.size() == 1);
        requireWorldStorageTest(!reboundRegistry.observe(31, wrongRestore, adoptionNow, savedHints, "fixture-world")
            && !reboundRegistry.boundId(31, claim.nativeRef));
        reboundRegistry.observe(31, savedRoster, adoptionNow, savedHints, "fixture-world");
        requireWorldStorageTest(reboundRegistry.boundId(31, claim.nativeRef) == claim.id
            && reboundRegistry.records.size() == 1
            && reboundRegistry.bindingsFor(31, savedRoster, savedHints, "fixture-world").ids.at(claim.nativeRef) == claim.id);
        requireWorldStorageTest(reboundRegistry.bindingsFor(31, savedRoster, savedHints, "wrong-world").ids.empty());
        reboundRegistry.observe(32, savedRoster, adoptionNow, savedHints, "fixture-world");
        requireWorldStorageTest(!reboundRegistry.boundId(32, claim.nativeRef));
        auto duplicateSavedHints = savedHints;
        auto duplicateSavedRoster = savedRoster;
        auto duplicateSavedActor = duplicateSavedRoster.actors.front();
        ++duplicateSavedActor.reference;
        duplicateSavedRoster.actors.push_back(duplicateSavedActor);
        duplicateSavedHints.emplace(duplicateSavedActor.reference, savedHints.begin()->second);
        requireWorldStorageTest(!validDynamicNpcSavedHints(duplicateSavedRoster, duplicateSavedHints));
        auto movedSavedRoster = savedRoster;
        movedSavedRoster.sequence++;
        movedSavedRoster.cell = west;
        movedSavedRoster.actors.front().position[0] = -1.f;
        requireWorldStorageTest(reboundRegistry.observe(31, movedSavedRoster, adoptionNow, savedHints, "fixture-world")
            && reboundRegistry.records.at(claim.id).cell == west);
        reboundRegistry.expireNativeBindings(adoptionNow + std::chrono::seconds(2),
            [](RemotePlayerId, const PlayerCell&) { return false; });
        requireWorldStorageTest(reboundRegistry.boundId(31, claim.nativeRef) == claim.id);
        reboundRegistry.expireNativeBindings(adoptionNow + std::chrono::seconds(4),
            [](RemotePlayerId, const PlayerCell&) { return false; });
        requireWorldStorageTest(!reboundRegistry.boundId(31, claim.nativeRef));
        reboundRegistry.observe(32, movedSavedRoster, adoptionNow + std::chrono::seconds(4), savedHints, "fixture-world");
        requireWorldStorageTest(reboundRegistry.boundId(32, claim.nativeRef) == claim.id
            && reboundRegistry.records.size() == 1);

        auto exteriorWorld = state;
        exteriorWorld.dynamicNpcs = exteriorRegistry.records;
        requireWorldStorageTest(encodePersistentWorld(exteriorWorld, identity, bytes));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicNpcs.at(*exteriorId).cell == east);
        bytes[worldStorageMagic.size()] = 14;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        requireWorldStorageTest(encodePersistentWorld(dynamicWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 14;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicNpcs.contains(dynamicId));
        // RC4.8.5: generated inventory is isolated from static loot.
        NpcInventoryEvidence dynamicEvidence{east, -1, *exteriorId,
            exteriorRecovery.actors.front().baseId, {true, {{"gold_001", 7}, {"fixture-item", 1}}}, true};
        dynamicEvidence.equipment[0] = "fixture-item";
        requireWorldStorageTest(validNpcInventoryEvidence(dynamicEvidence, true)
            && !validNpcInventoryEvidence(dynamicEvidence));
        exteriorWorld.dynamicInventories.emplace(*exteriorId, dynamicEvidence);
        requireWorldStorageTest(encodePersistentWorld(exteriorWorld, identity, bytes));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicInventories.at(*exteriorId) == dynamicEvidence);
        bytes[worldStorageMagic.size()] = 15;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        auto orphan = exteriorWorld;
        orphan.dynamicNpcs.clear();
        requireWorldStorageTest(!encodePersistentWorld(orphan, identity, bytes));
        auto observedInventory = dynamicEvidence;
        observedInventory.reference = 900;
        observedInventory.cell = west;
        observedInventory.contents.items["gold_001"] = 9;
        const auto targetInventory = dynamicInventoryTarget(dynamicEvidence, observedInventory, *exteriorId);
        requireWorldStorageTest(targetInventory.has_value() && targetInventory->cell == west
            && targetInventory->reference == observedInventory.reference);
        const auto inventoryPlan = planNpcInventoryRecovery(observedInventory, *targetInventory, true);
        requireWorldStorageTest(inventoryPlan && npcInventoryRecoveryWithoutGrants(*inventoryPlan));
        observedInventory.contents.items["gold_001"] = 1;
        const auto grantPlan = planNpcInventoryRecovery(observedInventory, *targetInventory, true);
        requireWorldStorageTest(grantPlan && !npcInventoryRecoveryWithoutGrants(*grantPlan));
        RakNet::BitStream dynamicInventoryPacket;
        requireWorldStorageTest(writeDynamicInventory(dynamicInventoryPacket, server, {*exteriorId, observedInventory, 7, 11}));
        unsigned char dynamicInventoryType{};
        RakNet::RakNetGUID dynamicInventorySender;
        std::uint32_t dynamicInventoryMarker{};
        std::uint8_t dynamicInventoryTag{};
        DynamicNpcInventory decodedInventory;
        requireWorldStorageTest(dynamicInventoryPacket.Read(dynamicInventoryType) && dynamicInventoryType == ID_MT_NPC_SNAPSHOT
            && dynamicInventoryPacket.Read(dynamicInventorySender) && dynamicInventorySender == server
            && dynamicInventoryPacket.Read(dynamicInventoryMarker) && dynamicInventoryMarker == dynamicNpcRecoveryMarker
            && dynamicInventoryPacket.Read(dynamicInventoryTag) && dynamicInventoryTag == dynamicNpcInventorySubtype
            && readDynamicInventory(dynamicInventoryPacket, decodedInventory)
            && decodedInventory.id == *exteriorId && decodedInventory.value == observedInventory
            && decodedInventory.visit == 7 && decodedInventory.sequence == 11);
        requireWorldStorageTest(freshDynamicInventoryObservation(decodedInventory, 7, 10)
            && !freshDynamicInventoryObservation(decodedInventory, 7, 11)
            && !freshDynamicInventoryObservation(decodedInventory, 8, 10));
        // RC4.8.7: portable AI archive and exact recovery transaction.
        DynamicAiPackage wanderAi;
        wanderAi.repeat = true; wanderAi.initialPosition = true;
        wanderAi.position = {1.f, 2.f, 3.f}; wanderAi.distance = 128;
        wanderAi.duration = 4; wanderAi.remaining = 2.f; wanderAi.timeOfDay = 8;
        DynamicAiPackage travelAi;
        travelAi.kind = DynamicAiKind::Travel; travelAi.position = {42.f, 12.f, 0.f};
        DynamicAiCheckpoint aiCheckpoint{*exteriorId, east, dynamicEvidence.base, {wanderAi, travelAi}};
        requireWorldStorageTest(validDynamicAiCheckpoint(aiCheckpoint));
        RakNet::BitStream aiPacket;
        requireWorldStorageTest(writeDynamicAi(aiPacket, server, {aiCheckpoint, 7, 11, 900}));
        unsigned char aiPacketType{};
        RakNet::RakNetGUID aiPacketSender;
        std::uint32_t aiPacketMarker{};
        std::uint8_t aiPacketTag{};
        DynamicAiMessage decodedAi;
        requireWorldStorageTest(aiPacket.Read(aiPacketType) && aiPacketType == ID_MT_NPC_SNAPSHOT
            && aiPacket.Read(aiPacketSender) && aiPacketSender == server
            && aiPacket.Read(aiPacketMarker) && aiPacketMarker == dynamicNpcRecoveryMarker
            && aiPacket.Read(aiPacketTag) && aiPacketTag == dynamicNpcAiObservationSubtype
            && readDynamicAi(aiPacket, decodedAi)
            && decodedAi.state == aiCheckpoint && decodedAi.visit == 7
            && decodedAi.sequence == 11 && decodedAi.nativeRef == 900);
        auto invalidAi = aiCheckpoint;
        invalidAi.packages.front().remaining = -1.f;
        requireWorldStorageTest(!validDynamicAiCheckpoint(invalidAi));
        invalidAi = aiCheckpoint;
        invalidAi.packages.back().position[0] = std::numeric_limits<float>::infinity();
        requireWorldStorageTest(!validDynamicAiCheckpoint(invalidAi));
        invalidAi = aiCheckpoint;
        invalidAi.packages.resize(maxDynamicAiPackages + 1);
        requireWorldStorageTest(!validDynamicAiCheckpoint(invalidAi));
        auto aiWorld = exteriorWorld;
        aiWorld.dynamicAi.emplace(*exteriorId, aiCheckpoint);
        requireWorldStorageTest(encodePersistentWorld(aiWorld, identity, bytes)
            && decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicAi.at(*exteriorId) == aiCheckpoint);
        auto wrongAiWorld = aiWorld;
        wrongAiWorld.dynamicAi.at(*exteriorId).base = "wrong-base";
        requireWorldStorageTest(!encodePersistentWorld(wrongAiWorld, identity, bytes));
        requireWorldStorageTest(encodePersistentWorld(aiWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 16;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        requireWorldStorageTest(encodePersistentWorld(exteriorWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 16;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicAi.empty());
        const DynamicNpcInventoryOffer inventoryTransaction{*exteriorId,
            {decodedInventory.value, *targetInventory}, 7, 11};
        requireWorldStorageTest(dynamicInventoryOfferMatches(inventoryTransaction, decodedInventory));
        auto staleInventoryTransaction = inventoryTransaction;
        ++staleInventoryTransaction.sequence;
        requireWorldStorageTest(!dynamicInventoryOfferMatches(staleInventoryTransaction, decodedInventory));
        staleInventoryTransaction = inventoryTransaction;
        ++staleInventoryTransaction.visit;
        requireWorldStorageTest(!dynamicInventoryOfferMatches(staleInventoryTransaction, decodedInventory));
        RakNet::BitStream transactionPacket;
        requireWorldStorageTest(writeDynamicInventoryOffer(transactionPacket, server, inventoryTransaction));
        unsigned char transactionType{};
        RakNet::RakNetGUID transactionSender;
        std::uint32_t transactionMarker{};
        std::uint8_t transactionTag{};
        DynamicNpcInventoryOffer decodedTransaction;
        requireWorldStorageTest(transactionPacket.Read(transactionType) && transactionType == ID_MT_NPC_SNAPSHOT
            && transactionPacket.Read(transactionSender) && transactionSender == server
            && transactionPacket.Read(transactionMarker) && transactionMarker == dynamicNpcRecoveryMarker
            && transactionPacket.Read(transactionTag) && transactionTag == dynamicNpcInventoryOfferSubtype
            && readDynamicInventoryOffer(transactionPacket, decodedTransaction)
            && dynamicInventoryOfferMatches(decodedTransaction, decodedInventory));
        // RC4.8.8: permanent targets, same-world migration and exact transaction outcomes.
        auto targetAiWorld = aiWorld;
        auto targetAiRecord = targetAiWorld.dynamicNpcs.at(*exteriorId);
        const auto persistentTarget = *exteriorId + 1;
        targetAiRecord.sequence = persistentTarget;
        targetAiRecord.actors.front().reference = persistentTarget;
        targetAiRecord.actors.front().baseId = "fixture-target";
        targetAiWorld.dynamicNpcs.emplace(persistentTarget, targetAiRecord);
        DynamicAiPackage followAi;
        followAi.kind = DynamicAiKind::Follow; followAi.targetId = persistentTarget;
        followAi.targetBase = "fixture-target"; followAi.alwaysFollow = true; followAi.active = true;
        followAi.repeat = true;
        DynamicAiPackage escortAi;
        escortAi.kind = DynamicAiKind::Escort; escortAi.targetId = persistentTarget;
        escortAi.targetBase = "fixture-target"; escortAi.destinationCell = "fixture-cell";
        escortAi.duration = 4; escortAi.remaining = 2.f; escortAi.position = {2.f, 3.f, 4.f};
        auto targetAiCheckpoint = aiCheckpoint;
        targetAiCheckpoint.packages = {wanderAi, followAi, escortAi, travelAi};
        requireWorldStorageTest(validDynamicAiCheckpoint(targetAiCheckpoint)
            && dynamicAiTargetsMatch(targetAiCheckpoint, targetAiWorld.dynamicNpcs, true));
        targetAiWorld.dynamicAi.insert_or_assign(*exteriorId, targetAiCheckpoint);
        requireWorldStorageTest(encodePersistentWorld(targetAiWorld, identity, bytes)
            && decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicAi.at(*exteriorId) == targetAiCheckpoint);
        bytes[worldStorageMagic.size()] = 17;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        requireWorldStorageTest(encodePersistentWorld(aiWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 17;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicAi.at(*exteriorId) == aiCheckpoint);
        auto missingTargetWorld = targetAiWorld;
        missingTargetWorld.dynamicNpcs.erase(persistentTarget);
        requireWorldStorageTest(!encodePersistentWorld(missingTargetWorld, identity, bytes));
        auto wrongTargetAi = targetAiCheckpoint;
        wrongTargetAi.packages[1].targetId = *exteriorId;
        requireWorldStorageTest(!validDynamicAiCheckpoint(wrongTargetAi));
        wrongTargetAi = targetAiCheckpoint;
        wrongTargetAi.packages[1].targetBase = "wrong-target";
        requireWorldStorageTest(!dynamicAiTargetsMatch(wrongTargetAi, targetAiWorld.dynamicNpcs));
        auto movedAiRecord = targetAiWorld.dynamicNpcs.at(*exteriorId);
        movedAiRecord.cell = west;
        movedAiRecord.actors.front().position[0] = -1.f;
        auto movedAiCheckpoint = targetAiCheckpoint;
        requireWorldStorageTest(migrateDynamicAiCheckpoint(movedAiCheckpoint, movedAiRecord)
            && movedAiCheckpoint.cell == west && movedAiCheckpoint.packages == targetAiCheckpoint.packages
            && dynamicAiTargetsMatch(movedAiCheckpoint, targetAiWorld.dynamicNpcs, true));
        auto distantTargets = targetAiWorld.dynamicNpcs;
        auto& distantTarget = distantTargets.at(persistentTarget);
        distantTarget.cell = PlayerCell::exterior(east.id, east.x + 3, east.y);
        distantTarget.actors.front().position[0] = static_cast<float>(distantTarget.cell.x) * 8192.f + 1.f;
        requireWorldStorageTest(!dynamicAiTargetsMatch(movedAiCheckpoint, distantTargets, true));
        movedAiRecord.cell = PlayerCell::interior("fixture-other");
        requireWorldStorageTest(!migrateDynamicAiCheckpoint(movedAiCheckpoint, movedAiRecord));
        DynamicNpcInventory committedInventory{inventoryTransaction.id, inventoryTransaction.value.target, 7, 12, 11};
        requireWorldStorageTest(dynamicInventoryCommitMatches(inventoryTransaction, committedInventory));
        auto wrongCommit = committedInventory;
        wrongCommit.appliedOffer = 10;
        requireWorldStorageTest(!dynamicInventoryCommitMatches(inventoryTransaction, wrongCommit));
        wrongCommit = committedInventory;
        wrongCommit.value.contents.items["gold_001"] += 1;
        requireWorldStorageTest(!dynamicInventoryCommitMatches(inventoryTransaction, wrongCommit));
        wrongCommit = committedInventory;
        ++wrongCommit.visit;
        requireWorldStorageTest(!dynamicInventoryCommitMatches(inventoryTransaction, wrongCommit));
        // RC4.8.9: session targets must never be written to a durable archive.
        auto playerFollowAi = followAi;
        playerFollowAi.kind = DynamicAiKind::FollowPlayer;
        playerFollowAi.targetId = 0;
        playerFollowAi.targetBase = "player";
        playerFollowAi.playerTarget = 42;
        auto playerAiCheckpoint = aiCheckpoint;
        playerAiCheckpoint.packages = {playerFollowAi};
        requireWorldStorageTest(validDynamicAiCheckpoint(playerAiCheckpoint)
            && sessionOnlyDynamicAi(playerAiCheckpoint.packages));
        RakNet::BitStream playerAiPacket;
        requireWorldStorageTest(writeDynamicAi(playerAiPacket, server, {playerAiCheckpoint, 7, 11, 900}));
        unsigned char playerAiType{};
        RakNet::RakNetGUID playerAiSender;
        std::uint32_t playerAiMarker{};
        std::uint8_t playerAiTag{};
        DynamicAiMessage decodedPlayerAi;
        requireWorldStorageTest(playerAiPacket.Read(playerAiType) && playerAiType == ID_MT_NPC_SNAPSHOT
            && playerAiPacket.Read(playerAiSender) && playerAiSender == server
            && playerAiPacket.Read(playerAiMarker) && playerAiMarker == dynamicNpcRecoveryMarker
            && playerAiPacket.Read(playerAiTag) && playerAiTag == dynamicNpcAiObservationSubtype
            && readDynamicAi(playerAiPacket, decodedPlayerAi) && decodedPlayerAi.state == playerAiCheckpoint);
        auto playerAiWorld = aiWorld;
        playerAiWorld.dynamicAi.insert_or_assign(*exteriorId, playerAiCheckpoint);
        requireWorldStorageTest(!encodePersistentWorld(playerAiWorld, identity, bytes));
        auto receiptWorld = targetAiWorld;
        auto receiptResult = committedInventory.value;
        receiptResult.reference = *exteriorId;
        const DynamicNpcRecoveryReceipt recoveryReceipt{1, receiptResult};
        receiptWorld.dynamicRecoveryReceipts.emplace(*exteriorId, recoveryReceipt);
        requireWorldStorageTest(encodePersistentWorld(receiptWorld, identity, bytes)
            && decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicRecoveryReceipts.at(*exteriorId) == recoveryReceipt);
        bytes[worldStorageMagic.size()] = 18;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        requireWorldStorageTest(encodePersistentWorld(targetAiWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 18;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicRecoveryReceipts.empty());
        auto orphanReceipt = receiptWorld;
        orphanReceipt.dynamicInventories.erase(*exteriorId);
        requireWorldStorageTest(!encodePersistentWorld(orphanReceipt, identity, bytes));
        // RC4.9: Activate remains an archived intent, never a recovery grant.
        DynamicAiPackage activateAi;
        activateAi.kind = DynamicAiKind::ActivateIntent;
        activateAi.targetBase = "fixture-door";
        auto activateCheckpoint = aiCheckpoint;
        activateCheckpoint.packages = {wanderAi, activateAi, travelAi};
        requireWorldStorageTest(validDynamicAiCheckpoint(activateCheckpoint)
            && !executableDynamicAi(activateCheckpoint.packages));
        RakNet::BitStream blockedActivation;
        requireWorldStorageTest(!writeDynamicAi(blockedActivation, server, {activateCheckpoint, 7, 11, 900}, true));
        auto activationWorld = receiptWorld;
        activationWorld.dynamicAi.insert_or_assign(*exteriorId, activateCheckpoint);
        requireWorldStorageTest(validUnifiedDynamicArchive(activationWorld)
            && encodePersistentWorld(activationWorld, identity, bytes)
            && decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicAi.at(*exteriorId) == activateCheckpoint);
        bytes[worldStorageMagic.size()] = 19;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        requireWorldStorageTest(encodePersistentWorld(receiptWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 19;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Valid
            && loaded.dynamicRecoveryReceipts.at(*exteriorId) == recoveryReceipt);
        auto wrongActorKeyWorld = receiptWorld;
        auto& wrongActorRecord = wrongActorKeyWorld.dynamicNpcs.at(*exteriorId);
        ++wrongActorRecord.sequence;
        requireWorldStorageTest(!validUnifiedDynamicArchive(wrongActorKeyWorld));
        // Pure exchange planning conserves total stack counts and refuses
        // stale revisions, equipped copies and insufficient quantities.
        auto exchangeNpc = receiptResult;
        exchangeNpc.contents.items.clear();
        exchangeNpc.contents.items.emplace("gold_001", 8u);
        exchangeNpc.equipment.fill({});
        exchangeNpc.equipmentKnown = true;
        PlayerInventory exchangePlayer{3, {{"gold_001", 2}}};
        DynamicInventoryExchange exchange{*exteriorId, 3, exchangeNpc, "gold_001", 3, true};
        const auto exchangePlan = planDynamicInventoryExchange(exchange, exchangeNpc, exchangePlayer);
        requireWorldStorageTest(exchangePlan && exchangePlan->npc.contents.items.at("gold_001") == 5
            && exchangePlan->player.items.at("gold_001") == 5 && exchangePlan->player.revision == 4);
        exchange.takeFromNpc = false;
        exchange.count = 2;
        const auto depositPlan = planDynamicInventoryExchange(exchange, exchangeNpc, exchangePlayer);
        requireWorldStorageTest(depositPlan && depositPlan->npc.contents.items.at("gold_001") == 10
            && !depositPlan->player.items.contains("gold_001"));
        ++exchange.playerRevision;
        requireWorldStorageTest(!planDynamicInventoryExchange(exchange, exchangeNpc, exchangePlayer));
        exchange.playerRevision = 3;
        exchange.takeFromNpc = true;
        exchange.count = 8;
        exchangeNpc.equipment[0] = "gold_001";
        exchange.expectedNpc = exchangeNpc;
        requireWorldStorageTest(!planDynamicInventoryExchange(exchange, exchangeNpc, exchangePlayer));
        // RC4.9.1: recovery metadata must correspond to this exact request,
        // including a new nonce when a native reference is reused.
        const DynamicAiMessage recoveryAi{aiCheckpoint, claim.visit, claim.nonce, claim.nativeRef};
        requireWorldStorageTest(dynamicAiRecoveryMatches(recoveryAi, claim));
        auto retriedClaim = claim;
        ++retriedClaim.nonce;
        requireWorldStorageTest(!dynamicAiRecoveryMatches(recoveryAi, retriedClaim));
        auto invalidNonce = claim;
        invalidNonce.nonce = 0;
        requireWorldStorageTest(!validDynamicNpcAdoption(invalidNonce));
        auto unknownRecovery = recoveryAi;
        unknownRecovery.state.known = false;
        unknownRecovery.state.packages.clear();
        requireWorldStorageTest(dynamicAiRecoveryMatches(unknownRecovery, claim));
        RakNet::BitStream noAiPacket;
        requireWorldStorageTest(writeDynamicAi(noAiPacket, server, unknownRecovery, true));
        unsigned char noAiType{};
        RakNet::RakNetGUID noAiSender;
        std::uint32_t noAiMarker{};
        std::uint8_t noAiTag{};
        DynamicAiMessage noAiDecoded;
        requireWorldStorageTest(noAiPacket.Read(noAiType) && noAiType == ID_MT_NPC_SNAPSHOT
            && noAiPacket.Read(noAiSender) && noAiSender == server
            && noAiPacket.Read(noAiMarker) && noAiMarker == dynamicNpcRecoveryMarker
            && noAiPacket.Read(noAiTag) && noAiTag == dynamicNpcAiRecoverySubtype
            && readDynamicAi(noAiPacket, noAiDecoded) && !noAiDecoded.state.known
            && dynamicAiRecoveryMatches(noAiDecoded, claim));
        RakNet::BitStream unknownDisk;
        requireWorldStorageTest(!writeDynamicAi(unknownDisk, server, unknownRecovery, false, true));
        // RC4.9.2: exchange quotes are round-trip checked independently
        // of the pure planner and cannot carry a client-supplied success.
        DynamicExchangeQuote quote{claim.visit, 9, claim.nativeRef, exchange, false};
        quote.exchange.count = 1;
        requireWorldStorageTest(validDynamicExchangeQuote(quote));
        RakNet::BitStream quoteRequest;
        requireWorldStorageTest(writeDynamicExchangeQuote(quoteRequest, server, quote, false));
        unsigned char quoteType{};
        RakNet::RakNetGUID quoteSender;
        std::uint32_t quoteMarker{};
        std::uint8_t quoteSubtype{};
        DynamicExchangeQuote decodedQuote;
        requireWorldStorageTest(quoteRequest.Read(quoteType) && quoteType == ID_MT_NPC_SNAPSHOT
            && quoteRequest.Read(quoteSender) && quoteSender == server
            && quoteRequest.Read(quoteMarker) && quoteMarker == dynamicNpcRecoveryMarker
            && quoteRequest.Read(quoteSubtype) && quoteSubtype == dynamicNpcExchangeQuoteRequestSubtype
            && readDynamicExchangeQuote(quoteRequest, decodedQuote, false)
            && sameDynamicExchangeQuote(decodedQuote, quote) && !decodedQuote.feasible);
        auto differentQuote = quote;
        ++differentQuote.nonce;
        requireWorldStorageTest(!sameDynamicExchangeQuote(quote, differentQuote));
        differentQuote = quote;
        ++differentQuote.exchange.playerRevision;
        requireWorldStorageTest(!sameDynamicExchangeQuote(quote, differentQuote));
        auto quoteResult = quote;
        quoteResult.feasible = true;
        RakNet::BitStream rejectedQuote;
        requireWorldStorageTest(!writeDynamicExchangeQuote(rejectedQuote, server, quoteResult, false));
        RakNet::BitStream acceptedQuote;
        requireWorldStorageTest(writeDynamicExchangeQuote(acceptedQuote, server, quoteResult, true)
            && acceptedQuote.Read(quoteType) && acceptedQuote.Read(quoteSender)
            && acceptedQuote.Read(quoteMarker) && acceptedQuote.Read(quoteSubtype)
            && quoteSubtype == dynamicNpcExchangeQuoteResultSubtype
            && readDynamicExchangeQuote(acceptedQuote, decodedQuote, true)
            && decodedQuote.feasible && sameDynamicExchangeQuote(decodedQuote, quote));
        auto crowdedWorld = state;
        auto crowdedBatch = seed;
        crowdedBatch.actors.clear();
        for (unsigned i = 1; i <= maxNpcStates; ++i)
        {
            auto actor = seed.actors.front();
            actor.reference = i;
            crowdedBatch.actors.push_back(actor);
        }
        crowdedWorld.npcs.insert_or_assign(cell, crowdedBatch);
        // A partial overflow must invalidate a complete seed, not erase old
        // identities or falsely advertise a recoverable cell.
        auto overflowNpcs = crowdedWorld.npcs;
        auto overflowActor = crowdedBatch.actors.front();
        overflowActor.reference = maxNpcStates + 1;
        NpcBatch overflow{2, cell, {overflowActor}, false};
        requireWorldStorageTest(observePersistentNpcs(overflowNpcs, overflow)
            && !overflowNpcs.at(cell).complete
            && overflowNpcs.at(cell).actors == crowdedBatch.actors
            && !recoverableNpcCells(overflowNpcs).contains(cell));
        requireWorldStorageTest(!observePersistentNpcs(overflowNpcs, overflow));
        auto conflictingNpc = crowdedBatch;
        conflictingNpc.actors.front().baseId = "conflicting-base";
        requireWorldStorageTest(!observePersistentNpcs(overflowNpcs, conflictingNpc)
            || !overflowNpcs.at(cell).complete);
        requireWorldStorageTest(overflowNpcs.at(cell).actors.front().baseId == crowdedBatch.actors.front().baseId);
        requireWorldStorageTest(observePersistentNpcs(overflowNpcs, crowdedBatch)
            && recoverableNpcCells(overflowNpcs).contains(cell));
        const auto crowdedPath = directory / "crowded-mod-cell.mtw";
        savePersistentWorld(crowdedPath, identity, crowdedWorld);
        requireWorldStorageTest(readPersistentWorld(crowdedPath, identity, loaded) == Status::Valid
            && loaded.npcs.at(cell).actors == crowdedBatch.actors);
        requireWorldStorageTest(encodePersistentWorld(crowdedWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 12;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        auto scriptWorld = state;
        scriptWorld.globals.values.emplace("mt_shared_mod_fixture_stage", SharedGlobalValue{'l', 20});
        scriptWorld.globals.values.emplace("mt_shared_event_fixture", SharedGlobalValue{'l', 1});
        const auto scriptPath = directory / "script-state.mtw";
        savePersistentWorld(scriptPath, identity, scriptWorld);
        requireWorldStorageTest(readPersistentWorld(scriptPath, identity, loaded) == Status::Valid
            && loaded.globals.values == scriptWorld.globals.values);
        requireWorldStorageTest(encodePersistentWorld(scriptWorld, identity, bytes));
        bytes[worldStorageMagic.size()] = 11;
        bytes.resize(bytes.size() - 4);
        storageU32(bytes, worldStorageChecksum(bytes, bytes.size()));
        requireWorldStorageTest(decodePersistentWorld(bytes, identity, loaded) == Status::Invalid);
        auto dropProgress = state.cells.at(cell);
        ObjectState serverDrop{sharedDropFile, 3, "gold_001", ObjectKind::GroundItem, true, 1};
        dropProgress.archive->objects.push_back(serverDrop);
        requireWorldStorageTest(!validCellProgress(dropProgress));
        dropProgress.revision = 3;
        requireWorldStorageTest(validCellProgress(dropProgress));
        // Keep the valid primary intact even if a different world occupies its backup path.
        const auto other = directory / "other.mtw";
        savePersistentWorld(other, "different-profile", state);
        fs::copy_file(other, backup, fs::copy_options::overwrite_existing);
        refused = false;
        try { savePersistentWorld(path, identity, state); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused && readPersistentWorld(path, identity, loaded) == Status::Valid
            && loaded.world.values.hour == 8.f && readPersistentWorld(backup, "different-profile", loaded) == Status::Valid);

        // Startup must refuse incompatible generations before admitting players.
        refused = false;
        try { loadPersistentWorld(path, identity, loaded); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused);
        const auto recovery = directory / "interrupted.mtw";
        const auto recoveryBackup = storageSibling(recovery, ".bak");
        const auto recoveryStage = storageSibling(recovery, ".tmp");
        const auto recoveryBackupStage = storageSibling(recovery, ".bak.tmp");
        requireWorldStorageTest(loadPersistentWorld(recovery, identity, loaded) == WorldLoadSource::NewWorld
            && !loaded.world.revision);
        savePersistentWorld(recovery, identity, state);
        fs::rename(recovery, recoveryStage);
        // A direct save must not truncate the only valid staged generation.
        refused = false;
        try { savePersistentWorld(recovery, identity, state); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused && readPersistentWorld(recoveryStage, identity, loaded) == Status::Valid);
        requireWorldStorageTest(loadPersistentWorld(recovery, identity, loaded) == WorldLoadSource::RecoveredTemporary
            && loaded.world.values.hour == 9.f && loaded.quests == state.quests
            && !fs::exists(recoveryStage));
        requireWorldStorageTest(readPersistentWorld(recovery, identity, loaded) == Status::Valid);
        auto newer = state;
        ++newer.world.revision; newer.world.values.hour = 10.f;
        savePersistentWorld(recovery, identity, newer);
        fs::copy_file(recovery, recoveryStage);
        requireWorldStorageTest(loadPersistentWorld(recovery, identity, loaded) == WorldLoadSource::Primary
            && loaded.world.values.hour == 10.f);
        { std::ofstream corrupt(recovery, std::ios::binary | std::ios::trunc); corrupt << "invalid"; }
        refused = false;
        try { loadPersistentWorld(recovery, identity, loaded); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused && readPersistentWorld(recovery, identity, loaded) == Status::Invalid
            && fs::exists(recoveryStage));
        requireWorldStorageTest(loadPersistentWorld(recovery, identity, loaded, true) == WorldLoadSource::Backup
            && loaded.world.values.hour == 9.f && fs::exists(recoveryStage));
        fs::remove(recoveryBackup);
        refused = false;
        try { loadPersistentWorld(recovery, identity, loaded); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused && fs::exists(recoveryStage));
        requireWorldStorageTest(loadPersistentWorld(recovery, identity, loaded, true) == WorldLoadSource::RecoveredTemporary
            && loaded.world.values.hour == 10.f && !fs::exists(recoveryStage));
        fs::rename(recovery, recoveryBackupStage);
        refused = false;
        try { loadPersistentWorld(recovery, identity, loaded); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused && fs::exists(recoveryBackupStage) && !fs::exists(recovery));
        requireWorldStorageTest(loadPersistentWorld(recovery, identity, loaded, true) == WorldLoadSource::RecoveredBackupTemporary
            && loaded.world.values.hour == 10.f && !fs::exists(recoveryBackupStage));
        // Wrong-identity staged files are preserved even beside a valid primary.
        fs::copy_file(other, recoveryStage);
        refused = false;
        try { savePersistentWorld(recovery, identity, state); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused && readPersistentWorld(recoveryStage, "different-profile", loaded) == Status::Valid
            && readPersistentWorld(recovery, identity, loaded) == Status::Valid && loaded.world.values.hour == 10.f);
        fs::remove(recoveryStage);
        fs::remove(recovery);
        { std::ofstream corrupt(recoveryStage, std::ios::binary | std::ios::trunc); corrupt << "partial"; }
        refused = false;
        try { loadPersistentWorld(recovery, identity, loaded); } catch (const std::exception&) { refused = true; }
        requireWorldStorageTest(refused && !fs::exists(recovery) && fs::exists(recoveryStage));
    }
}
