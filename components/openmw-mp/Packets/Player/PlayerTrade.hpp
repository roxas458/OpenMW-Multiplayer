#pragma once
#include <components/openmw-mp/PlayerTrade.hpp>
#include <components/openmw-mp/Packets/Player/PlayerSnapshot.hpp>

namespace mwmp
{
    inline constexpr unsigned maxTradePacketBytes = 4096;
    inline bool validTradeNotice(const TradeNotice& n, bool response)
    {
        if (!validPlayerTrade(n.trade)) return false;
        if (!response)
            return (n.action == TradeAction::Offer || n.action == TradeAction::Confirm || n.action == TradeAction::Cancel)
                && !n.fromConfirmed && !n.toConfirmed;
        if (n.action == TradeAction::Agreed) return n.fromConfirmed && n.toConfirmed;
        if (n.action == TradeAction::Pending) return !(n.fromConfirmed && n.toConfirmed);
        if (n.action == TradeAction::Rejected) return !n.fromConfirmed && !n.toConfirmed;
        return n.action == TradeAction::Cancelled;
    }
    inline bool writePlayerTrade(RakNet::BitStream& out, RakNet::RakNetGUID guid, const TradeNotice& n, bool response)
    {
        if (!validTradeNotice(n, response)) return false;
        const auto& t = n.trade;
        out.Write(static_cast<unsigned char>(ID_MT_PLAYER_TRADE)); out.Write(guid);
        out.Write(static_cast<std::uint8_t>(n.action));
        out.Write(t.from); out.Write(t.to); out.Write(t.nonce); out.Write(t.fromRevision); out.Write(t.toRevision);
        writeAppearanceId(out, t.give); writeAppearanceId(out, t.receive);
        out.Write(t.giveCount); out.Write(t.receiveCount);
        out.Write(static_cast<std::uint8_t>(n.fromConfirmed)); out.Write(static_cast<std::uint8_t>(n.toConfirmed));
        // Preserve the old single-stack packet when no extension is necessary.
        if (!t.extraGive.empty() || !t.extraReceive.empty())
        {
            const auto writeExtras = [&](const InventoryItems& items) {
                out.Write(static_cast<std::uint8_t>(items.size()));
                for (const auto& [id, count] : items) { writeAppearanceId(out, id); out.Write(count); }
            };
            writeExtras(t.extraGive); writeExtras(t.extraReceive);
        }
        return out.GetNumberOfBytesUsed() <= maxTradePacketBytes;
    }
    inline bool readPlayerTrade(RakNet::BitStream& in, TradeNotice& result, bool response)
    {
        TradeNotice n;
        auto& t = n.trade;
        std::uint8_t action{}, from{}, to{};
        if (!in.Read(action) || action > static_cast<std::uint8_t>(TradeAction::Rejected)
            || !in.Read(t.from) || !in.Read(t.to) || !in.Read(t.nonce) || !in.Read(t.fromRevision) || !in.Read(t.toRevision)
            || !readAppearanceId(in, t.give) || !readAppearanceId(in, t.receive)
            || !in.Read(t.giveCount) || !in.Read(t.receiveCount) || !in.Read(from) || from > 1 || !in.Read(to) || to > 1
            ) return false;
        if (in.GetNumberOfUnreadBits())
        {
            const auto readExtras = [&](InventoryItems& items) {
                std::uint8_t count{};
                if (!in.Read(count) || count >= maxTradeStacksPerSide) return false;
                for (unsigned i = 0; i < count; ++i)
                {
                    std::string id; std::uint32_t amount{};
                    if (!readAppearanceId(in, id) || !in.Read(amount) || !items.emplace(id, amount).second) return false;
                }
                return true;
            };
            if (!readExtras(t.extraGive) || !readExtras(t.extraReceive) || in.GetNumberOfUnreadBits()
                || (t.extraGive.empty() && t.extraReceive.empty())) return false;
        }
        n.action = static_cast<TradeAction>(action); n.fromConfirmed = from != 0; n.toConfirmed = to != 0;
        if (!validTradeNotice(n, response)) return false;
        result = std::move(n);
        return true;
    }
}
