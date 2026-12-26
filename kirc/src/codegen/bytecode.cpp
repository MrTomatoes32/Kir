#include "bytecode.hpp"
#include "optimizer.hpp"

#include "path.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>
#include <filesystem>
#include <iostream>

namespace {

std::uint16_t instructionAddress(
    std::size_t value
) {
    if (
        value >
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Instruction address limit exceeded"
        );
    }

    return static_cast<std::uint16_t>(
        value
    );
}

Type makeTaskType(
    bool hasResult,
    const Type& resultType
) {
    Type task;
    task.valueType = ValueType::UInt;
    task.isTask = true;

    if (hasResult) {
        task.taskResultType =
            std::make_shared<Type>(resultType);
    }
    else {
        task.isVoid = true;
    }

    return task;
}

std::string genericSpecializationName(
    const std::string& name,
    const std::vector<Type>& arguments
) {
    std::ostringstream output;

    output
        << name
        << '<';

    for (
        std::size_t i = 0;
        i < arguments.size();
        ++i
    ) {
        if (i != 0) {
            output << ", ";
        }

        output << BytecodeGenerator::typeName(
            arguments[i]
        );
    }

    output << '>';

    return output.str();
}

Type makeGenericClassType(
    const ClassDeclaration& classDeclaration
) {
    Type type;

    type.valueType =
        ValueType::Object;

    type.nullable =
        false;

    type.isArray =
        false;

    type.className =
        classDeclaration.name;

    for (
        const GenericParameter& parameter :
        classDeclaration.genericParameters
    ) {
        Type genericType;

        genericType.valueType =
            ValueType::Object;

        genericType.nullable =
            false;

        genericType.isArray =
            false;

        genericType.isGenericParameter =
            true;

        genericType.genericParameterName =
            parameter.name;

        genericType.className =
            parameter.name;

        type.genericArguments.push_back(
            genericType
        );
    }

    return type;
}

std::string graphModuleName(
    const Program& program,
    const std::string& modulePath
) {
    if (!program.binaryModuleName.empty()) {
        return program.binaryModuleName;
    }

    const std::string filename =
        KirPath::toUtf8(
            KirPath::fromUtf8(modulePath).stem()
        );

    if (filename.empty()) {
        return "";
    }

    std::ostringstream output;

    if (!program.packageName.empty()) {
        std::size_t start = 0;
        bool first = true;

        while (start < program.packageName.size()) {
            const std::size_t separator =
                program.packageName.find('.', start);

            const std::size_t length =
                separator == std::string::npos
                    ? program.packageName.size() - start
                    : separator - start;

            if (!first) {
                output << '/';
            }

            output << program.packageName.substr(
                start,
                length
            );

            first = false;

            if (separator == std::string::npos) {
                break;
            }

            start =
                separator + 1;
        }

        output << '/';
    }

    output << filename;

    return output.str();
}

bool hasGenericDeclarations(
    const Program& program
) {
    for (
        const auto& statement :
        program.statements
    ) {
        if (statement == nullptr) {
            continue;
        }

        if (
            const auto* function =
                dynamic_cast<const FunctionDeclaration*>(
                    statement.get()
                )
        ) {
            if (!function->genericParameters.empty()) {
                return true;
            }
        }

        if (
            const auto* classDeclaration =
                dynamic_cast<const ClassDeclaration*>(
                    statement.get()
                )
        ) {
            if (
                !classDeclaration->genericParameters.empty()
            ) {
                return true;
            }

            for (
                const auto& method :
                classDeclaration->methods
            ) {
                if (
                    method != nullptr &&
                    !method->genericParameters.empty()
                ) {
                    return true;
                }
            }
        }

        if (
            const auto* enumDeclaration =
                dynamic_cast<const EnumDeclaration*>(
                    statement.get()
                )
        ) {
            if (
                enumDeclaration->constructor != nullptr &&
                !enumDeclaration->constructor->genericParameters.empty()
            ) {
                return true;
            }

            for (
                const auto& method :
                enumDeclaration->methods
            ) {
                if (
                    method != nullptr &&
                    !method->genericParameters.empty()
                ) {
                    return true;
                }
            }
        }

        if (
            const auto* library =
                dynamic_cast<const ExternLibraryDeclaration*>(
                    statement.get()
                )
        ) {
            for (
                const auto& function :
                library->functions
            ) {
                if (
                    function != nullptr &&
                    !function->genericParameters.empty()
                ) {
                    return true;
                }
            }
        }
    }

    return false;
}

Type makeCallResultType(
    bool isAsync,
    bool hasReturnType,
    const Type& returnType
) {
    if (isAsync) {
        return makeTaskType(
            hasReturnType,
            returnType
        );
    }

    return returnType;
}

}

std::vector<const ClassInfo*> findBinaryClassHierarchy(
    const ModuleInfo& module,
    const std::string& className
) {
    const ClassInfo* currentClass = nullptr;

    for (const ClassInfo& classInfo : module.classes) {
        if (classInfo.name != className) {
            continue;
        }

        if (currentClass != nullptr) {
            throw std::runtime_error(
                "Duplicate binary class name '" +
                className +
                "' in module '" +
                module.moduleName +
                "'"
            );
        }

        currentClass = &classInfo;
    }

    if (currentClass == nullptr) {
        return {};
    }

    std::vector<const ClassInfo*> hierarchy;

    std::unordered_set<std::uint16_t> visited;

    while (currentClass != nullptr) {
        if (!visited.insert(currentClass->id).second) {
            throw std::runtime_error(
                "Cyclic binary class inheritance involving '" +
                currentClass->name +
                "'"
            );
        }

        hierarchy.push_back(currentClass);

        if (!currentClass->hasBaseClass) {
            break;
        }

        const ClassInfo* baseClass = nullptr;

        for (const ClassInfo& candidate : module.classes) {
            if (candidate.id != currentClass->baseClassId) {
                continue;
            }

            if (baseClass != nullptr) {
                throw std::runtime_error(
                    "Duplicate binary class id: " +
                    std::to_string(currentClass->baseClassId)
                );
            }

            baseClass = &candidate;
        }

        if (baseClass == nullptr) {
            throw std::runtime_error(
                "Missing binary base class for '" +
                currentClass->name +
                "'"
            );
        }

        currentClass = baseClass;
    }

    return hierarchy;
}

Bytecode BytecodeGenerator::generate(
    const Program& program
) {
    static const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    > emptyModules;

    static const std::unordered_map<
        std::string,
        ModuleInfo
    > emptyBinaryModules;

    return generate(
        program,
        emptyModules,
        emptyBinaryModules
    );
}

Bytecode BytecodeGenerator::generate(
    const Program& program,
    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >& modules,
    const std::unordered_map<
        std::string,
        ModuleInfo
    >& binaryModules
) {
    return generate(
        program,
        modules,
        binaryModules,
        ""
    );
}

Bytecode BytecodeGenerator::generate(
    const Program& program,
    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >& modules,
    const std::unordered_map<
        std::string,
        ModuleInfo
    >& binaryModules,
    const std::string& moduleName
) {
    reset();

    if (hasGenericDeclarations(program) && program.sourceText.empty()) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Cannot export Generic declarations without source text"
        );
    }

    bytecode.genericSource =
        program.sourceText;

    moduleGraph =
        &modules;

    binaryModuleGraph =
        &binaryModules;

    setModuleContext(
        program,
        moduleName
    );

    collectDeclarations(
        program,
        moduleName
    );

    if (moduleGraph != nullptr) {
        for (
            const auto& [modulePath, module] :
            *moduleGraph
        ) {
            if (
                module == nullptr ||
                module.get() == &program
            ) {
                continue;
            }

            const std::string importedModuleName =
                graphModuleName(
                    *module,
                    modulePath
                );

            if (
                !currentImports.contains(
                    importedModuleName
                )
            ) {
                continue;
            }

            collectGlobalVariables(
                *module,
                importedModuleName
            );
        }
    }

    if (binaryModuleGraph != nullptr) {
        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            (void)modulePath;

            if (
                !currentImports.contains(
                    module.moduleName
                )
            ) {
                continue;
            }

            for (
                const GlobalVariableInfo& global :
                module.globals
            ) {
                const std::string key =
                    globalVariableKey(
                        global.moduleName,
                        global.name
                    );

                if (
                    globalVariables.contains(key)
                ) {
                    continue;
                }

                if (
                    bytecode.globals.size() >=
                    std::numeric_limits<
                        std::uint16_t
                    >::max()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidBytecode,
                        "Global variable limit exceeded"
                    );
                }

                const std::uint16_t index =
                    static_cast<std::uint16_t>(
                        bytecode.globals.size()
                    );

                bytecode.globals.push_back(
                    global
                );

                globalVariables.emplace(
                    key,
                    index
                );
            }
        }
    }

    auto makeObjectType =
        [](const std::string& name) {
            Type type;

            type.valueType =
                ValueType::Object;

            type.className =
                name;

            return type;
        };

    auto fillFunctionInfo =
        [](
            FunctionInfo& info,
            const FunctionDeclaration& function,
            const Type* receiverType
        ) {
            if (receiverType != nullptr) {
                info.parameterTypes.push_back(
                    *receiverType
                );
            }

            info.parameterTypes.reserve(
                info.parameterTypes.size() +
                function.parameters.size()
            );

            for (
                const auto& parameter :
                function.parameters
            ) {
                info.parameterTypes.push_back(
                    parameter.type
                );
            }

            info.hasReturnType =
                function.hasReturnType;

            info.isAsync =
                function.isAsync;

            if (info.hasReturnType) {
                info.returnType =
                    function.returnType;
            }
        };

    auto registerClassesFromProgram =
        [this, &program](const Program& module) {
            const bool isCurrentModule =
                &module == &program;

            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (classDeclaration == nullptr) {
                    continue;
                }

                const auto classIndexIt =
                    classIndices.find(
                        classDeclaration
                    );

                if (
                    classIndexIt !=
                    classIndices.end()
                ) {
                    if (isCurrentModule) {
                        bytecode.classes[
                            classIndexIt->second
                        ].isDeclared = true;
                    }

                    continue;
                }

                const std::uint16_t classId =
                    registerClass(
                        *classDeclaration
                    );

                if (isCurrentModule) {
                    bytecode.classes[
                        classId
                    ].isDeclared = true;
                }
            }
        };

    auto registerConstructorsFromProgram =
        [this, &makeObjectType](
            const Program& module,
            const std::string& moduleName
        ) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (
                    classDeclaration == nullptr
                ) {
                    continue;
                }

                if (
                    classDeclaration->constructors.empty()
                ) {
                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<
                            std::uint16_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
                            "Function count limit exceeded"
                        );
                    }

                    auto constructor =
                        std::make_unique<
                            ConstructorDeclaration
                        >();

                    constructor->name =
                        classDeclaration->name;

                    const ConstructorDeclaration*
                        constructorPointer =
                            constructor.get();

                    implicitConstructors.push_back(
                        std::move(constructor)
                    );

                    implicitConstructorDeclarations.emplace(
                        classDeclaration,
                        constructorPointer
                    );

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    registerConstructor(
                        *classDeclaration,
                        *constructorPointer,
                        index
                    );

                    FunctionInfo info;

                    info.name =
                        classDeclaration->name;

                    info.visibility =
                        Visibility::Private;

                    info.ownerClass =
                        classDeclaration->name;

                    info.isConstructor = true;

                    info.address = 0;

                    info.parameterCount = 1;

                    info.registerCount = 0;

                    info.parameterTypes.push_back(
                        makeObjectType(
                            classDeclaration->name
                        )
                    );

                    info.hasReturnType = false;

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    constructorLocations.emplace(
                        constructorPointer,
                        DeclarationLocation{
                            module.packageName,
                            moduleName
                        }
                    );

                    continue;
                }

                for (
                    const auto& constructor :
                    classDeclaration->constructors
                ) {
                    if (
                        constructorIndices.contains(
                            constructor.get()
                        )
                    ) {
                        continue;
                    }

                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<
                            std::uint16_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
                            "Function count limit exceeded"
                        );
                    }

                    if (
                        constructor->parameters.size() >=
                        std::numeric_limits<
                            std::uint8_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::WrongArgumentCount,
                            "Too many constructor parameters"
                        );
                    }

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    registerConstructor(
                        *classDeclaration,
                        *constructor,
                        index
                    );

                    FunctionInfo info;

                    info.name =
                        constructor->name;
                    info.visibility =
                        constructor->visibility;

                    info.ownerClass =
                        classDeclaration->name;

                    info.isConstructor = true;

                    info.address = 0;

                    info.parameterCount =
                        static_cast<std::uint8_t>(
                            constructor->parameters.size() +
                            1
                        );

                    info.registerCount = 0;

                    info.parameterTypes.push_back(
                        makeObjectType(
                            classDeclaration->name
                        )
                    );

                    for (
                        const auto& parameter :
                        constructor->parameters
                    ) {
                        info.parameterTypes.push_back(
                            parameter.type
                        );
                    }

                    info.hasReturnType = false;

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    constructorLocations.emplace(
                        constructor.get(),
                        DeclarationLocation{
                            module.packageName,
                            moduleName
                        }
                    );
                }
            }
        };

    auto registerEnumsFromProgram =
        [this, &program, &moduleName](
            const Program& module
        ) {
            std::string ownerModuleName =
                moduleName;

            if (&module != &program) {
                if (moduleGraph == nullptr) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Internal error: source module graph is missing"
                    );
                }

                bool foundModule = false;

                for (
                    const auto& [modulePath, modulePointer] :
                    *moduleGraph
                ) {
                    if (
                        modulePointer != nullptr &&
                        modulePointer.get() == &module
                    ) {
                        ownerModuleName =
                            graphModuleName(
                                module,
                                modulePath
                            );

                        foundModule = true;
                        break;
                    }
                }

                if (!foundModule) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Internal error: enum owner module not found"
                    );
                }
            }

            for (
                const auto& statement :
                module.statements
            ) {
                const auto* enumDeclaration =
                    dynamic_cast<const EnumDeclaration*>(
                        statement.get()
                    );

                if (enumDeclaration == nullptr) {
                    continue;
                }

                if (
                    enumIndices.contains(
                        enumDeclaration
                    )
                ) {
                    continue;
                }

                enumLocations.emplace(
                    enumDeclaration,
                    DeclarationLocation{
                        module.packageName,
                        ownerModuleName
                    }
                );

                registerEnum(
                    *enumDeclaration
                );
            }
        };

    auto registerFunctionsFromProgram =
        [this, &fillFunctionInfo, &program](const Program& module) {
            auto registerFunctionDeclaration =
                [this, &module, &fillFunctionInfo, &program](
                    const FunctionDeclaration& function
                ) {
                    if (
                        functionIndices.contains(
                            &function
                        )
                    ) {
                        return;
                    }

                    std::string moduleName;

                    if (
                        &module != &program &&
                        moduleGraph != nullptr
                    ) {
                        for (
                            const auto& [modulePath, modulePointer] :
                            *moduleGraph
                        ) {
                            if (
                                modulePointer != nullptr &&
                                modulePointer.get() == &module
                            ) {
                                moduleName =
                                    graphModuleName(
                                        module,
                                        modulePath
                                    );

                                break;
                            }
                        }
                    }

                    if (
                        &module != &program &&
                        !function.genericParameters.empty()
                    ) {
                        std::vector<Type> parameterTypes;

                        parameterTypes.reserve(
                            function.parameters.size()
                        );

                        for (
                            const auto& parameter :
                            function.parameters
                        ) {
                            parameterTypes.push_back(
                                parameter.type
                            );
                        }

                        const std::string key =
                            moduleName +
                            "::" +
                            functionKey(
                                function.name,
                                parameterTypes
                            );

                        functionDeclarations.emplace(
                            key,
                            &function
                        );

                        functionLocations.emplace(
                            &function,
                            DeclarationLocation{
                                module.packageName,
                                moduleName
                            }
                        );

                        return;
                    }

                    if (&module != &program && moduleGraph != nullptr) {
                        for (const auto& [modulePath, modulePointer] : *moduleGraph) {
                            if (modulePointer != nullptr && modulePointer.get() == &module) {
                                moduleName = graphModuleName(module, modulePath);
                                break;
                            }
                        }
                    }

                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<
                            std::uint16_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
                            "Function count limit exceeded"
                        );
                    }

                    if (
                        function.parameters.size() >
                        std::numeric_limits<
                            std::uint8_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::WrongArgumentCount,
                            "Too many function parameters"
                        );
                    }

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    registerFunction(
                        function,
                        index,
                        moduleName
                    );

                    FunctionInfo info;

                    info.name =
                        function.name;

                    info.visibility =
                        function.visibility;

                    info.address = 0;

                    info.parameterCount =
                        static_cast<std::uint8_t>(
                            function.parameters.size()
                        );

                    info.registerCount = 0;

                    info.isExtern =
                        function.isExtern;

                    info.isVariadic =
                        function.isVariadic;

                    info.externLibraryPath =
                        function.externLibraryPath;

                    fillFunctionInfo(
                        info,
                        function,
                        nullptr
                    );

                    if (&module == &program) {
                        info.specializationKey = function.name;
                    }
                    else {
                        std::vector<Type> parameterTypes;
                        parameterTypes.reserve(function.parameters.size());

                        for (const auto& parameter : function.parameters) {
                            parameterTypes.push_back(parameter.type);
                        }

                        info.specializationKey =
                            moduleName + "::" +
                            signatureName(function.name, parameterTypes);
                    }

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    functionIndices.emplace(
                        &function,
                        index
                    );

                    functionLocations.emplace(
                        &function,
                        DeclarationLocation{
                            module.packageName,
                            moduleName
                        }
                    );

                    if (&module != &program) {
                        BytecodeImport import;
                        import.functionIndex = index;
                        import.moduleName = moduleName;
                        import.functionName = function.name;
                        import.ownerClass = function.ownerClass;
                        import.isConstructor = function.isConstructor;
                        bytecode.imports.push_back(std::move(import));
                    }
                };

            for (
                const auto& statement :
                module.statements
            ) {
                if (
                    const auto* function =
                        dynamic_cast<
                            const FunctionDeclaration*
                        >(statement.get())
                ) {
                    registerFunctionDeclaration(
                        *function
                    );

                    continue;
                }

                const auto* library =
                    dynamic_cast<
                        const ExternLibraryDeclaration*
                    >(statement.get());

                if (library == nullptr) {
                    continue;
                }

                for (
                    const auto& function :
                    library->functions
                ) {
                    if (function == nullptr) {
                        continue;
                    }

                    registerFunctionDeclaration(
                        *function
                    );
                }
            }
        };

    auto registerMethodsFromProgram =
        [this, &makeObjectType, &fillFunctionInfo](
            const Program& module,
            const std::string& moduleName
        ) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (classDeclaration == nullptr) {
                    continue;
                }

                for (
                    const auto& method :
                    classDeclaration->methods
                ) {
                    if (
                        methodIndices.contains(
                            method.get()
                        )
                    ) {
                        continue;
                    }

                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<
                            std::uint16_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
                            "Function count limit exceeded"
                        );
                    }

                    if (
                        method->parameters.size() >=
                        std::numeric_limits<
                            std::uint8_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::WrongArgumentCount,
                            "Too many method parameters"
                        );
                    }

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    registerMethod(
                        *classDeclaration,
                        *method,
                        index
                    );

                    FunctionInfo info;

                    info.name =
                        method->name;

                    info.visibility =
                        method->visibility;

                    info.ownerClass =
                        classDeclaration->name;

                    info.isConstructor = false;
                    info.isAsync =
                        method->isAsync;

                    info.address = 0;

                    info.parameterCount =
                        static_cast<std::uint8_t>(
                            method->parameters.size() +
                            1
                        );

                    info.registerCount = 0;

                    info.parameterTypes.push_back(
                        makeObjectType(
                            classDeclaration->name
                        )
                    );

                    fillFunctionInfo(
                        info,
                        *method,
                        nullptr
                    );

                    info.specializationKey =
                        classDeclaration->name +
                        "::" +
                        method->name;

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    methodIndices.emplace(
                        method.get(),
                        index
                    );

                    functionLocations.emplace(
                        method.get(),
                        DeclarationLocation{
                            module.packageName,
                            moduleName
                        }
                    );
                }
            }
        };

    auto registerCustomPrimitivesFromProgram =
        [this, &makeObjectType, &fillFunctionInfo](
            const Program& module,
            const std::string& moduleName
        ) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* declaration =
                    dynamic_cast<
                        const CustomPrimitiveDeclaration*
                    >(statement.get());

                if (declaration == nullptr) {
                    continue;
                }

                auto& declarations =
                    customPrimitiveDeclarations[
                        declaration->name
                    ];

                if (
                    std::find(
                        declarations.begin(),
                        declarations.end(),
                        declaration
                    ) == declarations.end()
                ) {
                    declarations.push_back(
                        declaration
                    );
                }

                customPrimitiveLocations.emplace(
                    declaration,
                    DeclarationLocation{
                        module.packageName,
                        moduleName
                    }
                );

                Type receiverType;

                if (declaration->hasBaseType) {
                    receiverType =
                        declaration->baseType;
                }
                else {
                    receiverType =
                        makeObjectType(
                            declaration->name
                        );
                }

                for (
                    const auto& member :
                    declaration->members
                ) {
                    const auto* method =
                        dynamic_cast<
                            const FunctionDeclaration*
                        >(member.get());

                    if (method == nullptr) {
                        continue;
                    }

                    if (
                        methodIndices.contains(
                            method
                        )
                    ) {
                        continue;
                    }

                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<
                            std::uint16_t
                        >::max()
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::InvalidBytecode,
                            "Function count limit exceeded"
                        );
                    }

                    if (
                        method->parameters.size() >=
                        std::numeric_limits<
                            std::uint8_t
                        >::max()
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::WrongArgumentCount,
                            "Too many custom primitive method parameters"
                        );
                    }

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    FunctionInfo info;

                    info.name =
                        method->name;

                    info.visibility =
                        method->visibility;

                    info.ownerClass =
                        declaration->name;

                    info.isConstructor = false;

                    info.isAsync =
                        method->isAsync;

                    info.address = 0;

                    info.parameterCount =
                        static_cast<std::uint8_t>(
                            method->parameters.size() + 1
                        );

                    info.registerCount = 0;

                    fillFunctionInfo(
                        info,
                        *method,
                        &receiverType
                    );

                    info.specializationKey =
                        declaration->name +
                        "::" +
                        method->name;

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    methodIndices.emplace(
                        method,
                        index
                    );

                    functionLocations.emplace(
                        method,
                        DeclarationLocation{
                            module.packageName,
                            moduleName
                        }
                    );
                }
            }
        };

    auto registerEnumMethodsFromProgram =
        [this, &makeObjectType](
            const Program& module
        ) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* enumDeclaration =
                    dynamic_cast<
                        const EnumDeclaration*
                    >(statement.get());

                if (enumDeclaration == nullptr) {
                    continue;
                }

                const auto enumIndexIt =
                    enumIndices.find(
                        enumDeclaration
                    );

                if (
                    enumIndexIt ==
                    enumIndices.end()
                ) {
                    BytecodeError::error(
            DiagnosticKind::CodegenError,
                        "Internal error: enum not registered"
                    );
                }

                EnumInfo& enumInfo =
                    bytecode.enums[
                        enumIndexIt->second
                    ];

                if (
                    enumDeclaration->constructor !=
                    nullptr
                ) {
                    if (
                        methodIndices.contains(
                            enumDeclaration->constructor.get()
                        )
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::DuplicateFunction,
                            "Duplicate enum constructor registration"
                        );
                    }

                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<
                            std::uint16_t
                        >::max()
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::InvalidBytecode,
                            "Function count limit exceeded"
                        );
                    }

                    if (
                        enumDeclaration->
                            constructor->
                            parameters.size() >=
                        std::numeric_limits<
                            std::uint8_t
                        >::max()
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::WrongArgumentCount,
                            "Too many enum constructor parameters"
                        );
                    }

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    FunctionInfo info;

                    info.name =
                        enumDeclaration->
                            constructor->
                            name;

                    info.visibility =
                        enumDeclaration->
                            constructor->
                            visibility;

                    info.ownerClass =
                        enumDeclaration->name;

                    info.isConstructor = true;

                    info.address = 0;

                    info.parameterCount =
                        static_cast<std::uint8_t>(
                            enumDeclaration->
                                constructor->
                                parameters.size() +
                            1
                        );

                    info.registerCount = 0;

                    info.parameterTypes.push_back(
                        makeObjectType(
                            enumDeclaration->name
                        )
                    );

                    for (
                        const auto& parameter :
                        enumDeclaration->
                            constructor->
                            parameters
                    ) {
                        info.parameterTypes.push_back(
                            parameter.type
                        );
                    }

                    info.hasReturnType = false;

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    methodIndices.emplace(
                        enumDeclaration->
                            constructor.get(),
                        index
                    );

                    const auto enumLocationIt =
                        enumLocations.find(
                            enumDeclaration
                        );

                    if (enumLocationIt == enumLocations.end()) {
                        BytecodeError::error(
                            DiagnosticKind::CodegenError,
                            "Internal error: enum location not registered"
                        );
                    }

                    functionLocations.emplace(
                        enumDeclaration->constructor.get(),
                        enumLocationIt->second
                    );

                    enumInfo.constructorFunctionIndex =
                        index;
                }

                for (
                    const auto& method :
                    enumDeclaration->methods
                ) {
                    if (
                        methodIndices.contains(
                            method.get()
                        )
                    ) {
                        continue;
                    }

                    if (
                        bytecode.functions.size() >=
                        std::numeric_limits<
                            std::uint16_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
                            "Function count limit exceeded"
                        );
                    }

                    if (
                        method->parameters.size() >=
                        std::numeric_limits<
                            std::uint8_t
                        >::max()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::WrongArgumentCount,
                            "Too many enum method parameters"
                        );
                    }

                    const std::uint16_t index =
                        static_cast<std::uint16_t>(
                            bytecode.functions.size()
                        );

                    registerEnumMethod(
                        *enumDeclaration,
                        *method,
                        index
                    );

                    FunctionInfo info;

                    info.name =
                        method->name;

                    info.visibility =
                        method->visibility;

                    info.ownerClass =
                        enumDeclaration->name;

                    info.isConstructor = false;
                    info.isAsync =
                        method->isAsync;

                    info.address = 0;

                    info.parameterCount =
                        static_cast<std::uint8_t>(
                            method->parameters.size() +
                            1
                        );

                    info.registerCount = 0;

                    info.parameterTypes.push_back(
                        makeObjectType(
                            enumDeclaration->name
                        )
                    );

                    for (
                        const auto& parameter :
                        method->parameters
                    ) {
                        info.parameterTypes.push_back(
                            parameter.type
                        );
                    }

                    info.hasReturnType =
                        method->hasReturnType;

                    if (
                        info.hasReturnType
                    ) {
                        info.returnType =
                            method->returnType;
                    }

                    bytecode.functions.push_back(
                        std::move(info)
                    );

                    methodIndices.emplace(
                        method.get(),
                        index
                    );

                    const auto enumLocationIt =
                        enumLocations.find(
                            enumDeclaration
                        );

                    if (enumLocationIt == enumLocations.end()) {
                        BytecodeError::error(
                            DiagnosticKind::CodegenError,
                            "Internal error: enum location not registered"
                        );
                    }

                    functionLocations.emplace(
                        method.get(),
                        enumLocationIt->second
                    );
                }
            }
        };

    auto collectClassDeclarationsFromProgram =
        [this](const Program& module) {
            for (const auto& statement : module.statements) {
                const auto* classDeclaration =
                    dynamic_cast<const ClassDeclaration*>(
                        statement.get()
                    );

                if (classDeclaration == nullptr) {
                    continue;
                }

                classDeclarations.emplace(
                    classDeclaration->name,
                    classDeclaration
                );
            }
        };

    collectClassDeclarationsFromProgram(program);

    if (moduleGraph != nullptr) {
        for (const auto& [modulePath, module] : *moduleGraph) {
            if (module == nullptr || module.get() == &program) {
                continue;
            }

            const std::string moduleName =
                graphModuleName(*module, modulePath);

            if (!currentImports.contains(moduleName)) {
                continue;
            }

            collectClassDeclarationsFromProgram(*module);
        }
    }

    registerClassesFromProgram(
        program
    );

    registerConstructorsFromProgram(
        program,
        ""
    );

    registerEnumsFromProgram(
        program
    );

    registerFunctionsFromProgram(
        program
    );

    registerMethodsFromProgram(
        program,
        moduleName
    );

    registerCustomPrimitivesFromProgram(
        program,
        moduleName
    );

    registerEnumMethodsFromProgram(
        program
    );
    
    if (moduleGraph != nullptr) {
        for (const auto& [modulePath, module] : *moduleGraph) {
            if (module == nullptr || module.get() == &program) {
                continue;
            }

            const std::string moduleName =
                graphModuleName(*module, modulePath);

            if (!currentImports.contains(moduleName)) {
                continue;
            }

            registerClassesFromProgram(*module);
            registerConstructorsFromProgram(*module, moduleName);
            registerEnumsFromProgram(*module);
            registerFunctionsFromProgram(*module);
            registerMethodsFromProgram(*module, moduleName);

            registerCustomPrimitivesFromProgram(
                *module,
                moduleName
            );
            registerEnumMethodsFromProgram(*module);
        }
    }

    if (binaryModuleGraph != nullptr) {
        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            (void)modulePath;

            if (
                !currentImports.contains(
                    module.moduleName
                )
            ) {
                continue;
            }

            for (
                const EnumInfo& binaryEnum :
                module.enums
            ) {
                if (
                    binaryEnum.visibility !=
                    Visibility::Public
                ) {
                    continue;
                }

                if (
                    classes.contains(binaryEnum.name) ||
                    enums.contains(binaryEnum.name)
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Ambiguous imported enum '" +
                        binaryEnum.name +
                        "'"
                    );
                }

                const ClassInfo* binaryClass = nullptr;

                for (
                    const ClassInfo& classInfo :
                    module.classes
                ) {
                    if (
                        classInfo.name ==
                        binaryEnum.name
                    ) {
                        binaryClass = &classInfo;
                        break;
                    }
                }

                if (binaryClass == nullptr) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Missing runtime class metadata for enum '" +
                        binaryEnum.name +
                        "'"
                    );
                }

                if (
                    bytecode.classes.size() >=
                    std::numeric_limits<std::uint16_t>::max()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidBytecode,
                        "Class count limit exceeded"
                    );
                }

                const std::uint16_t runtimeClassId =
                    static_cast<std::uint16_t>(
                        bytecode.classes.size()
                    );

                ClassInfo importedClass =
                    *binaryClass;

                importedClass.id =
                    runtimeClassId;

                classes.emplace(
                    binaryEnum.name,
                    runtimeClassId
                );

                bytecode.classes.push_back(
                    std::move(importedClass)
                );

                EnumInfo importedEnum =
                    binaryEnum;

                importedEnum.id =
                    runtimeClassId;

                const auto [iterator, inserted] =
                    importedEnums.emplace(
                        binaryEnum.name,
                        std::move(importedEnum)
                    );

                if (!inserted) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Ambiguous imported enum '" +
                        binaryEnum.name +
                        "'"
                    );
                }
            }
        }
    }

    const FunctionDeclaration* mainDeclaration =
        nullptr;

    for (
        const auto& statement :
        program.statements
    ) {
        const auto* function =
            dynamic_cast<
                const FunctionDeclaration*
            >(statement.get());

        if (
            function != nullptr &&
            function->name == "main"
        ) {
            mainDeclaration = function;
            break;
        }
    }

    std::size_t jumpToMain = 0;

    if (mainDeclaration != nullptr) {
        jumpToMain =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP,
            0,
            0,
            0,
            0
        });
    }

    auto generateFunctionsFromProgram =
        [this, &program](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* function =
                    dynamic_cast<
                        const FunctionDeclaration*
                    >(statement.get());

                if (function == nullptr) {
                    continue;
                }

                if (&module != &program && function->genericParameters.empty()) {
                    continue;
                }

                if (function->isExtern) {
                    continue;
                }

                const auto it =
                    functionIndices.find(
                        function
                    );

                if (
                    it ==
                    functionIndices.end()
                ) {
                    BytecodeError::error(
            DiagnosticKind::CodegenError,
                        "Internal error: function not registered"
                    );
                }

                generateFunction(
                    *function,
                    it->second,
                    nullptr,
                    nullptr,
                    nullptr
                );
            }
        };

    auto generateConstructorsFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (
                    classDeclaration == nullptr
                ) {
                    continue;
                }

                for (
                    const auto& constructor :
                    classDeclaration->constructors
                ) {
                    const auto it =
                        constructorIndices.find(
                            constructor.get()
                        );

                    if (
                        it ==
                        constructorIndices.end()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Internal error: constructor not registered"
                        );
                    }

                    generateConstructor(
                        *constructor,
                        it->second,
                        *classDeclaration
                    );
                }

                if (
                    classDeclaration->
                        constructors.empty()
                ) {
                    const auto implicitIt =
                        implicitConstructorDeclarations.find(
                            classDeclaration
                        );

                    if (
                        implicitIt ==
                        implicitConstructorDeclarations.end()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Internal error: implicit constructor not registered"
                        );
                    }

                    const auto constructorIt =
                        constructorIndices.find(
                            implicitIt->second
                        );

                    if (
                        constructorIt ==
                        constructorIndices.end()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Internal error: implicit constructor index not registered"
                        );
                    }

                    generateConstructor(
                        *implicitIt->second,
                        constructorIt->second,
                        *classDeclaration
                    );
                }
            }
        };

    auto generateMethodsFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* classDeclaration =
                    dynamic_cast<
                        const ClassDeclaration*
                    >(statement.get());

                if (
                    classDeclaration == nullptr
                ) {
                    continue;
                }

                for (
                    const auto& method :
                    classDeclaration->methods
                ) {
                    const auto it =
                        methodIndices.find(
                            method.get()
                        );

                    if (
                        it ==
                        methodIndices.end()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Internal error: method not registered"
                        );
                    }

                    generateFunction(
                        *method,
                        it->second,
                        classDeclaration,
                        nullptr,
                        nullptr
                    );
                }
            }
        };

    auto generateCustomPrimitivesFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* declaration =
                    dynamic_cast<
                        const CustomPrimitiveDeclaration*
                    >(statement.get());

                if (declaration == nullptr) {
                    continue;
                }

                for (
                    const auto& member :
                    declaration->members
                ) {
                    const auto* method =
                        dynamic_cast<
                            const FunctionDeclaration*
                        >(member.get());

                    if (method == nullptr) {
                        continue;
                    }

                    const auto it =
                        methodIndices.find(
                            method
                        );

                    if (
                        it == methodIndices.end()
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::CodegenError,
                            "Internal error: custom primitive method not registered"
                        );
                    }

                    generateFunction(
                        *method,
                        it->second,
                        nullptr,
                        nullptr,
                        nullptr,
                        declaration
                    );
                }
            }
        };

    auto generateEnumsFromProgram =
        [this](const Program& module) {
            for (
                const auto& statement :
                module.statements
            ) {
                const auto* enumDeclaration =
                    dynamic_cast<
                        const EnumDeclaration*
                    >(statement.get());

                if (enumDeclaration == nullptr) {
                    continue;
                }

                generateEnum(
                    *enumDeclaration
                );

                if (
                    enumDeclaration->
                        constructor !=
                    nullptr
                ) {
                    const auto it =
                        methodIndices.find(
                            enumDeclaration->
                                constructor.get()
                        );

                    if (
                        it ==
                        methodIndices.end()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Internal error: enum constructor not registered"
                        );
                    }

                    generateFunction(
                        *enumDeclaration->
                            constructor,
                        it->second,
                        nullptr,
                        enumDeclaration,
                        nullptr
                    );
                }

                for (
                    const auto& method :
                    enumDeclaration->methods
                ) {
                    const auto it =
                        methodIndices.find(
                            method.get()
                        );

                    if (
                        it ==
                        methodIndices.end()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Internal error: enum method not registered"
                        );
                    }

                    generateFunction(
                        *method,
                        it->second,
                        nullptr,
                        enumDeclaration,
                        nullptr
                    );
                }
            }
        };

    generateFunctionsFromProgram(
        program
    );

    generateConstructorsFromProgram(
        program
    );

    generateMethodsFromProgram(
        program
    );

    generateCustomPrimitivesFromProgram(
        program
    );

    generateEnumsFromProgram(
        program
    );

    if (moduleGraph != nullptr) {
        for (const auto& [modulePath, module] : *moduleGraph) {
            if (module == nullptr || module.get() == &program) {
                continue;
            }

            const std::string moduleName =
                graphModuleName(*module, modulePath);

            if (!currentImports.contains(moduleName)) {
                continue;
            }

            generateConstructorsFromProgram(
                *module
            );

            generateMethodsFromProgram(
                *module
            );

            generateCustomPrimitivesFromProgram(
                *module
            );

            generateEnumsFromProgram(
                *module
            );
        }
    }

    for (
        const auto& statement :
        program.statements
    ) {
        const auto* function =
            dynamic_cast<
                const FunctionDeclaration*
            >(statement.get());

        if (
            function != nullptr &&
            function->name == "main"
        ) {
            mainDeclaration = function;
            break;
        }
    }

    generateModuleInitializer(
        program,
        moduleName
    );

    while (
        !pendingFunctionSpecializations.empty() ||
        !pendingMethodSpecializations.empty()
    ) {
        if (
            !pendingFunctionSpecializations.empty()
        ) {
            const std::string key =
                pendingFunctionSpecializations.front();

            pendingFunctionSpecializations.erase(
                pendingFunctionSpecializations.begin()
            );

            const auto it =
                functionSpecializations.find(
                    key
                );

            if (
                it ==
                functionSpecializations.end()
            ) {
                BytecodeError::error(
                    DiagnosticKind::CodegenError,
                    "Internal error: pending function specialization not registered"
                );
            }

            const FunctionSpecialization&
                specialization =
                    it->second;

            generateFunction(
                *specialization.declaration,
                specialization.functionIndex,
                nullptr,
                nullptr,
                &specialization.genericArguments
            );
        }

        if (
            !pendingMethodSpecializations.empty()
        ) {
            const std::string key =
                pendingMethodSpecializations.front();

            pendingMethodSpecializations.erase(
                pendingMethodSpecializations.begin()
            );

            const auto it =
                methodSpecializations.find(
                    key
                );

            if (
                it ==
                methodSpecializations.end()
            ) {
                BytecodeError::error(
                    DiagnosticKind::CodegenError,
                    "Internal error: pending method specialization not registered"
                );
            }

            const FunctionSpecialization&
                specialization =
                    it->second;

            generateFunction(
                *specialization.declaration,
                specialization.functionIndex,
                specialization.classDeclaration,
                nullptr,
                &specialization.genericArguments
            );
        }
    }

    registerModuleInitializerImports();

    optimizeBytecode(
        bytecode
    );

    return std::move(
        bytecode
    );
}

void BytecodeGenerator::setModuleContext(
    const Program& program,
    const std::string& moduleName
) {
    currentPackageName =
        program.packageName;

    currentModuleName =
        moduleName;

    currentImports.clear();
    currentImportAliases.clear();

    std::unordered_set<std::string> expandedModules;

    auto findSourceModule =
        [this](const std::string& name) -> const Program* {
            if (moduleGraph == nullptr) {
                return nullptr;
            }

            for (
                const auto& [modulePath, module] :
                *moduleGraph
            ) {
                if (
                    module == nullptr
                ) {
                    continue;
                }

                if (
                    graphModuleName(
                        *module,
                        modulePath
                    ) == name
                ) {
                    return module.get();
                }
            }

            return nullptr;
        };

    std::function<void(
        const Program&,
        const std::string&
    )> collectTransitiveImports;

    collectTransitiveImports =
        [this, &expandedModules, &findSourceModule, &collectTransitiveImports](
            const Program& importedProgram,
            const std::string& importedModuleName
        ) {
            if (
                !expandedModules.insert(
                    importedModuleName
                ).second
            ) {
                return;
            }

            for (
                const auto& import :
                importedProgram.imports
            ) {
                if (import == nullptr) {
                    continue;
                }

                const std::string resolvedModuleName =
                    resolveImportedModuleName(
                        import->path
                    );

                if (resolvedModuleName.empty()) {
                    BytecodeError::error(
            DiagnosticKind::ModuleNotFound,
                        "Imported module not found: " +
                        import->path
                    );
                }

                currentImports.insert(
                    resolvedModuleName
                );

                const Program* dependency =
                    findSourceModule(
                        resolvedModuleName
                    );

                if (dependency != nullptr) {
                    collectTransitiveImports(
                        *dependency,
                        resolvedModuleName
                    );
                }
            }
        };

    for (
        const auto& import :
        program.imports
    ) {
        if (import == nullptr) {
            continue;
        }

        const std::string resolvedModuleName =
            resolveImportedModuleName(
                import->path
            );

        if (resolvedModuleName.empty()) {
            BytecodeError::error(
            DiagnosticKind::ModuleNotFound,
                "Imported module not found: " +
                import->path
            );
        }

        currentImports.insert(
            resolvedModuleName
        );

        std::string alias;

        if (import->hasAlias) {
            alias =
                import->alias;
        }
        else {
            alias =
                KirPath::toUtf8(
                    KirPath::fromUtf8(import->path).stem()
                );
        }

        if (alias.empty()) {
            BytecodeError::error(
            DiagnosticKind::InvalidImport,
                "Invalid module alias for import: " +
                import->path
            );
        }

        if (
            currentImportAliases.contains(
                alias
            )
        ) {
            BytecodeError::error(
            DiagnosticKind::DuplicateImport,
                "Duplicate module alias: " +
                alias
            );
        }

        currentImportAliases.emplace(
            alias,
            resolvedModuleName
        );

        const Program* importedProgram =
            findSourceModule(
                resolvedModuleName
            );

        if (importedProgram != nullptr) {
            collectTransitiveImports(
                *importedProgram,
                resolvedModuleName
            );
        }
    }
}

void BytecodeGenerator::setDeclarationModuleContext(
    const DeclarationLocation& location
) {
    if (moduleGraph == nullptr) {
        currentPackageName = location.packageName;
        currentModuleName = location.moduleName;
        return;
    }

    for (
        const auto& [modulePath, module] :
        *moduleGraph
    ) {
        if (module == nullptr) {
            continue;
        }

        if (
            graphModuleName(*module, modulePath) !=
            location.moduleName
        ) {
            continue;
        }

        setModuleContext(
            *module,
            location.moduleName
        );

        return;
    }

    BytecodeError::error(
        DiagnosticKind::CodegenError,
        "Unable to resolve source module context for '" +
            location.moduleName +
            "'"
    );
}

std::string BytecodeGenerator::resolveImportedModuleName(
    const std::string& importPath
) const {
    std::string expected =
        importPath;

    if (
        expected.size() < 4 ||
        expected.substr(
            expected.size() - 4
        ) != ".kir"
    ) {
        expected += ".kir";
    }

    if (moduleGraph != nullptr) {
        for (
            const auto& [modulePath, module] :
            *moduleGraph
        ) {
            if (module == nullptr) {
                continue;
            }

            const std::string normalized =
            KirPath::toGenericUtf8(
                KirPath::fromUtf8(modulePath).extension() == ".bkir"
                    ? KirPath::fromUtf8(modulePath).replace_extension(".kir")
                    : KirPath::fromUtf8(modulePath)
            );

            const std::string suffix =
                "/" + expected;

            if (
                normalized ==
                expected
            ) {
                return graphModuleName(
                    *module,
                    modulePath
                );
            }

            if (
                normalized.size() >=
                suffix.size()
            ) {
                const std::size_t offset =
                    normalized.size() -
                    suffix.size();

                if (
                    normalized.compare(
                        offset,
                        suffix.size(),
                        suffix
                    ) == 0
                ) {
                    return graphModuleName(
                        *module,
                        modulePath
                    );
                }
            }
        }
    }

    if (binaryModuleGraph != nullptr) {
        std::string binaryExpected =
            importPath;

        if (
            binaryExpected.size() < 5 ||
            binaryExpected.substr(
                binaryExpected.size() - 5
            ) != ".bkir"
        ) {
            binaryExpected += ".bkir";
        }

        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            const std::string normalized =
                KirPath::toGenericUtf8(
                    KirPath::fromUtf8(modulePath)
                );

            if (
                normalized ==
                binaryExpected
            ) {
                return module.moduleName;
            }

            const std::string suffix =
                "/" + binaryExpected;

            if (
                normalized.size() >=
                suffix.size()
            ) {
                const std::size_t offset =
                    normalized.size() -
                    suffix.size();

                if (
                    normalized.compare(
                        offset,
                        suffix.size(),
                        suffix
                    ) == 0
                ) {
                    return module.moduleName;
                }
            }
        }
    }

    return "";
}

const Program& BytecodeGenerator::resolveImportedModule(
    const std::string& moduleName
) const {
    if (moduleGraph == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidImport,
            "Module graph is not available"
        );
    }

    for (
        const auto& [modulePath, module] :
        *moduleGraph
    ) {
        if (module == nullptr) {
            continue;
        }

        if (
            graphModuleName(
                *module,
                modulePath
            ) ==
            moduleName
        ) {
            return *module;
        }
    }

    BytecodeError::error(
            DiagnosticKind::ModuleNotFound,
        "Imported module not found: " +
        moduleName
    );
}

const FunctionDeclaration&
BytecodeGenerator::resolveImportedFunction(
    const Program& module,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments
) const {
    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    std::string moduleName;

    if (moduleGraph != nullptr) {
        for (
            const auto& [modulePath, modulePointer] :
            *moduleGraph
        ) {
            if (
                modulePointer != nullptr &&
                modulePointer.get() == &module
            ) {
                moduleName =
                    graphModuleName(
                        module,
                        modulePath
                    );

                break;
            }
        }
    }

    auto tryFunction =
        [&](const FunctionDeclaration* function) {
            if (function == nullptr) {
                return;
            }

            if (
                function->name != name
            ) {
                return;
            }

            if (
                function->parameters.size() !=
                arguments.size()
            ) {
                return;
            }

            if (
                function->genericParameters.size() !=
                typeArguments.size()
            ) {
                return;
            }

            if (
                !canAccess(
                    function->visibility,
                    module.packageName,
                    moduleName,
                    nullptr
                )
            ) {
                return;
            }

            int score = 0;
            bool matches = true;

            for (
                std::size_t i = 0;
                i < arguments.size();
                ++i
            ) {
                Type target =
                    substituteGenericType(
                        function->parameters[i].type,
                        function->genericParameters,
                        typeArguments
                    );

                const ExpressionInfo& argument =
                    arguments[i];

                if (
                    !isAssignable(
                        target,
                        argument
                    )
                ) {
                    matches = false;
                    break;
                }

                if (
                    sameType(
                        target,
                        argument.type
                    )
                ) {
                    continue;
                }

                if (
                    argument.isNullLiteral
                ) {
                    ++score;
                    continue;
                }

                if (
                    !target.nullable &&
                    !target.isArray &&
                    argument.type.valueType ==
                        ValueType::Int &&
                    !argument.type.nullable &&
                    !argument.type.isArray &&
                    argument.integerLiteral.has_value()
                ) {
                    switch (target.valueType) {
                        case ValueType::Byte:
                        case ValueType::UByte:
                        case ValueType::Short:
                        case ValueType::UShort:
                        case ValueType::Int:
                        case ValueType::UInt:
                        case ValueType::Long:
                        case ValueType::ULong:
                        case ValueType::Size:
                        case ValueType::USize:
                                    ++score;
                                    continue;

                        default:
                                    break;
                    }
                }

                ++score;
            }

            if (!matches) {
                return;
            }

            if (score < bestScore) {
                selected =
                    function;

                bestScore =
                    score;

                return;
            }

            if (score == bestScore) {
                BytecodeError::error(
            DiagnosticKind::AmbiguousOverload,
                    "Ambiguous call to overloaded imported function '" +
                    name +
                    "' in module '" +
                    moduleName +
                    "'"
                );
            }
        };

    for (
        const auto& statement :
        module.statements
    ) {
        if (
            const auto* function =
                dynamic_cast<
                    const FunctionDeclaration*
                >(statement.get())
        ) {
            tryFunction(
                function
            );

            continue;
        }

        const auto* library =
            dynamic_cast<
                const ExternLibraryDeclaration*
            >(statement.get());

        if (library == nullptr) {
            continue;
        }

        for (
            const auto& function :
            library->functions
        ) {
            tryFunction(
                function.get()
            );
        }
    }

    if (selected == nullptr) {
        BytecodeError::error(
            DiagnosticKind::NoMatchingOverload,
            "No accessible matching overload for imported function '" +
            name +
            "' in module '" +
            moduleName +
            "'"
        );
    }

    return *selected;
}

void BytecodeGenerator::reset() {
    bytecode = Bytecode{};

    variables.clear();
    globalVariables.clear();
    globalVariableIndices.clear();
    globalVariableLocations.clear();
    loopStack.clear();
    smartCastScopes.clear();
    tryStack.clear();

    nextRegister = 0;

    insideFunction = false;

    currentFunctionIndex =
        std::numeric_limits<std::uint16_t>::max();

    currentFunction = nullptr;
    currentConstructor = nullptr;
    currentClass = nullptr;
    currentEnum = nullptr;
    currentCustomPrimitive = nullptr;

    customPrimitiveDeclarations.clear();
    customPrimitiveLocations.clear();

    thisRegister = 0;

    currentPackageName.clear();
    currentModuleName.clear();
    currentImports.clear();
    currentImportAliases.clear();

    moduleGraph = nullptr;

    functions.clear();
    functionDeclarations.clear();
    functionLocations.clear();
    functionIndices.clear();

    specializedFunctions.clear();
    functionSpecializations.clear();
    pendingFunctionSpecializations.clear();

    constructorLocations.clear();
    constructorIndices.clear();

    implicitConstructors.clear();
    implicitConstructorDeclarations.clear();

    classes.clear();
    classDeclarations.clear();
    classLocations.clear();
    classIndices.clear();

    specializedClasses.clear();
    classSpecializations.clear();

    enums.clear();
    importedEnums.clear();
    enumDeclarations.clear();
    enumLocations.clear();
    enumIndices.clear();

    methods.clear();
    methodDeclarations.clear();
    methodIndices.clear();

    specializedMethods.clear();
    methodSpecializations.clear();

    pendingMethodSpecializations.clear();
}

RegisterIndex BytecodeGenerator::allocateRegister() {
    if (
        nextRegister >=
        std::numeric_limits<RegisterIndex>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Register limit exceeded"
        );
    }

    return nextRegister++;
}

std::string BytecodeGenerator::globalVariableKey(
    const std::string& moduleName,
    const std::string& variableName
) {
    return moduleName + "::" + variableName;
}

std::string BytecodeGenerator::enumConstantGlobalName(
    const std::string& enumName,
    const std::string& constantName
) {
    return std::string("\x01kir.enum.constant:") +
        enumName +
        "." +
        constantName;
}

std::uint16_t BytecodeGenerator::registerGlobalVariable(
    const VariableDeclaration& declaration,
    const std::string& moduleName
) {
    const std::string key = globalVariableKey(
        moduleName,
        declaration.name
    );

    if (globalVariables.contains(key)) {
        BytecodeError::error(
            DiagnosticKind::DuplicateVariable,
            "Variable '" + declaration.name + "' already declared"
        );
    }

    if (
        bytecode.globals.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Global variable limit exceeded"
        );
    }

    Type variableType =
        declaration.hasExplicitType
            ? declaration.type
            : expressionInfo(*declaration.initializer).type;

    const std::uint16_t index =
        static_cast<std::uint16_t>(
            bytecode.globals.size()
        );

    bytecode.globals.push_back({
        declaration.name,
        moduleName,
        variableType,
        declaration.visibility
    });

    globalVariables.emplace(key, index);
    globalVariableIndices.emplace(&declaration, index);

    return index;
}

std::optional<std::uint16_t>
BytecodeGenerator::resolveGlobalVariableIndex(
    const std::string& name
) const {
    std::optional<std::uint16_t> selected;

    for (
        const auto& [declaration, index] :
        globalVariableIndices
    ) {
        if (
            declaration == nullptr ||
            declaration->name != name
        ) {
            continue;
        }

        const auto locationIt =
            globalVariableLocations.find(
                declaration
            );

        if (
            locationIt ==
            globalVariableLocations.end()
        ) {
            continue;
        }

        const DeclarationLocation& location =
            locationIt->second;

        const bool samePackage =
            location.packageName ==
            currentPackageName;

        const bool importedPublic =
            declaration->visibility ==
                Visibility::Public &&
            currentImports.contains(
                location.moduleName
            );

        if (
            !samePackage &&
            !importedPublic
        ) {
            continue;
        }

        if (selected.has_value()) {
            BytecodeError::error(
                DiagnosticKind::TypeMismatch,
                "Ambiguous global variable '" +
                name +
                "'"
            );
        }

        selected = index;
    }

    if (binaryModuleGraph != nullptr) {
        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            (void)modulePath;

            if (
                !currentImports.contains(
                    module.moduleName
                )
            ) {
                continue;
            }

            for (
                const GlobalVariableInfo& global :
                module.globals
            ) {
                if (
                    global.name != name ||
                    global.visibility !=
                        Visibility::Public
                ) {
                    continue;
                }

                const std::string key =
                    globalVariableKey(
                        global.moduleName,
                        global.name
                    );

                const auto indexIt =
                    globalVariables.find(key);

                if (
                    indexIt ==
                    globalVariables.end()
                ) {
                    continue;
                }

                if (selected.has_value()) {
                    BytecodeError::error(
                        DiagnosticKind::TypeMismatch,
                        "Ambiguous global variable '" +
                        name +
                        "'"
                    );
                }

                selected =
                    indexIt->second;
            }
        }
    }

    return selected;
}

void BytecodeGenerator::collectGlobalVariables(
    const Program& program,
    const std::string& moduleName
) {
    for (const auto& statement : program.statements) {
        const auto* declaration =
            dynamic_cast<const VariableDeclaration*>(
                statement.get()
            );

        if (declaration != nullptr) {
            registerGlobalVariable(
                *declaration,
                moduleName
            );

            globalVariableLocations.emplace(
                declaration,
                DeclarationLocation{
                    program.packageName,
                    moduleName
                }
            );

            continue;
        }

        const auto* enumDeclaration =
            dynamic_cast<const EnumDeclaration*>(
                statement.get()
            );

        if (enumDeclaration == nullptr) {
            continue;
        }

        for (
            const EnumConstant& constant :
            enumDeclaration->constants
        ) {
            const std::string globalName =
                enumConstantGlobalName(
                    enumDeclaration->name,
                    constant.name
                );

            const std::string key =
                globalVariableKey(
                    moduleName,
                    globalName
                );

            if (globalVariables.contains(key)) {
                BytecodeError::error(
                    DiagnosticKind::DuplicateVariable,
                    "Duplicate enum constant storage"
                );
            }

            if (
                bytecode.globals.size() >=
                std::numeric_limits<std::uint16_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidBytecode,
                    "Global variable limit exceeded"
                );
            }

            Type variableType;

            if (
                constant.hasNumericValue
            ) {
                if (
                    constant.hasExplicitNumericType
                ) {
                    variableType =
                        constant.numericType;
                }
                else {
                    variableType =
                        expressionInfo(
                            *constant.numericValue
                        ).type;
                }
            }
            else {
                variableType.valueType =
                    ValueType::Object;

                variableType.className =
                    enumDeclaration->name;
            }

            const std::uint16_t index =
                static_cast<std::uint16_t>(
                    bytecode.globals.size()
                );

            bytecode.globals.push_back({
                globalName,
                moduleName,
                variableType,
                Visibility::Private
            });

            globalVariables.emplace(
                key,
                index
            );
        }
    }
}

void BytecodeGenerator::collectDeclarations(
    const Program& program,
    const std::string& moduleName
) {
    collectGlobalVariables(
        program,
        moduleName
    );

    collectFunctions(
        program,
        moduleName
    );

    collectClasses(
        program,
        moduleName
    );

    collectConstructors(
        program,
        moduleName
    );

    collectEnums(
        program,
        moduleName
    );
}

void BytecodeGenerator::collectFunctions(
    const Program& program,
    const std::string& moduleName
) {
    for (
        const auto& statement :
        program.statements
    ) {
        if (
            const auto* function =
                dynamic_cast<
                    const FunctionDeclaration*
                >(statement.get())
        ) {
            functionLocations.emplace(
                function,
                DeclarationLocation{
                    program.packageName,
                    moduleName
                }
            );

            continue;
        }

        if (
            const auto* library =
                dynamic_cast<
                    const ExternLibraryDeclaration*
                >(statement.get())
        ) {
            for (
                const auto& function :
                library->functions
            ) {
                if (function == nullptr) {
                    continue;
                }

                functionLocations.emplace(
                    function.get(),
                    DeclarationLocation{
                        program.packageName,
                        moduleName
                    }
                );
            }
        }
    }
}

void BytecodeGenerator::collectConstructors(
    const Program& program,
    const std::string& moduleName
) {
    for (
        const auto& statement :
        program.statements
    ) {
        const auto* classDeclaration =
            dynamic_cast<
                const ClassDeclaration*
            >(statement.get());

        if (classDeclaration == nullptr) {
            continue;
        }

        for (
            const auto& constructor :
            classDeclaration->constructors
        ) {
            if (constructor == nullptr) {
                continue;
            }

            constructorLocations.emplace(
                constructor.get(),
                DeclarationLocation{
                    program.packageName,
                    moduleName
                }
            );
        }
    }
}

void BytecodeGenerator::collectClasses(
    const Program& program,
    const std::string& moduleName
) {
    for (
        const auto& statement :
        program.statements
    ) {
        const auto* classDeclaration =
            dynamic_cast<
                const ClassDeclaration*
            >(statement.get());

        if (classDeclaration == nullptr) {
            continue;
        }

        classLocations.emplace(
            classDeclaration,
            DeclarationLocation{
                program.packageName,
                moduleName
            }
        );
    }
}

void BytecodeGenerator::collectEnums(
    const Program& program,
    const std::string& moduleName
) {
    for (
        const auto& statement :
        program.statements
    ) {
        const auto* enumDeclaration =
            dynamic_cast<
                const EnumDeclaration*
            >(statement.get());

        if (enumDeclaration == nullptr) {
            continue;
        }

        enumLocations.emplace(
            enumDeclaration,
            DeclarationLocation{
                program.packageName,
                moduleName
            }
        );
    }
}

void BytecodeGenerator::generateModule(
    const Program& program,
    const std::string& moduleName
) {
    setModuleContext(
        program,
        moduleName
    );

    for (
        const auto& statement :
        program.statements
    ) {
        if (
            const auto* enumDeclaration =
                dynamic_cast<const EnumDeclaration*>(
                    statement.get()
                )
        ) {
            const auto enumIndexIt =
                enums.find(
                    enumDeclaration->name
                );

            if (enumIndexIt == enums.end()) {
                BytecodeError::error(
                    DiagnosticKind::CodegenError,
                    "Internal error: enum not registered"
                );
            }

            const EnumInfo& enumInfo =
                bytecode.enums[
                    enumIndexIt->second
                ];

            if (
                enumInfo.moduleName != moduleName
            ) {
                continue;
            }

            for (
                const EnumConstant& constant :
                enumDeclaration->constants
            ) {
                const std::string globalName =
                    enumConstantGlobalName(
                        enumDeclaration->name,
                        constant.name
                    );

                const auto globalIt =
                    globalVariables.find(
                        globalVariableKey(
                            moduleName,
                            globalName
                        )
                    );

                if (globalIt == globalVariables.end()) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Internal error: enum constant storage not registered"
                    );
                }

                if (
                    constant.hasNumericValue
                ) {
                    const Type& numericType =
                        bytecode.globals[
                            globalIt->second
                        ].type;

                    const RegisterIndex valueRegister =
                        generateExpression(
                            *constant.numericValue,
                            &numericType
                        );

                    bytecode.instructions.push_back({
                        OpCode::STORE_GLOBAL,
                        0,
                        valueRegister,
                        0,
                        globalIt->second
                    });

                    continue;
                }

                const RegisterIndex objectRegister =
                    allocateRegister();

                bytecode.instructions.push_back({
                    OpCode::NEW_OBJECT,
                    objectRegister,
                    0,
                    0,
                    enumInfo.id
                });

                const auto variantIt =
                    enumInfo.constantIndices.find(
                        constant.name
                    );

                if (
                    variantIt ==
                    enumInfo.constantIndices.end()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Enum variant index not found"
                    );
                }

                const RegisterIndex variantRegister =
                    allocateRegister();

                const std::uint16_t variantConstant =
                    bytecode.constantPool.add(
                        static_cast<std::int32_t>(
                            variantIt->second
                        )
                    );

                bytecode.instructions.push_back({
                    OpCode::LOAD_CONST,
                    variantRegister,
                    0,
                    0,
                    variantConstant
                });

                bytecode.instructions.push_back({
                    OpCode::SET_FIELD,
                    0,
                    objectRegister,
                    variantRegister,
                    enumInfo.fieldIndices.at(
                        enumVariantFieldName
                    )
                });

                std::vector<RegisterIndex> argumentRegisters;

                argumentRegisters.reserve(
                    constant.arguments.size() + 1
                );

                argumentRegisters.push_back(
                    objectRegister
                );

                if (
                    enumDeclaration->constructor != nullptr
                ) {
                    const FunctionInfo& constructor =
                        bytecode.functions[
                            enumInfo.constructorFunctionIndex
                        ];

                    if (
                        constructor.parameterCount !=
                        constant.arguments.size() + 1
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::WrongConstructorArgumentCount,
                            "Wrong argument count for enum constant '" +
                                enumDeclaration->name +
                                "." +
                                constant.name +
                                "'"
                        );
                    }

                    for (
                        std::size_t i = 0;
                        i < constant.arguments.size();
                        ++i
                    ) {
                        if (
                            constant.arguments[i] == nullptr
                        ) {
                            BytecodeError::error(
                                DiagnosticKind::InvalidConstructorCall,
                                "Enum constructor argument cannot be null"
                            );
                        }

                        argumentRegisters.push_back(
                            generateExpression(
                                *constant.arguments[i],
                                &constructor.parameterTypes[i + 1]
                            )
                        );
                    }

                    std::vector<RegisterIndex> callRegisters;

                    callRegisters.reserve(
                        argumentRegisters.size()
                    );

                    for (
                        const RegisterIndex sourceRegister :
                        argumentRegisters
                    ) {
                        const RegisterIndex destinationRegister =
                            allocateRegister();

                        bytecode.instructions.push_back({
                            OpCode::MOVE,
                            destinationRegister,
                            sourceRegister
                        });

                        callRegisters.push_back(
                            destinationRegister
                        );
                    }

                    const RegisterIndex constructorResultRegister =
                        allocateRegister();

                    bytecode.instructions.push_back({
                        OpCode::CALL,
                        constructorResultRegister,
                        callRegisters.front(),
                        static_cast<std::uint16_t>(
                            callRegisters.size()
                        ),
                        enumInfo.constructorFunctionIndex
                    });
                }
                else if (!constant.arguments.empty()) {
                    BytecodeError::error(
                        DiagnosticKind::WrongConstructorArgumentCount,
                        "Enum constant '" +
                            enumDeclaration->name +
                            "." +
                            constant.name +
                            "' has arguments but no constructor"
                    );
                }

                bytecode.instructions.push_back({
                    OpCode::STORE_GLOBAL,
                    0,
                    objectRegister,
                    0,
                    globalIt->second
                });
            }

            continue;
        }

        if (
            dynamic_cast<const FunctionDeclaration*>(
                statement.get()
            ) != nullptr
        ) {
            continue;
        }

        if (
            dynamic_cast<const ExternLibraryDeclaration*>(
                statement.get()
            ) != nullptr
        ) {
            continue;
        }

        if (
            dynamic_cast<const ClassDeclaration*>(
                statement.get()
            ) != nullptr
        ) {
            continue;
        }

        generateStatement(
            *statement
        );
    }
}

void BytecodeGenerator::generateModuleInitializer(
    const Program& program,
    const std::string& moduleName
) {
    if (
        bytecode.functions.size() >=
        std::numeric_limits<
            std::uint16_t
        >::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Function count limit exceeded"
        );
    }

    FunctionInfo initializer;

    initializer.name =
        moduleInitializerFunctionName;

    initializer.address =
        instructionAddress(
            bytecode.instructions.size()
        );

    initializer.parameterCount = 0;
    initializer.registerCount = 0;
    initializer.hasReturnType = false;

    const std::uint16_t initializerIndex =
        static_cast<std::uint16_t>(
            bytecode.functions.size()
        );

    bytecode.functions.push_back(
        std::move(initializer)
    );

    auto previousVariables =
        std::move(variables);

    auto previousLoopStack =
        std::move(loopStack);

    auto previousTryStack =
        std::move(tryStack);

    auto previousSmartCastScopes =
        std::move(smartCastScopes);

    const RegisterIndex previousNextRegister =
        nextRegister;

    const bool previousInsideFunction =
        insideFunction;

    const std::uint16_t previousFunctionIndex =
        currentFunctionIndex;

    const FunctionDeclaration* previousFunction =
        currentFunction;

    const ConstructorDeclaration* previousConstructor =
        currentConstructor;

    const ClassDeclaration* previousClass =
        currentClass;

    const EnumDeclaration* previousEnum =
        currentEnum;

    const RegisterIndex previousThisRegister =
        thisRegister;

    const std::string previousPackageName =
        currentPackageName;

    const std::string previousModuleName =
        currentModuleName;

    const auto previousImports =
        currentImports;

    const auto previousImportAliases =
        currentImportAliases;

    variables.clear();
    loopStack.clear();
    tryStack.clear();
    smartCastScopes.clear();

    nextRegister = 0;

    insideFunction = true;

    currentFunctionIndex =
        initializerIndex;

    currentFunction = nullptr;

    currentConstructor = nullptr;
    currentClass = nullptr;
    currentEnum = nullptr;

    thisRegister = 0;

    setModuleContext(
        program,
        moduleName
    );

    generateModule(
        program,
        moduleName
    );

    const RegisterIndex nullRegister =
        generateNullLiteral(
            NullLiteral{}
        );

    bytecode.instructions.push_back({
        OpCode::RETURN,
        0,
        nullRegister,
        0,
        0
    });

    bytecode.functions[
        initializerIndex
    ].registerCount =
        nextRegister;

    variables =
        std::move(previousVariables);

    loopStack =
        std::move(previousLoopStack);

    tryStack =
        std::move(previousTryStack);

    smartCastScopes =
        std::move(previousSmartCastScopes);

    nextRegister =
        previousNextRegister;

    insideFunction =
        previousInsideFunction;

    currentFunctionIndex =
        previousFunctionIndex;

    currentFunction =
        previousFunction;

    currentConstructor =
        previousConstructor;

    currentClass =
        previousClass;

    currentEnum =
        previousEnum;

    thisRegister =
        previousThisRegister;

    currentPackageName =
        previousPackageName;

    currentModuleName =
        previousModuleName;

    currentImports =
        previousImports;

    currentImportAliases =
        previousImportAliases;
}

void BytecodeGenerator::registerModuleInitializerImports() {
    std::vector<std::string> dependencies(
        currentImports.begin(),
        currentImports.end()
    );

    std::sort(
        dependencies.begin(),
        dependencies.end()
    );

    for (
        const std::string& dependencyName :
        dependencies
    ) {
        if (
            dependencyName.empty() ||
            dependencyName == currentModuleName
        ) {
            continue;
        }

        bool alreadyRegistered = false;

        for (
            const BytecodeImport& import :
            bytecode.imports
        ) {
            if (
                import.moduleName == dependencyName &&
                import.functionName ==
                    moduleInitializerFunctionName
            ) {
                alreadyRegistered = true;
                break;
            }
        }

        if (alreadyRegistered) {
            continue;
        }

        if (
            bytecode.functions.size() >=
            std::numeric_limits<
                std::uint16_t
            >::max()
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidBytecode,
                "Function count limit exceeded"
            );
        }

        const std::uint16_t functionIndex =
            static_cast<std::uint16_t>(
                bytecode.functions.size()
            );

        FunctionInfo importedInitializer;

        importedInitializer.name =
            moduleInitializerFunctionName;

        importedInitializer.parameterCount = 0;
        importedInitializer.registerCount = 0;
        importedInitializer.hasReturnType = false;

        bytecode.functions.push_back(
            std::move(importedInitializer)
        );

        BytecodeImport import;

        import.functionIndex =
            functionIndex;

        import.moduleName =
            dependencyName;

        import.functionName =
            moduleInitializerFunctionName;

        import.ownerClass.clear();
        import.isConstructor = false;

        bytecode.imports.push_back(
            std::move(import)
        );
    }
}

void BytecodeGenerator::generateFunction(
    const FunctionDeclaration& statement,
    std::uint16_t functionIndex,
    const ClassDeclaration* classDeclaration,
    const EnumDeclaration* enumDeclaration,
    const std::vector<Type>* genericArguments,
    const CustomPrimitiveDeclaration* customPrimitiveDeclaration
) {
    if (
        functionIndex >=
        bytecode.functions.size()
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Invalid function index in generateFunction"
        );
    }

    bytecode.functions[
        functionIndex
    ].isVariadic =
        statement.isVariadic;

    if (statement.isExtern) {
        bytecode.functions[
            functionIndex
        ].isExtern =
            true;

        bytecode.functions[
            functionIndex
        ].externLibraryPath =
            statement.externLibraryPath;

        return;
    }

    const auto locationIt =
        functionLocations.find(&statement);

    const std::string previousPackageName =
        currentPackageName;

    const std::string previousModuleName =
        currentModuleName;

    const auto previousImports =
        currentImports;

    const auto previousImportAliases =
        currentImportAliases;

    if (locationIt != functionLocations.end()) {
        setDeclarationModuleContext(
            locationIt->second
        );
    }

    bytecode.functions[
        functionIndex
    ].address =
        instructionAddress(
            bytecode.instructions.size()
        );

    auto previousVariables =
        std::move(
            variables
        );

    auto previousLoopStack =
        std::move(
            loopStack
        );

    auto previousTryStack =
        std::move(
            tryStack
        );

    auto previousSmartCastScopes =
        std::move(smartCastScopes);

    const RegisterIndex previousNextRegister =
        nextRegister;

    const bool previousInsideFunction =
        insideFunction;

    const std::uint16_t previousFunctionIndex =
        currentFunctionIndex;

    const FunctionDeclaration* previousFunction =
        currentFunction;

    const ConstructorDeclaration* previousConstructor =
        currentConstructor;

    const ClassDeclaration* previousClass =
        currentClass;

    const CustomPrimitiveDeclaration* previousCustomPrimitive =
        currentCustomPrimitive;

    const EnumDeclaration* previousEnum =
        currentEnum;

    const RegisterIndex previousThisRegister =
        thisRegister;

    variables.clear();
    loopStack.clear();
    tryStack.clear();
    smartCastScopes.clear();

    nextRegister = 0;

    insideFunction = true;

    currentFunctionIndex =
        functionIndex;

    currentFunction =
        &statement;

    currentConstructor =
        nullptr;

    currentClass =
        classDeclaration;

    currentCustomPrimitive =
        customPrimitiveDeclaration;

    currentEnum =
        enumDeclaration;

    Type thisType;

    if (
        classDeclaration != nullptr ||
        enumDeclaration != nullptr ||
        customPrimitiveDeclaration != nullptr
    ) {
        thisRegister =
            allocateRegister();

        if (classDeclaration != nullptr) {
            thisType =
                makeGenericClassType(
                    *classDeclaration
                );
        }
        else if (
            customPrimitiveDeclaration != nullptr
        ) {
            if (
                customPrimitiveDeclaration->hasBaseType
            ) {
                thisType =
                    customPrimitiveDeclaration->baseType;
            }
            else {
                thisType.valueType =
                    ValueType::Object;

                thisType.nullable =
                    false;

                thisType.isArray =
                    false;

                thisType.className =
                    customPrimitiveDeclaration->name;
            }
        }
        else {
            thisType.valueType =
                ValueType::Object;

            thisType.nullable =
                false;

            thisType.isArray =
                false;

            thisType.className =
                enumDeclaration->name;
        }

        variables.emplace(
            "this",
            VariableInfo{
                thisRegister,
                thisType
            }
        );
    }

    for (
        const auto& parameter :
        statement.parameters
    ) {
        if (
            variables.contains(
                parameter.name
            )
        ) {
            BytecodeError::error(
                DiagnosticKind::DuplicateParameter,
                "Duplicate parameter '" +
                parameter.name +
                "' in function '" +
                statement.name +
                "'"
            );
        }

        Type parameterType =
            parameter.type;

        if (
            classDeclaration != nullptr &&
            !classDeclaration->genericParameters.empty()
        ) {
            parameterType =
                substituteGenericType(
                    parameterType,
                    classDeclaration->genericParameters,
                    thisType.genericArguments
                );
        }

        if (
            genericArguments != nullptr &&
            !genericArguments->empty()
        ) {
            parameterType =
                substituteGenericType(
                    parameterType,
                    statement.genericParameters,
                    *genericArguments
                );
        }

        const RegisterIndex parameterRegister =
            allocateRegister();

        variables.emplace(
            parameter.name,
            VariableInfo{
                parameterRegister,
                parameterType
            }
        );
    }

    for (
        const auto& bodyStatement :
        statement.body
    ) {
        generateStatement(
            *bodyStatement
        );
    }

    const bool endsWithReturn =
        !statement.body.empty() &&
        dynamic_cast<
            const ReturnStatement*
        >(
            statement.body.back().get()
        ) != nullptr;

    if (!endsWithReturn) {
        const RegisterIndex nullRegister =
            generateNullLiteral(
                NullLiteral{}
            );

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            nullRegister
        });
    }

    bytecode.functions[
        functionIndex
    ].registerCount =
        nextRegister;

    variables =
        std::move(
            previousVariables
        );

    smartCastScopes =
        std::move(previousSmartCastScopes);

    loopStack =
        std::move(
            previousLoopStack
        );

    tryStack =
        std::move(
            previousTryStack
        );

    nextRegister =
        previousNextRegister;

    insideFunction =
        previousInsideFunction;

    currentFunctionIndex =
        previousFunctionIndex;

    currentFunction =
        previousFunction;

    currentConstructor =
        previousConstructor;

    currentClass =
        previousClass;

    currentCustomPrimitive =
        previousCustomPrimitive;

    currentEnum =
        previousEnum;

    thisRegister =
        previousThisRegister;

    currentModuleName =
        previousModuleName;

    currentPackageName =
        previousPackageName;

    currentModuleName =
        previousModuleName;

    currentImports =
        previousImports;

    currentImportAliases =
        previousImportAliases;
}

void BytecodeGenerator::generateConstructor(
    const ConstructorDeclaration& statement,
    std::uint16_t functionIndex,
    const ClassDeclaration& classDeclaration
) {
    const auto locationIt =
        constructorLocations.find(
            &statement
        );

    const std::string previousPackageName =
        currentPackageName;

    const std::string previousModuleName =
        currentModuleName;

    const auto previousImports =
        currentImports;

    const auto previousImportAliases =
        currentImportAliases;

    if (locationIt != constructorLocations.end()) {
        setDeclarationModuleContext(
            locationIt->second
        );
    }

    const std::size_t address =
        bytecode.instructions.size();

    bytecode.functions[
        functionIndex
    ].address =
        instructionAddress(
            address
        );

    auto previousVariables =
        std::move(
            variables
        );

    auto previousLoopStack =
        std::move(
            loopStack
        );

    auto previousTryStack =
        std::move(
            tryStack
        );

    auto previousSmartCastScopes =
        std::move(smartCastScopes);

    const RegisterIndex previousNextRegister =
        nextRegister;

    const bool previousInsideFunction =
        insideFunction;

    const std::uint16_t previousFunctionIndex =
        currentFunctionIndex;

    const FunctionDeclaration* previousFunction =
        currentFunction;

    const ConstructorDeclaration* previousConstructor =
        currentConstructor;

    const ClassDeclaration* previousClass =
        currentClass;

    const EnumDeclaration* previousEnum =
        currentEnum;

    const RegisterIndex previousThisRegister =
        thisRegister;

    variables.clear();
    loopStack.clear();
    tryStack.clear();
    smartCastScopes.clear();

    nextRegister = 0;

    insideFunction = true;

    currentFunctionIndex =
        functionIndex;

    currentFunction =
        nullptr;

    currentConstructor =
        &statement;

    currentClass =
        &classDeclaration;

    currentEnum =
        nullptr;

    thisRegister =
        allocateRegister();

    Type thisType =
        makeGenericClassType(
            classDeclaration
        );

    variables.emplace(
        "this",
        VariableInfo{
            thisRegister,
            thisType
        }
    );

    for (
        const auto& parameter :
        statement.parameters
    ) {
        if (
            variables.contains(
                parameter.name
            )
        ) {
            BytecodeError::error(
            DiagnosticKind::DuplicateParameter,
                "Duplicate parameter '" +
                parameter.name +
                "' in constructor '" +
                statement.name +
                "'"
            );
        }

        Type parameterType =
            parameter.type;

        if (
            !classDeclaration.genericParameters.empty()
        ) {
            parameterType =
                substituteGenericType(
                    parameterType,
                    classDeclaration.genericParameters,
                    thisType.genericArguments
                );
        }

        const RegisterIndex parameterRegister =
            allocateRegister();

        variables.emplace(
            parameter.name,
            VariableInfo{
                parameterRegister,
                parameterType
            }
        );
    }

    generateFieldInitializers(
        classDeclaration
    );

    for (
        const auto& bodyStatement :
        statement.body
    ) {
        generateStatement(
            *bodyStatement
        );
    }

    const bool endsWithReturn =
        !statement.body.empty() &&
        dynamic_cast<
            const ReturnStatement*
        >(
            statement.body.back().get()
        ) != nullptr;

    if (!endsWithReturn) {
        const RegisterIndex nullRegister =
            generateNullLiteral(
                NullLiteral{}
            );

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            nullRegister
        });
    }

    bytecode.functions[
        functionIndex
    ].registerCount =
        nextRegister;

    variables =
        std::move(
            previousVariables
        );

    loopStack =
        std::move(
            previousLoopStack
        );

    tryStack =
        std::move(
            previousTryStack
        );

    smartCastScopes =
        std::move(previousSmartCastScopes);

    nextRegister =
        previousNextRegister;

    insideFunction =
        previousInsideFunction;

    currentFunctionIndex =
        previousFunctionIndex;

    currentFunction =
        previousFunction;

    currentConstructor =
        previousConstructor;

    currentClass =
        previousClass;

    currentEnum =
        previousEnum;

    thisRegister =
        previousThisRegister;

    currentPackageName =
        previousPackageName;

    currentModuleName =
        previousModuleName;

    currentImports =
        previousImports;

    currentImportAliases =
        previousImportAliases;
}

void BytecodeGenerator::generateClass(
    const ClassDeclaration& classDeclaration
) {
    const auto it =
        classIndices.find(
            &classDeclaration
        );

    if (
        it ==
        classIndices.end()
    ) {
        const std::uint16_t classId =
            registerClass(
                classDeclaration
            );

        bytecode.classes[
            classId
        ].isDeclared = true;

        return;
    }

    bytecode.classes[
        it->second
    ].isDeclared = true;
}

void BytecodeGenerator::generateFieldInitializers(
    const ClassDeclaration& classDeclaration
) {
    if (classDeclaration.hasBaseClass) {
        const ClassDeclaration& baseClass =
            lookupClass(
                classDeclaration.baseClassName
            );

        generateFieldInitializers(
            baseClass
        );
    }

    const ClassInfo& classInfo =
        getClassInfo(
            classDeclaration.name
        );

    for (
        const auto& field :
        classDeclaration.fields
    ) {
        if (field->initializer == nullptr) {
            continue;
        }

        const RegisterIndex valueRegister =
            generateExpression(
                *field->initializer,
                &field->type
            );

        const FieldInfo& fieldInfo =
            getFieldInfo(
                classInfo,
                field->name
            );

        bytecode.instructions.push_back({
            OpCode::SET_FIELD,
            0,
            thisRegister,
            valueRegister,
            fieldInfo.index
        });
    }
}

void BytecodeGenerator::generateEnum(
    const EnumDeclaration& enumDeclaration
) {
    const auto enumIt =
        enumIndices.find(
            &enumDeclaration
        );

    if (
        enumIt ==
        enumIndices.end()
    ) {
        registerEnum(
            enumDeclaration
        );
    }
}

BytecodeGenerator::ExpressionInfo
BytecodeGenerator::expressionInfo(
    const Expression& expression
) const {
    if (
        const auto* value =
            dynamic_cast<
                const IntegerLiteral*
            >(&expression)
    ) {
        return {
            Type{
                value->hasTypeSuffix
                    ? value->suffixType
                    : ValueType::Int,
                false
            },
            false,
            static_cast<std::int64_t>(
                value->value
            )
        };
    }

    if (
        dynamic_cast<
            const FloatLiteral*
        >(&expression) != nullptr
    ) {
        return {
            Type{
                ValueType::Float,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<
            const StringLiteral*
        >(&expression) != nullptr
    ) {
        return {
            Type{
                ValueType::String,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<
            const InterpolatedString*
        >(&expression) != nullptr
    ) {
        return {
            Type{
                ValueType::String,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<
            const CharLiteral*
        >(&expression) != nullptr
    ) {
        return {
            Type{
                ValueType::Char,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<
            const BoolLiteral*
        >(&expression) != nullptr
    ) {
        return {
            Type{
                ValueType::Bool,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<
            const NullLiteral*
        >(&expression) != nullptr
    ) {
        return {
            Type{
                ValueType::Int,
                true
            },
            true,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const Identifier*
            >(&expression)
    ) {
        const auto it =
            variables.find(
                value->name
            );

        if (it == variables.end()) {
            const auto globalIndex =
                resolveGlobalVariableIndex(
                    value->name
                );

            const FunctionDeclaration* selectedFunction =
                nullptr;

            for (
                const auto& [key, function] :
                functionDeclarations
            ) {
                (void)key;

                if (
                    function == nullptr ||
                    function->name != value->name
                ) {
                    continue;
                }

                if (
                    selectedFunction != nullptr
                ) {
                    BytecodeError::error(
                        DiagnosticKind::AmbiguousOverload,
                        "Ambiguous function reference '" +
                        value->name +
                        "'"
                    );
                }

                selectedFunction =
                    function;
            }

            if (selectedFunction != nullptr) {
                Type functionType;

                functionType.isFunction = true;
                functionType.isAsyncFunction =
                    selectedFunction->isAsync;

                for (
                    const auto& parameter :
                    selectedFunction->parameters
                ) {
                    functionType.parameterTypes.push_back(
                        parameter.type
                    );
                }

                if (
                    selectedFunction->hasReturnType
                ) {
                    functionType.returnType =
                        std::make_shared<Type>(
                            selectedFunction->returnType
                        );
                }

                return {
                    functionType,
                    false,
                    std::nullopt
                };
            }

            if (!globalIndex.has_value()) {
                BytecodeError::error(
                    DiagnosticKind::UndefinedVariable,
                    "Undefined variable '" +
                    value->name +
                    "'"
                );
            }

            return {
                bytecode.globals[*globalIndex].type,
                false,
                std::nullopt
            };
        }

        Type effectiveType =
            it->second.type;

        for (
            auto scope = smartCastScopes.rbegin();
            scope != smartCastScopes.rend();
            ++scope
        ) {
            const auto smartCast = scope->find(value->name);

            if (smartCast != scope->end()) {
                effectiveType = smartCast->second;
                break;
            }
        }

        return {
            effectiveType,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const MemberAccessExpression*
            >(&expression)
    ) {
        if (
            value->object == nullptr
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidFieldAccess,
                "Member access requires an object"
            );
        }

        if (
            const auto* identifier =
                dynamic_cast<
                    const Identifier*
                >(
                    value->object.get()
                )
        ) {
            const EnumInfo* enumInfo = nullptr;

            const auto enumIt =
                enums.find(
                    identifier->name
                );

            if (
                enumIt != enums.end()
            ) {
                enumInfo =
                    &getEnumInfo(
                        identifier->name
                    );
            }
            else {
                const auto importedEnumIt =
                    importedEnums.find(
                        identifier->name
                    );

                if (
                    importedEnumIt !=
                    importedEnums.end()
                ) {
                    enumInfo =
                        &importedEnumIt->second;
                }
            }

            if (
                enumInfo != nullptr &&
                enumInfo->constantIndices.contains(
                    value->member
                )
            ) {
                return {
                    Type{
                        ValueType::Object,
                        false,
                        false,
                        enumInfo->name
                    },
                    false,
                    std::nullopt
                };
            }
        }

        const ExpressionInfo object =
            expressionInfo(
                *value->object
            );

        if (
            value->member ==
            "length"
        ) {
            if (
                !object.type.isArray
            ) {
                BytecodeError::error(
            DiagnosticKind::NotAnArray,
                    "Property 'length' requires an array"
                );
            }

            return {
                Type{
                    ValueType::Int,
                    false
                },
                false,
                std::nullopt
            };
        }

        if (
            object.type.valueType !=
            ValueType::Object
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidFieldAccess,
                "Member access requires an object"
            );
        }

        if (
            enums.contains(
                object.type.className
            )
        ) {
            const EnumInfo& enumInfo =
                getEnumInfo(
                    object.type.className
                );

            const FieldInfo& field =
                getEnumFieldInfo(
                    enumInfo,
                    value->member
                );

            return {
                field.type,
                false,
                std::nullopt
            };
        }

        const ClassInfo& classInfo =
            getClassInfo(
                object.type.className
            );

        const FieldInfo& field =
            getFieldInfo(
                classInfo,
                value->member
            );

        Type fieldType =
            field.type;

        if (
            !object.type.genericArguments.empty()
        ) {
            const ClassDeclaration& classDeclaration =
                lookupClass(
                    object.type.className
                );

            fieldType =
                substituteGenericType(
                    fieldType,
                    classDeclaration.genericParameters,
                    object.type.genericArguments
                );
        }

        return {
            fieldType,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const IndexExpression*
            >(&expression)
    ) {
        if (
            value->object == nullptr ||
            value->index == nullptr
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidIndexOperation,
                "Invalid index expression"
            );
        }

        const ExpressionInfo objectInfo =
            expressionInfo(
                *value->object
            );

        if (
            !objectInfo.type.isArray
        ) {
            BytecodeError::error(
            DiagnosticKind::NotAnArray,
                "Indexing requires an array"
            );
        }

        if (
            objectInfo.type.elementType == nullptr
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidArrayType,
                "Invalid array type"
            );
        }

        const ExpressionInfo indexInfo =
            expressionInfo(
                *value->index
            );

        if (
            indexInfo.type.valueType !=
                ValueType::Int ||
            indexInfo.type.nullable ||
            indexInfo.type.isArray
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidIndexOperation,
                "Array index must be a non-nullable int"
            );
        }

        return {
            *objectInfo.type.elementType,
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<
            const ThisExpression*
        >(&expression) != nullptr
    ) {
        Type thisType;

        if (
            currentClass != nullptr
        ) {
            thisType =
                makeGenericClassType(
                    *currentClass
                );
        }
        else if (
            currentCustomPrimitive != nullptr
        ) {
            if (
                currentCustomPrimitive->hasBaseType
            ) {
                thisType =
                    currentCustomPrimitive->baseType;
            }
            else {
                thisType.valueType =
                    ValueType::Object;

                thisType.nullable =
                    false;

                thisType.isArray =
                    false;

                thisType.className =
                    currentCustomPrimitive->name;
            }
        }
        else if (
            currentEnum != nullptr
        ) {
            thisType.valueType =
                ValueType::Object;

            thisType.nullable =
                false;

            thisType.isArray =
                false;

            thisType.className =
                currentEnum->name;
        }
        else {
            BytecodeError::error(
                DiagnosticKind::InvalidThis,
                "'this' is only available inside a class, enum or custom primitive"
            );
        }

        return {
            thisType,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const NewExpression*
            >(&expression)
    ) {
        if (
            enums.contains(
                value->className
            )
        ) {
            BytecodeError::error(
            DiagnosticKind::CodegenError,
                "Enum '" +
                value->className +
                "' cannot be instantiated"
            );
        }

        const auto sourceClassIt =
            classDeclarations.find(
                value->className
            );

        const bool hasGenericSourceDeclaration =
            sourceClassIt != classDeclarations.end() &&
            sourceClassIt->second != nullptr &&
            !sourceClassIt->second->genericParameters.empty();

        if (
            binaryModuleGraph != nullptr &&
            !hasGenericSourceDeclaration
        ) {
            for (
                const auto& [moduleName, module] :
                *binaryModuleGraph
            ) {
                (void)moduleName;

                for (
                    const auto& classInfo :
                    module.classes
                ) {
                    if (
                        classInfo.name !=
                        value->className
                    ) {
                        continue;
                    }

                    if (
                        classInfo.genericArguments.size() !=
                        value->typeArguments.size()
                    ) {
                        BytecodeError::error(
            DiagnosticKind::WrongGenericArgumentCount,
                            "Generic argument count mismatch for class '" +
                            value->className +
                            "'"
                        );
                    }

                    Type result;

                    result.valueType =
                        ValueType::Object;

                    result.nullable =
                        false;

                    result.isArray =
                        false;

                    result.className =
                        value->className;

                    result.genericArguments =
                        value->typeArguments;

                    return {
                        result,
                        false,
                        std::nullopt
                    };
                }
            }
        }

        const ClassDeclaration& classDeclaration =
            lookupClass(
                value->className
            );

        Type result;

        result.valueType =
            ValueType::Object;

        result.nullable =
            false;

        result.isArray =
            false;

        result.className =
            value->className;

        result.genericArguments =
            value->typeArguments;

        (void)classDeclaration;

        return {
            result,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const NewArrayExpression*
            >(&expression)
    ) {
        if (
            value->dimensions.empty()
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidArrayInitializer,
                "Array creation requires at least one dimension"
            );
        }

        Type result =
            value->elementType;

        for (
            std::size_t i = 0;
            i < value->dimensions.size();
            ++i
        ) {
            Type arrayType;

            arrayType.valueType =
                result.valueType;

            arrayType.nullable =
                false;

            arrayType.isArray =
                true;

            arrayType.className =
                result.className;

            arrayType.genericArguments =
                result.genericArguments;

            arrayType.elementType =
                std::make_shared<Type>(
                    result
                );

            result =
                std::move(
                    arrayType
                );
        }

        return {
            result,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const ArrayLiteralExpression*
            >(&expression)
    ) {
        if (
            value->elements.empty()
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidArrayInitializer,
                "Cannot infer type of empty array literal"
            );
        }

        const Type elementType =
            expressionInfo(
                *value->elements.front()
            ).type;

        Type arrayType;

        arrayType.valueType =
            elementType.valueType;

        arrayType.nullable =
            false;

        arrayType.isArray =
            true;

        arrayType.className =
            elementType.className;

        arrayType.genericArguments =
            elementType.genericArguments;

        arrayType.elementType =
            std::make_shared<Type>(
                elementType
            );

        return {
            arrayType,
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const BinaryExpression*
            >(&expression)
    ) {
        return expressionInfo(
            *value->left
        );
    }

    if (const auto* value = dynamic_cast<const UnaryExpression*>(&expression)) {
        const ExpressionInfo operand = expressionInfo(*value->operand);

        switch (value->operatorType) {
            case UnaryOperator::Increment:
            case UnaryOperator::Decrement:
                return {operand.type, false, std::nullopt};

            case UnaryOperator::Not:
                return {Type{ValueType::Bool, false}, false, std::nullopt};

            case UnaryOperator::Plus:
                return {operand.type, false, operand.integerLiteral};

            case UnaryOperator::Minus:
                if (operand.integerLiteral.has_value()) {
                    const std::int64_t literal = *operand.integerLiteral;

                    if (literal != std::numeric_limits<std::int64_t>::min()) {
                        return {operand.type, false, -literal};
                    }
                }

                return {operand.type, false, std::nullopt};

            case UnaryOperator::Tilde:
                return {operand.type, false, std::nullopt};
        }
    }

    if (
        const auto* value =
            dynamic_cast<const AwaitExpression*>(
                &expression
            )
    ) {
        const Type taskType =
            expressionInfo(*value->operand).type;

        if (taskType.isVoid) {
            Type result;
            result.isVoid = true;
            return {
                result,
                false,
                std::nullopt
            };
        }

        if (
            !taskType.isTask ||
            taskType.taskResultType == nullptr
        ) {
            BytecodeError::error(
                DiagnosticKind::CodegenError,
                "Await operand does not have a task result type"
            );
        }

        return {
            *taskType.taskResultType,
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<
            const ComparisonExpression*
        >(&expression) != nullptr ||
        dynamic_cast<
            const LogicalExpression*
        >(&expression) != nullptr ||
        dynamic_cast<
            const IsExpression*
        >(&expression) != nullptr
    ) {
        return {
            Type{
                ValueType::Bool,
                false
            },
            false,
            std::nullopt
        };
    }

    if (
        const auto* value =
            dynamic_cast<
                const RangeExpression*
            >(&expression)
    ) {
        return expressionInfo(
            *value->start
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const CallExpression*
            >(&expression)
    ) {
        const auto* member =
            dynamic_cast<const MemberAccessExpression*>(
                value->callee.get()
            );

        if (member != nullptr && member->object != nullptr) {
            if (const auto* alias =
                    dynamic_cast<const Identifier*>(member->object.get())) {
                const auto variableIt =
                    variables.find(alias->name);
    
                const auto importIt =
                    currentImportAliases.find(alias->name);

                if (variableIt == variables.end() &&
                    importIt != currentImportAliases.end()) {
                    const Program& importedModule =
                        resolveImportedModule(importIt->second);

                    std::vector<ExpressionInfo> arguments;
                    arguments.reserve(value->arguments.size());

                    for (const auto& argument : value->arguments) {
                        if (argument == nullptr) {
                            BytecodeError::error(
            DiagnosticKind::CodegenError,
                                "Function argument cannot be null"
                            );
                        }
                        arguments.push_back(expressionInfo(*argument));
                    }

                    const FunctionDeclaration& function =
                        resolveImportedFunction(
                            importedModule,
                            member->member,
                            arguments,
                            value->typeArguments
                        );

                    if (
                        !function.hasReturnType &&
                        !function.isAsync
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Function '" + function.name +
                            "' has no return type"
                        );
                    }

                    Type returnType = function.returnType;
                    if (!value->typeArguments.empty()) {
                        returnType = substituteGenericType(
                            returnType,
                            function.genericParameters,
                            value->typeArguments
                        );
                    }

                    return {
                        makeCallResultType(
                            function.isAsync,
                            function.hasReturnType,
                            returnType
                        ),
                        false,
                        std::nullopt
                    };
                }
            }
        }

        if (
            member != nullptr &&
            member->object != nullptr
        ) {
            if (
                const auto* identifier =
                    dynamic_cast<const Identifier*>(
                        member->object.get()
                    )
            ) {
                const auto variableIt =
                    variables.find(
                        identifier->name
                    );

                const auto enumDeclarationIt =
                    enumDeclarations.find(
                        identifier->name
                    );

                const auto enumIndexIt =
                    enums.find(
                        identifier->name
                    );

                if (
                    variableIt == variables.end() &&
                    enumDeclarationIt != enumDeclarations.end() &&
                    enumIndexIt != enums.end()
                ) {
                    Type result;

                    result.valueType =
                        ValueType::Object;

                    result.nullable =
                        false;

                    result.isArray =
                        false;

                    result.className =
                        identifier->name;

                    return {
                        result,
                        false,
                        std::nullopt
                    };
                }
            }
        }

        std::vector<ExpressionInfo> arguments;

        arguments.reserve(
            value->arguments.size()
        );

        for (
            const auto& argument :
            value->arguments
        ) {
            if (
                argument == nullptr
            ) {
                BytecodeError::error(
            DiagnosticKind::CodegenError,
                    "Function argument cannot be null"
                );
            }

            arguments.push_back(
                expressionInfo(
                    *argument
                )
            );
        }

        if (
            const auto* identifier =
                dynamic_cast<
                    const Identifier*
                >(
                    value->callee.get()
                )
        ) {
            if (binaryModuleGraph != nullptr) {

                const ::FunctionInfo* selected =
                    nullptr;

                int bestScore =
                    std::numeric_limits<int>::max();

                bool ambiguous =
                    false;

                for (
                    const auto& [modulePath, module] :
                    *binaryModuleGraph
                ) {
                    (void)modulePath;

                    if (
                        !currentImports.contains(
                            module.moduleName
                        )
                    ) {
                        continue;
                    }

                    for (
                        const ::FunctionInfo& candidate :
                        module.functions
                    ) {
                        if (
                            !canAccessBinaryFunction(
                                candidate,
                                module
                            )
                        ) {
                            continue;
                        }

                        if (
                            candidate.name !=
                                identifier->name ||
                            !candidate.ownerClass.empty() ||
                            candidate.isConstructor
                        ) {
                            continue;
                        }

                        if (
                            candidate.parameterTypes.size() !=
                            arguments.size()
                        ) {
                            continue;
                        }

                        int score = 0;
                        bool matches = true;

                        for (
                            std::size_t i = 0;
                            i < arguments.size();
                            ++i
                        ) {
                            const Type& target =
                                candidate.parameterTypes[i];

                            const ExpressionInfo& argument =
                                arguments[i];

                            if (
                                !isAssignable(
                                    target,
                                    argument
                                )
                            ) {
                                matches = false;
                                break;
                            }

                            if (
                                argument.isNullLiteral
                            ) {
                                ++score;
                                continue;
                            }

                            if (
                                sameType(
                                    target,
                                    argument.type
                                )
                            ) {
                                continue;
                            }

                            ++score;
                        }

                        if (!matches) {
                            continue;
                        }

                        if (
                            score < bestScore
                        ) {
                            selected =
                                &candidate;

                            bestScore =
                                score;

                            ambiguous =
                                false;

                            continue;
                        }

                        if (
                            score == bestScore
                        ) {
                            ambiguous =
                                true;
                        }
                    }
                }

                if (ambiguous) {
                    BytecodeError::error(
                        DiagnosticKind::AmbiguousOverload,
                        "Ambiguous call to overloaded function '" +
                            identifier->name +
                            "'"
                    );
                }

                if (selected != nullptr) {
                    if (
                        !selected->hasReturnType &&
                        !selected->isAsync
                    ) {
                        BytecodeError::error(
                            DiagnosticKind::CodegenError,
                            "Function '" +
                                selected->name +
                                "' has no return type"
                        );
                    }

                    return {
                        makeCallResultType(
                            selected->isAsync,
                            selected->hasReturnType,
                            selected->returnType
                        ),
                        false,
                        std::nullopt
                    };
                }
            }

            const FunctionDeclaration& function =
                resolveFunction(
                    identifier->name,
                    arguments,
                    value->typeArguments
                );

            if (
                !function.hasReturnType &&
                !function.isAsync
            ) {
                BytecodeError::error(
                    DiagnosticKind::CodegenError,
                    "Function '" +
                        function.name +
                        "' has no return type"
                );
            }

            Type returnType =
                function.returnType;

            if (
                !value->typeArguments.empty()
            ) {
                returnType =
                    substituteGenericType(
                        returnType,
                        function.genericParameters,
                        value->typeArguments
                    );
            }

            return {
                makeCallResultType(
                    function.isAsync,
                    function.hasReturnType,
                    returnType
                ),
                false,
                std::nullopt
            };
        }

        if (
            const auto* member =
                dynamic_cast<
                    const MemberAccessExpression*
                >(
                    value->callee.get()
                )
        ) {
            const ExpressionInfo object =
                expressionInfo(
                    *member->object
                );

            if (
                object.type.valueType !=
                    ValueType::Object ||
                object.type.isArray
            ) {
                BytecodeError::error(
            DiagnosticKind::InvalidMethodCall,
                    "Method call requires an object"
                );
            }

            if (
                object.type.nullable
            ) {
                BytecodeError::error(
            DiagnosticKind::InvalidMethodCall,
                    "Cannot call a method on nullable object"
                );
            }

            if (
                customPrimitiveDeclarations.contains(
                    object.type.className
                )
            ) {
                const CustomPrimitiveDeclaration& declaration =
                    lookupCustomPrimitive(
                        object.type.className
                    );

                const FunctionDeclaration& method =
                    resolveCustomPrimitiveMethod(
                        declaration,
                        member->member,
                        arguments
                    );

                if (
                    !method.hasReturnType &&
                    !method.isAsync
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Custom primitive method '" +
                            declaration.name +
                            "." +
                            method.name +
                            "' has no return type"
                    );
                }

                return {
                    makeCallResultType(
                        method.isAsync,
                        method.hasReturnType,
                        method.returnType
                    ),
                    false,
                    std::nullopt
                };
            }

            if (
                enums.contains(
                    object.type.className
                )
            ) {
                const EnumDeclaration& enumDeclaration =
                    lookupEnum(
                        object.type.className
                    );

                const FunctionDeclaration& method =
                    resolveEnumMethod(
                        enumDeclaration,
                        member->member,
                        arguments
                    );

                if (
                    !method.hasReturnType &&
                    !method.isAsync
                ) {
                    BytecodeError::error(
            DiagnosticKind::CodegenError,
                        "Enum method '" +
                        enumDeclaration.name +
                        "." +
                        method.name +
                        "' has no return type"
                    );
                }

                Type returnType =
                    method.returnType;

                if (
                    !value->typeArguments.empty()
                ) {
                    returnType =
                        substituteGenericType(
                            returnType,
                            method.genericParameters,
                            value->typeArguments
                        );
                }

                return {
                    makeCallResultType(
                        method.isAsync,
                        method.hasReturnType,
                        returnType
                    ),
                    false,
                    std::nullopt
                };
            }

            if (
                binaryModuleGraph != nullptr
            ) {
                const ::FunctionInfo* selected =
                    nullptr;

                int bestScore =
                    std::numeric_limits<int>::max();

                for (
                    const auto& [moduleName, module] :
                    *binaryModuleGraph
                ) {
                    (void)moduleName;

                    for (
                        const ::FunctionInfo& candidate :
                        module.functions
                    ) {
                        if (
                            candidate.ownerClass !=
                                object.type.className ||
                            candidate.name !=
                                member->member ||
                            candidate.isConstructor
                        ) {
                            continue;
                        }

                        if (
                            candidate.parameterTypes.size() !=
                            arguments.size() + 1
                        ) {
                            continue;
                        }

                        int score = 0;
                        bool matches = true;

                        for (
                            std::size_t i = 0;
                            i < arguments.size();
                            ++i
                        ) {
                            const Type& target =
                                candidate.parameterTypes[
                                    i + 1
                                ];

                            const ExpressionInfo& argument =
                                arguments[i];

                            if (
                                argument.isNullLiteral
                            ) {
                                if (
                                    !target.nullable &&
                                    !target.isGenericParameter
                                ) {
                                    matches = false;
                                    break;
                                }

                                ++score;
                                continue;
                            }

                            if (
                                target.isGenericParameter
                            ) {
                                score += 2;
                                continue;
                            }

                            if (
                                sameType(
                                    target,
                                    argument.type
                                )
                            ) {
                                continue;
                            }

                            if (
                                target.valueType ==
                                    ValueType::Byte &&
                                !target.nullable &&
                                !target.isArray &&
                                argument.type.valueType ==
                                    ValueType::Int &&
                                !argument.type.nullable &&
                                !argument.type.isArray &&
                                argument.integerLiteral.has_value() &&
                                *argument.integerLiteral >= 0 &&
                                *argument.integerLiteral <= 255
                            ) {
                                ++score;
                                continue;
                            }

                            matches = false;
                            break;
                        }

                        if (
                            !matches
                        ) {
                            continue;
                        }

                        if (
                            selected == nullptr ||
                            score < bestScore
                        ) {
                            selected =
                                &candidate;

                            bestScore =
                                score;
                        }
                        else if (
                            score ==
                            bestScore
                        ) {
                            BytecodeError::error(
            DiagnosticKind::AmbiguousOverload,
                                "Ambiguous call to overloaded binary method '" +
                                object.type.className +
                                "." +
                                member->member +
                                "'"
                            );
                        }
                    }
                }

                if (
                    selected != nullptr
                ) {
                    if (
                        !selected->hasReturnType &&
                        !selected->isAsync
                    ) {
                        BytecodeError::error(
            DiagnosticKind::CodegenError,
                            "Method '" +
                            object.type.className +
                            "." +
                            selected->name +
                            "' has no return type"
                        );
                    }

                    return {
                        makeCallResultType(
                            selected->isAsync,
                            selected->hasReturnType,
                            selected->returnType
                        ),
                        false,
                        std::nullopt
                    };
                }
            }

            const ClassDeclaration& classDeclaration =
                lookupClass(
                    object.type.isGenericParameter
                        ? "Object"
                        : object.type.className
                );

            const FunctionDeclaration& method =
                resolveMethod(
                    classDeclaration,
                    object.type,
                    member->member,
                    arguments,
                    value->typeArguments
                );

            if (
                !method.hasReturnType &&
                !method.isAsync
            ) {
                BytecodeError::error(
            DiagnosticKind::CodegenError,
                    "Method '" +
                    classDeclaration.name +
                    "." +
                    method.name +
                    "' has no return type"
                );
            }

            Type returnType =
                method.returnType;

            if (
                !value->typeArguments.empty()
            ) {
                returnType =
                    substituteGenericType(
                        returnType,
                        method.genericParameters,
                        value->typeArguments
                    );
            }

            if (
                !object.type.genericArguments.empty()
            ) {
                returnType =
                    substituteGenericType(
                        returnType,
                        classDeclaration.genericParameters,
                        object.type.genericArguments
                    );
            }

            return {
                makeCallResultType(
                    method.isAsync,
                    method.hasReturnType,
                    returnType
                ),
                false,
                std::nullopt
            };
        }
    }

    BytecodeError::error(
            DiagnosticKind::CodegenError,
        "Unsupported expression for type information"
    );
}

BytecodeGenerator::BinaryMethodResolution
BytecodeGenerator::resolveBinaryMethod(
    const std::string& className,
    const std::string& methodName,
    const std::vector<ExpressionInfo>& arguments
) const {
    BinaryMethodResolution result;

    if (binaryModuleGraph == nullptr) {
        return result;
    }

    std::vector<const ClassInfo*> hierarchy;

    for (const auto& [modulePath, module] : *binaryModuleGraph) {
        (void)modulePath;

        std::vector<const ClassInfo*> candidateHierarchy =
            findBinaryClassHierarchy(
                module,
                className
            );

        if (candidateHierarchy.empty()) {
            continue;
        }

        if (result.module != nullptr) {
            BytecodeError::error(
                DiagnosticKind::AmbiguousOverload,
                "Ambiguous imported class '" +
                    className +
                    "'"
            );
        }

        result.module = &module;
        hierarchy = candidateHierarchy;
    }

    if (result.module == nullptr) {
        return result;
    }

    const ::FunctionInfo* selected = nullptr;

    for (const ClassInfo* classInfo : hierarchy) {
        bool declaresMethod = false;

        const ::FunctionInfo* levelSelected = nullptr;

        int bestScore = std::numeric_limits<int>::max();

        for (const ::FunctionInfo& candidate : result.module->functions) {
            if (
                candidate.ownerClass != classInfo->name ||
                candidate.name != methodName ||
                candidate.isConstructor
            ) {
                continue;
            }

            declaresMethod = true;

            if (
                candidate.parameterTypes.size() !=
                arguments.size() + 1
            ) {
                continue;
            }

            int score = 0;
            bool matches = true;

            for (std::size_t i = 0; i < arguments.size(); ++i) {
                const Type& target =
                    candidate.parameterTypes[i + 1];

                const ExpressionInfo& argument =
                    arguments[i];

                if (argument.isNullLiteral) {
                    if (
                        !target.nullable &&
                        !target.isGenericParameter
                    ) {
                        matches = false;
                        break;
                    }

                    ++score;
                    continue;
                }

                if (target.isGenericParameter) {
                    score += 2;
                    continue;
                }

                if (sameType(target, argument.type)) {
                    continue;
                }

                if (
                    target.valueType == ValueType::Byte &&
                    !target.nullable &&
                    !target.isArray &&
                    argument.type.valueType == ValueType::Int &&
                    !argument.type.nullable &&
                    !argument.type.isArray &&
                    argument.integerLiteral.has_value() &&
                    *argument.integerLiteral >= 0 &&
                    *argument.integerLiteral <= 255
                ) {
                    ++score;
                    continue;
                }

                matches = false;
                break;
            }

            if (!matches) {
                continue;
            }

            if (score < bestScore) {
                bestScore = score;
                levelSelected = &candidate;
                continue;
            }

            if (score == bestScore) {
                BytecodeError::error(
                    DiagnosticKind::AmbiguousOverload,
                    "Ambiguous call to binary method '" +
                        className +
                        "." +
                        methodName +
                        "'"
                );
            }
        }

        if (declaresMethod) {
            selected = levelSelected;
            break;
        }
    }

    if (selected == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidMethodCall,
            "No matching binary method '" +
                className +
                "." +
                methodName +
                "'"
        );
    }

    result.function = selected;

    return result;
}

const FunctionDeclaration&
BytecodeGenerator::resolveFunction(
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments
) const {
    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    bool ambiguous = false;

    for (
        const auto& entry :
        functionDeclarations
    ) {
        const FunctionDeclaration* function =
            entry.second;

        if (
            function == nullptr ||
            function->name != name
        ) {
            continue;
        }

        const auto locationIt =
            functionLocations.find(
                function
            );

        if (
            locationIt == functionLocations.end()
        ) {
            continue;
        }

        const DeclarationLocation& location =
            locationIt->second;

        const bool isCurrentModule =
            location.moduleName ==
            currentModuleName;

        const bool isImportedModule =
            currentImports.contains(
                location.moduleName
            );

        if (
            !isCurrentModule &&
            !isImportedModule
        ) {
            continue;
        }

        if (
            !canAccess(
                function->visibility,
                location.packageName,
                location.moduleName,
                nullptr
            )
        ) {
            continue;
        }

        if (
            function->isVariadic
        ) {
            if (
                arguments.size() <
                function->parameters.size()
            ) {
                continue;
            }
        }
        else {
            if (
                function->parameters.size() !=
                arguments.size()
            ) {
                continue;
            }
        }

        if (
            function->genericParameters.size() !=
            typeArguments.size()
        ) {
            continue;
        }

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < function->parameters.size();
            ++i
        ) {
            Type target =
                substituteGenericType(
                    function->parameters[i].type,
                    function->genericParameters,
                    typeArguments
                );

            if (
                target.valueType ==
                    ValueType::Object &&
                !target.isGenericParameter &&
                !target.className.empty()
            ) {
                for (
                    std::size_t genericIndex = 0;
                    genericIndex <
                        function->genericParameters.size();
                    ++genericIndex
                ) {
                    if (
                        function->genericParameters[
                            genericIndex
                        ].name ==
                        target.className
                    ) {
                        if (
                            genericIndex >=
                            typeArguments.size()
                        ) {
                            matches = false;
                            break;
                        }

                        Type replacement =
                            typeArguments[
                                genericIndex
                            ];

                        replacement.nullable =
                            replacement.nullable ||
                            target.nullable;

                        target =
                            std::move(
                                replacement
                            );

                        break;
                    }
                }
            }

            if (!matches) {
                break;
            }

            const ExpressionInfo& argument =
                arguments[i];

            if (
                argument.isNullLiteral
            ) {
                if (
                    !target.nullable &&
                    !target.isGenericParameter
                ) {
                    matches = false;
                    break;
                }

                ++score;
                continue;
            }

            if (
                target.isGenericParameter
            ) {
                score += 2;
                continue;
            }

            if (
                sameType(
                    target,
                    argument.type
                )
            ) {
                continue;
            }

            if (
                isAssignable(
                    target,
                    argument
                )
            ) {
                ++score;
                continue;
            }

            matches = false;
            break;
        }

        if (!matches) {
            continue;
        }

        if (
            score < bestScore
        ) {
            selected =
                function;

            bestScore =
                score;

            ambiguous = false;
        }
        else if (
            score == bestScore
        ) {
            ambiguous = true;
        }
    }

    if (ambiguous) {
        BytecodeError::error(
            DiagnosticKind::AmbiguousOverload,
            "Ambiguous call to overloaded function '" +
            name +
            "'"
        );
    }

    if (
        selected == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::NoMatchingOverload,
            "No matching overload for function '" +
            name +
            "'"
        );
    }

    return *selected;
}

const ConstructorDeclaration&
BytecodeGenerator::resolveConstructor(
    const ClassDeclaration& classDeclaration,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments
) const {

    for (
        std::size_t i = 0;
        i < typeArguments.size();
        ++i
    ) {
    }

    for (
        std::size_t i = 0;
        i < arguments.size();
        ++i
    ) {
    }

    const ConstructorDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const auto& constructor :
        classDeclaration.constructors
    ) {
        if (
            constructor->parameters.size() !=
            arguments.size()
        ) {

            continue;
        }

        bool matches =
            true;

        int score =
            0;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type originalParameterType =
                constructor->parameters[i].type;

            Type parameterType =
                substituteGenericType(
                    originalParameterType,
                    classDeclaration.genericParameters,
                    typeArguments
                );

            const bool same =
                sameType(
                    parameterType,
                    arguments[i].type
                );

            const bool assignable =
                isAssignable(
                    parameterType,
                    arguments[i]
                );

            if (!assignable) {

                matches =
                    false;

                break;
            }

            if (
                sameType(
                    parameterType,
                    arguments[i].type
                )
            ) {

                continue;
            }

            if (
                arguments[i].isNullLiteral
            ) {
                ++score;

                continue;
            }

            if (
                parameterType.valueType ==
                    ValueType::Byte &&
                !parameterType.nullable &&
                !parameterType.isArray &&
                arguments[i].type.valueType ==
                    ValueType::Int &&
                !arguments[i].type.nullable &&
                !arguments[i].type.isArray &&
                arguments[i].integerLiteral.has_value()
            ) {
                ++score;

                continue;
            }

            ++score;
        }

        if (!matches) {

            continue;
        }

        if (
            selected == nullptr ||
            score < bestScore
        ) {
            selected =
                constructor.get();

            bestScore =
                score;
        }

        else if (
            score == bestScore
        ) {
            std::ostringstream message;

            message
                << "Ambiguous constructor for class '"
                << classDeclaration.name
                << "'";

            BytecodeError::error(
            DiagnosticKind::CodegenError,
                message.str()
            );
        }
    }

    if (selected == nullptr) {

        std::ostringstream message;

        message
            << "No matching constructor for class '"
            << classDeclaration.name
            << "' with "
            << arguments.size()
            << " arguments";

        BytecodeError::error(
            DiagnosticKind::CodegenError,
            message.str()
        );
    }

    return *selected;
}

const FunctionDeclaration&
BytecodeGenerator::resolveMethod(
    const ClassDeclaration& classDeclaration,
    const Type& objectType,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments
) const {
    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const auto& method :
        classDeclaration.methods
    ) {
        if (
            method->name != name ||
            method->parameters.size() !=
                arguments.size() ||
            method->genericParameters.size() !=
                typeArguments.size()
        ) {
            continue;
        }

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            Type target =
                method->parameters[i].type;

            if (
                !objectType.genericArguments.empty()
            ) {
                target =
                    substituteGenericType(
                        target,
                        classDeclaration.genericParameters,
                        objectType.genericArguments
                    );
            }

            if (
                !typeArguments.empty()
            ) {
                target =
                    substituteGenericType(
                        target,
                        method->genericParameters,
                        typeArguments
                    );
            }

            const ExpressionInfo& argument =
                arguments[i];

            if (argument.isNullLiteral) {
                if (
                    !target.nullable &&
                    !target.isGenericParameter
                ) {
                    matches = false;
                    break;
                }

                ++score;
                continue;
            }

            if (
                target.isGenericParameter
            ) {
                score += 2;
                continue;
            }

            if (
                sameType(
                    target,
                    argument.type
                )
            ) {
                continue;
            }

            if (
                target.valueType ==
                    ValueType::Object &&
                target.className ==
                    "Object" &&
                !target.isArray &&
                argument.type.valueType ==
                    ValueType::Object &&
                argument.type.isGenericParameter &&
                !argument.type.isArray &&
                target.nullable ==
                    argument.type.nullable
            ) {
                ++score;
                continue;
            }

            if (
                target.valueType ==
                    ValueType::Object &&
                argument.type.valueType ==
                    ValueType::Object &&
                !target.isArray &&
                !argument.type.isArray &&
                target.nullable ==
                    argument.type.nullable
            ) {
                const ClassDeclaration* argumentClass =
                    &lookupClass(
                        argument.type.className
                    );

                while (
                    argumentClass->hasBaseClass
                ) {
                    const ClassDeclaration& baseClass =
                        lookupClass(
                            argumentClass->baseClassName
                        );

                    if (
                        baseClass.name ==
                        target.className
                    ) {
                        ++score;
                        break;
                    }

                    argumentClass =
                        &baseClass;
                }

                if (
                    argumentClass->hasBaseClass ||
                    argumentClass->name ==
                        target.className
                ) {
                    continue;
                }
            }

            if (
                target.valueType ==
                    ValueType::Byte &&
                !target.nullable &&
                !target.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value() &&
                *argument.integerLiteral >= 0 &&
                *argument.integerLiteral <= 255
            ) {
                ++score;
                continue;
            }

            matches = false;
            break;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            selected = method.get();
            bestScore = score;
        }
        else if (score == bestScore) {
            BytecodeError::error(
                DiagnosticKind::AmbiguousOverload,
                "Ambiguous call to overloaded method '" +
                    classDeclaration.name +
                    "." +
                    name +
                    "'"
            );
        }
    }

    if (selected != nullptr) {
        return *selected;
    }

    if (classDeclaration.hasBaseClass) {
        const ClassDeclaration& baseClass =
            lookupClass(
                classDeclaration.baseClassName
            );

        return resolveMethod(
            baseClass,
            objectType,
            name,
            arguments,
            typeArguments
        );
    }

    BytecodeError::error(
        DiagnosticKind::NoMatchingOverload,
        "No matching overload for method '" +
            classDeclaration.name +
            "." +
            name +
            "'"
    );
}

const FunctionDeclaration&
BytecodeGenerator::resolveClassMethod(
    const ClassMethodExpression& expression,
    const std::vector<ExpressionInfo>& arguments
) const {
    if (currentClass == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidMethodCall,
            "Class-qualified method call is only allowed inside a class"
        );
    }

    const ClassDeclaration& targetClass =
        lookupClass(
            expression.className
        );

    const ClassDeclaration* current =
        currentClass;

    bool isAncestor = false;

    while (current != nullptr) {
        if (current->name == targetClass.name) {
            isAncestor = true;
            break;
        }

        if (!current->hasBaseClass) {
            break;
        }

        current =
            &lookupClass(
                current->baseClassName
            );
    }

    if (!isAncestor) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Class '" +
            expression.className +
            "' is not the current class or an ancestor of '" +
            currentClass->name +
            "'"
        );
    }

    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const auto& method :
        targetClass.methods
    ) {
        if (
            method->name != expression.method ||
            method->parameters.size() !=
                arguments.size()
        ) {
            continue;
        }

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type& target =
                method->parameters[i].type;

            const ExpressionInfo& argument =
                arguments[i];

            if (argument.isNullLiteral) {
                if (
                    !target.nullable &&
                    !target.isGenericParameter
                ) {
                    matches = false;
                    break;
                }

                ++score;
                continue;
            }

            if (
                target.isGenericParameter
            ) {
                score += 2;
                continue;
            }

            if (
                sameType(
                    target,
                    argument.type
                )
            ) {
                continue;
            }

            if (
                target.valueType ==
                    ValueType::Byte &&
                !target.nullable &&
                !target.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value() &&
                *argument.integerLiteral >= 0 &&
                *argument.integerLiteral <= 255
            ) {
                ++score;
                continue;
            }

            matches = false;
            break;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            selected =
                method.get();

            bestScore =
                score;
        }
        else if (score == bestScore) {
            BytecodeError::error(
            DiagnosticKind::AmbiguousOverload,
                "Ambiguous call to class-qualified method '" +
                targetClass.name +
                ":" +
                expression.method +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        BytecodeError::error(
            DiagnosticKind::NoMatchingOverload,
            "No matching method '" +
            targetClass.name +
            ":" +
            expression.method +
            "'"
        );
    }

    return *selected;
}

const FunctionDeclaration&
BytecodeGenerator::resolveEnumMethod(
    const EnumDeclaration& enumDeclaration,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const auto& method :
        enumDeclaration.methods
    ) {
        if (
            method->name != name ||
            method->parameters.size() !=
                arguments.size()
        ) {
            continue;
        }

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type& target =
                method->parameters[i].type;

            const ExpressionInfo& argument =
                arguments[i];

            if (argument.isNullLiteral) {
                if (
                    !target.nullable &&
                    !target.isGenericParameter
                ) {
                    matches = false;
                    break;
                }

                ++score;
                continue;
            }

            if (
                target.isGenericParameter
            ) {
                score += 2;
                continue;
            }

            if (
                sameType(
                    target,
                    argument.type
                )
            ) {
                continue;
            }

            if (
                target.valueType ==
                    ValueType::Byte &&
                !target.nullable &&
                !target.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value() &&
                *argument.integerLiteral >= 0 &&
                *argument.integerLiteral <= 255
            ) {
                ++score;
                continue;
            }

            matches = false;
            break;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            selected =
                method.get();

            bestScore =
                score;
        }
        else if (score == bestScore) {
            BytecodeError::error(
            DiagnosticKind::AmbiguousOverload,
                "Ambiguous call to overloaded enum method '" +
                enumDeclaration.name +
                "." +
                name +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        BytecodeError::error(
            DiagnosticKind::NoMatchingOverload,
            "No matching overload for enum method '" +
            enumDeclaration.name +
            "." +
            name +
            "'"
        );
    }

    return *selected;
}

const ClassDeclaration&
BytecodeGenerator::lookupClass(
    const std::string& name
) const {

    const auto it =
        classDeclarations.find(
            name
        );

    if (it == classDeclarations.end()) {
        BytecodeError::error(
            DiagnosticKind::UndefinedClass,
            "Unknown class: " +
            name
        );
    }

    return *it->second;
}

const CustomPrimitiveDeclaration&
BytecodeGenerator::lookupCustomPrimitive(
    const std::string& name
) const {
    const auto it =
        customPrimitiveDeclarations.find(
            name
        );

    if (
        it == customPrimitiveDeclarations.end()
    ) {
        BytecodeError::error(
            DiagnosticKind::UnknownType,
            "Unknown custom primitive: " + name
        );
    }

    const CustomPrimitiveDeclaration* selected =
        nullptr;

    for (
        const CustomPrimitiveDeclaration* declaration :
        it->second
    ) {
        const auto locationIt =
            customPrimitiveLocations.find(
                declaration
            );

        if (
            locationIt == customPrimitiveLocations.end()
        ) {
            continue;
        }

        const DeclarationLocation& location =
            locationIt->second;

        const bool accessible =
            location.packageName == currentPackageName ||
            (
                !location.moduleName.empty() &&
                currentImports.contains(
                    location.moduleName
                )
            );

        if (!accessible) {
            continue;
        }

        if (selected != nullptr) {
            BytecodeError::error(
                DiagnosticKind::CodegenError,
                "Ambiguous custom primitive: " + name
            );
        }

        selected =
            declaration;
    }

    if (selected == nullptr) {
        BytecodeError::error(
            DiagnosticKind::UnknownType,
            "No accessible custom primitive: " + name
        );
    }

    return *selected;
}

const FunctionDeclaration&
BytecodeGenerator::resolveCustomPrimitiveMethod(
    const CustomPrimitiveDeclaration& declaration,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    bool inaccessibleMethodFound = false;

    for (
        const auto& member :
        declaration.members
    ) {
        const auto* method =
            dynamic_cast<
                const FunctionDeclaration*
            >(member.get());

        if (
            method == nullptr ||
            method->name != name ||
            method->parameters.size() != arguments.size() ||
            !method->genericParameters.empty()
        ) {
            continue;
        }

        if (
            method->visibility == Visibility::Private &&
            currentCustomPrimitive != &declaration
        ) {
            inaccessibleMethodFound = true;
            continue;
        }

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type& target =
                method->parameters[i].type;

            const ExpressionInfo& argument =
                arguments[i];

            if (argument.isNullLiteral) {
                if (!target.nullable) {
                    matches = false;
                    break;
                }

                ++score;
                continue;
            }

            if (
                sameType(
                    target,
                    argument.type
                )
            ) {
                continue;
            }

            if (
                target.valueType == ValueType::Byte &&
                !target.nullable &&
                !target.isArray &&
                argument.type.valueType == ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value() &&
                *argument.integerLiteral >= 0 &&
                *argument.integerLiteral <= 255
            ) {
                ++score;
                continue;
            }

            if (
                target.valueType == ValueType::Object &&
                argument.type.valueType == ValueType::Object &&
                target.nullable == argument.type.nullable &&
                isTypeAssignable(
                    target,
                    argument.type
                )
            ) {
                ++score;
                continue;
            }

            matches = false;
            break;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            selected = method;
            bestScore = score;
        }
        else if (score == bestScore) {
            BytecodeError::error(
                DiagnosticKind::AmbiguousOverload,
                "Ambiguous custom primitive method: " +
                    declaration.name + "." + name
            );
        }
    }

    if (selected == nullptr) {
        if (inaccessibleMethodFound) {
            BytecodeError::error(
                DiagnosticKind::InvalidMethodCall,
                "Custom primitive method '" +
                    declaration.name + "." + name +
                    "' is private"
            );
        }

        BytecodeError::error(
            DiagnosticKind::NoMatchingOverload,
            "No matching custom primitive method: " +
                declaration.name + "." + name
        );
    }

    return *selected;
}

const EnumDeclaration&
BytecodeGenerator::lookupEnum(
    const std::string& name
) const {
    const auto it =
        enumDeclarations.find(
            name
        );

    if (it == enumDeclarations.end()) {
        BytecodeError::error(
            DiagnosticKind::UndefinedEnum,
            "Unknown enum: " +
            name
        );
    }

    return *it->second;
}

const ClassInfo&
BytecodeGenerator::getClassInfo(
    const std::string& name
) const {
    const auto it =
        classes.find(
            name
        );

    if (it == classes.end()) {
        BytecodeError::error(
            DiagnosticKind::UndefinedClass,
            "Unknown class: " +
            name
        );
    }

    return bytecode.classes[
        it->second
    ];
}

const FieldInfo&
BytecodeGenerator::getFieldInfo(
    const ClassInfo& classInfo,
    const std::string& name
) const {
    const auto it =
        classInfo.fieldIndices.find(
            name
        );

    if (
        it ==
        classInfo.fieldIndices.end()
    ) {
        BytecodeError::error(
            DiagnosticKind::UndefinedField,
            "Unknown field '" +
            classInfo.name +
            "." +
            name +
            "'"
        );
    }

    return classInfo.fields[
        it->second
    ];
}

const EnumInfo&
BytecodeGenerator::getEnumInfo(
    const std::string& name
) const {
    const auto it =
        enums.find(
            name
        );

    if (it == enums.end()) {
        BytecodeError::error(
            DiagnosticKind::UndefinedEnum,
            "Unknown enum: " +
            name
        );
    }

    return bytecode.enums[
        it->second
    ];
}

const FieldInfo&
BytecodeGenerator::getEnumFieldInfo(
    const EnumInfo& enumInfo,
    const std::string& name
) const {
    const auto it =
        enumInfo.fieldIndices.find(
            name
        );

    if (
        it ==
        enumInfo.fieldIndices.end()
    ) {
        BytecodeError::error(
            DiagnosticKind::UndefinedEnum,
            "Unknown enum field '" +
            enumInfo.name +
            "." +
            name +
            "'"
        );
    }

    return enumInfo.fields[
        it->second
    ];
}

std::uint16_t BytecodeGenerator::registerClass(
    const ClassDeclaration& classDeclaration
) {
    if (
        classes.contains(
            classDeclaration.name
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Class or enum '" +
            classDeclaration.name +
            "' already declared"
        );
    }

    if (
        enums.contains(
            classDeclaration.name
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Class or enum '" +
            classDeclaration.name +
            "' already declared"
        );
    }

    if (
        bytecode.classes.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Class count limit exceeded"
        );
    }

    ClassInfo info;

    info.name =
        classDeclaration.name;

    info.visibility =
        classDeclaration.visibility;

    info.specializationKey =
        classDeclaration.name;

    if (
        classDeclaration.hasBaseClass
    ) {
        const ClassDeclaration& baseClass =
            lookupClass(
                classDeclaration.baseClassName
            );

        const auto baseIndexIt =
            classIndices.find(
                &baseClass
            );

        if (
            baseIndexIt ==
            classIndices.end()
        ) {
            registerClass(
                baseClass
            );
        }

        const ClassInfo& baseInfo =
            getClassInfo(
                classDeclaration.baseClassName
            );

        info.hasBaseClass = true;

        info.baseClassId =
            baseInfo.id;

        for (
            const FieldInfo& baseField :
            baseInfo.fields
        ) {
            const std::uint16_t fieldIndex =
                static_cast<std::uint16_t>(
                    info.fields.size()
                );

            info.fields.push_back({
                baseField.name,
                fieldIndex,
                baseField.type,
                baseField.visibility
            });

            info.fieldIndices.emplace(
                baseField.name,
                fieldIndex
            );
        }
    }

    const std::uint16_t classId =
        static_cast<std::uint16_t>(
            bytecode.classes.size()
        );

    info.id =
        classId;

    for (
        const auto& field :
        classDeclaration.fields
    ) {
        if (
            info.fieldIndices.contains(
                field->name
            )
        ) {
            BytecodeError::error(
            DiagnosticKind::CodegenError,
                "Field '" +
                field->name +
                "' already declared in class '" +
                classDeclaration.name +
                "'"
            );
        }

        const std::uint16_t fieldIndex =
            static_cast<std::uint16_t>(
                info.fields.size()
            );

        FieldInfo fieldInfo;

        fieldInfo.name =
            field->name;

        fieldInfo.index =
            fieldIndex;

        fieldInfo.type =
            field->type;

        fieldInfo.visibility =
            field->visibility;

        info.fields.push_back(
            fieldInfo
        );

        info.fieldIndices.emplace(
            field->name,
            fieldIndex
        );
    }

    classes.emplace(
        classDeclaration.name,
        classId
    );

    classDeclarations.emplace(
        classDeclaration.name,
        &classDeclaration
    );

    classIndices.emplace(
        &classDeclaration,
        classId
    );

    bytecode.classes.push_back(
        std::move(info)
    );

    return classId;
}

std::uint16_t BytecodeGenerator::registerEnum(
    const EnumDeclaration& enumDeclaration
) {
    const auto locationIt =
        enumLocations.find(
            &enumDeclaration
        );

    if (
        enums.contains(
            enumDeclaration.name
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Enum '" +
            enumDeclaration.name +
            "' already declared"
        );
    }

    if (
        classes.contains(
            enumDeclaration.name
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Class or enum '" +
            enumDeclaration.name +
            "' already declared"
        );
    }

    if (
        bytecode.classes.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Class count limit exceeded"
        );
    }

    const std::uint16_t runtimeClassId =
        static_cast<std::uint16_t>(
            bytecode.classes.size()
        );

    ClassInfo runtimeInfo;

    runtimeInfo.name =
        enumDeclaration.name;

    runtimeInfo.id =
        runtimeClassId;

    if (
        enumDeclaration.fields.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidDeclaration,
            "Too many fields in enum '" +
                enumDeclaration.name +
                "'"
        );
    }

    EnumInfo enumInfo;

    if (locationIt == enumLocations.end()) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Internal error: enum module location not registered"
        );
    }

    enumInfo.moduleName =
        locationIt->second.moduleName;

    enumInfo.name =
        enumDeclaration.name;

    enumInfo.id =
        runtimeClassId;

    enumInfo.visibility =
        enumDeclaration.visibility;

    const std::uint16_t variantFieldIndex =
        static_cast<std::uint16_t>(
            enumInfo.fields.size()
        );

    Type variantFieldType;

    variantFieldType.valueType =
        ValueType::Int;

    variantFieldType.nullable =
        false;

    FieldInfo variantField{
        enumVariantFieldName,
        variantFieldIndex,
        variantFieldType,
        Visibility::Private
    };

    enumInfo.fields.push_back(
        variantField
    );

    enumInfo.fieldIndices.emplace(
        enumVariantFieldName,
        variantFieldIndex
    );

    runtimeInfo.fields.push_back(
        variantField
    );

    runtimeInfo.fieldIndices.emplace(
        enumVariantFieldName,
        variantFieldIndex
    );

    for (
        std::size_t i = 0;
        i < enumDeclaration.fields.size();
        ++i
    ) {
        const VariableDeclaration& field =
            *enumDeclaration.fields[i];

        if (
            field.initializer != nullptr
        ) {
            BytecodeError::error(
                DiagnosticKind::CodegenError,
                "Enum field '" +
                    enumDeclaration.name +
                    "." +
                    field.name +
                    "' cannot have an initializer"
            );
        }

        const std::uint16_t fieldIndex =
            static_cast<std::uint16_t>(
                i + 1
            );

        if (
            enumInfo.fieldIndices.contains(
                field.name
            )
        ) {
            BytecodeError::error(
                DiagnosticKind::CodegenError,
                "Field '" +
                    enumDeclaration.name +
                    "." +
                    field.name +
                    "' already declared"
            );
        }

        FieldInfo fieldInfo{
            field.name,
            fieldIndex,
            field.type,
            field.visibility
        };

        enumInfo.fields.push_back(
            fieldInfo
        );

        enumInfo.fieldIndices.emplace(
            field.name,
            fieldIndex
        );

        runtimeInfo.fields.push_back(
            fieldInfo
        );

        runtimeInfo.fieldIndices.emplace(
            field.name,
            fieldIndex
        );
    }

    for (
        std::size_t i = 0;
        i < enumDeclaration.constants.size();
        ++i
    ) {
        const EnumConstant& constant =
            enumDeclaration.constants[i];

        if (
            enumInfo.constantIndices.contains(
                constant.name
            )
        ) {
            BytecodeError::error(
            DiagnosticKind::CodegenError,
                "Enum constant '" +
                enumDeclaration.name +
                "." +
                constant.name +
                "' already declared"
            );
        }

        if (
            i >
            std::numeric_limits<
                std::uint16_t
            >::max()
        ) {
            BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
                "Enum constant count limit exceeded"
            );
        }

        enumInfo.constants.push_back({
            constant.name,
            static_cast<std::uint16_t>(
                i
            )
        });

        enumInfo.constantIndices.emplace(
            constant.name,
            static_cast<std::uint16_t>(
                i
            )
        );
    }

    classes.emplace(
        enumDeclaration.name,
        runtimeClassId
    );

    enums.emplace(
        enumDeclaration.name,
        static_cast<std::uint16_t>(
            bytecode.enums.size()
        )
    );

    enumDeclarations.emplace(
        enumDeclaration.name,
        &enumDeclaration
    );

    enumIndices.emplace(
        &enumDeclaration,
        static_cast<std::uint16_t>(
            bytecode.enums.size()
        )
    );

    bytecode.classes.push_back(
        std::move(
            runtimeInfo
        )
    );

    bytecode.enums.push_back(
        std::move(
            enumInfo
        )
    );

    return runtimeClassId;
}

void BytecodeGenerator::registerFunction(
    const FunctionDeclaration& function,
    std::uint16_t index,
    const std::string& moduleName
) {
    std::vector<Type> parameterTypes;

    parameterTypes.reserve(
        function.parameters.size()
    );

    for (
        const auto& parameter :
        function.parameters
    ) {
        parameterTypes.push_back(
            parameter.type
        );
    }

    const std::string signature =
        functionKey(
            function.name,
            parameterTypes
        );

    const std::string key =
        moduleName.empty()
            ? signature
            : moduleName + "::" + signature;

    if (
        functions.contains(
            key
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Function '" +
            signatureName(
                function.name,
                parameterTypes
            ) +
            "' already declared in module '" +
            moduleName +
            "'"
        );
    }

    functions.emplace(
        key,
        index
    );

    functionDeclarations.emplace(
        key,
        &function
    );
}

std::uint16_t BytecodeGenerator::registerConstructor(
    const ClassDeclaration& classDeclaration,
    const ConstructorDeclaration& constructor,
    std::uint16_t index
) {
    if (
        constructorIndices.contains(
            &constructor
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidConstructorCall,
            "Constructor already registered"
        );
    }

    std::vector<Type> parameterTypes;

    parameterTypes.reserve(
        constructor.parameters.size()
    );

    for (
        const auto& parameter :
        constructor.parameters
    ) {
        parameterTypes.push_back(
            parameter.type
        );
    }

    const std::string key =
        constructorKey(
            classDeclaration.name,
            parameterTypes
        );

    for (
        const auto& existingConstructor :
        classDeclaration.constructors
    ) {
        if (
            existingConstructor.get() ==
            &constructor
        ) {
            continue;
        }

        if (
            !constructorIndices.contains(
                existingConstructor.get()
            )
        ) {
            continue;
        }

        std::vector<Type> existingParameterTypes;

        existingParameterTypes.reserve(
            existingConstructor->parameters.size()
        );

        for (
            const auto& parameter :
            existingConstructor->parameters
        ) {
            existingParameterTypes.push_back(
                parameter.type
            );
        }

        if (
            constructorKey(
                classDeclaration.name,
                existingParameterTypes
            ) ==
            key
        ) {
            BytecodeError::error(
            DiagnosticKind::DuplicateFunction,
                "Duplicate constructor: " +
                key
            );
        }
    }

    constructorIndices.emplace(
        &constructor,
        index
    );

    return index;
}

void BytecodeGenerator::registerMethod(
    const ClassDeclaration& classDeclaration,
    const FunctionDeclaration& function,
    std::uint16_t index
) {
    std::vector<Type> parameterTypes;

    parameterTypes.reserve(
        function.parameters.size()
    );

    for (
        const auto& parameter :
        function.parameters
    ) {
        parameterTypes.push_back(
            parameter.type
        );
    }

    const std::string key =
        methodKey(
            classDeclaration.name,
            function.name,
            parameterTypes
        );

    if (
        methods.contains(
            key
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Method '" +
            classDeclaration.name +
            "." +
            signatureName(
                function.name,
                parameterTypes
            ) +
            "' already declared"
        );
    }

    methods.emplace(
        key,
        index
    );

    methodDeclarations.emplace(
        key,
        &function
    );
}

void BytecodeGenerator::registerEnumMethod(
    const EnumDeclaration& enumDeclaration,
    const FunctionDeclaration& function,
    std::uint16_t index
) {
    std::vector<Type> parameterTypes;

    parameterTypes.reserve(
        function.parameters.size()
    );

    for (
        const auto& parameter :
        function.parameters
    ) {
        parameterTypes.push_back(
            parameter.type
        );
    }

    const std::string key =
        enumMethodKey(
            enumDeclaration.name,
            function.name,
            parameterTypes
        );

    if (
        methods.contains(
            key
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Enum method '" +
            enumDeclaration.name +
            "." +
            signatureName(
                function.name,
                parameterTypes
            ) +
            "' already declared"
        );
    }

    methods.emplace(
        key,
        index
    );

    methodDeclarations.emplace(
        key,
        &function
    );
}

std::uint16_t BytecodeGenerator::specializeFunction(
    const FunctionDeclaration& function,
    const std::vector<Type>& typeArguments
) {
    if (
        function.genericParameters.size() !=
        typeArguments.size()
    ) {
        BytecodeError::error(
            DiagnosticKind::WrongGenericArgumentCount,
            "Generic argument count mismatch for function '" +
            function.name +
            "'"
        );
    }

    if (typeArguments.empty()) {
        const auto it =
            functionIndices.find(
                &function
            );

        if (
            it == functionIndices.end()
        ) {
            BytecodeError::error(
                DiagnosticKind::CodegenError,
                "Internal error: function not registered"
            );
        }

        return it->second;
    }

    std::string key =
        specializationKey(
            function.name,
            typeArguments
        );

    const auto locationIt =
        functionLocations.find(
            &function
        );

    if (
        locationIt != functionLocations.end() &&
        !locationIt->second.moduleName.empty()
    ) {
        key =
            locationIt->second.moduleName +
            "::" +
            key;
    }

    const auto existing =
        specializedFunctions.find(
            key
        );

    if (
        existing != specializedFunctions.end()
    ) {
        return existing->second;
    }

    if (
        bytecode.functions.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Function count limit exceeded"
        );
    }

    const std::uint16_t index =
        static_cast<std::uint16_t>(
            bytecode.functions.size()
        );

    FunctionInfo info;

    info.name =
        function.name;

    info.isAsync =
        function.isAsync;

    info.address = 0;

    info.parameterCount =
        static_cast<std::uint8_t>(
            function.parameters.size()
        );

    info.parameterTypes.reserve(
        function.parameters.size()
    );

    for (
        const auto& parameter :
        function.parameters
    ) {
        info.parameterTypes.push_back(
            substituteGenericType(
                parameter.type,
                function.genericParameters,
                typeArguments
            )
        );
    }

    info.hasReturnType =
        function.hasReturnType;

    if (info.hasReturnType) {
        info.returnType =
            substituteGenericType(
                function.returnType,
                function.genericParameters,
                typeArguments
            );
    }

    info.registerCount = 0;

    info.genericArguments =
        typeArguments;

    info.specializationKey =
        key;

    bytecode.functions.push_back(
        std::move(info)
    );

    specializedFunctions.emplace(
        key,
        index
    );

    functionSpecializations.emplace(
        key,
        FunctionSpecialization{
            &function,
            typeArguments,
            index,
            key
        }
    );

    pendingFunctionSpecializations.push_back(
        key
    );

    return index;
}

std::uint16_t BytecodeGenerator::specializeMethod(
    const ClassDeclaration& classDeclaration,
    const FunctionDeclaration& function,
    const std::vector<Type>& typeArguments
) {
    if (
        function.genericParameters.size() !=
        typeArguments.size()
    ) {
        BytecodeError::error(
            DiagnosticKind::WrongGenericArgumentCount,
            "Generic argument count mismatch for method '" +
            classDeclaration.name +
            "." +
            function.name +
            "'"
        );
    }

    if (typeArguments.empty()) {
        const auto it =
            methodIndices.find(
                &function
            );

        if (
            it == methodIndices.end()
        ) {
            BytecodeError::error(
            DiagnosticKind::CodegenError,
                "Internal error: method not registered"
            );
        }

        return it->second;
    }

    std::ostringstream keyStream;

    keyStream
        << classDeclaration.name
        << "::"
        << function.name
        << '<';

    for (
        std::size_t i = 0;
        i < typeArguments.size();
        ++i
    ) {
        if (i != 0) {
            keyStream << ", ";
        }

        keyStream
            << typeName(
                typeArguments[i]
            );
    }

    keyStream << '>';

    const std::string key =
        keyStream.str();

    const auto existing =
        specializedMethods.find(
            key
        );

    if (
        existing !=
        specializedMethods.end()
    ) {
        return existing->second;
    }

    if (
        bytecode.functions.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Function count limit exceeded"
        );
    }

    const std::uint16_t index =
        static_cast<std::uint16_t>(
            bytecode.functions.size()
        );

    FunctionInfo info;

    info.name =
        function.name;

    info.isAsync =
        function.isAsync;

    info.address = 0;

    Type receiverType;

    receiverType.valueType =
        ValueType::Object;

    receiverType.className =
        classDeclaration.name;

    info.parameterCount =
        static_cast<std::uint8_t>(
            function.parameters.size() + 1
        );

    info.parameterTypes.reserve(
        function.parameters.size() + 1
    );

    info.parameterTypes.push_back(
        receiverType
    );

    for (
        const auto& parameter :
        function.parameters
    ) {
        info.parameterTypes.push_back(
            substituteGenericType(
                parameter.type,
                function.genericParameters,
                typeArguments
            )
        );
    }

    info.hasReturnType =
        function.hasReturnType;

    if (info.hasReturnType) {
        info.returnType =
            substituteGenericType(
                function.returnType,
                function.genericParameters,
                typeArguments
            );
    }

    info.registerCount = 0;

    info.genericArguments =
        typeArguments;

    info.specializationKey =
        key;

    bytecode.functions.push_back(
        std::move(info)
    );

    specializedMethods.emplace(
        key,
        index
    );

    methodSpecializations.emplace(
        key,
        FunctionSpecialization{
            &function,
            typeArguments,
            index,
            key,
            &classDeclaration
        }
    );

    pendingMethodSpecializations.push_back(
        key
    );

    return index;
}

std::uint16_t BytecodeGenerator::specializeClass(
    const ClassDeclaration& classDeclaration,
    const std::vector<Type>& typeArguments
) {
    if (
        classDeclaration.genericParameters.size() !=
        typeArguments.size()
    ) {
        BytecodeError::error(
            DiagnosticKind::WrongGenericArgumentCount,
            "Generic argument count mismatch for class '" +
            classDeclaration.name +
            "'"
        );
    }

    if (typeArguments.empty()) {
        const auto it =
            classIndices.find(
                &classDeclaration
            );

        if (
            it == classIndices.end()
        ) {
            BytecodeError::error(
            DiagnosticKind::CodegenError,
                "Internal error: class not registered"
            );
        }

        return it->second;
    }

    const std::string key =
        specializationKey(
            classDeclaration.name,
            typeArguments
        );

    const auto existing =
        specializedClasses.find(
            key
        );

    if (
        existing != specializedClasses.end()
    ) {
        return existing->second;
    }

    if (
        bytecode.classes.size() >=
        std::numeric_limits<std::uint16_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecode,
            "Class count limit exceeded"
        );
    }

    ClassInfo info;

    info.name =
        genericSpecializationName(
            classDeclaration.name,
            typeArguments
        );

    info.id =
        static_cast<std::uint16_t>(
            bytecode.classes.size()
        );

    info.genericArguments =
        typeArguments;

    info.specializationKey =
        key;

    std::function<Type(const Type&)> substitute;

    substitute =
        [&](const Type& type) -> Type {
            return substituteGenericType(
                type,
                classDeclaration.genericParameters,
                typeArguments
            );
        };

    if (
        classDeclaration.hasBaseClass
    ) {
        const ClassDeclaration& baseClass =
            lookupClass(
                classDeclaration.baseClassName
            );

        const ClassInfo& baseInfo =
            getClassInfo(
                baseClass.name
            );

        info.hasBaseClass = true;

        info.baseClassId =
            baseInfo.id;

        for (
            const FieldInfo& baseField :
            baseInfo.fields
        ) {
            const std::uint16_t fieldIndex =
                static_cast<std::uint16_t>(
                    info.fields.size()
                );

            info.fields.push_back({
                baseField.name,
                fieldIndex,
                substitute(
                    baseField.type
                )
            });

            info.fieldIndices.emplace(
                baseField.name,
                fieldIndex
            );
        }
    }

    for (
        const auto& field :
        classDeclaration.fields
    ) {
        if (
            info.fieldIndices.contains(
                field->name
            )
        ) {
            BytecodeError::error(
            DiagnosticKind::CodegenError,
                "Field '" +
                field->name +
                "' already declared in class '" +
                classDeclaration.name +
                "'"
            );
        }

        const std::uint16_t fieldIndex =
            static_cast<std::uint16_t>(
                info.fields.size()
            );

        FieldInfo fieldInfo;

        fieldInfo.name =
            field->name;

        fieldInfo.index =
            fieldIndex;

        fieldInfo.type =
            substitute(
                field->type
            );

        info.fields.push_back(
            fieldInfo
        );

        info.fieldIndices.emplace(
            field->name,
            fieldIndex
        );
    }

    const std::uint16_t index =
        info.id;

    specializedClasses.emplace(
        key,
        index
    );

    classSpecializations.emplace(
        key,
        ClassSpecialization{
            &classDeclaration,
            typeArguments,
            index,
            key
        }
    );

    classes.emplace(
        info.name,
        index
    );

    bytecode.classes.push_back(
        std::move(info)
    );

    return index;
}

std::string BytecodeGenerator::specializationKey(
    const std::string& name,
    const std::vector<Type>& typeArguments
) const {
    return genericSpecializationName(
        name,
        typeArguments
    );
}

std::vector<Type> BytecodeGenerator::substituteGenericTypes(
    const std::vector<Type>& types,
    const std::vector<GenericParameter>& parameters,
    const std::vector<Type>& arguments
) const {
    std::vector<Type> result;

    result.reserve(types.size());

    for (const Type& type : types) {
        result.push_back(
            substituteGenericType(
                type,
                parameters,
                arguments
            )
        );
    }

    return result;
}

Type BytecodeGenerator::substituteGenericType(
    const Type& type,
    const std::vector<GenericParameter>& parameters,
    const std::vector<Type>& arguments
) const {
    if (
        type.isGenericParameter
    ) {
        const std::string genericName =
            !type.genericParameterName.empty()
                ? type.genericParameterName
                : type.className;

        for (
            std::size_t i = 0;
            i < parameters.size();
            ++i
        ) {
            if (
                parameters[i].name ==
                genericName
            ) {
                if (
                    i >= arguments.size()
                ) {
                    BytecodeError::error(
            DiagnosticKind::GenericInferenceFailed,
                        "Missing generic argument for parameter '" +
                        genericName +
                        "'"
                    );
                }

                Type result =
                    arguments[i];

                result.nullable =
                    result.nullable ||
                    type.nullable;

                return result;
            }
        }

        return type;
    }

    if (
        type.valueType ==
            ValueType::Object &&
        !type.isArray &&
        !type.isGenericParameter
    ) {
        for (
            std::size_t i = 0;
            i < parameters.size();
            ++i
        ) {
            if (
                parameters[i].name ==
                type.className
            ) {
                if (
                    i >= arguments.size()
                ) {
                    BytecodeError::error(
            DiagnosticKind::GenericInferenceFailed,
                        "Missing generic argument for parameter '" +
                        type.className +
                        "'"
                    );
                }

                Type result =
                    arguments[i];

                result.nullable =
                    result.nullable ||
                    type.nullable;

                return result;
            }
        }
    }

    Type result =
        type;

    if (
        result.elementType != nullptr
    ) {
        Type elementType =
            substituteGenericType(
                *result.elementType,
                parameters,
                arguments
            );

        result.elementType =
            std::make_shared<Type>(
                elementType
            );

        if (
            result.isArray
        ) {
            result.valueType =
                elementType.valueType;

            result.className =
                elementType.className;

            result.isGenericParameter =
                elementType.isGenericParameter;

            result.genericParameterName =
                elementType.genericParameterName;

            result.genericArguments =
                elementType.genericArguments;
        }
    }

    result.genericArguments =
        substituteGenericTypes(
            result.genericArguments,
            parameters,
            arguments
        );

    return result;
}

bool BytecodeGenerator::canAccess(
    Visibility visibility,
    const std::string& declarationPackage,
    const std::string& declarationModule,
    const ClassDeclaration* declarationClass
) const {
    if (
        visibility ==
        Visibility::Public
    ) {
        return true;
    }

    if (
        declarationClass != nullptr &&
        currentClass == declarationClass
    ) {
        return true;
    }

    return (
        declarationPackage ==
        currentPackageName &&
        declarationModule ==
        currentModuleName
    );
}

bool BytecodeGenerator::canAccessBinaryFunction(
    const ::FunctionInfo& function,
    const ModuleInfo& module
) const {
    std::string packageName =
        KirPath::toGenericUtf8(
            KirPath::fromUtf8(
                module.moduleName
            ).parent_path()
        );

    for (
        char& character :
        packageName
    ) {
        if (character == '/') {
            character = '.';
        }
    }

    return canAccess(
        function.visibility,
        packageName,
        module.moduleName,
        nullptr
    );
}

bool BytecodeGenerator::canAccessEnum(
    Visibility visibility,
    const std::string& declarationPackage,
    const std::string& declarationModule,
    const EnumDeclaration* declarationEnum
) const {
    if (
        visibility ==
        Visibility::Public
    ) {
        return true;
    }

    if (
        declarationEnum != nullptr &&
        currentEnum == declarationEnum
    ) {
        return true;
    }

    return (
        declarationPackage ==
        currentPackageName &&
        declarationModule ==
        currentModuleName
    );
}

std::string BytecodeGenerator::moduleImportName(
    const Program& program,
    const std::string& moduleName
) {
    if (!program.packageName.empty()) {
        return (
            program.packageName +
            "." +
            moduleName
        );
    }

    return moduleName;
}

std::string BytecodeGenerator::packageToPath(
    const std::string& packageName
) {
    std::string result =
        packageName;

    for (
        char& character :
        result
    ) {
        if (character == '.') {
            character = '/';
        }
    }

    return result;
}

std::string BytecodeGenerator::functionKey(
    const std::string& name,
    const std::vector<Type>& parameters
) {
    return signatureName(
        name,
        parameters
    );
}

std::string BytecodeGenerator::constructorKey(
    const std::string& className,
    const std::vector<Type>& parameters
) {
    std::ostringstream stream;

    stream
        << className
        << ".<init>(";

    for (
        std::size_t i = 0;
        i < parameters.size();
        ++i
    ) {
        if (i != 0) {
            stream << ", ";
        }

        stream
            << typeName(
                parameters[i]
            );
    }

    stream << ")";

    return stream.str();
}

std::string BytecodeGenerator::methodKey(
    const std::string& className,
    const std::string& name,
    const std::vector<Type>& parameters
) {
    return (
        className +
        "::" +
        signatureName(
            name,
            parameters
        )
    );
}

std::string BytecodeGenerator::enumMethodKey(
    const std::string& enumName,
    const std::string& name,
    const std::vector<Type>& parameters
) {
    return (
        enumName +
        "::" +
        signatureName(
            name,
            parameters
        )
    );
}

bool BytecodeGenerator::sameType(
    const Type& left,
    const Type& right
) {
    if (
        left.isTask != right.isTask ||
        left.isVoid != right.isVoid ||
        left.isAsyncFunction != right.isAsyncFunction
    ) {
        return false;
    }

    if (
        left.nullable !=
        right.nullable
    ) {
        return false;
    }

    if (
        left.isArray ||
        right.isArray
    ) {
        if (
            !left.isArray ||
            !right.isArray
        ) {
            return false;
        }

        if (
            left.elementType == nullptr ||
            right.elementType == nullptr
        ) {
            return (
                left.elementType ==
                right.elementType
            );
        }

        return sameType(
            *left.elementType,
            *right.elementType
        );
    }

    if (
        left.isGenericParameter ||
        right.isGenericParameter
    ) {
        return (
            left.isGenericParameter &&
            right.isGenericParameter &&
            left.genericParameterName ==
                right.genericParameterName
        );
    }

    if (
        left.valueType !=
        right.valueType
    ) {
        return false;
    }

    if (left.isTask) {
        if (
            left.taskResultType == nullptr ||
            right.taskResultType == nullptr
        ) {
            return (
                left.taskResultType ==
                right.taskResultType
            );
        }

        return sameType(
            *left.taskResultType,
            *right.taskResultType
        );
    }

    if (left.isFunction || right.isFunction) {
        if (
            !left.isFunction ||
            !right.isFunction ||
            left.parameterTypes.size() !=
                right.parameterTypes.size() ||
            left.returnType == nullptr ||
            right.returnType == nullptr
        ) {
            return (
                left.isFunction &&
                right.isFunction &&
                left.parameterTypes.size() ==
                    right.parameterTypes.size() &&
                left.returnType == right.returnType
            );
        }

        for (
            std::size_t i = 0;
            i < left.parameterTypes.size();
            ++i
        ) {
            if (
                !sameType(
                    left.parameterTypes[i],
                    right.parameterTypes[i]
                )
            ) {
                return false;
            }
        }

        return sameType(
            *left.returnType,
            *right.returnType
        );
    }

    if (
        left.genericArguments.size() !=
        right.genericArguments.size()
    ) {
        return false;
    }

    for (
        std::size_t i = 0;
        i < left.genericArguments.size();
        ++i
    ) {
        if (
            !sameType(
                left.genericArguments[i],
                right.genericArguments[i]
            )
        ) {
            return false;
        }
    }

    if (
        left.valueType ==
        ValueType::Object
    ) {
        return (
            left.className ==
            right.className
        );
    }

    return true;
}

bool BytecodeGenerator::isTypeAssignable(
    const Type& target,
    const Type& value
) const {
    Type resolvedTarget = target;
    Type resolvedValue = value;

    resolvedTarget.nullable = false;
    resolvedValue.nullable = false;

    if (sameType(resolvedTarget, resolvedValue)) {
        return true;
    }

    if (
        resolvedTarget.valueType != ValueType::Object ||
        resolvedValue.valueType != ValueType::Object ||
        resolvedTarget.isArray ||
        resolvedValue.isArray ||
        resolvedTarget.isGenericParameter ||
        resolvedValue.isGenericParameter ||
        !resolvedTarget.genericArguments.empty() ||
        !resolvedValue.genericArguments.empty()
    ) {
        return false;
    }

    const auto targetClass =
        classDeclarations.find(resolvedTarget.className);

    const auto valueClass =
        classDeclarations.find(resolvedValue.className);

    if (
        targetClass == classDeclarations.end() ||
        valueClass == classDeclarations.end()
    ) {
        return false;
    }

    const ClassDeclaration* current =
        valueClass->second;

    while (current != nullptr) {
        if (current->name == resolvedTarget.className) {
            return true;
        }

        if (!current->hasBaseClass) {
            break;
        }

        const auto baseClass =
            classDeclarations.find(current->baseClassName);

        if (baseClass == classDeclarations.end()) {
            return false;
        }

        current = baseClass->second;
    }

    return false;
}

BytecodeGenerator::SmartCastTable
BytecodeGenerator::mergeSmartCastFacts(
    const SmartCastTable& left,
    const SmartCastTable& right
) const {
    SmartCastTable result = left;

    for (const auto& [name, incomingType] : right) {
        const auto existing = result.find(name);

        if (existing == result.end()) {
            result.emplace(name, incomingType);
            continue;
        }

        if (isTypeAssignable(existing->second, incomingType)) {
            existing->second = incomingType;
        }
        else if (!isTypeAssignable(incomingType, existing->second)) {
            result.erase(existing);
        }
    }

    return result;
}

BytecodeGenerator::SmartCastTable
BytecodeGenerator::intersectSmartCastFacts(
    const SmartCastTable& left,
    const SmartCastTable& right
) const {
    SmartCastTable result;

    for (const auto& [name, leftType] : left) {
        const auto rightIt = right.find(name);

        if (rightIt == right.end()) {
            continue;
        }

        if (isTypeAssignable(leftType, rightIt->second)) {
            result.emplace(name, rightIt->second);
        }
        else if (isTypeAssignable(rightIt->second, leftType)) {
            result.emplace(name, leftType);
        }
    }

    return result;
}

BytecodeGenerator::ConditionFacts
BytecodeGenerator::collectConditionFacts(
    const Expression& expression
) const {
    ConditionFacts facts;

    if (
        const auto* unary =
            dynamic_cast<const UnaryExpression*>(&expression)
    ) {
        if (
            unary->operatorType == UnaryOperator::Not &&
            unary->operand != nullptr
        ) {
            const ConditionFacts operandFacts =
                collectConditionFacts(*unary->operand);

            facts.whenTrue = operandFacts.whenFalse;
            facts.whenFalse = operandFacts.whenTrue;
        }

        return facts;
    }

    if (
        const auto* logical =
            dynamic_cast<const LogicalExpression*>(&expression)
    ) {
        if (logical->left == nullptr || logical->right == nullptr) {
            return facts;
        }

        const ConditionFacts leftFacts =
            collectConditionFacts(*logical->left);

        const ConditionFacts rightFacts =
            collectConditionFacts(*logical->right);

        if (logical->operatorType == LogicalOperator::And) {
            facts.whenTrue = mergeSmartCastFacts(
                leftFacts.whenTrue,
                rightFacts.whenTrue
            );

            facts.whenFalse = intersectSmartCastFacts(
                leftFacts.whenFalse,
                rightFacts.whenFalse
            );
        }
        else {
            facts.whenTrue = intersectSmartCastFacts(
                leftFacts.whenTrue,
                rightFacts.whenTrue
            );

            facts.whenFalse = mergeSmartCastFacts(
                leftFacts.whenFalse,
                rightFacts.whenFalse
            );
        }

        return facts;
    }

    if (
        const auto* comparison =
            dynamic_cast<const ComparisonExpression*>(&expression)
    ) {
        if (
            comparison->operatorType != ComparisonOperator::Equal &&
            comparison->operatorType != ComparisonOperator::NotEqual
        ) {
            return facts;
        }

        const Identifier* identifier = nullptr;

        if (
            dynamic_cast<const Identifier*>(comparison->left.get()) != nullptr &&
            dynamic_cast<const NullLiteral*>(comparison->right.get()) != nullptr
        ) {
            identifier =
                dynamic_cast<const Identifier*>(comparison->left.get());
        }
        else if (
            dynamic_cast<const NullLiteral*>(comparison->left.get()) != nullptr &&
            dynamic_cast<const Identifier*>(comparison->right.get()) != nullptr
        ) {
            identifier =
                dynamic_cast<const Identifier*>(comparison->right.get());
        }

        if (identifier == nullptr) {
            return facts;
        }

        const auto variable = variables.find(identifier->name);

        if (
            variable == variables.end() ||
            !variable->second.type.nullable
        ) {
            return facts;
        }

        Type narrowedType = variable->second.type;
        narrowedType.nullable = false;

        if (comparison->operatorType == ComparisonOperator::NotEqual) {
            facts.whenTrue.emplace(identifier->name, narrowedType);
        }
        else {
            facts.whenFalse.emplace(identifier->name, narrowedType);
        }

        return facts;
    }

    if (
        const auto* isExpression =
            dynamic_cast<const IsExpression*>(&expression)
    ) {
        if (isExpression->value == nullptr) {
            return facts;
        }

        const auto* identifier =
            dynamic_cast<const Identifier*>(isExpression->value.get());

        if (identifier == nullptr) {
            return facts;
        }

        const auto variable = variables.find(identifier->name);

        if (
            variable == variables.end() ||
            variable->second.type.valueType != ValueType::Object ||
            variable->second.type.isArray ||
            variable->second.type.isGenericParameter ||
            isExpression->type.valueType != ValueType::Object ||
            isExpression->type.isArray ||
            isExpression->type.isGenericParameter ||
            !classDeclarations.contains(isExpression->type.className)
        ) {
            return facts;
        }

        Type narrowedType = isExpression->type;
        narrowedType.nullable = false;

        facts.whenTrue.emplace(identifier->name, narrowedType);
    }

    return facts;
}

void BytecodeGenerator::applySmartCastFacts(
    const SmartCastTable& facts
) {
    if (smartCastScopes.empty()) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Internal codegen error: Smart Cast scope is missing"
        );
    }

    for (const auto& [name, factType] : facts) {
        if (!variables.contains(name)) {
            continue;
        }

        Type effectiveType = factType;
        bool compatible = true;

        for (const SmartCastTable& activeScope : smartCastScopes) {
            const auto existing = activeScope.find(name);

            if (existing == activeScope.end()) {
                continue;
            }

            if (isTypeAssignable(existing->second, effectiveType)) {
                continue;
            }

            if (isTypeAssignable(effectiveType, existing->second)) {
                effectiveType = existing->second;
                continue;
            }

            compatible = false;
            break;
        }

        if (compatible) {
            smartCastScopes.back().insert_or_assign(
                name,
                effectiveType
            );
        }
    }
}

void BytecodeGenerator::invalidateSmartCast(
    const std::string& name
) {
    for (SmartCastTable& scope : smartCastScopes) {
        scope.erase(name);
    }
}

bool BytecodeGenerator::isAssignable(
    const Type& target,
    const ExpressionInfo& value
) const {
    if (value.isNullLiteral) {
        return target.nullable || target.isGenericParameter;
    }

    if (value.type.nullable && !target.nullable) {
        return false;
    }

    if (target.isGenericParameter) {
        return true;
    }

    Type targetType = target;
    Type valueType = value.type;

    targetType.nullable = false;
    valueType.nullable = false;

    // Проверяем точное совпадение и наследование.
    if (isTypeAssignable(targetType, valueType)) {
        return true;
    }

    if (
        target.nullable ||
        target.isArray ||
        value.type.nullable ||
        value.type.isArray ||
        value.type.valueType != ValueType::Int ||
        !value.integerLiteral.has_value()
    ) {
        return false;
    }

    const std::int64_t literal = *value.integerLiteral;

    switch (target.valueType) {
        case ValueType::Byte:
            return literal >= -128 && literal <= 127;

        case ValueType::UByte:
            return literal >= 0 && literal <= 255;

        case ValueType::Short:
            return literal >= -32768 && literal <= 32767;

        case ValueType::UShort:
            return literal >= 0 && literal <= 65535;

        case ValueType::Int:
            return literal >= std::numeric_limits<std::int32_t>::min() &&
                   literal <= std::numeric_limits<std::int32_t>::max();

        case ValueType::UInt:
            return literal >= 0 &&
                   static_cast<std::uint64_t>(literal) <=
                       std::numeric_limits<std::uint32_t>::max();

        case ValueType::Long:
            return true;

        case ValueType::ULong:
            return literal >= 0;

        case ValueType::Size:
            if (sizeof(void*) == 4) {
                return literal >= std::numeric_limits<std::int32_t>::min() &&
                       literal <= std::numeric_limits<std::int32_t>::max();
            }
            return true;

        case ValueType::USize:
            if (sizeof(void*) == 4) {
                return literal >= 0 &&
                       static_cast<std::uint64_t>(literal) <=
                           std::numeric_limits<std::uint32_t>::max();
            }
            return literal >= 0;

        default:
            return false;
    }
}

std::string BytecodeGenerator::typeName(
    const Type& type
) {
    if (type.isVoid) {
        return "void";
    }

    if (type.isTask) {
        return "Task<" +
            (
                type.taskResultType != nullptr
                    ? typeName(*type.taskResultType)
                    : std::string("void")
            ) +
            ">";
    }

    if (
        type.isGenericParameter
    ) {
        std::string name =
            type.genericParameterName;

        if (type.nullable) {
            name += '?';
        }

        return name;
    }

    if (type.isArray) {
        if (type.elementType == nullptr) {
            return "<?>[]";
        }

        std::string name =
            typeName(
                *type.elementType
            );

        name += "[]";

        if (type.nullable) {
            name += '?';
        }

        return name;
    }

    std::string name;

    switch (type.valueType) {
        case ValueType::Int:
            name = "int";
            break;

        case ValueType::Float:
            name = "float";
            break;

        case ValueType::Byte:
            name = "byte";
            break;

        case ValueType::String:
            name = "string";
            break;

        case ValueType::Bool:
            name = "bool";
            break;

        case ValueType::Char:
            name = "char";
            break;

        case ValueType::Short:
            name = "short";
            break;

        case ValueType::UShort:
            name = "ushort";
            break;

        case ValueType::UByte:
            name = "ubyte";
            break;

        case ValueType::UInt:
            name = "uint";
            break;

        case ValueType::Long:
            name = "long";
            break;

        case ValueType::ULong:
            name = "ulong";
            break;

        case ValueType::Size:
            name = "size";
            break;

        case ValueType::USize:
            name = "usize";
            break;

        case ValueType::Object:
            name = type.className;

            if (
                !type.genericArguments.empty()
            ) {
                name += '<';

                for (
                    std::size_t i = 0;
                    i < type.genericArguments.size();
                    ++i
                ) {
                    if (i != 0) {
                        name += ", ";
                    }

                    name +=
                        typeName(
                            type.genericArguments[i]
                        );
                }

                name += '>';
            }

            break;
    }

    if (type.nullable) {
        name += '?';
    }

    return name;
}

std::string BytecodeGenerator::signatureName(
    const std::string& name,
    const std::vector<Type>& parameters
) {
    std::ostringstream output;

    output << name << '(';

    for (
        std::size_t i = 0;
        i < parameters.size();
        ++i
    ) {
        if (i != 0) {
            output << ", ";
        }

        output << typeName(
            parameters[i]
        );
    }

    output << ')';

    return output.str();
}