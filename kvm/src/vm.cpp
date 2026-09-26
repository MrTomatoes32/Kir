#include "vm.hpp"

#include <ffi.h>

#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

void writeUtf8(
    std::ostream& output,
    char32_t value
) {
    const std::uint32_t codePoint =
        static_cast<std::uint32_t>(value);

    if (codePoint <= 0x7F) {
        output.put(
            static_cast<char>(codePoint)
        );
    }
    else if (codePoint <= 0x7FF) {
        output.put(
            static_cast<char>(
                0xC0 | (codePoint >> 6)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else if (codePoint <= 0xFFFF) {
        if (
            codePoint >= 0xD800 &&
            codePoint <= 0xDFFF
        ) {
            throw std::runtime_error(
                "Invalid Unicode code point"
            );
        }

        output.put(
            static_cast<char>(
                0xE0 | (codePoint >> 12)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else if (codePoint <= 0x10FFFF) {
        output.put(
            static_cast<char>(
                0xF0 | (codePoint >> 18)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | ((codePoint >> 12) & 0x3F)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)
            )
        );

        output.put(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)
            )
        );
    }
    else {
        throw std::runtime_error(
            "Invalid Unicode code point"
        );
    }
}

std::uint8_t checkedByteResult(
    std::int64_t value,
    const char* operation
) {
    if (
        value < 0 ||
        value > 255
    ) {
        throw std::runtime_error(
            std::string(operation) +
            " byte overflow"
        );
    }

    return static_cast<std::uint8_t>(value);
}

ValueType decodeValueType(
    std::uint16_t code
) {
    switch (code) {
        case 0:
            return ValueType::Int;

        case 1:
            return ValueType::Float;

        case 2:
            return ValueType::Byte;

        case 3:
            return ValueType::String;

        case 4:
            return ValueType::Bool;

        case 5:
            return ValueType::Char;

        case 6:
            return ValueType::Object;

        case 7:
            return ValueType::Array;

        default:
            throw std::runtime_error(
                "Invalid value type code"
            );
    }
}

ffi_type* getFFIType(
    ValueType type
) {
    switch (type) {
        case ValueType::Int:
            return &ffi_type_sint64;

        case ValueType::Float:
            return &ffi_type_double;

        case ValueType::Byte:
            return &ffi_type_uint8;

        case ValueType::String:
            return &ffi_type_pointer;

        case ValueType::Bool:
            return &ffi_type_uint8;

        case ValueType::Char:
            return &ffi_type_uint32;

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array types are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown value type"
    );
}

struct FFIArgumentStorage {
    std::vector<std::int64_t> intValues;
    std::vector<double> floatValues;
    std::vector<std::uint8_t> byteValues;
    std::vector<std::uint32_t> charValues;
    std::vector<const char*> stringValues;

    void reserve(
        std::size_t count
    ) {
        intValues.reserve(count);
        floatValues.reserve(count);
        byteValues.reserve(count);
        charValues.reserve(count);
        stringValues.reserve(count);
    }
};

void appendFFIArgument(
    ValueType type,
    RegisterValue& value,
    std::vector<ffi_type*>& argumentTypes,
    std::vector<void*>& arguments,
    FFIArgumentStorage& storage
) {
    argumentTypes.push_back(
        getFFIType(type)
    );

    switch (type) {
        case ValueType::Int: {
            const auto* argument =
                std::get_if<std::int64_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Int argument type mismatch"
                );
            }

            storage.intValues.push_back(
                *argument
            );

            arguments.push_back(
                &storage.intValues.back()
            );

            return;
        }

        case ValueType::Float: {
            const auto* argument =
                std::get_if<double>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Float argument type mismatch"
                );
            }

            storage.floatValues.push_back(
                *argument
            );

            arguments.push_back(
                &storage.floatValues.back()
            );

            return;
        }

        case ValueType::Byte: {
            const auto* argument =
                std::get_if<std::uint8_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Byte argument type mismatch"
                );
            }

            storage.byteValues.push_back(
                *argument
            );

            arguments.push_back(
                &storage.byteValues.back()
            );

            return;
        }

        case ValueType::Bool: {
            const auto* argument =
                std::get_if<bool>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Bool argument type mismatch"
                );
            }

            storage.byteValues.push_back(
                *argument
                    ? static_cast<std::uint8_t>(1)
                    : static_cast<std::uint8_t>(0)
            );

            arguments.push_back(
                &storage.byteValues.back()
            );

            return;
        }

        case ValueType::Char: {
            const auto* argument =
                std::get_if<char32_t>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern Char argument type mismatch"
                );
            }

            const std::uint32_t codePoint =
                static_cast<std::uint32_t>(
                    *argument
                );

            if (
                codePoint >
                0x10FFFF
            ) {
                throw std::runtime_error(
                    "KFFI: invalid Char value"
                );
            }

            storage.charValues.push_back(
                codePoint
            );

            arguments.push_back(
                &storage.charValues.back()
            );

            return;
        }

        case ValueType::String: {
            const auto* argument =
                std::get_if<std::string>(
                    &value
                );

            if (argument == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern String argument type mismatch"
                );
            }

            storage.stringValues.push_back(
                argument->c_str()
            );

            arguments.push_back(
                &storage.stringValues.back()
            );

            return;
        }

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array arguments are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown argument type"
    );
}

void prepareFFIReturn(
    ValueType type,
    ffi_type*& returnType,
    std::int64_t& intResult,
    double& floatResult,
    std::uint8_t& byteResult,
    std::uint32_t& charResult,
    const char*& stringResult,
    void*& result
) {
    returnType =
        getFFIType(type);

    switch (type) {
        case ValueType::Int:
            result = &intResult;
            return;

        case ValueType::Float:
            result = &floatResult;
            return;

        case ValueType::Byte:
            result = &byteResult;
            return;

        case ValueType::Bool:
            result = &byteResult;
            return;

        case ValueType::Char:
            result = &charResult;
            return;

        case ValueType::String:
            result = &stringResult;
            return;

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array return types are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown return type"
    );
}

template <typename FrameType>
void storeFFIReturn(
    ValueType type,
    FrameType& frame,
    std::uint8_t destination,
    std::int64_t intResult,
    double floatResult,
    std::uint8_t byteResult,
    std::uint32_t charResult,
    const char* stringResult
) {
    switch (type) {
        case ValueType::Int:
            frame.registers[
                destination
            ] =
                intResult;
            return;

        case ValueType::Float:
            frame.registers[
                destination
            ] =
                floatResult;
            return;

        case ValueType::Byte:
            frame.registers[
                destination
            ] =
                byteResult;
            return;

        case ValueType::Bool:
            frame.registers[
                destination
            ] =
                byteResult != 0;
            return;

        case ValueType::Char:
            frame.registers[
                destination
            ] =
                static_cast<char32_t>(
                    charResult
                );
            return;

        case ValueType::String:
            if (stringResult == nullptr) {
                throw std::runtime_error(
                    "KFFI: extern String function returned null"
                );
            }

            frame.registers[
                destination
            ] =
                std::string(
                    stringResult
                );

            return;

        case ValueType::Object:
        case ValueType::Array:
            throw std::runtime_error(
                "KFFI: object and array return types are not supported"
            );
    }

    throw std::runtime_error(
        "KFFI: unknown return type"
    );
}

}

void VM::checkRegister(
    const Frame& frame,
    std::uint8_t index,
    const char* operation
) const {
    if (
        index >= frame.registers.size()
    ) {
        throw std::runtime_error(
            std::string(operation) +
            " register out of range"
        );
    }
}

const FunctionInfo& VM::getFunction(
    std::uint16_t functionIndex
) const {
    if (
        functionIndex >= functions.size()
    ) {
        throw std::runtime_error(
            "Function index out of range"
        );
    }

    const FunctionInfo& function =
        functions[functionIndex];

    if (
        !function.isExtern &&
        function.registerCount <
        function.parameterCount
    ) {
        throw std::runtime_error(
            "Function register count is smaller than parameter count"
        );
    }

    return function;
}

const ClassInfo& VM::getClass(
    std::uint16_t classId
) const {
    if (
        classId >= classes.size()
    ) {
        throw std::runtime_error(
            "Class index out of range"
        );
    }

    const ClassInfo& classInfo =
        classes[classId];

    if (
        classInfo.id != classId
    ) {
        throw std::runtime_error(
            "Invalid class id"
        );
    }

    return classInfo;
}

ObjectInstance& VM::getObject(
    const ObjectReference& reference
) {
    if (
        reference.index >= objects.size()
    ) {
        throw std::runtime_error(
            "Object reference out of range"
        );
    }

    return objects[
        reference.index
    ];
}

const ObjectInstance& VM::getObject(
    const ObjectReference& reference
) const {
    if (
        reference.index >= objects.size()
    ) {
        throw std::runtime_error(
            "Object reference out of range"
        );
    }

    return objects[
        reference.index
    ];
}

ArrayInstance& VM::getArray(
    const ArrayReference& reference
) {
    if (
        reference.index >= arrays.size()
    ) {
        throw std::runtime_error(
            "Array reference out of range"
        );
    }

    return arrays[
        reference.index
    ];
}

const ArrayInstance& VM::getArray(
    const ArrayReference& reference
) const {
    if (
        reference.index >= arrays.size()
    ) {
        throw std::runtime_error(
            "Array reference out of range"
        );
    }

    return arrays[
        reference.index
    ];
}

std::size_t VM::getArrayIndex(
    const RegisterValue& value,
    const char* operation
) const {
    if (
        const auto* integer =
            std::get_if<std::int64_t>(&value)
    ) {
        if (*integer < 0) {
            throw std::runtime_error(
                std::string(operation) +
                " index cannot be negative"
            );
        }

        return static_cast<std::size_t>(
            *integer
        );
    }

    if (
        const auto* byte =
            std::get_if<std::uint8_t>(&value)
    ) {
        return static_cast<std::size_t>(
            *byte
        );
    }

    throw std::runtime_error(
        std::string(operation) +
        " index must be an integer"
    );
}

void VM::invokeExtern(
    Frame& frame,
    const Instruction& instruction,
    const FunctionInfo& function
) {
    if (!function.isExtern) {
        throw std::runtime_error(
            "KFFI: function is not extern"
        );
    }

    if (
        function.parameterTypes.size() !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "KFFI: function parameter metadata mismatch"
        );
    }

    checkRegister(
        frame,
        instruction.dst,
        "CALL destination"
    );

    if (
        instruction.src2 > 0 &&
        static_cast<std::size_t>(
            instruction.src1
        ) +
        instruction.src2 >
        frame.registers.size()
    ) {
        throw std::runtime_error(
            "Function argument register out of range"
        );
    }

    if (
        instruction.src2 !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "KFFI: extern argument count mismatch"
        );
    }

    std::vector<ffi_type*> argumentTypes;
    std::vector<void*> arguments;

    FFIArgumentStorage storage;

    argumentTypes.reserve(
        function.parameterCount
    );

    arguments.reserve(
        function.parameterCount
    );

    storage.reserve(
        function.parameterCount
    );

    for (
        std::size_t i = 0;
        i < function.parameterCount;
        ++i
    ) {
        appendFFIArgument(
            function.parameterTypes[i],
            frame.registers[
                instruction.src1 + i
            ],
            argumentTypes,
            arguments,
            storage
        );
    }

    ffi_type* returnType =
        &ffi_type_void;

    std::int64_t intResult = 0;
    double floatResult = 0.0;
    std::uint8_t byteResult = 0;
    std::uint32_t charResult = 0;
    const char* stringResult = nullptr;

    void* result = nullptr;

    if (function.hasReturnType) {
        prepareFFIReturn(
            function.returnType,
            returnType,
            intResult,
            floatResult,
            byteResult,
            charResult,
            stringResult,
            result
        );
    }

    kffi.invoke(
        function,
        returnType,
        argumentTypes,
        arguments.empty()
            ? nullptr
            : arguments.data(),
        result
    );

    if (!function.hasReturnType) {
        frame.registers[
            instruction.dst
        ] =
            NullValue{};

        return;
    }

    storeFFIReturn(
        function.returnType,
        frame,
        instruction.dst,
        intResult,
        floatResult,
        byteResult,
        charResult,
        stringResult
    );
}

void VM::run(
    const Bytecode& bytecode,
    const std::vector<std::string>& arguments
) {
    constantPool =
        bytecode.constantPool;

    functions =
        bytecode.functions;

    classes =
        bytecode.classes;

    objects.clear();
    arrays.clear();
    callStack.clear();

    const FunctionInfo* mainFunction =
        nullptr;

    for (
        const FunctionInfo& function :
        functions
    ) {
        if (
            function.name == "main"
        ) {
            if (
                mainFunction != nullptr
            ) {
                throw std::runtime_error(
                    "Multiple entry points named 'main'"
                );
            }

            mainFunction =
                &function;
        }
    }

    if (mainFunction == nullptr) {
        throw std::runtime_error(
            "RuntimeError: entry point 'main' not found"
        );
    }

    if (
        mainFunction->parameterCount > 1
    ) {
        throw std::runtime_error(
            "RuntimeError: entry point 'main' accepts at most one parameter"
        );
    }

    if (
        mainFunction->registerCount == 0
    ) {
        throw std::runtime_error(
            "RuntimeError: entry point 'main' has zero registers"
        );
    }

    if (
        mainFunction->address >=
        bytecode.instructions.size()
    ) {
        throw std::runtime_error(
            "RuntimeError: entry point 'main' address out of range"
        );
    }

    Frame mainFrame;

    mainFrame.registers.resize(
        mainFunction->registerCount
    );

    if (
        mainFunction->parameterCount == 1
    ) {
        if (
            arrays.size() >
            std::numeric_limits<
                std::uint32_t
            >::max()
        ) {
            throw std::runtime_error(
                "Array heap limit exceeded"
            );
        }

        ArrayInstance argumentArray;

        argumentArray.elementType =
            ValueType::String;

        try {
            argumentArray.elements.reserve(
                arguments.size()
            );

            for (
                const std::string& argument :
                arguments
            ) {
                argumentArray.elements.push_back(
                    argument
                );
            }
        }
        catch (const std::length_error&) {
            throw std::runtime_error(
                "main arguments exceed VM limit"
            );
        }
        catch (const std::bad_alloc&) {
            throw std::runtime_error(
                "Failed to allocate main arguments"
            );
        }

        const std::uint32_t arrayIndex =
            static_cast<std::uint32_t>(
                arrays.size()
            );

        arrays.push_back(
            std::move(argumentArray)
        );

        mainFrame.registers[0] =
            ArrayReference{
                arrayIndex
            };
    }

    mainFrame.instructionPointer =
        mainFunction->address;

    mainFrame.returnInstructionPointer = 0;
    mainFrame.returnRegister = 0;
    mainFrame.hasCaller = false;

    callStack.push_back(
        std::move(mainFrame)
    );

    while (!callStack.empty()) {
        Frame& frame =
            callStack.back();

        if (
            frame.instructionPointer >=
            bytecode.instructions.size()
        ) {
            if (!frame.hasCaller) {
                break;
            }

            throw std::runtime_error(
                "Function reached invalid instruction address"
            );
        }

        const Instruction& instruction =
            bytecode.instructions[
                frame.instructionPointer
            ];

        if (
            instruction.opcode ==
            OpCode::JUMP
        ) {
            if (
                instruction.operand >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "JUMP target out of range"
                );
            }

            frame.instructionPointer =
                instruction.operand;

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::JUMP_IF_FALSE
        ) {
            checkRegister(
                frame,
                instruction.src1,
                "JUMP_IF_FALSE"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            const bool* condition =
                std::get_if<bool>(&value);

            if (!condition) {
                throw std::runtime_error(
                    "JUMP_IF_FALSE requires a boolean register"
                );
            }

            if (*condition) {
                ++frame.instructionPointer;
                continue;
            }

            if (
                instruction.operand >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "JUMP_IF_FALSE target out of range"
                );
            }

            frame.instructionPointer =
                instruction.operand;

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::CALL
        ) {
            const FunctionInfo& function =
                getFunction(instruction.operand);

            if (
                instruction.src2 !=
                function.parameterCount
            ) {
                throw std::runtime_error(
                    "Function argument count mismatch"
                );
            }

            if (
                function.isExtern
            ) {
                invokeExtern(
                    frame,
                    instruction,
                    function
                );

                ++frame.instructionPointer;

                continue;
            }

            if (
                function.address >=
                bytecode.instructions.size()
            ) {
                throw std::runtime_error(
                    "Function address out of range"
                );
            }

            if (
                instruction.src2 > 0 &&
                static_cast<std::size_t>(
                    instruction.src1
                ) +
                instruction.src2 >
                frame.registers.size()
            ) {
                throw std::runtime_error(
                    "Function argument register out of range"
                );
            }

            checkRegister(
                frame,
                instruction.dst,
                "CALL destination"
            );

            Frame newFrame;

            newFrame.registers.resize(
                function.registerCount
            );

            newFrame.instructionPointer =
                function.address;

            newFrame.returnInstructionPointer =
                frame.instructionPointer + 1;

            newFrame.returnRegister =
                instruction.dst;

            newFrame.hasCaller = true;

            for (
                std::size_t i = 0;
                i < function.parameterCount;
                ++i
            ) {
                newFrame.registers[i] =
                    frame.registers[
                        instruction.src1 + i
                    ];
            }

            callStack.push_back(
                std::move(newFrame)
            );

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::RETURN
        ) {
            checkRegister(
                frame,
                instruction.src1,
                "RETURN"
            );

            const RegisterValue returnValue =
                frame.registers[
                    instruction.src1
                ];

            if (!frame.hasCaller) {
                callStack.pop_back();
                break;
            }

            const std::uint8_t returnRegister =
                frame.returnRegister;

            const std::size_t returnInstructionPointer =
                frame.returnInstructionPointer;

            callStack.pop_back();

            if (callStack.empty()) {
                throw std::runtime_error(
                    "Invalid call stack state"
                );
            }

            Frame& caller =
                callStack.back();

            checkRegister(
                caller,
                returnRegister,
                "RETURN destination"
            );

            caller.registers[
                returnRegister
            ] =
                returnValue;

            caller.instructionPointer =
                returnInstructionPointer;

            continue;
        }

        if (
            instruction.opcode ==
            OpCode::HALT
        ) {
            break;
        }

        execute(
            frame,
            instruction
        );

        ++frame.instructionPointer;
    }
}

void VM::execute(
    Frame& frame,
    const Instruction& instruction
) {
    switch (instruction.opcode) {
        case OpCode::NOP:
            break;

        case OpCode::LOAD_CONST: {
            if (
                instruction.operand >=
                constantPool.constants.size()
            ) {
                throw std::runtime_error(
                    "Constant pool index out of range"
                );
            }

            checkRegister(
                frame,
                instruction.dst,
                "LOAD_CONST destination"
            );

            const Constant& constant =
                constantPool.constants[
                    instruction.operand
                ];

            if (
                std::holds_alternative<
                    std::int64_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::int64_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<double>(
                    constant
                )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<double>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    std::string
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::string>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<bool>(
                    constant
                )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<bool>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<char32_t>(
                    constant
                )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<char32_t>(
                        constant
                    );
            }
            else if (
                std::holds_alternative<
                    NullValue
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    NullValue{};
            }
            else if (
                std::holds_alternative<
                    std::uint8_t
                >(constant)
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    std::get<std::uint8_t>(
                        constant
                    );
            }
            else {
                throw std::runtime_error(
                    "Unknown constant type"
                );
            }

            break;
        }

        case OpCode::MOVE:
            checkRegister(
                frame,
                instruction.dst,
                "MOVE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "MOVE source"
            );

            frame.registers[
                instruction.dst
            ] =
                frame.registers[
                    instruction.src1
                ];

            break;

        case OpCode::ADD: {
            checkRegister(
                frame,
                instruction.dst,
                "ADD destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "ADD left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "ADD right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "ADD requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::int64_t>(
                        static_cast<std::uint64_t>(
                            *left
                        ) +
                        static_cast<std::uint64_t>(
                            *right
                        )
                    );
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "ADD requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left + *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "ADD requires matching numeric types"
                    );
                }

                const std::int64_t result =
                    static_cast<std::int64_t>(*left) +
                    static_cast<std::int64_t>(*right);

                frame.registers[
                    instruction.dst
                ] =
                    checkedByteResult(
                        result,
                        "ADD"
                    );
            }
            else {
                throw std::runtime_error(
                    "ADD requires numeric registers"
                );
            }

            break;
        }

        case OpCode::SUB: {
            checkRegister(
                frame,
                instruction.dst,
                "SUB destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SUB left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SUB right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "SUB requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::int64_t>(
                        static_cast<std::uint64_t>(
                            *left
                        ) -
                        static_cast<std::uint64_t>(
                            *right
                        )
                    );
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "SUB requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left - *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "SUB requires matching numeric types"
                    );
                }

                const std::int64_t result =
                    static_cast<std::int64_t>(*left) -
                    static_cast<std::int64_t>(*right);

                frame.registers[
                    instruction.dst
                ] =
                    checkedByteResult(
                        result,
                        "SUB"
                    );
            }
            else {
                throw std::runtime_error(
                    "SUB requires numeric registers"
                );
            }

            break;
        }

        case OpCode::MUL: {
            checkRegister(
                frame,
                instruction.dst,
                "MUL destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "MUL left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "MUL right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "MUL requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::int64_t>(
                        static_cast<std::uint64_t>(
                            *left
                        ) *
                        static_cast<std::uint64_t>(
                            *right
                        )
                    );
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "MUL requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left * *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "MUL requires matching numeric types"
                    );
                }

                const std::int64_t result =
                    static_cast<std::int64_t>(*left) *
                    static_cast<std::int64_t>(*right);

                frame.registers[
                    instruction.dst
                ] =
                    checkedByteResult(
                        result,
                        "MUL"
                    );
            }
            else {
                throw std::runtime_error(
                    "MUL requires numeric registers"
                );
            }

            break;
        }

        case OpCode::DIV: {
            checkRegister(
                frame,
                instruction.dst,
                "DIV destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "DIV left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "DIV right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "DIV requires matching numeric types"
                    );
                }

                if (*right == 0) {
                    throw std::runtime_error(
                        "Division by zero"
                    );
                }

                if (
                    *left ==
                        std::numeric_limits<
                            std::int64_t
                        >::min() &&
                    *right == -1
                ) {
                    frame.registers[
                        instruction.dst
                    ] =
                        std::numeric_limits<
                            std::int64_t
                        >::min();
                }
                else {
                    frame.registers[
                        instruction.dst
                    ] =
                        *left / *right;
                }
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "DIV requires matching numeric types"
                    );
                }

                if (*right == 0.0) {
                    throw std::runtime_error(
                        "Division by zero"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left / *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "DIV requires matching numeric types"
                    );
                }

                if (*right == 0) {
                    throw std::runtime_error(
                        "Division by zero"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        *left / *right
                    );
            }
            else {
                throw std::runtime_error(
                    "DIV requires numeric registers"
                );
            }

            break;
        }

        case OpCode::MOD: {
            checkRegister(
                frame,
                instruction.dst,
                "MOD destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "MOD left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "MOD right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "MOD requires matching integer types"
                    );
                }

                if (*right == 0) {
                    throw std::runtime_error(
                        "Modulo by zero"
                    );
                }

                if (
                    *left ==
                        std::numeric_limits<
                            std::int64_t
                        >::min() &&
                    *right == -1
                ) {
                    frame.registers[
                        instruction.dst
                    ] =
                        static_cast<std::int64_t>(0);
                }
                else {
                    frame.registers[
                        instruction.dst
                    ] =
                        *left % *right;
                }
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "MOD requires matching integer types"
                    );
                }

                if (*right == 0) {
                    throw std::runtime_error(
                        "Modulo by zero"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        *left % *right
                    );
            }
            else {
                throw std::runtime_error(
                    "MOD requires integer registers"
                );
            }

            break;
        }

        case OpCode::BIT_AND: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_AND destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_AND left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "BIT_AND right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "BIT_AND requires matching integer types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left & *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "BIT_AND requires matching integer types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        *left & *right
                    );
            }
            else {
                throw std::runtime_error(
                    "BIT_AND requires integer registers"
                );
            }

            break;
        }

        case OpCode::BIT_OR: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_OR destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_OR left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "BIT_OR right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "BIT_OR requires matching integer types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left | *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "BIT_OR requires matching integer types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        *left | *right
                    );
            }
            else {
                throw std::runtime_error(
                    "BIT_OR requires integer registers"
                );
            }

            break;
        }

        case OpCode::BIT_XOR: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_XOR destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_XOR left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "BIT_XOR right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "BIT_XOR requires matching integer types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left ^ *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "BIT_XOR requires matching integer types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        *left ^ *right
                    );
            }
            else {
                throw std::runtime_error(
                    "BIT_XOR requires integer registers"
                );
            }

            break;
        }

        case OpCode::BIT_NOT: {
            checkRegister(
                frame,
                instruction.dst,
                "BIT_NOT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "BIT_NOT operand"
            );

            if (
                auto* value =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    ~*value;
            }
            else if (
                auto* value =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        ~*value
                    );
            }
            else {
                throw std::runtime_error(
                    "BIT_NOT requires an integer register"
                );
            }

            break;
        }

        case OpCode::NEGATE: {
            checkRegister(
                frame,
                instruction.dst,
                "NEGATE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NEGATE operand"
            );

            if (
                auto* value =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::int64_t>(
                        static_cast<std::uint64_t>(
                            0
                        ) -
                        static_cast<std::uint64_t>(
                            *value
                        )
                    );
            }
            else if (
                auto* value =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    -*value;
            }
            else {
                throw std::runtime_error(
                    "NEGATE requires a numeric register"
                );
            }

            break;
        }

        case OpCode::SHIFT_LEFT: {
            checkRegister(
                frame,
                instruction.dst,
                "SHIFT_LEFT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SHIFT_LEFT left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SHIFT_LEFT right operand"
            );

            std::uint64_t shift = 0;

            if (
                const auto* value =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    )
            ) {
                if (
                    *value < 0 ||
                    *value > 63
                ) {
                    throw std::runtime_error(
                        "SHIFT_LEFT shift count out of range"
                    );
                }

                shift =
                    static_cast<std::uint64_t>(
                        *value
                    );
            }
            else if (
                const auto* value =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    )
            ) {
                if (*value > 63) {
                    throw std::runtime_error(
                        "SHIFT_LEFT shift count out of range"
                    );
                }

                shift =
                    static_cast<std::uint64_t>(
                        *value
                    );
            }
            else {
                throw std::runtime_error(
                    "SHIFT_LEFT requires integer shift count"
                );
            }

            if (
                auto* value =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::int64_t>(
                        static_cast<std::uint64_t>(
                            *value
                        ) << shift
                    );
            }
            else if (
                auto* value =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                const std::uint64_t result =
                    static_cast<std::uint64_t>(
                        *value
                    ) << shift;

                if (result > 255) {
                    throw std::runtime_error(
                        "SHIFT_LEFT byte overflow"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        result
                    );
            }
            else {
                throw std::runtime_error(
                    "SHIFT_LEFT requires integer registers"
                );
            }

            break;
        }

        case OpCode::SHIFT_RIGHT: {
            checkRegister(
                frame,
                instruction.dst,
                "SHIFT_RIGHT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SHIFT_RIGHT left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SHIFT_RIGHT right operand"
            );

            std::uint64_t shift = 0;

            if (
                const auto* value =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    )
            ) {
                if (
                    *value < 0 ||
                    *value > 63
                ) {
                    throw std::runtime_error(
                        "SHIFT_RIGHT shift count out of range"
                    );
                }

                shift =
                    static_cast<std::uint64_t>(
                        *value
                    );
            }
            else if (
                const auto* value =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    )
            ) {
                if (*value > 63) {
                    throw std::runtime_error(
                        "SHIFT_RIGHT shift count out of range"
                    );
                }

                shift =
                    static_cast<std::uint64_t>(
                        *value
                    );
            }
            else {
                throw std::runtime_error(
                    "SHIFT_RIGHT requires integer shift count"
                );
            }

            if (
                auto* value =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    *value >> shift;
            }
            else if (
                auto* value =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                frame.registers[
                    instruction.dst
                ] =
                    static_cast<std::uint8_t>(
                        *value >> shift
                    );
            }
            else {
                throw std::runtime_error(
                    "SHIFT_RIGHT requires integer registers"
                );
            }

            break;
        }

        case OpCode::EQ: {
            checkRegister(
                frame,
                instruction.dst,
                "EQ destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "EQ left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "EQ right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            bool result = false;

            if (
                left.index() ==
                right.index()
            ) {
                result =
                    std::visit(
                        [](const auto& a,
                           const auto& b) {
                            using A =
                                std::decay_t<
                                    decltype(a)
                                >;

                            using B =
                                std::decay_t<
                                    decltype(b)
                                >;

                            if constexpr (
                                std::is_same_v<A, B>
                            ) {
                                return a == b;
                            }
                            else {
                                return false;
                            }
                        },
                        left,
                        right
                    );
            }

            frame.registers[
                instruction.dst
            ] =
                result;

            break;
        }

        case OpCode::NE: {
            checkRegister(
                frame,
                instruction.dst,
                "NE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NE left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "NE right operand"
            );

            const RegisterValue& left =
                frame.registers[
                    instruction.src1
                ];

            const RegisterValue& right =
                frame.registers[
                    instruction.src2
                ];

            bool result = true;

            if (
                left.index() ==
                right.index()
            ) {
                result =
                    std::visit(
                        [](const auto& a,
                           const auto& b) {
                            using A =
                                std::decay_t<
                                    decltype(a)
                                >;

                            using B =
                                std::decay_t<
                                    decltype(b)
                                >;

                            if constexpr (
                                std::is_same_v<A, B>
                            ) {
                                return a != b;
                            }
                            else {
                                return true;
                            }
                        },
                        left,
                        right
                    );
            }

            frame.registers[
                instruction.dst
            ] =
                result;

            break;
        }

        case OpCode::LT: {
            checkRegister(
                frame,
                instruction.dst,
                "LT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "LT left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "LT right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "LT requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left < *right;
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "LT requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left < *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "LT requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left < *right;
            }
            else {
                throw std::runtime_error(
                    "LT requires numeric registers"
                );
            }

            break;
        }

        case OpCode::GT: {
            checkRegister(
                frame,
                instruction.dst,
                "GT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "GT left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "GT right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "GT requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left > *right;
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "GT requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left > *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "GT requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left > *right;
            }
            else {
                throw std::runtime_error(
                    "GT requires numeric registers"
                );
            }

            break;
        }

        case OpCode::LE: {
            checkRegister(
                frame,
                instruction.dst,
                "LE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "LE left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "LE right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "LE requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left <= *right;
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "LE requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left <= *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "LE requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left <= *right;
            }
            else {
                throw std::runtime_error(
                    "LE requires numeric registers"
                );
            }

            break;
        }

        case OpCode::GE: {
            checkRegister(
                frame,
                instruction.dst,
                "GE destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "GE left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "GE right operand"
            );

            if (
                auto* left =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::int64_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "GE requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left >= *right;
            }
            else if (
                auto* left =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<double>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "GE requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left >= *right;
            }
            else if (
                auto* left =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src1
                        ]
                    )
            ) {
                auto* right =
                    std::get_if<std::uint8_t>(
                        &frame.registers[
                            instruction.src2
                        ]
                    );

                if (!right) {
                    throw std::runtime_error(
                        "GE requires matching numeric types"
                    );
                }

                frame.registers[
                    instruction.dst
                ] =
                    *left >= *right;
            }
            else {
                throw std::runtime_error(
                    "GE requires numeric registers"
                );
            }

            break;
        }

        case OpCode::NOT: {
            checkRegister(
                frame,
                instruction.dst,
                "NOT destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NOT operand"
            );

            auto* value =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src1
                    ]
                );

            if (!value) {
                throw std::runtime_error(
                    "NOT requires a boolean register"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                !*value;

            break;
        }

        case OpCode::AND: {
            checkRegister(
                frame,
                instruction.dst,
                "AND destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "AND left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "AND right operand"
            );

            auto* left =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src1
                    ]
                );

            auto* right =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src2
                    ]
                );

            if (!left || !right) {
                throw std::runtime_error(
                    "AND requires boolean registers"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                *left && *right;

            break;
        }

        case OpCode::OR: {
            checkRegister(
                frame,
                instruction.dst,
                "OR destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "OR left operand"
            );

            checkRegister(
                frame,
                instruction.src2,
                "OR right operand"
            );

            auto* left =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src1
                    ]
                );

            auto* right =
                std::get_if<bool>(
                    &frame.registers[
                        instruction.src2
                    ]
                );

            if (!left || !right) {
                throw std::runtime_error(
                    "OR requires boolean registers"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                *left || *right;

            break;
        }

        case OpCode::IS: {
            checkRegister(
                frame,
                instruction.dst,
                "IS destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "IS operand"
            );

            const ValueType type =
                decodeValueType(
                    instruction.operand
                );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            bool result = false;

            switch (type) {
                case ValueType::Int:
                    result =
                        std::holds_alternative<
                            std::int64_t
                        >(value);
                    break;

                case ValueType::Float:
                    result =
                        std::holds_alternative<double>(
                            value
                        );
                    break;

                case ValueType::Byte:
                    result =
                        std::holds_alternative<
                            std::uint8_t
                        >(value);
                    break;

                case ValueType::String:
                    result =
                        std::holds_alternative<
                            std::string
                        >(value);
                    break;

                case ValueType::Bool:
                    result =
                        std::holds_alternative<bool>(
                            value
                        );
                    break;

                case ValueType::Char:
                    result =
                        std::holds_alternative<char32_t>(
                            value
                        );
                    break;

                case ValueType::Object:
                    result =
                        std::holds_alternative<
                            ObjectReference
                        >(value);
                    break;

                case ValueType::Array:
                    result =
                        std::holds_alternative<
                            ArrayReference
                        >(value);
                    break;
            }

            frame.registers[
                instruction.dst
            ] =
                result;

            break;
        }

        case OpCode::PRINTLN: {
            checkRegister(
                frame,
                instruction.dst,
                "PRINTLN"
            );

            std::visit(
                [this](const auto& value) {
                    using T =
                        std::decay_t<
                            decltype(value)
                        >;

                    if constexpr (
                        std::is_same_v<T, bool>
                    ) {
                        std::cout
                            << (
                                value
                                    ? "true"
                                    : "false"
                            )
                            << '\n';
                    }
                    else if constexpr (
                        std::is_same_v<T, char32_t>
                    ) {
                        writeUtf8(
                            std::cout,
                            value
                        );

                        std::cout
                            << '\n';
                    }
                    else if constexpr (
                        std::is_same_v<T, NullValue>
                    ) {
                        std::cout
                            << "null"
                            << '\n';
                    }
                    else if constexpr (
                        std::is_same_v<
                            T,
                            std::uint8_t
                        >
                    ) {
                        std::cout
                            << static_cast<
                                unsigned int
                            >(value)
                            << '\n';
                    }
                    else if constexpr (
                        std::is_same_v<
                            T,
                            ObjectReference
                        >
                    ) {
                        if (
                            value.index >=
                            objects.size()
                        ) {
                            throw std::runtime_error(
                                "Object reference out of range"
                            );
                        }

                        const ObjectInstance& object =
                            objects[
                                value.index
                            ];

                        const ClassInfo& classInfo =
                            getClass(
                                object.classId
                            );

                        std::cout
                            << "<"
                            << classInfo.name
                            << "#"
                            << value.index
                            << ">"
                            << '\n';
                    }
                    else if constexpr (
                        std::is_same_v<
                            T,
                            ArrayReference
                        >
                    ) {
                        if (
                            value.index >=
                            arrays.size()
                        ) {
                            throw std::runtime_error(
                                "Array reference out of range"
                            );
                        }

                        const ArrayInstance& array =
                            arrays[
                                value.index
                            ];

                        std::cout
                            << "<array#"
                            << value.index
                            << ", "
                            << array.elements.size()
                            << ">"
                            << '\n';
                    }
                    else {
                        std::cout
                            << value
                            << '\n';
                    }
                },
                frame.registers[
                    instruction.dst
                ]
            );

            break;
        }

        case OpCode::NEW_OBJECT: {
            checkRegister(
                frame,
                instruction.dst,
                "NEW_OBJECT destination"
            );

            const ClassInfo& classInfo =
                getClass(
                    instruction.operand
                );

            const std::uint32_t objectIndex =
                gc.allocateObject(
                    classInfo.id
                );

            frame.registers[
                instruction.dst
            ] =
                ObjectReference{
                    objectIndex
                };

            break;
        }

        case OpCode::GET_FIELD: {
            checkRegister(
                frame,
                instruction.dst,
                "GET_FIELD destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "GET_FIELD object"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            const ObjectReference* reference =
                std::get_if<ObjectReference>(
                    &value
                );

            if (!reference) {
                throw std::runtime_error(
                    "GET_FIELD requires an object reference"
                );
            }

            const ObjectInstance& object =
                getObject(*reference);

            const ClassInfo& classInfo =
                getClass(object.classId);

            if (
                instruction.operand >=
                classInfo.fields.size()
            ) {
                throw std::runtime_error(
                    "GET_FIELD field index out of range"
                );
            }

            if (
                instruction.operand >=
                object.fields.size()
            ) {
                throw std::runtime_error(
                    "GET_FIELD object field index out of range"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                object.fields[
                    instruction.operand
                ];

            break;
        }

        case OpCode::SET_FIELD: {
            checkRegister(
                frame,
                instruction.src1,
                "SET_FIELD object"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SET_FIELD value"
            );

            const RegisterValue& value =
                frame.registers[
                    instruction.src1
                ];

            const ObjectReference* reference =
                std::get_if<ObjectReference>(
                    &value
                );

            if (!reference) {
                throw std::runtime_error(
                    "SET_FIELD requires an object reference"
                );
            }

            ObjectInstance& object =
                getObject(*reference);

            const ClassInfo& classInfo =
                getClass(
                    object.classId
                );

            if (
                instruction.operand >=
                classInfo.fields.size()
            ) {
                throw std::runtime_error(
                    "SET_FIELD field index out of range"
                );
            }

            if (
                instruction.operand >=
                object.fields.size()
            ) {
                throw std::runtime_error(
                    "SET_FIELD object field index out of range"
                );
            }

            object.fields[
                instruction.operand
            ] =
                frame.registers[
                    instruction.src2
                ];

            break;
        }

        case OpCode::NEW_ARRAY: {
            checkRegister(
                frame,
                instruction.dst,
                "NEW_ARRAY destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "NEW_ARRAY length"
            );

            const RegisterValue& lengthValue =
                frame.registers[
                    instruction.src1
                ];

            std::size_t length = 0;

            if (
                const auto* integer =
                    std::get_if<std::int64_t>(
                        &lengthValue
                    )
            ) {
                if (*integer < 0) {
                    throw std::runtime_error(
                        "NEW_ARRAY length cannot be negative"
                    );
                }

                length =
                    static_cast<std::size_t>(
                        *integer
                    );
            }
            else if (
                const auto* byte =
                    std::get_if<std::uint8_t>(
                        &lengthValue
                    )
            ) {
                length =
                    static_cast<std::size_t>(
                        *byte
                    );
            }
            else {
                throw std::runtime_error(
                    "NEW_ARRAY length must be an integer"
                );
            }

            const ValueType elementType =
                decodeValueType(
                    instruction.operand
                );

            const std::uint32_t arrayIndex =
                gc.allocateArray(
                    static_cast<std::uint8_t>(
                        elementType
                    ),
                    length
                );

            frame.registers[
                instruction.dst
            ] =
                ArrayReference{
                    arrayIndex
                };

            break;
        }

        case OpCode::GET_INDEX: {
            checkRegister(
                frame,
                instruction.dst,
                "GET_INDEX destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "GET_INDEX array"
            );

            checkRegister(
                frame,
                instruction.src2,
                "GET_INDEX index"
            );

            const RegisterValue& arrayValue =
                frame.registers[
                    instruction.src1
                ];

            const ArrayReference* reference =
                std::get_if<ArrayReference>(
                    &arrayValue
                );

            if (!reference) {
                throw std::runtime_error(
                    "GET_INDEX requires an array reference"
                );
            }

            const std::size_t index =
                getArrayIndex(
                    frame.registers[
                        instruction.src2
                    ],
                    "GET_INDEX"
                );

            const ArrayInstance& array =
                getArray(*reference);

            if (
                index >=
                array.elements.size()
            ) {
                throw std::runtime_error(
                    "GET_INDEX index out of bounds"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                array.elements[
                    index
                ];

            break;
        }

        case OpCode::SET_INDEX: {
            checkRegister(
                frame,
                instruction.dst,
                "SET_INDEX value"
            );

            checkRegister(
                frame,
                instruction.src1,
                "SET_INDEX array"
            );

            checkRegister(
                frame,
                instruction.src2,
                "SET_INDEX index"
            );

            const RegisterValue& arrayValue =
                frame.registers[
                    instruction.src1
                ];

            const ArrayReference* reference =
                std::get_if<ArrayReference>(
                    &arrayValue
                );

            if (!reference) {
                throw std::runtime_error(
                    "SET_INDEX requires an array reference"
                );
            }

            const std::size_t index =
                getArrayIndex(
                    frame.registers[
                        instruction.src2
                    ],
                    "SET_INDEX"
                );

            ArrayInstance& array =
                getArray(*reference);

            if (
                index >=
                array.elements.size()
            ) {
                throw std::runtime_error(
                    "SET_INDEX index out of bounds"
                );
            }

            array.elements[
                index
            ] =
                frame.registers[
                    instruction.dst
                ];

            break;
        }

        case OpCode::ARRAY_LENGTH: {
            checkRegister(
                frame,
                instruction.dst,
                "ARRAY_LENGTH destination"
            );

            checkRegister(
                frame,
                instruction.src1,
                "ARRAY_LENGTH array"
            );

            const RegisterValue& arrayValue =
                frame.registers[
                    instruction.src1
                ];

            const ArrayReference* reference =
                std::get_if<ArrayReference>(
                    &arrayValue
                );

            if (!reference) {
                throw std::runtime_error(
                    "ARRAY_LENGTH requires an array reference"
                );
            }

            const ArrayInstance& array =
                getArray(*reference);

            if (
                array.elements.size() >
                static_cast<std::size_t>(
                    std::numeric_limits<
                        std::int64_t
                    >::max()
                )
            ) {
                throw std::runtime_error(
                    "ARRAY_LENGTH exceeds integer range"
                );
            }

            frame.registers[
                instruction.dst
            ] =
                static_cast<std::int64_t>(
                    array.elements.size()
                );

            break;
        }

        case OpCode::RETURN:
        case OpCode::JUMP:
        case OpCode::JUMP_IF_FALSE:
        case OpCode::CALL:
        case OpCode::HALT:
            break;

        default:
            throw std::runtime_error(
                "Unknown opcode"
            );
    }
}