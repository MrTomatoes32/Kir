#pragma once

#include "opcodes.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using RegisterIndex = std::uint16_t;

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

struct ObjectReference {
    std::uint32_t index = 0;

    friend bool operator==(
        const ObjectReference& left,
        const ObjectReference& right
    ) {
        return left.index == right.index;
    }

    friend bool operator!=(
        const ObjectReference& left,
        const ObjectReference& right
    ) {
        return left.index != right.index;
    }
};

struct ArrayReference {
    std::uint32_t index = 0;

    friend bool operator==(
        const ArrayReference& left,
        const ArrayReference& right
    ) {
        return left.index == right.index;
    }

    friend bool operator!=(
        const ArrayReference& left,
        const ArrayReference& right
    ) {
        return left.index != right.index;
    }
};

struct KirSize {
    std::int64_t value;

    friend bool operator==(
        const KirSize& left,
        const KirSize& right
    ) {
        return left.value == right.value;
    }

    friend bool operator!=(
        const KirSize& left,
        const KirSize& right
    ) {
        return left.value != right.value;
    }
};

struct KirUSize {
    std::uint64_t value;

    friend bool operator==(
        const KirUSize& left,
        const KirUSize& right
    ) {
        return left.value == right.value;
    }

    friend bool operator!=(
        const KirUSize& left,
        const KirUSize& right
    ) {
        return left.value != right.value;
    }
};

using Constant = std::variant<
    std::int8_t,
    std::uint8_t,
    std::int16_t,
    std::uint16_t,
    std::int32_t,
    std::uint32_t,
    std::int64_t,
    std::uint64_t,
    KirSize,
    KirUSize,
    double,
    std::string,
    bool,
    char32_t,
    NullValue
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

    RegisterIndex dst = 0;
    RegisterIndex src1 = 0;
    RegisterIndex src2 = 0;

    std::uint16_t operand = 0;
};

enum class ValueType : std::uint8_t {
    Byte,
    UByte,
    Short,
    UShort,
    Int,
    UInt,
    Long,
    ULong,
    Size,
    USize,
    Float,
    String,
    Bool,
    Char,
    Object,
    Array
};

using RegisterValue = std::variant<
    std::int8_t,
    std::uint8_t,
    std::int16_t,
    std::uint16_t,
    std::int32_t,
    std::uint32_t,
    std::int64_t,
    std::uint64_t,
    KirSize,
    KirUSize,
    double,
    std::string,
    bool,
    char32_t,
    NullValue,
    ObjectReference,
    ArrayReference
>;

struct FunctionInfo {
    std::string name;
    std::string ownerClass;

    std::uint16_t ownerClassId = 0;
    bool hasOwnerClassId = false;

    bool isCustomPrimitiveMethod = false;

    bool isConstructor = false;

    std::uint16_t address = 0;

    std::uint8_t parameterCount = 0;
    RegisterIndex registerCount = 0;

    bool isExtern = false;
    bool isVariadic = false;
    bool isAsync = false;
    std::string externLibraryPath;

    std::vector<ValueType> parameterTypes;

    ValueType returnType = ValueType::Int;
    bool hasReturnType = false;
};

inline constexpr char moduleInitializerFunctionName[] =
    "\x01kir.module.init";

struct BytecodeImport {
    std::uint16_t functionIndex = 0;

    std::string moduleName;
    std::string functionName;

    std::string ownerClass;
    bool isConstructor = false;
};

struct GlobalVariableInfo {
    std::string name;

    std::string moduleName;

    ValueType type =
        ValueType::Int;

    bool nullable = false;

    std::string className;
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

    bool hasBaseClass = false;
    std::uint16_t baseClassId = 0;

    std::vector<FieldInfo> fields;
};

struct Bytecode {
    ConstantPool constantPool;

    std::vector<FunctionInfo> functions;

    std::vector<BytecodeImport> imports;

    std::vector<ClassInfo> classes;

    std::vector<Instruction> instructions;

    std::vector<GlobalVariableInfo> globals;
};