#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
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

// Usage: gorgo_net_tests [substring | --only=NAME | --shard=I/N [--skip=NAME,NAME]]
// A substring runs the tests whose name contains it, --only the one test of that name. --shard runs every Nth test (I in 0..N-1) of those
// not skipped, so ctest can run the shards side by side and give the slow tests an entry of their own.
int main(int argc, char** argv) {
    using namespace gorgo::test;
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep output if a sanitizer aborts
    const char* filter = argc > 1 ? argv[1] : nullptr;
    const char* only = nullptr;
    std::string skip = ",";
    int shard = 0, shards = 1;
    if (filter && std::strncmp(filter, "--only=", 7) == 0) {
        only = filter + 7;
        filter = nullptr;
    } else if (filter && std::strncmp(filter, "--shard=", 8) == 0) {
        if (std::sscanf(filter + 8, "%d/%d", &shard, &shards) != 2 || shards < 1 || shard < 0 || shard >= shards) {
            std::fprintf(stderr, "usage: --shard=I/N with 0 <= I < N\n");
            return 2;
        }
        filter = nullptr;
        if (argc > 2 && std::strncmp(argv[2], "--skip=", 7) == 0) skip += std::string(argv[2] + 7) + ",";
    }
    int index = -1;
    int passed = 0, failed = 0;
    for (const Case& c : registry()) {
        if (only && std::strcmp(c.name, only) != 0) continue;
        if (skip.find("," + std::string(c.name) + ",") != std::string::npos) continue;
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
