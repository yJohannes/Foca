#pragma once

#include <Windows.h>

#include <cstddef>
#include <filesystem>


/*
 * Saves a minidump when the overlay crashes, so the cause can be found later. The dump stays
 * on this PC, in its own folder next to the logs. Nothing is sent anywhere.
 *
 * A minidump has the threads, their stacks and the loaded modules, but not the rest of the
 * memory. Only the newest few are kept.
 */
namespace Foca::Core::CrashDumps
{
    inline constexpr std::size_t max_dumps = 5;

    /// Call once, as early as possible. Covers crashes and C++ exceptions that nothing catches.
    void Install(const std::filesystem::path& folder);

    /// Writes a dump of this program. `exception` may be null. Returns false if it failed.
    bool Write(const std::filesystem::path& file, EXCEPTION_POINTERS* exception, DWORD thread_id);

    /// Deletes the oldest dumps in the folder until at most `keep` are left.
    void RemoveOldest(const std::filesystem::path& folder, std::size_t keep);
}
