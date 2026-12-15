#pragma once
#include <components/openmw-mp/ContainerTransfer.hpp>
#include <components/openmw-mp/ClientSaveFence.hpp>
#include <charconv>
#include <optional>
#include <cmath>
#include <set>
#include <stdexcept>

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
        std::error_code ec;
        if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path, ec)) || ec)
            return std::nullopt;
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

    // A missing source is distinct from an inaccessible or mismatched save.
    // It is a UI diagnosis only: the original fence must remain blocked.
    class MissingStartupRecoverySave : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    inline bool definitelyMissingRecoveryPath(const std::filesystem::path& path)
    {
        std::error_code ec;
        const auto status = std::filesystem::symlink_status(path, ec);
        return (status.type() == std::filesystem::file_type::not_found
                && (!ec || ec == std::errc::no_such_file_or_directory))
            || (status.type() == std::filesystem::file_type::none && ec == std::errc::no_such_file_or_directory);
    }

    // Resolve only the recorded native save or its exact verified sibling backup.
    // The fingerprint is the existing local integrity check, not authentication.
    // Never use the newest save as a substitute and never overwrite a file.
    inline std::filesystem::path resolveStartupRecoverySave(const std::filesystem::path& saves,
        const std::filesystem::path& recorded,
        const std::optional<std::pair<std::uint64_t, std::uint64_t>>& fingerprint,
        const std::filesystem::path& selected = {})
    {
        namespace fs = std::filesystem;
        if (!recorded.is_absolute() || recorded.extension() != ".omwsave")
            throw std::runtime_error("Recovery journal has no valid original save path");
        std::error_code ec;
        // Classify definite absence only for a path lexically contained in this
        // profile. The canonical containment and fingerprint checks below remain
        // mandatory for any actual recovery.
        const auto lexical = recorded.lexically_normal().lexically_relative(saves.lexically_normal());
        const bool inside = !lexical.empty() && !lexical.is_absolute() && *lexical.begin() != "..";
        const auto root = fs::canonical(saves, ec);
        if (ec || !fs::is_directory(root))
        {
            if (inside && definitelyMissingRecoveryPath(saves))
                throw MissingStartupRecoverySave("Original saves directory is missing");
            throw std::runtime_error("Save directory is missing or inaccessible. Restore it from your backup");
        }
        const auto parent = fs::canonical(recorded.parent_path(), ec);
        if (ec || !fs::is_directory(parent))
        {
            if (inside && definitelyMissingRecoveryPath(recorded.parent_path()))
                throw MissingStartupRecoverySave("Original character directory is missing");
            throw std::runtime_error("Original character directory is missing or inaccessible. Restore it from your backup");
        }
        const auto base = parent / recorded.filename();
        const auto relative = base.lexically_relative(root);
        if (relative.empty() || relative.is_absolute() || *relative.begin() == "..")
            throw std::runtime_error("Original save is outside the configured saves directory");
        // MSVC and libstdc++ differ in the error_code accompanying a
        // missing file. A definite not_found status is safe to recover;
        // unknown/inaccessible status must not be treated as absence.
        ec.clear();
        const auto status = fs::symlink_status(base, ec);
        const bool missing = status.type() == fs::file_type::not_found
            || (ec == std::errc::no_such_file_or_directory && status.type() == fs::file_type::none);
        if (!missing && (ec || !fs::status_known(status)))
            throw std::runtime_error("Original save cannot be inspected: " + ec.message());
        const bool present = !missing && fs::exists(status);
        if (present && !fs::is_regular_file(status))
            throw std::runtime_error("Original save is not a regular file");
        if (!selected.empty())
        {
            ec.clear();
            const auto chosen = fs::weakly_canonical(selected, ec);
            if (ec || chosen != base)
            {
                ec.clear();
                if (!present || !fs::equivalent(selected, base, ec) || ec)
                    throw std::runtime_error("Select the original character save, not a different slot");
            }
        }
        if (present)
        {
            if (fingerprint && recoverySaveFingerprint(base) != fingerprint)
                throw std::runtime_error("Original save has changed. Restore the exact original from a backup; do not overwrite it with another slot");
            return base;
        }
        if (!fingerprint)
            throw MissingStartupRecoverySave("Original save is missing and this journal has no fingerprint. Restore the original save manually");
        auto backup = base;
        backup += ".bak";
        ec.clear();
        const auto backupStatus = fs::symlink_status(backup, ec);
        if (definitelyMissingRecoveryPath(backup))
            throw MissingStartupRecoverySave("Original save and its sibling backup are missing");
        if (ec || !fs::is_regular_file(backupStatus) || recoverySaveFingerprint(backup) != fingerprint)
            throw std::runtime_error("Original save is missing and no matching .bak was found. Restore the exact recorded save from a backup");
        // Copy, never rename the backup or overwrite a newly created original.
        // Leave both files for review on any failure. The caller still verifies
        // native content, inventory and the authoritative server receipt.
        ec.clear();
        if (!fs::copy_file(backup, base, fs::copy_options::none, ec) || ec)
            throw std::runtime_error("Could not restore the matching backup without overwriting a file");
        if (recoverySaveFingerprint(base) != fingerprint)
            throw std::runtime_error("Restored copy failed verification. Preserve both files for review");
        return base;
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
        if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path, ec)) || ec
            || std::filesystem::file_size(path, ec) > 1024 * 1024 || ec) return std::nullopt;
        std::ifstream in(path, std::ios::binary);
        std::string line, extra;
        if (!std::getline(in, line) || std::getline(in, extra) || !in.eof() || in.bad()) return std::nullopt;
        return parseStartupTransferRecovery(line);
    }
}
