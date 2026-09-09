#include "bytecode.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

std::uint16_t instructionAddress(
    std::size_t value
) {
    if (
        value >
        std::numeric_limits<std::uint16_t>::max()
    ) {
        throw std::runtime_error(
            "Instruction address limit exceeded"
        );
    }

    return static_cast<std::uint16_t>(
        value
    );
}

OpCode compoundOpcode(
    BinaryOperator operatorType
) {
    switch (operatorType) {
        case BinaryOperator::Add:
            return OpCode::ADD;

        case BinaryOperator::Subtract:
            return OpCode::SUB;

        case BinaryOperator::Multiply:
            return OpCode::MUL;

        case BinaryOperator::Divide:
            return OpCode::DIV;

        case BinaryOperator::Modulo:
            return OpCode::MOD;

        case BinaryOperator::BitAnd:
        case BinaryOperator::BitOr:
        case BinaryOperator::BitXor:
        case BinaryOperator::ShiftLeft:
        case BinaryOperator::ShiftRight:
            break;
    }

    throw std::runtime_error(
        "Unsupported compound assignment operator"
    );
}

}

Bytecode BytecodeGenerator::generate(
    const Program& program
) {
    static const std::unordered_map<std::string, std::unique_ptr<Program>> emptyModules;
    return generate(program, emptyModules);
}

