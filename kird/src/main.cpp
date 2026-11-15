#include "kird.hpp"

#include <filesystem>
#include <iostream>
#include <string>
#include <system_error>
#include <vector>

int main(int argc, char* argv[]) {
    kird::Options options;
    std::vector<std::string> files;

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

        files.push_back(arg);
    }

    if (files.empty()) {
        std::cerr << "kird: no input files specified.\n\n";
        kird::printHelp(argv[0]);
        return 2;
    }

    std::vector<std::string> inputFiles;

    for (const std::string& file : files) {
        const std::filesystem::path path(file);

        if (path.extension() != ".bkir") {
            continue;
        }

        std::error_code error;

        if (!std::filesystem::is_regular_file(path, error)) {
            std::cerr
                << "kird: cannot access input file: "
                << file;

            if (error) {
                std::cerr << ": " << error.message();
            }

            std::cerr << '\n';
            continue;
        }

        inputFiles.push_back(file);
    }

    if (inputFiles.empty()) {
        std::cerr
            << "kird: no valid .bkir input files found.\n";

        return 2;
    }

    int result = 0;

    for (const std::string& file : inputFiles) {
        const int fileResult = checkMode
            ? kird::checkFile(file)
            : kird::inspectFile(file, options);

        if (fileResult != 0) {
            result = 1;
        }
    }

    return result;
}