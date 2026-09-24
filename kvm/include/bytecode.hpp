#pragma once

#include "opcodes.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

struct NullValue {
    friend bool operator==(
        const NullValue&,
        const NullValue&
    ) {
        return true;
    }

    friend bool operator!=(
        const NullValue&,
        const NullValue&
    ) {
        return false;
    }
};

using Constant = std::variant<
    std::int64_t,
    double,
    std::string,
    bool,
    char32_t,
    NullValue,
    std::uint8_t
>;

struct ConstantPool {
    std::vector<Constant> constants;

    std::uint16_t add(
        Constant constant
    ) {
        if (
            constants.size() >= 65535
        ) {
            throw std::runtime_error(
                "Constant pool limit exceeded"
            );
        }

        constants.push_back(
            std::move(constant)
        );

        return static_cast<std::uint16_t>(
            constants.size() - 1
        );
    }
};

struct Instruction {
    OpCode opcode;

    std::uint8_t dst = 0;
    std::uint8_t src1 = 0;
    std::uint8_t src2 = 0;

    std::uint16_t operand = 0;
};

enum class ValueType : std::uint8_t {
    Int,
    Float,
    Byte,
    String,
    Bool,
    Char,
    Object,
    Array
};

struct FunctionInfo {
    std::string name;

    std::uint16_t address = 0;

    std::uint8_t parameterCount = 0;
    std::uint8_t registerCount = 0;

    bool isExtern = false;
    std::string externLibraryPath;

    std::vector<ValueType> parameterTypes;

    ValueType returnType = ValueType::Int;
    bool hasReturnType = false;
};

struct BytecodeImport {
    std::uint16_t functionIndex = 0;

    std::string moduleName;
    std::string functionName;
};

struct FieldInfo {
    std::string name;

    std::uint16_t index = 0;

    ValueType type =
        ValueType::Int;

    bool nullable = false;

    bool isArray = false;

    ValueType elementType =
        ValueType::Int;

    std::string className;

    std::string elementClassName;
};

struct ClassInfo {
    std::string name;

    std::uint16_t id = 0;

    std::vector<FieldInfo> fields;
};

struct Bytecode {
    ConstantPool constantPool;

    std::vector<FunctionInfo> functions;

    std::vector<BytecodeImport> imports;

    std::vector<ClassInfo> classes;

    std::vector<Instruction> instructions;
};