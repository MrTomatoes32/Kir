#include "vm.hpp"
#include "decoder.hpp"

#include <cstdint>
#include <filesystem>
#include <iostream>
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

    std::cerr
        << "[LINK DEBUG] resolveFunctionGlobal("
        << "module="
        << moduleIndex
        << ", function="
        << localFunctionIndex
        << ")"
        << '\n';

    if (
        moduleIndex >=
        modules.size()
    ) {
        throw std::runtime_error(
            "Invalid module index during function resolution"
        );
    }

    if (
        localFunctionIndex >=
        modules[moduleIndex]
            .bytecode
            .functions
            .size()
    ) {
        throw std::runtime_error(
            "Invalid function index during function resolution"
        );
    }

    std::size_t& mapping =
        functionMaps[
            moduleIndex
        ][
            localFunctionIndex
        ];

    if (
        mapping != noMapping
    ) {
        std::cerr
            << "[LINK DEBUG] already mapped -> global="
            << mapping
            << '\n';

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
        modules[
            moduleIndex
        ].bytecode;

    const FunctionInfo& sourceFunction =
        sourceBytecode.functions[
            localFunctionIndex
        ];

    std::cerr
        << "[LINK DEBUG] source function:"
        << " name='"
        << sourceFunction.name
        << "'"
        << " params="
        << static_cast<int>(
            sourceFunction.parameterCount
        )
        << " registers="
        << static_cast<int>(
            sourceFunction.registerCount
        )
        << " address="
        << sourceFunction.address
        << " extern="
        << sourceFunction.isExtern
        << '\n';

    const BytecodeImport* importInfo =
        nullptr;

    for (
        const BytecodeImport& import :
        sourceBytecode.imports
    ) {
        std::cerr
            << "[LINK DEBUG] checking import:"
            << " module='"
            << import.moduleName
            << "'"
            << " function='"
            << import.functionName
            << "'"
            << " functionIndex="
            << import.functionIndex
            << " ownerClass='"
            << import.ownerClass
            << "'"
            << '\n';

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
        resolvingFunctions[
            moduleIndex
        ][
            localFunctionIndex
        ] = false;

        throw std::runtime_error(
            "Internal linker error: "
            "function is not an import"
        );
    }

    std::cerr
        << "[LINK DEBUG] import selected:"
        << " module='"
        << importInfo->moduleName
        << "'"
        << " function='"
        << importInfo->functionName
        << "'"
        << " ownerClass='"
        << importInfo->ownerClass
        << "'"
        << '\n';

    const std::size_t targetModule =
        findImportedModule(
            modules[
                moduleIndex
            ],
            *importInfo,
            moduleIndices
        );

    std::cerr
        << "[LINK DEBUG] target module="
        << targetModule
        << " path='"
        << modules[
            targetModule
        ].path.string()
        << "'"
        << '\n';

    const Bytecode& targetBytecode =
        modules[
            targetModule
        ].bytecode;

    std::size_t targetFunction =
        noMapping;

    for (
        std::size_t i = 0;
        i < targetBytecode.functions.size();
        ++i
    ) {
        const FunctionInfo& candidate =
            targetBytecode.functions[i];

        std::cerr
            << "[LINK DEBUG] candidate ["
            << i
            << "]"
            << " name='"
            << candidate.name
            << "'"
            << " params="
            << static_cast<int>(
                candidate.parameterCount
            )
            << " registers="
            << static_cast<int>(
                candidate.registerCount
            )
            << " address="
            << candidate.address
            << " extern="
            << candidate.isExtern
            << '\n';

        if (
            isImportedFunction(
                targetBytecode,
                i
            )
        ) {
            std::cerr
                << "[LINK DEBUG]   skip: candidate is itself an import"
                << '\n';

            continue;
        }

        if (
            candidate.name !=
            importInfo->functionName
        ) {
            std::cerr
                << "[LINK DEBUG]   skip: name mismatch"
                << '\n';

            continue;
        }

        if (
            candidate.ownerClass !=
            importInfo->ownerClass
        ) {
            std::cerr
                << "[LINK DEBUG]   skip: owner class mismatch"
                << '\n';

            continue;
        }

        if (
            candidate.isConstructor !=
            importInfo->isConstructor
        ) {
            std::cerr
                << "[LINK DEBUG]   skip: constructor mismatch"
                << '\n';

            continue;
        }

        if (
            candidate.parameterCount !=
            sourceFunction.parameterCount
        ) {
            std::cerr
                << "[LINK DEBUG]   skip: parameter count mismatch"
                << " candidate="
                << static_cast<int>(
                    candidate.parameterCount
                )
                << " source="
                << static_cast<int>(
                    sourceFunction.parameterCount
                )
                << '\n';

            continue;
        }

        if (
            !sameParameterTypes(
                candidate,
                sourceFunction
            )
        ) {
            std::cerr
                << "[LINK DEBUG]   skip: parameter type mismatch"
                << '\n';

            continue;
        }

        if (
            targetFunction !=
            noMapping
        ) {
            resolvingFunctions[
                moduleIndex
            ][
                localFunctionIndex
            ] = false;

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

        std::cerr
            << "[LINK DEBUG]   MATCH -> targetFunction="
            << targetFunction
            << '\n';
    }

    if (
        targetFunction ==
        noMapping
    ) {
        resolvingFunctions[
            moduleIndex
        ][
            localFunctionIndex
        ] = false;

        throw std::runtime_error(
            "Imported function '" +
            importInfo->moduleName +
            "." +
            importInfo->functionName +
            "' not found"
        );
    }

    std::cerr
        << "[LINK DEBUG] resolving target:"
        << " module="
        << targetModule
        << " function="
        << targetFunction
        << '\n';

    mapping =
        resolveFunctionGlobal(
            targetModule,
            targetFunction,
            modules,
            moduleIndices,
            functionMaps,
            resolvingFunctions
        );

    std::cerr
        << "[LINK DEBUG] FINAL:"
        << " module="
        << moduleIndex
        << " function="
        << localFunctionIndex
        << " -> global="
        << mapping
        << '\n';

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
                std::move(
                    classInfo
                )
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

            const std::size_t localClassId =
                targetClass->id;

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

        for (
            std::size_t i = 0;
            i < bytecode.functions.size();
            ++i
        ) {
            const auto& function =
                bytecode.functions[i];

            (void)function;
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