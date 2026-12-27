// release_notes.h - a release's notes, written in GitHub's Markdown, as plain lines to read in the launcher. Pure code.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dtvr::launcher {

struct NoteLine {
    enum class Kind : std::uint8_t {
        text,
        heading,
        bullet,
        gap
    };

    Kind kind = Kind::text;
    int depth = 0;     // of a bullet: 0, or 1 and more for one under another
    std::string text;  // in UTF-8, on one line; empty for a gap

    bool operator==(const NoteLine &) const = default;
};

// The notes without Markdown's marks: headings, bullets, bold and italic, code, links and pictures (their words stay,
// their addresses go), HTML's tags and comments. Gaps only between lines, never two. What is no mark is left as it is,
// such as a star alone or a name_with_underscores. Notes longer than any release's are cut, with "..." at the end.
std::vector<NoteLine> plainNotes(std::string_view markdown);

}  // namespace dtvr::launcher
