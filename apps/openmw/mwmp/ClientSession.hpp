#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <components/openmw-mp/PlayerSnapshot.hpp>
#include <components/openmw-mp/PlayerInventory.hpp>
#include <components/openmw-mp/PlayerJournal.hpp>
#include <components/openmw-mp/QuestAuthority.hpp>
#include <components/openmw-mp/CoopParty.hpp>
#include <components/openmw-mp/WorldSync.hpp>
#include <components/openmw-mp/RegionalWeather.hpp>
#include <components/openmw-mp/GlobalSync.hpp>
#include <components/openmw-mp/ContainerTransfer.hpp>
#include <components/openmw-mp/DialogueSession.hpp>
#include <components/openmw-mp/PlayerStatistics.hpp>
#include <components/openmw-mp/PlayerInteraction.hpp>
#include <components/openmw-mp/MultiplayerUi.hpp>
#include <components/openmw-mp/ServerAddress.hpp>
#include <map>
#include <components/openmw-mp/NpcBinding.hpp>
#include <components/openmw-mp/PersistentDynamicInventory.hpp>
#include <components/openmw-mp/PersistentDynamicAi.hpp>
#include <components/openmw-mp/NpcCombatClaim.hpp>
#include <components/openmw-mp/DeferredNpcHit.hpp>
#include <optional>
#include <components/openmw-mp/ObjectBinding.hpp>

namespace mwmp
{
    using NpcOwnerCell = std::pair<RemotePlayerId, PlayerCell>;
    using ClientManifest = std::vector<std::pair<std::string, std::uint32_t>>;
    std::uint32_t clientFileChecksum(const std::filesystem::path& path);

    // Transport and application bootstrap only. Owns the peer until engine exit.
    class ClientSession
    {
    public:
        ClientSession();
        ~ClientSession();
        ClientSession(const ClientSession&) = delete;
        ClientSession& operator=(const ClientSession&) = delete;
        int connect(unsigned short port, const ClientManifest& manifest, const std::string& name,
            const std::string& address = "127.0.0.1");
        const std::string& serverAddress() const { return mLastAddress; }
        unsigned short serverPort() const { return mLastPort; }
        bool poll();
        bool isConnected() const;
        SessionUiState uiState() const;
        bool isMuted(RemotePlayerId id) const;
        bool canReconnect() const;
        std::uint64_t sessionGeneration() const;
        int reconnect();
        bool publishSnapshot(const PlayerCell& cell, const std::array<float, 3>& position,
                             const std::array<float, 3>& rotation, const PlayerAppearance& appearance = {}, const PlayerMotion& motion = {});
        struct InteractionEvent
        {
            enum class Kind { Joined, Left, Chat };
            Kind kind;
            RemotePlayerId guid;
            PlayerIdentity identity;
            std::string text;
        };
        std::uint64_t playerSnapshotsSuppressed() const;
        bool requestDoor(const PlayerCell& cell, ObjectState door);
        bool requestWorldInteraction(const PlayerCell& cell, ObjectState object, WorldInteraction action);
        std::vector<ObjectBatch> takeDoorRequests();
        bool publishObjects(const PlayerCell& cell, const std::vector<ObjectState>& objects, bool complete = false,
            bool suppressUnchanged = false);
        const std::map<NpcOwnerCell, ObjectBatch>& objectSnapshots() const;
        bool hasRemoteObjectAuthority(const PlayerCell& cell) const;
        bool hasLocalObjectAuthority(const PlayerCell& cell) const;
        unsigned objectAuthorityReleases() const;
        unsigned objectExpiredCount() const;
        unsigned objectSuppressedCount() const;
        bool isObjectSnapshotFresh(const NpcOwnerCell& key) const;
        void setObjectBindingSummary(const ObjectBindingSummary& summary);
        const ObjectBindingSummary& objectBindingSummary() const;
        void setDoorsChanged(unsigned count);
        unsigned doorsChanged() const;
        void setContainersChanged(unsigned count);
        unsigned containersChanged() const;
        void setObjectTransformsChanged(unsigned count);
        unsigned objectTransformsChanged() const;
        void setObjectLifecycleCounts(unsigned replicas, unsigned spawned, unsigned despawned, unsigned conflicts);
        std::array<unsigned, 4> objectLifecycleCounts() const;
        bool requestNpcCombat(const PlayerCell& cell, std::int32_t file, std::uint32_t ref, const std::string& base,
            const DeferredNpcHit& hit = {});
        struct CombatGrant { NpcCombatClaim claim; NpcBatch seed; DeferredNpcHit hit; bool confirmed = false; };
        std::optional<CombatGrant> takeNpcCombatGrant();
        bool confirmNpcCombatGrant(const CombatGrant& grant);
        bool isNpcHandoffPending(const PlayerCell& cell) const;
        void finishNpcCombatGrant(const CombatGrant& grant);
        bool hasLocalNpcAuthority(const PlayerCell& cell) const;
        bool publishNpcs(const PlayerCell& cell, const std::vector<NpcState>& actors, bool complete = false,
            const DynamicNpcSavedHints& hints = {});
        bool publishNpcInventoryEvidence(const NpcInventoryEvidence& evidence);
        bool publishDynamicNpcInventory(const NpcInventoryEvidence& evidence);
        bool requestDynamicExchangeQuote(const NpcInventoryEvidence& observed, const std::string& item,
            std::uint32_t count, bool takeFromNpc);
        std::optional<DynamicExchangeQuote> takeDynamicExchangeQuote();
        bool publishDynamicNpcAi(const PlayerCell& cell, const NpcState& actor, const std::optional<DynamicAiSequence>& packages);
        std::optional<DynamicAiSequence> takeDynamicNpcAi(const PlayerCell& cell, std::uint32_t id, std::uint32_t nativeRef, const std::string& base);
        std::optional<NpcInventoryRecoveryOffer> takeDynamicNpcInventoryRecovery(const NpcInventoryEvidence& observed);
        void finishDynamicNpcInventoryRecovery(const NpcInventoryEvidence& observed, bool success);
        std::optional<NpcInventoryRecoveryOffer> takeNpcInventoryRecovery(const NpcInventoryEvidence& observed);
        const std::map<NpcOwnerCell, NpcBatch>& npcSnapshots() const;
        std::optional<NpcBatch> takeNpcRecoverySeed(const PlayerCell& cell);
        const NpcBatch* dynamicNpcRecovery(const PlayerCell& cell) const;
        enum class DynamicNpcLocalState { None, Publishing, Active };
        bool requestDynamicNpcAdoption(const PlayerCell& cell, std::uint32_t id, std::uint32_t nativeRef);
        DynamicNpcLocalState dynamicNpcAdoptionState(const PlayerCell& cell, std::uint32_t id, std::uint32_t nativeRef);
        std::optional<std::uint32_t> persistentNpcId(const PlayerCell& cell, std::uint32_t localReference) const;
        std::string persistentNpcWorld(const PlayerCell& cell, std::uint32_t localReference) const;
        std::optional<std::uint32_t> persistentNpcReference(const PlayerCell& source, std::uint32_t id) const;
        bool hasPendingNpcRecovery() const;
        bool isLocalPlayer(RemotePlayerId id) const;
        RemotePlayerId localPlayerId() const;
        bool isNpcSnapshotFresh(const NpcOwnerCell& key) const;
        unsigned observedNpcTargets() const;
        bool hasRemoteNpcAuthority(const PlayerCell& cell) const;
        void setNpcAppliedCount(unsigned count);
        unsigned npcAppliedCount() const;
        unsigned npcExpiredCount() const;
        unsigned npcSuppressedCount() const;
        void setNpcBindingSummary(const NpcBindingSummary& summary);
        const NpcBindingSummary& npcBindingSummary() const;
        bool sendChat(std::string_view text);
        const std::map<RemotePlayerId, PlayerIdentity>& roster() const;
        std::vector<InteractionEvent> takeInteractionEvents();
        bool setMuted(std::uint16_t slot, bool muted);
        bool publishStatistics(const StatisticsValues& values);
        const PlayerStatistics& acknowledgedStatistics() const;
        const std::map<RemotePlayerId, PlayerStatistics>& remoteStatistics() const;
        bool publishDialogue(const DialogueValues& values, bool newOpening = false);
        std::uint32_t lastDialogueRevision() const;
        bool hasDialogueGrant(const DialogueValues& actor) const;
        const DialogueSession& acknowledgedDialogue() const;
        const std::map<RemotePlayerId, DialogueSession>& remoteDialogues() const;
        const PartyDialogueHistory& partyDialogueHistory() const;
        bool isDialogueFresh(RemotePlayerId owner) const;
        bool isJournalFresh(RemotePlayerId owner) const;
        bool publishRegionWeather(const PlayerCell& cell, const std::string& region, std::int32_t target);
        const RegionalWeather& regionalWeather() const;
        bool publishGlobals(const SharedGlobals& values);
        const GlobalCheckpoint& sharedGlobals() const;
        const CellProgressMap& cellProgress() const;
        bool worldReplayReady() const;
        bool worldWasRecovered() const;
        bool publishWorld(const WorldValues& values);
        const SharedWorld& sharedWorld() const;
        bool publishJournal(const JournalValues& values);
        const PlayerJournal& acknowledgedJournal() const;
        const std::map<RemotePlayerId, PlayerJournal>& remoteJournals() const;
        const QuestAuthoritySnapshot& questAuthority() const;
        const PartyState& party() const;
        bool partyReady() const;
        void configurePartyIdentity(const std::filesystem::path& directory, const std::string& address, unsigned short port);
        void ensurePartyIdentity();
        bool requestParty(PartyAction action, RemotePlayerId target = 0);
        bool requestWaypoint(PartyAction action, std::uint64_t target, std::uint64_t party, std::uint32_t revision, const PartyWaypoint* point = nullptr);
        bool authorizesPartyQuestStage(RemotePlayerId owner, const PlayerJournal& journal, const JournalRecord& next, bool finished) const;
        int serverPing() const;
        bool authorizesQuestStage(RemotePlayerId owner, const PlayerJournal& journal, const JournalRecord& next, bool finished) const;
        const ObjectState* sharedContainer(const PlayerCell& cell, ObjectKey key, std::string_view base) const;
        const ObjectState* sharedGroundStack(const PlayerCell& cell, ObjectKey key, std::string_view base) const;
        const NpcInventoryEvidence* sharedCorpseInventory(const PlayerCell& cell, NpcInventoryKey key) const;
        bool requestNpcLoot(const NpcInventoryEvidence& corpse, ContainerOp op, const std::string& item,
            std::uint32_t count, const InventoryItems& current);
        bool requestContainerTransfer(const PlayerCell& cell, const ObjectState& box, ContainerOp op,
            const std::string& item, std::uint32_t count, const InventoryItems& current,
            const std::function<bool()>& reserveDeposit = {});
        struct PendingTransfer
        {
            ContainerTransfer request;
            ContainerPlan plan;
            InventoryItems before;
            TransferStatus status = TransferStatus::Request;
            // Do not retry a native mutation that may have partially succeeded.
            bool settlementFailed = false;
        };
        // Called before any native reservation or network submission.
        void setTransferCheckpointHook(std::function<bool(const PendingTransfer&)> hook)
        { mTransferCheckpointHook = std::move(hook); }
        bool beginStartupRecoveryQuery(const ContainerTransfer& request);
        void endStartupRecoveryQuery();
        const PendingTransfer* pendingTransfer() const;
        void markTransferSettlementFailed();
        void finishTransfer();
        bool publishInventory(const InventoryItems& items);
        const PlayerInventory& acknowledgedInventory() const;
        const std::map<RemotePlayerId, PlayerInventory>& remoteInventories() const;
        const std::map<RemotePlayerId, PlayerSnapshot>& remoteSnapshots() const;
        bool isRemotePlayerFresh(RemotePlayerId id) const;
        void disconnect();
    private:
        int connectImpl(unsigned short port, const ClientManifest& manifest, const std::string& name,
            const std::string& address);
        std::function<bool(const PendingTransfer&)> mTransferCheckpointHook;
        std::uint64_t mSessionGeneration = 0;
        unsigned short mLastPort = 0;
        ClientManifest mLastManifest;
        std::string mLastName;
        std::string mLastAddress;
        std::string mPartyKey, mPartyEndpoint;
        unsigned short mPartyPort = 0;
        struct Impl;
        std::unique_ptr<Impl> mImpl;
    };

    int runClientConnectionCheck(int argc, char** argv);
}
