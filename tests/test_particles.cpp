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

TEST(pool_snowflakes_fall_slower_and_turn) {
    ParticlePool p(10);
    Flake lump{0, 0, 0, 0, 3};
    Flake star{100, 0, 0, 0, 6};
    star.shape = 1;
    star.spin = 2;
    p.spawn(lump);
    p.spawn(star);
    for (int i = 0; i < 60; ++i) p.step(1.f / 30.f, 100000, neverLand);
    CHECK(p.flakes()[1].y < 0.6f * p.flakes()[0].y);
    CHECK_NEAR(p.flakes()[1].angle, 4, 1e-3);  // 2 rad/s for 2 s
    CHECK(p.flakes()[0].angle == 0);
}

TEST(pool_bigger_snowflakes_fall_faster) {
    ParticlePool p(10);
    Flake small{0, 0, 0, 0, 1.5f}, big{100, 0, 0, 0, 6};
    small.shape = big.shape = 1;
    p.spawn(small);
    p.spawn(big);
    for (int i = 0; i < 90; ++i) p.step(1.f / 30.f, 100000, neverLand);
    CHECK(p.flakes()[1].vy > p.flakes()[0].vy + 50);
    CHECK_NEAR(p.flakes()[0].vy, 72.5, 2);  // steady, no longer speeding up
}
