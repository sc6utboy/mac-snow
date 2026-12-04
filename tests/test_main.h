#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

namespace snow {}
using namespace snow;

struct TestCase { const char* name; std::function<void()> fn; };
std::vector<TestCase>& testRegistry();
extern int g_failures;

struct TestRegistrar {
    TestRegistrar(const char* n, std::function<void()> f) { testRegistry().push_back({n, std::move(f)}); }
};

#define TEST(name) \
    static void name(); \
    static TestRegistrar name##_reg(#name, name); \
    static void name()

#define CHECK(expr) do { if (!(expr)) { \
    std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); ++g_failures; } } while (0)

#define CHECK_NEAR(a, b, eps) do { double a_ = (a), b_ = (b); if (std::fabs(a_ - b_) > (eps)) { \
    std::printf("  FAIL %s:%d: %s ~= %s (%g vs %g)\n", __FILE__, __LINE__, #a, #b, a_, b_); ++g_failures; } } while (0)
