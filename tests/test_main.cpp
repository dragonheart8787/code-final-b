// Usage: elevate_tests [suite]
#include <exception>
#include <iostream>
#include <string>

#include "test_framework.hpp"

int main(int argc, char** argv) {
    const std::string filter = argc > 1 ? argv[1] : "";
    int run = 0;
    int failed = 0;
    for (const testing::TestCase& test : testing::registry()) {
        if (!filter.empty() && filter != test.suite) continue;
        ++run;
        try {
            test.body();
            std::cout << "[ PASS ] " << test.suite << "." << test.name << "\n";
        } catch (const testing::Failure& f) {
            ++failed;
            std::cout << "[ FAIL ] " << test.suite << "." << test.name << "\n         " << f.message
                      << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[ FAIL ] " << test.suite << "." << test.name
                      << "\n         exception: " << e.what() << "\n";
        }
        std::cout.flush();
    }
    std::cout << run << " tests, " << failed << " failed, " << testing::checkCount()
              << " checks\n";
    return run == 0 || failed != 0 ? 1 : 0;
}
