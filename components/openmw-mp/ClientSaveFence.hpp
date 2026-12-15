#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace mwmp
{
    // Diagnostic journal, not automatic native escrow recovery. One writer
    // per user-data directory; never clear a marker inherited after a crash.
    class ClientSaveFence
    {
        std::filesystem::path mPath;
        bool mTouched = false;
        static constexpr std::uintmax_t maxJournalBytes = 1024 * 1024;

        // Read bounded evidence without following a symlink. Exact readback
        // is necessary before clearing the only live recovery marker.
        static std::optional<std::string> readEvidence(const std::filesystem::path& path,
            std::uintmax_t limit)
        {
            std::error_code ec;
            if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path, ec)) || ec)
                return std::nullopt;
            const auto size = std::filesystem::file_size(path, ec);
            if (ec || size > limit) return std::nullopt;
            std::ifstream in(path, std::ios::binary);
            if (!in) return std::nullopt;
            std::string bytes(static_cast<std::size_t>(size), '\0');
            if (!in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))
                || in.peek() != std::char_traits<char>::eof() || in.bad()) return std::nullopt;
            return bytes;
        }

    public:
        explicit ClientSaveFence(std::filesystem::path path) : mPath(std::move(path)) {}
        bool blocked() const noexcept
        {
            std::error_code ec;
            const auto status = std::filesystem::symlink_status(mPath, ec);
            // A dangling link is an existing journal entry, not an empty
            // profile. Only definite absence permits a new transfer.
            if (status.type() == std::filesystem::file_type::not_found) return false;
            if (ec == std::errc::no_such_file_or_directory
                && status.type() == std::filesystem::file_type::none) return false;
            return true;
        }

        // Only the startup recovery path may adopt an existing journal, after
        // verifying the source save, exact receipt and native inventory.
        bool adoptRecoveredJournal() noexcept
        {
            std::error_code ec;
            if (mTouched || !std::filesystem::is_regular_file(std::filesystem::symlink_status(mPath, ec)) || ec)
                return false;
            mTouched = true;
            return true;
        }

        // Encode arbitrary mod IDs and paths without introducing record separators.
        static std::string hex(std::string_view value)
        {
            constexpr char digits[] = "0123456789abcdef";
            std::string result;
            result.reserve(value.size() * 2);
            for (unsigned char ch : value)
            {
                result += digits[ch >> 4];
                result += digits[ch & 15];
            }
            return result;
        }

        // Native startup recovery only supports one outstanding entry.
        bool recordSingle(std::uint64_t origin, std::uint32_t sequence, std::uint64_t revision,
            std::string_view details) noexcept
        {
            return !blocked() && !details.empty() && record(origin, sequence, revision, details);
        }

        bool record(std::uint64_t origin, std::uint32_t sequence, std::uint64_t revision,
            std::string_view details = {}) noexcept
        {
            try
            {
                if (!origin || !sequence || !revision || (!mTouched && blocked())
                    || details.size() > maxJournalBytes / 2) return false;
                std::ostringstream line;
                line.imbue(std::locale::classic());
                line << (details.empty() ? "MT1 " : "MT2 ") << origin << ' ' << sequence << ' ' << revision;
                if (!details.empty()) line << ' ' << hex(details);
                line << '\n';
                const auto bytes = line.str();
                if (!mPath.parent_path().empty()) std::filesystem::create_directories(mPath.parent_path());
                std::error_code ec;
                const auto status = std::filesystem::symlink_status(mPath, ec);
                const bool missing = status.type() == std::filesystem::file_type::not_found
                    || (ec == std::errc::no_such_file_or_directory && status.type() == std::filesystem::file_type::none);
                if (!missing && (ec || !std::filesystem::is_regular_file(status) || !mTouched)) return false;
                ec.clear();
                const bool present = !missing;
                const auto size = present ? std::filesystem::file_size(mPath, ec) : 0;
                if (ec || size > maxJournalBytes || bytes.size() > maxJournalBytes - size) return false;
                std::ofstream out(mPath, std::ios::app | std::ios::binary);
                if (!out) return false;
                mTouched = true;
                out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                out.flush(); out.close();
                return static_cast<bool>(out) && blocked();
            }
            catch (...) { return false; }
        }

        // Retain a diagnostic copy linked to the exact native file contents
        // before clearing the live fence. FNV-1a is a non-cryptographic identity
        // check, not authentication. Old checkpoints are never overwritten.
        bool checkpointSaved(const std::filesystem::path& save) noexcept
        {
            if (!mTouched) return !blocked();
            try
            {
                if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(save))) return false;
                std::ifstream native(save, std::ios::binary);
                if (!native) return false;
                std::uint64_t hash = 14695981039346656037ull, size = 0;
                char buffer[8192];
                while (native)
                {
                    native.read(buffer, sizeof(buffer));
                    const auto n = native.gcount();
                    for (std::streamsize i = 0; i < n; ++i)
                    {
                        hash ^= static_cast<unsigned char>(buffer[i]);
                        hash *= 1099511628211ull;
                    }
                    size += static_cast<std::uint64_t>(n);
                }
                if (!native.eof() || native.bad() || !size) return false;
                if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(mPath))
                    || std::filesystem::file_size(mPath) > maxJournalBytes) return false;
                const auto journal = readEvidence(mPath, maxJournalBytes);
                if (!journal || journal->empty()) return false;
                std::ostringstream header;
                header.imbue(std::locale::classic());
                header << "MT-CHECKPOINT1 " << size << ' ' << hash << '\n';
                const auto evidence = header.str() + *journal;
                for (unsigned i = 0; i < 1024; ++i)
                {
                    auto archive = save;
                    archive += ".mt-checkpoint." + std::to_string(i);
                    std::error_code archiveError;
                    const auto status = std::filesystem::symlink_status(archive, archiveError);
                    const bool missing = status.type() == std::filesystem::file_type::not_found
                        || (archiveError == std::errc::no_such_file_or_directory
                            && status.type() == std::filesystem::file_type::none);
                    if (!missing)
                    {
                        if (archiveError || !std::filesystem::status_known(status)) return false;
                        continue;
                    }
                    std::ofstream out(archive, std::ios::binary | std::ios::trunc);
                    if (!out) return false;
                    out.write(evidence.data(), static_cast<std::streamsize>(evidence.size()));
                    out.flush(); out.close();
                    if (!out || readEvidence(archive, maxJournalBytes + 128) != evidence
                        || readEvidence(mPath, maxJournalBytes) != journal) return false;
                    return checkpointSaved();
                }
            }
            catch (...) { return false; }
            return false;
        }

        // Legacy filesystem-test helper. Runtime uses the path-taking overload.
        bool checkpointSaved() noexcept
        {
            if (!mTouched) return !blocked();
            std::error_code ec;
            if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(mPath, ec)) || ec) return false;
            std::filesystem::remove(mPath, ec);
            if (ec || blocked()) return false;
            mTouched = false;
            return true;
        }
    };
}
