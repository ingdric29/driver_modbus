/* Read cadence is independent of historical storage. Zero is internal: no override. */
#ifndef AUTOMONITOR_SAMPLING_PERIOD_H
#define AUTOMONITOR_SAMPLING_PERIOD_H
#include "periodic_deadline.h"
#include <sstream>
#include <locale>
#include <string>
struct SamplingPeriod {
    double seconds;
    std::string source;
};
inline double parse_read_period(const std::string &text) {
    std::istringstream in(text);
    in.imbue(std::locale::classic());
    double value = 0;
    if (!(in >> value))
        throw std::invalid_argument("periodo_lectura must be numeric seconds");
    in >> std::ws;
    if (!in.eof() || !std::isfinite(value) || value < .02)
        throw std::invalid_argument("periodo_lectura must be finite and at least 0.020 seconds");
    PeriodicDeadline::interval(value);
    return value;
}
inline SamplingPeriod resolve_read_period(bool has_tag, const std::string &tag, double general,
                                          double legacy) {
    PeriodicDeadline::interval(legacy);
    if (has_tag)
        return {parse_read_period(tag), "tag"};
    if (general > 0)
        return {general, "general"};
    return {legacy, "legacy"};
}
#endif
