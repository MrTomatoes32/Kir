#include "module.hpp"
#include "checker.hpp"
#include "bytecode.hpp"
#include "encoder.hpp"
#include "error.hpp"
#include "path.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

static constexpr const char* KIRC_VERSION = "0.1.0";

template<typename Character>
static bool matchWildcard(
    const std::basic_string<Character>& pattern,
    const std::basic_string<Character>& value
) {
    std::size_t patternIndex = 0;
    std::size_t valueIndex = 0;

    std::size_t starIndex =
        std::basic_string<Character>::npos;

    std::size_t matchIndex = 0;

    while (valueIndex < value.size()) {
        if (
            patternIndex < pattern.size() &&
            (
                pattern[patternIndex] ==
                    static_cast<Character>('?') ||
                pattern[patternIndex] == value[valueIndex]
            )
        ) {
            ++patternIndex;
            ++valueIndex;
        }
        else if (
            patternIndex < pattern.size() &&
            pattern[patternIndex] ==
                static_cast<Character>('*')
        ) {
            starIndex = patternIndex++;
            matchIndex = valueIndex;
        }
        else if (
            starIndex !=
            std::basic_string<Character>::npos
        ) {
            patternIndex = starIndex + 1;
            valueIndex = ++matchIndex;
        }
        else {
            return false;
        }
    }

    while (
        patternIndex < pattern.size() &&
        pattern[patternIndex] ==
            static_cast<Character>('*')
    ) {
        ++patternIndex;
    }

    return patternIndex == pattern.size();
}

static bool hasWildcard(
    const std::filesystem::path& path
) {
    const auto value = path.native();

    using Character =
        std::filesystem::path::value_type;

    return
        value.find(static_cast<Character>('*')) !=
            decltype(value)::npos ||
        value.find(static_cast<Character>('?')) !=
            decltype(value)::npos;
}

static std::vector<std::filesystem::path>
expandWildcardPath(
    const std::filesystem::path& pattern
) {
    namespace fs = std::filesystem;

    if (!hasWildcard(pattern)) {
        return { pattern };
    }

    std::vector<fs::path> currentPaths;

    const fs::path root = pattern.root_path();

    currentPaths.push_back(
        root.empty() ? fs::path(".") : root
    );

    for (const fs::path& component : pattern.relative_path()) {
        std::vector<fs::path> nextPaths;

        if (hasWildcard(component)) {
            for (const fs::path& base : currentPaths) {
                std::error_code error;

                if (!fs::is_directory(base, error) || error) {
                    continue;
                }

                fs::directory_iterator iterator(
                    base,
                    error
                );

                const fs::directory_iterator end;

                while (!error && iterator != end) {
                    const fs::directory_entry& entry =
                        *iterator;

                    if (matchWildcard(
                        component.native(),
                        entry.path().filename().native()
                    )) {
                        nextPaths.push_back(entry.path());
                    }

                    iterator.increment(error);
                }
            }
        }
        else {
            for (const fs::path& base : currentPaths) {
                nextPaths.push_back(base / component);
            }
        }

        currentPaths = std::move(nextPaths);

        if (currentPaths.empty()) {
            break;
        }
    }

    std::sort(
        currentPaths.begin(),
        currentPaths.end()
    );

    currentPaths.erase(
        std::unique(
            currentPaths.begin(),
            currentPaths.end()
        ),
        currentPaths.end()
    );

    return currentPaths;
}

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

    if (WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        value,
        -1,
        result.data(),
        size,
        nullptr,
        nullptr
    ) == 0) {
        throw std::runtime_error(
            "Failed to convert command-line argument to UTF-8"
        );
    }

    result.pop_back();

    return result;
}

#endif

static void printHelp() {
    std::cout
        << "Kir Compiler (kirc) "
        << KIRC_VERSION
        << "\n\n"
        << "Usage:\n"
        << "  kirc -c <file.kir> [files...]\n"
        << "  kirc -check <file.kir> [files...]\n"
        << "  kirc -v | -version\n"
        << "  kirc -h | -help\n\n"
        << "Options:\n"
        << "  -c <files...>      Compile Kir source files\n"
        << "  -check <files...>  Check sources without generating bytecode\n"
        << "  -v, -version       Show compiler version\n"
        << "  -h, -help          Show this help message\n";
}

static std::string getSourceLine(
    const std::filesystem::path& path,
    int line
) {
    std::ifstream file(path);

    if (!file) {
        return {};
    }

    std::string sourceLine;

    for (int currentLine = 1; currentLine <= line; ++currentLine) {
        if (!std::getline(file, sourceLine)) {
            return {};
        }
    }

    return sourceLine;
}

static std::filesystem::path getOutputPath(
    const std::filesystem::path& sourceRoot,
    const std::string& modulePath,
    const Program& program
) {
    std::filesystem::path outputDirectory = sourceRoot;

    if (!program.packageName.empty()) {
        std::size_t start = 0;

        while (start < program.packageName.size()) {
            const std::size_t separator =
                program.packageName.find('.', start);

            const std::size_t length =
                separator == std::string::npos
                    ? program.packageName.size() - start
                    : separator - start;

            const std::string component =
                program.packageName.substr(start, length);

            outputDirectory /= component;

            if (separator == std::string::npos) {
                break;
            }

            start = separator + 1;
        }
    }

    std::filesystem::path outputPath =
        outputDirectory /
        KirPath::fromUtf8(modulePath).filename();

    if (outputPath.extension() == ".kir") {
        outputPath.replace_extension(".bkir");
    }
    else {
        outputPath += ".bkir";
    }

    return outputPath;
}

static std::string getCanonicalModuleName(
    const Program& program,
    const std::string& modulePath
) {
    std::string moduleName;
    std::size_t start = 0;

    while (start < program.packageName.size()) {
        const std::size_t separator =
            program.packageName.find('.', start);

        const std::size_t length =
            separator == std::string::npos
                ? program.packageName.size() - start
                : separator - start;

        if (!moduleName.empty()) {
            moduleName += '/';
        }

        moduleName +=
            program.packageName.substr(start, length);

        if (separator == std::string::npos) {
            break;
        }

        start = separator + 1;
    }

    const std::string filename = KirPath::toUtf8(
        KirPath::fromUtf8(modulePath).stem()
    );

    if (filename.empty()) {
        return {};
    }

    if (!moduleName.empty()) {
        moduleName += '/';
    }

    moduleName += filename;

    return moduleName;
}

static bool compileFile(
    const std::filesystem::path& inputPath,
    const std::filesystem::path& sourceRoot,
    bool checkOnly
) {
    try {
        ModuleLoader loader(sourceRoot);

        Program& program = loader.load(inputPath);

        TypeChecker checker;

        checker.check(
            program,
            loader.getModules(),
            loader.getBinaryModules()
        );

        if (checkOnly) {
            return true;
        }

        BytecodeGenerator generator;

        for (const auto& [modulePath, module] : loader.getModules()) {
            if (module == nullptr) {
                continue;
            }

            if (
                KirPath::fromUtf8(modulePath).extension() ==
                ".bkir"
            ) {
                continue;
            }

            const std::string moduleName =
                getCanonicalModuleName(
                    *module,
                    modulePath
                );

            const Bytecode bytecode =
                generator.generate(
                    *module,
                    loader.getModules(),
                    loader.getBinaryModules(),
                    moduleName
                );

            const std::filesystem::path outputPath =
                getOutputPath(
                    sourceRoot,
                    modulePath,
                    *module
                );

            if (!outputPath.parent_path().empty()) {
                std::filesystem::create_directories(
                    outputPath.parent_path()
                );
            }

            Encoder::write(
                bytecode,
                KirPath::toUtf8(outputPath)
            );
        }

        return true;
    }
    catch (const CompilerError& error) {
        const std::string sourceLine =
            getSourceLine(inputPath, error.line());

        std::cerr
            << "kirc: "
            << (checkOnly
                    ? "check failed:\n"
                    : "compilation failed:\n")
            << formatDiagnostic(
                DiagnosticSeverity::Error,
                error.kind(),
                error.message(),
                KirPath::toUtf8(inputPath),
                sourceLine,
                error.line(),
                error.column()
            );

        return false;
    }
    catch (const std::exception& error) {
        std::cerr
            << "kirc: "
            << (checkOnly
                    ? "check failed: "
                    : "compilation failed: ")
            << KirPath::toUtf8(inputPath)
            << ": "
            << error.what()
            << '\n';

        return false;
    }
}

static int run(
    const std::vector<std::string>& arguments,
    const std::vector<std::filesystem::path>& paths
) {
    if (arguments.size() < 2) {
        printHelp();
        return 1;
    }

    const std::string& option = arguments[1];

    if (option == "-v" || option == "-version") {
        std::cout
            << "Kir Compiler \xC2\xA9 "
            << KIRC_VERSION
            << '\n';

        return 0;
    }

    if (option == "-h" || option == "-help") {
        printHelp();
        return 0;
    }

    const bool checkOnly = option == "-check";

    if (option != "-c" && !checkOnly) {
        std::cerr
            << "kirc: unknown option: "
            << option
            << "\nUse 'kirc -help' to see available options.\n";

        return 1;
    }

    if (arguments.size() < 3) {
        std::cerr << "kirc: missing input files\n";
        printHelp();
        return 1;
    }

    try {
        const std::filesystem::path sourceRoot =
            std::filesystem::current_path();

        std::vector<std::filesystem::path> inputFiles;

        for (std::size_t i = 2; i < arguments.size(); ++i) {
            const std::vector<std::filesystem::path> expandedPaths =
                expandWildcardPath(paths[i]);

            for (const auto& path : expandedPaths) {
                std::error_code error;

                if (
                    !std::filesystem::is_regular_file(path, error) ||
                    error
                ) {
                    continue;
                }

                if (path.extension() != ".kir") {
                    continue;
                }

                inputFiles.push_back(path);
            }
        }

        if (inputFiles.empty()) {
            std::cerr << "kirc: no .kir source files found\n";
            return 1;
        }

        bool success = true;

        for (const auto& inputPath : inputFiles) {
            if (!compileFile(inputPath, sourceRoot, checkOnly)) {
                success = false;
            }
        }

        return success ? 0 : 1;
    }
    catch (const std::exception& error) {
        std::cerr
            << "kirc: "
            << (checkOnly
                    ? "check failed: "
                    : "compilation failed: ")
            << error.what()
            << '\n';

        return 1;
    }
}

#ifdef _WIN32

int wmain(int argc, wchar_t* argv[]) {
    try {
        std::vector<std::string> arguments;
        std::vector<std::filesystem::path> paths;

        arguments.reserve(argc);
        paths.reserve(argc);

        for (int i = 0; i < argc; ++i) {
            arguments.push_back(wideToUtf8(argv[i]));
            paths.emplace_back(argv[i]);
        }

        return run(arguments, paths);
    }
    catch (const std::exception& error) {
        std::cerr << "kirc: " << error.what() << '\n';
        return 1;
    }
}

#else

int main(int argc, char* argv[]) {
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