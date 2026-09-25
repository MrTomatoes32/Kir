#include "module.hpp"
#include "checker.hpp"
#include "bytecode.hpp"
#include "encoder.hpp"
#include "error.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

static std::string getSourceLine(
    const std::filesystem::path& path,
    int line
) {
    std::ifstream file(
        path
    );

    if (!file) {
        return "";
    }

    std::string sourceLine;

    for (
        int currentLine = 1;
        currentLine <= line;
        ++currentLine
    ) {
        if (
            !std::getline(
                file,
                sourceLine
            )
        ) {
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
    std::filesystem::path outputDirectory =
        sourceRoot;

    if (
        !program.packageName.empty()
    ) {
        std::size_t start = 0;

        while (
            start <
            program.packageName.size()
        ) {
            const std::size_t separator =
                program.packageName.find(
                    '.',
                    start
                );

            const std::size_t length =
                separator == std::string::npos
                    ? program.packageName.size() - start
                    : separator - start;

            outputDirectory /=
                program.packageName.substr(
                    start,
                    length
                );

            if (
                separator ==
                std::string::npos
            ) {
                break;
            }

            start =
                separator + 1;
        }
    }

    std::filesystem::path outputPath =
        outputDirectory /
        std::filesystem::path(
            modulePath
        ).filename();

    if (
        outputPath.extension() ==
        ".kir"
    ) {
        outputPath.replace_extension(
            ".bkir"
        );
    }
    else {
        outputPath +=
            ".bkir";
    }

    return outputPath;
}

int main(
    int argc,
    char* argv[]
) {
    if (
        argc < 2
    ) {
        std::cerr
            << "Usage: kirc -c <file.kir>\n";

        return 1;
    }

    if (
        std::string(
            argv[1]
        ) !=
        "-c"
    ) {
        std::cerr
            << "kirc: unknown option: "
            << argv[1]
            << '\n';

        return 1;
    }

    if (
        argc < 3
    ) {
        std::cerr
            << "kirc: missing input file\n"
            << "Usage: kirc -c <file.kir>\n";

        return 1;
    }

    const std::filesystem::path inputPath =
        argv[2];

    try {
        const std::filesystem::path sourceRoot =
            std::filesystem::current_path();

        ModuleLoader loader(
            sourceRoot
        );

        Program& program =
            loader.load(
                inputPath
            );

        TypeChecker checker;

        checker.check(
            program,
            loader.getModules(),
            loader.getModuleInfos()
        );

        BytecodeGenerator generator;

        for (
            const auto& [
                modulePath,
                module
            ] :
            loader.getModules()
        ) {
            if (
                module == nullptr
            ) {
                continue;
            }

            const Bytecode bytecode =
                generator.generate(
                    *module,
                    loader.getModules(),
                    loader.getModuleInfos()
                );

            const std::filesystem::path outputPath =
                getOutputPath(
                    loader.getSourceRoot(),
                    modulePath,
                    *module
                );

            std::filesystem::create_directories(
                outputPath.parent_path()
            );

            Encoder::write(
                bytecode,
                outputPath.string()
            );

            std::cout
                << "Compiled: "
                << modulePath
                << " -> "
                << outputPath.string()
                << '\n';
        }

        return 0;
    }
    catch (
        const CompilerError& error
    ) {
        const std::string sourceLine =
            getSourceLine(
                inputPath,
                error.line()
            );

        std::cerr
            << "kirc: compilation failed:\n"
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
    catch (
        const std::exception& error
    ) {
        std::cerr
            << "kirc: compilation failed: "
            << error.what()
            << '\n';

        return 1;
    }
}