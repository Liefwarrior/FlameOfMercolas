// A test's own scratch path under the temp dir.
//
// ctest runs the whole granadad-tests binary AND every "suite: <file>" slice
// of it at once (-j), so the same TEST_CASE runs in two processes side by
// side -- and the Docker gate, another worktree's run, or WSL next to Windows
// can share the same temp dir too. A fixed name there is a race: one run's
// remove_all eats the other's saves ("the browser" saw 1 slot of 3 under
// -j6). The process id goes on the end, so no two runs ever share a path.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace granadad::testing {

[[nodiscard]] inline std::filesystem::path scratchPath(std::string_view name) {
#ifdef _WIN32
    const long pid = static_cast<long>(_getpid());
#else
    const long pid = static_cast<long>(getpid());
#endif
    std::string leaf(name);
    const std::size_t dot = leaf.rfind('.');
    const std::string tag = "-" + std::to_string(pid);
    // Keep a file's extension last ("x.csv" -> "x-123.csv").
    if (dot != std::string::npos && dot > 0) {
        leaf.insert(dot, tag);
    } else {
        leaf += tag;
    }
    return std::filesystem::temp_directory_path() / leaf;
}

}  // namespace granadad::testing
