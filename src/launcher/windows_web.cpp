// windows_web.cpp - an HTTPS GET with WinHTTP, its handles closed on every path.
#include "launcher/windows_web.h"
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>
#include <windows.h>
#include <winhttp.h>
#include "common/utf8.h"
#include "launcher/web_address.h"

namespace dtvr::launcher {
namespace {

struct Closer {
    void operator()(void *handle) const {
        WinHttpCloseHandle(handle);
    }
};

using Handle = std::unique_ptr<void, Closer>;

constexpr const wchar_t *kAgent = L"dirt-town-augmented-launcher";  // no more than that: no version, no user
constexpr int kTextPatienceMs = 5000;                               // the notice can wait for the next start
constexpr std::size_t kMostText = std::size_t{1} << 20U;            // bytes; GitHub's answer is a few kilobytes
constexpr DWORD kPieceBytes = DWORD{64} << 10U;                     // read at once
constexpr int kMostRedirects = 5;                                   // GitHub's downloads take one, two after a rename

DWORD statusOf(void *request) {
    DWORD status = 0;
    DWORD size = sizeof status;
    return WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                               WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX) != FALSE
               ? status
               : 0;
}

bool isRedirect(DWORD status) {
    return status == HTTP_STATUS_MOVED || status == HTTP_STATUS_REDIRECT || status == HTTP_STATUS_REDIRECT_METHOD ||
           status == HTTP_STATUS_REDIRECT_KEEP_VERB || status == HTTP_STATUS_PERMANENT_REDIRECT;
}

// Where the answer redirects to; nothing when it does not say, or not to GitHub.
std::optional<WebAddress> redirection(void *request) {
    DWORD bytes = 0;
    WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER, &bytes,
                        WINHTTP_NO_HEADER_INDEX);
    std::wstring location(bytes / sizeof(wchar_t), L'\0');
    if (location.empty() || WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                                location.data(), &bytes, WINHTTP_NO_HEADER_INDEX) == FALSE) {
        return std::nullopt;
    }
    location.resize(bytes / sizeof(wchar_t));
    std::string url;
    for (const wchar_t letter : location) {
        if (letter > L'~') {  // no address has such; the rest is checked with the address
            return std::nullopt;
        }
        url += static_cast<char>(letter);
    }
    return gitHubAddress(url);
}

bool readBody(void *request, const std::function<bool(std::span<const char>)> &take) {
    std::vector<char> piece(kPieceBytes);
    while (true) {
        DWORD read = 0;
        if (WinHttpReadData(request, piece.data(), kPieceBytes, &read) == FALSE) {
            return false;  // the connection was lost, or too slow
        }
        if (read == 0) {
            return true;
        }
        if (!take(std::span(piece).first(read))) {
            return false;
        }
    }
}

// The answer's headers received; nothing when it could not be had.
Handle ask(void *connection, const std::string &path) {
    Handle request(WinHttpOpenRequest(connection, L"GET", pathFromUtf8(path).c_str(), nullptr, WINHTTP_NO_REFERER,
                                      WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;  // followed here, each address checked first
    if (!request || WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof never) == FALSE ||
        WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ==
            FALSE ||
        WinHttpReceiveResponse(request.get(), nullptr) == FALSE) {
        return nullptr;
    }
    return request;
}

}  // namespace

bool httpsGet(std::string_view url, int patienceMs, const std::function<bool(std::span<const char>)> &take) {
    const Handle session(
        WinHttpOpen(kAgent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session || WinHttpSetTimeouts(session.get(), patienceMs, patienceMs, patienceMs, patienceMs) == FALSE) {
        return false;
    }
    std::optional<WebAddress> address = gitHubAddress(url);
    for (int i = 0; address && i <= kMostRedirects; i++) {
        const Handle connection(
            WinHttpConnect(session.get(), pathFromUtf8(address->host).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
        const Handle request = connection ? ask(connection.get(), address->path) : nullptr;
        if (!request) {
            return false;
        }
        const DWORD status = statusOf(request.get());
        if (status == HTTP_STATUS_OK) {
            return readBody(request.get(), take);
        }
        address = isRedirect(status) ? redirection(request.get()) : std::nullopt;
    }
    return false;
}

std::optional<std::string> httpsText(std::string_view url) {
    std::string body;
    const bool whole = httpsGet(url, kTextPatienceMs, [&body](std::span<const char> piece) {
        if (body.size() + piece.size() > kMostText) {
            return false;
        }
        body.append(piece.data(), piece.size());
        return true;
    });
    return whole ? std::optional(std::move(body)) : std::nullopt;
}

}  // namespace dtvr::launcher
