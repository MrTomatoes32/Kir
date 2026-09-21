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
    std::ifstream file(path);

    if (!file) {
        return "";
    }

    std::string sourceLine;

    for (int currentLine = 1; currentLine <= line; ++currentLine) {
        if (!std::getline(file, sourceLine)) {
            return "";
        }
    }

    return sourceLine;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr
            << "Usage: kirc -c <file.kir>\n";

        return 1;
    }

    if (std::string(argv[1]) != "-c") {
        std::cerr
            << "kirc: unknown option: "
            << argv[1]
            << '\n';

        return 1;
    }

    if (argc < 3) {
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

        const std::filesystem::path entryFile =
            inputPath;

        ModuleLoader loader(sourceRoot);

        Program& program =
            loader.load(entryFile);

        TypeChecker checker;

        checker.check(
            program,
            loader.getModules()
        );

        BytecodeGenerator generator;

        const Bytecode bytecode =
            generator.generate(
                program,
                loader.getModules()
            );

        std::filesystem::path outputDirectory =
            sourceRoot;

        if (!program.packageName.empty()) {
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

                const std::string component =
                    program.packageName.substr(
                        start,
                        length
                    );

                outputDirectory /=
                    component;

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

        std::filesystem::create_directories(
            outputDirectory
        );

        std::filesystem::path outputPath =
            outputDirectory /
            inputPath.filename();

        if (
            outputPath.extension() ==
            ".kir"
        ) {
            outputPath.replace_extension(
                ".bkir"
            );
        }
        else {
            outputPath += ".bkir";
        }

        Encoder::write(
            bytecode,
            outputPath.string()
        );

        std::cout
            << "Compiled: "
            << inputPath.string()
            << " -> "
            << outputPath.string()
            << '\n';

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