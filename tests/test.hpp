#ifndef TNS_TESTS_TEST_HPP
#define TNS_TESTS_TEST_HPP

#include <cstdio>

namespace tns_tests {

inline int gFailures = 0;

// Of the files with these names, e.g. draw_distance_test.cpp
void testConfig();
void testCoop();
void testDrawDistance();
void testEffectLocator();
void testFrameRate();
void testGraphicsPresets();
void testHudScale();
void testNet();
void testNormalizedView();
void testButtonGlyphs();
void testRecordingTimeline();
void testResolutionScale();
void testSaveFormat();
void testThp();
void testUpdateChecker();
void testWfc();
void testWire();
// Decodes a movie, or all in a folder, of the disc that TNS_DISC_IMAGE or TNS_DATA_DIR gives.
void testMovie(const char* path);

} // namespace tns_tests

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::printf("%s(%d): failed: %s\n", __FILE__, __LINE__, #condition);                   \
            tns_tests::gFailures++;                                                                \
        }                                                                                          \
    } while (0)

#endif
