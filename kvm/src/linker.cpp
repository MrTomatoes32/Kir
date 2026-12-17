#include "linker.hpp"
#include "decoder.hpp"
#include "path.hpp"
#include "stdlib_archive.hpp"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

static std::filesystem::path normalizePath(
    const std::filesystem::path& path
) {
    return std::filesystem::absolute(
        path
    ).lexically_normal();
}

static std::filesystem::path getKirHomePath() {
#ifdef _WIN32
    const wchar_t* value = _wgetenv(L"KIR_HOME");

    if (value == nullptr || *value == L'\0') {
        return {};
    }

    return std::filesystem::path(value);
#else
    const char* value = std::getenv("KIR_HOME");

    if (value == nullptr || *value == '\0') {
        return {};
    }

    return KirPath::fromUtf8(value);
#endif
}

static std::filesystem::path resolveImportPath(
    const std::filesystem::path& baseDirectory,
    const std::string& moduleName
) {
    const std::filesystem::path rawPath =
        KirPath::fromUtf8(moduleName);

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

    std::vector<std::filesystem::path> searchDirectories;

    const std::filesystem::path kirHome =
        getKirHomePath();

    if (!kirHome.empty()) {
        const std::filesystem::path stdlibRoot =
            KirStdlibArchive::getStdlibRoot();

        if (!stdlibRoot.empty()) {
            searchDirectories.push_back(stdlibRoot);
        }
    }

    for (
        std::filesystem::path directory = baseDirectory;
        !directory.empty();
        directory = directory.parent_path()
    ) {
        searchDirectories.push_back(directory);

        if (directory == directory.root_path()) {
            break;
        }
    }

    std::vector<std::filesystem::path> candidates;

    for (
        const std::filesystem::path& directory :
        searchDirectories
    ) {
        if (rawPath.extension() == ".bkir") {
            candidates.push_back(
                directory / rawPath
            );
        }
        else {
            // Module path as written.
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

            // Filename-only fallback.
            candidates.push_back(
                directory /
                (
                    KirPath::toUtf8(rawPath.filename()) +
                    ".bkir"
                )
            );
        }
    }

    std::error_code error;

    for (
        const std::filesystem::path& candidate :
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
        KirPath::toUtf8(baseDirectory) +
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
        KirPath::toUtf8(normalized);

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
        readBytecode(normalized);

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
        KirPath::toUtf8(
            normalizePath(importPath)
        );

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

static bool sameFieldDefinition(
    const FieldInfo& left,
    const FieldInfo& right
) {
    return
        left.name == right.name &&
        left.index == right.index &&
        left.type == right.type &&
        left.nullable == right.nullable &&
        left.isArray == right.isArray &&
        left.elementType == right.elementType &&
        left.className == right.className &&
        left.elementClassName == right.elementClassName;
}

static bool sameClassDefinition(
    const ClassInfo& left,
    const Bytecode& leftModule,
    const ClassInfo& right,
    const Bytecode& rightModule
) {
    if (
        left.name != right.name ||
        left.hasBaseClass != right.hasBaseClass ||
        left.fields.size() != right.fields.size()
    ) {
        return false;
    }

    if (left.hasBaseClass) {
        if (
            left.baseClassId >= leftModule.classes.size() ||
            right.baseClassId >= rightModule.classes.size()
        ) {
            return false;
        }

        if (
            leftModule.classes[left.baseClassId].name !=
            rightModule.classes[right.baseClassId].name
        ) {
            return false;
        }
    }

    for (
        std::size_t i = 0;
        i < left.fields.size();
        ++i
    ) {
        if (
            !sameFieldDefinition(
                left.fields[i],
                right.fields[i]
            )
        ) {
            return false;
        }
    }

    return true;
}

static bool sameClassMethodSignature(
    const FunctionInfo& left,
    const FunctionInfo& right
) {
    return
        left.name == right.name &&
        left.ownerClassId == right.ownerClassId &&
        left.hasOwnerClassId == right.hasOwnerClassId &&
        left.isConstructor == right.isConstructor &&
        left.parameterCount == right.parameterCount &&
        left.parameterTypes == right.parameterTypes &&
        left.isExtern == right.isExtern &&
        left.isVariadic == right.isVariadic &&
        left.isAsync == right.isAsync &&
        left.externLibraryPath == right.externLibraryPath &&
        left.hasReturnType == right.hasReturnType &&
        left.returnType == right.returnType;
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
        if (
            importInfo->functionName ==
            moduleInitializerFunctionName
        ) {
            resolvingFunctions[
                moduleIndex
            ][
                localFunctionIndex
            ] = false;

            return noMapping;
        }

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

static void appendModuleInitializers(
    const std::vector<LoadedModule>& modules,
    std::size_t rootModule,
    const std::unordered_map<
        std::string,
        std::size_t
    >& moduleIndices,
    const std::vector<
        std::vector<std::size_t>
    >& functionMaps,
    Bytecode& linked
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
        rootModule >= modules.size()
    ) {
        throw std::runtime_error(
            "Invalid root module"
        );
    }

    std::vector<std::uint8_t> visitState(
        modules.size(),
        0
    );

    std::vector<std::size_t> initializationOrder;

    auto visitModule =
        [&](
            auto&& self,
            std::size_t moduleIndex
        ) -> void {
            if (
                moduleIndex >= modules.size()
            ) {
                throw std::runtime_error(
                    "Invalid module dependency index"
                );
            }

            if (
                visitState[moduleIndex] == 2
            ) {
                return;
            }

            if (
                visitState[moduleIndex] == 1
            ) {
                throw std::runtime_error(
                    "Cyclic module initialization dependency"
                );
            }

            visitState[moduleIndex] = 1;

            const LoadedModule& module =
                modules[moduleIndex];

            for (
                const BytecodeImport& import :
                module.bytecode.imports
            ) {
                const std::size_t dependencyIndex =
                    findImportedModule(
                        module,
                        import,
                        moduleIndices
                    );

                self(
                    self,
                    dependencyIndex
                );
            }

            visitState[moduleIndex] = 2;

            initializationOrder.push_back(
                moduleIndex
            );
        };

    visitModule(
        visitModule,
        rootModule
    );

    const Bytecode& rootBytecode =
        modules[rootModule].bytecode;

    std::size_t rootMainLocalIndex =
        noMapping;

    for (
        std::size_t i = 0;
        i < rootBytecode.functions.size();
        ++i
    ) {
        if (
            isImportedFunction(
                rootBytecode,
                i
            )
        ) {
            continue;
        }

        const FunctionInfo& function =
            rootBytecode.functions[i];

        if (
            function.name != "main" ||
            !function.ownerClass.empty() ||
            function.isConstructor
        ) {
            continue;
        }

        if (
            rootMainLocalIndex != noMapping
        ) {
            throw std::runtime_error(
                "Multiple root entry points named 'main'"
            );
        }

        rootMainLocalIndex = i;
    }

    if (
        rootMainLocalIndex == noMapping
    ) {
        return;
    }

    if (
        rootModule >= functionMaps.size() ||
        rootMainLocalIndex >=
            functionMaps[rootModule].size()
    ) {
        throw std::runtime_error(
            "Invalid root main function mapping"
        );
    }

    const std::size_t rootMainGlobalIndex =
        functionMaps[
            rootModule
        ][
            rootMainLocalIndex
        ];

    if (
        rootMainGlobalIndex == noMapping ||
        rootMainGlobalIndex >= linked.functions.size()
    ) {
        throw std::runtime_error(
            "Invalid linked main function"
        );
    }

    const std::uint16_t mainBodyAddress =
        linked.functions[
            rootMainGlobalIndex
        ].address;

    if (
        linked.functions[
            rootMainGlobalIndex
        ].registerCount == 0
    ) {
        throw std::runtime_error(
            "Root main function has zero registers"
        );
    }

    std::vector<std::uint16_t> initializerFunctions;

    for (
        const std::size_t moduleIndex :
        initializationOrder
    ) {
        const Bytecode& source =
            modules[moduleIndex].bytecode;

        std::size_t localInitializerIndex =
            noMapping;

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
                source.functions[i].name !=
                moduleInitializerFunctionName
            ) {
                continue;
            }

            if (
                localInitializerIndex != noMapping
            ) {
                throw std::runtime_error(
                    "Multiple module initializers found in '" +
                    KirPath::toUtf8(modules[moduleIndex].path) +
                    "'"
                );
            }

            localInitializerIndex = i;
        }

        if (
            localInitializerIndex == noMapping
        ) {
            continue;
        }

        if (
            moduleIndex >= functionMaps.size() ||
            localInitializerIndex >=
                functionMaps[moduleIndex].size()
        ) {
            throw std::runtime_error(
                "Invalid module initializer mapping"
            );
        }

        const std::size_t globalInitializerIndex =
            functionMaps[
                moduleIndex
            ][
                localInitializerIndex
            ];

        if (
            globalInitializerIndex == noMapping ||
            globalInitializerIndex >= linked.functions.size() ||
            globalInitializerIndex > maxValue
        ) {
            throw std::runtime_error(
                "Invalid linked module initializer"
            );
        }

        const FunctionInfo& initializer =
            linked.functions[
                globalInitializerIndex
            ];

        if (
            initializer.isExtern ||
            initializer.parameterCount != 0 ||
            initializer.registerCount == 0
        ) {
            throw std::runtime_error(
                "Invalid module initializer function"
            );
        }

        initializerFunctions.push_back(
            static_cast<std::uint16_t>(
                globalInitializerIndex
            )
        );
    }

    if (
        initializerFunctions.empty()
    ) {
        return;
    }

    const std::size_t startupAddress =
        linked.instructions.size();

    const std::size_t additionalInstructions =
        initializerFunctions.size() + 1;

    if (
        startupAddress > maxValue ||
        additionalInstructions >
            maxValue - startupAddress
    ) {
        throw std::runtime_error(
            "Instruction address limit exceeded by module initializers"
        );
    }

    for (
        const std::uint16_t initializerIndex :
        initializerFunctions
    ) {
        linked.instructions.push_back({
            OpCode::CALL,
            0,
            0,
            0,
            initializerIndex
        });
    }

    linked.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        mainBodyAddress
    });

    linked.functions[
        rootMainGlobalIndex
    ].address =
        static_cast<std::uint16_t>(
            startupAddress
        );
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

    // The same imported class may be present in both the root bytecode and
    // its standalone dependency module. Keep source locations so equal class
    // definitions can be mapped to one runtime class id.
    std::vector<std::size_t> classOriginModules;
    std::vector<std::size_t> classOriginLocalIds;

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

            std::size_t matchingClassId = noMapping;

            for (
                std::size_t existingId = 0;
                existingId < linked.classes.size();
                ++existingId
            ) {
                const std::size_t originModule =
                    classOriginModules[existingId];

                const std::size_t originLocalId =
                    classOriginLocalIds[existingId];

                const Bytecode& originBytecode =
                    modules[originModule].bytecode;

                const ClassInfo& originClass =
                    originBytecode.classes[originLocalId];

                if (
                    sameClassDefinition(
                        sourceClass,
                        source,
                        originClass,
                        originBytecode
                    )
                ) {
                    matchingClassId = existingId;
                    break;
                }
            }

            if (matchingClassId != noMapping) {
                const std::uint16_t globalId =
                    static_cast<std::uint16_t>(matchingClassId);

                classMaps[moduleIndex][sourceClass.id] = globalId;
                classDefinitionMaps[moduleIndex][sourceClass.id] = globalId;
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

            classOriginModules.push_back(moduleIndex);
            classOriginLocalIds.push_back(sourceClass.id);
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
                    KirPath::toUtf8(modules[moduleIndex].path) +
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

            if (!function.ownerClass.empty()) {
                const ClassInfo* ownerClass = nullptr;

                for (
                    const ClassInfo& candidate :
                    source.classes
                ) {
                    if (
                        candidate.name !=
                        function.ownerClass
                    ) {
                        continue;
                    }

                    if (ownerClass != nullptr) {
                        throw std::runtime_error(
                            "Ambiguous owner class '" +
                            function.ownerClass +
                            "' in module '" +
                            KirPath::toUtf8(
                                modules[moduleIndex].path
                            ) +
                            "'"
                        );
                    }

                    ownerClass = &candidate;
                }

                if (ownerClass == nullptr) {
                    if (
                        function.isConstructor ||
                        function.parameterCount == 0 ||
                        function.parameterTypes.size() !=
                            function.parameterCount
                    ) {
                        throw std::runtime_error(
                            "Owner class '" +
                            function.ownerClass +
                            "' not found in module '" +
                            KirPath::toUtf8(
                                modules[moduleIndex].path
                            ) +
                            "'"
                        );
                    }

                    function.isCustomPrimitiveMethod = true;
                }
                else {
                    if (
                        ownerClass->id >=
                        classMaps[moduleIndex].size()
                    ) {
                        throw std::runtime_error(
                            "Invalid owner class id for '" +
                            function.name +
                            "'"
                        );
                    }

                    const std::size_t globalClassId =
                        classMaps[moduleIndex][ownerClass->id];

                    if (
                        globalClassId == noMapping ||
                        globalClassId > maxValue
                    ) {
                        throw std::runtime_error(
                            "Owner class mapping not found for '" +
                            function.name +
                            "'"
                        );
                    }

                    function.ownerClassId =
                        static_cast<std::uint16_t>(
                            globalClassId
                        );

                    function.hasOwnerClassId = true;

                    for (
                        std::size_t existingIndex = 0;
                        existingIndex < linked.functions.size();
                        ++existingIndex
                    ) {
                        if (
                            sameClassMethodSignature(
                                function,
                                linked.functions[existingIndex]
                            )
                        ) {
                            functionMaps[moduleIndex][i] = existingIndex;
                            function.address = 0;
                            function.registerCount = 0;
                            break;
                        }
                    }

                    if (
                        functionMaps[moduleIndex][i] != noMapping
                    ) {
                        continue;
                    }
                }

                if (
                    ownerClass->id >=
                    classMaps[moduleIndex].size()
                ) {
                    throw std::runtime_error(
                        "Invalid owner class id for '" +
                        function.name +
                        "'"
                    );
                }

                const std::size_t globalClassId =
                    classMaps[moduleIndex][ownerClass->id];

                if (
                    globalClassId == noMapping ||
                    globalClassId > maxValue
                ) {
                    throw std::runtime_error(
                        "Owner class mapping not found for '" +
                        function.name +
                        "'"
                    );
                }

                function.ownerClassId =
                    static_cast<std::uint16_t>(
                        globalClassId
                    );

                function.hasOwnerClassId = true;

                // When the root bytecode embeds an imported source module,
                // the standalone dependency .bkir contains the same methods.
                // After their classes are unified, keep just one method body
                // for each identical class signature.
                for (
                    std::size_t existingIndex = 0;
                    existingIndex < linked.functions.size();
                    ++existingIndex
                ) {
                    if (
                        sameClassMethodSignature(
                            function,
                            linked.functions[existingIndex]
                        )
                    ) {
                        functionMaps[moduleIndex][i] = existingIndex;
                        function.address = 0;
                        function.registerCount = 0;
                        break;
                    }
                }

                if (
                    functionMaps[moduleIndex][i] != noMapping
                ) {
                    continue;
                }
            }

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

    appendModuleInitializers(
        modules,
        rootModule,
        moduleIndices,
        functionMaps,
        linked
    );

    return linked;
}

std::size_t Linker::load(
    const std::filesystem::path& path
) {
    return loadModule(
        path,
        modules,
        moduleIndices,
        loading
    );
}

Bytecode Linker::link(
    std::size_t rootModule
) const {
    return linkBytecode(
        modules,
        rootModule,
        moduleIndices
    );
}