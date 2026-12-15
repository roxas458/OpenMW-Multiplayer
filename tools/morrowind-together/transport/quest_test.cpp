#include <components/openmw-mp/QuestStageSync.hpp>
#include <components/openmw-mp/PartyHudModel.hpp>
#include <components/openmw-mp/PartyJournalView.hpp>
#include <components/openmw-mp/CoopLanguage.hpp>
#include <limits>
#include <components/openmw-mp/CoopParty.hpp>
#include <components/openmw-mp/WorldStorage.hpp>
#include <components/openmw-mp/PartyIdentity.hpp>
#include <components/openmw-mp/Packets/Player/CoopParty.hpp>
#include <components/openmw-mp/QuestFollowPolicy.hpp>
#include <components/openmw-mp/GlobalSync.hpp>
#include <components/openmw-mp/QuestRewardSync.hpp>
#include <components/openmw-mp/QuestAuthority.hpp>
#include <components/openmw-mp/DialogueSession.hpp>
#include <iostream>
#include <source_location>
#include <stdexcept>

namespace
{
    void check(bool result, const std::source_location at = std::source_location::current())
    {
        if (!result) throw std::runtime_error("journal regression line " + std::to_string(at.line()));
    }
}

int main()
{
    using namespace mwmp;
    const auto center = partyScreenPoint(0., 0., 0., 1.);
    check(center && (*center)[0] == .5f && (*center)[1] == .5f);
    check(!partyScreenPoint(0., 0., 0., -1.));
    check(!partyScreenPoint(2., 0., 0., 1.));
    check(!partyScreenPoint(0., 0., 2., 1.));
    check(!partyScreenPoint(0., 0., 0., 0.));
    check(!partyScreenPoint(std::numeric_limits<double>::quiet_NaN(), 0., 0., 1.));
    check(partyDirection({0,0,0}, {0,10,0}) == 0u);
    check(partyDirection({0,0,0}, {10,10,0}) == 1u);
    check(partyDirection({0,0,0}, {10,0,0}) == 2u);
    check(partyDirection({0,0,0}, {0,-10,0}) == 4u);
    check(partyDirection({0,0,0}, {-10,0,0}) == 6u);
    check(!partyDirection({0,0,0}, {0,0,10}));
    PartyWaypointBook waypointBook;
    const PartyWaypoint here{PlayerCell::exterior("sys::default", 0, 0), {100,200,30}};
    check(waypointBook.apply(WaypointAction::Create, 0, 1, here));
    check(waypointBook.active == 1 && waypointBook.revision == 2);
    check(!waypointBook.apply(WaypointAction::Remove, 1, 1));
    check(waypointBook.apply(WaypointAction::Move, 1, 2, {here.cell, {120,200,30}}));
    check(waypointBook.apply(WaypointAction::Remove, 1, 3));
    check(waypointBook.active == 0 && waypointBook.points.empty() && waypointBook.nextId == 1);
    check(waypointBook.apply(WaypointAction::Create, 0, 4, here) && waypointBook.active == 2);
    check(!waypointBook.apply(WaypointAction::Create, 0, 5, {}));
    CoopPartyRegistry waypointRegistry;
    check(waypointRegistry.apply(1, PartyAction::Create));
    check(waypointRegistry.apply(2, PartyAction::Create));
    check(!waypointRegistry.applyWaypoint(2, 1, WaypointAction::Create, 0, 1, here));
    check(waypointRegistry.applyWaypoint(1, 1, WaypointAction::Create, 0, 1, here));
    check(waypointRegistry.state(2).waypoints.points.empty());
    RakNet::BitStream pointWire;
    check(writeWaypointBook(pointWire, waypointBook));
    PartyWaypointBook decodedBook;
    check(readWaypointBook(pointWire, decodedBook) && decodedBook == waypointBook);
    PartyWaypoint named = here;
    named.name = "Meeting"; named.description = "Near the inn"; named.planar = true;
    check(validPartyWaypoint(named) && waypointInMapScope(named, here.cell));
    check(waypointDistance(here.cell, {100,200,1000}, named) == 0.);
    check(!waypointInMapScope(named, PlayerCell::exterior("sys::default", 3, 0)));
    check(!waypointInMapScope(named, PlayerCell::interior("inn")));
    auto invalidPoint = named; invalidPoint.name = std::string(65, 'x');
    check(!validPartyWaypoint(invalidPoint));
    invalidPoint = named; invalidPoint.description = "\n";
    check(!validPartyWaypoint(invalidPoint));
    invalidPoint = named; invalidPoint.name = "\xff";
    check(!validPartyWaypoint(invalidPoint));
    check(waypointRegistry.apply(1, PartyAction::Invite, 3));
    check(waypointRegistry.apply(3, PartyAction::Accept, 1));
    check(!waypointRegistry.applyWaypoint(3, 1, WaypointAction::Create, 0, 2, named));
    check(waypointRegistry.applyWaypoint(1, 1, WaypointAction::ToggleMemberCreate, 0, 2));
    check(waypointRegistry.applyWaypoint(3, 1, WaypointAction::Create, 0, 3, named));
    check(waypointRegistry.state(3).waypoints.active == 1);
    check(!waypointRegistry.applyWaypoint(3, 1, WaypointAction::Remove, 1, 4));
    check(waypointRegistry.applyWaypoint(1, 1, WaypointAction::SetCategory, 2, 4));
    const auto richBook = waypointRegistry.state(1).waypoints;
    check(richBook.points.at(2).category == WaypointCategory::Meeting && richBook.points.at(2).name == named.name);
    RakNet::BitStream richWire;
    check(writeWaypointBook(richWire, richBook));
    check(readWaypointBook(richWire, decodedBook) && decodedBook == richBook);
    // v23 waypoint archive had only coordinates; new fields default safely.
    RakNet::BitStream legacyWire;
    legacyWire.Write(static_cast<std::uint32_t>(2)); legacyWire.Write(static_cast<std::uint64_t>(1));
    legacyWire.Write(static_cast<std::uint64_t>(1)); legacyWire.Write(static_cast<std::uint8_t>(1));
    legacyWire.Write(static_cast<std::uint64_t>(1)); writeCell(legacyWire, here.cell);
    for (auto v : here.position) legacyWire.Write(v);
    check(readWaypointBook(legacyWire, decodedBook, true));
    check(decodedBook.points.at(1) == here && !decodedBook.memberCreate);
    check(partyGlobalMapPosition(PlayerCell::exterior("sys::default", 0, 0), {0,0,0}));
    check(!partyGlobalMapPosition(PlayerCell::exterior("other", 0, 0), {0,0,0}));
    check(!partyGlobalMapPosition(PlayerCell::interior("Balmora"), {0,0,0}));
    check(!partyGlobalMapPosition(PlayerCell::exterior("sys::default", 0, 0), {1e9f,0,0}));
    check(partyBar({100.f, 0.f, 75.f}) == 75);
    check(partyBar({100.f, 0.f, -5.f}) == 0);
    check(partyBar({100.f, 0.f, 200.f}) == 100);
    check(partyBar({100.f, 50.f, 75.f}) == 50);
    check(partyBar({0.f, 0.f, 10.f}) == 0);
    check(partyBar({100.f, 0.f, std::numeric_limits<float>::quiet_NaN()}) == 0);
    const auto hudInterior = PlayerCell::interior("Balmora, Guild of Mages");
    const auto hudExterior = PlayerCell::exterior("sys::default", 0, 0);
    const auto hudOtherExterior = PlayerCell::exterior("sys::default", 1, 0);
    check(partyDistance(hudInterior, {0,0,0}, hudInterior, {3,4,0}) == 5.0);
    check(partyDistance(hudExterior, {8190,0,0}, hudOtherExterior, {8194,0,0}) == 4.0);
    check(!partyDistance(hudInterior, {0,0,0}, hudExterior, {0,0,0}));
    check(!partyDistance(hudInterior, {0,0,0}, PlayerCell::interior("another"), {0,0,0}));
    check(!partyDistance({}, {0,0,0}, {}, {0,0,0}));
    check(!partyDistance(hudExterior, {0,0,0}, hudExterior, {std::numeric_limits<float>::infinity(),0,0}));
    check(!automaticQuestSelected(QuestFollowMode::Off, false));
    check(!automaticQuestSelected(QuestFollowMode::Off, true));
    check(automaticQuestSelected(QuestFollowMode::Progress, false));
    check(!automaticQuestSelected(QuestFollowMode::Progress, true));
    check(automaticQuestSelected(QuestFollowMode::Completion, false));
    check(automaticQuestSelected(QuestFollowMode::Completion, true));
    check(validSharedGlobal("mt_shared_mod_story_stage", {'l', 20}));
    check(!validSharedGlobal("mainquest", {'l', 20}));
    const SharedGlobals story{{"mt_shared_event_story_completed", {'l', 2}}};
    auto nextStory = story;
    nextStory.begin()->second.value = 3;
    check(validSharedGlobalTransition(story, nextStory));
    nextStory.begin()->second.value = 4;
    check(!validSharedGlobalTransition(story, nextStory));
    CoopPartyRegistry parties;
    check(parties.apply(1, PartyAction::Create));
    check(parties.apply(3, PartyAction::Create));
    check(!parties.apply(2, PartyAction::Accept, 1));
    check(parties.apply(1, PartyAction::Invite, 2));
    check(!parties.apply(2, PartyAction::Accept, 3));
    check(parties.apply(2, PartyAction::Accept, 1));
    check(partyAllows(parties.state(1), 1, 2));
    check(!partyAllows(parties.state(1), 1, 3));
    check(!partyAllows(parties.state(4), 4, 1));
    check(!parties.apply(2, PartyAction::Invite, 4));
    check(validPartyState(parties.state(2)));
    check(!parties.apply(2, PartyAction::TransferLeader, 1));
    check(!parties.apply(1, PartyAction::TransferLeader, 3));
    check(parties.apply(1, PartyAction::TransferLeader, 2));
    check(parties.state(1).leader == 2);
    check(parties.apply(2, PartyAction::TransferLeader, 1));
    check(parties.apply(2, PartyAction::Leave));
    check(!partyAllows(parties.state(1), 1, 2));
    check(parties.apply(1, PartyAction::Invite, 4));
    check(parties.apply(1, PartyAction::Leave));
    check(!parties.state(4).invitation && !parties.state(1).id && parties.state(3).id);
    const std::string id = "mod quest";
    const JournalRecord first{id, "mod_a", 10}, second{id, "mod_b", 30};
    JournalValues empty, a;
    a.quests[id] = {10, false};
    a.history.push_back(first);
    auto b = a;
    b.quests[id].index = 30;
    b.history.push_back(second);
    check(followQuestTransition(empty, a, first) == QuestTransition::Start);
    check(!planQuestStage(empty, a, id, first)); // Manual advance cannot implicitly start a quest.
    check(!followQuestTransition(empty, b, second));
    check(followQuestTransition(a, b, second) == QuestTransition::Advance);
    check(!followQuestTransition(b, b, second));
    check(!followQuestTransition(b, a, first));
    auto invalid = b;
    invalid.history.front().info = "alternate";
    check(!followQuestTransition(a, invalid, second));
    invalid = b;
    invalid.quests[id].finished = true;
    check(!followQuestTransition(a, invalid, second));
    check(planQuestStage(a, invalid, id, second, QuestTransition::Complete) == second);
    check(followQuestTransition(a, invalid, second, true) == QuestTransition::Complete);
    check(!followQuestTransition(empty, invalid, second, true));
    check(!followQuestTransition(invalid, invalid, second, true));
    invalid.rewards.push_back({second, {{"mod item", 1}}});
    check(!followQuestTransition(a, invalid, second, true));
    invalid.rewards.clear();
    invalid.rewardHistoryComplete = false;
    check(!followQuestTransition(a, invalid, second, true));
    invalid = b;
    invalid.rewards.push_back({second, {{"mod item", 1}}});
    check(!followQuestTransition(a, invalid, second));
    invalid = b;
    invalid.rewardHistoryComplete = false;
    check(!followQuestTransition(a, invalid, second));
    invalid = empty;
    invalid.complete = false;
    check(!followQuestTransition(invalid, a, first));
    invalid = a;
    invalid.historyComplete = false;
    check(!followQuestTransition(invalid, b, second));
    invalid = a;
    invalid.quests.clear();
    check(!followQuestTransition(invalid, a, first));
    QuestAuthorityEntry grant{33, 7, second, false, QuestAuthorityStatus::Active};
    check(authorityMatches(grant, 33, {7, b}, second, false));
    check(!authorityMatches(grant, 33, {8, b}, second, false));
    grant.status = QuestAuthorityStatus::Conflict;
    check(!authorityMatches(grant, 33, {7, b}, second, false));

    // Language override is independent of the original game's locale order.
    check(preferRussianCoop(CoopLanguage::Russian, {"en", "ru"}));
    check(!preferRussianCoop(CoopLanguage::English, {"ru", "en"}));
    check(preferRussianCoop(CoopLanguage::Automatic, {"RU_ru.UTF-8", "en"}));
    check(!preferRussianCoop(CoopLanguage::Automatic, {"en", "ru"}));
    check(preferRussianCoop(CoopLanguage::Automatic, {"de", "ru-RU", "en"}));
    check(!preferRussianCoop(CoopLanguage::Automatic, {}));
    check(validCoopLanguage(0) && validCoopLanguage(2) && !validCoopLanguage(-1) && !validCoopLanguage(3));
    // Journal comparisons use complete paths, not just numerical stages.
    check(latestUnfinishedPartyQuest(b) == second);
    auto completedGoal = b;
    completedGoal.quests.at(id).finished = true;
    check(!latestUnfinishedPartyQuest(completedGoal));
    auto partialGoal = b;
    partialGoal.complete = false;
    check(!latestUnfinishedPartyQuest(partialGoal));
    auto partialHistory = b;
    partialHistory.historyComplete = false;
    check(!latestUnfinishedPartyQuest(partialHistory));
    auto staleGoal = b;
    staleGoal.quests.at(id).index++;
    check(!latestUnfinishedPartyQuest(staleGoal));
    check(comparePartyJournal(a, b, id) == PartyJournalRelation::Behind);
    check(comparePartyJournal(b, a, id) == PartyJournalRelation::Ahead);
    check(comparePartyJournal(a, a, id) == PartyJournalRelation::Matched);
    check(comparePartyJournal({}, a, id) == PartyJournalRelation::NotStarted);
    auto forkedJournal = a;
    forkedJournal.history.front().info = "alternate";
    check(comparePartyJournal(a, forkedJournal, id) == PartyJournalRelation::Divergent);
    forkedJournal.historyComplete = false;
    check(comparePartyJournal(a, forkedJournal, id) == PartyJournalRelation::Unknown);
    JournalValues knownTopics, peerTopics;
    knownTopics.topics.insert("common");
    peerTopics.topics = {"common", "new topic"};
    check(additionalPartyTopics(knownTopics, peerTopics) == std::set<std::string>{"new topic"});
    check(knownTopics.topics == std::set<std::string>{"common"});
    PartyState dialogueParty;
    dialogueParty.id = 1; dialogueParty.leader = 33; dialogueParty.members = {33,34};
    DialogueValues partyConversation{true, PlayerCell::interior("inn"), 7, 23, "actor"};
    std::map<RemotePlayerId, DialogueSession> partyTalk{{34, {1, partyConversation}}, {35, {1, partyConversation}}};
    check(partyDialogueBlocksFollow(dialogueParty, 33, partyTalk, [](auto) { return true; }));
    check(!partyDialogueBlocksFollow(dialogueParty, 33, partyTalk, [](auto id) { return id == 35; }));
    check(!partyDialogueBlocksFollow(dialogueParty, 33, partyTalk, [](auto) { return false; }));
    auto updatedTalk = partyConversation; updatedTalk.topicId = "new topic";
    check(observedDialogueChanged(partyConversation, updatedTalk));
    check(!observedDialogueChanged(partyConversation, partyConversation));
    check(!observedDialogueChanged(partyConversation, {}));
    QuestAuthorityRegistry cautiousParty;
    PlayerJournal cautiousOwner{1,b}, partialPeer{1,b};
    partialPeer.values.rewardHistoryComplete = false;
    check(cautiousParty.refresh({{33,&cautiousOwner},{34,&partialPeer}}, true));
    check(cautiousParty.snapshot.entries.at(id).status == QuestAuthorityStatus::Conflict);
    check(!cautiousParty.persistentQuests().at(id).rewardHistoryComplete);
    QuestAuthorityRegistry cautiousRestored;
    check(cautiousRestored.restore(cautiousParty.persistentQuests()));
    check(cautiousRestored.refresh({{33,&cautiousOwner}}, true));
    check(cautiousRestored.snapshot.entries.at(id).status == QuestAuthorityStatus::Conflict);

    // A departed owner's durable reward observation must still block
    // automatic following even if the replacement owner lacks that evidence.
    QuestAuthorityRegistry registry;
    PlayerJournal owner{1, b};
    owner.values.rewards.push_back({second, {{"mod item", 1}}});
    check(registry.refresh({{33, &owner}}));
    check(registry.snapshot.entries.at(id).rewardObserved);
    PlayerJournal replacement{1, b};
    check(registry.refresh({{34, &replacement}}));
    check(registry.snapshot.entries.at(id).owner == 34 && registry.snapshot.entries.at(id).rewardObserved);
    replacement.values.rewards.push_back({second, {{"mod item", 2}}});
    ++replacement.revision;
    check(registry.refresh({{34, &replacement}}));
    check(registry.snapshot.entries.at(id).status == QuestAuthorityStatus::Conflict
        && !registry.snapshot.entries.at(id).journalRevision && validQuestAuthority(registry.snapshot));

    // A final-stage reward survives owner handoff and persistence.
    QuestAuthorityRegistry completed;
    PlayerJournal finisher{1, b};
    finisher.values.quests[id].finished = true;
    finisher.values.rewards.push_back({second, {{"mod item", 1}}});
    check(completed.refresh({{33, &finisher}}));
    QuestAuthorityRegistry restored;
    check(restored.restore(completed.persistentQuests()));
    PlayerJournal guest{1, finisher.values};
    guest.values.rewards.clear();
    check(restored.refresh({{34, &guest}}));
    check(restored.snapshot.entries.at(id).finished && restored.snapshot.entries.at(id).rewardObserved);
    guest.values.rewards.push_back({second, {{"mod item", 2}}});
    ++guest.revision;
    check(restored.refresh({{34, &guest}}));
    check(restored.snapshot.entries.at(id).status == QuestAuthorityStatus::Conflict);
    check(validQuestAuthority(restored.snapshot));

    // A non-owner's known item observation survives a server restart.
    QuestAuthorityRegistry shared;
    PlayerJournal leader{1, b}, follower{1, b};
    follower.values.rewards.push_back({second, {{"quest item", 1}}});
    follower.values.rewardHistoryComplete = false;
    check(shared.refresh({{33, &leader}, {34, &follower}}));
    check(shared.snapshot.entries.at(id).owner == 33 && shared.snapshot.entries.at(id).rewardObserved);
    check(shared.storageChanged && shared.persistentQuests().at(id).rewards.size() == 1);
    check(!shared.refresh({{33, &leader}, {34, &follower}}));
    check(!shared.storageChanged);
    QuestAuthorityRegistry recovered;
    check(recovered.restore(shared.persistentQuests()));
    check(recovered.refresh({{33, &leader}}));
    check(recovered.snapshot.entries.at(id).rewardObserved);
    // Consumption is not an executable transfer, and mixed effects remain incomplete.
    QuestRewardLedger mixed;
    mixed.observe(a, b, {{"ingredient", 2}}, {{"ingredient", 1}, {"quest item", 1}});
    check(!mixed.complete && mixed.entries.size() == 1);
    QuestRewardLedger consumed;
    consumed.observe(a, b, {{"ingredient", 1}}, {});
    check(!consumed.complete && consumed.entries.empty());
    leader.values.rewardHistoryComplete = false;
    ++leader.revision;
    check(recovered.refresh({{33, &leader}}));
    check(recovered.snapshot.entries.at(id).status == QuestAuthorityStatus::Conflict);
    check(!recovered.persistentQuests().at(id).rewardHistoryComplete);
    check(validQuestAuthority(recovered.snapshot));

    // Identical quest IDs can have independent paths in separate parties.
    CoopPartyRegistry split;
    check(split.apply(11, PartyAction::Create) && split.apply(12, PartyAction::Create));
    PlayerJournal left{1, a}, right{1, a};
    right.values.history.front().info = "alternate";
    auto& leftGroup = split.parties.at(split.state(11).id);
    auto& rightGroup = split.parties.at(split.state(12).id);
    check(leftGroup.quests.refresh({{11, &left}}));
    check(rightGroup.quests.refresh({{12, &right}}));
    check(split.state(11).quests.entries.at(id).stage.info == "mod_a");
    check(split.state(12).quests.entries.at(id).stage.info == "alternate");
    check(validPartyState(split.state(11)) && validPartyState(split.state(12)));
    split.checkpoint(split.state(11).id); split.checkpoint(split.state(12).id);
    CoopPartyRegistry restarted;
    check(restarted.restoreArchives(split.archives));
    check(!restarted.state(11).id && restarted.archives == split.archives);
    PersistentWorld disk;
    disk.partyArchives = split.archives;
    WorldStorageBytes bytes;
    check(encodePersistentWorld(disk, "party-test", bytes));
    PersistentWorld loaded;
    check(decodePersistentWorld(bytes, "party-test", loaded) == WorldStorageStatus::Valid);
    check(loaded.partyArchives == disk.partyArchives);
    check(decodePersistentWorld(bytes, "another-world", loaded) == WorldStorageStatus::WrongIdentity);
    bytes.back() ^= 1;
    check(decodePersistentWorld(bytes, "party-test", loaded) == WorldStorageStatus::Invalid);
    check(restarted.apply(11, PartyAction::Create) && restarted.state(11).id == 3);
    CoopPartyRegistry handoff;
    check(handoff.apply(21, PartyAction::Create) && handoff.apply(21, PartyAction::Invite, 22));
    check(handoff.apply(22, PartyAction::Accept, 21) && handoff.disconnect(21));
    check(handoff.state(22).leader == 22 && !handoff.state(21).id);
    // Stable identity does not depend on a display name or old transport ID.
    PartyIdentityDirectory directory;
    const std::string firstKey = "1a111111-1111-4111-8111-111111111111";
    const std::string secondKey = "2b222222-2222-4222-8222-222222222222";
    const std::string thirdKey = "3c333333-3333-4333-8333-333333333333";
    check(directory.bind(101, firstKey, "Player"));
    check(!directory.bind(102, firstKey, "Player"));
    check(directory.bind(102, secondKey, "Player"));
    check(directory.bind(103, thirdKey, "Player"));
    check(directory.identity(101) == 1 && directory.identity(102) == 2 && directory.identity(103) == 3);
    CoopPartyRegistry durable;
    check(durable.apply(1, PartyAction::Create));
    check(durable.apply(1, PartyAction::Invite, 2));
    check(durable.apply(2, PartyAction::Accept, 1));
    auto& durableGroup = durable.parties.at(durable.state(1).id);
    check(durableGroup.quests.refresh({{1, &left}}));
    durable.checkpoint(durable.state(1).id);
    const auto live = directory.wireState(durable, 101);
    check(validPartyState(live) && live.identity == 1 && live.leader == 101 && partyAllows(live, 101, 102));
    check(live.quests.entries.at(id).owner == 101);
    auto acknowledged = live;
    acknowledged.acknowledged = 1;
    check(acceptsPartyState({}, acknowledged, 101, 1));
    check(!acceptsPartyState({}, acknowledged, 103, 1));
    check(samePartyState(acknowledged, acknowledged));
    auto changed = acknowledged;
    ++changed.acknowledged;
    check(!samePartyState(acknowledged, changed));
    check(!acceptsPartyState(acknowledged, changed, 101, 1));
    changed = acknowledged; changed.identity = 999;
    check(!acceptsPartyState(acknowledged, changed, 101, 1));
    changed = acknowledged; changed.quests.revision++;
    check(!samePartyState(acknowledged, changed));
    changed = acknowledged; changed.identity = 0;
    check(!acceptsPartyState(acknowledged, changed, 101, 1));
    check(!partyAllows(live, 101, 103));
    directory.detach(102);
    const auto offline = directory.wireState(durable, 101);
    check(validPartyState(offline) && offline.offline.contains(2) && !offline.members.contains(102));
    PersistentWorld partyDisk;
    partyDisk.partyArchives = durable.archives;
    partyDisk.partyIdentities = directory.records;
    partyDisk.partyRosters = durable.rosters();
    check(durable.applyWaypoint(1, durable.state(1).id, WaypointAction::Create, 0, 1, named));
    partyDisk.partyWaypoints = durable.waypointArchives();
    WorldStorageBytes partyBytes;
    check(encodePersistentWorld(partyDisk, "identity-test", partyBytes));
    PersistentWorld partyLoaded;
    check(decodePersistentWorld(partyBytes, "identity-test", partyLoaded) == WorldStorageStatus::Valid);
    check(partyLoaded.partyRosters == partyDisk.partyRosters && partyLoaded.partyIdentities == partyDisk.partyIdentities);
    CoopPartyRegistry recoveredParty;
    PartyIdentityDirectory recoveredDirectory;
    recoveredDirectory.records = partyLoaded.partyIdentities;
    check(recoveredParty.restoreArchives(partyLoaded.partyArchives));
    check(recoveredParty.restoreRosters(partyLoaded.partyRosters, recoveredDirectory.records));
    check(recoveredParty.restoreWaypoints(partyLoaded.partyWaypoints));
    check(recoveredParty.state(1).waypoints == durable.state(1).waypoints);
    check(recoveredDirectory.bind(201, secondKey, "Renamed"));
    auto memberState = recoveredDirectory.wireState(recoveredParty, 201);
    check(validPartyState(memberState) && memberState.id && !memberState.leader && memberState.offline.contains(1));
    check(recoveredDirectory.bind(202, firstKey, "Player"));
    check(!recoveredDirectory.bind(203, firstKey, "Player"));
    memberState = recoveredDirectory.wireState(recoveredParty, 201);
    check(memberState.leader == 202 && partyAllows(memberState, 201, 202));
    check(!recoveredParty.apply(2, PartyAction::Kick, 1));
    recoveredDirectory.detach(201);
    check(recoveredParty.apply(1, PartyAction::KickOffline, 2));
    check(recoveredDirectory.bind(204, secondKey, "Player"));
    check(!recoveredDirectory.wireState(recoveredParty, 204).id);
    auto invalidDirectory = partyLoaded.partyIdentities;
    invalidDirectory.at(2).key = invalidDirectory.at(1).key;
    check(!validPartyDirectory(invalidDirectory, partyLoaded.partyRosters, partyLoaded.partyArchives));
    RakNet::BitStream wire;
    check(writePartyState(wire, RakNet::RakNetGUID{}, live));
    unsigned char partyType{}; RakNet::RakNetGUID partySender; PartyState decodedParty;
    check(wire.Read(partyType) && partyType == ID_MT_COOP_PARTY && wire.Read(partySender)
        && readPartyState(wire, decodedParty) && decodedParty.identity == live.identity && decodedParty.members == live.members);
    RakNet::BitStream binding;
    check(writePartyRequest(binding, RakNet::RakNetGUID{}, 1, PartyAction::BindIdentity, 0, firstKey));
    std::uint32_t bindSequence{}; PartyAction bindAction{}; RemotePlayerId bindTarget{}; std::string decodedKey;
    check(binding.Read(partyType) && binding.Read(partySender)
        && readPartyRequest(binding, bindSequence, bindAction, bindTarget, decodedKey)
        && bindAction == PartyAction::BindIdentity && decodedKey == firstKey);
    DialogueValues actor{true, PlayerCell::interior("inn"), 7, 23, "actor"};
    auto caseVariant = actor;
    caseVariant.baseId = "ACTOR";
    check(sameDialogueActor(actor, caseVariant));
    auto moved = actor;
    moved.cell = PlayerCell::interior("hall");
    check(sameDialogueReference(actor, moved) && !sameDialogueActor(actor, moved));
    moved.contentFile = 8;
    check(!sameDialogueReference(actor, moved));
    check(!sameDialogueReference({}, {}));
    const auto sent = std::chrono::steady_clock::time_point{} + dialogueHeartbeat;
    check(dialogueFresh(sent, sent + dialogueHeartbeat));
    check(!dialogueFresh(sent, sent + dialogueTimeout));
    std::cout << "MT_QUEST_FOLLOW_AND_DIALOGUE_OK\n";
}
