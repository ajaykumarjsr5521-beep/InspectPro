#include "inspect/InMemoryRepository.h"

#include <algorithm>
#include <cstdio>

namespace inspect {

namespace {
bool matches(const Inspection& r, const InspectionFilter& f) {
    if (!f.partPrefix.empty() &&
        r.partNumber.compare(0, f.partPrefix.size(), f.partPrefix) != 0)
        return false;
    if (f.result == ResultFilter::Passed && !r.passed()) return false;
    if (f.result == ResultFilter::Failed && r.passed()) return false;
    return true;
}
}  // namespace

int InMemoryRepository::add(const Inspection& item) {
    Inspection row = item;
    row.id = nextId_++;
    char stamp[32];
    std::snprintf(stamp, sizeof stamp, "2026-01-01 00:00:%02d", (clock_++) % 60);
    row.inspectedAt = stamp;
    rows_[row.id] = row;
    return row.id;
}

void InMemoryRepository::update(const Inspection& item) {
    auto it = rows_.find(item.id);
    if (it == rows_.end()) throw DatabaseError("Inspection " + std::to_string(item.id) + " not found.");
    const std::string stamp = it->second.inspectedAt;
    it->second = item;
    it->second.inspectedAt = stamp;
}

void InMemoryRepository::remove(int id) {
    if (rows_.erase(id) == 0) throw DatabaseError("Inspection " + std::to_string(id) + " not found.");
}

std::vector<Inspection> InMemoryRepository::find(const InspectionFilter& filter) {
    std::vector<Inspection> out;
    for (const auto& kv : rows_)
        if (matches(kv.second, filter)) out.push_back(kv.second);
    // Newest first, like the stored procedure.
    std::sort(out.begin(), out.end(), [](const Inspection& a, const Inspection& b) { return a.id > b.id; });
    return out;
}

std::vector<PartSummary> InMemoryRepository::partSummary() {
    std::vector<Inspection> all;
    for (const auto& kv : rows_) all.push_back(kv.second);
    return summarize(all);
}

std::vector<DefectCount> InMemoryRepository::defectPareto() {
    std::vector<Inspection> all;
    for (const auto& kv : rows_) all.push_back(kv.second);
    return pareto(all);
}

int InMemoryRepository::addBatch(const std::vector<Inspection>& items) {
    for (const auto& i : items) add(i);
    return static_cast<int>(items.size());
}

std::vector<PartSummary> summarize(const std::vector<Inspection>& rows) {
    std::map<std::string, PartSummary> byPart;
    for (const auto& r : rows) {
        auto& s = byPart[r.partNumber];
        s.partNumber = r.partNumber;
        ++s.total;
        if (!r.passed()) ++s.failed;
    }
    std::vector<PartSummary> out;
    for (auto& kv : byPart) out.push_back(kv.second);
    return out;
}

std::vector<DefectCount> pareto(const std::vector<Inspection>& rows) {
    std::map<std::string, int> counts;
    for (const auto& r : rows)
        if (!r.defectCode.empty()) ++counts[r.defectCode];
    std::vector<DefectCount> out;
    for (auto& kv : counts) out.push_back({kv.first, kv.second});
    std::stable_sort(out.begin(), out.end(),
                     [](const DefectCount& a, const DefectCount& b) { return a.count > b.count; });
    return out;
}

}  // namespace inspect
