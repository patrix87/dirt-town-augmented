// release_notes.cpp - Markdown to plain lines: the marks GitHub's release notes use, not the whole language.
#include "launcher/release_notes.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <optional>
#include <utility>

namespace dtvr::launcher {
namespace {

constexpr std::size_t kLongestNotes =
    20000;  // bytes: some ten times a long release's, all laid out in each drawn frame
constexpr std::string_view kBlank = " \t";

bool isWord(char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') ||
           static_cast<unsigned char>(letter) >= 0x80;  // part of a letter beyond ASCII
}

bool isBlank(char letter) {
    return kBlank.find(letter) != std::string_view::npos;
}

std::string_view trimmed(std::string_view text) {
    const std::size_t begin = text.find_first_not_of(kBlank);
    return begin == std::string_view::npos ? std::string_view()
                                           : text.substr(begin, text.find_last_not_of(kBlank) - begin + 1);
}

// A piece of a line's text that becomes other words: how much of it there was, and what is shown for it.
struct Piece {
    std::size_t length = 0;
    std::string words;
};

std::string plainText(std::string_view text, int depth);

// [words](address), or ![words](address): the words.
std::optional<Piece> link(std::string_view text, int depth) {
    constexpr int kDeepest = 3;  // a picture in a link, and one more
    const std::size_t open = text.starts_with("![") ? 2 : 1;
    if (depth > kDeepest || !(open == 2 || text.starts_with('['))) {
        return std::nullopt;
    }
    // The bracket that closes it, past those opened in between.
    int opened = 1;
    std::size_t close = open;
    for (; close < text.size() && opened > 0; close++) {
        opened += text.at(close) == '[' ? 1 : 0;
        opened -= text.at(close) == ']' ? 1 : 0;
    }
    if (opened > 0 || close == text.size() || text.at(close) != '(') {
        return std::nullopt;
    }
    const std::size_t end = text.find(')', close);
    if (end == std::string_view::npos) {
        return std::nullopt;
    }
    return Piece{.length = end + 1, .words = plainText(text.substr(open, close - 1 - open), depth + 1)};
}

// <https://address>: the address. <tag>, </tag>: nothing.
std::optional<Piece> angle(std::string_view text) {
    const std::size_t close = text.find('>');
    if (text.size() < 3 || close == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view inside = text.substr(1, close - 1);
    if (inside.starts_with("https://") || inside.starts_with("http://")) {
        return Piece{.length = close + 1, .words = std::string(inside)};
    }
    const char first = text.at(1);
    const bool tag = first == '/' || (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z');
    return tag ? std::optional(Piece{.length = close + 1, .words = {}}) : std::nullopt;
}

// &amp; and the few others that are written in notes.
std::optional<Piece> entity(std::string_view text) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kEntities{
        {{"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"}, {"&quot;", "\""}, {"&#39;", "'"}, {"&nbsp;", " "}}};
    for (const auto &[written, meant] : kEntities) {
        if (text.starts_with(written)) {
            return Piece{.length = written.size(), .words = std::string(meant)};
        }
    }
    return std::nullopt;
}

// `code`: as it is between the marks, of which there may be several.
std::optional<Piece> code(std::string_view text) {
    const std::size_t marks = std::min(text.find_first_not_of('`'), text.size());
    const std::size_t close = text.find(text.substr(0, marks), marks);
    if (close == std::string_view::npos) {
        return std::nullopt;
    }
    return Piece{.length = close + marks, .words = std::string(trimmed(text.substr(marks, close - marks)))};
}

// Stars, underscores and tildes that mark bold, italic or crossed out words: those that touch a word on one side only,
// and two tildes, not one. before: what is just before them in the line, a blank at its start.
std::optional<Piece> emphasis(std::string_view text, char before) {
    const char mark = text.front();
    const std::size_t length = std::min(text.find_first_not_of(mark), text.size());
    const char after = length < text.size() ? text.at(length) : ' ';
    const bool alone = isBlank(before) && isBlank(after);
    const bool inWord = mark == '_' && isWord(before) && isWord(after);
    if (alone || inWord || length > 3 || (mark == '~' && length != 2)) {
        return Piece{.length = length, .words = std::string(length, mark)};
    }
    return Piece{.length = length, .words = {}};
}

// What the text starts with, when that is a mark.
std::optional<Piece> markAt(std::string_view text, char before, int depth) {
    constexpr std::string_view kEscaped = "\\`*_{}[]()#+-.!|~<>";
    switch (text.front()) {
        case '\\':
            if (text.size() > 1 && kEscaped.find(text.at(1)) != std::string_view::npos) {
                return Piece{.length = 2, .words = std::string(1, text.at(1))};
            }
            return std::nullopt;
        case '!':
        case '[':
            return link(text, depth);
        case '<':
            return angle(text);
        case '&':
            return entity(text);
        case '`':
            return code(text);
        case '*':
        case '_':
        case '~':
            return emphasis(text, before);
        default:
            return std::nullopt;
    }
}

// A line's text without its marks. depth: in how many links it is.
std::string plainText(std::string_view text, int depth) {
    std::string plain;
    char before = ' ';
    for (std::size_t i = 0; i < text.size();) {
        const std::optional<Piece> piece = markAt(text.substr(i), before, depth);
        if (piece) {
            plain += piece->words;
            i += piece->length;
        } else {
            plain += text.at(i);
            i++;
        }
        before = text.at(i - 1);
    }
    return plain;
}

// A bullet's mark: "- ", "* " or "+ ".
bool isBullet(std::string_view line) {
    constexpr std::string_view kMarks = "-*+";
    return line.size() > 1 && kMarks.find(line.front()) != std::string_view::npos && isBlank(line.at(1));
}

// A line drawn across the page: three or more of -, * or _ and nothing else.
bool isRule(std::string_view line) {
    return line.size() >= 3 && (line.front() == '-' || line.front() == '*' || line.front() == '_') &&
           line.find_first_not_of(line.front()) == std::string_view::npos;
}

NoteLine plainLine(std::string_view line) {
    constexpr std::size_t kIndent = 2;  // letters before a bullet under another
    constexpr int kDeepestBullet = 3;
    constexpr std::size_t kMostHashes = 6;
    const std::size_t indent = std::min(line.find_first_not_of(kBlank), line.size());
    std::string_view rest = trimmed(line);
    while (rest.starts_with('>')) {  // a quote
        rest = trimmed(rest.substr(1));
    }
    if (rest.empty() || isRule(rest)) {
        return {.kind = NoteLine::Kind::gap, .depth = 0, .text = {}};
    }
    const std::size_t hashes = std::min(rest.find_first_not_of('#'), rest.size());
    if (hashes > 0 && hashes <= kMostHashes && hashes < rest.size() && isBlank(rest.at(hashes))) {
        return {.kind = NoteLine::Kind::heading, .depth = 0, .text = plainText(trimmed(rest.substr(hashes)), 0)};
    }
    if (isBullet(rest)) {
        return {.kind = NoteLine::Kind::bullet,
                .depth = std::min(static_cast<int>(indent / kIndent), kDeepestBullet),
                .text = plainText(trimmed(rest.substr(2)), 0)};
    }
    return {.kind = NoteLine::Kind::text, .depth = 0, .text = plainText(rest, 0)};
}

// The notes without comments, which may be over several lines, and without control characters but the ends of lines and
// tabs; not longer than the limit, cut between two characters.
std::string readable(std::string_view markdown) {
    constexpr std::string_view kOpen = "<!--";
    constexpr std::string_view kClose = "-->";
    constexpr unsigned kFirstPrintable = 0x20;
    constexpr unsigned kDelete = 0x7F;
    std::string text;
    while (!markdown.empty()) {
        const std::size_t open = markdown.find(kOpen);
        std::ranges::copy_if(markdown.substr(0, open), std::back_inserter(text), [](char letter) {
            const auto code = static_cast<unsigned char>(letter);
            return (code >= kFirstPrintable && code != kDelete) || letter == '\n' || letter == '\t';
        });
        const std::size_t close = open == std::string_view::npos ? open : markdown.find(kClose, open);
        markdown.remove_prefix(close == std::string_view::npos ? markdown.size() : close + kClose.size());
    }
    if (text.size() > kLongestNotes) {
        const auto inCharacter = [&text](std::size_t place) {  // the bytes after a UTF-8 character's first
            constexpr unsigned char kNext = 0x80;
            constexpr unsigned char kFirst = 0xC0;
            const auto byte = static_cast<unsigned char>(text.at(place));
            return byte >= kNext && byte < kFirst;
        };
        std::size_t cut = kLongestNotes;
        while (cut > 0 && inCharacter(cut)) {
            cut--;
        }
        text.resize(cut);
        text += "...";
    }
    return text;
}

}  // namespace

std::vector<NoteLine> plainNotes(std::string_view markdown) {
    const std::string text = readable(markdown);
    std::vector<NoteLine> lines;
    bool gap = false;  // before the next line that says something
    for (std::string_view rest = text; !rest.empty();) {
        const std::size_t end = rest.find('\n');
        const std::string_view written = rest.substr(0, end);
        rest.remove_prefix(end == std::string_view::npos ? rest.size() : end + 1);
        if (trimmed(written).starts_with("```")) {  // around lines of code, which are shown as the others
            continue;
        }
        NoteLine line = plainLine(written);
        if (line.kind != NoteLine::Kind::gap && trimmed(line.text).empty()) {
            continue;  // only marks, such as a picture without words or a tag alone
        }
        if (line.kind == NoteLine::Kind::gap) {
            gap = !lines.empty();
            continue;
        }
        if (gap) {
            lines.push_back({.kind = NoteLine::Kind::gap, .depth = 0, .text = {}});
            gap = false;
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

}  // namespace dtvr::launcher
