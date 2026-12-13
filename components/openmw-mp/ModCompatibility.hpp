#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace mwmp
{
    inline std::string modFileKey(std::string_view name)
    {
        std::string key(name);
        for (auto& ch : key) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        return key;
    }
    inline bool builtinModFile(std::string_view name)
    { return modFileKey(name) == "builtin.omwscripts"; }
    inline bool validModFileName(std::string_view name)
    {
        if (name.empty() || name.size() > 256 || name == "." || name == "..") return false;
        for (unsigned char ch : name)
            if (ch < 32 || ch > 126 || ch == '/' || ch == '\\' || ch == '"') return false;
        return true;
    }
    enum class ModFileKind { Game, Plugin, Lua, Other };
    inline ModFileKind modFileKind(std::string_view name)
    {
        const auto key = modFileKey(name);
        if (key.ends_with(".esm") || key.ends_with(".omwgame")) return ModFileKind::Game;
        if (key.ends_with(".esp") || key.ends_with(".omwaddon")) return ModFileKind::Plugin;
        if (key.ends_with(".omwscripts")) return ModFileKind::Lua;
        return ModFileKind::Other;
    }
    using ModManifest = std::vector<std::pair<std::string, std::vector<std::uint32_t>>>;
    inline bool validModManifest(const ModManifest& entries, bool requireChecksum)
    {
        if (entries.empty() || entries.size() > 1000) return false;
        std::set<std::string> seen;
        for (const auto& [name, hashes] : entries)
            if (!validModFileName(name) || builtinModFile(name)
                || !seen.insert(modFileKey(name)).second || hashes.size() > 50
                || (requireChecksum && hashes.size() != 1)) return false;
        return true;
    }
    enum class ModMismatch { Missing, Extra, Order, Checksum };
    struct ModIssue
    {
        ModMismatch reason;
        std::string name;
        int localIndex = -1, requiredIndex = -1;
    };
    inline std::vector<ModIssue> compareModManifests(const ModManifest& local, const ModManifest& required)
    {
        std::map<std::string, int> localByName, requiredByName;
        for (int i = 0; i < static_cast<int>(local.size()); ++i) localByName.emplace(modFileKey(local[i].first), i);
        for (int i = 0; i < static_cast<int>(required.size()); ++i) requiredByName.emplace(modFileKey(required[i].first), i);
        // Compare order among shared files, not absolute indices shifted by
        // a missing or extra plugin. The strict acceptance rule is unchanged:
        // any missing, extra, reordered or mismatched file is still rejected.
        std::map<std::string, int> localRank, requiredRank;
        int rank = 0;
        for (const auto& [name, hashes] : local)
            if (requiredByName.contains(modFileKey(name))) localRank.emplace(modFileKey(name), rank++);
        rank = 0;
        for (const auto& [name, hashes] : required)
            if (localByName.contains(modFileKey(name))) requiredRank.emplace(modFileKey(name), rank++);
        std::vector<ModIssue> issues;
        for (int i = 0; i < static_cast<int>(required.size()); ++i)
        {
            const auto& [name, hashes] = required[i];
            const auto found = localByName.find(modFileKey(name));
            if (found == localByName.end()) { issues.push_back({ModMismatch::Missing, name, -1, i}); continue; }
            const auto j = found->second;
            if (localRank.at(modFileKey(name)) != requiredRank.at(modFileKey(name)))
                issues.push_back({ModMismatch::Order, name, j, i});
            if (!hashes.empty() && (local[j].second.size() != 1
                || std::find(hashes.begin(), hashes.end(), local[j].second.front()) == hashes.end()))
                issues.push_back({ModMismatch::Checksum, name, j, i});
        }
        for (int i = 0; i < static_cast<int>(local.size()); ++i)
            if (!requiredByName.contains(modFileKey(local[i].first)))
                issues.push_back({ModMismatch::Extra, local[i].first, i, -1});
        return issues;
    }
    inline const char* modMismatchName(ModMismatch reason)
    {
        switch (reason)
        {
            case ModMismatch::Missing: return "MISSING";
            case ModMismatch::Extra: return "EXTRA";
            case ModMismatch::Order: return "ORDER";
            case ModMismatch::Checksum: return "CRC32";
        }
        return "UNKNOWN";
    }
}
