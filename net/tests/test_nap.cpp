#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>

#include "gorgo/net/nap.h"
#include "test.h"

// The server and bridge loops nap between polls and must still keep 60 Hz. At Windows' default 15.6 ms timer tick every
// nap would last that long, the quick ones too. A busy CI machine stalls many naps but not all of them, so the quick end
// is judged: the fifth fastest of fifty (not the fastest, which can start just before a tick and end on it).
TEST(a_nap_is_short_enough_for_a_60_hz_loop) {
    std::array<double, 50> naps{};
    for (double& s : naps) {
        const auto t0 = std::chrono::steady_clock::now();
        gorgo::net::nap();
        s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    }
    std::sort(naps.begin(), naps.end());
    const double quick = naps[4];
    if (quick >= 0.009) std::printf("         fifth fastest nap %.1f ms, middle %.1f ms\n", quick * 1000, naps[naps.size() / 2] * 1000);
    CHECK(naps[naps.size() / 2] >= 0.0009);  // it does sleep
    CHECK(quick < 0.009);
}
