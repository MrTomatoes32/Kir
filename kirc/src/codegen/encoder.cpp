#include "encoder.hpp"

#include "path.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <variant>

namespace {

std::uint8_t encodeFunctionValueType(
    const Type& type
) {
    if (type.isArray) {
        return 7;
    }

    if (type.isGenericParameter) {
        throw std::runtime_error(
            "Generic parameter cannot be encoded as function value type"
        );
    }

    switch (type.valueType) {
        case ValueType::Int:
            return 0;

        case ValueType::Float:
            return 1;

        case ValueType::Byte:
            return 2;

        case ValueType::String:
            return 3;

        case ValueType::Bool:
            return 4;

        case ValueType::Char:
            return 5;

        case ValueType::Object:
            return 6;

        case ValueType::UByte:
            return 8;

        case ValueType::Short:
            return 9;

        case ValueType::UShort:
            return 10;

        case ValueType::UInt:
            return 11;

        case ValueType::Long:
            return 12;

        case ValueType::ULong:
            return 13;

        case ValueType::Size:
            return 14;

        case ValueType::USize:
            return 15;
    }

    throw std::runtime_error(
        "Unknown function value type"
    );
}

const std::string& binaryGenericSourceMarker() {
    static const std::string marker =
        std::string(1, '\0') +
        "KIR_GENERIC_SOURCE_V1\n";

    return marker;
}

}

void Encoder::writeString(
    std::ofstream& output,
    const std::string& value
) {
    if (
        value.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "String is too long"
        );
    }

    const std::uint32_t size =
        static_cast<std::uint32_t>(
            value.size()
        );

    output.write(
        reinterpret_cast<const char*>(&size),
        sizeof(size)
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
    const std::uint8_t valueType =
        static_cast<std::uint8_t>(
            type.valueType
        );

    output.write(
        reinterpret_cast<const char*>(&valueType),
        sizeof(valueType)
    );

    const std::uint8_t nullable =
        type.nullable
            ? 1
            : 0;

    output.write(
        reinterpret_cast<const char*>(&nullable),
        sizeof(nullable)
    );

    if (type.valueType == ValueType::Object) {
        writeString(
            output,
            type.className
        );
    }
}

void Encoder::write(
    const Bytecode& bytecode,
    const std::string& outputPath
) {
    std::ofstream output(
        KirPath::fromUtf8(outputPath),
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

    output.write(
        reinterpret_cast<const char*>(&version),
        sizeof(version)
    );

    const bool hasGenericSource =
        !bytecode.genericSource.empty();

    const std::size_t totalConstantCount =
        bytecode.constantPool.constants.size() +
        (hasGenericSource ? 1 : 0);

    if (
        totalConstantCount >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many constants"
        );
    }

    const std::uint32_t constantCount =
        static_cast<std::uint32_t>(
            totalConstantCount
        );

    output.write(
        reinterpret_cast<const char*>(&constantCount),
        sizeof(constantCount)
    );

    for (
        const auto& constant :
        bytecode.constantPool.constants
    ) {
        if (
            std::holds_alternative<std::int64_t>(
                constant
            )
        ) {
            const std::uint8_t type = 0;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::int64_t value =
                std::get<std::int64_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<double>(
                constant
            )
        ) {
            const std::uint8_t type = 1;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const double value =
                std::get<double>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<std::string>(
                constant
            )
        ) {
            const std::uint8_t type = 2;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            writeString(
                output,
                std::get<std::string>(
                    constant
                )
            );
        }

        else if (
            std::holds_alternative<bool>(
                constant
            )
        ) {
            const std::uint8_t type = 3;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::uint8_t value =
                std::get<bool>(
                    constant
                )
                    ? 1
                    : 0;

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<char32_t>(
                constant
            )
        ) {
            const std::uint8_t type = 4;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const char32_t value =
                std::get<char32_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<NullValue>(
                constant
            )
        ) {
            const std::uint8_t type = 5;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );
        }

        else if (
            std::holds_alternative<std::uint8_t>(
                constant
            )
        ) {
            const std::uint8_t type = 6;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::uint8_t value =
                std::get<std::uint8_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<std::int8_t>(
                constant
            )
        ) {
            const std::uint8_t type = 7;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::int8_t value =
                std::get<std::int8_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<std::int16_t>(
                constant
            )
        ) {
            const std::uint8_t type = 8;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::int16_t value =
                std::get<std::int16_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<std::uint16_t>(
                constant
            )
        ) {
            const std::uint8_t type = 9;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::uint16_t value =
                std::get<std::uint16_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<std::int32_t>(
                constant
            )
        ) {
            const std::uint8_t type = 10;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::int32_t value =
                std::get<std::int32_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<std::uint32_t>(
                constant
            )
        ) {
            const std::uint8_t type = 11;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::uint32_t value =
                std::get<std::uint32_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<std::uint64_t>(
                constant
            )
        ) {
            const std::uint8_t type = 12;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::uint64_t value =
                std::get<std::uint64_t>(
                    constant
                );

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<KirSize>(
                constant
            )
        ) {
            const std::uint8_t type = 13;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::int64_t value =
                std::get<KirSize>(
                    constant
                ).value;

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else if (
            std::holds_alternative<KirUSize>(
                constant
            )
        ) {
            const std::uint8_t type = 14;

            output.write(
                reinterpret_cast<const char*>(&type),
                sizeof(type)
            );

            const std::uint64_t value =
                std::get<KirUSize>(
                    constant
                ).value;

            output.write(
                reinterpret_cast<const char*>(&value),
                sizeof(value)
            );
        }

        else {
            throw std::runtime_error(
                "Unknown constant type"
            );
        }
    }

    if (hasGenericSource) {
        const std::uint8_t type = 2;

        output.write(
            reinterpret_cast<const char*>(&type),
            sizeof(type)
        );

        writeString(
            output,
            binaryGenericSourceMarker() +
            bytecode.genericSource
        );
    }

    if (
        bytecode.functions.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many functions"
        );
    }

    const std::uint32_t functionCount =
        static_cast<std::uint32_t>(
            bytecode.functions.size()
        );

    output.write(
        reinterpret_cast<const char*>(&functionCount),
        sizeof(functionCount)
    );

    for (
        const auto& function :
        bytecode.functions
    ) {
        writeString(
            output,
            function.name
        );
        
        writeString(
            output,
            function.ownerClass
        );

        const std::uint8_t isConstructor =
            function.isConstructor
                ? 1
                : 0;

        output.write(
            reinterpret_cast<const char*>(&isConstructor),
            sizeof(isConstructor)
        );

        output.write(
            reinterpret_cast<const char*>(
                &function.address
            ),
            sizeof(function.address)
        );

        output.write(
            reinterpret_cast<const char*>(
                &function.parameterCount
            ),
            sizeof(function.parameterCount)
        );

        output.write(
            reinterpret_cast<const char*>(
                &function.registerCount
            ),
            sizeof(function.registerCount)
        );

        const std::uint8_t isExtern =
            function.isExtern
                ? 1
                : 0;

        output.write(
            reinterpret_cast<const char*>(&isExtern),
            sizeof(isExtern)
        );
        
        const std::uint8_t functionFlags =
            (function.isVariadic ? 0x01 : 0x00) |
            (function.isAsync ? 0x02 : 0x00);

        output.write(
            reinterpret_cast<const char*>(&functionFlags),
            sizeof(functionFlags)
        );

        writeString(
            output,
            function.externLibraryPath
        );

        if (
            function.parameterTypes.size() >
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Too many function parameter types"
            );
        }

        if (
            function.parameterTypes.size() !=
            function.parameterCount
        ) {
            throw std::runtime_error(
                "Function parameter type count mismatch"
            );
        }

        const std::uint32_t parameterTypeCount =
            static_cast<std::uint32_t>(
                function.parameterTypes.size()
            );

        output.write(
            reinterpret_cast<const char*>(
                &parameterTypeCount
            ),
            sizeof(parameterTypeCount)
        );

        for (
            const Type& type :
            function.parameterTypes
        ) {
            const std::uint8_t value =
                encodeFunctionValueType(
                    type
                );

            output.write(
                reinterpret_cast<const char*>(
                    &value
                ),
                sizeof(value)
            );
        }

        const std::uint8_t returnType =
            encodeFunctionValueType(
                function.returnType
            );

        output.write(
            reinterpret_cast<const char*>(
                &returnType
            ),
            sizeof(returnType)
        );

        const std::uint8_t hasReturnType =
            function.hasReturnType
                ? 1
                : 0;

        output.write(
            reinterpret_cast<const char*>(
                &hasReturnType
            ),
            sizeof(hasReturnType)
        );
    }

    if (
        bytecode.imports.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many imports"
        );
    }

    const std::uint32_t importCount =
        static_cast<std::uint32_t>(
            bytecode.imports.size()
        );

    output.write(
        reinterpret_cast<const char*>(&importCount),
        sizeof(importCount)
    );

    for (
        const auto& import :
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

        output.write(
            reinterpret_cast<const char*>(
                &import.functionIndex
            ),
            sizeof(import.functionIndex)
        );

        writeString(
            output,
            import.moduleName
        );

        writeString(
            output,
            import.functionName
        );
        
        writeString(
            output,
            import.ownerClass
        );

        const std::uint8_t isConstructor =
            import.isConstructor
                ? 1
                : 0;

        output.write(
            reinterpret_cast<const char*>(&isConstructor),
            sizeof(isConstructor)
        );
    }

    if (
        bytecode.classes.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many classes"
        );
    }

    const std::uint32_t classCount =
        static_cast<std::uint32_t>(
            bytecode.classes.size()
        );

    output.write(
        reinterpret_cast<const char*>(&classCount),
        sizeof(classCount)
    );

    for (
        const auto& classInfo :
        bytecode.classes
    ) {
        writeString(
            output,
            classInfo.name
        );

        output.write(
            reinterpret_cast<const char*>(&classInfo.id),
            sizeof(classInfo.id)
        );
        
        if (
            classInfo.hasBaseClass &&
            (
                classInfo.baseClassId >= bytecode.classes.size() ||
                classInfo.baseClassId == classInfo.id
            )
        ) {
            throw std::runtime_error(
                "Invalid base class metadata for '" +
                classInfo.name +
                "'"
            );
        }

        const std::uint8_t hasBaseClass =
            classInfo.hasBaseClass
                ? 1
                : 0;

        output.write(
            reinterpret_cast<const char*>(
                &hasBaseClass
            ),
            sizeof(hasBaseClass)
        );

        if (classInfo.hasBaseClass) {
            output.write(
                reinterpret_cast<const char*>(
                    &classInfo.baseClassId
                ),
                sizeof(classInfo.baseClassId)
            );
        }

        if (
            classInfo.fields.size() >
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Too many fields in class '" +
                classInfo.name +
                "'"
            );
        }

        const std::uint32_t fieldCount =
            static_cast<std::uint32_t>(
                classInfo.fields.size()
            );

        output.write(
            reinterpret_cast<const char*>(&fieldCount),
            sizeof(fieldCount)
        );

        for (
            const auto& field :
            classInfo.fields
        ) {
            writeString(
                output,
                field.name
            );

            output.write(
                reinterpret_cast<const char*>(&field.index),
                sizeof(field.index)
            );

            writeType(
                output,
                field.type
            );
        }
    }

    if (
        bytecode.instructions.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many instructions"
        );
    }

    const std::uint32_t instructionCount =
        static_cast<std::uint32_t>(
            bytecode.instructions.size()
        );

    output.write(
        reinterpret_cast<const char*>(&instructionCount),
        sizeof(instructionCount)
    );

    for (
        const auto& instruction :
        bytecode.instructions
    ) {
        const std::uint8_t opcode =
            static_cast<std::uint8_t>(
                instruction.opcode
            );

        output.write(
            reinterpret_cast<const char*>(&opcode),
            sizeof(opcode)
        );

        output.write(
            reinterpret_cast<const char*>(&instruction.dst),
            sizeof(instruction.dst)
        );

        output.write(
            reinterpret_cast<const char*>(&instruction.src1),
            sizeof(instruction.src1)
        );

        output.write(
            reinterpret_cast<const char*>(&instruction.src2),
            sizeof(instruction.src2)
        );

        output.write(
            reinterpret_cast<const char*>(&instruction.operand),
            sizeof(instruction.operand)
        );
    }

    if (
        bytecode.globals.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many global variables"
        );
    }

    const std::uint32_t globalCount =
        static_cast<std::uint32_t>(
            bytecode.globals.size()
        );

    output.write(
        reinterpret_cast<const char*>(&globalCount),
        sizeof(globalCount)
    );

    for (
        const auto& global :
        bytecode.globals
    ) {
        writeString(
            output,
            global.name
        );

        writeString(
            output,
            global.moduleName
        );

        writeType(
            output,
            global.type
        );

        std::uint8_t visibility;

        switch (global.visibility) {
            case Visibility::Private:
                visibility = 0;
                break;

            case Visibility::Public:
                visibility = 1;
                break;

            default:
                throw std::runtime_error(
                    "Invalid global variable visibility"
                );
        }

        output.write(
            reinterpret_cast<const char*>(
                &visibility
            ),
            sizeof(visibility)
        );
    }

    const char enumMetadataMagic[4] = {
        'K',
        'I',
        'R',
        'E'
    };

    output.write(
        enumMetadataMagic,
        sizeof(enumMetadataMagic)
    );

    if (
        bytecode.enums.size() >
        std::numeric_limits<std::uint32_t    >::max()
    ) {
        throw std::runtime_error(
            "Too many enums"
        );
    }

    const std::uint32_t enumCount =
        static_cast<std::uint32_t>(
            bytecode.enums.size()
        );

    output.write(
        reinterpret_cast<const char*>(
            &enumCount
        ),
        sizeof(enumCount)
    );

    for (
        const EnumInfo& enumInfo :
        bytecode.enums
    ) {
        if (
            enumInfo.id >=
            bytecode.classes.size()
        ) {
            throw std::runtime_error(
                "Invalid class id for enum '" +
                enumInfo.name +
                "'"
            );
        }

        writeString(
            output,
            enumInfo.name
        );

        output.write(
            reinterpret_cast<const char*>(
                &enumInfo.id
            ),
            sizeof(enumInfo.id)
        );

        std::uint8_t visibility;

        switch (enumInfo.visibility) {
            case Visibility::Private:
                visibility = 0;
                break;

            case Visibility::Public:
                visibility = 1;
                break;

            default:
                throw std::runtime_error(
                    "Invalid enum visibility"
                );
        }

        output.write(
            reinterpret_cast<const char*>(
                &visibility
            ),
            sizeof(visibility)
        );

        output.write(
            reinterpret_cast<const char*>(
                &enumInfo.constructorFunctionIndex
            ),
            sizeof(enumInfo.constructorFunctionIndex)
        );

        if (
            enumInfo.fields.size() >
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Too many fields in enum '" +
                enumInfo.name +
                "'"
            );
        }

        const std::uint32_t fieldCount =
            static_cast<std::uint32_t>(
                enumInfo.fields.size()
            );

        output.write(
            reinterpret_cast<const char*>(
                &fieldCount
            ),
            sizeof(fieldCount)
        );

        for (
            const FieldInfo& field :
            enumInfo.fields
        ) {
            writeString(
                output,
                field.name
            );

            output.write(
                reinterpret_cast<const char*>(
                    &field.index
                ),
                sizeof(field.index)
            );

            writeType(
                output,
                field.type
            );
        }

        if (
            enumInfo.constants.size() >
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Too many constants in enum '" +
                enumInfo.name +
                "'"
            );
        }

        const std::uint32_t constantCount =
            static_cast<std::uint32_t>(
                enumInfo.constants.size()
            );

        output.write(
            reinterpret_cast<const char*>(
                &constantCount
            ),
            sizeof(constantCount)
        );

        for (
            const EnumConstantInfo& constant :
            enumInfo.constants
        ) {
            writeString(
                output,
                constant.name
            );

            output.write(
                reinterpret_cast<const char*>(
                    &constant.index
                ),
                sizeof(constant.index)
            );
        }
    }

    const char functionMetadataMagic[4] = {
        'K',
        'I',
        'R',
        'F'
    };

    output.write(
        functionMetadataMagic,
        sizeof(functionMetadataMagic)
    );

    if (
        bytecode.functions.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many functions in visibility metadata"
        );
    }

    const std::uint32_t functionMetadataCount =
        static_cast<std::uint32_t>(
            bytecode.functions.size()
        );

    output.write(
        reinterpret_cast<const char*>(
            &functionMetadataCount
        ),
        sizeof(functionMetadataCount)
    );

    for (
        const FunctionInfo& function :
        bytecode.functions
    ) {
        std::uint8_t visibility;

        switch (function.visibility) {
            case Visibility::Private:
                visibility = 0;
                break;

            case Visibility::Public:
                visibility = 1;
                break;

            default:
                throw std::runtime_error(
                    "Invalid function visibility"
                );
        }

        output.write(
            reinterpret_cast<const char*>(
                &visibility
            ),
            sizeof(visibility)
        );
    }

    const char visibilityMetadataMagic[4] = {
        'K',
        'I',
        'R',
        'V'
    };

    output.write(
        visibilityMetadataMagic,
        sizeof(visibilityMetadataMagic)
    );

    if (
        bytecode.classes.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many classes in visibility metadata"
        );
    }

    const std::uint32_t classMetadataCount =
        static_cast<std::uint32_t>(
            bytecode.classes.size()
        );

    output.write(
        reinterpret_cast<const char*>(
            &classMetadataCount
        ),
        sizeof(classMetadataCount)
    );

    for (
        const ClassInfo& classInfo :
        bytecode.classes
    ) {
        std::uint8_t visibility;

        switch (classInfo.visibility) {
            case Visibility::Private:
                visibility = 0;
                break;

            case Visibility::Public:
                visibility = 1;
                break;

            default:
                throw std::runtime_error(
                    "Invalid class visibility"
                );
        }

        output.write(
            reinterpret_cast<const char*>(
                &visibility
            ),
            sizeof(visibility)
        );

        if (
            classInfo.fields.size() >
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Too many fields in class visibility metadata"
            );
        }

        const std::uint32_t fieldCount =
            static_cast<std::uint32_t>(
                classInfo.fields.size()
            );

        output.write(
            reinterpret_cast<const char*>(
                &fieldCount
            ),
            sizeof(fieldCount)
        );

        for (
            const FieldInfo& field :
            classInfo.fields
        ) {
            switch (field.visibility) {
                case Visibility::Private:
                    visibility = 0;
                    break;

                case Visibility::Public:
                    visibility = 1;
                    break;

                default:
                    throw std::runtime_error(
                        "Invalid field visibility"
                    );
            }

            output.write(
                reinterpret_cast<const char*>(
                    &visibility
                ),
                sizeof(visibility)
            );
        }
    }

    if (
        bytecode.enums.size() >
        std::numeric_limits<std::uint32_t>::max()
    ) {
        throw std::runtime_error(
            "Too many enums in visibility metadata"
        );
    }

    const std::uint32_t enumMetadataCount =
        static_cast<std::uint32_t>(
            bytecode.enums.size()
        );

    output.write(
        reinterpret_cast<const char*>(
            &enumMetadataCount
        ),
        sizeof(enumMetadataCount)
    );

    for (
        const EnumInfo& enumInfo :
        bytecode.enums
    ) {
        if (
            enumInfo.fields.size() >
            std::numeric_limits<std::uint32_t>::max()
        ) {
            throw std::runtime_error(
                "Too many enum fields in visibility metadata"
            );
        }

        const std::uint32_t fieldCount =
            static_cast<std::uint32_t>(
                enumInfo.fields.size()
            );

        output.write(
            reinterpret_cast<const char*>(
                &fieldCount
            ),
            sizeof(fieldCount)
        );

        for (
            const FieldInfo& field :
            enumInfo.fields
        ) {
            std::uint8_t visibility;

            switch (field.visibility) {
                case Visibility::Private:
                    visibility = 0;
                    break;

                case Visibility::Public:
                    visibility = 1;
                    break;

                default:
                    throw std::runtime_error(
                        "Invalid enum field visibility"
                    );
            }

            output.write(
                reinterpret_cast<const char*>(
                    &visibility
                ),
                sizeof(visibility)
            );
        }
    }

    const char declaredClassMetadataMagic[4] = {
        'K',
        'I',
        'R',
        'D'
    };

    output.write(
        declaredClassMetadataMagic,
        sizeof(declaredClassMetadataMagic)
    );

    std::uint32_t declaredClassCount = 0;

    for (
        const ClassInfo& classInfo :
        bytecode.classes
    ) {
        if (classInfo.isDeclared) {
            ++declaredClassCount;
        }
    }

    output.write(
        reinterpret_cast<const char*>(
            &declaredClassCount
        ),
        sizeof(declaredClassCount)
    );

    for (
        const ClassInfo& classInfo :
        bytecode.classes
    ) {
        if (!classInfo.isDeclared) {
            continue;
        }

        output.write(
            reinterpret_cast<const char*>(
                &classInfo.id
            ),
            sizeof(classInfo.id)
        );
    }

    if (!output) {
        throw std::runtime_error(
            "failed while writing bytecode"
        );
    }
}