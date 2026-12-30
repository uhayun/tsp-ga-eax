// Prevent windows.h from defining min/max macros that conflict with std::min/std::max
#define NOMINMAX

#include "tsp_ga_eax/frontend_launcher.hpp"

#include "tsp_ga_eax/config_loader.hpp"

#include <whereami++.hpp>

#include <cstdlib>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#ifdef __APPLE__
// Required to recall TARGET_OS_OSX (is macOS)
#include <TargetConditionals.h>
#endif

namespace tsp::frontend {

void launch(const unsigned short PORT_NUM) {
    using std::filesystem::path;

    path love2d_path;
    path bin_dir = path(whereami::executable_path()).parent_path(); // Program folder
    path lua_dir = bin_dir / "src/frontend";                        // Lua folder

    const std::string &proxy_url = get_config().proxy_url;

    auto love2d_path_exists = [&] {
        if (!std::filesystem::exists(love2d_path)) {
            throw std::runtime_error(std::format("Failed to launch LÖVE2D frontend: {} not found",
                                                 love2d_path.string()));
        }
    };

// Launch LÖVE2D for Windows using Win32 API
#ifdef _WIN32
    love2d_path = bin_dir / "love.exe";
    love2d_path_exists();

    std::wstring cmd =
        std::format(L"\"{}\" \"{}\" {} \"{}\"", love2d_path.wstring(), lua_dir.wstring(),
                    std::to_wstring(PORT_NUM), std::wstring(proxy_url.begin(), proxy_url.end()));

    // `CreateProcessW()1`'s configuration
    STARTUPINFOW si = {
        .cb = sizeof(si), // Default configuration for window - LÖVE2D configures its own window
    };
    PROCESS_INFORMATION pi;      // Empty container to receive LÖVE2D process info from Windows
    ZeroMemory(&pi, sizeof(pi)); // Remove garbage data from RAM to prevent bugs & crashes

    if (!CreateProcessW(nullptr,    // Omitted app name
                        cmd.data(), // Launch command <LÖVE2D path, Lua directory, args>
                        nullptr,    // Main container cannot be inherited by child processes
                        nullptr,    // Execution engine cannot be inherited by child processes
                        FALSE,      // Starts fresh - no inherited handles
                        0,          // Opens as a normal desktop window with no special flags
                        nullptr,    // Uses same environment variables as this process (C++ backend)
                        nullptr,    // Uses same working directory as this process (C++ backend)
                        &si,        // Startup configuration for LÖVE2D process
                        &pi         // Receives LÖVE2D process info from Windows
                        )) {
        throw std::runtime_error(
            std::format("Failed to launch LÖVE2D frontend: {}", GetLastError()));
    }

    // Clean up handles - prevent memory leaks
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

// Launch LÖVE2D window for macOS & Linux based OSs
#elif TARGET_OS_OSX || defined(__linux__)
    love2d_path = bin_dir / "love";
    love2d_path_exists();

    pid_t pid = fork();

    // Failed to launch LÖVE2D frontend - couldn't create a new child process
    if (pid < 0) {
        throw std::runtime_error(
            "Failed to launch LÖVE2D frontend: couldn't create a new child process");
    }

    // LÖVE2D is the child process - C++ backend can compute more tours
    // (while LÖVE2D draws the previous tour)
    if (pid != 0) {
        return;
    }

    // Create LÖVE2D child process which runs simultaneously with the C++ backend
    execl(love2d_path.c_str(), // Program path to launch (LÖVE2D)
          love2d_path.c_str(), // argv[0]: program name (LÖVE2D)
          lua_dir.c_str(),     // argv[1]: Lua directory folder
          std::to_string(PORT_NUM)
              .c_str(),      // argv[2]: port number - gets loaded in "arg" in love.load(arg)
          proxy_url.c_str(), // argv[3]: proxy URL - gets loaded in "arg" in love.load(arg)
          static_cast<char *>(nullptr)); // Terminate argument list

    // Terminate child process if execl() fails to launch LÖVE2D
    _exit(EXIT_FAILURE);

// Unsupported OS: not Windows, macOS, nor Linux based
#else
    throw std::runtime_error(
        "Failed to launch LÖVE2D frontend: unsupported OS (not Windows, macOS, nor Linux based)");
#endif
}

} // namespace tsp::frontend
