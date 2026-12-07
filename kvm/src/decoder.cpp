#include "decoder.hpp"
#include "path.hpp"

#include <cstdint>
#include <fstream>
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

static std::int8_t readInt8(
    std::ifstream& input
) {
    std::int8_t value;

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

static std::int16_t readInt16(
    std::ifstream& input
) {
    std::int16_t value;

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

static std::int32_t readInt32(
    std::ifstream& input
) {
    std::int32_t value;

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

static std::uint64_t readUInt64(
    std::ifstream& input
) {
    std::uint64_t value;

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

    if (size != 0) {
        input.read(
            &value[0],
            static_cast<std::streamsize>(size)
        );
    }

    if (!input) {
        throw std::runtime_error(
            "Unexpected end of file"
        );
    }

    return value;
}

static ValueType readValueType(
    std::ifstream& input
) {
    const std::uint8_t value =
        readUInt8(input);

    if (
        value >
        static_cast<std::uint8_t>(
            ValueType::Array
        )
    ) {
        throw std::runtime_error(
            "Invalid value type: " +
            std::to_string(
                static_cast<unsigned int>(value)
            )
        );
    }

    return static_cast<ValueType>(
        value
    );
}

static ValueType readFunctionValueType(
    std::ifstream& input
) {
    const std::uint8_t value =
        readUInt8(input);

    switch (value) {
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

        case 8:
            return ValueType::UByte;

        case 9:
            return ValueType::Short;

        case 10:
            return ValueType::UShort;

        case 11:
            return ValueType::UInt;

        case 12:
            return ValueType::Long;

        case 13:
            return ValueType::ULong;

        case 14:
            return ValueType::Size;

        case 15:
            return ValueType::USize;

        default:
            throw std::runtime_error(
                "Invalid function value type: " +
                std::to_string(
                    static_cast<unsigned int>(value)
                )
            );
    }
}

static FieldInfo readField(
    std::ifstream& input
) {
    FieldInfo field;

    field.name =
        readString(input);

    field.index =
        readUInt16(input);

    field.type =
        readValueType(input);

    const std::uint8_t nullable =
        readUInt8(input);

    if (nullable > 1) {
        throw std::runtime_error(
            "Invalid nullable flag"
        );
    }

    field.nullable =
        nullable != 0;

    if (
        field.type ==
        ValueType::Object
    ) {
        field.className =
            readString(input);
    }

    return field;
}

static FunctionInfo readFunction(
    std::ifstream& input
) {
    FunctionInfo function;

    function.name =
        readString(input);

    function.ownerClass =
        readString(input);

    const std::uint8_t isConstructor =
        readUInt8(input);

    if (isConstructor > 1) {
        throw std::runtime_error(
            "Invalid constructor flag"
        );
    }

    function.isConstructor =
        isConstructor != 0;

    function.address =
        readUInt16(input);

    function.parameterCount =
        readUInt8(input);

    function.registerCount =
        version >= 2
            ? readUInt8(input)
            : readUInt16(input);

    const std::uint8_t isExtern =
        readUInt8(input);

    if (isExtern > 1) {
        throw std::runtime_error(
            "Invalid extern flag"
        );
    }

    function.isExtern =
        isExtern != 0;

    const std::uint8_t functionFlags =
        readUInt8(input);

    if (
        version == 1 &&
        (functionFlags & 0xFC) != 0
    ) {
        throw std::runtime_error(
            "Invalid function flags"
        );
    }

    if (version >= 2 && functionFlags > 1) {
        throw std::runtime_error(
            "Invalid variadic flag"
        );
    }

    function.isVariadic =
        (functionFlags & 0x01) != 0;

    const std::uint8_t isAsync =
        readUInt8(input);

    if (isAsync > 1) {
        throw std::runtime_error(
            "Invalid async flag"
        );
    }

    function.isAsync =
        isAsync != 0;

    function.externLibraryPath =
        readString(input);

    const std::uint32_t parameterTypeCount =
        readUInt32(input);

    if (
        parameterTypeCount !=
        function.parameterCount
    ) {
        throw std::runtime_error(
            "Function parameter type count mismatch"
        );
    }

    function.parameterTypes.reserve(
        parameterTypeCount
    );

    for (
        std::uint32_t i = 0;
        i < parameterTypeCount;
        ++i
    ) {
        function.parameterTypes.push_back(
            readFunctionValueType(input)
        );
    }

    function.returnType =
        readFunctionValueType(input);

    const std::uint8_t hasReturnType =
        readUInt8(input);

    if (hasReturnType > 1) {
        throw std::runtime_error(
            "Invalid return type flag"
        );
    }

    function.hasReturnType =
        hasReturnType != 0;

    return function;
}

static BytecodeImport readImport(
    std::ifstream& input
) {
    BytecodeImport import;

    import.functionIndex =
        readUInt16(input);

    import.moduleName =
        readString(input);

    import.functionName =
        readString(input);

    import.ownerClass =
        readString(input);

    const std::uint8_t isConstructor =
        readUInt8(input);

    if (isConstructor > 1) {
        throw std::runtime_error(
            "Invalid constructor flag"
        );
    }

    import.isConstructor =
        isConstructor != 0;

    return import;
}

static GlobalVariableInfo readGlobal(
    std::ifstream& input
) {
    GlobalVariableInfo global;

    global.name =
        readString(input);

    global.moduleName =
        readString(input);

    global.type =
        readValueType(input);

    global.nullable =
        readBool(input);

    if (
        global.type ==
        ValueType::Object
    ) {
        global.className =
            readString(input);
    }

    const std::uint8_t visibility =
        readUInt8(input);

    if (visibility > 1) {
        throw std::runtime_error(
            "Invalid global variable visibility"
        );
    }

    return global;
}

Bytecode readBytecode(
    const std::filesystem::path& path
) {
    std::ifstream input(
        path,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "cannot open file: " +
            KirPath::toUtf8(path)
        );
    }

    char magic[4];

    input.read(
        magic,
        sizeof(magic)
    );

    if (
        !input ||
        magic[0] != 'B' ||
        magic[1] != 'K' ||
        magic[2] != 'I' ||
        magic[3] != 'R'
    ) {
        throw std::runtime_error(
            "invalid BKIR file"
        );
    }

    const std::uint16_t version =
        readUInt16(input);

    if (version != 1) {
        throw std::runtime_error(
            "unsupported BKIR version"
        );
    }

    Bytecode bytecode;

    const std::uint32_t constantCount =
        readUInt32(input);

    bytecode.constantPool.constants.reserve(
        constantCount
    );

    for (
        std::uint32_t i = 0;
        i < constantCount;
        ++i
    ) {
        const std::uint8_t type =
            readUInt8(input);

        switch (type) {
            case 0:
                bytecode.constantPool.add(
                    readInt64(input)
                );
                break;

            case 1:
                bytecode.constantPool.add(
                    readDouble(input)
                );
                break;

            case 2:
                bytecode.constantPool.add(
                    readString(input)
                );
                break;

            case 3:
                bytecode.constantPool.add(
                    readBool(input)
                );
                break;

            case 4:
                bytecode.constantPool.add(
                    readChar32(input)
                );
                break;

            case 5:
                bytecode.constantPool.add(
                    NullValue{}
                );
                break;

            case 6:
                bytecode.constantPool.add(
                    readUInt8(input)
                );
                break;

            case 7:
                bytecode.constantPool.add(
                    readInt8(input)
                );
                break;

            case 8:
                bytecode.constantPool.add(
                    readInt16(input)
                );
                break;

            case 9:
                bytecode.constantPool.add(
                    readUInt16(input)
                );
                break;

            case 10:
                bytecode.constantPool.add(
                    readInt32(input)
                );
                break;

            case 11:
                bytecode.constantPool.add(
                    readUInt32(input)
                );
                break;

            case 12:
                bytecode.constantPool.add(
                    readUInt64(input)
                );
                break;

            case 13: {
                const std::int64_t value =
                    readInt64(input);

                bytecode.constantPool.add(
                    KirSize{value}
                );

                break;
            }

            case 14: {
                const std::uint64_t value =
                    readUInt64(input);

                bytecode.constantPool.add(
                    KirUSize{value}
                );

                break;
            }

            default:
                throw std::runtime_error(
                    "Unknown constant type: " +
                    std::to_string(
                        static_cast<unsigned int>(type)
                    ) +
                    " at constant #" +
                    std::to_string(i)
                );
        }
    }

    const std::uint32_t functionCount =
        readUInt32(input);

    bytecode.functions.reserve(
        functionCount
    );

    for (
        std::uint32_t i = 0;
        i < functionCount;
        ++i
    ) {
        bytecode.functions.push_back(
            readFunction(
                input,
                version
            )
        );
    }

    const std::uint32_t importCount =
        readUInt32(input);

    bytecode.imports.reserve(
        importCount
    );

    for (
        std::uint32_t i = 0;
        i < importCount;
        ++i
    ) {
        bytecode.imports.push_back(
            readImport(input)
        );
    }

    for (
        const BytecodeImport& import :
        bytecode.imports
    ) {
        if (
            import.functionIndex >=
            bytecode.functions.size()
        ) {
            throw std::runtime_error(
                "Invalid import function index"
            );
        }
    }

    const std::uint32_t classCount =
        readUInt32(input);

    bytecode.classes.reserve(
        classCount
    );

    for (
        std::uint32_t i = 0;
        i < classCount;
        ++i
    ) {
        ClassInfo classInfo;

        classInfo.name =
            readString(input);

        classInfo.id =
            readUInt16(input);

        const std::uint8_t hasBaseClass =
            readUInt8(input);

        if (hasBaseClass > 1) {
            throw std::runtime_error(
                "Invalid base class flag"
            );
        }

        classInfo.hasBaseClass =
            hasBaseClass != 0;

        if (classInfo.hasBaseClass) {
            classInfo.baseClassId =
                readUInt16(input);

            if (
                classInfo.baseClassId >= classCount ||
                classInfo.baseClassId == classInfo.id
            ) {
                throw std::runtime_error(
                    "Invalid base class id"
                );
            }
        }

        const std::uint32_t fieldCount =
            readUInt32(input);

        classInfo.fields.reserve(
            fieldCount
        );

        for (
            std::uint32_t j = 0;
            j < fieldCount;
            ++j
        ) {
            classInfo.fields.push_back(
                readField(input)
            );
        }

        bytecode.classes.push_back(
            std::move(classInfo)
        );
    }

    const std::uint32_t instructionCount =
        readUInt32(input);

    bytecode.instructions.reserve(
        instructionCount
    );

    for (
        std::uint32_t i = 0;
        i < instructionCount;
        ++i
    ) {
        Instruction instruction;

        instruction.opcode =
            static_cast<OpCode>(
                readUInt8(input)
            );

        if (version == 1) {
            instruction.dst = readUInt16(input);
            instruction.src1 = readUInt16(input);
            instruction.src2 = readUInt16(input);
        } else {
            instruction.dst = readUInt8(input);
            instruction.src1 = readUInt8(input);
            instruction.src2 = readUInt8(input);
        }

        instruction.operand =
            readUInt16(input);

        bytecode.instructions.push_back(
            instruction
        );
    }

    if (
        input.peek() !=
        std::char_traits<char>::eof()
    ) {
        const std::uint32_t globalCount =
            readUInt32(input);

        bytecode.globals.reserve(
            globalCount
        );

        for (
            std::uint32_t i = 0;
            i < globalCount;
            ++i
        ) {
            bytecode.globals.push_back(
                readGlobal(input)
            );
        }
    }
    else if (input.bad()) {
        throw std::runtime_error(
            "Failed while reading global variables"
        );
    }

    return bytecode;
}