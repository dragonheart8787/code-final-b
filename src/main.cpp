// elevate: interactive terminal application.
#include <cstdio>
#include <cstring>
#include <exception>
#include <string>

#include "elevate/core/config.hpp"
#include "elevate/ui/app.hpp"

namespace {

void usage() {
    std::puts(
        "elevate [options]\n"
        "  --seed N          random seed (default 1)\n"
        "  --classic         start directly in Classic Mode\n"
        "  --load FILE       open a saved simulation\n"
        "  --save FILE       save file used by S / L (default elevate.sav)\n"
        "  --no-color        monochrome terminal\n"
        "  --smoke-test FILE scripted self test of the screens, report to FILE\n"
        "Headless experiments: use elevate_cli.");
}

}  // namespace

int main(int argc, char** argv) {
    elevate::ui::AppOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (arg == "--classic") {
            options.startClassic = true;
        } else if (arg == "--no-color") {
            options.color = false;
        } else if (arg == "--seed" && hasValue) {
            elevate::SimulationConfig parsed;
            if (!elevate::setConfigValue(parsed, "seed", argv[++i])) {
                std::fprintf(stderr, "--seed needs a non negative integer\n");
                return 2;
            }
            options.seed = parsed.seed;
        } else if (arg == "--load" && hasValue) {
            options.loadPath = argv[++i];
        } else if (arg == "--save" && hasValue) {
            options.savePath = argv[++i];
        } else if (arg == "--smoke-test" && hasValue) {
            options.smokeReport = argv[++i];
        } else {
            usage();
            return arg == "--help" || arg == "-h" ? 0 : 2;
        }
    }
    try {
        return elevate::ui::runApp(options);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "elevate: %s\n", error.what());
        return 1;
    }
}
