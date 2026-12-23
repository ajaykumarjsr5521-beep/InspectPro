#pragma once
#include <string>
#include "inspect/Repository.h"

namespace inspect {

// SQL Server repository over ODBC. Every call goes through a stored procedure
// from sql/schema.sql with bound parameters (no SQL built from user text).
//
// Example connection string for LocalDB:
//   Driver={ODBC Driver 17 for SQL Server};Server=(localdb)\MSSQLLocalDB;
//   Database=InspectPro;Trusted_Connection=yes;
class OdbcRepository : public IInspectionRepository {
public:
    explicit OdbcRepository(const std::string& connectionString);
    ~OdbcRepository() override;
    OdbcRepository(const OdbcRepository&) = delete;
    OdbcRepository& operator=(const OdbcRepository&) = delete;

    int add(const Inspection& item) override;
    void update(const Inspection& item) override;
    void remove(int id) override;
    std::vector<Inspection> find(const InspectionFilter& filter) override;
    std::vector<PartSummary> partSummary() override;
    std::vector<DefectCount> defectPareto() override;
    int addBatch(const std::vector<Inspection>& items) override;

    // Deletes every inspection (used by tests and the benchmark).
    void clearAll();

private:
    void* env_ = nullptr;  // SQLHENV
    void* dbc_ = nullptr;  // SQLHDBC
};

}  // namespace inspect
