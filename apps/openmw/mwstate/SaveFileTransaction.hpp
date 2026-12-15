#pragma once
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <istream>

namespace MWState
{
    inline std::filesystem::path saveSibling(std::filesystem::path path, const char* suffix)
    {
        path += suffix;
        return path;
    }

    // Do not mistake a dangling symlink or an inaccessible path for a free
    // filename. This helper is used before allocating a new save or stage.
    inline bool savePathOccupied(const std::filesystem::path& path)
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        const auto status = fs::symlink_status(path, ec);
        if (status.type() == fs::file_type::not_found
            || (ec == std::errc::no_such_file_or_directory && status.type() == fs::file_type::none)) return false;
        if (ec || !fs::status_known(status)) throw std::runtime_error("Cannot inspect save path");
        return true;
    }

    // A deleted slot may still have backups, interrupted stages or checkpoint
    // evidence. Never give a new character slot the same basename.
    inline bool saveArtifactsExist(const std::filesystem::path& path)
    {
        namespace fs = std::filesystem;
        if (savePathOccupied(path)) return true;
        if (!fs::is_directory(path.parent_path())) return false;
        auto prefix = path.filename();
        prefix += ".";
        for (const auto& entry : fs::directory_iterator(path.parent_path()))
            if (entry.path().filename().native().starts_with(prefix.native())) return true;
        return false;
    }

    // Never reuse an interrupted stage. Keep it available for explicit recovery.
    inline std::filesystem::path unusedSaveStage(const std::filesystem::path& path)
    {
        for (unsigned i = 0; i < 1024; ++i)
        {
            auto stage = saveSibling(path, ".tmp");
            if (i) stage += "." + std::to_string(i);
            if (!savePathOccupied(stage)) return stage;
        }
        throw std::runtime_error("Too many interrupted save stages");
    }

    // One writer per character directory. Both replacements stay on the same
    // filesystem. Closing and re-reading the stage catches stream/format
    // failures before replacing the existing .omwsave. No delete-first rename.
    template<class Validate>
    void commitSaveFile(const std::filesystem::path& path, std::istream& source, Validate&& validate)
    {
        namespace fs = std::filesystem;
        const bool primaryExists = savePathOccupied(path);
        const auto backup = saveSibling(path, ".bak");
        if ((primaryExists && !fs::is_regular_file(fs::symlink_status(path)))
            || (savePathOccupied(backup) && !fs::is_regular_file(fs::symlink_status(backup))))
            throw std::runtime_error("Save or backup is not a regular file");
        const auto stage = unusedSaveStage(path);
        {
            std::ofstream out(stage, std::ios::binary | std::ios::trunc);
            if (!out) throw std::runtime_error("Cannot open save stage");
            out << source.rdbuf();
            out.flush(); out.close();
            if (!out || source.bad()) throw std::runtime_error("Cannot write save stage");
        }
        validate(stage);
        if (primaryExists)
        {
            // Do not rotate a corrupt primary over the last good backup.
            validate(path);
            const auto backupStage = unusedSaveStage(backup);
            fs::copy_file(path, backupStage);
            validate(backupStage);
            fs::rename(backupStage, backup);
        }
        fs::rename(stage, path);
    }
}
