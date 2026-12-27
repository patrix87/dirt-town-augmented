// update_test.cpp - the launcher's update, apart from Windows: GitHub's answer, its notes as plain text, the addresses
// it may ask, and whether this copy was installed.
#include "test.h"
#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "launcher/install_place.h"
#include "launcher/json.h"
#include "launcher/release_check.h"
#include "launcher/release_notes.h"
#include "launcher/web_address.h"

using dtvr::launcher::gitHubAddress;
using dtvr::launcher::isInstalledCopy;
using dtvr::launcher::NoteLine;
using dtvr::launcher::parseJson;
using dtvr::launcher::parseLatestRelease;
using dtvr::launcher::plainNotes;

namespace {

constexpr std::string_view kDigits = "705907817d9e036e0f1b5747c4745f21838e60a756dd32effca9fdfb04d71f83";

// GitHub's answer about version 1.2.0 with one file, as its API writes it.
std::string answerWith(const std::string &name, const std::string &size, const std::string &digest) {
    return R"({"html_url": "https://github.com/x", "author": {"login": "x", "id": 1}, "tag_name": "v1.2.0",)"
           R"( "draft": false, "assets": [{"name": "notes.txt", "size": 3, "digest": null}, {"name": ")" +
           name + R"(", "size": )" + size + R"(, "digest": )" + digest + R"(}], "body": "## New\r\n- \"One\""})";
}

std::string goodDigest() {
    return "\"sha256:" + std::string(kDigits) + "\"";
}

bool hasInstaller(const std::string &answer) {
    const auto release = parseLatestRelease(answer);
    return release && release->installer;
}

// The words of the notes' only line.
std::string plain(std::string_view markdown) {
    const std::vector<NoteLine> lines = plainNotes(markdown);
    return lines.size() == 1 ? lines.front().text : "not one line";
}

}  // namespace

TEST(json_values_are_read) {
    const auto json = parseJson(R"( {"a": [1, -2.5e3, true, null, {}], "b": "x\n\"\\\/\u00e9\ud83d\ude00", "c": 12} )");
    CHECK(json.has_value());
    if (!json) {
        return;
    }
    CHECK(json->member("a") != nullptr && json->member("a")->items.size() == 5);
    CHECK(json->stringMember("b") != nullptr && *json->stringMember("b") == "x\n\"\\/\xC3\xA9\xF0\x9F\x98\x80");
    CHECK(json->wholeMember("c") == std::uint64_t{12});
    CHECK(json->stringMember("c") == nullptr && !json->wholeMember("b") && json->member("d") == nullptr);
}

TEST(json_that_is_wrong_is_refused) {
    for (const std::string_view wrong :
         {"", "{", "[1,]", "{\"a\"}", "{\"a\": 1,}", "{a: 1}", "\"open", "\"\\x\"", "\"\\u12\"", "\"\n\"", "01", "1.",
          "-", "tru", "[1] 2", "{\"a\": \"b\"\"c\"}"}) {
        CHECK(!parseJson(wrong));
    }
    constexpr std::size_t kDeep = 100000;
    CHECK(!parseJson(std::string(kDeep, '[')));   // the stack is not used up
    CHECK(parseJson(R"("\ud83d")").has_value());  // half a character: the sign for a wrong one
}

TEST(json_numbers_that_are_not_whole_are_not_taken_for_such) {
    for (const std::string_view number : {"99999999999999999999", "-1", "1.5", "1e3", "\"1\"", "null"}) {
        const auto json = parseJson("{\"a\": " + std::string(number) + "}");
        CHECK(json && !json->wholeMember("a"));
    }
}

TEST(the_installer_is_found_among_a_releases_files) {
    const std::string name = "dirt-town-augmented-setup-v1.2.0.exe";
    const auto release = parseLatestRelease(answerWith(name, "32254401", goodDigest()));
    CHECK(release && release->version == "1.2.0" && release->notes == "## New\r\n- \"One\"");
    CHECK(release && release->installer && release->installer->size == 32254401U);
    CHECK(release && release->installer && release->installer->sha256 == kDigits);
    CHECK(dtvr::launcher::installerUrl("1.2.0") ==
          "https://github.com/patrix87/dirt-town-augmented/releases/download/v1.2.0/" + name);
    CHECK(dtvr::launcher::releasePage("1.2.0") ==
          "https://github.com/patrix87/dirt-town-augmented/releases/tag/v1.2.0");
}

// The release is still told of, for the player to open its page.
TEST(an_installer_that_cannot_be_checked_is_not_offered) {
    const std::string name = "dirt-town-augmented-setup-v1.2.0.exe";
    CHECK(parseLatestRelease(answerWith(name, "100", "null")).has_value());
    CHECK(!hasInstaller(answerWith(name, "100", "null")));
    CHECK(!hasInstaller(answerWith(name, "100", "\"sha256:12\"")));
    CHECK(!hasInstaller(answerWith(name, "100", "\"sha512:" + std::string(kDigits) + "\"")));
    CHECK(!hasInstaller(answerWith(name, "100", "\"sha256:" + std::string(64, 'g') + "\"")));
    CHECK(!hasInstaller(answerWith(name, "0", goodDigest())));
    CHECK(!hasInstaller(answerWith(name, "-5", goodDigest())));
    CHECK(!hasInstaller(answerWith(name, "9000000000", goodDigest())));
    CHECK(!hasInstaller(answerWith("dirt-town-augmented-setup-v1.1.0.exe", "100", goodDigest())));  // another version's
    CHECK(!hasInstaller(answerWith("..\\\\" + name, "100", goodDigest())));
}

TEST(a_tag_is_a_version_and_nothing_else) {
    for (const char *const tag : {"1.2.0", "v1.2.0/../x", "v1.2.0 ", "v1.2", "v1.2.0.exe", "v-1.2.0", "latest", ""}) {
        CHECK(!parseLatestRelease(R"({"tag_name": ")" + std::string(tag) + "\"}"));
    }
    // Written afresh from its numbers.
    const auto release = parseLatestRelease(R"({"tag_name": "v01.2.0"})");
    CHECK(release && release->version == "1.2.0");
    // The notes cannot pass for the answer's own fields.
    CHECK(!parseLatestRelease(R"({"body": "\"tag_name\": \"v9.9.9\"", "author": {"tag_name": "v9.9.9"}})"));
}

TEST(only_githubs_addresses_are_asked) {
    const auto file = gitHubAddress("https://Release-Assets.githubusercontent.com/a/b?c=d%2F&e=f");
    CHECK(file && file->host == "release-assets.githubusercontent.com" && file->path == "/a/b?c=d%2F&e=f");
    CHECK(gitHubAddress(dtvr::launcher::kLatestReleaseUrl).has_value());
    CHECK(gitHubAddress(dtvr::launcher::installerUrl("1.2.0")).has_value());
    for (const char *const wrong :
         {"http://github.com/x", "https://github.com", "https://evil.example/github.com/",
          "https://github.com.evil.example/", "https://evilgithub.com/", "https://evilgithubusercontent.com/",
          "https://github.com@evil.example/", "https://github.com:8443/x", "https://github.com?/x", "/relative",
          "https://github.com/a b", "https://github.com/a\r\nHost: x", "", "file:///c:/x"}) {
        CHECK(!gitHubAddress(wrong));
    }
}

TEST(notes_become_plain_lines) {
    const std::vector<NoteLine> lines = plainNotes("## Dirt Town\r\n\r\n\r\nThe **first** release.\r\n\r\n"
                                                   "- **Menu** (F3)\r\n  * under it\r\n\r\n---\r\n");
    const std::vector<NoteLine> expected{{.kind = NoteLine::Kind::heading, .depth = 0, .text = "Dirt Town"},
                                         {.kind = NoteLine::Kind::gap, .depth = 0, .text = {}},
                                         {.kind = NoteLine::Kind::text, .depth = 0, .text = "The first release."},
                                         {.kind = NoteLine::Kind::gap, .depth = 0, .text = {}},
                                         {.kind = NoteLine::Kind::bullet, .depth = 0, .text = "Menu (F3)"},
                                         {.kind = NoteLine::Kind::bullet, .depth = 1, .text = "under it"}};
    CHECK(lines == expected);
    CHECK(plainNotes("").empty());
    CHECK(plainNotes("\n\n<br>\n![](https://x.example/a.png)\n<!-- a\nb -->\n").empty());
}

TEST(marks_in_notes_are_taken_out) {
    CHECK(plain("open an [issue](https://github.com/x/issues), or [**this**](y)") == "open an issue, or this");
    CHECK(plain("[![badge](a.png)](https://x.example) after") == "badge after");
    CHECK(plain("_a_, __b__, *c*, ***d***, ~~e~~ and `f_g*`") == "a, b, c, d, e and f_g*");
    CHECK(plain("a <b>bold</b> <https://x.example> &amp; &lt;x&gt;") == "a bold https://x.example & <x>");
    CHECK(plain("> a \\*quote\\*") == "a *quote*");
    CHECK(plain("```\ncode\n```") == "code");
}

TEST(what_is_no_mark_in_notes_stays) {
    for (const char *const same : {"5 * 3 < 20 & 4 > 2", "outline_width and a_b_c", "from ~5 to 10 %", "[x] and [y",
                                   "100% {key} %s %n", "#6 is done", "-5 degrees", "a \\ b", "`open"}) {
        CHECK(plain(same) == same);
    }
}

// Whoever writes them, the notes take no more than their place: cut, without control characters, and in no time.
TEST(notes_have_limits) {
    constexpr std::size_t kLongest = 100000;  // bytes, some times more than is shown
    constexpr std::size_t kShown = 21000;
    CHECK(plain("a\x1B[31m\x07 b") == "a[31m b");
    std::string longest;
    while (longest.size() < kLongest) {
        longest += "\xC3\xA9";  // two bytes a letter
    }
    const std::string cut = plain("x" + longest);
    CHECK(cut.size() < kShown && cut.ends_with("\xC3\xA9..."));
    for (const char *const mark : {"[", "![", "<", "`", "*", "[a](", "[[a](b)", "> ", "- "}) {
        std::string many;
        while (many.size() < kLongest) {
            many += mark;
        }
        CHECK(plainNotes(many).size() <= 1);
    }
}

TEST(only_the_installers_own_copy_is_updated) {
    CHECK(isInstalledCopy("C:\\Users\\Pat\\Programs\\Dirt Town Augmented\\",
                          "C:/users/pat/Programs/Dirt Town Augmented"));
    CHECK(isInstalledCopy("C:/a/b", "C:\\a\\x\\..\\b\\"));
    CHECK(!isInstalledCopy("C:\\Programs\\Dirt Town Augmented\\", "D:\\Games\\Dirt Town Augmented\\"));
    CHECK(!isInstalledCopy("C:\\Programs\\Dirt Town", "C:\\Programs\\Dirt Town Augmented"));
    CHECK(!isInstalledCopy("C:\\Programs", "C:\\Programs\\Dirt Town Augmented"));
    CHECK(!isInstalledCopy(std::nullopt, "C:\\Programs"));
    CHECK(!isInstalledCopy("", ""));
}
