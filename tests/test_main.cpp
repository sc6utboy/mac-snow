#include "test_main.h"

std::vector<TestCase>& testRegistry() { static std::vector<TestCase> r; return r; }
int g_failures = 0;

int main() {
    int failedTests = 0;
    for (auto& t : testRegistry()) {
        int before = g_failures;
        t.fn();
        bool ok = g_failures == before;
        if (!ok) ++failedTests;
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", t.name);
    }
    std::printf("%zu tests, %d failed\n", testRegistry().size(), failedTests);
    return failedTests ? 1 : 0;
}
