// Native half of the consistency check: executes a command script from standard
// input through the same bridge functions the web page uses. The JavaScript
// half (test/consistency.mjs) runs the same script in WebAssembly and compares
// the output line by line.
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "bridge.hpp"

namespace {

std::string oneLine(const std::string& text) {
    std::string out;
    for (char c : text) {
        if (c == '\n') {
            out += "\\n";
        } else if (c != '\r') {
            out.push_back(c);
        }
    }
    return out;
}

}  // namespace

int main() {
    std::string line;
    std::string lastSave;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::istringstream words(line);
        std::string command;
        words >> command;
        if (command == "new") {
            int mode = 0;
            std::string algorithm, scenario, rule, seed;
            words >> mode >> algorithm >> scenario >> rule >> seed;
            std::cout << "new "
                      << el_new(mode, algorithm.c_str(), scenario.c_str(), rule.c_str(),
                                seed.c_str())
                      << ' ' << el_error() << '\n';
        } else if (command == "key") {
            int key = 0;
            words >> key;
            el_key(key);
        } else if (command == "steps") {
            int count = 0;
            words >> count;
            el_steps(count);
        } else if (command == "advance") {
            double seconds = 0;
            words >> seconds;
            el_advance(seconds);
        } else if (command == "alg" || command == "scen") {
            std::string key;
            words >> key;
            std::cout << command << ' '
                      << (command == "alg" ? el_choose_algorithm(key.c_str())
                                           : el_choose_scenario(key.c_str()))
                      << '\n';
        } else if (command == "car") {
            int car = 0;
            words >> car;
            std::cout << "car " << el_toggle_elevator(car) << '\n';
        } else if (command == "hash") {
            std::cout << "hash " << el_hash() << '\n';
        } else if (command == "state") {
            std::cout << "state " << el_state() << '\n';
        } else if (command == "options") {
            std::cout << "options " << el_options() << '\n';
        } else if (command == "save") {
            lastSave = el_save();
            std::cout << "save " << oneLine(lastSave) << '\n';
        } else if (command == "reload") {
            std::cout << "reload " << el_load(lastSave.c_str()) << ' ' << el_error() << '\n';
        } else if (command == "writesave" || command == "loadfile") {
            std::string path;
            std::getline(words >> std::ws, path);
            if (command == "writesave") {
                std::ofstream(path, std::ios::binary) << el_save();
            } else {
                std::ifstream in(path, std::ios::binary);
                std::ostringstream text;
                text << in.rdbuf();
                std::cout << "loadfile " << el_load(text.str().c_str()) << ' ' << el_error()
                          << '\n';
            }
        } else if (!command.empty()) {
            std::cerr << "unknown command: " << line << '\n';
            return 2;
        }
    }
    return 0;
}
