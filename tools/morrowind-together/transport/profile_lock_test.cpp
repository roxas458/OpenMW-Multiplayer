#include <components/openmw-mp/ClientProfileLock.hpp>
#include <chrono>
#include <iostream>

int main()
{
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() /
        ("mt-client-lock-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root)) return 1;
    struct Cleanup { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{root};
    {
        mwmp::ClientProfileLock first(root / "one");
        mwmp::ClientProfileLock second(root / "two");
        bool refused = false;
        try { mwmp::ClientProfileLock duplicate(root / "one"); }
        catch (const std::runtime_error&) { refused = true; }
        if (!refused) return 2;
    }
    if (!fs::exists(root / "one" / "mt-client-profile.lock")) return 3;
    mwmp::ClientProfileLock reopened(root / "one");
    std::cout << "MT_CLIENT_PROFILE_LOCK_OK\n";
}
