#include <components/openmw-mp/StartupTransferRecovery.hpp>
#include <chrono>
#include <iostream>
#include <source_location>

namespace fs = std::filesystem;
void check(bool value, const std::source_location at = std::source_location::current())
{
    if (!value) throw std::runtime_error("Startup recovery save regression failed at line "
        + std::to_string(at.line()));
}
template<class Fn> void refused(Fn fn, const std::source_location at = std::source_location::current())
{
    bool failed = false;
    try { fn(); } catch (const std::runtime_error&) { failed = true; }
    check(failed, at);
}
void write(const fs::path& path, const char* data)
{
    std::ofstream out(path, std::ios::binary);
    out << data;
    out.close();
    check(static_cast<bool>(out));
}
int main()
try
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
    check(fs::equivalent(mwmp::resolveStartupRecoverySave(root, base, fp), base));
    write(other, "unrelated");
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, fp, other); });
    fs::copy_file(base, backup);
    fs::remove(base);
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, std::nullopt); });
    refused([&]{ mwmp::resolveStartupRecoverySave(root, base, fp, other); });
    check(!fs::exists(base));
    check(fs::equivalent(mwmp::resolveStartupRecoverySave(root, base, fp), base));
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
    // A manually deleted character must be diagnosed, not silently unblocked.
    const auto journal = dir / "mt-uncheckpointed-transfers.log";
    write(journal, "unresolved transaction");
    const mwmp::ClientSaveFence originalFence(journal);
    const auto journalFingerprint = mwmp::recoverySaveFingerprint(journal);
    check(journalFingerprint.has_value() && originalFence.blocked());
    bool missingCharacter = false;
    try { mwmp::resolveStartupRecoverySave(root, root/"deleted"/"Quicksave.omwsave", fp); }
    catch (const mwmp::MissingStartupRecoverySave&) { missingCharacter = true; }
    check(missingCharacter && originalFence.blocked()
        && mwmp::recoverySaveFingerprint(journal) == journalFingerprint);
    bool missingSave = false;
    try { mwmp::resolveStartupRecoverySave(root, base, std::nullopt); }
    catch (const mwmp::MissingStartupRecoverySave&) { missingSave = true; }
    check(missingSave && originalFence.blocked());
    const auto freshRoot = dir / "fresh";
    fs::create_directories(freshRoot/"saves");
    const mwmp::ClientSaveFence freshFence(freshRoot/"mt-uncheckpointed-transfers.log");
    check(!freshFence.blocked() && originalFence.blocked()
        && mwmp::recoverySaveFingerprint(journal) == journalFingerprint);
    // Symlink privileges differ between platforms; exercise where supported.
    write(other, "original");
    const auto linked = character / "Linked.omwsave";
    std::error_code linkError;
    fs::create_symlink(other, linked, linkError);
    if (!linkError)
    {
        check(!mwmp::recoverySaveFingerprint(linked));
        check(!mwmp::readStartupTransferRecovery(linked));
        refused([&]{ mwmp::resolveStartupRecoverySave(root, linked, mwmp::recoverySaveFingerprint(other)); });
        check(fs::is_symlink(fs::symlink_status(linked)));
    }
    std::cout << "MT_STARTUP_RECOVERY_SAVE_OK\n";
    return 0;
}
catch (const std::exception& e)
{
    std::cerr << "MT_STARTUP_RECOVERY_SAVE_FAILED: " << e.what() << '\n';
    return 1;
}
