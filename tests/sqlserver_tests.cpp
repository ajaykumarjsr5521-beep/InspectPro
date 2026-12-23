// Integration tests against a real SQL Server (LocalDB in CI).
// Needs INSPECTPRO_CONN to hold an ODBC connection string to a database
// where sql/schema.sql has been run.
#include <cstdlib>
#include <iostream>
#include "RepositoryContract.h"
#include "inspect/OdbcRepository.h"

using namespace inspect;

static std::string conn() {
    const char* c = std::getenv("INSPECTPRO_CONN");
    return c ? c : "";
}

static OdbcRepository& repo() {
    static OdbcRepository r(conn());
    r.clearAll();
    return r;
}

TEST_CASE("sql server: crud through stored procedures") { contractCrud(repo()); }
TEST_CASE("sql server: filters and LIKE escaping") { contractFilters(repo()); }
TEST_CASE("sql server: tolerance boundary matches C++") { contractBoundary(repo()); }
TEST_CASE("sql server: reports match C++ rules") { contractReports(repo()); }

TEST_CASE("sql server: database constraints reject bad rows") {
    // Validation in C++ is bypassed on purpose: the database must still refuse.
    CHECK_THROWS(repo().add(makeInspection("WH-1001", 25.0, 0.1, 25.0, "ZZZ")));  // foreign key
    CHECK_THROWS(repo().add(makeInspection("WH-1001", -5.0, 0.1, 25.0)));         // check constraint
    CHECK_EQ(repo().find({}).size(), (size_t)0);
}

TEST_CASE("sql server: failed batch rolls back") {
    auto& r = repo();
    std::vector<Inspection> batch = {makeInspection("WH-1001", 25.0, 0.1, 25.0),
                                     makeInspection("WH-1001", 25.0, 0.1, 25.0, "ZZZ")};
    CHECK_THROWS(r.addBatch(batch));
    CHECK_EQ(r.find({}).size(), (size_t)0);
    CHECK(r.add(makeInspection("WH-1001", 25.0, 0.1, 25.0)) > 0);  // autocommit back on
}

TEST_CASE("sql server: bad connection string gives a clear error") {
    bool threw = false;
    try {
        OdbcRepository bad("Driver={No Such Driver};Server=nowhere;");
    } catch (const DatabaseError& e) {
        threw = std::string(e.what()).find("Connecting to SQL Server") != std::string::npos;
    }
    CHECK(threw);
}

int main(int argc, char** argv) {
    if (conn().empty()) {
        std::cout << "INSPECTPRO_CONN is not set; skipping SQL Server tests.\n";
        return 0;
    }
    return testfw::runAll(argc > 1 ? argv[1] : "");
}
