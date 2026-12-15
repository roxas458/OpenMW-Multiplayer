#include <components/openmw-mp/Packets/Player/PlayerTrade.hpp>
#include <iostream>

int main()
{
    using namespace mwmp;
    using namespace std::chrono;
    PlayerInventory a{3, {{"a", 9}}}, b{7, {{"b", 6}}};
    PlayerTrade t{11, 22, 1, 3, 7, "a", "b", 4, 2};
    const auto plan = planPlayerTrade(t, a, b);
    if (!plan || plan->from.items != InventoryItems{{"a",5},{"b",2}}
        || plan->to.items != InventoryItems{{"a",4},{"b",4}}
        || plan->from.revision != 4 || plan->to.revision != 8
        || a.items.at("a") != 9 || b.items.at("b") != 6) return 1;
    auto bad = t; bad.giveCount = 10;
    if (planPlayerTrade(bad,a,b) || planPlayerTrade(t,plan->from,b)) return 2;
    PlayerTradeBook book;
    const auto now = steady_clock::time_point{} + seconds(10);
    auto check = [&](const PlayerTrade& x) { return planPlayerTrade(x,a,b).has_value(); };
    if (book.offer(33,t,now,check)) return 3;
    auto n = book.offer(11,t,now,check);
    if (!n || n->action != TradeAction::Pending || book.offer(11,t,now,check)) return 4;
    if (book.respond(33,t,TradeAction::Confirm,now,check)) return 5;
    n = book.respond(11,t,TradeAction::Confirm,now,check);
    if (!n || n->action != TradeAction::Pending || !n->fromConfirmed || n->toConfirmed) return 6;
    n = book.respond(22,t,TradeAction::Confirm,now,check);
    if (!n || n->action != TradeAction::Agreed || !n->toConfirmed || book.respond(22,t,TradeAction::Confirm,now,check)
        || book.offer(11,t,now,check)) return 7;
    RakNet::BitStream out; unsigned char type{}; RakNet::RakNetGUID guid; TradeNotice read;
    if (!writePlayerTrade(out, guid, *n, true) || !out.Read(type) || type != ID_MT_PLAYER_TRADE
        || !out.Read(guid) || !readPlayerTrade(out, read, true) || read.trade != t
        || read.action != TradeAction::Agreed || !read.fromConfirmed || !read.toConfirmed) return 8;
    ++t.nonce;
    if (!book.offer(11,t,now,check)) return 9;
    auto expired = book.expire(now+tradeTimeout,check);
    if (expired.size()!=1 || expired.front().action!=TradeAction::Cancelled) return 10;
    ++t.nonce;
    if (!book.offer(11,t,now,check) || book.disconnect(22,now).size()!=1) return 11;
    ++t.nonce;
    if (!book.offer(11,t,now,check) || book.cancelParticipant(11,now).size()!=1
        || book.offer(11,t,now,check)) return 12;
    ++t.nonce;
    if (!book.offer(11,t,now,check)) return 12;
    ++a.revision;
    n = book.respond(22,t,TradeAction::Confirm,now,check);
    if (!n || n->action != TradeAction::Cancelled) return 13;
    PlayerInventory multiA{3, {{"a",9},{"c",2}}}, multiB{7, {{"b",6}}};
    PlayerTrade multi{11,22,10,3,7,"a","b",4,2};
    multi.extraGive.emplace("c",2);
    auto basket = planPlayerTrade(multi,multiA,multiB);
    if (!basket || basket->to.items.at("c") != 2 || basket->from.items.contains("c")) return 14;
    TradeNotice multiNotice{TradeAction::Offer,multi};
    RakNet::BitStream multiWire;
    if (!writePlayerTrade(multiWire,guid,multiNotice,false) || !multiWire.Read(type)
        || !multiWire.Read(guid) || !readPlayerTrade(multiWire,read,false) || read.trade != multi) return 15;
    auto gift = multi; gift.receive.clear(); gift.receiveCount = 0;
    basket = planPlayerTrade(gift,multiA,multiB);
    if (!basket || basket->to.items.at("b") != 6 || basket->from.items.contains("b")) return 16;
    RakNet::BitStream giftWire;
    if (!writePlayerTrade(giftWire,guid,{TradeAction::Offer,gift},false) || !giftWire.Read(type)
        || !giftWire.Read(guid) || !readPlayerTrade(giftWire,read,false) || read.trade != gift) return 17;
    multi.extraGive.emplace("a",1);
    if (validPlayerTrade(multi)) return 18;
    std::cout << "MT_PLAYER_TRADE_NEGOTIATION_OK\n";
}
