#pragma once
/// @file
/// @brief The end of a file mapped into memory, followed by a '\0'.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <system_error>
#include <utility>

#include "cp/sys/os/error.hpp"
#include "cp/sys/os/file.hpp"
#include "cp/util/result.hpp"
#ifndef _WIN32
#  include <sys/mman.h>
#  include <sys/types.h>
#  include <unistd.h>
#else
#  include "cp/sys/os/windows.hpp"
#endif

namespace cp::sys::os {

/// @brief A file's bytes from an offset to its end, mapped into memory read-only and followed by a '\0'.
///
/// Parsers can stop at the '\0' instead of comparing every position with the end of the input, which is measurably
/// faster.
class MMap {
public:
    /// @brief True if files can be mapped: always on POSIX, from Windows 10 1803 on Windows.
    static auto supported() noexcept -> bool {
#ifndef _WIN32
        return true;
#else
        Placeholders const functions = m_placeholders();
        return functions.virtual_alloc2 != nullptr && functions.map_view_of_file3 != nullptr;
#endif
    }

    /// @brief Maps `file` from byte `offset` to its end. Fails with `std::errc::invalid_argument` if nothing is left
    /// from `offset`. A file that reports size 0, such as those in /proc, has nothing to map: read it instead.
    static auto map(File const& file, std::uint64_t offset) noexcept -> util::Result<MMap, std::error_code> {
        auto const metadata = file.metadata();
        if (metadata.is_err()) {
            return util::Err(metadata.unwrap_err());
        }
        std::uint64_t const end = metadata->len;
        if (offset >= end) {
            return util::Err(std::make_error_code(std::errc::invalid_argument));
        }

        std::uint64_t const page       = m_page_size();
        std::uint64_t const view_start = offset - (offset % page);
        auto const view_size           = static_cast<std::size_t>((end - view_start + page - 1) / page * page);
        auto view                      = m_map(file.native_handle(), view_start, view_size);
        if (view.is_err()) {
            return util::Err(view.unwrap_err());
        }
        std::unique_ptr<char, Unmapper> pages(view.unwrap(), Unmapper { view_size });
        std::string_view const contents(pages.get() + (offset - view_start), static_cast<std::size_t>(end - offset));
        return MMap(std::move(pages), contents);
    }

    /// @brief The mapped bytes; the byte after their end is '\0'.
    [[nodiscard]] auto contents() const noexcept -> std::string_view {
        return m_contents;
    }

private:
    // Releases the file's pages and the page of zeros after them.
    struct Unmapper {
        std::size_t view_size;

        void operator()(char* view) const noexcept {
#ifndef _WIN32
            ::munmap(view, view_size + m_page_size());
#else
            ::UnmapViewOfFile(view);
            ::VirtualFree(view + view_size, 0, MEM_RELEASE);
#endif
        }
    };

    MMap(std::unique_ptr<char, Unmapper> view, std::string_view contents) noexcept
        : m_view(std::move(view))
        , m_contents(contents) { }

    static auto m_page_size() noexcept -> std::size_t {
#ifndef _WIN32
        return static_cast<std::size_t>(::sysconf(_SC_PAGESIZE));
#else
        SYSTEM_INFO info {};
        ::GetSystemInfo(&info);
        return info.dwPageSize;
#endif
    }

#ifdef _WIN32
    // Only placeholders (Windows 10 1803) let a file view and a page of zeros sit side by side. MinGW's import
    // libraries lack their two functions, so they are looked up.
    using VirtualAlloc2Function  = void*(WINAPI*)(HANDLE, void*, SIZE_T, ULONG, ULONG, void*, ULONG);
    using MapViewOfFile3Function = void*(WINAPI*)(HANDLE, HANDLE, void*, ULONG64, SIZE_T, ULONG, ULONG, void*, ULONG);

    struct Placeholders {
        VirtualAlloc2Function virtual_alloc2;
        MapViewOfFile3Function map_view_of_file3;
    };

    static auto m_placeholders() noexcept -> Placeholders {
        HMODULE const kernel = ::GetModuleHandleW(L"kernelbase.dll");
        // Through `void (*)()`: GCC's -Wcast-function-type rejects a direct cast from FARPROC.
        return {
            .virtual_alloc2 = reinterpret_cast<VirtualAlloc2Function>(
                reinterpret_cast<void (*)()>(::GetProcAddress(kernel, "VirtualAlloc2"))),
            .map_view_of_file3 = reinterpret_cast<MapViewOfFile3Function>(
                reinterpret_cast<void (*)()>(::GetProcAddress(kernel, "MapViewOfFile3"))),
        };
    }
#endif

    // Maps `size` bytes of `file` from `offset`, both page multiples, followed by a page of zeros.
#ifndef _WIN32
    static auto m_map(File::NativeHandle file, std::uint64_t offset, std::size_t size) noexcept
        -> util::Result<char*, std::error_code> {
        std::size_t const page = m_page_size();
        // Mapping the file over reserved zero pages leaves zeros after its last page.
        void* const reserved = ::mmap(nullptr, size + page, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (reserved == MAP_FAILED) {
            return util::Err(last_error());
        }
        if (::mmap(reserved, size, PROT_READ, MAP_PRIVATE | MAP_FIXED, file, static_cast<off_t>(offset))
            == MAP_FAILED) {
            std::error_code const error = last_error();
            ::munmap(reserved, size + page);
            return util::Err(error);
        }
        return static_cast<char*>(reserved);
    }
#else
    static auto m_map(File::NativeHandle file, std::uint64_t offset, std::size_t size) noexcept
        -> util::Result<char*, std::error_code> {
        std::size_t const page       = m_page_size();
        Placeholders const functions = m_placeholders();
        if (functions.virtual_alloc2 == nullptr || functions.map_view_of_file3 == nullptr) {
            return util::Err(std::make_error_code(std::errc::function_not_supported));
        }

        auto* const reserved = static_cast<char*>(functions.virtual_alloc2(
            nullptr, nullptr, size + page, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, nullptr, 0));
        if (reserved == nullptr) {
            return util::Err(last_error());
        }
        if (::VirtualFree(reserved, size, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER) == 0) {  // one for each part
            std::error_code const error = last_error();
            ::VirtualFree(reserved, 0, MEM_RELEASE);
            return util::Err(error);
        }

        // NOLINTNEXTLINE(misc-misplaced-const): the handle is constant; what it refers to is the OS's
        HANDLE const mapping = ::CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (mapping == nullptr) {
            std::error_code const error = last_error();
            ::VirtualFree(reserved, 0, MEM_RELEASE);
            ::VirtualFree(reserved + size, 0, MEM_RELEASE);
            return util::Err(error);
        }
        void* const view            = functions.map_view_of_file3(mapping,
                                                                  ::GetCurrentProcess(),
                                                                  reserved,
                                                                  offset,
                                                                  0 /* size */,
                                                                  MEM_REPLACE_PLACEHOLDER,
                                                                  PAGE_READONLY,
                                                                  nullptr,
                                                                  0);
        std::error_code const error = last_error();
        ::CloseHandle(mapping);  // the view keeps the mapping alive
        if (view == nullptr) {
            ::VirtualFree(reserved, 0, MEM_RELEASE);
            ::VirtualFree(reserved + size, 0, MEM_RELEASE);
            return util::Err(error);
        }

        void* const zeros = functions.virtual_alloc2(nullptr,
                                                     reserved + size,
                                                     page,
                                                     MEM_RESERVE | MEM_COMMIT | MEM_REPLACE_PLACEHOLDER,
                                                     PAGE_READONLY,
                                                     nullptr,
                                                     0);
        if (zeros == nullptr) {
            std::error_code const zeros_error = last_error();
            Unmapper { size }(reserved);
            return util::Err(zeros_error);
        }
        return reserved;
    }
#endif

    std::unique_ptr<char, Unmapper> m_view;  // the file's pages; a page of zeros follows
    std::string_view m_contents;
};

}  // namespace cp::sys::os
