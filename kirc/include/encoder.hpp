#pragma once

#include "bytecode.hpp"

#include <fstream>
#include <string>

class Encoder {
public:
    static void write(
        const Bytecode& bytecode,
        const std::string& outputPath
    );

private:
    static void writeString(
        std::ofstream& output,
        const std::string& value
    );

    static void writeType(
        std::ofstream& output,
        const Type& type
    );
};