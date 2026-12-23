#pragma once
// Minimal test runner: no external dependency, works with MSVC and GCC.
#include <cmath>
#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace testfw {

struct TestCase { std::string name; std::function<void()> body; };

inline std::vector<TestCase>& registry() { static std::vector<TestCase> r; return r; }

struct Failure { std::string message; };

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { registry().push_back({name, std::move(body)}); }
};

inline int runAll(const std::string& filter = "") {
    int passed = 0, failed = 0;
    for (auto& t : registry()) {
        if (!filter.empty() && t.name.find(filter) == std::string::npos) continue;
        try {
            t.body();
            ++passed;
            std::cout << "[ PASS ] " << t.name << "\n";
        } catch (const Failure& f) {
            ++failed;
            std::cout << "[ FAIL ] " << t.name << "\n         " << f.message << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[ FAIL ] " << t.name << "\n         unexpected exception: " << e.what() << "\n";
        }
    }
    std::cout << "\n" << passed << " passed, " << failed << " failed\n";
    return failed == 0 && passed > 0 ? 0 : 1;
}

}  // namespace testfw

#define TF_CAT2(a, b) a##b
#define TF_CAT(a, b) TF_CAT2(a, b)
#define TEST_CASE(name)                                                              \
    static void TF_CAT(tf_test_, __LINE__)();                                       \
    static testfw::Registrar TF_CAT(tf_reg_, __LINE__)(name, TF_CAT(tf_test_, __LINE__)); \
    static void TF_CAT(tf_test_, __LINE__)()

#define CHECK(cond)                                                                  \
    do { if (!(cond)) { std::ostringstream os_;                                      \
        os_ << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed";          \
        throw testfw::Failure{os_.str()}; } } while (0)

#define CHECK_EQ(a, b)                                                               \
    do { auto va_ = (a); auto vb_ = (b); if (!(va_ == vb_)) { std::ostringstream os_; \
        os_ << __FILE__ << ":" << __LINE__ << ": CHECK_EQ(" #a ", " #b ") got [" << va_ \
            << "] vs [" << vb_ << "]"; throw testfw::Failure{os_.str()}; } } while (0)

#define CHECK_NEAR(a, b, eps)                                                        \
    do { double va_ = (a), vb_ = (b); if (std::fabs(va_ - vb_) > (eps)) { std::ostringstream os_; \
        os_ << __FILE__ << ":" << __LINE__ << ": CHECK_NEAR got " << va_ << " vs " << vb_; \
        throw testfw::Failure{os_.str()}; } } while (0)

#define CHECK_THROWS(expr)                                                           \
    do { bool threw_ = false; try { expr; } catch (...) { threw_ = true; }           \
        if (!threw_) { std::ostringstream os_; os_ << __FILE__ << ":" << __LINE__     \
            << ": expected an exception from " #expr; throw testfw::Failure{os_.str()}; } } while (0)
