// tns_tests                    the tests that need no disc
// tns_tests <path>...          also decodes these movies (.thp) of the disc, or all in a folder

#include "test.hpp"

namespace atn {
class Task;
}
class SystemProfiler;

// src/main.cpp defines these for the game.
atn::Task* gRootTask;
SystemProfiler* gSystemProfiler;

int main(int argc, char** argv) {
    tns_tests::testConfig();
    tns_tests::testCoop();
    tns_tests::testDrawDistance();
    tns_tests::testEffectLocator();
    tns_tests::testFrameRate();
    tns_tests::testGraphicsPresets();
    tns_tests::testHudScale();
    tns_tests::testNet();
    tns_tests::testNormalizedView();
    tns_tests::testButtonGlyphs();
    tns_tests::testRecordingTimeline();
    tns_tests::testResolutionScale();
    tns_tests::testSaveFormat();
    tns_tests::testThp();
    tns_tests::testUpdateChecker();
    tns_tests::testWfc();
    tns_tests::testWire();
    for (int i = 1; i < argc; i++) {
        tns_tests::testMovie(argv[i]);
    }
    if (tns_tests::gFailures != 0) {
        std::printf("%d checks failed\n", tns_tests::gFailures);
        return 1;
    }
    std::printf("all tests passed\n");
    return 0;
}
