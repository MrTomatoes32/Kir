#include "lexer.hpp"
#include "parser.hpp"
#include "bytecode.hpp"
#include "encoder.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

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

    const std::string inputPath = argv[2];

    std::ifstream file(inputPath);

    if (!file) {
        std::cerr
            << "kirc: cannot open file: "
            << inputPath
            << '\n';

        return 1;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    try {
        const std::string source =
            buffer.str();

        Lexer lexer(source);

        const std::vector<Token> tokens =
            lexer.tokenize();

        Parser parser(tokens);

        const std::unique_ptr<Program> program =
            parser.parse();

        BytecodeGenerator generator;

        const Bytecode bytecode =
            generator.generate(*program);

        std::string outputPath =
            inputPath;

        const std::size_t extension =
            outputPath.rfind(".kir");

        if (extension != std::string::npos &&
            extension + 4 == outputPath.size()) {

            outputPath.replace(
                extension,
                4,
                ".bkir"
            );
        }
        else {
            outputPath += ".bkir";
        }

        Encoder::write(
            bytecode,
            outputPath
        );

        std::cout
            << "Compiled: "
            << inputPath
            << " -> "
            << outputPath
            << '\n';

        return 0;
    }
    catch (const std::exception& error) {
        std::cerr
            << "kirc: compilation failed: "
            << error.what()
            << '\n';

        return 1;
    }
}