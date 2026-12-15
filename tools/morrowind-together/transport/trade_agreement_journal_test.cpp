#include <components/openmw-mp/TradeAgreementJournal.hpp>
#include <iostream>

int main()
{
    using namespace mwmp;
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() /
        ("mt-trade-agreement-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{root};
    const auto world = root / "world.mtw";
    const auto enchanted = encodeItemInstance({"sword","",42,3.5f,0.f});
    if (!enchanted) return 2;
    PlayerInventory a{3, {{*enchanted,1}}}, b{7, {{"gold_001",20}}};
    PlayerTrade t{11,22,1,3,7,*enchanted,"gold_001",1,5};
    TradeNotice n{TradeAction::Agreed,t,true,true};
    const auto bytes = tradeAgreementBytes("world-a",n,a,b);
    if (bytes.empty() || bytes.find("NO_SETTLEMENT") == std::string::npos
        || !recordTradeAgreement(world,"world-a",n,a,b)) return 3;
    const auto published = tradeAgreementKey(world,t) / "agreement.txt";
    std::ifstream in(published,std::ios::binary);
    const std::string actual((std::istreambuf_iterator<char>(in)),{});
    in.close();
    if (actual != bytes || recordTradeAgreement(world,"world-a",n,a,b)) return 4;
    ++n.trade.nonce;
    if (!fs::create_directory(tradeAgreementKey(world,n.trade))
        || recordTradeAgreement(world,"world-a",n,a,b)) return 5;
    ++n.trade.nonce; ++a.revision;
    if (recordTradeAgreement(world,"world-a",n,a,b)
        || fs::exists(tradeAgreementKey(world,n.trade))) return 6;
    --a.revision; n.toConfirmed = false;
    if (recordTradeAgreement(world,"world-a",n,a,b)) return 7;
    if (a.items.at(*enchanted)!=1 || b.items.at("gold_001")!=20) return 8;
    std::cout << "MT_TRADE_AGREEMENT_JOURNAL_OK\n";
}
