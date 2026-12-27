// update_file.cpp - an update's file on the disk: written, hashed with Windows' own SHA-256 (BCrypt), and run.
#include "launcher/update_file.h"
#include <array>
#include <format>
#include <optional>
#include <string_view>
#include <system_error>
#include <vector>
#include <windows.h>
#include <bcrypt.h>
#include "common/utf8.h"

namespace dtvr::launcher {
namespace {

constexpr std::wstring_view kFolderStart = L"dirt-town-augmented-update-";

struct HashCloser {
    void operator()(void *hash) const {
        BCryptDestroyHash(hash);
    }
};

std::string hexadecimal(std::span<const UCHAR> bytes) {
    std::string text;
    for (const UCHAR byte : bytes) {
        text += std::format("{:02x}", byte);
    }
    return text;
}

// 32 hexadecimal digits by chance; nothing when Windows has none.
std::optional<std::string> randomDigits() {
    std::array<UCHAR, 16> bytes{};
    return BCRYPT_SUCCESS(BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()),
                                          BCRYPT_USE_SYSTEM_PREFERRED_RNG))
               ? std::optional(hexadecimal(bytes))
               : std::nullopt;
}

// What the open file is, read from its start.
std::optional<ExpectedFile> contentOf(HANDLE file) {
    constexpr DWORD kPieceBytes = DWORD{1} << 20U;
    constexpr std::size_t kSha256Bytes = 32;
    BCRYPT_HASH_HANDLE created = nullptr;
    if (!BCRYPT_SUCCESS(BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &created, nullptr, 0, nullptr, 0, 0))) {
        return std::nullopt;
    }
    const std::unique_ptr<void, HashCloser> hash(created);
    std::vector<UCHAR> piece(kPieceBytes);
    ExpectedFile content;
    while (true) {
        DWORD read = 0;
        if (ReadFile(file, piece.data(), kPieceBytes, &read, nullptr) == FALSE) {
            return std::nullopt;
        }
        if (read == 0) {
            break;
        }
        if (!BCRYPT_SUCCESS(BCryptHashData(hash.get(), piece.data(), read, 0))) {
            return std::nullopt;
        }
        content.size += read;
    }
    std::array<UCHAR, kSha256Bytes> digest{};
    if (!BCRYPT_SUCCESS(BCryptFinishHash(hash.get(), digest.data(), static_cast<ULONG>(digest.size()), 0))) {
        return std::nullopt;
    }
    content.sha256 = hexadecimal(digest);
    return content;
}

// Windows' own folder of programs, which nobody but an administrator can write to.
std::filesystem::path systemFolder() {
    std::array<wchar_t, MAX_PATH> folder{};
    const UINT length = GetSystemDirectoryW(folder.data(), static_cast<UINT>(folder.size()));
    return length > 0 && length < folder.size() ? std::filesystem::path(folder.data()) : std::filesystem::path();
}

}  // namespace

void UpdateFile::Closer::operator()(void *handle) const {
    CloseHandle(handle);
}

UpdateFile::~UpdateFile() {
    file_.reset();
    if (!running_ && !folder_.empty()) {
        std::error_code ignored;  // what stays goes at a later start (removeOldUpdates)
        std::filesystem::remove(path_, ignored);
        std::filesystem::remove(folder_, ignored);
    }
}

bool UpdateFile::create(const std::string &name) {
    std::error_code error;
    const std::filesystem::path temporary = std::filesystem::temp_directory_path(error);
    const std::optional<std::string> digits = randomDigits();
    if (error || !digits) {
        return false;
    }
    const std::filesystem::path folder = temporary / (std::wstring(kFolderStart) + pathFromUtf8(*digits).wstring());
    if (CreateDirectoryW(folder.c_str(), nullptr) == FALSE) {  // not one that is there already
        return false;
    }
    folder_ = folder;
    path_ = folder / pathFromUtf8(name);
    void *const file =
        CreateFileW(path_.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    file_.reset(file);
    return true;
}

bool UpdateFile::write(std::span<const char> bytes) {
    DWORD written = 0;
    return file_ && !checked_ &&
           WriteFile(file_.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) != FALSE &&
           written == bytes.size();
}

bool UpdateFile::check(const ExpectedFile &expected) {
    file_.reset();
    // Others may read it, as running it does, and not write, rename or delete it.
    void *const file = CreateFileW(path_.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    file_.reset(file);
    const std::optional<ExpectedFile> content = contentOf(file);
    checked_ = content && content->size == expected.size && content->sha256 == expected.sha256;
    return checked_;
}

bool UpdateFile::run() {
    if (!checked_) {
        return false;
    }
    STARTUPINFOW startup{};
    startup.cb = sizeof startup;
    PROCESS_INFORMATION started{};
    std::wstring commandLine = L"\"" + path_.wstring() + L"\" /SILENT /NOCANCEL /NORESTART /STARTLAUNCHER";
    const std::filesystem::path folder = systemFolder();  // not the launcher's, which would hold it open
    if (CreateProcessW(path_.c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr,
                       folder.empty() ? nullptr : folder.c_str(), &startup, &started) == FALSE) {
        return false;
    }
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    running_ = true;
    return true;
}

void removeOldUpdates() {
    std::error_code error;
    const std::filesystem::path temporary = std::filesystem::temp_directory_path(error);
    std::filesystem::directory_iterator entry(temporary, error);
    while (!error && entry != std::filesystem::directory_iterator()) {
        if (entry->path().filename().wstring().starts_with(kFolderStart)) {
            std::error_code ignored;
            std::filesystem::remove_all(entry->path(), ignored);
        }
        entry.increment(error);
    }
}

}  // namespace dtvr::launcher
