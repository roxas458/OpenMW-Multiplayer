#pragma once
#include <components/openmw-mp/CoopParty.hpp>
#include <components/openmw-mp/Packets/Player/QuestAuthority.hpp>

namespace mwmp
{
    inline constexpr unsigned maxPartyPacketBytes = maxQuestAuthorityPacketBytes + 128;
    inline bool writePartyRequest(RakNet::BitStream& out, RakNet::RakNetGUID sender,
        std::uint32_t sequence, PartyAction action, RemotePlayerId target)
    {
        if (!sequence || static_cast<unsigned>(action) > 5) return false;
        out.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); out.Write(sender);
        out.Write(sequence); out.Write(static_cast<std::uint8_t>(action)); out.Write(target);
        return true;
    }
    inline bool readPartyRequest(RakNet::BitStream& in, std::uint32_t& sequence, PartyAction& action, RemotePlayerId& target)
    {
        std::uint8_t code{};
        if (!in.Read(sequence) || !sequence || !in.Read(code) || code > 5 || !in.Read(target)
            || in.GetNumberOfUnreadBits()) return false;
        action = static_cast<PartyAction>(code);
        return (action == PartyAction::Invite || action == PartyAction::Accept || action == PartyAction::TransferLeader) ? target != 0 : target == 0;
    }
    inline bool writePartyState(RakNet::BitStream& out, RakNet::RakNetGUID server, const PartyState& s)
    {
        if (!validPartyState(s)) return false;
        out.Write(static_cast<unsigned char>(ID_MT_COOP_PARTY)); out.Write(server);
        out.Write(s.acknowledged); out.Write(s.id); out.Write(s.leader); out.Write(s.invitation);
        out.Write(static_cast<std::uint8_t>(s.members.size()));
        for (auto id : s.members) out.Write(id);
        return writeQuestAuthorityPayload(out, s.quests);
    }
    inline bool readPartyState(RakNet::BitStream& in, PartyState& result)
    {
        PartyState s; std::uint8_t count{};
        if (!in.Read(s.acknowledged) || !in.Read(s.id) || !in.Read(s.leader) || !in.Read(s.invitation)
            || !in.Read(count) || count > maxPartyMembers) return false;
        for (unsigned i = 0; i < count; ++i)
        { RemotePlayerId id{}; if (!in.Read(id) || !s.members.insert(id).second) return false; }
        if (!readQuestAuthority(in, s.quests) || !validPartyState(s)) return false;
        result = std::move(s); return true;
    }
}
