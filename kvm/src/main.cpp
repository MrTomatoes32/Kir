#include "vm.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

static std::uint8_t readUInt8(
    std::ifstream& input
) {
    std::uint8_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static std::uint16_t readUInt16(
    std::ifstream& input
) {
    std::uint16_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static std::uint32_t readUInt32(
    std::ifstream& input
) {
    std::uint32_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static std::int64_t readInt64(
    std::ifstream& input
) {
    std::int64_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static double readDouble(
    std::ifstream& input
) {
    double value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static char32_t readChar32(
    std::ifstream& input
) {
    char32_t value;

    input.read(
        reinterpret_cast<char*>(&value),
        sizeof(value)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static bool readBool(
    std::ifstream& input
) {
    const std::uint8_t value =
        readUInt8(input);

    if (value > 1) {
        throw std::runtime_error(
            "Invalid boolean value"
        );
    }

    return value != 0;
}

static std::string readString(
    std::ifstream& input
) {
    const std::uint32_t size =
        readUInt32(input);

    std::string value(
        size,
        '\0'
    );

    input.read(
        value.data(),
        static_cast<std::streamsize>(size)
    );

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static Bytecode readBytecode(
    const std::string& path
) {
    std::ifstream input(
        path,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "cannot open file: " + path
        );
    }

    char magic[4];

    input.read(
        magic,
        sizeof(magic)
    );

    if (!input ||
        magic[0] != 'B' ||
        magic[1] != 'K' ||
        magic[2] != 'I' ||
        magic[3] != 'R') {

        throw std::runtime_error(
            "invalid BKIR file"
        );
    }

    const std::uint16_t version =
        readUInt16(input);

    if (version != 2) {
        throw std::runtime_error(
            "unsupported BKIR version"
        );
    }

    Bytecode bytecode;

    const std::uint32_t constantCount =
        readUInt32(input);

    for (std::uint32_t i = 0;
         i < constantCount;
         ++i) {

        const std::uint8_t type =
            readUInt8(input);

        if (type == 0) {
            bytecode.constantPool.add(
                readInt64(input)
            );
        }
        else if (type == 1) {
            bytecode.constantPool.add(
                readDouble(input)
            );
        }
        else if (type == 2) {
            bytecode.constantPool.add(
                readString(input)
            );
        }
        else if (type == 3) {
            bytecode.constantPool.add(
                readBool(input)
            );
        }
        else if (type == 4) {
            bytecode.constantPool.add(
                readChar32(input)
            );
        }
        else if (type == 5) {
            bytecode.constantPool.add(
                NullValue{}
            );
        }
        else if (type == 6) {
            bytecode.constantPool.add(
                readUInt8(input)
            );
        }
        else {
            throw std::runtime_error(
                "Unknown constant type"
            );
        }
    }

    const std::uint32_t functionCount =
        readUInt32(input);

    for (std::uint32_t i = 0;
         i < functionCount;
         ++i) {

        FunctionInfo function;

        function.name =
            readString(input);

        function.address =
            readUInt16(input);

        function.parameterCount =
            readUInt8(input);

        function.registerCount =
            readUInt8(input);

        bytecode.functions.push_back(
            std::move(function)
        );
    }

    const std::uint32_t instructionCount =
        readUInt32(input);

    for (std::uint32_t i = 0;
         i < instructionCount;
         ++i) {

        Instruction instruction;

        const std::uint8_t opcode =
            readUInt8(input);

        instruction.dst =
            readUInt8(input);

        instruction.src1 =
            readUInt8(input);

        instruction.src2 =
            readUInt8(input);

        instruction.operand =
            readUInt16(input);

        instruction.opcode =
            static_cast<OpCode>(opcode);

        bytecode.instructions.push_back(
            instruction
        );
    }

    return bytecode;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr
            << "Usage: kvm <file.bkir>\n";

        return 1;
    }

    const std::string path =
        argv[1];

    try {
        Bytecode bytecode =
            readBytecode(path);

        VM vm;
        vm.run(bytecode);

        return 0;
    }
    catch (const std::exception& error) {
        std::cerr
            << "kvm: "
            << error.what()
            << '\n';

        return 1;
    }
}