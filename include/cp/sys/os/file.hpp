#pragma once
/// @file
/// @brief Files, pipes and terminals, read and written through their OS handle.
#include <cstddef>
#include <cstdint>
#include <span>
#include <system_error>

#include "cp/sys/os/error.hpp"
#include "cp/util/result.hpp"
#ifndef _WIN32
#  include <cerrno>
#  include <cstdio>

#  include <sys/stat.h>
#  include <sys/types.h>
#  include <unistd.h>
#else
#  include <algorithm>

#  include <io.h>

#  include "cp/sys/os/windows.hpp"
#endif

namespace cp::sys::os {

/// @brief The kind of a file. Windows reports only File, Directory, Pipe and CharDevice; a socket is a Pipe there.
enum class FileType : std::uint8_t {
    File,        ///< A regular file.
    Directory,   ///< A directory.
    Pipe,        ///< A pipe or a FIFO.
    CharDevice,  ///< A character device, such as a terminal.
    Socket,      ///< A socket.
    Other,       ///< Anything else, such as a block device.
};

/// @brief What File::metadata() reports.
struct Metadata {
    FileType type;      ///< The kind of file.
    std::uint64_t len;  ///< The size in bytes; meaningful only for a File.
};

/// @brief An open file, pipe or terminal, borrowed from a file descriptor: it never closes it.
///
/// Move-only: reading consumes the input, so two copies would take bytes from each other.
class File {
public:
#ifndef _WIN32
    using NativeHandle = int;
#else
    using NativeHandle = HANDLE;
#endif

    /// @brief The file open as `fd`, such as 0 for standard input.
    static auto from_fd(int fd) noexcept -> File {
#ifndef _WIN32
        return File(fd);
#else
        return File(reinterpret_cast<HANDLE>(::_get_osfhandle(fd)));  // NOLINT(performance-no-int-to-ptr)
#endif
    }

    File(File&&) noexcept                    = default;
    auto operator=(File&&) noexcept -> File& = default;
    File(File const&)                        = delete;
    auto operator=(File const&) -> File&     = delete;
    ~File()                                  = default;

    /// @brief Its kind and size.
    [[nodiscard]] auto metadata() const noexcept -> util::Result<Metadata, std::error_code> {
#ifndef _WIN32
        struct stat status {};
        if (::fstat(m_handle, &status) != 0) {
            return util::Err(last_error());
        }
        FileType type = FileType::Other;
        if (S_ISREG(status.st_mode)) {
            type = FileType::File;
        } else if (S_ISDIR(status.st_mode)) {
            type = FileType::Directory;
        } else if (S_ISFIFO(status.st_mode)) {
            type = FileType::Pipe;
        } else if (S_ISCHR(status.st_mode)) {
            type = FileType::CharDevice;
        } else if (S_ISSOCK(status.st_mode)) {
            type = FileType::Socket;
        }
        return Metadata { .type = type, .len = static_cast<std::uint64_t>(status.st_size) };
#else
        DWORD const kind = ::GetFileType(m_handle);
        if (kind == FILE_TYPE_UNKNOWN && ::GetLastError() != NO_ERROR) {
            return util::Err(last_error());
        }
        if (kind == FILE_TYPE_PIPE) {
            return Metadata { .type = FileType::Pipe, .len = 0 };
        }
        if (kind == FILE_TYPE_CHAR) {
            return Metadata { .type = FileType::CharDevice, .len = 0 };
        }
        if (kind != FILE_TYPE_DISK) {
            return Metadata { .type = FileType::Other, .len = 0 };
        }
        BY_HANDLE_FILE_INFORMATION info {};
        if (::GetFileInformationByHandle(m_handle, &info) == 0) {
            return util::Err(last_error());
        }
        FileType const type =
            (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ? FileType::Directory : FileType::File;
        return Metadata { .type = type, .len = std::uint64_t { info.nFileSizeHigh } << 32U | info.nFileSizeLow };
#endif
    }

    /// @brief The byte offset the next read starts at. Fails for pipes and terminals.
    [[nodiscard]] auto position() const noexcept -> util::Result<std::uint64_t, std::error_code> {
#ifndef _WIN32
        off_t const offset = ::lseek(m_handle, 0, SEEK_CUR);
        if (offset < 0) {
            return util::Err(last_error());
        }
        return static_cast<std::uint64_t>(offset);
#else
        LARGE_INTEGER offset {};
        // NOLINTNEXTLINE(readability-trailing-comma): false positive on an empty temporary of a nested aggregate
        if (::SetFilePointerEx(m_handle, LARGE_INTEGER {}, &offset, FILE_CURRENT) == 0) {
            return util::Err(last_error());
        }
        return static_cast<std::uint64_t>(offset.QuadPart);
#endif
    }

    /// @brief Copies the bytes that have arrived into `buffer`, waiting only if none have, and returns how many;
    /// 0 when the input has ended.
    // NOLINTNEXTLINE(readability-make-member-function-const): reading consumes the input
    auto read(std::span<char> buffer) noexcept -> util::Result<std::size_t, std::error_code> {
#ifndef _WIN32
        for (;;) {
            ssize_t const count = ::read(m_handle, buffer.data(), buffer.size());
            if (count >= 0) {
                return static_cast<std::size_t>(count);
            }
            if (errno != EINTR) {
                return util::Err(last_error());
            }
        }
#else
        DWORD count      = 0;
        auto const limit = static_cast<DWORD>(std::min<std::size_t>(buffer.size(), MAXDWORD));
        if (::ReadFile(m_handle, buffer.data(), limit, &count, nullptr) == 0) {
            if (::GetLastError() == ERROR_BROKEN_PIPE) {  // the writer has closed the pipe
                return std::size_t { 0 };
            }
            return util::Err(last_error());
        }
        return std::size_t { count };
#endif
    }

    /// @brief Writes the start of `bytes`, waiting only if none can be written yet, and returns how many were
    /// written; it can be fewer than `bytes.size()`.
    // NOLINTNEXTLINE(readability-make-member-function-const): writing changes the file
    auto write(std::span<char const> bytes) noexcept -> util::Result<std::size_t, std::error_code> {
#ifndef _WIN32
        for (;;) {
            ssize_t const count = ::write(m_handle, bytes.data(), bytes.size());
            if (count >= 0) {
                return static_cast<std::size_t>(count);
            }
            if (errno != EINTR) {
                return util::Err(last_error());
            }
        }
#else
        DWORD count      = 0;
        auto const limit = static_cast<DWORD>(std::min<std::size_t>(bytes.size(), MAXDWORD));
        if (::WriteFile(m_handle, bytes.data(), limit, &count, nullptr) == 0) {
            return util::Err(last_error());
        }
        return std::size_t { count };
#endif
    }

    /// @brief The OS handle: a file descriptor on POSIX, a `HANDLE` on Windows.
    [[nodiscard]] auto native_handle() const noexcept -> NativeHandle {
        return m_handle;
    }

private:
    explicit File(NativeHandle handle) noexcept : m_handle(handle) { }

    NativeHandle m_handle;
};

}  // namespace cp::sys::os
