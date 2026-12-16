#include "kird.hpp"
#include "path.hpp"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#ifdef _WIN32

static std::string wideToUtf8(
    const wchar_t* value
) {
    if (value == nullptr) {
        return {};
    }

    const int size = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        value,
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (size == 0) {
        throw std::runtime_error(
            "Failed to convert command-line argument to UTF-8"
        );
    }

    std::string result(
        static_cast<std::size_t>(size),
        '\0'
    );

    if (
        WideCharToMultiByte(
            CP_UTF8,
            WC_ERR_INVALID_CHARS,
            value,
            -1,
            result.data(),
            size,
            nullptr,
            nullptr
        ) == 0
    ) {
        throw std::runtime_error(
            "Failed to convert command-line argument to UTF-8"
        );
    }

    result.pop_back();

    return result;
}

#endif

static int run(
    const std::vector<std::string>& arguments,
    const std::vector<std::filesystem::path>& paths
) {
    kird::Options options;

    std::vector<std::filesystem::path> files;

    bool optionsEnded = false;
    bool checkMode = false;

    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const std::string& arg = arguments[i];

        if (!optionsEnded && arg == "--") {
            optionsEnded = true;
            continue;
        }

        if (!optionsEnded) {
            if (arg == "-h" || arg == "--help") {
                kird::printHelp(arguments[0].c_str());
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

        files.push_back(paths[i]);
    }

    if (files.empty()) {
        std::cerr
            << "kird: no input files specified.\n\n";

        kird::printHelp(arguments[0].c_str());

        return 2;
    }

    std::vector<std::filesystem::path> inputFiles;

    for (const auto& file : files) {
        if (file.extension() != ".bkir") {
            continue;
        }

        std::error_code error;

        if (!std::filesystem::is_regular_file(file, error)) {
            std::cerr
                << "kird: cannot access input file: "
                << KirPath::toUtf8(file);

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

    for (const auto& file : inputFiles) {
        const int fileResult = checkMode
            ? kird::checkFile(file)
            : kird::inspectFile(file, options);

        if (fileResult != 0) {
            result = 1;
        }
    }

    return result;
}

#ifdef _WIN32

int wmain(
    int argc,
    wchar_t* argv[]
) {
    try {
        std::vector<std::string> arguments;
        std::vector<std::filesystem::path> paths;

        arguments.reserve(argc);
        paths.reserve(argc);

        for (int i = 0; i < argc; ++i) {
            arguments.push_back(
                wideToUtf8(argv[i])
            );

            paths.emplace_back(argv[i]);
        }

        return run(arguments, paths);
    }
    catch (const std::exception& error) {
        std::cerr
            << "kird: "
            << error.what()
            << '\n';

        return 1;
    }
}

#else

int main(
    int argc,
    char* argv[]
) {
    std::vector<std::string> arguments;
    std::vector<std::filesystem::path> paths;

    arguments.reserve(argc);
    paths.reserve(argc);

    for (int i = 0; i < argc; ++i) {
        arguments.emplace_back(argv[i]);

        paths.push_back(
            KirPath::fromUtf8(arguments.back())
        );
    }

    return run(arguments, paths);
}

#endif