#pragma once

#include "bytecode.hpp"
#include "gc/gc.hpp"
#include "kffi.hpp"
#include "runtime.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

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
    explicit VM(
        unsigned int wordSizeBits = sizeof(void*) * 8,
        std::size_t gcThreshold = 1024,
        bool gcStress = false
    )
        : wordSizeBits(wordSizeBits),
          gc(*this) {
        gc.setThreshold(gcThreshold);
        gc.setStressMode(gcStress);
    }

    void run(
        const Bytecode& bytecode,
        const std::vector<std::string>& arguments
    );
    
    const std::vector<RegisterValue>& getArrayElements(
        const ArrayReference& reference
    ) const;
    
    std::string getObjectClassName(
        const ObjectReference& reference
    ) const;

private:
    friend class GC;
    
    struct ExceptionHandler {
        std::size_t targetInstruction = 0;
        std::uint8_t exceptionRegister = 0;
    };
    
    bool executeExceptionInstruction(
        const Bytecode& bytecode,
        const Instruction& instruction
    );

    struct Frame {
        std::vector<RegisterValue> registers;

        std::vector<ExceptionHandler> exceptionHandlers;

        std::size_t instructionPointer = 0;

        std::size_t returnInstructionPointer = 0;

        std::uint8_t returnRegister = 0;

        bool hasCaller = false;
        bool returnsValue = false;
    };

    ConstantPool constantPool;

    std::vector<FunctionInfo> functions;

    std::vector<ClassInfo> classes;

    std::vector<ObjectInstance> objects;

    std::vector<ArrayInstance> arrays;

    std::vector<RegisterValue> globalValues;

    std::vector<Frame> callStack;

    KFFI kffi;

    Runtime runtime;
    
    unsigned int wordSizeBits;
    
    void checkWordSize(
        const RegisterValue& value,
        const char* operation
    ) const;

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

    void invokeRuntime(
        Frame& frame,
        const Instruction& instruction,
        const FunctionInfo& function
    );

    void execute(
        Frame& frame,
        const Instruction& instruction
    );
};