// Measures how long it takes to load N inspections into SQL Server two ways:
//   1. row by row, each call committed on its own (autocommit)
//   2. one transaction with a prepared statement (OdbcRepository::addBatch)
// Usage: bench_inserts [rows]   (connection string in INSPECTPRO_CONN)
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include "inspect/OdbcRepository.h"

using namespace inspect;
using Clock = std::chrono::steady_clock;

static std::vector<Inspection> makeRows(int n) {
    const char* parts[] = {"WH-1001", "WH-1002", "MR-2002", "BR-3003", "CL-4004"};
    const char* codes[] = {"SCR", "BUR", "CRK", "MIS"};
    std::vector<Inspection> rows;
    rows.reserve(n);
    for (int k = 0; k < n; ++k) {
        Inspection i;
        i.partNumber = parts[k % 5];
        i.lotNumber = "LOT-" + std::to_string(k / 100);
        i.inspector = "Bench";
        i.nominal = 25.0;
        i.tolerance = 0.1;
        i.measured = 25.0 + ((k % 23) - 11) * 0.01;    // within +/-0.11 mm
        if (!i.passed()) i.defectCode = "DIM";
        else if (k % 37 == 0) i.defectCode = codes[k % 4];
        rows.push_back(i);
    }
    return rows;
}

static long long ms(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
}

int main(int argc, char** argv) {
    const char* conn = std::getenv("INSPECTPRO_CONN");
    if (!conn) { std::cerr << "Set INSPECTPRO_CONN.\n"; return 2; }
    const int n = argc > 1 ? std::atoi(argv[1]) : 2000;
    try {
        OdbcRepository repo(conn);
        auto rows = makeRows(n);

        repo.clearAll();
        auto t0 = Clock::now();
        for (const auto& r : rows) repo.add(r);
        auto t1 = Clock::now();

        repo.clearAll();
        auto t2 = Clock::now();
        repo.addBatch(rows);
        auto t3 = Clock::now();

        auto t4 = Clock::now();
        auto found = repo.find({"WH-1001", ResultFilter::Failed});
        auto parts = repo.partSummary();
        auto t5 = Clock::now();

        std::cout << "rows=" << n << "\n"
                  << "row_by_row_ms=" << ms(t0, t1) << "\n"
                  << "one_transaction_ms=" << ms(t2, t3) << "\n"
                  << "filter_and_summary_ms=" << ms(t4, t5) << "\n"
                  << "failed_WH-1001=" << found.size() << " parts=" << parts.size() << "\n";
        repo.clearAll();
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
    return 0;
}
