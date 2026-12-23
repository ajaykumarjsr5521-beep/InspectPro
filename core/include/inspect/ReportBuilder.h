#pragma once
#include <string>
#include <vector>
#include "inspect/Inspection.h"

namespace inspect {

// Escapes one CSV field (RFC 4180): quotes when it holds a comma, quote or newline.
std::string csvField(const std::string& value);

// Inspections as CSV, with a header row.
std::string inspectionsToCsv(const std::vector<Inspection>& rows);

// Printable HTML quality report: yield per part and the defect Pareto.
std::string qualityReportHtml(const std::vector<PartSummary>& parts,
                              const std::vector<DefectCount>& defects,
                              const std::string& title);

// Escapes &, <, >, " for HTML text.
std::string htmlEscape(const std::string& value);

// Formats a number with a fixed number of decimals ("12.30").
std::string fixed(double value, int decimals);

}  // namespace inspect
