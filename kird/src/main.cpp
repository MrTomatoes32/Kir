#include "kird.hpp"

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    kird::Options options;
    std::string filePath;

    bool optionsEnded = false;
    bool checkMode = false;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (!optionsEnded && arg == "--") {
            optionsEnded = true;
            continue;
        }

        if (!optionsEnded) {
            if (arg == "-h" || arg == "--help") {
                kird::printHelp(argv[0]);
                return 0;
            }

            if (arg == "--check") {
                checkMode = true;
                continue;
            }

            if (arg == "--instructions") {
                options.showInstructions = true;
                continue;
            }

            if (arg == "--no-constants") {
                options.showConstants = false;
                continue;
            }

            if (arg == "--no-functions") {
                options.showFunctions = false;
                continue;
            }

            if (arg == "--no-imports") {
                options.showImports = false;
                continue;
            }

            if (arg == "--no-classes") {
                options.showClasses = false;
                continue;
            }

            if (arg == "--no-repeated-imports") {
                options.showRepeatedImports = false;
                continue;
            }

            if (!arg.empty() && arg[0] == '-') {
                std::cerr
                    << "kird: unknown option: "
                    << arg << '\n'
                    << "Use --help to see available options.\n";

                return 2;
            }
        }

        if (filePath.empty()) {
            filePath = arg;
        } else {
            std::cerr
                << "kird: only one input file is supported.\n"
                << "Use --help to see usage.\n";

            return 2;
        }
    }

    if (filePath.empty()) {
        std::cerr << "kird: no input file specified.\n\n";
        kird::printHelp(argv[0]);
        return 2;
    }

    if (checkMode) {
        return kird::checkFile(filePath);
    }

    return kird::inspectFile(filePath, options);
}