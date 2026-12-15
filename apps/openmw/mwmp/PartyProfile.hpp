#pragma once
#include <components/openmw-mp/CoopParty.hpp>
#include <array>
#include <random>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace mwmp
{
    // Preserve the UUID v4 wire/file format without requiring Boost.UUID.
    // MSVC random_device uses the OS-backed CRT random source. Fail closed
    // when the standard library reports no nondeterministic entropy.
    inline std::string generatePartyProfileKey()
    {
        std::random_device source;
        if (source.entropy() <= 0.0) throw std::runtime_error("Party identity entropy unavailable");
        std::uniform_int_distribution<unsigned> byte(0, 255);
        std::array<unsigned char, 16> bytes{};
        for (auto& value : bytes) value = static_cast<unsigned char>(byte(source));
        bytes[6] = static_cast<unsigned char>((bytes[6] & 0x0f) | 0x40);
        bytes[8] = static_cast<unsigned char>((bytes[8] & 0x3f) | 0x80);
        constexpr char hex[] = "0123456789abcdef";
        std::string key;
        key.reserve(36);
        for (std::size_t i = 0; i < bytes.size(); ++i)
        {
            if (i == 4 || i == 6 || i == 8 || i == 10) key.push_back('-');
            key.push_back(hex[bytes[i] >> 4]);
            key.push_back(hex[bytes[i] & 0x0f]);
        }
        if (!validPartyKey(key)) throw std::runtime_error("Invalid generated party identity");
        return key;
    }

    // One credential per local multiplayer profile and exact server endpoint.
    // Never log, share, or put this file in a public release.
    inline std::string loadPartyProfileKey(const std::filesystem::path& dir, const std::string& address, unsigned short port)
    {
        namespace fs = std::filesystem;
        if (address.empty() || address.size() > 255 || address.find_first_of("\r\n") != std::string::npos || !port)
            throw std::runtime_error("Invalid party endpoint");
        fs::create_directories(dir);
        const auto file = dir / "mt-party-identity.txt";
        const auto temp = dir / "mt-party-identity.tmp";
        std::map<std::pair<std::string, unsigned>, std::string> keys;
        if (fs::exists(file))
        {
            if (!fs::is_regular_file(file) || fs::file_size(file) > 65536) throw std::runtime_error("Invalid identity file");
            std::ifstream input(file);
            if (!input) throw std::runtime_error("Identity file unreadable");
            while (input >> std::ws && input.peek() != std::char_traits<char>::eof())
            {
                std::string host, key; unsigned number{};
                if (!(input >> std::quoted(host) >> number >> key) || host.empty() || host.size() > 255
                    || !number || number > 65535 || !validPartyKey(key) || keys.size() >= 128
                    || !keys.emplace(std::make_pair(host, number), key).second)
                    throw std::runtime_error("Invalid party identity record");
            }
            if (input.bad()) throw std::runtime_error("Identity file unreadable");
        }
        const auto endpoint = std::make_pair(address, static_cast<unsigned>(port));
        if (const auto it = keys.find(endpoint); it != keys.end()) return it->second;
        if (keys.size() >= 128 || fs::exists(temp)) throw std::runtime_error("Identity storage requires review");
        const auto key = generatePartyProfileKey();
        keys.emplace(endpoint, key);
        {
            std::ofstream output(temp, std::ios::trunc);
            if (!output) throw std::runtime_error("Identity write failed");
#ifndef _WIN32
            fs::permissions(temp, fs::perms::owner_read | fs::perms::owner_write, fs::perm_options::replace);
#endif
            for (const auto& [server, secret] : keys)
                output << std::quoted(server.first) << ' ' << server.second << ' ' << secret << '\n';
            output.flush(); output.close();
            if (!output) throw std::runtime_error("Identity flush failed");
        }
        fs::rename(temp, file);
        return key;
    }
}
