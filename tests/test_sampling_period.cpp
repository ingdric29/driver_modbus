#include "sampling_period.h"
#include <cassert>
int main() {
    auto p = resolve_read_period(false, "", 0, 30);
    assert(p.seconds == 30 && p.source == "legacy");
    p = resolve_read_period(false, "", 1, 30);
    assert(p.seconds == 1 && p.source == "general");
    p = resolve_read_period(true, " 0.500 ", 1, 30);
    assert(p.seconds == .5 && p.source == "tag");
    assert(parse_read_period("0.020") == .02);
    for (const auto &value : {"", "0", "-1", "nan", "inf", "0.001", "1s", "1,5", "999999999"}) {
        bool rejected = false;
        try { resolve_read_period(true, value, 1, 30); }
        catch (const std::invalid_argument &) { rejected = true; }
        assert(rejected); // An invalid explicit override is never silently ignored.
    }
    assert(resolve_read_period(false, "", 0, .001).seconds == .001); // Existing legacy cadence remains valid.
}
