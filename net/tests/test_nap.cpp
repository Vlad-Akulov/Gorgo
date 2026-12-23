#include <chrono>

#include "gorgo/net/nap.h"
#include "test.h"

// The server and bridge loops nap between polls and must still keep 60 Hz. Fifty naps at Windows' default 15.6 ms
// timer tick would take about 780 ms.
TEST(a_nap_is_short_enough_for_a_60_hz_loop) {
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 50; ++i) gorgo::net::nap();
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    CHECK(s >= 0.045);
    CHECK(s < 0.45);
}
