// key_values.h - Valve's KeyValues text format, which Steam keeps its libraries and game manifests in.
// Example: "libraryfolders" { "0" { "path" "C:\\Program Files (x86)\\Steam" } }
#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace dtvr::launcher {

// One entry: a key with a value, or a key with a block of child entries.
struct KeyValue {
    std::string key;
    std::string value;
    std::vector<KeyValue> children;
};

// The top-level entries; empty when the text is damaged (an unclosed block or quote, a key without a value).
std::vector<KeyValue> parseKeyValues(std::string_view text);

// The first entry with this key, ignoring case as Steam does; nullptr when there is none.
const KeyValue *findKey(const std::vector<KeyValue> &entries, std::string_view key);

}  // namespace dtvr::launcher
