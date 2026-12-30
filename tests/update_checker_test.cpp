// Versions and GitHub's answers (src/tns/update). Never uses the network.

#include "test.hpp"

#include "../src/tns/update/update_checker.hpp"

#include <tns_version.h>

#include <iterator>
#include <string>

using namespace tns::update;

// As CHECK, with what was tested
#define CHECK_NOTE(condition, note)                                                                \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::printf("%s(%d): failed: %s: %s\n", __FILE__, __LINE__, #condition,                \
                        std::string(note).c_str());                                                \
            tns_tests::gFailures++;                                                                \
        }                                                                                          \
    } while (0)

namespace {

const char* const PAGE = "https://github.com/Aelbannan/the-next-story/releases/tag/v0.2.0";

int sign(int value) { return (value > 0) - (value < 0); }

std::string makeMembers(const std::string& tag, const std::string& url) {
    return "\"tag_name\":\"" + tag + "\",\"html_url\":\"" + url + '"';
}

// With inner objects, whose members must not win over the outermost ones
std::string makeRelease(const std::string& tag, const std::string& url) {
    return R"({"author":{"tag_name":"v9.9.9","html_url":"https://github.com/a"},"id":-1.5e+3,)" + makeMembers(tag, url) +
           R"(,"draft":false,"body":"A \"quote\" \\ \u00e9 \ud83d\ude00\n{[","x":null,)"
           R"("assets":[{"html_url":"https://example.com","size":0},[],{},[1,2.5,"a"]]})";
}

void testParsing() {
    const auto version = parseVersion("v1.22.333-rc.1+build.5");
    CHECK(version && version->major == 1 && version->minor == 22 && version->patch == 333 &&
          version->prerelease == "rc.1");
    const auto final = parseVersion("0.1.0");
    CHECK(final && final->prerelease.empty());
    const auto dashes = parseVersion("1.0.0-a-b");
    CHECK(dashes && dashes->prerelease == "a-b");
    for (const char* good : {"1.0.0-0", "1.0.0-rc.0", "1.0.0-01a", "1.0.0-0-1", "1.0.0+01", "1.0.0-1+001.02"}) {
        CHECK_NOTE(parseVersion(good).has_value(), good);
    }
    CHECK(parseVersion(TNS_VERSION_STRING).has_value());

    for (const char* bad : {"", "v", "1", "1.2", "1.2.3.4", "1..3", "1.2.", "a.b.c", "vv1.2.3", "1.2.3-", "1.2.3+",
                            "1.2.3-a..b", "1.2.3-rc 1", "-1.2.3", " 1.2.3", "1.2.3\n", "4294967296.0.0", "latest",
                            "nightly", "1.2.x", "01.2.3", "1.2.03", "1.0.0-01", "1.0.0-00", "1.0.0-rc.01", "1.2.3-\xC3\xA9"}) {
        CHECK_NOTE(!parseVersion(bad), bad);
    }
}

void testOrder() {
    // Each comes before the next
    const char* const ordered[] = {"0.1.0-alpha",  "0.1.0",         "0.1.1",        "v0.2.0",       "0.10.0",
                                   "v1.0.0-1",     "1.0.0-2",       "1.0.0-10",     "1.0.0-alpha",  "1.0.0-alpha.1",
                                   "1.0.0-alpha.beta", "1.0.0-beta.2", "1.0.0-beta.11", "v1.0.0-rc1", "1.0.0",
                                   "1.0.1-rc1",    "1.0.1",         "2.0.0",        "10.0.0",       "999999999.0.0"};
    const int count = static_cast<int>(std::size(ordered));
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < count; j++) {
            const auto a = parseVersion(ordered[i]);
            const auto b = parseVersion(ordered[j]);
            const std::string note = std::string(ordered[i]) + " <=> " + ordered[j];
            CHECK_NOTE(a && b && sign(compareVersions(*a, *b)) == sign(i - j), note);
            CHECK_NOTE(a && b && isNewerVersion(*a, *b) == (i > j), note);
        }
    }
    CHECK(compareVersions(*parseVersion("v1.2.3+a"), *parseVersion("1.2.3+b")) == 0);
    CHECK(compareVersions(*parseVersion("1.0.0-99999999999999999999"), *parseVersion("1.0.0-99999999999999999998")) > 0);
}

void testReleasePages() {
    CHECK(isReleasePage(PAGE));
    const std::string releases = kReleasesPage;
    CHECK(isReleasePage(releases + "/tag/v1.0.0-rc1"));
    CHECK(isReleasePage(releases + "/tag/v1.0.0%2Bbuild.5"));
    const std::string foreign[] = {
        "",
        "file:///etc/passwd",
        "javascript:alert(1)",
        "http://github.com/Aelbannan/the-next-story/releases/tag/v0.2.0",
        "https://github.com.example.com/Aelbannan/the-next-story/releases/tag/v0.2.0",
        "https://github.com@example.com/",
        "https://github.com/other/releases/tag/v0.2.0",
        releases,
        releases + "/",
        releases + "/tag/",
        releases + "-x/tag/v0.2.0",
        releases + "/download/v0.2.0/a.exe",
        releases + "/tag/../../../other",
        releases + "/tag/v0.2.0/../../../../other",
        releases + "/tag/%2e%2e/%2e%2e",
        releases + "/tag/v0.2.0?a=b",
        releases + "/tag/v0.2.0 --option",
        releases + "/tag/v0.2.0\"",
        releases + "/tag/v0.2.0\n",
    };
    for (const std::string& url : foreign) {
        CHECK_NOTE(!isReleasePage(url), url);
        CHECK_NOTE(!parseRelease("{" + makeMembers("v0.2.0", url) + "}"), url);
    }
}

void testReleases() {
    const std::string complete = makeRelease("v0.2.0", PAGE);
    const auto release = parseRelease(complete);
    CHECK(release && release->tag == "v0.2.0" && release->url == PAGE);
    const auto escaped = parseRelease(
        R"({"tag_name":"v0\u002e2.0","html_url":"https:\/\/github.com\/Aelbannan\/the-next-story\/releases\/tag\/v0.2.0"})");
    CHECK(escaped && escaped->tag == "v0.2.0" && escaped->url == PAGE);

    for (size_t size = 0; size < complete.size(); size++) {
        CHECK_NOTE(!parseRelease(complete.substr(0, size)), "cut off at " + std::to_string(size));
    }
    // Any single wrong byte must at least do no harm
    for (size_t i = 0; i < complete.size(); i++) {
        for (const char c : {'\0', '"', '\\', '{', ']', '\xFF'}) {
            std::string broken = complete;
            broken[i] = c;
            const auto result = parseRelease(broken);
            CHECK_NOTE(!result || isReleasePage(result->url), broken);
        }
    }

    const std::string members = makeMembers("v0.2.0", PAGE);
    CHECK(parseRelease("{" + members + "}").has_value());
    const std::string malformed[] = {
        "null", "[]", "{}", "<html></html>", "[{" + members + "}]", "{" + members + "} x", "{" + members + ",}",
        "{" + members + ",\"a\":}", "{" + members + ",\"a\":01}", "{" + members + ",\"a\":tru}",
        "{" + members + ",\"a\":\"\\x\"}", "{" + members + ",\"a\":\"\\ud800\"}",
        "{" + members + ",\"a\":\"\\udc00\"}", "{" + members + ",\"a\":\"\n\"}",
        "{" + members + ",\"a\":" + std::string(100000, '[') + "}", // must not use up the stack
        "{" + members + ",\"a\":" + std::string(100000, '{') + "}",
        R"({"message":"Not Found","status":"404"})",
        R"({"tag_name":"v0.2.0"})",
        "{" + makeMembers("nightly", PAGE) + "}",
        std::string(R"({"tag_name":5,"html_url":")") + PAGE + "\"}",
    };
    for (const std::string& json : malformed) {
        CHECK_NOTE(!parseRelease(json), json.substr(0, 160));
    }
}

void testAnswers() {
    const std::string body = makeRelease("v0.2.0", PAGE);
    const Status available = evaluateAnswer(200, body, "0.1.0");
    CHECK(available.state == State::Available && available.version == "0.2.0" && available.url == PAGE);
    CHECK(evaluateAnswer(200, body, "0.2.0-rc1").state == State::Available);
    CHECK(evaluateAnswer(200, body, "0.2.0").state == State::UpToDate);
    CHECK(evaluateAnswer(200, body, "0.10.0").state == State::UpToDate);
    CHECK(evaluateAnswer(404, "{}", "0.1.0").state == State::NoRelease);
    for (const int httpStatus : {0, 301, 403, 429, 500}) {
        const Status failed = evaluateAnswer(httpStatus, body, "0.1.0");
        CHECK(failed.state == State::Failed && !failed.error.empty() && failed.url.empty());
    }
    CHECK(evaluateAnswer(200, "{", "0.1.0").state == State::Failed);
}

// Leaves the checker forbidden
void testForbidden() {
    CHECK(getStatus().state == State::Idle); // nothing above has asked GitHub
    CHECK(isAllowed() == isSupported());
    forbid();
    CHECK(!isAllowed());
    checkNow();
    CHECK(getStatus().state == State::Idle);
    shutdown();
    shutdown();
}

} // namespace

void tns_tests::testUpdateChecker() {
    testParsing();
    testOrder();
    testReleasePages();
    testReleases();
    testAnswers();
    testForbidden();
}
