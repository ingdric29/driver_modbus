/* Per-tag Modbus read recovery. A deferred read retains its acquisition deadline. */
#ifndef AUTOMONITOR_READ_RECOVERY_H
#define AUTOMONITOR_READ_RECOVERY_H
#include "periodic_deadline.h"
#include <algorithm>
class ReadRecovery {
    unsigned failures_ = 0;
    PeriodicDeadline::Time eligible_{};

  public:
    bool ready(PeriodicDeadline::Time now = PeriodicDeadline::Clock::now()) const {
        return now >= eligible_;
    }
    bool healthy() const { return failures_ == 0; }
    PeriodicDeadline::Time next() const { return eligible_; }
    void finish(int result, double period, PeriodicDeadline &deadline,
                PeriodicDeadline::Time now = PeriodicDeadline::Clock::now()) {
        if (result == -3) {
            eligible_ = now + std::chrono::milliseconds(100);
            return; // No request: don't discard a 20/900 second acquisition slot.
        }
        deadline.advance(period, now);
        if (result > 0) {
            failures_ = 0;
            eligible_ = {};
        } else if (result != -2) {
            const unsigned seconds = std::min(30u, 1u << std::min(failures_, 5u));
            failures_ = std::min(failures_ + 1, 6u);
            eligible_ = now + std::chrono::seconds(seconds);
        }
    }
};
#endif
