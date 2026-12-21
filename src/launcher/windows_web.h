// windows_web.h - one HTTPS request with Windows's own web client (WinHTTP), for the launcher's update notice.
#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace dtvr::launcher {

// The body of GET https://host/path, when the answer is 200 within a few seconds; nothing otherwise. Sends no more than
// a generic program name. Blocks: to call on a thread of its own.
std::optional<std::string> httpsGet(std::string_view host, std::string_view path);

}  // namespace dtvr::launcher
