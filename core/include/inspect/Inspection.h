#pragma once
#include <cmath>
#include <string>

namespace inspect {

// One dimensional inspection of a manufactured part.
struct Inspection {
    int id = 0;
    std::string partNumber;   // e.g. "WH-1001"
    std::string lotNumber;    // production lot
    std::string inspector;    // who measured it
    double nominal = 0.0;     // drawing dimension, mm
    double tolerance = 0.0;   // allowed +/- deviation, mm
    double measured = 0.0;    // measured value, mm
    std::string defectCode;   // empty when the part passes
    std::string remarks;
    std::string inspectedAt;  // "YYYY-MM-DD HH:MM:SS", filled by the database

    // Same rule as the PERSISTED column in sql/schema.sql. The small epsilon
    // keeps C++ doubles in step with SQL Server DECIMAL(10,3) at the boundary.
    bool passed() const {
        return std::fabs(measured - nominal) <= tolerance + 1e-9;
    }

    double deviation() const { return measured - nominal; }
};

enum class ResultFilter { All = 0, Passed = 1, Failed = 2 };

struct InspectionFilter {
    std::string partPrefix;              // empty = every part
    ResultFilter result = ResultFilter::All;
};

// One row of the defect summary report.
struct PartSummary {
    std::string partNumber;
    int total = 0;
    int failed = 0;
    int passed() const { return total - failed; }
    double yieldPercent() const {
        return total == 0 ? 0.0 : 100.0 * passed() / total;
    }
};

// One row of the defect Pareto report.
struct DefectCount {
    std::string defectCode;
    int count = 0;
};

}  // namespace inspect
