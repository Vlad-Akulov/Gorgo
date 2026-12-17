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

// Usage: gorgo_net_tests [substring | --shard=I/N]   runs tests whose name contains substring, or every Nth test (I in 0..N-1) so
// ctest can run the shards in parallel.
int main(int argc, char** argv) {
    using namespace gorgo::test;
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep output if a sanitizer aborts
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int shard = 0, shards = 1;
    if (filter && std::strncmp(filter, "--shard=", 8) == 0) {
        if (std::sscanf(filter + 8, "%d/%d", &shard, &shards) != 2 || shards < 1 || shard < 0 || shard >= shards) {
            std::fprintf(stderr, "usage: --shard=I/N with 0 <= I < N\n");
            return 2;
        }
        filter = nullptr;
    }
    int index = -1;
    int passed = 0, failed = 0;
    for (const Case& c : registry()) {
        ++index;
        if (filter && !std::strstr(c.name, filter)) continue;
        if (index % shards != shard) continue;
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
