#include "encoder.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <variant>

namespace {

void writeUInt8(
    std::ofstream& output,
    std::uint8_t value
) {
    output.write(
        reinterpret_cast<const char*>(&value),
        sizeof(value)
    );
}

void writeUInt16(
    std::ofstream& output,
    std::uint16_t value
) {
    output.write(
        reinterpret_cast<const char*>(&value),
        sizeof(value)
    );
}

void writeUInt32(
    std::ofstream& output,
    std::uint32_t value
) {
    output.write(
        reinterpret_cast<const char*>(&value),
        sizeof(value)
    );
}

void writeInt64(
    std::ofstream& output,
    std::int64_t value
) {
    output.write(
        reinterpret_cast<const char*>(&value),
        sizeof(value)
    );
}

void writeDouble(
    std::ofstream& output,
    double value
) {
    output.write(
        reinterpret_cast<const char*>(&value),
        sizeof(value)
    );
}

void writeChar32(
    std::ofstream& output,
    char32_t value
) {
    output.write(
        reinterpret_cast<const char*>(&value),
        sizeof(value)
    );
}

std::uint32_t checkedSize(
    std::size_t size,
    const char* message
) {
    if (
        size >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            message
        );
    }

    return static_cast<std::uint32_t>(
        size
    );
}

std::uint8_t encodeConstantType(
    const Constant& constant
) {
    if (
        std::holds_alternative<std::int64_t>(
            constant
        )
    ) {
        return 0;
    }

    if (
        std::holds_alternative<double>(
            constant
        )
    ) {
        return 1;
    }

    if (
        std::holds_alternative<std::string>(
            constant
        )
    ) {
        return 2;
    }

    if (
        std::holds_alternative<bool>(
            constant
        )
    ) {
        return 3;
    }

    if (
        std::holds_alternative<char32_t>(
            constant
        )
    ) {
        return 4;
    }

    if (
        std::holds_alternative<NullValue>(
            constant
        )
    ) {
        return 5;
    }

    if (
        std::holds_alternative<std::uint8_t>(
            constant
        )
    ) {
        return 6;
    }

    throw std::runtime_error(
        "Unknown constant type"
    );
}

}

void Encoder::writeString(
    std::ofstream& output,
    const std::string& value
) {
    const std::uint32_t size =
        checkedSize(
            value.size(),
            "String is too long"
        );

    writeUInt32(
        output,
        size
    );

    output.write(
        value.data(),
        static_cast<std::streamsize>(
            value.size()
        )
    );
}

void Encoder::writeType(
    std::ofstream& output,
    const Type& type
) {
    writeUInt8(
        output,
        static_cast<std::uint8_t>(
            type.valueType
        )
    );

    writeUInt8(
        output,
        type.nullable
            ? 1
            : 0
    );

    writeUInt8(
        output,
        type.isArray
            ? 1
            : 0
    );

    writeUInt8(
        output,
        type.isGenericParameter
            ? 1
            : 0
    );

    if (
        type.valueType ==
        ValueType::Object
    ) {
        writeString(
            output,
            type.className
        );
    }

    if (
        type.isGenericParameter
    ) {
        writeString(
            output,
            type.genericParameterName
        );
    }

    if (
        type.isArray
    ) {
        if (
            type.elementType ==
            nullptr
        ) {
            throw std::runtime_error(
                "Array type has no element type"
            );
        }

        writeType(
            output,
            *type.elementType
        );
    }

    const std::uint32_t genericArgumentCount =
        checkedSize(
            type.genericArguments.size(),
            "Too many generic type arguments"
        );

    writeUInt32(
        output,
        genericArgumentCount
    );

    for (
        const Type& argument :
        type.genericArguments
    ) {
        writeType(
            output,
            argument
        );
    }
}

void Encoder::write(
    const Bytecode& bytecode,
    const std::string& outputPath
) {
    std::ofstream output(
        outputPath,
        std::ios::binary
    );

    if (!output) {
        throw std::runtime_error(
            "cannot create output file: " +
            outputPath
        );
    }

    const char magic[4] = {
        'B',
        'K',
        'I',
        'R'
    };

    output.write(
        magic,
        sizeof(magic)
    );

    const std::uint16_t version = 1;

    writeUInt16(
        output,
        version
    );

    const std::uint32_t constantCount =
        checkedSize(
            bytecode.constantPool.constants.size(),
            "Too many constants"
        );

    writeUInt32(
        output,
        constantCount
    );

    for (
        const Constant& constant :
        bytecode.constantPool.constants
    ) {
        const std::uint8_t type =
            encodeConstantType(
                constant
            );

        writeUInt8(
            output,
            type
        );

        switch (type) {
            case 0:
                writeInt64(
                    output,
                    std::get<std::int64_t>(
                        constant
                    )
                );
                break;

            case 1:
                writeDouble(
                    output,
                    std::get<double>(
                        constant
                    )
                );
                break;

            case 2:
                writeString(
                    output,
                    std::get<std::string>(
                        constant
                    )
                );
                break;

            case 3:
                writeUInt8(
                    output,
                    std::get<bool>(
                        constant
                    )
                        ? 1
                        : 0
                );
                break;

            case 4:
                writeChar32(
                    output,
                    std::get<char32_t>(
                        constant
                    )
                );
                break;

            case 5:
                break;

            case 6:
                writeUInt8(
                    output,
                    std::get<std::uint8_t>(
                        constant
                    )
                );
                break;

            default:
                throw std::runtime_error(
                    "Unknown constant type"
                );
        }
    }

    const std::uint32_t functionCount =
        checkedSize(
            bytecode.functions.size(),
            "Too many functions"
        );

    writeUInt32(
        output,
        functionCount
    );

    for (
        const FunctionInfo& function :
        bytecode.functions
    ) {
        writeString(
            output,
            function.name
        );

        writeUInt16(
            output,
            function.address
        );

        writeUInt8(
            output,
            function.parameterCount
        );

        writeUInt8(
            output,
            function.registerCount
        );

        writeUInt8(
            output,
            function.isExtern
                ? 1
                : 0
        );

        writeString(
            output,
            function.externLibraryPath
        );

        const std::uint32_t parameterTypeCount =
            checkedSize(
                function.parameterTypes.size(),
                "Too many function parameter types"
            );

        if (
            function.parameterTypes.size() !=
            function.parameterCount
        ) {
            throw std::runtime_error(
                "Function parameter type count mismatch"
            );
        }

        writeUInt32(
            output,
            parameterTypeCount
        );

        for (
            const Type& type :
            function.parameterTypes
        ) {
            writeType(
                output,
                type
            );
        }

        writeType(
            output,
            function.returnType
        );

        writeUInt8(
            output,
            function.hasReturnType
                ? 1
                : 0
        );

        const std::uint32_t genericArgumentCount =
            checkedSize(
                function.genericArguments.size(),
                "Too many function generic arguments"
            );

        writeUInt32(
            output,
            genericArgumentCount
        );

        for (
            const Type& argument :
            function.genericArguments
        ) {
            writeType(
                output,
                argument
            );
        }

        writeString(
            output,
            function.specializationKey
        );
    }

    const std::uint32_t importCount =
        checkedSize(
            bytecode.imports.size(),
            "Too many imports"
        );

    writeUInt32(
        output,
        importCount
    );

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

        writeUInt16(
            output,
            import.functionIndex
        );

        writeString(
            output,
            import.moduleName
        );

        writeString(
            output,
            import.functionName
        );
    }

    const std::uint32_t classCount =
        checkedSize(
            bytecode.classes.size(),
            "Too many classes"
        );

    writeUInt32(
        output,
        classCount
    );

    for (
        const ClassInfo& classInfo :
        bytecode.classes
    ) {
        writeString(
            output,
            classInfo.name
        );

        writeUInt16(
            output,
            classInfo.id
        );

        const std::uint32_t fieldCount =
            checkedSize(
                classInfo.fields.size(),
                "Too many fields in class"
            );

        writeUInt32(
            output,
            fieldCount
        );

        for (
            const FieldInfo& field :
            classInfo.fields
        ) {
            writeString(
                output,
                field.name
            );

            writeUInt16(
                output,
                field.index
            );

            writeType(
                output,
                field.type
            );
        }

        const std::uint32_t genericArgumentCount =
            checkedSize(
                classInfo.genericArguments.size(),
                "Too many class generic arguments"
            );

        writeUInt32(
            output,
            genericArgumentCount
        );

        for (
            const Type& argument :
            classInfo.genericArguments
        ) {
            writeType(
                output,
                argument
            );
        }

        writeString(
            output,
            classInfo.specializationKey
        );
    }

    const std::uint32_t enumCount =
        checkedSize(
            bytecode.enums.size(),
            "Too many enums"
        );

    writeUInt32(
        output,
        enumCount
    );

    for (
        const EnumInfo& enumInfo :
        bytecode.enums
    ) {
        writeString(
            output,
            enumInfo.name
        );

        writeUInt16(
            output,
            enumInfo.id
        );

        const std::uint32_t fieldCount =
            checkedSize(
                enumInfo.fields.size(),
                "Too many enum fields"
            );

        writeUInt32(
            output,
            fieldCount
        );

        for (
            const FieldInfo& field :
            enumInfo.fields
        ) {
            writeString(
                output,
                field.name
            );

            writeUInt16(
                output,
                field.index
            );

            writeType(
                output,
                field.type
            );
        }

        const std::uint32_t constantCount =
            checkedSize(
                enumInfo.constants.size(),
                "Too many enum constants"
            );

        writeUInt32(
            output,
            constantCount
        );

        for (
            const EnumConstantInfo& constant :
            enumInfo.constants
        ) {
            writeString(
                output,
                constant.name
            );

            writeUInt16(
                output,
                constant.index
            );
        }

        writeUInt16(
            output,
            enumInfo.constructorFunctionIndex
        );
    }

    const std::uint32_t arrayTypeCount =
        checkedSize(
            bytecode.arrayTypes.size(),
            "Too many array types"
        );

    writeUInt32(
        output,
        arrayTypeCount
    );

    for (
        const ArrayTypeInfo& arrayType :
        bytecode.arrayTypes
    ) {
        writeType(
            output,
            arrayType.type
        );
    }

    const std::uint32_t instructionCount =
        checkedSize(
            bytecode.instructions.size(),
            "Too many instructions"
        );

    writeUInt32(
        output,
        instructionCount
    );

    for (
        const Instruction& instruction :
        bytecode.instructions
    ) {
        writeUInt8(
            output,
            static_cast<std::uint8_t>(
                instruction.opcode
            )
        );

        writeUInt8(
            output,
            instruction.dst
        );

        writeUInt8(
            output,
            instruction.src1
        );

        writeUInt8(
            output,
            instruction.src2
        );

        writeUInt16(
            output,
            instruction.operand
        );
    }

    if (!output) {
        throw std::runtime_error(
            "failed while writing bytecode"
        );
    }
}