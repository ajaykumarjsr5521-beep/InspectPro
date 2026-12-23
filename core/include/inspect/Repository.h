#pragma once
#include <stdexcept>
#include <string>
#include <vector>
#include "inspect/Inspection.h"

namespace inspect {

class DatabaseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Storage for inspections. The MFC front end only talks to this interface,
// so the UI can be tested against InMemoryRepository and run on SQL Server.
class IInspectionRepository {
public:
    virtual ~IInspectionRepository() = default;

    virtual int add(const Inspection& item) = 0;                 // returns new id
    virtual void update(const Inspection& item) = 0;             // throws if id unknown
    virtual void remove(int id) = 0;                             // throws if id unknown
    virtual std::vector<Inspection> find(const InspectionFilter& filter) = 0;
    virtual std::vector<PartSummary> partSummary() = 0;          // ordered by part number
    virtual std::vector<DefectCount> defectPareto() = 0;         // most frequent first

    // Inserts many rows in one transaction. Returns the number inserted.
    virtual int addBatch(const std::vector<Inspection>& items) = 0;
};

}  // namespace inspect
