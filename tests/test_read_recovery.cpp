#include "read_recovery.h"
#include <cassert>
int main() {
    using D = PeriodicDeadline;
    const auto start = D::Time{} + std::chrono::hours(1);
    ReadRecovery retry;
    D deadline;
    retry.finish(-3, 900, deadline, start);
    assert(deadline.next() == D::Time{}); // Still the oldest pending read, not 15 minutes away.
    assert(!retry.ready(start + std::chrono::milliseconds(99)));
    assert(retry.ready(start + std::chrono::milliseconds(100)));
    retry.finish(-1, .1, deadline, start);
    assert(!retry.healthy() && retry.next() == start + std::chrono::seconds(1));
    retry.finish(-3, .1, deadline, start); // Link wait never consumes another tag failure.
    retry.finish(-1, .1, deadline, start);
    assert(retry.next() == start + std::chrono::seconds(2));
    for (int i = 0; i < 20; ++i) retry.finish(-1, .1, deadline, start);
    assert(retry.next() == start + std::chrono::seconds(30));
    retry.finish(1, .1, deadline, start + std::chrono::seconds(31));
    assert(retry.healthy() && retry.ready(start));
    assert(deadline.next() > start + std::chrono::seconds(31));
}
