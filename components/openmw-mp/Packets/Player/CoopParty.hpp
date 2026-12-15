#pragma once
#include <components/openmw-mp/CoopParty.hpp>
#include <components/openmw-mp/Packets/Player/QuestAuthority.hpp>

namespace mwmp
{
    inline constexpr unsigned maxPartyPacketBytes = maxQuestAuthorityPacketBytes + 4096;
    inline bool writeWaypointBook(RakNet::BitStream& out, const PartyWaypointBook& book)
    {
        if (!book.valid()) return false;
        out.Write(book.revision); out.Write(book.nextId); out.Write(book.active);
        out.Write(static_cast<std::uint8_t>(book.points.size()));
        for (const auto& [id, point] : book.points)
        {
            out.Write(id); writeCell(out, point.cell);
            for (auto v : point.position) out.Write(v);
        }
        return true;
    }
    inline bool readWaypointBook(RakNet::BitStream& in, PartyWaypointBook& result)
    {
        PartyWaypointBook book; std::uint8_t count{};
        if (!in.Read(book.revision) || !in.Read(book.nextId) || !in.Read(book.active)
            || !in.Read(count) || count > maxPartyWaypoints) return false;
        for (unsigned i = 0; i < count; ++i)
        {
            std::uint64_t id{}; PartyWaypoint point;
            if (!in.Read(id) || !readCell(in, point.cell)) return false;
            for (auto& v : point.position) if (!in.Read(v)) return false;
            if (!book.points.emplace(id, std::move(point)).second) return false;
        }
        if (!book.valid()) return false;
        result = std::move(book); return true;
    }
    inline bool writePartyRequest(RakNet::BitStream& out, RakNet::RakNetGUID sender,
        std::uint32_t sequence, PartyAction action, RemotePlayerId target, std::string_view key = {}, std::uint64_t party = 0, std::uint32_t revision = 0)
    {
        if (!sequence || static_cast<unsigned>(action) > 12 || (action == PartyAction::BindIdentity ? !validPartyKey(key) : !key.empty())) return false;
        if (waypointAction(action) ? (!party || !revision || (action == PartyAction::WaypointCreate ? target != 0 : target == 0)) : (party || revision)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); out.Write(sender);
        out.Write(sequence); out.Write(static_cast<std::uint8_t>(action)); out.Write(target);
        if (action == PartyAction::BindIdentity) for (char c : key) out.Write(static_cast<unsigned char>(c));
        if (waypointAction(action)) { out.Write(party); out.Write(revision); }
        return true;
    }
    inline bool readPartyRequest(RakNet::BitStream& in, std::uint32_t& sequence, PartyAction& action, RemotePlayerId& target, std::string& key, std::uint64_t* party = nullptr, std::uint32_t* revision = nullptr)
    {
        std::uint8_t code{};
        if (!in.Read(sequence) || !sequence || !in.Read(code) || code > 12 || !in.Read(target)) return false;
        action = static_cast<PartyAction>(code);
        key.clear();
        if (action == PartyAction::BindIdentity)
        {
            for (unsigned i = 0; i < 36; ++i) { unsigned char c{}; if (!in.Read(c)) return false; key.push_back(static_cast<char>(c)); }
            if (!validPartyKey(key)) return false;
        }
        if (waypointAction(action))
        {
            if (!party || !revision || !in.Read(*party) || !*party || !in.Read(*revision) || !*revision
                || in.GetNumberOfUnreadBits()) return false;
            return action == PartyAction::WaypointCreate ? !target : target != 0;
        }
        if (in.GetNumberOfUnreadBits()) return false;
        return (action == PartyAction::Invite || action == PartyAction::Accept || action == PartyAction::TransferLeader
            || action == PartyAction::Kick || action == PartyAction::KickOffline) ? target != 0 : target == 0;
    }
    inline bool writePartyState(RakNet::BitStream& out, RakNet::RakNetGUID server, const PartyState& s)
    {
        if (!validPartyState(s)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); out.Write(server);
        out.Write(s.acknowledged); out.Write(s.id); out.Write(s.leader); out.Write(s.invitation); out.Write(s.identity);
        out.Write(static_cast<std::uint8_t>(s.members.size()));
        for (auto id : s.members) out.Write(id);
        out.Write(static_cast<std::uint8_t>(s.offline.size()));
        for (const auto& [id, name] : s.offline) { out.Write(id); writeAppearanceId(out, name); }
        return writeWaypointBook(out, s.waypoints) && writeQuestAuthorityPayload(out, s.quests);
    }
    inline bool readPartyState(RakNet::BitStream& in, PartyState& result)
    {
        PartyState s; std::uint8_t count{};
        if (!in.Read(s.acknowledged) || !in.Read(s.id) || !in.Read(s.leader) || !in.Read(s.invitation) || !in.Read(s.identity)
            || !in.Read(count) || count > maxPartyMembers) return false;
        for (unsigned i = 0; i < count; ++i)
        { RemotePlayerId id{}; if (!in.Read(id) || !s.members.insert(id).second) return false; }
        if (!in.Read(count) || count > maxPartyMembers) return false;
        for (unsigned i = 0; i < count; ++i)
        { RemotePlayerId id{}; std::string name; if (!in.Read(id) || !readAppearanceId(in, name) || !s.offline.emplace(id, std::move(name)).second) return false; }
        if (!readWaypointBook(in, s.waypoints) || !readQuestAuthority(in, s.quests) || !validPartyState(s)) return false;
        result = std::move(s); return true;
    }
}
