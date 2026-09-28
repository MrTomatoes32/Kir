#pragma once

#include "bytecode.hpp"
#include "gc/gc.hpp"
#include "kffi.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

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

struct ObjectInstance {
    std::uint16_t classId = 0;

    std::vector<RegisterValue> fields;
};

struct ArrayInstance {
    ValueType elementType = ValueType::Int;

    std::vector<RegisterValue> elements;
};

class VM {
public:
    VM()
        : gc(*this) {
    }

    void run(
        const Bytecode& bytecode,
        const std::vector<std::string>& arguments
    );

private:
    friend class GC;

    struct Frame {
        std::vector<RegisterValue> registers;

        std::size_t instructionPointer = 0;

        std::size_t returnInstructionPointer = 0;

        std::uint8_t returnRegister = 0;

        bool hasCaller = false;
    };

    ConstantPool constantPool;

    std::vector<FunctionInfo> functions;

    std::vector<ClassInfo> classes;

    std::vector<ObjectInstance> objects;

    std::vector<ArrayInstance> arrays;

    std::vector<Frame> callStack;

    KFFI kffi;

    GC gc;

    void checkRegister(
        const Frame& frame,
        std::uint8_t index,
        const char* operation
    ) const;

    const FunctionInfo& getFunction(
        std::uint16_t functionIndex
    ) const;

    const ClassInfo& getClass(
        std::uint16_t classId
    ) const;

    ObjectInstance& getObject(
        const ObjectReference& reference
    );

    const ObjectInstance& getObject(
        const ObjectReference& reference
    ) const;

    ArrayInstance& getArray(
        const ArrayReference& reference
    );

    const ArrayInstance& getArray(
        const ArrayReference& reference
    ) const;

    std::size_t getArrayIndex(
        const RegisterValue& value,
        const char* operation
    ) const;

    void invokeExtern(
        Frame& frame,
        const Instruction& instruction,
        const FunctionInfo& function
    );

    void execute(
        Frame& frame,
        const Instruction& instruction
    );
};