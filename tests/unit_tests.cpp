#include <memory>
#include "RepositoryContract.h"
#include "inspect/ReportBuilder.h"
#include "inspect/Validation.h"

using namespace inspect;

TEST_CASE("pass rule: inside, on and outside the tolerance") {
    CHECK(makeInspection("WH-1001", 10.0, 0.05, 10.00).passed());
    CHECK(makeInspection("WH-1001", 10.0, 0.05, 10.05).passed());
    CHECK(makeInspection("WH-1001", 10.0, 0.05, 9.95).passed());
    CHECK(!makeInspection("WH-1001", 10.0, 0.05, 10.051).passed());
    CHECK(!makeInspection("WH-1001", 10.0, 0.05, 9.949).passed());
    CHECK_NEAR(makeInspection("WH-1001", 10.0, 0.05, 9.9).deviation(), -0.1, 1e-12);
}

TEST_CASE("part number normalisation") {
    std::string out;
    CHECK(normalizePartNumber(" wh-1001 ", out));
    CHECK_EQ(out, std::string("WH-1001"));
    CHECK(normalizePartNumber("mr_20a02", out));
    CHECK_EQ(out, std::string("MR-20A02"));
    CHECK(!normalizePartNumber("1001", out));
    CHECK(!normalizePartNumber("WH1001", out));
    CHECK(!normalizePartNumber("WH-10%1", out));
    CHECK(!normalizePartNumber("W-", out));
    CHECK(!normalizePartNumber("WH-1001-ABCDEFGHIJKLMN-9", out));
}

TEST_CASE("validation accepts a good record") {
    CHECK(validate(makeInspection("WH-1001", 25.0, 0.1, 25.05)).empty());
    CHECK(validate(makeInspection("WH-1001", 25.0, 0.1, 25.5, "DIM")).empty());
    CHECK(validate(makeInspection("WH-1001", 25.0, 0.1, 25.0, "SCR")).empty());
}

TEST_CASE("validation reports every problem") {
    Inspection bad = makeInspection("1001", -1.0, 0.0, -2.0, "XYZ", "");
    bad.inspector = "";
    auto problems = validate(bad);
    CHECK_EQ(problems.size(), (size_t)7);
}

TEST_CASE("validation ties defect codes to the result") {
    CHECK_EQ(validate(makeInspection("WH-1001", 25.0, 0.1, 26.0)).size(), (size_t)1);       // fail, no code
    CHECK_EQ(validate(makeInspection("WH-1001", 25.0, 0.1, 25.0, "DIM")).size(), (size_t)1); // pass, DIM
    CHECK_EQ(validate(makeInspection("WH-1001", 25.0, 30.0, 25.0)).size(), (size_t)1);      // tol >= nominal
}

TEST_CASE("csv escaping") {
    CHECK_EQ(csvField("plain"), std::string("plain"));
    CHECK_EQ(csvField("a,b"), std::string("\"a,b\""));
    CHECK_EQ(csvField("say \"hi\""), std::string("\"say \"\"hi\"\"\""));
    CHECK_EQ(csvField("two\nlines"), std::string("\"two\nlines\""));
}

TEST_CASE("csv export has header and one line per row") {
    auto i = makeInspection("WH-1001", 25.0, 0.1, 25.5, "DIM");
    i.id = 7;
    i.remarks = "edge, chipped";
    std::string csv = inspectionsToCsv({i});
    CHECK(csv.rfind("Id,PartNumber,", 0) == 0);
    CHECK(csv.find("7,WH-1001,LOT-01,A. Mahto,25.000,0.100,25.500,0.500,FAIL,DIM,\"edge, chipped\",") != std::string::npos);
}

TEST_CASE("html report escapes text and flags low yield") {
    std::vector<PartSummary> parts = {{"WH-1001", 10, 1}, {"MR-<2>", 20, 0}};
    std::vector<DefectCount> defects = {{"DIM", 3}, {"SCR", 1}};
    std::string html = qualityReportHtml(parts, defects, "Line 3 & 4");
    CHECK(html.find("Line 3 &amp; 4") != std::string::npos);
    CHECK(html.find("MR-&lt;2&gt;") != std::string::npos);
    CHECK(html.find("class=\"low\">90.0") != std::string::npos);   // 90% < 95% threshold
    CHECK(html.find("Overall yield: 96.7%") != std::string::npos);
    CHECK(html.find("<td>75.0</td>") != std::string::npos);        // DIM share
}

TEST_CASE("summary and pareto rules") {
    std::vector<Inspection> rows = {
        makeInspection("B-1", 10, 1, 10), makeInspection("A-1", 10, 1, 20, "DIM"),
        makeInspection("A-1", 10, 1, 10, "SCR"), makeInspection("A-1", 10, 1, 0, "DIM")};
    auto s = summarize(rows);
    CHECK_EQ(s.size(), (size_t)2);
    CHECK_EQ(s[0].partNumber, std::string("A-1"));
    CHECK_EQ(s[0].failed, 2);
    CHECK_EQ(s[1].failed, 0);
    CHECK_NEAR(PartSummary{}.yieldPercent(), 0.0, 1e-12);
    auto p = pareto(rows);
    CHECK_EQ(p[0].defectCode, std::string("DIM"));
    CHECK_EQ(p[0].count, 2);
}

TEST_CASE("in-memory repository: crud") { InMemoryRepository r; contractCrud(r); }
TEST_CASE("in-memory repository: filters") { InMemoryRepository r; contractFilters(r); }
TEST_CASE("in-memory repository: tolerance boundary") { InMemoryRepository r; contractBoundary(r); }
TEST_CASE("in-memory repository: reports") { InMemoryRepository r; contractReports(r); }

int main(int argc, char** argv) { return testfw::runAll(argc > 1 ? argv[1] : ""); }
