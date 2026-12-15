#pragma once
#include <components/openmw-mp/PlayerInventory.hpp>
#include <components/openmw-mp/PlayerSnapshot.hpp>
#include <chrono>
#include <limits>
#include <utility>
#include <vector>

namespace mwmp
{
    // Negotiation only. No path in this module changes native or server inventory.
    enum class TradeAction : std::uint8_t { Offer, Confirm, Cancel, Pending, Agreed, Cancelled, Rejected };
    struct PlayerTrade
    {
        RemotePlayerId from = 0, to = 0;
        std::uint32_t nonce = 0, fromRevision = 0, toRevision = 0;
        std::string give, receive;
        std::uint32_t giveCount = 0, receiveCount = 0;
        InventoryItems extraGive, extraReceive;
        bool operator==(const PlayerTrade&) const = default;
    };
    struct TradeNotice
    {
        TradeAction action = TradeAction::Offer;
        PlayerTrade trade;
        bool fromConfirmed = false, toConfirmed = false;
    };
    inline constexpr auto tradeTimeout = std::chrono::seconds(30);
    inline constexpr std::size_t maxTradeStacksPerSide = 8;
    inline InventoryItems tradeGive(const PlayerTrade& t)
    {
        auto items = t.extraGive;
        if (!t.give.empty()) items.emplace(t.give, t.giveCount);
        return items;
    }
    inline InventoryItems tradeReceive(const PlayerTrade& t)
    {
        auto items = t.extraReceive;
        if (!t.receive.empty()) items.emplace(t.receive, t.receiveCount);
        return items;
    }
    inline bool validPlayerTrade(const PlayerTrade& t)
    {
        if (!t.from || !t.to || t.from == t.to || !t.nonce || !t.fromRevision || !t.toRevision
            || !decodeItemInstance(t.give) || !t.giveCount || t.extraGive.contains(t.give)
            || (t.receive.empty() ? (t.receiveCount || !t.extraReceive.empty())
                : (!decodeItemInstance(t.receive) || !t.receiveCount || t.extraReceive.contains(t.receive)))
            || t.extraGive.size() >= maxTradeStacksPerSide || t.extraReceive.size() >= maxTradeStacksPerSide)
            return false;
        const auto give = tradeGive(t), receive = tradeReceive(t);
        if (!validInventory({1, give}) || !validInventory({1, receive})) return false;
        for (const auto& [id, count] : give)
            if (receive.contains(id)) return false;
        return true;
    }
    inline bool tradeParticipant(const PlayerTrade& t, RemotePlayerId id)
    { return id && (id == t.from || id == t.to); }
    struct PlayerTradePlan { PlayerInventory from, to; };
    // Pure compare-and-swap planning: debit both original inventories before
    // crediting either. Never publish this plan before durable two-party escrow.
    inline std::optional<PlayerTradePlan> planPlayerTrade(const PlayerTrade& t,
        const PlayerInventory& from, const PlayerInventory& to)
    {
        if (!validPlayerTrade(t) || !validInventory(from) || !validInventory(to)
            || from.revision != t.fromRevision || to.revision != t.toRevision
            || from.revision == std::numeric_limits<std::uint32_t>::max()
            || to.revision == std::numeric_limits<std::uint32_t>::max()) return {};
        PlayerTradePlan plan{from, to};
        const auto debit = [](InventoryItems& items, const std::string& id, std::uint32_t count) {
            const auto it = items.find(id);
            if (it == items.end() || it->second < count) return false;
            if ((it->second -= count) == 0) items.erase(it);
            return true;
        };
        const auto give = tradeGive(t), receive = tradeReceive(t);
        for (const auto& [id, count] : give) if (!debit(plan.from.items, id, count)) return {};
        for (const auto& [id, count] : receive) if (!debit(plan.to.items, id, count)) return {};
        for (const auto& [id, count] : give) plan.to.items[id] += count;
        for (const auto& [id, count] : receive) plan.from.items[id] += count;
        ++plan.from.revision; ++plan.to.revision;
        if (!validInventory(plan.from) || !validInventory(plan.to)) return {};
        return plan;
    }
    inline bool tradeNear(const PlayerSnapshot& a, const PlayerSnapshot& b)
    {
        if (!validCell(a.cell) || a.cell.kind == CellKind::Unavailable || a.cell != b.cell) return false;
        double squared = 0;
        for (unsigned i = 0; i < 3; ++i)
        {
            if (!std::isfinite(a.position[i]) || !std::isfinite(b.position[i])) return false;
            const double d = static_cast<double>(a.position[i]) - b.position[i];
            squared += d*d;
        }
        return squared <= 512.0*512.0;
    }
    class PlayerTradeBook
    {
        using Clock = std::chrono::steady_clock;
        struct Entry { TradeNotice notice; Clock::time_point created; };
        std::map<RemotePlayerId, Entry> mOffers;
        std::map<RemotePlayerId, std::uint32_t> mNonce;
        bool busy(RemotePlayerId id) const
        {
            for (const auto& [key, entry] : mOffers)
                if (tradeParticipant(entry.notice.trade, id)) return true;
            return false;
        }
    public:
        template<class Check>
        std::optional<TradeNotice> offer(RemotePlayerId sender, const PlayerTrade& t, Clock::time_point now, Check&& check)
        {
            if (!validPlayerTrade(t) || sender != t.from) return {};
            auto& nonce = mNonce[sender];
            if (t.nonce <= nonce) return {};
            nonce = t.nonce;
            if (mOffers.size() >= 64 || busy(t.from) || busy(t.to) || !check(t))
                return TradeNotice{TradeAction::Rejected, t};
            TradeNotice n{TradeAction::Pending, t};
            mOffers.emplace(t.from, Entry{n, now});
            return n;
        }
        template<class Check>
        std::optional<TradeNotice> respond(RemotePlayerId sender, const PlayerTrade& t, TradeAction action,
            Clock::time_point now, Check&& check)
        {
            const auto it = mOffers.find(t.from);
            if (!tradeParticipant(t, sender) || it == mOffers.end() || it->second.notice.trade != t
                || (action != TradeAction::Confirm && action != TradeAction::Cancel)) return {};
            auto& n = it->second.notice;
            if (action == TradeAction::Cancel || now < it->second.created || now-it->second.created >= tradeTimeout || !check(t))
                n.action = TradeAction::Cancelled;
            else
            {
                if (sender == t.from) n.fromConfirmed = true;
                else n.toConfirmed = true;
                if (n.fromConfirmed && n.toConfirmed) n.action = TradeAction::Agreed;
            }
            auto result = n;
            if (n.action != TradeAction::Pending) mOffers.erase(it);
            return result;
        }
        template<class Check>
        std::vector<TradeNotice> expire(Clock::time_point now, Check&& check)
        {
            std::vector<TradeNotice> result;
            for (auto it = mOffers.begin(); it != mOffers.end();)
            {
                auto& n = it->second.notice;
                if (now < it->second.created || now-it->second.created >= tradeTimeout || !check(n.trade))
                {
                    n.action = TradeAction::Cancelled;
                    result.push_back(n);
                    it = mOffers.erase(it);
                }
                else ++it;
            }
            return result;
        }
        std::vector<TradeNotice> cancelParticipant(RemotePlayerId id, Clock::time_point now)
        {
            return expire(now, [&](const auto& t) { return !tradeParticipant(t, id); });
        }
        std::vector<TradeNotice> disconnect(RemotePlayerId id, Clock::time_point now)
        {
            auto result = cancelParticipant(id, now);
            mNonce.erase(id);
            return result;
        }
    };
}
