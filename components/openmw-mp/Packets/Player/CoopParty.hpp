#pragma once
#include <components/openmw-mp/CoopParty.hpp>
#include <optional>
#include <components/openmw-mp/Packets/Player/QuestAuthority.hpp>

namespace mwmp
{
    inline constexpr unsigned maxPartyPacketBytes = maxQuestAuthorityPacketBytes + 8192;
    inline bool writeWaypoint(RakNet::BitStream& out, const PartyWaypoint& point)
    {
        if (!validPartyWaypoint(point)) return false;
        writeCell(out, point.cell);
        for (auto v : point.position) out.Write(v);
        writeAppearanceId(out, point.name); writeAppearanceId(out, point.description);
        out.Write(static_cast<std::uint8_t>(point.category)); out.Write(static_cast<std::uint8_t>(point.planar));
        return true;
    }
    inline bool readWaypoint(RakNet::BitStream& in, PartyWaypoint& point, bool legacy = false)
    {
        if (!readCell(in, point.cell)) return false;
        for (auto& v : point.position) if (!in.Read(v)) return false;
        if (!legacy)
        {
            std::uint8_t category{}, planar{};
            if (!readAppearanceId(in, point.name) || !readAppearanceId(in, point.description)
                || !in.Read(category) || category > 3 || !in.Read(planar) || planar > 1) return false;
            point.category = static_cast<WaypointCategory>(category); point.planar = planar != 0;
        }
        return validPartyWaypoint(point);
    }
    inline bool writeWaypointBook(RakNet::BitStream& out, const PartyWaypointBook& book)
    {
        if (!book.valid()) return false;
        out.Write(book.revision); out.Write(book.nextId); out.Write(book.active);
        out.Write(static_cast<std::uint8_t>(book.points.size())); out.Write(static_cast<std::uint8_t>(book.memberCreate));
        for (const auto& [id, point] : book.points)
        {
            out.Write(id); if (!writeWaypoint(out, point)) return false;
        }
        return true;
    }
    inline bool readWaypointBook(RakNet::BitStream& in, PartyWaypointBook& result, bool legacy = false)
    {
        PartyWaypointBook book; std::uint8_t count{};
        if (!in.Read(book.revision) || !in.Read(book.nextId) || !in.Read(book.active)
            || !in.Read(count) || count > maxPartyWaypoints) return false;
        if (!legacy) { std::uint8_t permission{}; if (!in.Read(permission) || permission > 1) return false; book.memberCreate = permission != 0; }
        for (unsigned i = 0; i < count; ++i)
        {
            std::uint64_t id{}; PartyWaypoint point;
            if (!in.Read(id) || !readWaypoint(in, point, legacy)) return false;
            if (!book.points.emplace(id, std::move(point)).second) return false;
        }
        if (!book.valid()) return false;
        result = std::move(book); return true;
    }
    inline bool writePartyRequest(RakNet::BitStream& out, RakNet::RakNetGUID sender,
        std::uint32_t sequence, PartyAction action, RemotePlayerId target, std::string_view key = {}, std::uint64_t party = 0, std::uint32_t revision = 0, const PartyWaypoint* point = nullptr)
    {
        if (!sequence || static_cast<unsigned>(action) > 14 || (action == PartyAction::BindIdentity ? !validPartyKey(key) : !key.empty())) return false;
        if (waypointAction(action) ? (!party || !revision || ((action == PartyAction::WaypointCreate || action == PartyAction::WaypointPermission) ? target != 0 : target == 0)) : (party || revision)) return false;
        if (point && (action != PartyAction::WaypointCreate || !point->planar || !validPartyWaypoint(*point))) return false;
        out.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); out.Write(sender);
        out.Write(sequence); out.Write(static_cast<std::uint8_t>(action)); out.Write(target);
        if (action == PartyAction::BindIdentity) for (char c : key) out.Write(static_cast<unsigned char>(c));
        if (waypointAction(action)) { out.Write(party); out.Write(revision); out.Write(static_cast<std::uint8_t>(point != nullptr)); if (point && !writeWaypoint(out, *point)) return false; }
        return true;
    }
    inline bool readPartyRequest(RakNet::BitStream& in, std::uint32_t& sequence, PartyAction& action, RemotePlayerId& target, std::string& key, std::uint64_t* party = nullptr, std::uint32_t* revision = nullptr, std::optional<PartyWaypoint>* point = nullptr)
    {
        std::uint8_t code{};
        if (!in.Read(sequence) || !sequence || !in.Read(code) || code > 14 || !in.Read(target)) return false;
        action = static_cast<PartyAction>(code);
        key.clear();
        if (action == PartyAction::BindIdentity)
        {
            for (unsigned i = 0; i < 36; ++i) { unsigned char c{}; if (!in.Read(c)) return false; key.push_back(static_cast<char>(c)); }
            if (!validPartyKey(key)) return false;
        }
        if (waypointAction(action))
        {
            std::uint8_t supplied{};
            if (!party || !revision || !in.Read(*party) || !*party || !in.Read(*revision) || !*revision
                || !in.Read(supplied) || supplied > 1) return false;
            if (point) point->reset();
            if (supplied)
            {
                PartyWaypoint value;
                if (!point || action != PartyAction::WaypointCreate || !readWaypoint(in, value) || !value.planar) return false;
                *point = std::move(value);
            }
            if (in.GetNumberOfUnreadBits()) return false;
            return (action == PartyAction::WaypointCreate || action == PartyAction::WaypointPermission) ? !target : target != 0;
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
