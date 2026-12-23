#include "inspect/Validation.h"

#include <algorithm>
#include <cctype>

namespace inspect {

const std::vector<std::string>& knownDefectCodes() {
    static const std::vector<std::string> codes = {
        "DIM",   // dimension out of tolerance
        "SCR",   // scratch / surface damage
        "BUR",   // burr
        "CRK",   // crack
        "MIS",   // missing feature
        "OTH"};  // other
    return codes;
}

bool normalizePartNumber(const std::string& text, std::string& out) {
    std::string s;
    for (char c : text) {
        if (std::isspace(static_cast<unsigned char>(c))) continue;
        if (c == '_') c = '-';
        s.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    }
    if (s.size() < 3 || s.size() > 20) return false;
    if (!std::isalpha(static_cast<unsigned char>(s.front()))) return false;
    if (!std::isdigit(static_cast<unsigned char>(s.back()))) return false;
    bool dash = false;
    for (char c : s) {
        if (c == '-') { dash = true; continue; }
        if (!std::isalnum(static_cast<unsigned char>(c))) return false;
    }
    if (!dash) return false;
    out = s;
    return true;
}

std::vector<std::string> validate(const Inspection& item) {
    std::vector<std::string> problems;
    std::string pn;
    if (!normalizePartNumber(item.partNumber, pn))
        problems.push_back("Part number must look like WH-1001 (letters, a dash, digits).");
    if (item.lotNumber.empty() || item.lotNumber.size() > 30)
        problems.push_back("Lot number is required (up to 30 characters).");
    if (item.inspector.empty() || item.inspector.size() > 50)
        problems.push_back("Inspector name is required (up to 50 characters).");
    if (!(item.nominal > 0.0) || item.nominal > 9999999.0)
        problems.push_back("Nominal dimension must be greater than 0.");
    if (!(item.tolerance > 0.0) || item.tolerance >= item.nominal)
        problems.push_back("Tolerance must be greater than 0 and smaller than the nominal.");
    if (item.measured < 0.0 || item.measured > 9999999.0)
        problems.push_back("Measured value must be 0 or more.");
    if (item.remarks.size() > 200)
        problems.push_back("Remarks can be at most 200 characters.");

    const auto& codes = knownDefectCodes();
    const bool known = item.defectCode.empty() ||
        std::find(codes.begin(), codes.end(), item.defectCode) != codes.end();
    if (!known) problems.push_back("Unknown defect code: " + item.defectCode + ".");

    // Only check pass/fail consistency once the numbers themselves are valid.
    if (problems.empty()) {
        if (item.passed() && !item.defectCode.empty() && item.defectCode == "DIM")
            problems.push_back("Defect code DIM is only for parts out of tolerance.");
        if (!item.passed() && item.defectCode.empty())
            problems.push_back("A part out of tolerance needs a defect code.");
    }
    return problems;
}

}  // namespace inspect
