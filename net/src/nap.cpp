#include "gorgo/net/nap.h"

#include <chrono>
#include <thread>

#include "platform.h"

namespace gorgo::net {

void nap() {
#ifdef _WIN32
    // 0x2 is CREATE_WAITABLE_TIMER_HIGH_RESOLUTION (Windows 10 1803 and later), spelled out for older SDKs. On anything
    // older the call fails and the plain sleep below stands in.
    static thread_local const HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002, TIMER_ALL_ACCESS);
    if (timer) {
        LARGE_INTEGER due;
        due.QuadPart = -10000;  // 1 ms from now, in 100 ns units
        if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
            WaitForSingleObject(timer, INFINITE);
            return;
        }
    }
#endif
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

}  // namespace gorgo::net
