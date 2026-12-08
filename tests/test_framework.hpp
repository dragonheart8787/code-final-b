// Minimal test registry: no third party dependency to download.
#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace testing {

struct TestCase {
    const char* suite;
    const char* name;
    void (*body)();
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* suite, const char* name, void (*body)()) {
        registry().push_back({suite, name, body});
    }
};

struct Failure {
    std::string message;
};

inline int& checkCount() {
    static int count = 0;
    return count;
}

inline void fail(const char* file, int line, const std::string& what) {
    std::string path = file;
    const auto cut = path.find_last_of("/\\");
    if (cut != std::string::npos) path = path.substr(cut + 1);
    throw Failure{path + ":" + std::to_string(line) + ": " + what};
}

template <class A, class B>
void checkEqual(const A& a, const B& b, const char* expression, const char* file, int line) {
    ++checkCount();
    if (!(a == b)) {
        std::ostringstream os;
        os << "CHECK_EQ(" << expression << ") failed: " << a << " != " << b;
        fail(file, line, os.str());
    }
}

}  // namespace testing

#define TEST(suite, name)                                                      \
    static void test_##suite##_##name();                                       \
    static const testing::Registrar registrar_##suite##_##name(#suite, #name,  \
                                                               &test_##suite##_##name); \
    static void test_##suite##_##name()

#define CHECK(condition)                                                   \
    do {                                                                   \
        ++testing::checkCount();                                           \
        if (!(condition)) testing::fail(__FILE__, __LINE__, "CHECK(" #condition ") failed"); \
    } while (false)

#define CHECK_EQ(a, b) testing::checkEqual((a), (b), #a ", " #b, __FILE__, __LINE__)
