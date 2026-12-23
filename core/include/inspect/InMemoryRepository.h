#pragma once
#include <map>
#include "inspect/Repository.h"

namespace inspect {

// Repository kept in memory. Used by unit tests and by the app's demo mode.
class InMemoryRepository : public IInspectionRepository {
public:
    int add(const Inspection& item) override;
    void update(const Inspection& item) override;
    void remove(int id) override;
    std::vector<Inspection> find(const InspectionFilter& filter) override;
    std::vector<PartSummary> partSummary() override;
    std::vector<DefectCount> defectPareto() override;
    int addBatch(const std::vector<Inspection>& items) override;

private:
    std::map<int, Inspection> rows_;
    int nextId_ = 1;
    int clock_ = 0;  // fake timestamps so ordering is stable
};

// Shared by both repositories so the report rules live in one place.
std::vector<PartSummary> summarize(const std::vector<Inspection>& rows);
std::vector<DefectCount> pareto(const std::vector<Inspection>& rows);

}  // namespace inspect
