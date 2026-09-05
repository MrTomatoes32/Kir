#pragma once

#include "bytecode.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

using RegisterValue = std::variant<
    std::int64_t,
    double,
    std::string,
    bool,
    char32_t,
    NullValue,
    std::uint8_t
>;

class VM {
public:
    VM() = default;

    void run(const Bytecode& bytecode);

private:
    struct Frame {
        std::vector<RegisterValue> registers;

        std::size_t instructionPointer = 0;
        std::size_t returnInstructionPointer = 0;

        std::uint8_t returnRegister = 0;
        bool hasCaller = false;
    };

    ConstantPool constantPool;

    std::vector<Frame> callStack;

    void checkRegister(
        const Frame& frame,
        std::uint8_t index,
        const char* operation
    ) const;

    void execute(
        Frame& frame,
        const Instruction& instruction
    );
};