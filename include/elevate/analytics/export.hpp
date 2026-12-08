// Export of a single run (interactive or headless).
#pragma once

#include <iosfwd>
#include <string>
#include <vector>

#include "elevate/analytics/metrics.hpp"

namespace elevate {

void writeMetricsCsv(std::ostream& out, const Simulation& sim);
void writeMetricsJson(std::ostream& out, const Simulation& sim);
void writeEventsCsvHeader(std::ostream& out);
void writeEventCsv(std::ostream& out, const Event& event);
void writeTimeSeriesHeader(std::ostream& out, int elevators);
void writeTimeSeriesRow(std::ostream& out, const Simulation& sim);

// Writes <prefix>_metrics.csv, <prefix>_metrics.json and <prefix>_events.csv
// (recent events only). Returns an empty string on success.
std::string exportSnapshot(const Simulation& sim, const std::string& prefix);

}  // namespace elevate
