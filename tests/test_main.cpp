// test_main.cpp - runs every TEST of the unit test executable and reports each one; exit code 1 when any fails.
#include "test.h"

int main() {
    int failedCases = 0;
    for (const test::Case &testCase : test::cases()) {
        const int before = test::failures();
        testCase.fn();
        const bool passed = test::failures() == before;
        if (!passed) {
            failedCases++;
        }
        std::printf("%s %s\n", passed ? "PASS" : "FAIL", testCase.name);
    }
    std::printf("%d of %d tests passed\n", static_cast<int>(test::cases().size()) - failedCases,
                static_cast<int>(test::cases().size()));
    return (failedCases != 0) ? 1 : 0;
}
