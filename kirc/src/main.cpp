#include "module.hpp"
#include "checker.hpp"
#include "bytecode.hpp"
#include "encoder.hpp"
#include "error.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

static constexpr const char* KIRC_VERSION = "0.1.0";

static void printHelp() {
    std::cout
        << "Kir Compiler (kirc) "
        << KIRC_VERSION
        << "\n\n"
        << "Usage:\n"
        << "  kirc -c <file.kir>\n"
        << "  kirc -check <file.kir>\n"
        << "  kirc -v | -version\n"
        << "  kirc -h | -help\n\n"
        << "Options:\n"
        << "  -c <file.kir>   Compile Kir source file\n"
        << "  -check <file>   Check source without generating bytecode\n"
        << "  -v, -version    Show compiler version\n"
        << "  -h, -help       Show this help message\n";
}

static std::string getSourceLine(
    const std::filesystem::path& path,
    int line
) {
    std::ifstream file(path);

    if (!file) {
        return "";
    }

    std::string sourceLine;

    for (
        int currentLine = 1;
        currentLine <= line;
        ++currentLine
    ) {
        if (!std::getline(file, sourceLine)) {
            return "";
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
        std::filesystem::path(modulePath).filename();

    if (outputPath.extension() == ".kir") {
        outputPath.replace_extension(".bkir");
    } else {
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

    while (
        start < program.packageName.size()
    ) {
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
            program.packageName.substr(
                start,
                length
            );

        if (separator == std::string::npos) {
            break;
        }

        start = separator + 1;
    }

    const std::string filename =
        std::filesystem::path(
            modulePath
        ).stem().string();

    if (filename.empty()) {
        return "";
    }

    if (!moduleName.empty()) {
        moduleName += '/';
    }

    moduleName += filename;

    return moduleName;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printHelp();
        return 1;
    }

    const std::string option = argv[1];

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

    if (argc != 3) {
        std::cerr
            << "kirc: "
            << (argc < 3
                    ? "missing input file\n"
                    : "unexpected argument\n");

        printHelp();
        return 1;
    }

    const std::filesystem::path inputPath = argv[2];

    try {
        const std::filesystem::path sourceRoot =
            std::filesystem::current_path();

        ModuleLoader loader(sourceRoot);

        Program& program = loader.load(inputPath);

        TypeChecker checker;

        checker.check(
            program,
            loader.getModules(),
            loader.getBinaryModules()
        );

        if (checkOnly) {
            return 0;
        }

        BytecodeGenerator generator;

        for (
            const auto& [modulePath, module] :
            loader.getModules()
        ) {
            if (module == nullptr) {
                continue;
            }

            if (
                std::filesystem::path(modulePath).extension() ==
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
                outputPath.string()
            );
        }

        return 0;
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
                inputPath.string(),
                sourceLine,
                error.line(),
                error.column()
            );

        return 1;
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