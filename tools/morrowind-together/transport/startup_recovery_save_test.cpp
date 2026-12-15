#include <components/openmw-mp/StartupTransferRecovery.hpp>
#include <chrono>
#include <iostream>

namespace fs = std::filesystem;
void check(bool value)
{
    if (!value) throw std::runtime_error("Startup recovery save regression failed");
}
template<class Fn> void refused(Fn fn)
{
    bool failed = false;
    try { fn(); } catch (const std::runtime_error&) { failed = true; }
    check(failed);
}
void write(const fs::path& path, const char* data)
{
    std::ofstream out(path, std::ios::binary);
    out << data;
    out.close();
    check(static_cast<bool>(out));
}
int main()
{
    const auto temp = fs::temp_directory_path();
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = temp / ("mt-recovery-save-" + std::to_string(stamp));
    check(fs::create_directory(dir));
    struct Cleanup { fs::path path; ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); } } cleanup{dir};
    const auto root = dir / "saves";
    const auto character = root / "Player2";
    fs::create_directories(character);
    const auto base = character / "Quicksave.omwsave";
    auto backup = base; backup += ".bak";
    const auto other = character / "Other.omwsave";
    write(base, "exact original native bytes");
    const auto fp = mwmp::recoverySaveFingerprint(base);
    check(fp.has_value());
    check(mwmp::resolveStartupRecoverySave(root, base, fp) == fs::canonical(base));
    write(other, "unrelated");
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, fp, other); });
    fs::copy_file(base, backup);
    fs::remove(base);
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, std::nullopt); });
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, fp, other); });
    check(!fs::exists(base));
    check(mwmp::resolveStartupRecoverySave(root, base, fp) == fs::canonical(base));
    check(mwmp::recoverySaveFingerprint(base) == fp && mwmp::recoverySaveFingerprint(backup) == fp);
    write(base, "newer save");
    const auto newer = mwmp::recoverySaveFingerprint(base);
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, fp); });
    check(mwmp::recoverySaveFingerprint(base) == newer);
    fs::remove(base);
    write(backup, "wrong backup");
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, fp); });
    check(!fs::exists(base));
    fs::remove(backup);
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, fp); });
    refused([&]{ mwmp::resolveStartupRecoverySave(root, dir/"outside.omwsave", fp); });
    refused([&]{ mwmp::resolveStartupRecoverySave(root, root/"missing"/"Quicksave.omwsave", fp); });
    std::cout << "MT_STARTUP_RECOVERY_SAVE_OK\n";
}
