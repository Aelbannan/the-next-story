// How far things are drawn (tns/draw_distance.hpp).

#include "test.hpp"

#include <atn/RenderManager.h>
#include <atn/Sphere.h>
#include <tns/draw_distance.hpp>

#include <cstring>

using namespace tns::draw_distance;

// The camera of the game must stay as it is, because the game asks its view volume. Only the copy to draw with sees
// further.
static void testDrawCamera() {
    atn::Camera camera;
    camera.SetPosition(3.0f, 4.0f, 5.0f);
    camera.SetTarget(3.0f, 4.0f, -5.0f);
    camera.SetFarClip(1000.0f);
    camera.CalcMatrix();
    const atn::Camera before = camera;

    atn::Sphere near, far;
    near.mCenter.Set(3.0f, 4.0f, -500.0f);
    far.mCenter.Set(3.0f, 4.0f, -1500.0f);
    near.mRadius = far.mRadius = 10.0f;

    const atn::Camera vanilla = atn::RenderManager::MakeDrawCamera(camera);
    CHECK(std::memcmp(&vanilla, &camera, sizeof(camera)) == 0);

    tns::config::Config config;
    config.drawDistance = 2.0f;
    tns::config::set(config);
    const atn::Camera drawn = atn::RenderManager::MakeDrawCamera(camera);
    CHECK(std::memcmp(&before, &camera, sizeof(camera)) == 0);
    CHECK(camera.GetFrustum().IsInside(near) && !camera.GetFrustum().IsInside(far));
    CHECK(drawn.GetFrustum().IsInside(near) && drawn.GetFrustum().IsInside(far));
    CHECK(drawn.GetFarClip() == 2000.0f && drawn.GetNearClip() == camera.GetNearClip());
    CHECK(std::memcmp(&drawn.mViewMtx, &camera.mViewMtx, sizeof(camera.mViewMtx)) == 0);
    CHECK(drawn.GetProjectionMtx().m[0][0] == camera.GetProjectionMtx().m[0][0]);
    CHECK(drawn.GetProjectionMtx().m[2][2] != camera.GetProjectionMtx().m[2][2]);

    // Shadows and maps keep theirs
    camera.SetProjection(atn::Camera::CAM_PROJECTION_ORTHO);
    camera.CalcMatrix();
    CHECK(atn::RenderManager::MakeDrawCamera(camera).GetFarClip() == 1000.0f);
    tns::config::set(tns::config::Config());
}

void tns_tests::testDrawDistance() {
    testDrawCamera();

    // Exactly the numbers of the game without the settings, also with a factor that makes no sense
    for (const float value : {0.0f, 1.0f, 40.0f, 123.456f, 250.0f, 5000.0f, 10000.0f, 360000.0f, 1.0e9f}) {
        for (const float factor : {1.0f, 0.5f, 0.0f, -2.0f}) {
            CHECK(scaleLodDistance(value, factor) == value);
            CHECK(scaleFarClip(value, factor) == value);
            CHECK(scaleSquareDistance(value, factor) == value);
        }
        CHECK(scaleLodDistance(value) == value);
        CHECK(scaleFarClip(value) == value);
        CHECK(scaleSquareDistance(value) == value);
    }

    CHECK(scaleLodDistance(40.0f, 2.5f) == 100.0f);
    CHECK(scaleSquareDistance(360000.0f, 2.0f) == 1200.0f * 1200.0f);
    CHECK(scaleFarClip(1500.0f, 2.0f) == 3000.0f);
    // The precision of the depth buffer has a limit, but nothing gets closer than in the game
    CHECK(scaleFarClip(5000.0f, 4.0f) == MAX_CLIP);
    CHECK(scaleFarClip(12000.0f, 4.0f) == 12000.0f);

    tns::config::Config config;
    config.lodDistance = 4.0f;
    config.drawDistance = 2.0f;
    tns::config::set(config);
    CHECK(scaleLodDistance(120.0f) == 480.0f);
    CHECK(scaleFarClip(2000.0f) == 4000.0f);
    CHECK(scaleSquareDistance(360000.0f) == 1440000.0f);
    tns::config::set(tns::config::Config());
    CHECK(scaleLodDistance(120.0f) == 120.0f);
}
