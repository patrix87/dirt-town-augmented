// windows_web.cpp - an HTTPS GET with WinHTTP, its handles closed on every path.
#include "launcher/windows_web.h"
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <windows.h>
#include <winhttp.h>
#include "common/utf8.h"

namespace dtvr::launcher {
namespace {

struct Closer {
    void operator()(void *handle) const {
        WinHttpCloseHandle(handle);
    }
};

using Handle = std::unique_ptr<void, Closer>;

constexpr const wchar_t *kAgent = L"dirt-town-augmented-launcher";  // no more than that: no version, no user
constexpr int kTimeoutMs = 5000;                           // for each step; the notice can wait for the next start
constexpr std::size_t kMostBytes = std::size_t{1} << 20U;  // GitHub's answer is a few kilobytes

std::optional<std::string> readBody(void *request) {
    std::string body;
    for (DWORD available = 0; WinHttpQueryDataAvailable(request, &available) != FALSE && available > 0;) {
        const std::size_t had = body.size();
        if (had + available > kMostBytes) {
            return std::nullopt;
        }
        body.resize(had + available);
        DWORD read = 0;
        if (WinHttpReadData(request, body.data() + had, available, &read) == FALSE) {
            return std::nullopt;
        }
        body.resize(had + read);
    }
    return body;
}

}  // namespace

std::optional<std::string> httpsGet(std::string_view host, std::string_view path) {
    const Handle session(
        WinHttpOpen(kAgent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session || WinHttpSetTimeouts(session.get(), kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs) == FALSE) {
        return std::nullopt;
    }
    const Handle connection(WinHttpConnect(session.get(), pathFromUtf8(host).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0));
    const Handle request(connection
                             ? WinHttpOpenRequest(connection.get(), L"GET", pathFromUtf8(path).c_str(), nullptr,
                                                  WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)
                             : nullptr);
    if (!request ||
        WinHttpSendRequest(request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ==
            FALSE ||
        WinHttpReceiveResponse(request.get(), nullptr) == FALSE) {
        return std::nullopt;
    }
    DWORD status = 0;
    DWORD size = sizeof status;
    constexpr DWORD kOk = 200;
    if (WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX) == FALSE ||
        status != kOk) {
        return std::nullopt;
    }
    return readBody(request.get());
}

}  // namespace dtvr::launcher
