#pragma once
#include <components/openmw-mp/ContainerTransfer.hpp>
#include <components/openmw-mp/ClientSaveFence.hpp>
#include <charconv>
#include <optional>
#include <cmath>
#include <set>

namespace mwmp
{
    // Single-entry recovery is deliberately conservative. A legacy journal is
    // sufficient for a debit only, never for a grant. New grants require the
    // recorded base-save fingerprint and exact transferable inventory.
    struct StartupTransferRecovery
    {
        ContainerTransfer request;
        std::string server, baseSave;
        unsigned short port = 0;
        InventoryItems before;
        ContainerDelta delta;
        std::optional<std::pair<std::uint64_t, std::uint64_t>> baseFingerprint;
    };

    inline std::optional<std::string> startupRecoveryHex(std::string_view input)
    {
        if (input.size() % 2 || input.size() > 1024 * 1024) return std::nullopt;
        std::string out;
        for (std::size_t i = 0; i < input.size(); i += 2)
        {
            unsigned value{};
            auto [end, ec] = std::from_chars(input.data() + i, input.data() + i + 2, value, 16);
            if (ec != std::errc{} || end != input.data() + i + 2) return std::nullopt;
            out += static_cast<char>(value);
        }
        if (out.find('\0') != std::string::npos) return std::nullopt;
        return out;
    }

    inline std::optional<std::pair<std::uint64_t, std::uint64_t>> recoverySaveFingerprint(
        const std::filesystem::path& path)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in) return std::nullopt;
        std::uint64_t size = 0, hash = 14695981039346656037ull;
        char buf[8192];
        while (in)
        {
            in.read(buf, sizeof(buf));
            const auto count = in.gcount();
            for (std::streamsize i = 0; i < count; ++i)
            {
                hash ^= static_cast<unsigned char>(buf[i]);
                hash *= 1099511628211ull;
            }
            size += static_cast<std::uint64_t>(count);
        }
        if (!in.eof() || in.bad() || !size) return std::nullopt;
        return std::pair{size, hash};
    }

    inline bool recoveryDebit(ContainerOp op)
    { return op == ContainerOp::Put || op == ContainerOp::GroundDrop; }

    inline std::optional<InventoryItems> recoveryInventoryTarget(
        const StartupTransferRecovery& rec, TransferStatus status)
    {
        if (!validTransfer(rec.request) || !transferSettled(status)
            || !validInventory({1, rec.before}) || rec.delta.empty()
            || (!rec.baseFingerprint && !recoveryDebit(rec.request.op))) return std::nullopt;
        const auto& req = rec.request;
        // A TakeAll receipt does not carry the individual granted stacks.
        // Never reconstruct a credit that cannot be checked against the exact request.
        if (req.op == ContainerOp::TakeAll || req.op == ContainerOp::NpcTakeAll) return std::nullopt;
        if (recoveryDebit(req.op))
        {
            if (rec.delta != ContainerDelta{{req.item, -static_cast<int>(req.count)}}) return std::nullopt;
        }
        else if (rec.delta != ContainerDelta{{req.item, static_cast<int>(req.count)}}) return std::nullopt;
        auto target = rec.before;
        std::set<std::string> keys;
        for (const auto& [id, delta] : rec.delta)
        {
            if (!decodeItemInstance(id) || !keys.insert(id).second || !delta
                || (recoveryDebit(req.op) ? delta >= 0 : delta <= 0)
                || delta < -static_cast<int>(maxContainerItemCount) || delta > static_cast<int>(maxContainerItemCount))
                return std::nullopt;
            const auto found = target.find(id);
            const auto count = found == target.end() ? 0u : found->second;
            const auto next = static_cast<std::int64_t>(count) + delta;
            if (next < 0 || next > maxInventoryCount) return std::nullopt;
            if (!next) target.erase(id);
            else target[id] = static_cast<unsigned>(next);
        }
        if (!validInventory({1, target})) return std::nullopt;
        return status == TransferStatus::Accepted ? target : rec.before;
    }

    inline std::optional<StartupTransferRecovery> parseStartupTransferRecovery(std::string_view line)
    {
        if (line.size() > 1024 * 1024 || line.find('\0') != std::string_view::npos) return std::nullopt;
        StartupTransferRecovery rec;
        auto& req = rec.request;
        std::istringstream head{std::string(line)};
        head.imbue(std::locale::classic());
        std::string tag, encoded, extra;
        if (!(head >> tag >> req.origin >> req.sequence >> req.cellRevision >> encoded)
            || tag != "MT2" || head >> extra) return std::nullopt;
        // The outer payload contains newlines, but must never contain NULs.
        const auto details = startupRecoveryHex(encoded);
        if (!details) return std::nullopt;
        std::istringstream in(*details);
        in.imbue(std::locale::classic());
        const auto readHex = [&](std::string& value) {
            std::string hex;
            if (!(in >> hex)) return false;
            const auto decoded = startupRecoveryHex(hex);
            if (!decoded) return false;
            value = *decoded;
            return true;
        };
        unsigned cellKind{}, op{}, port{};
        if (!(in >> tag) || tag != "server" || !readHex(rec.server) || !(in >> port)
            || rec.server.empty() || !port || port > 65535 || !(in >> tag) || tag != "base-save" || !readHex(rec.baseSave)
            || rec.baseSave.empty() || !(in >> tag >> cellKind) || tag != "cell" || cellKind > 2
            || !readHex(req.cell.id) || !(in >> req.cell.x >> req.cell.y)
            || !(in >> tag >> req.key.first >> req.key.second) || tag != "object" || !readHex(req.base)
            || !(in >> tag >> op >> req.count) || tag != "operation" || op > static_cast<unsigned>(ContainerOp::NpcTakeAll))
            return std::nullopt;
        rec.port = static_cast<unsigned short>(port);
        req.cell.kind = static_cast<CellKind>(cellKind);
        req.op = static_cast<ContainerOp>(op);
        // TakeAll encodes the empty item as an empty field; the next token is revision.
        if (req.op != ContainerOp::TakeAll && req.op != ContainerOp::NpcTakeAll && !readHex(req.item))
            return std::nullopt;
        if (!(in >> req.inventoryRevision >> tag >> req.dropPosition[0] >> req.dropPosition[1] >> req.dropPosition[2])
            || tag != "position") return std::nullopt;
        while (in >> tag)
        {
            if (tag == "base-hash")
            {
                std::pair<std::uint64_t, std::uint64_t> fp{};
                if (rec.baseFingerprint || !(in >> fp.first >> fp.second) || !fp.first) return std::nullopt;
                rec.baseFingerprint = fp;
                continue;
            }
            std::string id;
            int amount{};
            if ((tag != "before" && tag != "delta") || !readHex(id) || !(in >> amount)) return std::nullopt;
            if (tag == "before")
            {
                if (amount <= 0 || !rec.before.emplace(id, static_cast<unsigned>(amount)).second) return std::nullopt;
            }
            else rec.delta.emplace_back(id, amount);
            if (rec.before.size() > maxInventoryEntries || rec.delta.size() > maxInventoryEntries) return std::nullopt;
        }
        if (!in.eof() || in.bad() || !recoveryInventoryTarget(rec, TransferStatus::Accepted)) return std::nullopt;
        return rec;
    }

    inline std::optional<StartupTransferRecovery> readStartupTransferRecovery(const std::filesystem::path& path)
    {
        std::error_code ec;
        if (!std::filesystem::is_regular_file(path, ec) || ec
            || std::filesystem::file_size(path, ec) > 1024 * 1024 || ec) return std::nullopt;
        std::ifstream in(path, std::ios::binary);
        std::string line, extra;
        if (!std::getline(in, line) || std::getline(in, extra) || !in.eof() || in.bad()) return std::nullopt;
        return parseStartupTransferRecovery(line);
    }
}
