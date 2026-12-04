#include "test_main.h"
#include "particles.h"

static bool neverLand(Flake&) { return false; }

TEST(pool_respects_capacity) {
    ParticlePool p(10);
    int ok = 0;
    for (int i = 0; i < 15; ++i) ok += p.spawn({float(i), 0, 0, 0, 1}) ? 1 : 0;
    CHECK(ok == 10);
    CHECK(p.alive() == 10);
}

TEST(pool_gravity_moves_down) {
    ParticlePool p(10);
    p.spawn({0, 0, 0, 0, 1});
    p.step(0.1f, 1000, neverLand);
    CHECK(p.alive() == 1);
    CHECK(p.flakes()[0].y > 0);
    CHECK(p.flakes()[0].vy > 0);
}

TEST(pool_removes_below_bottom) {
    ParticlePool p(10);
    p.spawn({0, 999, 0, 100, 1});
    p.step(0.1f, 1000, neverLand);
    CHECK(p.alive() == 0);
}

TEST(pool_landing_removes) {
    ParticlePool p(10);
    p.spawn({0, 0, 0, 10, 1});
    p.step(0.1f, 1000, [](Flake&) { return true; });
    CHECK(p.alive() == 0);
}
