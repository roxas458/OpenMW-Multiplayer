#pragma once
#include <components/openmw-mp/CoopParty.hpp>

namespace mwmp
{
    // Private credential directory, never serialized into a public roster.
    // The existing transport is not encrypted; use on trusted servers only.
    struct PartyIdentityDirectory
    {
        PartyIdentities records;
        std::map<RemotePlayerId, RemotePlayerId> sessions; // live GUID -> stable ID
        RemotePlayerId identity(RemotePlayerId guid) const
        {
            const auto it = sessions.find(guid);
            return it == sessions.end() ? 0 : it->second;
        }
        RemotePlayerId live(RemotePlayerId id) const
        {
            if (!id) return 0;
            for (const auto& [guid, stable] : sessions) if (stable == id) return guid;
            return 0;
        }
        bool bind(RemotePlayerId guid, const std::string& key, const std::string& name)
        {
            if (!guid || !validPartyKey(key) || !validPlayerName(name) || identity(guid)) return false;
            for (const auto& [id, record] : records)
                if (record.key == key)
                {
                    if (live(id)) return false;
                    sessions.emplace(guid, id); return true;
                }
            if (records.size() >= maxPartyIdentities) return false;
            const auto last = records.empty() ? RemotePlayerId(0) : records.rbegin()->first;
            if (last == std::numeric_limits<RemotePlayerId>::max()) return false;
            records.emplace(last + 1, PartyIdentityRecord{key, name});
            sessions.emplace(guid, last + 1); return true;
        }
        void detach(RemotePlayerId guid) { sessions.erase(guid); }
        PartyState wireState(const CoopPartyRegistry& registry, RemotePlayerId guid) const
        {
            const auto id = identity(guid);
            if (!id) return {};
            auto state = registry.state(id);
            state.identity = id;
            state.leader = live(state.leader);
            state.invitation = live(state.invitation);
            std::set<RemotePlayerId> online;
            for (auto member : state.members)
                if (const auto peer = live(member)) online.insert(peer);
                else state.offline.emplace(member, records.at(member).name);
            state.members = std::move(online);
            for (auto& [quest, entry] : state.quests.entries)
            {
                entry.owner = live(entry.owner);
                if (!entry.owner && entry.status == QuestAuthorityStatus::Active)
                { entry.status = QuestAuthorityStatus::Frozen; entry.journalRevision = 0; entry.rewardObserved = false; }
            }
            return state;
        }
    };
}
