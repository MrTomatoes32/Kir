#pragma once

#include "bytecode.hpp"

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

using RegisterValue = std::variant<
    std::int64_t,
    double,
    std::string,
    bool,
    char32_t,
    NullValue,
    std::uint8_t,
    ObjectReference
>;

struct ObjectInstance {
    std::uint16_t classId = 0;

    std::vector<RegisterValue> fields;
};

class VM {
public:
    VM() = default;

    void run(
        const Bytecode& bytecode
    );

private:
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

    std::vector<Frame> callStack;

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

    void execute(
        Frame& frame,
        const Instruction& instruction
    );
};