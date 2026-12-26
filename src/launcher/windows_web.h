// windows_web.h - HTTPS requests to GitHub with Windows's own web client (WinHTTP), for the launcher's update notice
// and the download of an update.
#pragma once
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dtvr::launcher {

// GET url, following redirects by itself, each address checked (gitHubAddress in web_address.h): HTTPS on GitHub's own
// hosts only. The body of a 200 answer goes to take piece by piece, which returns false to stop. Whether all of it was
// taken. patienceMs: how long each step may take, the wait for the next piece included. Sends no more than a generic
// program name. Blocks: to call on a thread of its own.
bool httpsGet(std::string_view url, int patienceMs, const std::function<bool(std::span<const char>)> &take);

// The same, the body as text of a megabyte at most, when it comes within a few seconds; nothing otherwise.
std::optional<std::string> httpsText(std::string_view url);

}  // namespace dtvr::launcher
