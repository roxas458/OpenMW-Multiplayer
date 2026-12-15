#include <components/openmw-mp/NpcPoseTimeline.hpp>
#include <components/openmw-mp/Packets/Actor/NpcSnapshot.hpp>
#include <components/openmw-mp/PlayerSnapshotTraffic.hpp>
#include <components/openmw-mp/PersistentDynamicInventory.hpp>
#include <components/openmw-mp/RemoteActorDirectory.hpp>
#include <components/openmw-mp/NpcLifecycle.hpp>
#include <components/openmw-mp/PersistentDynamicNpcs.hpp>
#include <components/openmw-mp/PersistentNpcs.hpp>
#include <iostream>

int main()
{
    using namespace mwmp;
    if (!npcPoseTimelineSelfTest() || !interpolationSelfTest() || !playerSnapshotTrafficTest()) return 1;
    const auto cell = PlayerCell::interior("mt-steps");
    using namespace std::chrono;
    const auto time = steady_clock::time_point{} + seconds(1);
    const auto otherCell = PlayerCell::interior("mt-other");
    if (playerPublicationDue(time, time + milliseconds(50), time, cell, cell)
        || !playerPublicationDue(time, time + milliseconds(50), time, otherCell, cell)
        || playerPublicationDue(time, time, time + playerSnapshotRetryInterval, otherCell, cell)
        || !playerPublicationDue(time + playerSnapshotRetryInterval, time, time + playerSnapshotRetryInterval, otherCell, cell))
        return 10;
    PlayerMotion from, to;
    from.headYaw = 3.13f; to.headYaw = -3.13f;
    to.headPitch = 1.f; to.bodyPitch = -1.f; to.group = MotionGroup::WalkForward;
    to.speed = 1.5f; to.grounded = true;
    const auto smoothed = smoothPlayerPresentationMotion(from, to, 0.016f);
    if (std::abs(shortestRotationDelta(from.headYaw, smoothed.headYaw)) > 0.023f
        || smoothed.headPitch <= 0.f || smoothed.headPitch >= 1.f || smoothed.bodyPitch >= 0.f
        || smoothed.group != to.group || smoothed.speed != to.speed || !smoothed.grounded
        || smoothPlayerPresentationMotion(from, to, -1.f).headPitch != from.headPitch
        || smoothNetworkAngle(0.f, 0.001f, 0.f) != 0.f
        || smoothNetworkAngle(0.f, 0.001f, std::numeric_limits<float>::quiet_NaN()) != 0.f)
        return 11;
    if (!remoteActorDirectorySelfTest()) return 12;
    CellVisibility visibility{PlayerCell::exterior("world", 0, 0), {PlayerCell::exterior("world", 1, 0)}};
    if (!visibility.visible(PlayerCell::exterior("world", 1, 0))
        || visibility.visible(PlayerCell::exterior("other", 1, 0))
        || visibility.visible(PlayerCell::interior("world")) || CellVisibility{}.visible({})) return 13;
    DynamicExchangeQuote quote;
    quote.visit = 4;
    quote.exchange.playerRevision = 7;
    quote.exchange.expectedNpc.cell = cell;
    if (!dynamicQuoteContextMatches(quote, cell, 4, 7, time, time + milliseconds(1999))
        || dynamicQuoteContextMatches(quote, cell, 5, 7, time, time)
        || dynamicQuoteContextMatches(quote, cell, 4, 8, time, time)
        || dynamicQuoteContextMatches(quote, otherCell, 4, 7, time, time)
        || dynamicQuoteContextMatches(quote, cell, 4, 7, time, time + seconds(2))
        || dynamicQuoteContextMatches(quote, cell, 4, 7, time, time - milliseconds(1))) return 14;
    PlayerSnapshot player{1, cell};
    player.appearance.scale = 1.15f;
    player.motion.grounded = true;
    RakNet::BitStream encoded;
    unsigned char id{};
    RakNet::RakNetGUID sender;
    PlayerSnapshot read;
    if (!writeSnapshot(encoded, sender, player) || !encoded.Read(id) || id != ID_MT_PLAYER_SNAPSHOT
        || !encoded.Read(sender) || !readSnapshot(encoded, read) || !samePlayerSnapshotState(player, read)) return 2;
    NpcState actor{1, 3, "mod-npc"};
    actor.grounded = true;
    NpcBatch batch{1, cell, {actor}, true}, remote;
    RakNet::BitStream packet;
    if (!writeNpcBatch(packet, sender, batch) || !packet.Read(id) || id != ID_MT_NPC_SNAPSHOT
        || !packet.Read(sender) || !readNpcBatch(packet, remote) || remote.actors != batch.actors) return 3;
    NpcState companion{-1, 23, "mod-companion"};
    companion.statistics.present = true;
    companion.statistics.dynamics[0] = {100.f, 0.f, 100.f};
    companion.companion = true;
    NpcState summon = companion;
    summon.reference = 24; summon.baseId = "mod-summon"; summon.summoned = true;
    NpcBatch followers{2, cell, {companion, summon}, true}, decodedFollowers;
    RakNet::BitStream followerWire;
    if (!validNpcBatch(followers) || !writeNpcBatch(followerWire, sender, followers)
        || !followerWire.Read(id) || id != ID_MT_NPC_SNAPSHOT || !followerWire.Read(sender)
        || !readNpcBatch(followerWire, decodedFollowers) || decodedFollowers.actors != followers.actors) return 15;
    if (!durableGeneratedNpc(companion) || durableGeneratedNpc(summon)) return 16;
    auto staticFollower = companion;
    staticFollower.contentFile = 2;
    auto staticResident = staticFollower;
    staticResident.reference = 25;
    staticResident.baseId = "mod-resident";
    staticResident.companion = false;
    PersistentNpcCells staticArchive;
    const NpcBatch mixed{1, cell, {staticFollower, staticResident}, true};
    if (!validNpcBatch(mixed) || !observePersistentNpcs(staticArchive, mixed)
        || staticArchive.at(cell).complete || staticArchive.at(cell).actors.size() != 1
        || staticArchive.at(cell).actors.front().reference != staticResident.reference
        || !recoverableNpcCells(staticArchive).empty()) return 22;
    auto invalidSummon = summon;
    invalidSummon.contentFile = 2;
    if (validNpcState(invalidSummon)) return 17;
    DynamicNpcRegistry registry;
    if (!registry.observe(44, followers, time) || registry.records.size() != 1
        || registry.bindingsFor(44, followers).ids.contains(summon.reference)
        || !registry.bindingsFor(44, followers).ids.contains(companion.reference)) return 18;
    const auto persistent = registry.records.begin()->second;
    if (!validDynamicNpcRecord(persistent) || persistent.actors.front().companion
        || persistent.actors.front().summoned) return 19;
    auto previousSummon = companion;
    previousSummon.summoned = true;
    NpcBatch temporary{3, cell, {previousSummon, summon}, true};
    if (!registry.observe(44, temporary, time + seconds(1))
        || registry.records.begin()->second.complete || !registry.bindingsFor(44, temporary).ids.empty()) return 20;
    if (removeGeneratedReplica(followers, summon.reference, summon.baseId, true)
        || !removeGeneratedReplica(followers, summon.reference, summon.baseId, false)
        || !removeGeneratedReplica({3, cell, {companion}, true}, summon.reference, summon.baseId, true)
        || removeGeneratedReplica({3, cell, {companion}, false}, summon.reference, summon.baseId, true)) return 21;
    actor.motion = MotionGroup::SwimIdle;
    if (validNpcState(actor)) return 4;
    auto bad = player;
    bad.motion.group = MotionGroup::Jump;
    if (validSnapshot(bad)) return 5;
    bad = player;
    bad.appearance.scale = std::numeric_limits<float>::quiet_NaN();
    if (validSnapshot(bad)) return 6;
    // Alternating arrival jitter, a dropped sample every fifth update, and stale arrivals.
    for (const int fps : {10, 30, 60, 144})
    {
        PlayerPoseInterpolator avatar;
        NpcPoseTrack track;
        NetworkPose current{};
        float previous = 0.f, lastActor = 0.f;
        player.position = {};
        player.sequence = 1;
        avatar.reset(player);
        for (int frame = 1; frame <= fps * 60; ++frame)
        {
            const unsigned tick = (frame * 1000 / fps + (frame % 2 ? 12 : 0)) / 100;
            if (tick % 5 && tick + 1 > player.sequence)
            {
                player.sequence = tick + 1;
                player.position[0] = tick * 8.f;
            }
            const float dt = 1.f / fps;
            auto next = avatar.update(player, dt);
            current = track.update(current, {player.position, {}, true}, player.sequence, dt);
            if (next.position[0] < previous || current.position[0] < lastActor
                || next.position[0] > player.position[0] || current.position[0] > player.position[0]) return 7;
            previous = next.position[0];
            lastActor = current.position[0];
            if (frame % 13 == 0 && player.sequence > 1)
            {
                auto stale = player;
                --stale.sequence;
                stale.position[0] = 0;
                if (avatar.update(stale, 0).position != next.position
                    || track.update(current, {}, stale.sequence, 0).position != current.position) return 8;
            }
        }
        if (avatar.update(player, 0.25f).position != player.position
            || track.update(current, {player.position, {}, true}, player.sequence, 0.25f).position != player.position)
            return 9;
    }
    std::cout << "MT_POSE_LOSS_AND_JITTER_OK\n";
}
