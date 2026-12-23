// A short sleep for a polling loop that means what it says on every OS.
#pragma once

namespace gorgo::net {

// Sleeps about a millisecond. On Windows a plain sleep lasts until the next tick of the system timer, about 15.6 ms,
// which held a 60 Hz loop to half its rate and bunched its packets; this uses a high-resolution timer instead.
void nap();

}  // namespace gorgo::net
