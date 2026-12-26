// windows_steam.cpp - Steam's registry keys and starting the game's process.
#include "launcher/windows_steam.h"
#include <format>
#include <string>
#include <utility>
#include <vector>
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

// The launcher's own environment with a few variables set, for the game to inherit, until this goes: they are then as
// before. The launcher stays open, and what one start of the game was told must not reach the next one, nor be read by
// the launcher as the PC's own (XR_RUNTIME_JSON).
class EnvironmentForGame {
  public:
    EnvironmentForGame() = default;
    EnvironmentForGame(const EnvironmentForGame &) = delete;
    EnvironmentForGame &operator=(const EnvironmentForGame &) = delete;

    ~EnvironmentForGame() {
        for (const auto &[name, value] : before_) {
            SetEnvironmentVariableW(name.c_str(), value ? value->c_str() : nullptr);
        }
    }

    // Whether it could.
    bool set(const std::wstring &name, const std::wstring &value) {
        before_.emplace_back(name, valueOf(name));
        return SetEnvironmentVariableW(name.c_str(), value.c_str()) != 0;
    }

  private:
    // Nothing when it is not set.
    static std::optional<std::wstring> valueOf(const std::wstring &name) {
        const DWORD size = GetEnvironmentVariableW(name.c_str(), nullptr, 0);  // with its ending zero
        if (size == 0) {
            return std::nullopt;
        }
        std::wstring value(size, L'\0');
        value.resize(GetEnvironmentVariableW(name.c_str(), value.data(), size));
        return value;
    }

    std::vector<std::pair<std::wstring, std::optional<std::wstring>>> before_;
};

}  // namespace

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
    EnvironmentForGame environment;
    for (const auto &[name, value] : start.environment) {
        if (!environment.set(pathFromUtf8(name).wstring(), pathFromUtf8(value).wstring())) {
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
