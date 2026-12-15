#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>

#include "test.h"

namespace gorgo::test {

namespace {
struct Failure : std::runtime_error {
    using std::runtime_error::runtime_error;
};
}  // namespace

std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

void fail(const char* file, int line, const std::string& what) {
    throw Failure(std::string(file) + ":" + std::to_string(line) + ": CHECK failed: " + what);
}

}  // namespace gorgo::test

// Usage: gorgo_net_tests [substring]   runs tests whose name contains substring.
int main(int argc, char** argv) {
    using namespace gorgo::test;
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep output if a sanitizer aborts
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int passed = 0, failed = 0;
    for (const Case& c : registry()) {
        if (filter && !std::strstr(c.name, filter)) continue;
        const auto start = std::chrono::steady_clock::now();
        try {
            c.fn();
            const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            std::printf("[ PASS ] %s (%.0f ms)\n", c.name, ms);
            ++passed;
        } catch (const std::exception& e) {
            std::printf("[ FAIL ] %s\n         %s\n", c.name, e.what());
            ++failed;
        }
    }
    std::printf("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 && passed > 0 ? 0 : 1;
}
