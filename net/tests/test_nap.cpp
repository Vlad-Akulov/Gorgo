#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>

#include "gorgo/net/nap.h"
#include "test.h"

// The server and bridge loops nap between polls and must still keep 60 Hz. At Windows' default 15.6 ms timer tick every
// nap would last that long. The middle one of fifty is judged, not their sum: a busy CI machine stalls a few naps by tens
// of milliseconds, while a slow timer slows them all.
TEST(a_nap_is_short_enough_for_a_60_hz_loop) {
    std::array<double, 50> naps{};
    for (double& s : naps) {
        const auto t0 = std::chrono::steady_clock::now();
        gorgo::net::nap();
        s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
    std::sort(naps.begin(), naps.end());
    const double middle = naps[naps.size() / 2];
    if (middle >= 0.009) std::printf("         middle nap %.1f ms, shortest %.1f ms\n", middle * 1000, naps.front() * 1000);
    CHECK(middle >= 0.0009);
    CHECK(middle < 0.009);
}
