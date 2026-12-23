#pragma once
#include <string>
#include <vector>
#include "inspect/Inspection.h"

namespace inspect {

// Returns a list of human-readable problems; an empty list means valid.
std::vector<std::string> validate(const Inspection& item);

// Trims, upper-cases and checks a part number such as "wh-1001 " -> "WH-1001".
// Returns false when the text cannot be a part number.
bool normalizePartNumber(const std::string& text, std::string& out);

// Defect codes the plant uses. "DIM" is a dimension out of tolerance.
const std::vector<std::string>& knownDefectCodes();

}  // namespace inspect
