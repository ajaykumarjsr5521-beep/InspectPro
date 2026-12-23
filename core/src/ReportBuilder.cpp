#include "inspect/ReportBuilder.h"

#include <cstdio>
#include <sstream>

namespace inspect {

std::string fixed(double value, int decimals) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", decimals, value);
    return buf;
}

std::string csvField(const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) return value;
    std::string out = "\"";
    for (char c : value) {
        if (c == '"') out += "\"\"";
        else out += c;
    }
    out += '"';
    return out;
}

std::string inspectionsToCsv(const std::vector<Inspection>& rows) {
    std::ostringstream os;
    os << "Id,PartNumber,LotNumber,Inspector,Nominal,Tolerance,Measured,Deviation,Result,DefectCode,Remarks,InspectedAt\r\n";
    for (const auto& r : rows) {
        os << r.id << ',' << csvField(r.partNumber) << ',' << csvField(r.lotNumber) << ','
           << csvField(r.inspector) << ',' << fixed(r.nominal, 3) << ',' << fixed(r.tolerance, 3) << ','
           << fixed(r.measured, 3) << ',' << fixed(r.deviation(), 3) << ','
           << (r.passed() ? "PASS" : "FAIL") << ',' << csvField(r.defectCode) << ','
           << csvField(r.remarks) << ',' << csvField(r.inspectedAt) << "\r\n";
    }
    return os.str();
}

std::string htmlEscape(const std::string& value) {
    std::string out;
    for (char c : value) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
        }
    }
    return out;
}

std::string qualityReportHtml(const std::vector<PartSummary>& parts,
                              const std::vector<DefectCount>& defects,
                              const std::string& title) {
    int total = 0, failed = 0;
    for (const auto& p : parts) { total += p.total; failed += p.failed; }
    const double yield = total == 0 ? 0.0 : 100.0 * (total - failed) / total;

    std::ostringstream os;
    os << "<!DOCTYPE html>\n<html><head><meta charset=\"utf-8\"><title>" << htmlEscape(title)
       << "</title>\n<style>body{font-family:Segoe UI,Arial,sans-serif;margin:24px}"
          "table{border-collapse:collapse;margin-bottom:24px}"
          "th,td{border:1px solid #999;padding:4px 10px;text-align:right}"
          "th:first-child,td:first-child{text-align:left}.low{color:#b00020;font-weight:bold}"
          "</style></head><body>\n";
    os << "<h1>" << htmlEscape(title) << "</h1>\n";
    os << "<p>Inspections: " << total << " &nbsp; Failed: " << failed
       << " &nbsp; Overall yield: " << fixed(yield, 1) << "%</p>\n";
    os << "<h2>Yield by part</h2>\n<table><tr><th>Part</th><th>Total</th><th>Passed</th>"
          "<th>Failed</th><th>Yield %</th></tr>\n";
    for (const auto& p : parts) {
        const bool low = p.total > 0 && p.yieldPercent() < 95.0;
        os << "<tr><td>" << htmlEscape(p.partNumber) << "</td><td>" << p.total << "</td><td>"
           << p.passed() << "</td><td>" << p.failed << "</td><td" << (low ? " class=\"low\"" : "")
           << ">" << fixed(p.yieldPercent(), 1) << "</td></tr>\n";
    }
    os << "</table>\n<h2>Defects (Pareto)</h2>\n<table><tr><th>Defect code</th><th>Count</th>"
          "<th>Share %</th></tr>\n";
    int defectTotal = 0;
    for (const auto& d : defects) defectTotal += d.count;
    for (const auto& d : defects) {
        os << "<tr><td>" << htmlEscape(d.defectCode) << "</td><td>" << d.count << "</td><td>"
           << fixed(defectTotal == 0 ? 0.0 : 100.0 * d.count / defectTotal, 1) << "</td></tr>\n";
    }
    os << "</table>\n</body></html>\n";
    return os.str();
}

}  // namespace inspect
