#include "vm.hpp"
#include "decoder.hpp"

#include <charconv>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

struct LoadedModule {
    Bytecode bytecode;
    std::filesystem::path path;
};

static constexpr const char* KVM_VERSION = "0.1.0";

static void printHelp() {
    std::cout
        << "Kir Virtual Machine (kvm) "
        << KVM_VERSION
        << "\n\n"
        << "Usage:\n"
        << "  kvm [options] <file.bkir> [args...]\n"
        << "  kvm -v | --version\n"
        << "  kvm -h | --help\n\n"
        << "Options:\n"
        << "  --word-size=32       Use 32-bit word size\n"
        << "  --word-size=64       Use 64-bit word size\n"
        << "  --gc-threshold=N     Collect garbage after N allocations\n"
        << "  --gc-stress          Collect garbage before every allocation\n"
        << "  -v, --version        Show VM version\n"
        << "  -h, --help           Show this help message\n\n"
        << "Arguments after <file.bkir> are passed to the Kir program.\n";
}

static bool parsePositiveSize(
    const std::string& value,
    std::size_t& result
) {
    if (value.empty()) {
        return false;
    }

    unsigned long long parsed = 0;

    const auto conversion = std::from_chars(
        value.data(),
        value.data() + value.size(),
        parsed
    );

    if (
        conversion.ec != std::errc{} ||
        conversion.ptr != value.data() + value.size() ||
        parsed == 0 ||
        parsed > std::numeric_limits<std::size_t>::max()
    ) {
        return false;
    }

    result = static_cast<std::size_t>(parsed);

    return true;
}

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
    const std::filesystem::path rawPath =
        moduleName;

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

    std::vector<std::filesystem::path> baseDirectories;

    for (
        std::filesystem::path directory = baseDirectory;
        !directory.empty();
        directory = directory.parent_path()
    ) {
        baseDirectories.push_back(directory);

        if (directory == directory.root_path()) {
            break;
        }
    }

    std::vector<std::filesystem::path> candidates;

    for (const auto& directory : baseDirectories) {
        if (rawPath.extension() == ".bkir") {
            candidates.push_back(
                directory / rawPath
            );
        }
        else {
            candidates.push_back(
                (
                    directory /
                    rawPath
                ).replace_extension(
                    ".bkir"
                )
            );

            candidates.push_back(
                (
                    directory /
                    slashPath
                ).replace_extension(
                    ".bkir"
                )
            );

            candidates.push_back(
                directory /
                (
                    rawPath.filename().string() +
                    ".bkir"
                )
            );
        }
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
            return normalizePath(candidate);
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

static bool sameGlobalVariable(
    const GlobalVariableInfo& left,
    const GlobalVariableInfo& right
) {
    return
        left.name == right.name &&
        left.moduleName == right.moduleName &&
        left.type == right.type &&
        left.nullable == right.nullable &&
        left.className == right.className;
}

static std::string globalVariableKey(
    const GlobalVariableInfo& global
) {
    return
        global.moduleName +
        '\0' +
        global.name;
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

    if (
        importInfo == nullptr
    ) {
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
            candidate.ownerClass !=
            importInfo->ownerClass
        ) {
            continue;
        }

        if (
            candidate.isConstructor !=
            importInfo->isConstructor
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
    > globalMaps(
        modules.size()
    );

    std::unordered_map<
        std::string,
        std::size_t
    > globalIndices;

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

    std::vector<
        std::vector<std::size_t>
> classDefinitionMaps(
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

        classDefinitionMaps[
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

            bool isImportedClass = false;

            for (
                const BytecodeImport& import :
                source.imports
            ) {
                if (
                    !import.ownerClass.empty() &&
                    import.ownerClass == sourceClass.name
                ) {
                    isImportedClass = true;
                    break;
                }
            }

            if (isImportedClass) {
                continue;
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

            classDefinitionMaps[
                moduleIndex
            ][
                sourceClass.id
            ] =
                globalId;

            linked.classes.push_back(
                std::move(
                    classInfo
                )
            );
        }

        globalMaps[
            moduleIndex
        ].resize(
            source.globals.size(),
            noMapping
        );

        for (
            std::size_t i = 0;
            i < source.globals.size();
            ++i
        ) {
            const GlobalVariableInfo& sourceGlobal =
                source.globals[i];

            const std::string key =
                globalVariableKey(
                    sourceGlobal
                );

            const auto existing =
                globalIndices.find(
                    key
                );

            if (
                existing !=
                globalIndices.end()
            ) {
                const std::size_t globalIndex =
                    existing->second;

                if (
                    !sameGlobalVariable(
                        linked.globals[globalIndex],
                        sourceGlobal
                    )
                ) {
                    throw std::runtime_error(
                        "Conflicting global variable definition: " +
                        sourceGlobal.moduleName +
                        "." +
                        sourceGlobal.name
                    );
                }

                globalMaps[
                    moduleIndex
                ][i] =
                    globalIndex;

                continue;
            }

            if (
                linked.globals.size() >
                maxValue
            ) {
                throw std::runtime_error(
                    "Global variable count limit exceeded"
                );
            }

            const std::size_t globalIndex =
                linked.globals.size();

            linked.globals.push_back(
                sourceGlobal
            );

            globalIndices.emplace(
                key,
                globalIndex
            );

            globalMaps[
                moduleIndex
            ][i] =
                globalIndex;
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
            std::size_t moduleIndex = 0;
            moduleIndex < modules.size();
            ++moduleIndex
        ) {
            const Bytecode& source =
                modules[moduleIndex].bytecode;

            for (
                const ClassInfo& sourceClass :
                source.classes
            ) {
                if (!sourceClass.hasBaseClass) {
                    continue;
                }

                if (
                    sourceClass.id >=
                classDefinitionMaps[moduleIndex].size() ||
                    sourceClass.baseClassId >=
                        classMaps[moduleIndex].size()
                ) {
                    throw std::runtime_error(
                        "Invalid base class id"
                    );
                }

                const std::size_t globalClassId =
                    classDefinitionMaps[
                        moduleIndex
                    ][
                        sourceClass.id
                    ];

                const std::size_t globalBaseClassId =
                    classMaps[
                        moduleIndex
                    ][
                        sourceClass.baseClassId
                    ];

                if (
                    globalClassId == noMapping ||
                    globalClassId >= linked.classes.size() ||
                    globalBaseClassId == noMapping ||
                    globalBaseClassId > maxValue
                ) {
                    throw std::runtime_error(
                        "Invalid base class mapping for class '" +
                        sourceClass.name +
                        "'"
                    );
                }

                linked.classes[
                    globalClassId
                ].hasBaseClass = true;

                linked.classes[
                    globalClassId
                ].baseClassId =
                    static_cast<std::uint16_t>(
                        globalBaseClassId
                    );
            }
        }

        for (
            const BytecodeImport& import :
            source.imports
        ) {
            if (
                import.ownerClass.empty()
            ) {
                continue;
            }

            const auto targetModuleIt =
                moduleIndices.find(
                    import.moduleName
                );

            if (
                targetModuleIt ==
                moduleIndices.end()
            ) {
                throw std::runtime_error(
                    "Imported class module not found: " +
                    import.moduleName
                );
            }

            const std::size_t targetModuleIndex =
                targetModuleIt->second;

            const Bytecode& targetSource =
                modules[
                    targetModuleIndex
                ].bytecode;

            const ClassInfo* targetClass =
                nullptr;

            for (
                const ClassInfo& candidate :
                targetSource.classes
            ) {
                if (
                    candidate.name ==
                    import.ownerClass
                ) {
                    targetClass =
                        &candidate;
                    break;
                }
            }

            if (
                targetClass ==
                nullptr
            ) {
                throw std::runtime_error(
                    "Imported class '" +
                    import.ownerClass +
                    "' not found in module '" +
                    import.moduleName +
                    "'"
                );
            }

            if (
                targetClass->id >=
                classMaps[
                    targetModuleIndex
                ].size()
            ) {
                throw std::runtime_error(
                    "Invalid imported class id"
                );
            }

            const std::size_t globalClassId =
                classMaps[
                    targetModuleIndex
                ][
                    targetClass->id
                ];

            if (
                globalClassId ==
                noMapping ||
                globalClassId >
                maxValue
            ) {
                throw std::runtime_error(
                    "Invalid imported class mapping"
                );
            }

            const ClassInfo* localClass = nullptr;

            for (
                const ClassInfo& candidate :
                source.classes
            ) {
                if (
                    candidate.name !=
                    import.ownerClass
                ) {
                    continue;
                }

                if (localClass != nullptr) {
                    throw std::runtime_error(
                        "Ambiguous local class mapping for imported class '" +
                        import.ownerClass +
                        "'"
                    );
                }

                localClass = &candidate;
            }

            if (localClass == nullptr) {
                throw std::runtime_error(
                    "Imported class stub '" +
                    import.ownerClass +
                    "' not found in module '" +
                    modules[moduleIndex].path.string() +
                    "'"
                );
            }

            const std::size_t localClassId =
                localClass->id;

            if (
                classMaps[
                    moduleIndex
                ][
                    localClassId
                ] !=
                noMapping &&
                classMaps[
                    moduleIndex
                ][
                    localClassId
                ] !=
                globalClassId
            ) {
                throw std::runtime_error(
                    "Conflicting class mapping for imported class '" +
                    import.ownerClass +
                    "'"
                );
            }

            classMaps[
                moduleIndex
            ][
                localClassId
            ] =
                globalClassId;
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
                continue;
            }

            if (
                moduleIndex != rootModule &&
                source.functions[i].name == "main"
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
                std::move(
                    function
                )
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
                case OpCode::LOAD_GLOBAL:
                case OpCode::STORE_GLOBAL: {
                    const std::size_t localIndex =
                        instruction.operand;

                    if (
                        localIndex >=
                        globalMaps[
                            moduleIndex
                        ].size()
                    ) {
                        throw std::runtime_error(
                            "Global variable index out of range"
                        );
                    }

                    const std::size_t globalIndex =
                        globalMaps[
                            moduleIndex
                        ][
                            localIndex
                        ];

                    if (
                        globalIndex == noMapping ||
                        globalIndex > maxValue
                    ) {
                        throw std::runtime_error(
                            "Invalid global variable mapping"
                        );
                    }

                    instruction.operand =
                        static_cast<std::uint16_t>(
                            globalIndex
                        );

                    break;
                }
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

                case OpCode::PUSH_HANDLER:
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

                case OpCode::IS: {
                    if (
                        instruction.src2 ==
                        static_cast<std::uint8_t>(
                            IsTargetKind::Class
                        )
                    ) {
                        const std::size_t localClassId =
                            instruction.operand;

                        if (
                            localClassId >=
                            classMaps[moduleIndex].size()
                        ) {
                            throw std::runtime_error(
                                "Class index out of range in IS"
                            );
                        }

                        const std::size_t globalClassId =
                            classMaps[
                                moduleIndex
                            ][
                                localClassId
                            ];

                        if (
                            globalClassId == noMapping ||
                            globalClassId > maxValue
                        ) {
                            throw std::runtime_error(
                                "Invalid class mapping in IS"
                            );
                        }

                        instruction.operand =
                            static_cast<std::uint16_t>(
                                globalClassId
                            );
                    }
                    else if (
                        instruction.src2 ==
                        static_cast<std::uint8_t>(
                            IsTargetKind::ValueType
                        )
                    ) {
                        if (
                            instruction.operand >
                            static_cast<std::uint16_t>(
                                ValueType::Array
                            )
                        ) {
                            throw std::runtime_error(
                                "Invalid value type in IS"
                            );
                        }
                    }
                    else {
                        throw std::runtime_error(
                            "Invalid IS target kind"
                        );
                    }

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

int main(int argc, char* argv[]) {
    unsigned int wordSizeBits = sizeof(void*) * 8;

    std::size_t gcThreshold = 1024;

    bool gcStress = false;
    bool optionsEnded = false;

    int argIndex = 1;

    std::string path;

    for (; argIndex < argc; ++argIndex) {
        const std::string argument = argv[argIndex];

        if (!optionsEnded && argument == "--") {
            optionsEnded = true;
            continue;
        }

        if (!optionsEnded) {
            if (
                argument == "-h" ||
                argument == "--help" ||
                argument == "-help"
            ) {
                printHelp();
                return 0;
            }

            if (
                argument == "-v" ||
                argument == "--version" ||
                argument == "-version"
            ) {
                std::cout
                    << "Kir Virtual Machine \xC2\xA9 "
                    << KVM_VERSION
                    << '\n';

                return 0;
            }

            if (argument == "--word-size=32") {
                wordSizeBits = 32;
                continue;
            }

            if (argument == "--word-size=64") {
                wordSizeBits = 64;
                continue;
            }

            if (argument == "--gc-stress") {
                gcStress = true;
                continue;
            }

            constexpr const char* gcThresholdPrefix =
                "--gc-threshold=";

            if (
                argument.rfind(
                    gcThresholdPrefix,
                    0
                ) == 0
            ) {
                const std::string value =
                    argument.substr(
                        std::char_traits<char>::length(
                            gcThresholdPrefix
                        )
                    );

                if (
                    !parsePositiveSize(
                        value,
                        gcThreshold
                    )
                ) {
                    std::cerr
                        << "kvm: invalid GC threshold: "
                        << value
                        << '\n';

                    return 1;
                }

                continue;
            }

            if (
                !argument.empty() &&
                argument[0] == '-'
            ) {
                std::cerr
                    << "kvm: unknown option: "
                    << argument
                    << "\nUse 'kvm --help' to see available options.\n";

                return 1;
            }
        }

        path = argument;
        ++argIndex;
        break;
    }

    if (path.empty()) {
        std::cerr << "kvm: no input file specified.\n\n";
        printHelp();
        return 1;
    }

    try {
        std::vector<LoadedModule> modules;

        std::unordered_map<
            std::string,
            std::size_t
        > moduleIndices;

        std::unordered_set<std::string> loading;

        const std::size_t rootModule = loadModule(
            path,
            modules,
            moduleIndices,
            loading
        );

        Bytecode bytecode = linkBytecode(
            modules,
            rootModule,
            moduleIndices
        );

        std::vector<std::string> arguments;

        for (int i = argIndex; i < argc; ++i) {
            arguments.emplace_back(argv[i]);
        }

        VM vm(
            wordSizeBits,
            gcThreshold,
            gcStress
        );

        vm.run(bytecode, arguments);

        return 0;
    }
    catch (const std::exception& error) {
        std::cerr
            << "kvm: "
            << error.what()
            << '\n';

        return 1;
    }
}