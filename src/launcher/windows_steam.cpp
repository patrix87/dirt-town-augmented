// windows_steam.cpp - Steam's registry keys and starting the game's process.
#include "launcher/windows_steam.h"
#include <format>
#include <utility>
#include <windows.h>
#include "common/utf8.h"

namespace dtvr::launcher {
namespace {

constexpr const wchar_t *kSteamKey = L"Software\\Valve\\Steam";

struct ProcessHandles {
    PROCESS_INFORMATION info{};

    ProcessHandles() = default;
    ProcessHandles(const ProcessHandles &) = delete;
    ProcessHandles &operator=(const ProcessHandles &) = delete;

    ~ProcessHandles() {
        if (info.hThread != nullptr) {
            CloseHandle(info.hThread);
        }
        if (info.hProcess != nullptr) {
            CloseHandle(info.hProcess);
        }
    }
};

}  // namespace

std::optional<std::filesystem::path> steamFolder() {
    std::wstring folder(MAX_PATH, L'\0');
    DWORD bytes = static_cast<DWORD>(folder.size() * sizeof(wchar_t));
    const LSTATUS result =
        RegGetValueW(HKEY_CURRENT_USER, kSteamKey, L"SteamPath", RRF_RT_REG_SZ, nullptr, folder.data(), &bytes);
    if (result != ERROR_SUCCESS) {
        return std::nullopt;
    }
    return std::filesystem::path(folder.c_str()).make_preferred();  // Steam writes it with forward slashes
}

bool steamRunning() {
    DWORD process = 0;
    DWORD bytes = sizeof process;
    const std::wstring key = std::wstring(kSteamKey) + L"\\ActiveProcess";  // Steam clears the pid when it exits
    const LSTATUS result =
        RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"pid", RRF_RT_REG_DWORD, nullptr, &process, &bytes);
    return result == ERROR_SUCCESS && process != 0;
}

GameProcess::GameProcess(GameProcess &&other) noexcept : handle_(std::exchange(other.handle_, nullptr)) {}

GameProcess &GameProcess::operator=(GameProcess &&other) noexcept {
    if (this != &other) {
        if (handle_ != nullptr) {
            CloseHandle(handle_);
        }
        handle_ = std::exchange(other.handle_, nullptr);
    }
    return *this;
}

GameProcess::~GameProcess() {
    if (handle_ != nullptr) {
        CloseHandle(handle_);
    }
}

bool GameProcess::running() const {
    return handle_ != nullptr && WaitForSingleObject(handle_, 0) == WAIT_TIMEOUT;
}

std::string startGame(const GameStart &start, std::optional<GameProcess> &process) {
    for (const auto &[name, value] : start.environment) {  // the game inherits the launcher's environment
        if (SetEnvironmentVariableW(pathFromUtf8(name).c_str(), pathFromUtf8(value).c_str()) == 0) {
            return std::format("could not set {} (Windows error {})", name, GetLastError());
        }
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    ProcessHandles started;
    std::wstring commandLine = L"\"" + start.executable.wstring() + L"\"";
    if (CreateProcessW(start.executable.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr,
                       start.workingFolder.c_str(), &startup, &started.info) == 0) {
        return std::format("could not start {} (Windows error {})", utf8(start.executable), GetLastError());
    }
    process.emplace(std::exchange(started.info.hProcess, nullptr));  // the thread's handle is closed, this one kept
    return {};
}

}  // namespace dtvr::launcher
