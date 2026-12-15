#pragma once
#include <components/openmw-mp/QuestAuthority.hpp>
#include <limits>
#include <components/openmw-mp/PartyWaypoints.hpp>
#include <set>
#include <components/openmw-mp/PlayerInteraction.hpp>

namespace mwmp
{
    inline constexpr unsigned maxPartyMembers = 8;
    inline constexpr unsigned maxPersistentParties = 64;
    using PersistentPartyArchives = std::map<std::uint64_t, PersistentQuests>;
    inline bool validPartyArchives(const PersistentPartyArchives& archives)
    {
        if (archives.size() > maxPersistentParties) return false;
        for (const auto& [id, quests] : archives)
        {
            if (!id || quests.size() > maxAuthorityQuests) return false;
            for (const auto& [quest, values] : quests)
                if (!validPersistentQuest(quest, values)) return false;
        }
        return true;
    }
    inline constexpr unsigned maxPartyIdentities = 512;
    inline bool validPartyKey(std::string_view key)
    {
        if (key.size() != 36) return false;
        for (std::size_t i = 0; i < key.size(); ++i)
        {
            const char c = key[i];
            if (i == 8 || i == 13 || i == 18 || i == 23) { if (c != '-') return false; }
            else if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        }
        return key != "00000000-0000-0000-0000-000000000000";
    }
    struct PartyIdentityRecord
    {
        std::string key, name;
        bool operator==(const PartyIdentityRecord&) const = default;
    };
    struct PartyRosterRecord
    {
        RemotePlayerId leader = 0;
        std::set<RemotePlayerId> members;
        bool operator==(const PartyRosterRecord&) const = default;
    };
    using PartyIdentities = std::map<RemotePlayerId, PartyIdentityRecord>;
    using PersistentPartyRosters = std::map<std::uint64_t, PartyRosterRecord>;
    inline bool validPartyDirectory(const PartyIdentities& identities, const PersistentPartyRosters& rosters,
        const PersistentPartyArchives& archives)
    {
        if (identities.size() > maxPartyIdentities || rosters.size() > maxPersistentParties) return false;
        std::set<std::string> keys;
        std::set<RemotePlayerId> members;
        for (const auto& [id, identity] : identities)
            if (!id || !validPartyKey(identity.key) || !validPlayerName(identity.name) || !keys.insert(identity.key).second) return false;
        for (const auto& [id, roster] : rosters)
        {
            if (!archives.contains(id) || roster.members.empty() || roster.members.size() > maxPartyMembers
                || !roster.members.contains(roster.leader)) return false;
            for (auto member : roster.members)
                if (!identities.contains(member) || !members.insert(member).second) return false;
        }
        return true;
    }
    enum class PartyAction : std::uint8_t { Create, Invite, Accept, Leave, Decline, TransferLeader, BindIdentity, Kick, KickOffline, WaypointCreate, WaypointMove, WaypointRemove, WaypointSelect, WaypointCategory, WaypointPermission };
    inline bool waypointAction(PartyAction action) { return action >= PartyAction::WaypointCreate && action <= PartyAction::WaypointPermission; }
    struct PartyState
    {
        std::uint32_t acknowledged = 0;
        std::uint64_t id = 0;
        RemotePlayerId leader = 0, invitation = 0;
        std::set<RemotePlayerId> members;
        QuestAuthoritySnapshot quests{1, {}};
        RemotePlayerId identity = 0;
        std::map<RemotePlayerId, std::string> offline;
        PartyWaypointBook waypoints;
    };
    inline bool validPartyState(const PartyState& s)
    {
        if (!s.waypoints.valid() || !validQuestAuthority(s.quests) || s.members.size() + s.offline.size() > maxPartyMembers || s.members.contains(0)) return false;
        for (const auto& [id, name] : s.offline) if (!id || !validPlayerName(name)) return false;
        if (!s.id) return !s.leader && s.members.empty() && s.offline.empty() && s.quests.entries.empty() && s.waypoints == PartyWaypointBook{};
        if (s.invitation || (s.leader && !s.members.contains(s.leader)) || (!s.leader && s.offline.empty())) return false;
        for (const auto& [id, entry] : s.quests.entries)
            if (entry.status == QuestAuthorityStatus::Active && !s.members.contains(entry.owner)) return false;
        return true;
    }
    inline bool samePartyState(const PartyState& a, const PartyState& b)
    {
        return a.acknowledged == b.acknowledged && a.id == b.id && a.leader == b.leader
            && a.invitation == b.invitation && a.members == b.members && a.identity == b.identity
            && a.offline == b.offline && a.quests.revision == b.quests.revision
            && a.quests.entries == b.quests.entries && a.waypoints == b.waypoints;
    }
    // A session must not silently switch identity or accept a roster belonging to someone else.
    inline bool acceptsPartyState(const PartyState& previous, const PartyState& next,
        RemotePlayerId local, std::uint32_t sentSequence)
    {
        return validPartyState(next) && local && next.acknowledged <= sentSequence
            && next.acknowledged >= previous.acknowledged
            && (!previous.identity || next.identity == previous.identity)
            && (!next.identity ? !next.id && !next.invitation : next.acknowledged != 0)
            && (!next.id || (next.identity && next.members.contains(local)));
    }
    inline bool partyAllows(const PartyState& s, RemotePlayerId local, RemotePlayerId remote)
    {
        return s.id && local && remote && local != remote && s.members.contains(local) && s.members.contains(remote);
    }
    class CoopPartyRegistry
    {
    public:
        struct Party
        {
            RemotePlayerId leader;
            std::set<RemotePlayerId> members;
            QuestAuthorityRegistry quests;
            PartyWaypointBook waypoints;
        };
        std::map<std::uint64_t, Party> parties;
        std::map<RemotePlayerId, std::uint64_t> membership, invites;
        std::uint64_t nextId = 0;
        PersistentPartyArchives archives;
        bool archiveDirty = false;
        // Archive paths and reward observations only. Never persist unverified transport GUIDs as identities.
        bool restoreArchives(const PersistentPartyArchives& saved)
        {
            if (!validPartyArchives(saved) || !parties.empty() || !membership.empty() || !invites.empty()) return false;
            archives = saved;
            nextId = archives.empty() ? 0 : archives.rbegin()->first;
            archiveDirty = false;
            return true;
        }
        void checkpoint(std::uint64_t id)
        {
            const auto group = parties.find(id);
            if (group == parties.end()) return;
            auto values = group->second.quests.persistentQuests();
            const auto old = archives.find(id);
            if (old != archives.end() && old->second == values) return;
            archives.insert_or_assign(id, std::move(values));
            archiveDirty = true;
        }
        PartyState state(RemotePlayerId player) const
        {
            PartyState s;
            if (const auto member = membership.find(player); member != membership.end())
            {
                const auto& group = parties.at(member->second);
                s.id = member->second; s.leader = group.leader; s.members = group.members; s.quests = group.quests.snapshot; s.waypoints = group.waypoints;
            }
            else if (const auto invite = invites.find(player); invite != invites.end())
                s.invitation = parties.at(invite->second).leader;
            return s;
        }
        bool leave(RemotePlayerId player)
        {
            invites.erase(player);
            const auto member = membership.find(player);
            if (member == membership.end()) return false;
            const auto id = member->second;
            auto& group = parties.at(id);
            checkpoint(id);
            if (group.leader == player)
            {
                for (auto other : group.members) membership.erase(other);
                std::erase_if(invites, [&](const auto& entry) { return entry.second == id; });
                parties.erase(id);
            }
            else
            {
                group.members.erase(player); membership.erase(member);
                // No active authority from a departed member may be sent.
                for (auto& [quest, entry] : group.quests.snapshot.entries)
                    if (entry.owner == player)
                    { entry.status = QuestAuthorityStatus::Frozen; entry.journalRevision = 0; entry.rewardObserved = false; }
            }
            return true;
        }
        PersistentPartyWaypoints waypointArchives() const
        {
            PersistentPartyWaypoints result;
            for (const auto& [id, party] : parties)
                if (party.waypoints != PartyWaypointBook{}) result.emplace(id, party.waypoints);
            return result;
        }
        bool restoreWaypoints(const PersistentPartyWaypoints& saved)
        {
            for (const auto& [id, book] : saved)
                if (!parties.contains(id) || !book.valid()) return false;
            for (const auto& [id, book] : saved) parties.at(id).waypoints = book;
            return true;
        }
        bool applyWaypoint(RemotePlayerId player, std::uint64_t party, WaypointAction action,
            std::uint64_t target, std::uint32_t expected, const PartyWaypoint& position = {})
        {
            const auto member = membership.find(player);
            if (member == membership.end() || member->second != party) return false;
            auto& group = parties.at(party);
            const bool leader = group.leader == player;
            if (!leader && (action != WaypointAction::Create || !group.waypoints.memberCreate)) return false;
            const auto priorGoal = group.waypoints.active;
            if (!group.waypoints.apply(action, target, expected, position)) return false;
            if (!leader) group.waypoints.active = priorGoal;
            return true;
        }
        PersistentPartyRosters rosters() const
        {
            PersistentPartyRosters result;
            for (const auto& [id, party] : parties) result.emplace(id, PartyRosterRecord{party.leader, party.members});
            return result;
        }
        bool restoreRosters(const PersistentPartyRosters& saved, const PartyIdentities& identities)
        {
            if (!parties.empty() || !membership.empty() || !validPartyDirectory(identities, saved, archives)) return false;
            for (const auto& [id, roster] : saved)
            {
                Party party{roster.leader, roster.members, {}};
                if (!party.quests.restore(archives.at(id))) return false;
                for (auto member : roster.members) membership.emplace(member, id);
                parties.emplace(id, std::move(party));
            }
            return true;
        }
        bool disconnect(RemotePlayerId player)
        {
            const auto member = membership.find(player);
            if (member != membership.end())
            {
                auto& group = parties.at(member->second);
                if (group.leader == player && group.members.size() > 1)
                {
                    const auto successor = *std::find_if(group.members.begin(), group.members.end(),
                        [&](auto id) { return id != player; });
                    apply(player, PartyAction::TransferLeader, successor);
                }
            }
            return leave(player);
        }
        bool apply(RemotePlayerId player, PartyAction action, RemotePlayerId target = 0)
        {
            if (!player) return false;
            const auto member = membership.find(player);
            if (action == PartyAction::Leave) return leave(player);
            if (action == PartyAction::Decline) return invites.erase(player) != 0;
            if (action == PartyAction::Create)
            {
                if (member != membership.end() || archives.size() >= maxPersistentParties
                    || nextId == std::numeric_limits<std::uint64_t>::max()) return false;
                const auto id = ++nextId;
                parties.emplace(id, Party{player, {player}, {}});
                membership.emplace(player, id); invites.erase(player); checkpoint(id); return true;
            }
            if (action == PartyAction::Kick || action == PartyAction::KickOffline)
            {
                if (member == membership.end() || !target || target == player) return false;
                const auto& group = parties.at(member->second);
                return group.leader == player && group.members.contains(target) && leave(target);
            }
            if (action == PartyAction::TransferLeader)
            {
                if (member == membership.end() || !target || target == player) return false;
                auto& group = parties.at(member->second);
                if (group.leader != player || !group.members.contains(target)) return false;
                group.leader = target;
                std::erase_if(invites, [&](const auto& entry) { return entry.second == member->second; });
                return true;
            }
            if (action == PartyAction::Invite)
            {
                if (!target || target == player || member == membership.end() || membership.contains(target)
                    || invites.contains(target)) return false;
                const auto& group = parties.at(member->second);
                if (group.leader != player || group.members.size() >= maxPartyMembers) return false;
                invites.emplace(target, member->second); return true;
            }
            if (action == PartyAction::Accept)
            {
                const auto invite = invites.find(player);
                if (member != membership.end() || invite == invites.end()) return false;
                auto& group = parties.at(invite->second);
                if (group.leader != target || group.members.size() >= maxPartyMembers) return false;
                group.members.insert(player); membership.emplace(player, invite->second); invites.erase(invite); return true;
            }
            return false;
        }
    };
}
