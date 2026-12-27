// json.cpp - reading JSON: every byte checked, as it comes from the network.
#include "launcher/json.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <utility>

namespace dtvr::launcher {
namespace {

constexpr int kDeepest = 32;  // values in values: GitHub's answer has 4; a limit, as each takes some of the stack

constexpr unsigned kFirstHighSurrogate = 0xD800;
constexpr unsigned kFirstLowSurrogate = 0xDC00;
constexpr unsigned kAfterSurrogates = 0xE000;
constexpr unsigned kReplacement = 0xFFFD;  // the sign for a character that is none

bool isDigit(char letter) {
    return letter >= '0' && letter <= '9';
}

void appendUtf8(unsigned code, std::string &text) {
    constexpr unsigned kBitsInNext = 6;     // of the character in each byte after its first
    constexpr unsigned kNext = 0x80;        // the mark of such a byte
    constexpr unsigned kMostInTwo = 0x7FF;  // the last character two bytes can hold, and three
    constexpr unsigned kMostInThree = 0xFFFF;
    constexpr std::array<unsigned, 4> kFirst{0, 0xC0, 0xE0, 0xF0};  // the first byte's mark, by how many follow it
    std::size_t following = 0;
    if (code >= kNext) {
        following = code <= kMostInTwo ? 1 : (code <= kMostInThree ? 2 : 3);
    }
    unsigned mark = kFirst.at(following);
    for (std::size_t i = following + 1; i > 0; i--) {
        const unsigned rest = code >> (kBitsInNext * static_cast<unsigned>(i - 1));
        text += static_cast<char>(static_cast<unsigned char>(mark | (mark == kNext ? rest & (kNext / 2 - 1) : rest)));
        mark = kNext;
    }
}

class Reader {
  public:
    explicit Reader(std::string_view text) : text_(text) {}

    std::optional<Json> whole() {
        Json result;
        if (!value(result, 0)) {
            return std::nullopt;
        }
        skipBlanks();
        return at_ == text_.size() ? std::optional(std::move(result)) : std::nullopt;
    }

  private:
    void skipBlanks() {
        at_ = std::min(text_.find_first_not_of(" \t\r\n", at_), text_.size());
    }

    // Passes over the word if it is next.
    bool take(std::string_view word) {
        if (!text_.substr(at_).starts_with(word)) {
            return false;
        }
        at_ += word.size();
        return true;
    }

    bool takeAfterBlanks(char sign) {
        skipBlanks();
        return take({&sign, 1});
    }

    bool value(Json &result, int depth) {
        skipBlanks();
        if (at_ == text_.size() || depth > kDeepest) {
            return false;
        }
        switch (text_.at(at_)) {
            case '{':
                return object(result, depth);
            case '[':
                return array(result, depth);
            case '"':
                result.kind = Json::Kind::string;
                return string(result.text);
            case 't':
                return word("true", Json::Kind::boolean, result);
            case 'f':
                return word("false", Json::Kind::boolean, result);
            case 'n':
                return word("null", Json::Kind::null, result);
            default:
                return number(result);
        }
    }

    bool word(std::string_view expected, Json::Kind kind, Json &result) {
        result.kind = kind;
        result.text = expected;
        return take(expected);
    }

    bool object(Json &result, int depth) {
        result.kind = Json::Kind::object;
        at_++;  // the brace
        if (takeAfterBlanks('}')) {
            return true;
        }
        do {
            skipBlanks();
            if (!string(result.names.emplace_back()) || !takeAfterBlanks(':') ||
                !value(result.items.emplace_back(), depth + 1)) {
                return false;
            }
        } while (takeAfterBlanks(','));
        return takeAfterBlanks('}');
    }

    bool array(Json &result, int depth) {
        result.kind = Json::Kind::array;
        at_++;  // the bracket
        if (takeAfterBlanks(']')) {
            return true;
        }
        do {
            if (!value(result.items.emplace_back(), depth + 1)) {
                return false;
            }
        } while (takeAfterBlanks(','));
        return takeAfterBlanks(']');
    }

    std::size_t digits() {
        const std::size_t from = at_;
        while (at_ < text_.size() && isDigit(text_.at(at_))) {
            at_++;
        }
        return at_ - from;
    }

    bool number(Json &result) {
        const std::size_t from = at_;
        static_cast<void>(take("-"));
        if (!take("0") && digits() == 0) {  // no other digit after a leading zero
            return false;
        }
        if (take(".") && digits() == 0) {
            return false;
        }
        if (take("e") || take("E")) {
            static_cast<void>(take("+") || take("-"));
            if (digits() == 0) {
                return false;
            }
        }
        result.kind = Json::Kind::number;
        result.text = text_.substr(from, at_ - from);
        return true;
    }

    bool string(std::string &result) {
        if (!take("\"")) {
            return false;
        }
        constexpr unsigned char kFirstPrintable = 0x20;  // JSON has the others as escapes only
        while (at_ < text_.size()) {
            const char letter = text_.at(at_++);
            if (letter == '"') {
                return true;
            }
            if (static_cast<unsigned char>(letter) < kFirstPrintable) {
                return false;
            }
            if (letter != '\\') {
                result += letter;
            } else if (!escape(result)) {
                return false;
            }
        }
        return false;
    }

    bool escape(std::string &result) {
        if (at_ == text_.size()) {
            return false;
        }
        constexpr std::string_view kSigns = "\"\\/bfnrt";
        constexpr std::string_view kMeanings = "\"\\/\b\f\n\r\t";
        const char sign = text_.at(at_++);
        if (sign == 'u') {
            return unicode(result);
        }
        const std::size_t place = kSigns.find(sign);
        if (place == std::string_view::npos) {
            return false;
        }
        result += kMeanings.at(place);
        return true;
    }

    // Four hexadecimal digits.
    std::optional<unsigned> codeUnit() {
        constexpr std::size_t kDigits = 4;
        constexpr int kHexadecimal = 16;
        const std::string_view written = text_.substr(at_, kDigits);
        unsigned code = 0;
        const char *const begin = written.data();
        const char *const end = begin + written.size();
        const auto [after, error] = std::from_chars(begin, end, code, kHexadecimal);
        if (written.size() != kDigits || error != std::errc() || after != end) {
            return std::nullopt;
        }
        at_ += kDigits;
        return code;
    }

    // After \u: a character, or the first half of one beyond 16 bits, with the other half in an escape of its own.
    bool unicode(std::string &result) {
        const std::optional<unsigned> first = codeUnit();
        if (!first) {
            return false;
        }
        if (*first < kFirstHighSurrogate || *first >= kAfterSurrogates) {
            appendUtf8(*first, result);
            return true;
        }
        const std::size_t after = at_;
        if (*first < kFirstLowSurrogate && take("\\u")) {
            const std::optional<unsigned> second = codeUnit();
            if (second && *second >= kFirstLowSurrogate && *second < kAfterSurrogates) {
                constexpr unsigned kBeyond16Bits = 0x10000;
                constexpr unsigned kInEachHalf = 0x400;  // 10 bits
                appendUtf8(kBeyond16Bits + (*first - kFirstHighSurrogate) * kInEachHalf +
                               (*second - kFirstLowSurrogate),
                           result);
                return true;
            }
            at_ = after;  // read as what it is
        }
        appendUtf8(kReplacement, result);  // half a character
        return true;
    }

    std::string_view text_;
    std::size_t at_ = 0;
};

}  // namespace

const Json *Json::member(std::string_view name) const {
    const auto found = std::ranges::find(names, name);
    return found == names.end() ? nullptr : &items.at(static_cast<std::size_t>(found - names.begin()));
}

const std::string *Json::stringMember(std::string_view name) const {
    const Json *const value = member(name);
    return value != nullptr && value->kind == Kind::string ? &value->text : nullptr;
}

std::optional<std::uint64_t> Json::wholeMember(std::string_view name) const {
    const Json *const value = member(name);
    if (value == nullptr || value->kind != Kind::number) {
        return std::nullopt;
    }
    std::uint64_t whole = 0;
    const char *const end = value->text.data() + value->text.size();
    const auto [after, error] = std::from_chars(value->text.data(), end, whole);
    return error == std::errc() && after == end ? std::optional(whole) : std::nullopt;
}

std::optional<Json> parseJson(std::string_view text) {
    return Reader(text).whole();
}

}  // namespace dtvr::launcher
