// key_values.cpp - the parser of Valve's KeyValues text format: a tokeniser and a recursive reader of blocks.
#include "launcher/key_values.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace dtvr::launcher {
namespace {

constexpr int kMaxDepth = 32;  // Steam's files nest 3 or 4 blocks; a limit keeps a damaged file from overflowing

enum class TokenKind : std::uint8_t {
    Text,
    Open,
    Close,
    End,
    Damaged
};

struct Token {
    TokenKind kind = TokenKind::End;
    std::string text;
};

char lowered(char letter) {
    return (letter >= 'A' && letter <= 'Z') ? static_cast<char>(letter - 'A' + 'a') : letter;
}

bool isSpace(char letter) {
    return letter == ' ' || letter == '\t' || letter == '\r' || letter == '\n';
}

char unescaped(char letter) {
    switch (letter) {
        case 'n':
            return '\n';
        case 't':
            return '\t';
        default:
            return letter;  // \\ and \" stand for themselves
    }
}

class Reader {
  public:
    explicit Reader(std::string_view text) : text_(text) {}

    Token next() {
        skipSpaceAndComments();
        if (position_ >= text_.size()) {
            return {TokenKind::End, {}};
        }
        const char first = text_[position_];
        if (first == '{' || first == '}') {
            position_++;
            return {first == '{' ? TokenKind::Open : TokenKind::Close, {}};
        }
        return first == '"' ? quoted() : bare();
    }

  private:
    void skipSpaceAndComments() {
        while (position_ < text_.size()) {
            if (isSpace(text_[position_])) {
                position_++;
            } else if (text_.substr(position_, 2) == "//") {
                position_ = std::min(text_.find('\n', position_), text_.size());
            } else {
                return;
            }
        }
    }

    Token quoted() {
        Token token{TokenKind::Text, {}};
        for (position_++; position_ < text_.size(); position_++) {
            const char letter = text_[position_];
            if (letter == '"') {
                position_++;
                return token;
            }
            const bool escape = letter == '\\' && position_ + 1 < text_.size();
            token.text += escape ? unescaped(text_[++position_]) : letter;
        }
        return {TokenKind::Damaged, {}};  // no closing quote
    }

    Token bare() {
        const std::size_t start = position_;
        while (position_ < text_.size() && !isSpace(text_[position_]) && text_[position_] != '{' &&
               text_[position_] != '}' && text_[position_] != '"') {
            position_++;
        }
        return {TokenKind::Text, std::string(text_.substr(start, position_ - start))};
    }

    std::string_view text_;
    std::size_t position_ = 0;
};

// The entries up to the end of the block (or of the text, at depth 0); nothing when the text is damaged.
std::optional<std::vector<KeyValue>> readBlock(Reader &reader, int depth) {
    std::vector<KeyValue> entries;
    for (;;) {
        Token key = reader.next();
        if (key.kind == (depth == 0 ? TokenKind::End : TokenKind::Close)) {
            return entries;
        }
        if (key.kind != TokenKind::Text) {
            return std::nullopt;
        }
        Token value = reader.next();
        if (value.kind == TokenKind::Text) {
            entries.push_back({std::move(key.text), std::move(value.text), {}});
            continue;
        }
        if (value.kind != TokenKind::Open || depth >= kMaxDepth) {
            return std::nullopt;
        }
        std::optional<std::vector<KeyValue>> children = readBlock(reader, depth + 1);
        if (!children) {
            return std::nullopt;
        }
        entries.push_back({std::move(key.text), {}, std::move(*children)});
    }
}

}  // namespace

std::vector<KeyValue> parseKeyValues(std::string_view text) {
    Reader reader(text);
    return readBlock(reader, 0).value_or(std::vector<KeyValue>{});
}

const KeyValue *findKey(const std::vector<KeyValue> &entries, std::string_view key) {
    const auto sameKey = [key](const KeyValue &entry) {
        return std::ranges::equal(entry.key, key, {}, lowered, lowered);
    };
    const auto found = std::ranges::find_if(entries, sameKey);
    return found == entries.end() ? nullptr : &*found;
}

}  // namespace dtvr::launcher
