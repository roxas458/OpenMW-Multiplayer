#pragma once
#include <components/openmw-mp/QuestAuthority.hpp>
#include <limits>
#include <set>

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
    enum class PartyAction : std::uint8_t { Create, Invite, Accept, Leave, Decline, TransferLeader };
    struct PartyState
    {
        std::uint32_t acknowledged = 0;
        std::uint64_t id = 0;
        RemotePlayerId leader = 0, invitation = 0;
        std::set<RemotePlayerId> members;
        QuestAuthoritySnapshot quests{1, {}};
    };
    inline bool validPartyState(const PartyState& s)
    {
        if (!validQuestAuthority(s.quests) || s.members.size() > maxPartyMembers || s.members.contains(0)) return false;
        if (!s.id) return !s.leader && s.members.empty() && s.quests.entries.empty();
        if (s.invitation || !s.leader || !s.members.contains(s.leader)) return false;
        for (const auto& [id, entry] : s.quests.entries)
            if (entry.status == QuestAuthorityStatus::Active && !s.members.contains(entry.owner)) return false;
        return true;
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
                s.id = member->second; s.leader = group.leader; s.members = group.members; s.quests = group.quests.snapshot;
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
