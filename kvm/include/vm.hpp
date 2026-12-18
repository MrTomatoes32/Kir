#pragma once

#include "bytecode.hpp"
#include "gc/gc.hpp"
#include "kffi.hpp"
#include "runtime.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

struct ObjectInstance {
    std::uint16_t classId = 0;

    std::vector<RegisterValue> fields;
};

struct ArrayInstance {
    ValueType elementType = ValueType::Int;

    std::vector<RegisterValue> elements;
};

struct HeapState {
    std::recursive_mutex mutex;

    std::deque<ObjectInstance> objects;
    std::deque<ArrayInstance> arrays;

    std::vector<bool> objectAlive;
    std::vector<bool> arrayAlive;

    std::vector<bool> objectMarks;
    std::vector<bool> arrayMarks;

    std::vector<std::uint32_t> freeObjectIndices;
    std::vector<std::uint32_t> freeArrayIndices;

    std::size_t allocationsSinceGC = 0;
    std::size_t gcThreshold = 1024;

    std::size_t vmCount = 0;
};

class VM {
public:
    explicit VM(
        unsigned int wordSizeBits = sizeof(void*) * 8,
        std::size_t gcThreshold = 1024,
        bool gcStress = false,
        std::shared_ptr<HeapState> sharedHeap = nullptr
    );

    ~VM();

    void addNativeLibrarySearchPath(
        const std::string& path
    ) {
        kffi.addSearchPath(path);
    }

    VM(const VM&) = delete;
    VM& operator=(const VM&) = delete;

    void run(
        const Bytecode& bytecode,
        const std::vector<std::string>& arguments
    );

    RegisterValue runFunction(
        const Bytecode& bytecode,
        std::uint16_t functionIndex,
        const std::vector<RegisterValue>& arguments
    );

    std::uint32_t startThread(
        std::uint16_t functionIndex,
        const std::vector<RegisterValue>& arguments
    );

    void joinThread(
        std::uint32_t threadId
    );

    RegisterValue awaitThread(
        std::uint32_t threadId
    );

    void detachThread(
        std::uint32_t threadId
    );

    bool isThreadAlive(
        std::uint32_t threadId
    ) const;

    bool isThreadFinished(
        std::uint32_t threadId
    ) const;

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
        RegisterIndex exceptionRegister = 0;
    };

    struct Frame {
        std::vector<RegisterValue> registers;

        std::vector<ExceptionHandler> exceptionHandlers;

        std::size_t instructionPointer = 0;

        std::size_t returnInstructionPointer = 0;

        RegisterIndex returnRegister = 0;

        bool hasCaller = false;
        bool returnsValue = false;
    };

    struct ThreadState {
        std::thread worker;

        std::atomic<bool> finished{false};

        std::exception_ptr error;
        RegisterValue result = NullValue{};

        std::mutex mutex;

        bool joined = false;
        bool detached = false;
    };

    ConstantPool constantPool;

    std::vector<FunctionInfo> functions;

    std::vector<ClassInfo> classes;

    std::shared_ptr<HeapState> heap;

    std::vector<RegisterValue> globalValues;

    std::vector<Frame> callStack;

    KFFI kffi;

    Runtime runtime;

    unsigned int wordSizeBits;

    std::size_t gcThreshold;

    bool gcStress;

    GC gc;

    const Bytecode* activeBytecode = nullptr;

    std::shared_ptr<const Bytecode> activeBytecodeOwner;

    mutable std::mutex threadsMutex;

    std::unordered_map<
        std::uint32_t,
        std::shared_ptr<ThreadState>
    > threads;

    std::uint32_t nextThreadId = 1;

    RegisterValue runFunctionOwned(
        std::shared_ptr<const Bytecode> bytecodeOwner,
        std::uint16_t functionIndex,
        const std::vector<RegisterValue>& arguments
    );

    RegisterValue runInternal(
        const Bytecode& bytecode,
        const std::vector<std::string>& arguments,
        bool functionEntry,
        std::uint16_t functionIndex,
        const std::vector<RegisterValue>& functionArguments
    );

    void joinThreads();

    bool executeExceptionInstruction(
        const Bytecode& bytecode,
        const Instruction& instruction
    );

    void checkWordSize(
        const RegisterValue& value,
        const char* operation
    ) const;

    void checkRegister(
        const Frame& frame,
        RegisterIndex index,
        const char* operation
    ) const;

    const FunctionInfo& getFunction(
        std::uint16_t functionIndex
    ) const;

    const FunctionInfo& resolveVirtualMethod(
        const FunctionInfo& declaredFunction,
        const ObjectReference& receiver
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