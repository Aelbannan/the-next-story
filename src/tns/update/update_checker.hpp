#pragma once

// Asks GitHub for the latest release of The Next Story, in the background. Only when it is told to: by
// check_for_updates in tns.ini or by the button in the settings. Downloads and installs nothing.
//
// TNS_UPDATE_URL replaces the address that is asked, for tests.

#include <cstdint>
#include <optional>
#include <string>

namespace tns {
namespace update {

// The page with all releases, for the browser.
constexpr const char* kReleasesPage = "https://github.com/Aelbannan/the-next-story/releases";

enum class State {
    Idle,      // not asked yet
    Checking,
    UpToDate,  // or this build is newer than the release
    Available,
    NoRelease, // nothing has been released
    Failed,
};

struct Status {
    State state = State::Idle;
    std::string version; // of the release, without the v. Only if Available.
    std::string url;     // its page. Only if Available.
    std::string error;   // only if Failed
};

// --- For the thread that runs the window. None of these waits for the network. ---

// False on Android, where the app has no permission to use the network.
bool isSupported();
// From now on checkNow() does nothing, whoever calls it: tests must not use the network.
void forbid();
// Whether checkNow() may do anything.
bool isAllowed();
// Does nothing while a check is still running.
void checkNow();
Status getStatus();
// Gives up a running check.
void shutdown();

// --- What the check is made of ---

// Semantic versioning 2.0
struct Version {
    uint32_t major = 0;
    uint32_t minor = 0;
    uint32_t patch = 0;
    std::string prerelease; // "rc1" in 1.0.0-rc1
};

// Takes a v in front, as tags have it. Nothing if it is not a version.
std::optional<Version> parseVersion(const std::string& text);
// Negative if a comes before b, 0 if they are the same, positive if a comes after b.
int compareVersions(const Version& a, const Version& b);
bool isNewerVersion(const Version& candidate, const Version& current);

// Whether the address is the page of one release of this project. The browser opens no other.
bool isReleasePage(const std::string& url);

struct Release {
    std::string tag;
    std::string url;
};

// From GitHub's answer. Nothing if it is not valid JSON, has no version as its tag, or has a page
// that is not one of this project's releases.
std::optional<Release> parseRelease(const std::string& json);

// What GitHub's answer means for a build of this version.
Status evaluateAnswer(int httpStatus, const std::string& body, const std::string& currentVersion);

} // namespace update
} // namespace tns
