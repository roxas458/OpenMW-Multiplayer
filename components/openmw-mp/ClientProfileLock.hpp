#pragma once
#include <filesystem>
#include <stdexcept>
#ifdef _WIN32
#include <components/misc/windows.hpp>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace mwmp
{
    // OS-owned exclusive lock: a crash releases the handle, not the marker.
    // Keep the marker on disk; deleting it would defeat POSIX inode locking.
    class ClientProfileLock
    {
#ifdef _WIN32
        HANDLE mHandle = INVALID_HANDLE_VALUE;
#else
        int mFd = -1;
#endif
    public:
        explicit ClientProfileLock(const std::filesystem::path& directory)
        {
            std::filesystem::create_directories(directory);
            const auto path = directory / "mt-client-profile.lock";
#ifdef _WIN32
            mHandle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (mHandle == INVALID_HANDLE_VALUE)
                throw std::runtime_error("[MT] Client save profile is in use or inaccessible. Close other clients or select another profile.");
            BY_HANDLE_FILE_INFORMATION info{};
            if (!GetFileInformationByHandle(mHandle, &info)
                || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
            {
                CloseHandle(mHandle);
                mHandle = INVALID_HANDLE_VALUE;
                throw std::runtime_error("[MT] Invalid profile lock file");
            }
#else
            mFd = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
            struct stat info{};
            if (mFd < 0 || ::fstat(mFd, &info) != 0 || !S_ISREG(info.st_mode)
                || ::flock(mFd, LOCK_EX | LOCK_NB) != 0)
            {
                if (mFd >= 0) ::close(mFd);
                mFd = -1;
                throw std::runtime_error("[MT] Client save profile is in use or inaccessible. Close other clients or select another profile.");
            }
#endif
        }
        ClientProfileLock(const ClientProfileLock&) = delete;
        ClientProfileLock& operator=(const ClientProfileLock&) = delete;
        ~ClientProfileLock()
        {
#ifdef _WIN32
            if (mHandle != INVALID_HANDLE_VALUE) CloseHandle(mHandle);
#else
            if (mFd >= 0) ::close(mFd);
#endif
        }
    };
}
