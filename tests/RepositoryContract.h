#pragma once
// Behaviour every IInspectionRepository must have. Run against the in-memory
// repository in unit tests and against SQL Server in the integration tests.
#include <memory>
#include "Fixtures.h"
#include "TestFramework.h"
#include "inspect/InMemoryRepository.h"
#include "inspect/Repository.h"

inline void contractCrud(inspect::IInspectionRepository& repo) {
    using namespace inspect;
    const int a = repo.add(makeInspection("WH-1001", 25.0, 0.10, 25.05));
    const int b = repo.add(makeInspection("WH-1001", 25.0, 0.10, 25.30, "DIM"));
    const int c = repo.add(makeInspection("MR-2002", 40.0, 0.20, 40.00, "SCR"));
    CHECK(a > 0 && b > a && c > b);

    auto all = repo.find({});
    CHECK_EQ(all.size(), (size_t)3);
    CHECK_EQ(all.front().id, c);  // newest first
    CHECK_EQ(all.front().defectCode, std::string("SCR"));
    CHECK_NEAR(all.back().measured, 25.05, 1e-9);
    CHECK(!all.front().inspectedAt.empty());

    Inspection edited = all.back();
    edited.measured = 24.95;
    edited.remarks = "Re-measured, comma, \"quoted\"";
    repo.update(edited);
    auto wh = repo.find({"WH", ResultFilter::All});
    CHECK_EQ(wh.size(), (size_t)2);
    CHECK_NEAR(wh.back().measured, 24.95, 1e-9);
    CHECK_EQ(wh.back().remarks, edited.remarks);

    repo.remove(b);
    CHECK_EQ(repo.find({}).size(), (size_t)2);
    CHECK_THROWS(repo.remove(b));
    Inspection ghost = edited;
    ghost.id = 999999;
    CHECK_THROWS(repo.update(ghost));
}

inline void contractFilters(inspect::IInspectionRepository& repo) {
    using namespace inspect;
    repo.add(makeInspection("WH-1001", 10.0, 0.05, 10.02));
    repo.add(makeInspection("WH-1002", 10.0, 0.05, 10.20, "DIM"));
    repo.add(makeInspection("MR-2002", 10.0, 0.05, 9.70, "DIM"));
    repo.add(makeInspection("MR-2002", 10.0, 0.05, 10.00));

    CHECK_EQ(repo.find({"WH-100", ResultFilter::All}).size(), (size_t)2);
    CHECK_EQ(repo.find({"", ResultFilter::Passed}).size(), (size_t)2);
    CHECK_EQ(repo.find({"", ResultFilter::Failed}).size(), (size_t)2);
    CHECK_EQ(repo.find({"MR", ResultFilter::Failed}).size(), (size_t)1);
    CHECK_EQ(repo.find({"ZZ", ResultFilter::All}).size(), (size_t)0);
    // LIKE wildcards in the prefix are plain text, not patterns.
    CHECK_EQ(repo.find({"%", ResultFilter::All}).size(), (size_t)0);
    CHECK_EQ(repo.find({"_", ResultFilter::All}).size(), (size_t)0);
}

inline void contractBoundary(inspect::IInspectionRepository& repo) {
    using namespace inspect;
    // Exactly on the tolerance limit passes; 0.001 mm beyond fails.
    repo.add(makeInspection("BD-0001", 10.0, 0.05, 10.05));
    repo.add(makeInspection("BD-0001", 10.0, 0.05, 9.95));
    repo.add(makeInspection("BD-0001", 10.0, 0.05, 10.051, "DIM"));
    repo.add(makeInspection("BD-0001", 10.0, 0.05, 9.949, "DIM"));
    CHECK_EQ(repo.find({"BD", ResultFilter::Passed}).size(), (size_t)2);
    CHECK_EQ(repo.find({"BD", ResultFilter::Failed}).size(), (size_t)2);
}

inline void contractReports(inspect::IInspectionRepository& repo) {
    using namespace inspect;
    std::vector<Inspection> batch = {
        makeInspection("WH-1001", 25.0, 0.10, 25.00),
        makeInspection("WH-1001", 25.0, 0.10, 25.40, "DIM"),
        makeInspection("WH-1001", 25.0, 0.10, 25.02, "SCR"),
        makeInspection("MR-2002", 40.0, 0.20, 40.10),
        makeInspection("MR-2002", 40.0, 0.20, 39.50, "DIM"),
        makeInspection("AB-0001", 5.0, 0.01, 5.00, "BUR"),
    };
    CHECK_EQ(repo.addBatch(batch), 6);

    auto parts = repo.partSummary();
    CHECK_EQ(parts.size(), (size_t)3);
    CHECK_EQ(parts[0].partNumber, std::string("AB-0001"));
    CHECK_EQ(parts[2].partNumber, std::string("WH-1001"));
    CHECK_EQ(parts[2].total, 3);
    CHECK_EQ(parts[2].failed, 1);
    CHECK_NEAR(parts[2].yieldPercent(), 66.666, 0.01);

    auto defects = repo.defectPareto();
    CHECK_EQ(defects.size(), (size_t)3);
    CHECK_EQ(defects[0].defectCode, std::string("DIM"));
    CHECK_EQ(defects[0].count, 2);
    CHECK_EQ(defects[1].defectCode, std::string("BUR"));  // ties by code

    // The database report must agree with the C++ rules over the same rows.
    auto cpp = summarize(repo.find({}));
    CHECK_EQ(cpp.size(), parts.size());
    for (size_t i = 0; i < cpp.size(); ++i) {
        CHECK_EQ(cpp[i].partNumber, parts[i].partNumber);
        CHECK_EQ(cpp[i].failed, parts[i].failed);
    }
}
