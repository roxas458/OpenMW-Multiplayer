#pragma once
#include <components/openmw-mp/PlayerTrade.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <locale>
#include <iterator>

namespace mwmp
{
    // Immutable diagnostic agreement, NOT a committed settlement receipt.
    // The local filesystem is trusted. No native ownership changes are made.
    inline std::string tradeJournalHex(std::string_view value)
    {
        constexpr char hex[] = "0123456789abcdef";
        std::string result;
        for (unsigned char c : value) { result += hex[c >> 4]; result += hex[c & 15]; }
        return result;
    }

    inline std::string tradeAgreementBytes(std::string_view world, const TradeNotice& notice,
        const PlayerInventory& from, const PlayerInventory& to)
    {
        if (world.empty() || world.size() > 256 || notice.action != TradeAction::Agreed
            || !notice.fromConfirmed || !notice.toConfirmed) return {};
        const auto plan = planPlayerTrade(notice.trade, from, to);
        if (!plan) return {};
        const auto& t = notice.trade;
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << "MT-TRADE-AGREEMENT2 NO_SETTLEMENT\n" << tradeJournalHex(world) << '\n'
            << t.from << ' ' << t.to << ' ' << t.nonce << ' ' << t.fromRevision << ' ' << t.toRevision << '\n'
            << tradeJournalHex(t.give) << ' ' << t.giveCount << ' ' << tradeJournalHex(t.receive) << ' ' << t.receiveCount << '\n';
        const auto inventory = [&](std::string_view label, const PlayerInventory& value) {
            out << label << ' ' << value.revision << ' ' << value.items.size() << '\n';
            for (const auto& [id, count] : value.items) out << tradeJournalHex(id) << ' ' << count << '\n';
        };
        inventory("GIVE", {1, tradeGive(t)}); inventory("RECEIVE", {1, tradeReceive(t)});
        inventory("FROM_BEFORE", from); inventory("TO_BEFORE", to);
        inventory("FROM_PLANNED", plan->from); inventory("TO_PLANNED", plan->to);
        out << "END NO_SETTLEMENT\n";
        return out.str();
    }

    inline std::filesystem::path tradeAgreementDirectory(const std::filesystem::path& worldPath)
    {
        auto result = worldPath; result += ".trade-agreements"; return result;
    }
    inline std::filesystem::path tradeAgreementKey(const std::filesystem::path& worldPath, const PlayerTrade& t)
    {
        return tradeAgreementDirectory(worldPath) / (std::to_string(t.from) + "-" + std::to_string(t.nonce));
    }
    // A directory reservation is never reused, including after interrupted
    // writes. Publish only verified bytes in the same directory. This is a
    // process-crash diagnostic, not fsync-backed financial-grade persistence.
    inline bool recordTradeAgreement(const std::filesystem::path& worldPath, std::string_view world,
        const TradeNotice& notice, const PlayerInventory& from, const PlayerInventory& to) noexcept
    {
        try
        {
            if (worldPath.empty()) return false;
            const auto bytes = tradeAgreementBytes(world, notice, from, to);
            if (bytes.empty() || bytes.size() > 256*1024) return false;
            namespace fs = std::filesystem;
            const auto root = tradeAgreementDirectory(worldPath);
            fs::create_directories(root);
            if (fs::is_symlink(fs::symlink_status(root)) || !fs::is_directory(root)) return false;
            // Keep storage bounded; never evict a historical agreement implicitly.
            unsigned entries = 0;
            for (const auto& entry : fs::directory_iterator(root))
                if (++entries >= 4096) return false;
            const auto key = tradeAgreementKey(worldPath, notice.trade);
            if (!fs::create_directory(key)) return false;
            const auto staging = key / "agreement.tmp", published = key / "agreement.txt";
            {
                std::ofstream out(staging, std::ios::binary | std::ios::trunc);
                out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                out.flush(); out.close();
                if (!out) return false;
            }
            {
                std::ifstream in(staging, std::ios::binary);
                const std::string readback((std::istreambuf_iterator<char>(in)), {});
                if (in.bad() || readback != bytes) return false;
            }
            fs::rename(staging, published);
            return true;
        }
        catch (...) { return false; }
    }
}
