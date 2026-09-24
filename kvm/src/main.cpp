#include "vm.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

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

    input.read(
        value.data(),
        static_cast<std::streamsize>(size)
    );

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
            "Invalid value type"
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

    if (
        value >
        static_cast<std::uint8_t>(
            ValueType::Array
        )
    ) {
        throw std::runtime_error(
            "Invalid function value type"
        );
    }

    return static_cast<ValueType>(
        value
    );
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

    function.address =
        readUInt16(input);

    function.parameterCount =
        readUInt8(input);

    function.registerCount =
        readUInt8(input);

    const std::uint8_t isExtern =
        readUInt8(input);

    if (isExtern > 1) {
        throw std::runtime_error(
            "Invalid extern flag"
        );
    }

    function.isExtern =
        isExtern != 0;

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

    return import;
}

static Bytecode readBytecode(
    const std::string& path
) {
    std::ifstream input(
        path,
        std::ios::binary
    );

    if (!input) {
        throw std::runtime_error(
            "cannot open file: " + path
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

            default:
                throw std::runtime_error(
                    "Unknown constant type"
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
            readFunction(input)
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

        instruction.dst =
            readUInt8(input);

        instruction.src1 =
            readUInt8(input);

        instruction.src2 =
            readUInt8(input);

        instruction.operand =
            readUInt16(input);

        bytecode.instructions.push_back(
            instruction
        );
    }

    return bytecode;
}

struct LoadedModule {
    Bytecode bytecode;
    std::filesystem::path path;
};

static std::filesystem::path normalizePath(
    const std::filesystem::path& path
) {
    return std::filesystem::absolute(
        path
    ).lexically_normal();
}

static std::filesystem::path resolveImportPath(
    const std::filesystem::path& baseDirectory,
    const std::string& moduleName
) {
    std::vector<std::filesystem::path> candidates;

    const std::filesystem::path rawPath =
        moduleName;

    if (
        rawPath.extension() ==
        ".bkir"
    ) {
        candidates.push_back(
            baseDirectory / rawPath
        );
    }
    else {
        candidates.push_back(
            (
                baseDirectory /
                rawPath
            ).replace_extension(
                ".bkir"
            )
        );

        std::string slashPath =
            moduleName;

        for (
            char& character :
            slashPath
        ) {
            if (character == '.') {
                character = '/';
            }
        }

        candidates.push_back(
            (
                baseDirectory /
                slashPath
            ).replace_extension(
                ".bkir"
            )
        );

        candidates.push_back(
            baseDirectory /
            (
                rawPath.filename().string() +
                ".bkir"
            )
        );
    }

    std::error_code error;

    for (
        const auto& candidate :
        candidates
    ) {
        if (
            std::filesystem::is_regular_file(
                candidate,
                error
            )
        ) {
            return normalizePath(
                candidate
            );
        }

        error.clear();
    }

    throw std::runtime_error(
        "Cannot find imported module '" +
        moduleName +
        "' from '" +
        baseDirectory.string() +
        "'"
    );
}

static std::size_t loadModule(
    const std::filesystem::path& path,
    std::vector<LoadedModule>& modules,
    std::unordered_map<
        std::string,
        std::size_t
    >& moduleIndices,
    std::unordered_set<
        std::string
    >& loading
) {
    const std::filesystem::path normalized =
        normalizePath(path);

    const std::string key =
        normalized.string();

    if (
        loading.find(key) !=
        loading.end()
    ) {
        throw std::runtime_error(
            "Cyclic module import: " +
            key
        );
    }

    const auto existing =
        moduleIndices.find(key);

    if (
        existing !=
        moduleIndices.end()
    ) {
        return existing->second;
    }

    loading.insert(key);

    LoadedModule module;

    module.path =
        normalized;

    module.bytecode =
        readBytecode(
            normalized.string()
        );

    const std::size_t index =
        modules.size();

    modules.push_back(
        std::move(module)
    );

    moduleIndices.emplace(
        key,
        index
    );

    const std::filesystem::path baseDirectory =
        normalized.parent_path();

    for (
        const BytecodeImport& import :
        modules[index].bytecode.imports
    ) {
        const std::filesystem::path importPath =
            resolveImportPath(
                baseDirectory,
                import.moduleName
            );

        loadModule(
            importPath,
            modules,
            moduleIndices,
            loading
        );
    }

    loading.erase(key);

    return index;
}

static bool isImportedFunction(
    const Bytecode& bytecode,
    std::size_t functionIndex
) {
    for (
        const BytecodeImport& import :
        bytecode.imports
    ) {
        if (
            import.functionIndex ==
            functionIndex
        ) {
            return true;
        }
    }

    return false;
}

static std::size_t findImportedModule(
    const LoadedModule& sourceModule,
    const BytecodeImport& import,
    const std::unordered_map<
        std::string,
        std::size_t
    >& moduleIndices
) {
    const std::filesystem::path importPath =
        resolveImportPath(
            sourceModule.path.parent_path(),
            import.moduleName
        );

    const std::string key =
        normalizePath(
            importPath
        ).string();

    const auto iterator =
        moduleIndices.find(key);

    if (
        iterator ==
        moduleIndices.end()
    ) {
        throw std::runtime_error(
            "Loaded imported module is missing: " +
            import.moduleName
        );
    }

    return iterator->second;
}

static bool sameParameterTypes(
    const FunctionInfo& left,
    const FunctionInfo& right
) {
    if (
        left.parameterTypes.size() !=
        right.parameterTypes.size()
    ) {
        return false;
    }

    for (
        std::size_t i = 0;
        i < left.parameterTypes.size();
        ++i
    ) {
        if (
            left.parameterTypes[i] !=
            right.parameterTypes[i]
        ) {
            return false;
        }
    }

    return true;
}

static std::size_t resolveFunctionGlobal(
    std::size_t moduleIndex,
    std::size_t localFunctionIndex,
    const std::vector<LoadedModule>& modules,
    const std::unordered_map<
        std::string,
        std::size_t
    >& moduleIndices,
    std::vector<
        std::vector<std::size_t>
    >& functionMaps,
    std::vector<
        std::vector<bool>
    >& resolvingFunctions
) {
    const std::size_t noMapping =
        std::numeric_limits<
            std::size_t
        >::max();

    std::size_t& mapping =
        functionMaps[
            moduleIndex
        ][
            localFunctionIndex
        ];

    if (
        mapping != noMapping
    ) {
        return mapping;
    }

    if (
        resolvingFunctions[
            moduleIndex
        ][
            localFunctionIndex
        ]
    ) {
        throw std::runtime_error(
            "Cyclic imported function resolution"
        );
    }

    resolvingFunctions[
        moduleIndex
    ][
        localFunctionIndex
    ] = true;

    const Bytecode& sourceBytecode =
        modules[moduleIndex].bytecode;

    const FunctionInfo& sourceFunction =
        sourceBytecode.functions[
            localFunctionIndex
        ];

    const BytecodeImport* importInfo =
        nullptr;

    for (
        const BytecodeImport& import :
        sourceBytecode.imports
    ) {
        if (
            import.functionIndex ==
            localFunctionIndex
        ) {
            importInfo =
                &import;

            break;
        }
    }

    if (importInfo == nullptr) {
        throw std::runtime_error(
            "Internal linker error: "
            "function is not an import"
        );
    }

    const std::size_t targetModule =
        findImportedModule(
            modules[moduleIndex],
            *importInfo,
            moduleIndices
        );

    const Bytecode& targetBytecode =
        modules[targetModule].bytecode;

    std::size_t targetFunction =
        noMapping;

    for (
        std::size_t i = 0;
        i < targetBytecode.functions.size();
        ++i
    ) {
        if (
            isImportedFunction(
                targetBytecode,
                i
            )
        ) {
            continue;
        }

        const FunctionInfo& candidate =
            targetBytecode.functions[i];

        if (
            candidate.name !=
            importInfo->functionName
        ) {
            continue;
        }

        if (
            candidate.parameterCount !=
            sourceFunction.parameterCount
        ) {
            continue;
        }

        if (
            !sameParameterTypes(
                candidate,
                sourceFunction
            )
        ) {
            continue;
        }

        if (
            targetFunction !=
            noMapping
        ) {
            throw std::runtime_error(
                "Ambiguous imported function '" +
                importInfo->moduleName +
                "." +
                importInfo->functionName +
                "'"
            );
        }

        targetFunction =
            i;
    }

    if (
        targetFunction ==
        noMapping
    ) {
        throw std::runtime_error(
            "Imported function '" +
            importInfo->moduleName +
            "." +
            importInfo->functionName +
            "' not found"
        );
    }

    mapping =
        resolveFunctionGlobal(
            targetModule,
            targetFunction,
            modules,
            moduleIndices,
            functionMaps,
            resolvingFunctions
        );

    resolvingFunctions[
        moduleIndex
    ][
        localFunctionIndex
    ] = false;

    return mapping;
}

static Bytecode linkBytecode(
    const std::vector<LoadedModule>& modules,
    std::size_t rootModule,
    const std::unordered_map<
        std::string,
        std::size_t
    >& moduleIndices
) {
    const std::size_t noMapping =
        std::numeric_limits<
            std::size_t
        >::max();

    const std::size_t maxValue =
        std::numeric_limits<
            std::uint16_t
        >::max();

    if (
        rootModule >=
        modules.size()
    ) {
        throw std::runtime_error(
            "Invalid root module"
        );
    }

    Bytecode linked;

    std::vector<
        std::size_t
    > instructionBases(
        modules.size(),
        0
    );

    std::vector<
        std::vector<std::size_t>
    > constantMaps(
        modules.size()
    );

    std::vector<
        std::vector<std::size_t>
    > functionMaps(
        modules.size()
    );

    std::vector<
        std::vector<bool>
    > resolvingFunctions(
        modules.size()
    );

    std::vector<
        std::vector<std::size_t>
    > classMaps(
        modules.size()
    );

    std::size_t instructionTotal = 0;

    for (
        std::size_t moduleIndex = 0;
        moduleIndex < modules.size();
        ++moduleIndex
    ) {
        instructionBases[
            moduleIndex
        ] =
            instructionTotal;

        instructionTotal +=
            modules[moduleIndex]
                .bytecode
                .instructions
                .size();

        if (
            instructionTotal >
            maxValue
        ) {
            throw std::runtime_error(
                "Instruction address limit exceeded"
            );
        }
    }

    for (
        std::size_t moduleIndex = 0;
        moduleIndex < modules.size();
        ++moduleIndex
    ) {
        const Bytecode& source =
            modules[moduleIndex].bytecode;

        constantMaps[
            moduleIndex
        ].resize(
            source.constantPool.constants.size(),
            noMapping
        );

        for (
            std::size_t i = 0;
            i < source.constantPool.constants.size();
            ++i
        ) {
            const std::uint16_t globalIndex =
                linked.constantPool.add(
                    source.constantPool.constants[i]
                );

            constantMaps[
                moduleIndex
            ][i] =
                globalIndex;
        }

        classMaps[
            moduleIndex
        ].resize(
            static_cast<std::size_t>(
                maxValue
            ) + 1,
            noMapping
        );

        for (
            const ClassInfo& sourceClass :
            source.classes
        ) {
            if (
                sourceClass.id >=
                classMaps[
                    moduleIndex
                ].size()
            ) {
                throw std::runtime_error(
                    "Invalid class id"
                );
            }

            if (
                linked.classes.size() >=
                maxValue
            ) {
                throw std::runtime_error(
                    "Class count limit exceeded"
                );
            }

            ClassInfo classInfo =
                sourceClass;

            const std::uint16_t globalId =
                static_cast<std::uint16_t>(
                    linked.classes.size()
                );

            classInfo.id =
                globalId;

            classMaps[
                moduleIndex
            ][
                sourceClass.id
            ] =
                globalId;

            linked.classes.push_back(
                std::move(classInfo)
            );
        }

        functionMaps[
            moduleIndex
        ].resize(
            source.functions.size(),
            noMapping
        );

        resolvingFunctions[
            moduleIndex
        ].resize(
            source.functions.size(),
            false
        );
    }

    for (
        std::size_t moduleIndex = 0;
        moduleIndex < modules.size();
        ++moduleIndex
    ) {
        const Bytecode& source =
            modules[moduleIndex].bytecode;

        for (
            std::size_t i = 0;
            i < source.functions.size();
            ++i
        ) {
            if (
                isImportedFunction(
                    source,
                    i
                )
            ) {
                continue;
            }

            if (
                linked.functions.size() >=
                maxValue
            ) {
                throw std::runtime_error(
                    "Function count limit exceeded"
                );
            }

            FunctionInfo function =
                source.functions[i];

            if (
                !function.isExtern
            ) {
                const std::size_t address =
                    instructionBases[
                        moduleIndex
                    ] +
                    function.address;

                if (
                    address >
                    maxValue
                ) {
                    throw std::runtime_error(
                        "Function address limit exceeded"
                    );
                }

                function.address =
                    static_cast<
                        std::uint16_t
                    >(address);
            }

            const std::size_t globalIndex =
                linked.functions.size();

            linked.functions.push_back(
                std::move(function)
            );

            functionMaps[
                moduleIndex
            ][i] =
                globalIndex;
        }
    }

    for (
        std::size_t moduleIndex = 0;
        moduleIndex < modules.size();
        ++moduleIndex
    ) {
        const Bytecode& source =
            modules[moduleIndex].bytecode;

        for (
            std::size_t i = 0;
            i < source.functions.size();
            ++i
        ) {
            if (
                isImportedFunction(
                    source,
                    i
                )
            ) {
                resolveFunctionGlobal(
                    moduleIndex,
                    i,
                    modules,
                    moduleIndices,
                    functionMaps,
                    resolvingFunctions
                );
            }
        }
    }

    linked.instructions.reserve(
        instructionTotal
    );

    for (
        std::size_t moduleIndex = 0;
        moduleIndex < modules.size();
        ++moduleIndex
    ) {
        const Bytecode& source =
            modules[moduleIndex].bytecode;

        const std::size_t instructionBase =
            instructionBases[
                moduleIndex
            ];

        for (
            std::size_t i = 0;
            i < source.instructions.size();
            ++i
        ) {
            Instruction instruction =
                source.instructions[i];

            switch (
                instruction.opcode
            ) {
                case OpCode::LOAD_CONST: {
                    if (
                        instruction.operand >=
                        constantMaps[
                            moduleIndex
                        ].size()
                    ) {
                        throw std::runtime_error(
                            "Constant index out of range"
                        );
                    }

                    const std::size_t mapped =
                        constantMaps[
                            moduleIndex
                        ][
                            instruction.operand
                        ];

                    if (
                        mapped ==
                        noMapping ||
                        mapped >
                        maxValue
                    ) {
                        throw std::runtime_error(
                            "Invalid constant mapping"
                        );
                    }

                    instruction.operand =
                        static_cast<
                            std::uint16_t
                        >(mapped);

                    break;
                }

                case OpCode::CALL: {
                    const std::size_t localIndex =
                        instruction.operand;

                    if (
                        localIndex >=
                        functionMaps[
                            moduleIndex
                        ].size()
                    ) {
                        throw std::runtime_error(
                            "Function index out of range"
                        );
                    }

                    const std::size_t globalIndex =
                        functionMaps[
                            moduleIndex
                        ][
                            localIndex
                        ];

                    if (
                        globalIndex ==
                        noMapping ||
                        globalIndex >
                        maxValue
                    ) {
                        throw std::runtime_error(
                            "Invalid function mapping"
                        );
                    }

                    instruction.operand =
                        static_cast<
                            std::uint16_t
                        >(globalIndex);

                    break;
                }

                case OpCode::JUMP:
                case OpCode::JUMP_IF_FALSE: {
                    if (
                        instruction.operand >=
                        source.instructions.size()
                    ) {
                        throw std::runtime_error(
                            "Jump target out of range"
                        );
                    }

                    const std::size_t target =
                        instructionBase +
                        instruction.operand;

                    if (
                        target >
                        maxValue
                    ) {
                        throw std::runtime_error(
                            "Jump address limit exceeded"
                        );
                    }

                    instruction.operand =
                        static_cast<
                            std::uint16_t
                        >(target);

                    break;
                }

                case OpCode::NEW_OBJECT: {
                    const std::size_t localClassId =
                        instruction.operand;

                    if (
                        localClassId >=
                        classMaps[
                            moduleIndex
                        ].size()
                    ) {
                        throw std::runtime_error(
                            "Class index out of range"
                        );
                    }

                    const std::size_t globalClassId =
                        classMaps[
                            moduleIndex
                        ][
                            localClassId
                        ];

                    if (
                        globalClassId ==
                        noMapping ||
                        globalClassId >
                        maxValue
                    ) {
                        throw std::runtime_error(
                            "Invalid class mapping"
                        );
                    }

                    instruction.operand =
                        static_cast<
                            std::uint16_t
                        >(globalClassId);

                    break;
                }

                default:
                    break;
            }

            linked.instructions.push_back(
                instruction
            );
        }
    }

    return linked;
}

int main(
    int argc,
    char* argv[]
) {
    if (argc < 2) {
        std::cerr
            << "Usage: kvm <file.bkir> [args...]\n";

        return 1;
    }

    const std::string path =
        argv[1];

    try {
        std::vector<LoadedModule> modules;

        std::unordered_map<
            std::string,
            std::size_t
        > moduleIndices;

        std::unordered_set<
            std::string
        > loading;

        const std::size_t rootModule =
            loadModule(
                path,
                modules,
                moduleIndices,
                loading
            );

        Bytecode bytecode =
            linkBytecode(
                modules,
                rootModule,
                moduleIndices
            );

        std::vector<std::string> arguments;

        for (
            int i = 2;
            i < argc;
            ++i
        ) {
            arguments.emplace_back(
                argv[i]
            );
        }

        VM vm;

        vm.run(
            bytecode,
            arguments
        );

        return 0;
    }
    catch (
        const std::exception& error
    ) {
        std::cerr
            << "kvm: "
            << error.what()
            << '\n';

        return 1;
    }
}