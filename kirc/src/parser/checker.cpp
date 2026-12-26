#include "checker.hpp"
#include "error.hpp"

#include "path.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <iostream>
#include <unordered_set>

namespace {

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

Type substituteClassGenericType(
    const Type& type,
    const ClassDeclaration& classDeclaration,
    const Type& objectType
) {
    Type result = type;

    if (
        result.valueType == ValueType::Object &&
        !result.isArray
    ) {
        const std::string genericName =
            result.isGenericParameter
                ? (
                    !result.genericParameterName.empty()
                        ? result.genericParameterName
                        : result.className
                )
                : result.className;

        for (
            std::size_t i = 0;
            i < classDeclaration.genericParameters.size();
            ++i
        ) {
            if (
                classDeclaration.genericParameters[i].name !=
                genericName
            ) {
                continue;
            }

            if (
                i >= objectType.genericArguments.size()
            ) {
                return result;
            }

            Type substituted =
                objectType.genericArguments[i];

            substituted.nullable =
                substituted.nullable ||
                result.nullable;

            return substituted;
        }
    }

    if (
        result.isArray &&
        result.elementType != nullptr
    ) {
        Type elementType =
            substituteClassGenericType(
                *result.elementType,
                classDeclaration,
                objectType
            );

        result.elementType =
            std::make_shared<Type>(
                elementType
            );

        result.valueType =
            elementType.valueType;

        result.className =
            elementType.className;

        result.genericArguments =
            elementType.genericArguments;

        result.isGenericParameter =
            elementType.isGenericParameter;

        result.genericParameterName =
            elementType.genericParameterName;
    }

    for (
        Type& argument :
        result.genericArguments
    ) {
        argument =
            substituteClassGenericType(
                argument,
                classDeclaration,
                objectType
            );
    }

    return result;
}

bool isIntegerValueType(
    ValueType type
) {
    switch (type) {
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
            return true;

        default:
            return false;
    }
}

bool isSignedIntegerValueType(
    ValueType type
) {
    switch (type) {
        case ValueType::Byte:
        case ValueType::Short:
        case ValueType::Int:
        case ValueType::Long:
        case ValueType::Size:
            return true;

        default:
            return false;
    }
}

bool isNumericValueType(
    ValueType type
) {
    return
        isIntegerValueType(type) ||
        type == ValueType::Float;
}

bool isIntegerLiteralInRange(
    ValueType type,
    std::int64_t value
) {
    switch (type) {
        case ValueType::Byte:
            return
                value >=
                    std::numeric_limits<std::int8_t>::min() &&
                value <=
                    std::numeric_limits<std::int8_t>::max();

        case ValueType::UByte:
            return
                value >= 0 &&
                static_cast<std::uint64_t>(value) <=
                    std::numeric_limits<std::uint8_t>::max();

        case ValueType::Short:
            return
                value >=
                    std::numeric_limits<std::int16_t>::min() &&
                value <=
                    std::numeric_limits<std::int16_t>::max();

        case ValueType::UShort:
            return
                value >= 0 &&
                static_cast<std::uint64_t>(value) <=
                    std::numeric_limits<std::uint16_t>::max();

        case ValueType::Int:
            return
                value >=
                    std::numeric_limits<std::int32_t>::min() &&
                value <=
                    std::numeric_limits<std::int32_t>::max();

        case ValueType::UInt:
            return
                value >= 0 &&
                static_cast<std::uint64_t>(value) <=
                    std::numeric_limits<std::uint32_t>::max();

        case ValueType::Long:
            return
                value >=
                    std::numeric_limits<std::int64_t>::min() &&
                value <=
                    std::numeric_limits<std::int64_t>::max();

        case ValueType::ULong:
            return
                value >= 0 &&
                value <=
                    std::numeric_limits<std::int64_t>::max();

        case ValueType::Size:
            if (sizeof(void*) == 4) {
                return
                    value >=
                        std::numeric_limits<std::int32_t>::min() &&
                    value <=
                        std::numeric_limits<std::int32_t>::max();
            }

            return
                value >=
                    std::numeric_limits<std::int64_t>::min() &&
                value <=
                    std::numeric_limits<std::int64_t>::max();

        case ValueType::USize:
            if (sizeof(void*) == 4) {
                return
                    value >= 0 &&
                    static_cast<std::uint64_t>(value) <=
                        std::numeric_limits<std::uint32_t>::max();
            }

            return
                value >= 0 &&
                value <=
                    std::numeric_limits<std::int64_t>::max();

        default:
            return false;
    }
}

}

void TypeChecker::check(
    const Program& program
) {
    classGenericParameterRegistry.clear();
    currentClassGenericParameters.clear();
    currentFunctionGenericParameters.clear();
    functions.clear();
    classes.clear();
    customPrimitives.clear();
    binaryClasses.clear();
    classBaseDeclarations.clear();
    constructors.clear();
    enums.clear();
    globalVariables.clear();

    functionLocations.clear();
    classLocations.clear();
    constructorLocations.clear();
    enumLocations.clear();
    variableLocations.clear();

    scopes.clear();

    currentFunction = nullptr;
    currentConstructor = nullptr;
    currentClass = nullptr;
    currentCustomPrimitive = nullptr;
    currentEnum = nullptr;
    currentProgram = nullptr;

    currentPackageName.clear();
    currentModuleName.clear();
    currentImports.clear();
    currentImportAliases.clear();

    moduleGraph = nullptr;

    collectClasses(
        program,
        ""
    );

    collectCustomPrimitives(
        program,
        ""
    );

    collectConstructors(
        program,
        ""
    );

    collectEnums(
        program,
        ""
    );

    collectFunctions(
        program,
        ""
    );

    collectGlobalVariables(
        program,
        ""
    );

    if (program.imports.empty()) {
        prepareClassHierarchy(
            program,
            ""
        );

        validateClassHierarchy();
    }

    currentProgram = &program;
    currentPackageName =
        program.packageName;

    for (
        const std::unique_ptr<ImportDeclaration>& import :
        program.imports
    ) {
        currentImports.insert(
            import->path
        );
    }

    checkProgram(program);

    currentProgram = nullptr;
    currentPackageName.clear();
    currentModuleName.clear();
    currentImports.clear();
    currentImportAliases.clear();
}

void TypeChecker::check(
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
    classGenericParameterRegistry.clear();
    currentClassGenericParameters.clear();
    currentFunctionGenericParameters.clear();
    functions.clear();
    classes.clear();
    customPrimitives.clear();
    binaryClasses.clear();
    classBaseDeclarations.clear();
    constructors.clear();
    enums.clear();
    globalVariables.clear();

    functionLocations.clear();
    classLocations.clear();
    constructorLocations.clear();
    enumLocations.clear();
    variableLocations.clear();

    scopes.clear();

    currentFunction = nullptr;
    currentConstructor = nullptr;
    currentClass = nullptr;
    currentCustomPrimitive = nullptr;
    currentEnum = nullptr;
    currentProgram = nullptr;

    currentPackageName.clear();
    currentModuleName.clear();
    currentImports.clear();
    currentImportAliases.clear();
    currentClassGenericParameters.clear();
    currentFunctionGenericParameters.clear();

    moduleGraph = &modules;
    
    binaryModuleGraph = &binaryModules;

    prepareModules(modules);

    for (
        const auto& [modulePath, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        prepareClassHierarchy(
            *module,
            moduleNameFromProgram(
                *module,
                modulePath
            )
        );
    }

    validateClassHierarchy();

    bool entryFound = false;

    for (
        const auto& [modulePath, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        if (module.get() == &program) {
            entryFound = true;
            break;
        }
    }

    if (!entryFound) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Internal checker error: entry module is not "
            "present in the module graph"
            )
        );
    }

    checkProgram(program);

    for (
        const auto& [modulePath, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        if (module.get() == &program) {
            continue;
        }

        checkProgram(*module);
    }

    currentProgram = nullptr;
    currentPackageName.clear();
    currentModuleName.clear();
    currentImports.clear();
    currentImportAliases.clear();
    moduleGraph = nullptr;
    binaryModuleGraph = nullptr;
}

void TypeChecker::checkProgram(
    const Program& program
) {
    const std::string previousPackage =
        currentPackageName;

    const std::string previousModule =
        currentModuleName;

    const std::unordered_set<std::string>
        previousImports =
            currentImports;

    const std::unordered_map<
        std::string,
        std::string
    >
        previousImportAliases =
            currentImportAliases;

    currentProgram = &program;

    currentPackageName =
        program.packageName;

    currentModuleName.clear();
    currentImports.clear();
    currentImportAliases.clear();

    if (moduleGraph != nullptr) {
        for (
            const auto& [modulePath, module] :
            *moduleGraph
        ) {
            if (
                module != nullptr &&
                module.get() == &program
            ) {
                currentModuleName =
                    moduleNameFromProgram(
                        program,
                        modulePath
                    );

                break;
            }
        }
    }

    for (
        const std::unique_ptr<ImportDeclaration>& import :
        program.imports
    ) {
        const std::string moduleName =
            resolveImportedModuleName(
                *import
            );

        if (
            moduleName.empty()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Imported module not found: " +
                import->path
            )
        );
        }

        currentImports.insert(
            moduleName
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
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid module alias for import: " +
                import->path
            )
        );
        }

        if (
            currentImportAliases.find(
                alias
            ) != currentImportAliases.end()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate module alias: " +
                alias
            )
        );
        }

        currentImportAliases.emplace(
            alias,
            moduleName
        );
    }

    pushScope();

    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        checkTopLevelStatement(
            *statement
        );
    }

    popScope();

    currentProgram = nullptr;

    currentPackageName =
        previousPackage;

    currentModuleName =
        previousModule;

    currentImports =
        previousImports;

    currentImportAliases =
        previousImportAliases;
}

void TypeChecker::prepareModules(
    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >& modules
) {
    for (
        const auto& [modulePath, module] :
        modules
    ) {
        if (module == nullptr) {
            continue;
        }

        const std::string moduleName =
            moduleNameFromProgram(
                *module,
                modulePath
            );

        collectClasses(
            *module,
            moduleName
        );

        collectCustomPrimitives(
            *module,
            moduleName
        );

        collectConstructors(
            *module,
            moduleName
        );

        collectEnums(
            *module,
            moduleName
        );

        collectFunctions(
            *module,
            moduleName
        );

        collectGlobalVariables(
            *module,
            moduleName
        );
    }

    if (binaryModuleGraph == nullptr) {
        return;
    }

    for (
        const auto& [modulePath, module] :
        *binaryModuleGraph
    ) {
        if (
            modules.find(modulePath) !=
            modules.end()
        ) {
            continue;
        }

        std::string packageName =
            KirPath::toGenericUtf8(
                KirPath::fromUtf8(module.moduleName).parent_path()
            );

        for (
            char& character :
            packageName
        ) {
            if (character == '/') {
                character = '.';
            }
        }

        const DeclarationLocation location{
            packageName,
            module.moduleName
        };

        std::unordered_set<std::string> binaryEnumNames;

        for (
            const ::EnumInfo& binaryEnum :
            module.enums
        ) {
            binaryEnumNames.insert(
                binaryEnum.name
            );
        }

        for (
            const ::ClassInfo& binaryClass :
            module.classes
        ) {
            if (!binaryClass.isDeclared) {
                continue;
            }

            if (
                binaryEnumNames.find(binaryClass.name) !=
                binaryEnumNames.end()
            ) {
                continue;
            }

            if (
                enums.find(binaryClass.name) !=
                enums.end()
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Class and enum cannot have the same name: " +
                        binaryClass.name
                    )
                );
            }

            const auto sourceIt =
                classes.find(binaryClass.name);

            if (sourceIt != classes.end()) {
                for (
                    const ClassInfo& existing :
                    sourceIt->second
                ) {
                    if (
                        existing.location.packageName ==
                        location.packageName
                    ) {
                        throw CompilerError(
                            DiagnosticKind::TypeMismatch,
                            0,
                            0,
                            std::string("Type error: ") + (
                                "Duplicate class declaration: " +
                                binaryClass.name
                            )
                        );
                    }
                }
            }

            std::vector<BinaryClassInfo>& entries =
                binaryClasses[binaryClass.name];

            for (
                const BinaryClassInfo& existing :
                entries
            ) {
                if (
                    existing.location.packageName ==
                    location.packageName
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Duplicate class declaration: " +
                            binaryClass.name
                        )
                    );
                }
            }

            entries.push_back(
                BinaryClassInfo{
                    &binaryClass,
                    &module,
                    location
                }
            );
        }

        for (
            const ::EnumInfo& binaryEnum :
            module.enums
        ) {
            std::string packageName =
                KirPath::toGenericUtf8(
                    KirPath::fromUtf8(module.moduleName).parent_path()
                );

            for (
                char& character :
                packageName
            ) {
                if (character == '/') {
                    character = '.';
                }
            }

            const DeclarationLocation location{
                packageName,
                module.moduleName
            };

            std::vector<EnumInfo>& entries =
                enums[binaryEnum.name];

            for (
                const EnumInfo& existing :
                entries
            ) {
                if (
                    existing.location.packageName ==
                    location.packageName
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Duplicate enum declaration: " +
                            binaryEnum.name
                        )
                    );
                }
            }

            entries.push_back(
                EnumInfo{
                    nullptr,
                    &binaryEnum,
                    binaryEnum.visibility,
                    location
                }
            );
        }

        for (
            const ::GlobalVariableInfo& global :
            module.globals
        ) {
            std::string packageName =
                KirPath::toGenericUtf8(
                    KirPath::fromUtf8(module.moduleName).parent_path()
                );

            for (
                char& character :
                packageName
            ) {
                if (character == '/') {
                    character = '.';
                }
            }

            const DeclarationLocation location{
                packageName,
                module.moduleName
            };

            std::vector<GlobalVariableInfo>& variables =
                globalVariables[global.name];

            for (
                const GlobalVariableInfo& existing :
                variables
            ) {
                if (
                    existing.location.packageName ==
                    location.packageName
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Duplicate global variable declaration: " +
                            global.name
                        )
                    );
                }
            }

            variables.push_back(
                GlobalVariableInfo{
                    nullptr,
                    global.type,
                    global.visibility,
                    location
                }
            );
        }
    }
}

void TypeChecker::prepareClassHierarchy(
    const Program& program,
    const std::string& moduleName
) {
    const Program* previousProgram =
        currentProgram;

    const std::string previousPackage =
        currentPackageName;

    const std::string previousModule =
        currentModuleName;

    const auto previousImports =
        currentImports;

    const auto previousImportAliases =
        currentImportAliases;

    const ClassDeclaration* previousClass =
        currentClass;

    currentProgram = &program;

    currentPackageName =
        program.packageName;

    currentModuleName =
        moduleName;

    currentImports.clear();
    currentImportAliases.clear();

    for (
        const std::unique_ptr<ImportDeclaration>& import :
        program.imports
    ) {
        const std::string importedModule =
            resolveImportedModuleName(
                *import
            );

        if (importedModule.empty()) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Imported module not found: " +
                import->path
            )
        );
        }

        currentImports.insert(
            importedModule
        );
    }

    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        const auto* declaration =
            dynamic_cast<const ClassDeclaration*>(
                statement.get()
            );

        if (
            declaration == nullptr ||
            !declaration->hasBaseClass
        ) {
            continue;
        }

        currentClass =
            declaration;

        const ClassDeclaration& baseClass =
            lookupClass(
                declaration->baseClassName
            );

        if (
            &baseClass == declaration
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class cannot inherit from itself: " +
                declaration->name
            )
        );
        }

        classBaseDeclarations.insert_or_assign(
            declaration,
            &baseClass
        );
    }

    currentClass =
        previousClass;

    currentProgram =
        previousProgram;

    currentPackageName =
        previousPackage;

    currentModuleName =
        previousModule;

    currentImports =
        previousImports;

    currentImportAliases =
        previousImportAliases;
}

void TypeChecker::validateClassHierarchy() const {
    for (
        const auto& entry :
        classBaseDeclarations
    ) {
        std::unordered_set<
            const ClassDeclaration*
        > visited;

        const ClassDeclaration* current =
            entry.first;

        while (current != nullptr) {
            if (
                !visited.insert(current).second
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Inheritance cycle detected involving class '" +
                    entry.first->name +
                    "'"
            )
        );
            }

            const auto base =
                classBaseDeclarations.find(
                    current
                );

            if (
                base == classBaseDeclarations.end()
            ) {
                break;
            }

            current =
                base->second;
        }
    }
}

void TypeChecker::collectClasses(
    const Program& program,
    const std::string& moduleName
) {
    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        const auto* classDeclaration =
            dynamic_cast<const ClassDeclaration*>(
                statement.get()
            );

        if (classDeclaration == nullptr) {
            continue;
        }

        // Register all generic parameters before checking classes.
        GenericParameterTable genericParameters;

        for (
            const GenericParameter& parameter :
            classDeclaration->genericParameters
        ) {
            if (parameter.name.empty()) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Generic parameter name cannot be empty"
            )
        );
            }

            if (
                !genericParameters.insert(
                    parameter.name
                ).second
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate class generic parameter: " +
                    parameter.name
            )
        );
            }
        }

        classGenericParameterRegistry.emplace(
            classDeclaration,
            genericParameters
        );

        if (
            enums.find(
                classDeclaration->name
            ) != enums.end()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class and enum cannot have the same name: " +
                classDeclaration->name
            )
        );
        }

        const DeclarationLocation location{
            program.packageName,
            moduleName
        };

        std::vector<ClassInfo>& entries =
            classes[classDeclaration->name];

        for (
            const ClassInfo& existing :
            entries
        ) {
            if (
                existing.location.packageName ==
                location.packageName
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate class declaration: " +
                    classDeclaration->name
            )
        );
            }
        }

        entries.push_back(
            ClassInfo{
                classDeclaration,
                location
            }
        );

        classLocations.emplace(
            classDeclaration,
            location
        );
    }
}

void TypeChecker::collectCustomPrimitives(
    const Program& program,
    const std::string& moduleName
) {
    const DeclarationLocation location{
        program.packageName,
        moduleName
    };

    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        const auto* declaration =
            dynamic_cast<const CustomPrimitiveDeclaration*>(
                statement.get()
            );

        if (declaration == nullptr) {
            continue;
        }

        if (declaration->name.empty()) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Type error: Custom primitive name cannot be empty"
            );
        }

        if (
            classes.find(declaration->name) != classes.end() ||
            enums.find(declaration->name) != enums.end()
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Type error: Custom primitive name conflicts with another type: " +
                    declaration->name
            );
        }

        auto& entries =
            customPrimitives[declaration->name];

        for (
            const CustomPrimitiveInfo& existing :
            entries
        ) {
            if (
                existing.location.packageName ==
                location.packageName
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Duplicate custom primitive declaration: " +
                        declaration->name
                );
            }
        }

        entries.push_back(
            CustomPrimitiveInfo{
                declaration,
                location
            }
        );
    }
}

const TypeChecker::CustomPrimitiveInfo*
TypeChecker::lookupCustomPrimitive(
    const std::string& name
) const {
    const auto it =
        customPrimitives.find(name);

    if (it == customPrimitives.end()) {
        return nullptr;
    }

    const CustomPrimitiveInfo* selected = nullptr;

    for (const CustomPrimitiveInfo& info : it->second) {
        const bool accessible =
            info.location.packageName == currentPackageName ||
            (
                !info.location.moduleName.empty() &&
                currentImports.find(info.location.moduleName) !=
                    currentImports.end()
            );

        if (!accessible) {
            continue;
        }

        if (selected != nullptr) {
            error(
                "Ambiguous custom primitive: " + name
            );
        }

        selected = &info;
    }

    return selected;
}

Type TypeChecker::customPrimitiveBaseType(
    const CustomPrimitiveDeclaration& declaration
) const {
    if (!declaration.hasBaseType) {
        Type type;
        type.valueType = ValueType::Object;
        type.className = declaration.name;
        return type;
    }

    return resolveType(declaration.baseType);
}

const FunctionDeclaration&
TypeChecker::resolveCustomPrimitiveMethod(
    const CustomPrimitiveInfo& primitive,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const FunctionDeclaration* selected = nullptr;

    for (
        const std::unique_ptr<Statement>& member :
        primitive.declaration->members
    ) {
        const auto* method =
            dynamic_cast<const FunctionDeclaration*>(
                member.get()
            );

        if (
            method == nullptr ||
            method->name != name ||
            method->parameters.size() != arguments.size()
        ) {
            continue;
        }

        if (!method->genericParameters.empty()) {
            continue;
        }

        const bool accessible =
            method->visibility == Visibility::Public ||
            currentCustomPrimitive == primitive.declaration;

        if (!accessible) {
            continue;
        }

        bool matches = true;

        for (std::size_t i = 0; i < arguments.size(); ++i) {
            if (
                !isAssignable(
                    method->parameters[i].type,
                    arguments[i]
                )
            ) {
                matches = false;
                break;
            }
        }

        if (!matches) {
            continue;
        }

        if (selected != nullptr) {
            error(
                "Ambiguous custom primitive method: " +
                primitive.declaration->name + "." + name
            );
        }

        selected = method;
    }

    if (selected == nullptr) {
        error(
            "No accessible matching custom primitive method: " +
            primitive.declaration->name + "." + name
        );
    }

    return *selected;
}

void TypeChecker::collectConstructors(
    const Program& program,
    const std::string& moduleName
) {
    const DeclarationLocation location{
        program.packageName,
        moduleName
    };

    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        const auto* classDeclaration =
            dynamic_cast<const ClassDeclaration*>(
                statement.get()
            );

        if (classDeclaration == nullptr) {
            continue;
        }

        std::vector<ConstructorInfo>& entries =
            constructors[classDeclaration->name];

        for (
            const std::unique_ptr<ConstructorDeclaration>& constructor :
            classDeclaration->constructors
        ) {
            if (constructor == nullptr) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class '" +
                    classDeclaration->name +
                    "' contains an invalid constructor"
            )
        );
            }

            if (
                constructor->name !=
                classDeclaration->name
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Constructor name must match class name: " +
                    classDeclaration->name
            )
        );
            }

            for (
                const ConstructorInfo& existing :
                entries
            ) {
                if (
                    existing.declaration == nullptr
                ) {
                    continue;
                }

                if (
                    existing.location.packageName !=
                    location.packageName
                ) {
                    continue;
                }

                if (
                    existing.location.moduleName !=
                    location.moduleName
                ) {
                    continue;
                }

                if (
                    existing.declaration->name !=
                    constructor->name
                ) {
                    continue;
                }

                if (
                    sameConstructorSignature(
                        *existing.declaration,
                        *constructor
                    )
                ) {
                    std::vector<Type> types;

                    types.reserve(
                        constructor->parameters.size()
                    );

                    for (
                        const FunctionParameter& parameter :
                        constructor->parameters
                    ) {
                        types.push_back(
                            parameter.type
                        );
                    }

                    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate constructor signature: " +
                        constructorSignatureName(
                            classDeclaration->name,
                            types
                        )
            )
        );
                }
            }

            entries.push_back(
                ConstructorInfo{
                    constructor.get(),
                    location
                }
            );

            constructorLocations.emplace(
                constructor.get(),
                location
            );
        }
    }
}

void TypeChecker::collectEnums(
    const Program& program,
    const std::string& moduleName
) {
    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        const auto* enumDeclaration =
            dynamic_cast<const EnumDeclaration*>(
                statement.get()
            );

        if (enumDeclaration == nullptr) {
            continue;
        }

        if (
            classes.find(
                enumDeclaration->name
            ) != classes.end()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class and enum cannot have the same name: " +
                enumDeclaration->name
            )
        );
        }

        const DeclarationLocation location{
            program.packageName,
            moduleName
        };

        std::vector<EnumInfo>& entries =
            enums[enumDeclaration->name];

        for (
            const EnumInfo& existing :
            entries
        ) {
            if (
                existing.location.packageName ==
                location.packageName
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate enum declaration: " +
                    enumDeclaration->name
            )
        );
            }
        }

        entries.push_back(
            EnumInfo{
                enumDeclaration,
                nullptr,
                enumDeclaration->visibility,
                location
            }
        );

        enumLocations.emplace(
            enumDeclaration,
            location
        );
    }
}

void TypeChecker::collectFunctions(
    const Program& program,
    const std::string& moduleName
) {
    const DeclarationLocation location{
        program.packageName,
        moduleName
    };

    auto registerFunction =
        [&](const FunctionDeclaration* function) {

        if (function == nullptr) {
            return;
        }

        std::vector<FunctionInfo>& overloads =
            functions[function->name];

        for (
            const FunctionInfo& existing :
            overloads
        ) {
            if (
                existing.location.moduleName !=
                location.moduleName
            ) {
                continue;
            }

            if (
                !sameSignature(
                    *existing.declaration,
                    *function
                )
            ) {
                continue;
            }

            std::vector<Type> types;

            types.reserve(
                function->parameters.size()
            );

            for (
                const FunctionParameter& parameter :
                function->parameters
            ) {
                types.push_back(
                    parameter.type
                );
            }

            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Duplicate function signature: " +
                    signatureName(
                        function->name,
                        types
                    )
                )
            );
        }

        overloads.push_back(
            FunctionInfo{
                function,
                location
            }
        );

        functionLocations.emplace(
            function,
            location
        );
    };

    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        if (
            const auto* function =
                dynamic_cast<const FunctionDeclaration*>(
                    statement.get()
                )
        ) {
            registerFunction(function);
            continue;
        }

        if (
            const auto* library =
                dynamic_cast<const ExternLibraryDeclaration*>(
                    statement.get()
                )
        ) {
            for (
                const std::unique_ptr<FunctionDeclaration>& function :
                library->functions
            ) {
                registerFunction(
                    function.get()
                );
            }
        }
    }
}

void TypeChecker::collectGlobalVariables(
    const Program& program,
    const std::string& moduleName
) {
    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        const auto* variable =
            dynamic_cast<const VariableDeclaration*>(
                statement.get()
            );

        if (variable == nullptr) {
            continue;
        }

        const DeclarationLocation location{
            program.packageName,
            moduleName
        };

        std::vector<GlobalVariableInfo>& variables =
            globalVariables[variable->name];

        for (
            const GlobalVariableInfo& existing :
            variables
        ) {
            if (
                existing.location.packageName ==
                location.packageName
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Duplicate global variable declaration: " +
                        variable->name
                    )
                );
            }
        }

        variables.push_back(
            GlobalVariableInfo{
                variable,
                variable->type,
                variable->visibility,
                location
            }
        );

        variableLocations.emplace(
            variable,
            location
        );
    }
}

bool TypeChecker::sameSignature(
    const FunctionDeclaration& left,
    const FunctionDeclaration& right
) {
    if (
        left.parameters.size() !=
        right.parameters.size()
    ) {
        return false;
    }

    for (
        std::size_t i = 0;
        i < left.parameters.size();
        ++i
    ) {
        if (
            !sameType(
                left.parameters[i].type,
                right.parameters[i].type
            )
        ) {
            return false;
        }
    }

    return true;
}

bool TypeChecker::sameConstructorSignature(
    const ConstructorDeclaration& left,
    const ConstructorDeclaration& right
) {
    if (
        left.parameters.size() !=
        right.parameters.size()
    ) {
        return false;
    }

    for (
        std::size_t i = 0;
        i < left.parameters.size();
        ++i
    ) {
        if (
            !sameType(
                left.parameters[i].type,
                right.parameters[i].type
            )
        ) {
            return false;
        }
    }

    return true;
}

std::string TypeChecker::moduleNameFromPath(
    const std::string& modulePath
) {
    const std::filesystem::path path =
        KirPath::fromUtf8(modulePath);

    const std::string filename =
        KirPath::toUtf8(path.stem());

    if (filename.empty()) {
        return "";
    }

    std::ostringstream output;

    bool first = true;

    for (const auto& component : path.parent_path()) {
        const std::string value =
            KirPath::toUtf8(component);

        if (
            value.empty() ||
            value == "."
        ) {
            continue;
        }

        if (!first) {
            output << '/';
        }

        output << value;
        first = false;
    }

    if (!first) {
        output << '/';
    }

    output << filename;

    return output.str();
}

std::string TypeChecker::resolveImportedModuleName(
    const ImportDeclaration& import
) const {

    if (moduleGraph != nullptr) {

        for (
            const auto& [modulePath, module] :
            *moduleGraph
        ) {
            if (module == nullptr) {
                continue;
            }
        }
    }

    if (binaryModuleGraph != nullptr) {

        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
        }
    }

    if (moduleGraph == nullptr) {
        return "";
    }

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

        std::string expected =
            import.path;

        if (
            expected.size() < 4 ||
            expected.substr(
                expected.size() - 4
            ) != ".kir"
        ) {
            expected += ".kir";
        }

        if (
            normalized == expected
        ) {
            return moduleNameFromProgram(
                *module,
                modulePath
            );
        }

        const std::string suffix =
            "/" + expected;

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
                return moduleNameFromProgram(
                    *module,
                    modulePath
                );
            }
        }
    }

    if (binaryModuleGraph != nullptr) {

        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            const std::string normalized =
                KirPath::toGenericUtf8(
                    KirPath::fromUtf8(modulePath)
                );

            std::string expected =
                import.path;

            if (
                expected.size() < 5 ||
                expected.substr(
                    expected.size() - 5
                ) != ".bkir"
            ) {
                expected += ".bkir";
            }

            if (
                normalized == expected
            ) {
                return module.moduleName;
            }

            const std::string suffix =
                "/" + expected;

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

std::string TypeChecker::moduleNameFromProgram(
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
        const std::string& package =
            program.packageName;

        std::size_t start = 0;
        bool first = true;

        while (start < package.size()) {
            const std::size_t separator =
                package.find('.', start);

            const std::size_t length =
                separator == std::string::npos
                    ? package.size() - start
                    : separator - start;

            if (!first) {
                output << '/';
            }

            output << package.substr(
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

void TypeChecker::checkTopLevelStatement(
    const Statement& statement
) {
    checkStatement(statement);
}

void TypeChecker::checkStatement(
    const Statement& statement
) {
    if (
        const auto* value =
            dynamic_cast<const CustomPrimitiveDeclaration*>(
                &statement
            )
    ) {
        checkCustomPrimitive(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const ClassDeclaration*>(
                &statement
            )
    ) {
        checkClass(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const EnumDeclaration*>(
                &statement
            )
    ) {
        checkEnum(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const ExternLibraryDeclaration*>(
                &statement
            )
    ) {
        checkExternLibrary(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const VariableDeclaration*>(
                &statement
            )
    ) {
        checkVariableDeclaration(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const Assignment*>(
                &statement
            )
    ) {
        checkAssignment(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const IfStatement*>(
                &statement
            )
    ) {
        checkIf(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const WhileStatement*>(
                &statement
            )
    ) {
        checkWhile(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const ForStatement*>(
                &statement
            )
    ) {
        checkFor(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const BreakStatement*>(
                &statement
            )
    ) {
        checkBreak(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const ContinueStatement*>(
                &statement
            )
    ) {
        checkContinue(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const ReturnStatement*>(
                &statement
            )
    ) {
        checkReturn(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const ThrowStatement*>(
                &statement
            )
    ) {
        checkThrow(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const TryStatement*>(
                &statement
            )
    ) {
        checkTry(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const FunctionDeclaration*>(
                &statement
            )
    ) {
        checkFunction(*value);
        return;
    }

    if (
        const auto* value =
            dynamic_cast<const ExpressionStatement*>(
                &statement
            )
    ) {
        checkExpressionStatement(*value);
        return;
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown statement node"
            )
        );
}

TypeChecker::ExpressionInfo
TypeChecker::checkExpression(
    const Expression& expression
) {
    return checkExpression(
        expression,
        nullptr
    );
}

TypeChecker::ExpressionInfo
TypeChecker::checkExpression(
    const Expression& expression,
    const Type* expectedType
) {
    if (
        const auto* value =
            dynamic_cast<const IntegerLiteral*>(
                &expression
            )
    ) {
        return checkIntegerLiteral(
            *value,
            expectedType
            );
    }

    if (
        const auto* value =
            dynamic_cast<const FloatLiteral*>(
                &expression
            )
    ) {
        return checkFloatLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const StringLiteral*>(
                &expression
            )
    ) {
        return checkStringLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const InterpolatedString*>(
                &expression
            )
    ) {
        return checkInterpolatedString(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const CharLiteral*>(
                &expression
            )
    ) {
        return checkCharLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const BoolLiteral*>(
                &expression
            )
    ) {
        return checkBoolLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const NullLiteral*>(
                &expression
            )
    ) {
        return checkNullLiteral(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const Identifier*>(
                &expression
            )
    ) {
        return checkIdentifier(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const MemberAccessExpression*>(
                &expression
            )
    ) {
        return checkMemberAccessExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const IndexExpression*>(
                &expression
            )
    ) {
        return checkIndexExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const ThisExpression*>(
                &expression
            )
    ) {
        return checkThisExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const NewExpression*>(
                &expression
            )
    ) {
        return checkNewExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const NewArrayExpression*>(
                &expression
            )
    ) {
        return checkNewArrayExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const ArrayLiteralExpression*>(
                &expression
            )
    ) {
        return checkArrayLiteralExpression(
            *value,
            expectedType
        );
    }

    if (
        const auto* value =
            dynamic_cast<const BinaryExpression*>(
                &expression
            )
    ) {
        return checkBinaryExpression(
            *value,
            expectedType
            );
    }

    if (
        const auto* value =
            dynamic_cast<const ComparisonExpression*>(
                &expression
            )
    ) {
        return checkComparisonExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const LogicalExpression*>(
                &expression
            )
    ) {
        return checkLogicalExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const UnaryExpression*>(
                &expression
            )
    ) {
        return checkUnaryExpression(
            *value,
            expectedType
        );
    }

    if (
        const auto* value =
            dynamic_cast<const AwaitExpression*>(
                &expression
            )
    ) {
        return checkAwaitExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const IsExpression*>(
                &expression
            )
    ) {
        return checkIsExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const RangeExpression*>(
                &expression
            )
    ) {
        return checkRangeExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<const CallExpression*>(
                &expression
            )
    ) {
        return checkCallExpression(*value);
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown expression node"
            )
        );
}

void TypeChecker::checkExpressionStatement(
    const ExpressionStatement& statement
) {
    if (statement.expression == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Expression statement requires an expression"
            )
        );
    }

    const auto* call =
        dynamic_cast<const CallExpression*>(
            statement.expression.get()
        );

    if (call == nullptr) {
        checkExpression(
            *statement.expression
        );

        return;
    }

    std::vector<ExpressionInfo> arguments;

    arguments.reserve(
        call->arguments.size()
    );

    for (
        const std::unique_ptr<Expression>& argument :
        call->arguments
    ) {
        arguments.push_back(
            checkExpression(
                *argument
            )
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                call->callee.get()
            )
    ) {
        if (binaryModuleGraph != nullptr) {
            for (
                const auto& [modulePath, binaryModule] :
                *binaryModuleGraph
            ) {
                (void)modulePath;

                if (!currentImports.contains(binaryModule.moduleName)) {
                    continue;
                }

                bool hasMatchingFunction = false;

                for (const ::FunctionInfo& function : binaryModule.functions) {
                    if (
                        !canAccessBinaryFunction(
                            function,
                            binaryModule
                        )
                    ) {
                        continue;
                    }
                    if (function.name != identifier->name ||
                        function.parameterTypes.size() != arguments.size()) {
                        continue;
                    }

                    bool matches = true;
                    for (std::size_t i = 0; i < arguments.size(); ++i) {
                        if (!isAssignable(function.parameterTypes[i], arguments[i])) {
                            matches = false;
                            break;
                        }
                    }

                    if (matches) {
                        hasMatchingFunction = true;
                        break;
                    }
                }

                if (hasMatchingFunction) {
                    if (!call->typeArguments.empty()) {
                        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Generic calls to binary modules are not supported"
            )
        );
                    }

                    resolveBinaryFunction(
                        identifier->name,
                        arguments,
                        binaryModule.moduleName
                    );
                    return;
                }
            }
        }

        resolveFunction(
            identifier->name,
            arguments,
            call->typeArguments
        );

        return;
    }

    if (
        const auto* memberAccess =
            dynamic_cast<const MemberAccessExpression*>(
                call->callee.get()
            )
    ) {
        if (memberAccess->object == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Method call requires an object"
            )
        );
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    memberAccess->object.get()
                )
        ) {
            bool isLocalVariable = false;

            for (
                auto scope = scopes.rbegin();
                scope != scopes.rend();
                ++scope
            ) {
                if (
                    scope->find(identifier->name) !=
                    scope->end()
                ) {
                    isLocalVariable = true;
                    break;
                }
            }

            const auto module =
                currentImportAliases.find(
                    identifier->name
                );

            if (
                !isLocalVariable &&
                module != currentImportAliases.end()
            ) {
                bool isBinaryModule = false;

                if (binaryModuleGraph != nullptr) {
                    for (
                        const auto& [modulePath, binaryModule] :
                        *binaryModuleGraph
                    ) {
                        (void)modulePath;

                        if (
                            binaryModule.moduleName ==
                            module->second
                        ) {
                            isBinaryModule = true;
                            break;
                        }
                    }
                }

                if (isBinaryModule) {
                    resolveBinaryFunction(
                        memberAccess->member,
                        arguments,
                        module->second
                    );
                }
                else {
                    resolveFunction(
                        memberAccess->member,
                        arguments,
                        call->typeArguments,
                        module->second
                    );
                }

                return;
            }
        }

        const ExpressionInfo object =
            checkExpression(
                *memberAccess->object
            );

        if (object.isNullLiteral) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot call method '" +
                memberAccess->member +
                "' on null"
            )
        );
        }

        if (
            object.type.valueType !=
            ValueType::Object ||
            object.type.isArray
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Method call requires an object, got " +
                typeName(object.type)
            )
        );
        }

        if (object.type.nullable) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot call method '" +
                memberAccess->member +
                "' on nullable object type " +
                typeName(object.type)
            )
        );
        }

        if (
            enums.find(
                object.type.className
            ) != enums.end()
        ) {
            const EnumInfo& enumInfo =
                lookupEnumInfo(
                    object.type.className
                );

            if (enumInfo.declaration != nullptr) {
                resolveEnumMethod(
                    *enumInfo.declaration,
                    memberAccess->member,
                    arguments
                );
            }
            else if (
                enumInfo.binaryDeclaration != nullptr
            ) {
                resolveBinaryEnumMethod(
                    *enumInfo.binaryDeclaration,
                    memberAccess->member,
                    arguments
                );
            }
            else {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Invalid enum declaration: " +
                        object.type.className
                );
            }

            return;
        }

        if (binaryModuleGraph != nullptr) {
            for (
                const auto& [modulePath, binaryModule] :
                *binaryModuleGraph
            ) {
                (void)modulePath;

                bool binaryClassFound = false;

                for (
                    const ::ClassInfo& classInfo :
                    binaryModule.classes
                ) {
                    if (
                        classInfo.name ==
                        object.type.className
                    ) {
                        binaryClassFound = true;
                        break;
                    }
                }

                if (!binaryClassFound) {
                    continue;
                }

                const ::FunctionInfo* selected =
                    nullptr;

                for (
                    const ::FunctionInfo& function :
                    binaryModule.functions
                ) {
                    if (
                        !canAccessBinaryFunction(
                            function,
                            binaryModule
                        )
                    ) {
                        continue;
                    }

                    if (
                        function.ownerClass !=
                        object.type.className
                    ) {
                        continue;
                    }

                    if (
                        function.name !=
                        memberAccess->member
                    ) {
                        continue;
                    }

                    if (
                        function.parameterTypes.size() !=
                        arguments.size() + 1
                    ) {
                        continue;
                    }

                    bool matches = true;

                    for (
                        std::size_t i = 0;
                        i < arguments.size();
                        ++i
                    ) {
                        if (
                            !isAssignable(
                                function.parameterTypes[i + 1],
                                arguments[i]
                            )
                        ) {
                            matches = false;
                            break;
                        }
                    }

                    if (!matches) {
                        continue;
                    }

                    if (selected != nullptr) {
                        throw CompilerError(
                            DiagnosticKind::TypeMismatch,
                            0,
                            0,
                            std::string("Type error: ") + (
                                "Ambiguous method '" +
                                object.type.className +
                                "." +
                                memberAccess->member +
                                "'"
                            )
                        );
                    }

                    selected = &function;
                }

                if (selected == nullptr) {
                    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No matching method '" +
                        object.type.className +
                        "." +
                        memberAccess->member +
                        "'"
            )
        );
                }

                return;
            }
        }

        const ClassDeclaration& classDeclaration =
            lookupClass(
                object.type.className
            );

        resolveMethod(
            classDeclaration,
            object.type,
            memberAccess->member,
            arguments,
            call->typeArguments
        );

        return;
    }

    if (
        const auto* classMethod =
            dynamic_cast<const ClassMethodExpression*>(
                call->callee.get()
            )
    ) {
        const FunctionDeclaration& method =
            resolveClassMethod(
                *classMethod,
                arguments,
                call->typeArguments
            );

        (void)method;

        return;
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Only named functions and methods can be called"
            )
        );
}

void TypeChecker::checkVariableDeclaration(
    const VariableDeclaration& statement
) {
    if (statement.initializer == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Variable '" +
                statement.name +
                "' requires an initializer"
            )
        );
    }

    Type variableType;
    ExpressionInfo value;

    if (statement.hasExplicitType) {
        variableType =
            statement.type;

        value =
            checkExpression(
                *statement.initializer,
                &variableType
            );

        Type currentType =
            variableType;

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Invalid array type for variable '" +
                        statement.name +
                        "'"
                    )
                );
            }

            currentType =
                *currentType.elementType;
        }

        currentType =
            resolveType(currentType);

        if (
            currentType.valueType ==
                ValueType::Object &&
            !currentType.isGenericParameter
        ) {
            if (
                classes.find(
                    currentType.className
                ) != classes.end()
            ) {
                lookupClass(
                    currentType.className
                );
            }
            else if (
                customPrimitives.find(
                    currentType.className
                ) != customPrimitives.end()
            ) {
                if (
                    lookupCustomPrimitive(
                        currentType.className
                    ) == nullptr
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: No accessible custom primitive: " +
                            currentType.className
                    );
                }
            }
            else {
                bool binaryClassFound = false;
                bool binaryEnumFound = false;

                if (binaryModuleGraph != nullptr) {
                    for (
                        const auto& [modulePath, binaryModule] :
                        *binaryModuleGraph
                    ) {
                        (void)modulePath;

                        for (
                            const ::ClassInfo& classInfo :
                            binaryModule.classes
                        ) {
                            if (
                                classInfo.name ==
                                currentType.className
                            ) {
                                binaryClassFound = true;
                                break;
                            }
                        }

                        if (binaryClassFound) {
                            break;
                        }

                        for (
                            const ::EnumInfo& enumInfo :
                            binaryModule.enums
                        ) {
                            if (
                                enumInfo.name !=
                                currentType.className
                            ) {
                                continue;
                            }

                            std::string packageName =
                                KirPath::toGenericUtf8(
                                    KirPath::fromUtf8(
                                        binaryModule.moduleName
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

                            if (
                                canAccessEnum(
                                    enumInfo.visibility,
                                    packageName,
                                    binaryModule.moduleName,
                                    nullptr
                                )
                            ) {
                                binaryEnumFound = true;
                                break;
                            }
                        }

                        if (binaryEnumFound) {
                            break;
                        }
                    }
                }

                if (
                    !binaryClassFound &&
                    !binaryEnumFound
                ) {
                    lookupEnumInfo(
                        currentType.className
                    );
                }
            }
        }

        if (
            !isAssignable(
                variableType,
                value
            )
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Cannot initialize variable '" +
                    statement.name +
                    "' of type " +
                    typeName(variableType) +
                    " with " +
                    (
                        value.isNullLiteral
                            ? std::string("null")
                            : typeName(value.type)
                    )
                )
            );
        }
    }
    else {
        value =
            checkExpression(
                *statement.initializer
            );

        if (value.isNullLiteral) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Cannot infer a type for variable '" +
                    statement.name +
                    "' from null"
                )
            );
        }

        variableType =
            value.type;
    }

    declareVariable(
        statement.name,
        variableType,
        statement.isMutable
    );
}

void TypeChecker::checkAssignment(
    const Assignment& statement
) {
    if (statement.target == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Assignment requires a target"
            )
        );
    }

    if (statement.value == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Assignment requires a value"
            )
        );
    }

    Type targetType;
    std::string targetName;

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                statement.target.get()
            )
    ) {
        bool foundVariable = false;

        for (
            auto it = scopes.rbegin();
            it != scopes.rend();
            ++it
        ) {
            const auto variable =
                it->find(
                    identifier->name
                );

            if (
                variable != it->end()
            ) {
                if (!variable->second.isMutable) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") +
                            "Cannot reassign immutable variable '" +
                            identifier->name +
                            "'"
                    );
                }

                targetType =
                    variable->second.type;

                foundVariable = true;
                break;
            }
        }

        if (!foundVariable) {
            if (currentClass != nullptr) {
                const VariableDeclaration* classField =
                    nullptr;

                for (
                    const std::unique_ptr<VariableDeclaration>& field :
                    currentClass->fields
                ) {
                    if (
                        field != nullptr &&
                        field->name ==
                            identifier->name
                    ) {
                        classField =
                            field.get();
                        break;
                    }
                }

                if (classField != nullptr) {
                    Type classType;

                    classType.valueType =
                        ValueType::Object;

                    classType.nullable =
                        false;

                    classType.isArray =
                        false;

                    classType.className =
                        currentClass->name;

                    for (
                        const GenericParameter& parameter :
                        currentClass->genericParameters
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

                        classType.genericArguments.push_back(
                            genericType
                        );
                    }

                    targetType =
                        substituteClassGenericType(
                            classField->type,
                            *currentClass,
                            classType
                        );
                }
                else {
                    targetType =
                        lookupVariable(
                            identifier->name
                        );
                }
            }
            else {
                targetType =
                    lookupVariable(
                        identifier->name
                    );
            }
        }

        targetName =
            identifier->name;
    }
    else if (
        const auto* memberAccess =
            dynamic_cast<const MemberAccessExpression*>(
                statement.target.get()
            )
    ) {
        if (memberAccess->object == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Member assignment requires an object"
            )
        );
        }

        const ExpressionInfo object =
            checkExpression(
                *memberAccess->object
            );

        if (object.isNullLiteral) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot assign to member '" +
                memberAccess->member +
                "' on null"
            )
        );
        }

        if (
            object.type.valueType !=
            ValueType::Object ||
            object.type.isArray
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Member assignment requires an object, got " +
                typeName(object.type)
            )
        );
        }

        if (object.type.nullable) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot assign to member '" +
                memberAccess->member +
                "' on nullable object type " +
                typeName(object.type)
            )
        );
        }

        if (
            enums.find(
                object.type.className
            ) != enums.end()
        ) {
            const EnumInfo& enumInfo =
                lookupEnumInfo(
                    object.type.className
                );

            if (enumInfo.declaration != nullptr) {
                const VariableDeclaration& field =
                    lookupEnumField(
                        *enumInfo.declaration,
                        memberAccess->member
                    );

                targetType =
                    field.type;
            }
            else if (
                enumInfo.binaryDeclaration != nullptr
            ) {
                const ::EnumInfo& binaryEnum =
                    *enumInfo.binaryDeclaration;

                const auto fieldIt =
                    binaryEnum.fieldIndices.find(
                        memberAccess->member
                    );

                if (
                    fieldIt == binaryEnum.fieldIndices.end() ||
                    fieldIt->second >= binaryEnum.fields.size()
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Unknown enum field '" +
                            object.type.className +
                            "." +
                            memberAccess->member +
                            "'"
                        )
                    );
                }

                targetType =
                    binaryEnum.fields[fieldIt->second].type;
            }
            else {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Invalid enum metadata: " +
                        object.type.className
                );
            }

            targetName =
                typeName(object.type) +
                "." +
                memberAccess->member;
        }
        else {
            const ClassDeclaration& classDeclaration =
                lookupClass(
                    object.type.className
                );

            const VariableDeclaration& field =
                lookupField(
                    classDeclaration,
                    memberAccess->member
                );

            targetType =
                substituteClassGenericType(
                    field.type,
                    classDeclaration,
                    object.type
                );

            targetName =
                typeName(object.type) +
                "." +
                memberAccess->member;
        }
    }
    else if (
        const auto* index =
            dynamic_cast<const IndexExpression*>(
                statement.target.get()
            )
    ) {
        const ExpressionInfo target =
            checkIndexExpression(
                *index
            );

        targetType =
            target.type;

        targetName =
            "array element";
    }
    else {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Assignment target must be a variable, object field, or array element"
            )
        );
    }

    const ExpressionInfo value =
        checkExpression(
            *statement.value,
            &targetType
        );

    if (!statement.compound) {
        if (
            !isAssignable(
                targetType,
                value
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot assign " +
                (
                    value.isNullLiteral
                        ? std::string("null")
                        : typeName(value.type)
                ) +
                " to '" +
                targetName +
                "' of type " +
                typeName(targetType)
            )
        );
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    statement.target.get()
                )
        ) {
            invalidateSmartCast(
                identifier->name
            );
        }

        return;
    }

    if (targetType.isArray) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Compound assignment is not supported for array elements"
            )
        );
    }

    if (value.isNullLiteral) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "null cannot be used in compound assignment"
            )
        );
    }

    if (
        targetType.nullable ||
        value.type.nullable
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Compound assignment requires non-nullable operands"
            )
        );
    }

    if (
        targetType.valueType !=
        value.type.valueType
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Compound assignment requires matching types, got " +
            typeName(targetType) +
            " and " +
            typeName(value.type)
            )
        );
    }

    if (
        !isNumericValueType(
            targetType.valueType
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Compound assignment requires numeric operands"
            )
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                statement.target.get()
            )
    ) {
        invalidateSmartCast(
            identifier->name
        );
    }
}

void TypeChecker::checkIf(
    const IfStatement& statement
) {
    if (statement.condition == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "If statement requires a condition"
            )
        );
    }

    const ExpressionInfo condition =
        checkExpression(
            *statement.condition
        );

    if (
        condition.isNullLiteral ||
        condition.type.valueType != ValueType::Bool ||
        condition.type.nullable ||
        condition.type.isArray
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "If condition must have type bool"
            )
        );
    }

    const ConditionFacts facts =
        collectConditionFacts(
            *statement.condition
        );

    pushScope();
    smartCastScopes.emplace_back();

    applySmartCastFacts(
        facts.whenTrue
    );

    for (
        const std::unique_ptr<Statement>& bodyStatement :
        statement.thenBranch
    ) {
        checkStatement(
            *bodyStatement
        );
    }

    smartCastScopes.pop_back();
    popScope();

    const bool hasAlternative =
        !statement.elseIfBranches.empty() ||
        !statement.elseBranch.empty();

    if (!hasAlternative) {
        return;
    }

    pushScope();
    smartCastScopes.emplace_back();

    SmartCastTable falsePathFacts =
        facts.whenFalse;

    for (
        const std::unique_ptr<IfStatement>& elseIf :
        statement.elseIfBranches
    ) {
        if (elseIf == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid else-if branch"
            )
        );
        }

        ConditionFacts elseIfFacts;

        if (elseIf->condition != nullptr) {
            elseIfFacts =
                collectConditionFacts(
                    *elseIf->condition
                );
        }

        smartCastScopes.back().clear();

        applySmartCastFacts(
            falsePathFacts
        );

        checkIf(
            *elseIf
        );

        falsePathFacts =
            mergeSmartCastFacts(
                falsePathFacts,
                elseIfFacts.whenFalse
            );
    }

    smartCastScopes.back().clear();

    applySmartCastFacts(
        falsePathFacts
    );

    for (
        const std::unique_ptr<Statement>& bodyStatement :
        statement.elseBranch
    ) {
        checkStatement(
            *bodyStatement
        );
    }

    smartCastScopes.pop_back();
    popScope();
}

void TypeChecker::checkWhile(
    const WhileStatement& statement
) {
    if (statement.condition == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "While statement requires a condition"
            )
        );
    }

    const ExpressionInfo condition =
        checkExpression(
            *statement.condition
        );

    if (
        condition.isNullLiteral ||
        condition.type.valueType != ValueType::Bool ||
        condition.type.nullable ||
        condition.type.isArray
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "While condition must have type bool"
            )
        );
    }

    const ConditionFacts facts =
        collectConditionFacts(
            *statement.condition
        );

    pushScope();
    smartCastScopes.emplace_back();

    applySmartCastFacts(
        facts.whenTrue
    );

    for (
        const std::unique_ptr<Statement>& bodyStatement :
        statement.body
    ) {
        checkStatement(
            *bodyStatement
        );
    }

    smartCastScopes.pop_back();
    popScope();
}

void TypeChecker::checkFor(
    const ForStatement& statement
) {
    if (statement.range == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "For statement requires a range"
            )
        );
    }

    const ExpressionInfo range =
        checkExpression(
            *statement.range
        );

    if (
        range.isNullLiteral ||
        range.type.nullable ||
        range.type.isArray ||
        !isIntegerValueType(
            range.type.valueType
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "For range must have a non-nullable integer type"
            )
        );
    }

    pushScope();

    declareVariable(
        statement.variable,
        range.type
    );

    for (
        const std::unique_ptr<Statement>& bodyStatement :
        statement.body
    ) {
        checkStatement(
            *bodyStatement
        );
    }

    popScope();
}

void TypeChecker::checkBreak(
    const BreakStatement&
) {
}

void TypeChecker::checkContinue(
    const ContinueStatement&
) {
}

void TypeChecker::checkReturn(
    const ReturnStatement& statement
) {
    if (currentConstructor != nullptr) {
        if (statement.value != nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Constructor cannot return a value"
            )
        );
        }

        return;
    }

    if (currentFunction == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Return statement outside of function"
            )
        );
    }

    if (!currentFunction->hasReturnType) {
        if (statement.value != nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function '" +
                currentFunction->name +
                "' cannot return a value"
            )
        );
        }

        return;
    }

    if (statement.value == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function '" +
            currentFunction->name +
            "' must return a value"
            )
        );
    }

    Type returnType =
        resolveType(
            currentFunction->returnType
        );

    const ExpressionInfo value =
        checkExpression(
            *statement.value,
            &returnType
        );

    if (
        !sameType(
            value.type,
            returnType
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function '" +
            currentFunction->name +
            "' cannot return " +
            (
                value.isNullLiteral
                    ? std::string("null")
                    : typeName(value.type)
            ) +
            "; expected " +
            typeName(returnType)
            )
        );
    }
}

void TypeChecker::checkThrow(
    const ThrowStatement& statement
) {
    if (statement.value == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Throw statement requires an exception object"
            )
        );
    }

    Type exceptionType;
    exceptionType.valueType = ValueType::Object;
    exceptionType.className = "Exception";

    if (
        !hasAccessibleClass("Exception")
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Exception must be declared as a class"
            )
        );
    }

    const ExpressionInfo value =
        checkExpression(*statement.value);

    const Type thrownType =
        resolveType(value.type);

    if (
        value.isNullLiteral ||
        thrownType.valueType != ValueType::Object ||
        thrownType.isArray ||
        thrownType.isGenericParameter ||
        thrownType.nullable
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Throw expression must be a non-null exception object"
            )
        );
    }

    validateType(thrownType);

    if (
        !hasAccessibleClass(
            thrownType.className
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Throw expression must be an instance of Exception or its subclass"
            )
        );
    }

    if (
        !isAssignable(
            exceptionType,
            value
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot throw object of type '" +
                typeName(thrownType) +
                "'; expected Exception or its subclass"
            )
        );
    }
}

void TypeChecker::checkTry(
    const TryStatement& statement
) {
    if (
        statement.catches.empty() &&
        !statement.hasFinally
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Try statement requires catch or finally"
            )
        );
    }

    auto checkBody =
        [this](
            const std::vector<
                std::unique_ptr<Statement>
            >& body
        ) {
            pushScope();

            for (
                const std::unique_ptr<Statement>& bodyStatement :
                body
            ) {
                if (bodyStatement == nullptr) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Invalid statement in exception handling block"
                        )
                    );
                }

                checkStatement(*bodyStatement);
            }

            popScope();
        };

    Type exceptionType;
    exceptionType.valueType = ValueType::Object;
    exceptionType.className = "Exception";

    if (!statement.catches.empty()) {
        if (
            !hasAccessibleClass("Exception")
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Exception must be declared as a class"
                )
            );
        }
    }

    checkBody(statement.tryBody);

    std::vector<Type> previousCatchTypes;
    bool hasCatchAll = false;

    for (
        const CatchClause& clause :
        statement.catches
    ) {
        if (hasCatchAll) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Catch clause after an untyped catch is unreachable"
                )
            );
        }

        Type catchType = exceptionType;

        if (clause.hasType) {
            catchType =
                resolveType(clause.type);

            if (
                catchType.valueType != ValueType::Object ||
                catchType.isArray ||
                catchType.isGenericParameter ||
                catchType.nullable
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Catch type must be a non-null exception class"
                    )
                );
            }

            validateType(catchType);

            if (
                !hasAccessibleClass(
                    catchType.className
                )
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Catch type must be a class extending Exception"
                    )
                );
            }

            const ExpressionInfo caughtValue{
                catchType,
                false,
                std::nullopt
            };

            if (
                !isAssignable(
                    exceptionType,
                    caughtValue
                )
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Catch type '" +
                        typeName(catchType) +
                        "' must extend Exception"
                    )
                );
            }

            for (
                const Type& previousType :
                previousCatchTypes
            ) {
                const ExpressionInfo previousValue{
                    catchType,
                    false,
                    std::nullopt
                };

                if (
                    isAssignable(
                        previousType,
                        previousValue
                    )
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Unreachable catch clause for type '" +
                            typeName(catchType) +
                            "'"
                        )
                    );
                }
            }

            previousCatchTypes.push_back(
                catchType
            );
        }
        else {
            for (
                const Type& previousType :
                previousCatchTypes
            ) {
                if (
                    previousType.className ==
                    "Exception"
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Untyped catch clause is unreachable"
                        )
                    );
                }
            }

            hasCatchAll = true;
        }

        pushScope();

        declareVariable(
            clause.variableName,
            catchType
        );

        for (
            const std::unique_ptr<Statement>& bodyStatement :
            clause.body
        ) {
            if (bodyStatement == nullptr) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Invalid statement in catch block"
                    )
                );
            }

            checkStatement(*bodyStatement);
        }

        popScope();
    }

    if (statement.hasFinally) {
        checkBody(statement.finallyBody);
    }
}

void TypeChecker::checkFunction(
    const FunctionDeclaration& statement
) {
    const FunctionDeclaration* previousFunction =
        currentFunction;

    const ConstructorDeclaration* previousConstructor =
        currentConstructor;

    const GenericParameterTable previousFunctionGenericParameters =
        currentFunctionGenericParameters;

    currentFunction =
        &statement;

    currentConstructor =
        nullptr;

    enterFunctionGenericParameters(
        statement
    );

    for (
        const FunctionParameter& parameter :
        statement.parameters
    ) {
        Type parameterType =
            resolveType(
                parameter.type
            );

        validateType(
            parameterType
        );
    }

    if (
        statement.hasReturnType
    ) {
        Type returnType =
            resolveType(
                statement.returnType
            );

        validateType(
            returnType
        );
    }

    if (statement.isExtern) {
        if (!statement.body.empty()) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Extern function cannot have a body: " +
                statement.name
            )
        );
        }
    }
    else {
        pushScope();

        for (
            const FunctionParameter& parameter :
            statement.parameters
        ) {
            declareVariable(
                parameter.name,
                resolveType(
                    parameter.type
                )
            );
        }

        for (
            const std::unique_ptr<Statement>& bodyStatement :
            statement.body
        ) {
            checkStatement(
                *bodyStatement
            );
        }

        popScope();
    }

    currentFunction =
        previousFunction;

    currentConstructor =
        previousConstructor;

    currentFunctionGenericParameters =
        previousFunctionGenericParameters;
}

void TypeChecker::checkExternLibrary(
    const ExternLibraryDeclaration& statement
) {
    if (statement.path.empty()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Extern library path cannot be empty"
            )
        );
    }

    for (
        const std::unique_ptr<FunctionDeclaration>& function :
        statement.functions
    ) {
        if (function == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Extern library contains an invalid function"
            )
        );
        }

        if (!function->isExtern) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function inside extern library must be extern"
            )
        );
        }

        if (
            function->externLibraryPath !=
            statement.path
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Extern function library path does not match "
                "extern library declaration"
            )
        );
        }

        checkFunction(
            *function
        );
    }
}

void TypeChecker::checkConstructor(
    const ConstructorDeclaration& statement
) {
    if (currentClass == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Constructor is only allowed inside a class"
            )
        );
    }

    if (
        statement.name !=
        currentClass->name
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Constructor name must match class name"
            )
        );
    }

    const ConstructorDeclaration* previousConstructor =
        currentConstructor;

    const FunctionDeclaration* previousFunction =
        currentFunction;

    currentConstructor =
        &statement;

    currentFunction =
        nullptr;

    pushScope();

    for (
        const FunctionParameter& parameter :
        statement.parameters
    ) {
        Type currentType =
            resolveType(
                parameter.type
            );

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid array constructor parameter type"
            )
        );
            }

            currentType =
                *currentType.elementType;
        }

        if (
            currentType.valueType ==
                ValueType::Object &&
            !currentType.isGenericParameter
        ) {
            if (
                classes.find(
                    currentType.className
                ) != classes.end()
            ) {
                lookupClass(
                    currentType.className
                );
            }
            else {
                lookupEnum(
                    currentType.className
                );
            }
        }

        declareVariable(
            parameter.name,
            resolveType(
                parameter.type
            )
        );
    }

    for (
        const std::unique_ptr<Statement>& bodyStatement :
        statement.body
    ) {
        checkStatement(
            *bodyStatement
        );
    }

    popScope();

    currentConstructor =
        previousConstructor;

    currentFunction =
        previousFunction;
}

void TypeChecker::checkClass(
    const ClassDeclaration& statement
) {
    const ClassDeclaration* previousClass =
        currentClass;

    currentClass =
        &statement;

    enterClassGenericParameters(
        statement
    );

    if (
        statement.hasBaseClass
    ) {
        const ClassDeclaration& baseClass =
            lookupBaseClass(
                statement
            );

        if (
            &baseClass == &statement
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class cannot inherit from itself: " +
                statement.name
            )
        );
        }
    }

    for (
        const std::unique_ptr<VariableDeclaration>& field :
        statement.fields
    ) {
        validateType(
            field->type
        );

        if (
            field->initializer != nullptr
        ) {
            const ExpressionInfo value =
                checkExpression(
                    *field->initializer,
                    &field->type
                );

            if (
                !isAssignable(
                    field->type,
                    value
                )
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot assign expression of type '" +
                    typeName(value.type) +
                    "' to field '" +
                    field->name +
                    "' of type '" +
                    typeName(field->type) +
                    "'"
            )
        );
            }
        }
    }

    for (
        const std::unique_ptr<ConstructorDeclaration>& constructor :
        statement.constructors
    ) {
        for (
            const FunctionParameter& parameter :
            constructor->parameters
        ) {
            validateType(
                parameter.type
            );
        }

        const ConstructorDeclaration* previousConstructor =
            currentConstructor;

        currentConstructor =
            constructor.get();

        scopes.emplace_back();

        for (
            const FunctionParameter& parameter :
            constructor->parameters
        ) {
            declareVariable(
                parameter.name,
                resolveType(
                    parameter.type
                )
            );
        }

        for (
            const std::unique_ptr<Statement>& bodyStatement :
            constructor->body
        ) {
            checkStatement(
                *bodyStatement
            );
        }

        scopes.pop_back();

        currentConstructor =
            previousConstructor;
    }

    for (
        const std::unique_ptr<FunctionDeclaration>& method :
        statement.methods
    ) {
        enterFunctionGenericParameters(
            *method
        );

        for (
            const FunctionParameter& parameter :
            method->parameters
        ) {
            validateType(
                parameter.type
            );
        }

        if (
            method->hasReturnType
        ) {
            validateType(
                method->returnType
            );
        }

        const FunctionDeclaration* previousFunction =
            currentFunction;

        currentFunction =
            method.get();

        scopes.emplace_back();

        for (
            const FunctionParameter& parameter :
            method->parameters
        ) {
            declareVariable(
                parameter.name,
                resolveType(
                    parameter.type
                )
            );
        }

        for (
            const std::unique_ptr<Statement>& bodyStatement :
            method->body
        ) {
            checkStatement(
                *bodyStatement
            );
        }

        scopes.pop_back();

        currentFunction =
            previousFunction;

        clearGenericParameters();

        enterClassGenericParameters(
            statement
        );
    }

    clearGenericParameters();

    currentClass =
        previousClass;

    if (
        currentClass != nullptr
    ) {
        enterClassGenericParameters(
            *currentClass
        );
    }
}

void TypeChecker::checkCustomPrimitive(
    const CustomPrimitiveDeclaration& declaration
) {
    const CustomPrimitiveDeclaration* previous =
        currentCustomPrimitive;

    currentCustomPrimitive = &declaration;

    if (declaration.hasBaseType) {
        validateType(declaration.baseType);

        const Type baseType =
            resolveType(declaration.baseType);

        if (
            baseType.isArray ||
            baseType.nullable ||
            baseType.valueType == ValueType::Object ||
            baseType.isFunction ||
            baseType.isTask ||
            baseType.isVoid ||
            baseType.isGenericParameter
        ) {
            error(
                "Custom primitive '" +
                declaration.name +
                "' must have a non-null primitive base type"
            );
        }
    }

    if (
        classes.find(declaration.name) != classes.end() ||
        enums.find(declaration.name) != enums.end()
    ) {
        error(
            "Custom primitive name conflicts with another type: " +
            declaration.name
        );
    }

    scopes.emplace_back();

    for (
        const std::unique_ptr<Statement>& member :
        declaration.members
    ) {
        if (member == nullptr) {
            continue;
        }

        if (
            const auto* variable =
                dynamic_cast<const VariableDeclaration*>(
                    member.get()
                )
        ) {
            if (variable->hasExplicitType) {
                validateType(
                    variable->type
                );
            }

            if (variable->initializer != nullptr) {
                const ExpressionInfo value =
                    checkExpression(
                        *variable->initializer,
                        variable->hasExplicitType
                            ? &variable->type
                            : nullptr
                    );

                if (
                    variable->hasExplicitType &&
                    !isAssignable(
                        variable->type,
                        value
                    )
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Invalid initializer for custom primitive member '" +
                            variable->name + "'"
                    );
                }
            }

            continue;
        }

        if (
            const auto* function =
                dynamic_cast<const FunctionDeclaration*>(
                    member.get()
                )
        ) {
            enterFunctionGenericParameters(
                *function
            );

            for (
                const FunctionParameter& parameter :
                function->parameters
            ) {
                validateType(
                    parameter.type
                );
            }

            if (function->hasReturnType) {
                validateType(
                    function->returnType
                );
            }

            const FunctionDeclaration* previousFunction =
                currentFunction;

            currentFunction =
                function;

            scopes.emplace_back();

            for (
                const FunctionParameter& parameter :
                function->parameters
            ) {
                declareVariable(
                    parameter.name,
                    resolveType(parameter.type)
                );
            }

            for (
                const std::unique_ptr<Statement>& bodyStatement :
                function->body
            ) {
                checkStatement(
                    *bodyStatement
                );
            }

            scopes.pop_back();

            currentFunction =
                previousFunction;

            clearGenericParameters();

            continue;
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Unsupported custom primitive member"
        );
    }

    scopes.pop_back();

    currentCustomPrimitive =
        previous;
}

void TypeChecker::checkEnum(
    const EnumDeclaration& statement
) {
    const EnumDeclaration* previousEnum =
        currentEnum;

    const ClassDeclaration* previousClass =
        currentClass;

    currentEnum =
        &statement;

    currentClass = nullptr;

    std::unordered_map<
        std::string,
        const VariableDeclaration*
    > fields;

    for (
        const std::unique_ptr<VariableDeclaration>& field :
        statement.fields
    ) {
        if (field == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum '" +
                statement.name +
                "' contains an invalid field"
            )
        );
        }

        if (
            fields.find(field->name) !=
            fields.end()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate field '" +
                field->name +
                "' in enum '" +
                statement.name +
                "'"
            )
        );
        }

        if (!field->hasExplicitType) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum field '" +
                statement.name +
                "." +
                field->name +
                "' requires an explicit type"
            )
        );
        }

        if (field->initializer != nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum field '" +
                statement.name +
                "." +
                field->name +
                "' cannot have an initializer"
            )
        );
        }

        Type currentType =
            field->type;

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid array field type"
            )
        );
            }

            currentType =
                *currentType.elementType;
        }

        if (
            currentType.valueType ==
            ValueType::Object
        ) {
            if (
                classes.find(
                    currentType.className
                ) != classes.end()
            ) {
                lookupClass(
                    currentType.className
                );
            }
            else {
                lookupEnum(
                    currentType.className
                );
            }
        }

        fields.emplace(
            field->name,
            field.get()
        );
    }

    std::unordered_set<std::string> constantNames;

    for (
        const EnumConstant& constant :
        statement.constants
    ) {
        if (
            !constantNames.emplace(
                constant.name
            ).second
        ) {
            throw CompilerError(
                DiagnosticKind::DuplicateEnumValue,
                0,
                0,
                "Duplicate enum constant '" +
                    statement.name +
                    "." +
                    constant.name +
                    "'"
            );
        }
    }

    for (
        const EnumConstant& constant :
        statement.constants
    ) {
        checkEnumConstant(
            statement,
            constant
        );
    }

    if (
        statement.constructor != nullptr
    ) {
        if (
            statement.constructor->name !=
            statement.name
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum constructor must have the same name as enum '" +
                statement.name +
                "'"
            )
        );
        }

        if (
            statement.constructor->hasReturnType
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum constructor cannot have a return type"
            )
        );
        }

        checkFunction(
            *statement.constructor
        );
    }

    for (
        const std::unique_ptr<FunctionDeclaration>& method :
        statement.methods
    ) {
        if (method == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum '" +
                statement.name +
                "' contains an invalid method"
            )
        );
        }

        for (
            const std::unique_ptr<FunctionDeclaration>& existingMethod :
            statement.methods
        ) {
            if (
                method.get() ==
                existingMethod.get()
            ) {
                continue;
            }

            if (
                method->name !=
                existingMethod->name
            ) {
                continue;
            }

            if (
                method->parameters.size() !=
                existingMethod->parameters.size()
            ) {
                continue;
            }

            bool sameMethodSignature = true;

            for (
                std::size_t i = 0;
                i < method->parameters.size();
                ++i
            ) {
                if (
                    !sameType(
                        method->parameters[i].type,
                        existingMethod->parameters[i].type
                    )
                ) {
                    sameMethodSignature = false;
                    break;
                }
            }

            if (sameMethodSignature) {
                std::vector<Type> types;

                types.reserve(
                    method->parameters.size()
                );

                for (
                    const FunctionParameter& parameter :
                    method->parameters
                ) {
                    types.push_back(
                        parameter.type
                    );
                }

                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate method signature in enum '" +
                    statement.name +
                    "': " +
                    signatureName(
                        method->name,
                        types
                    )
            )
        );
            }
        }
    }

    for (
        const std::unique_ptr<FunctionDeclaration>& method :
        statement.methods
    ) {
        checkFunction(
            *method
        );
    }

    currentClass =
        previousClass;

    currentEnum =
        previousEnum;
}

void TypeChecker::checkEnumConstant(
    const EnumDeclaration& enumDeclaration,
    const EnumConstant& constant
) {
    if (
        constant.name == enumDeclaration.name
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum constant cannot have the same name as enum '" +
                enumDeclaration.name +
                "'"
            )
        );
    }

    if (
        constant.hasNumericValue
    ) {
        if (
            constant.numericValue == nullptr
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Enum numeric constant requires a value"
            );
        }

        if (
            !constant.arguments.empty()
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Numeric enum constant cannot have constructor arguments"
            );
        }

        if (
            constant.hasExplicitNumericType &&
            (
                constant.numericType.isArray ||
                !isIntegerValueType(
                    constant.numericType.valueType
                )
            )
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Numeric enum constant requires an integer type"
            );
        }

        const ExpressionInfo value =
            checkExpression(
                *constant.numericValue,
                constant.hasExplicitNumericType
                    ? &constant.numericType
                    : nullptr
            );

        if (
            value.isNullLiteral ||
            value.type.isArray ||
            !isIntegerValueType(
                value.type.valueType
            )
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Numeric enum constant requires an integer value"
            );
        }

        if (
            constant.hasExplicitNumericType &&
            !sameType(
                constant.numericType,
                value.type
            )
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Numeric enum constant type mismatch"
            );
        }

        return;
    }

    if (
        enumDeclaration.constructor == nullptr
    ) {
        if (
            !constant.arguments.empty()
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Enum constant '" +
                    enumDeclaration.name +
                    "." +
                    constant.name +
                    "' has arguments but enum has no constructor"
                )
            );
        }

        for (
            const std::unique_ptr<Expression>& argument :
            constant.arguments
        ) {
            if (
                argument == nullptr
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Enum constant contains an invalid argument"
                );
            }

            checkExpression(
                *argument
            );
        }

        return;
    }

    const FunctionDeclaration& constructor =
        *enumDeclaration.constructor;

    if (
        constructor.parameters.size() !=
        constant.arguments.size()
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum constant '" +
                enumDeclaration.name +
                "." +
                constant.name +
                "' expects " +
                std::to_string(
                    constructor.parameters.size()
                ) +
                " constructor argument(s), got " +
                std::to_string(
                    constant.arguments.size()
                )
            )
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
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Enum constant contains an invalid argument"
            );
        }

        const ExpressionInfo argument =
            checkExpression(
                *constant.arguments[i],
                &constructor.parameters[i].type
            );

        if (
            !isAssignable(
                constructor.parameters[i].type,
                argument
            )
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Enum constant '" +
                    enumDeclaration.name +
                    "." +
                    constant.name +
                    "' argument " +
                    std::to_string(i + 1) +
                    " cannot use " +
                    (
                        argument.isNullLiteral
                            ? std::string("null")
                            : typeName(argument.type)
                    ) +
                    "; expected " +
                    typeName(
                        constructor.parameters[i].type
                    )
                )
            );
        }
    }
}

TypeChecker::ExpressionInfo
TypeChecker::checkIntegerLiteral(
    const IntegerLiteral& expression,
    const Type* expectedType
) {
    Type customPrimitiveBase;

    if (
        expectedType != nullptr &&
        expectedType->valueType == ValueType::Object &&
        !expectedType->isArray &&
        !expectedType->isGenericParameter
    ) {
        const CustomPrimitiveInfo* primitive =
            lookupCustomPrimitive(
                expectedType->className
            );

        if (
            primitive != nullptr &&
            primitive->declaration != nullptr &&
            primitive->declaration->hasBaseType
        ) {
            customPrimitiveBase =
                customPrimitiveBaseType(
                    *primitive->declaration
                );

            expectedType =
                &customPrimitiveBase;
        }
    }
    ValueType literalType = ValueType::Int;

    if (expression.hasTypeSuffix) {
        literalType = expression.suffixType;
    }
    else if (
        expectedType != nullptr &&
        !expectedType->isArray &&
        expectedType->valueType == ValueType::Float
    ) {
        return {
            Type{
                ValueType::Float,
                false
            },
            false,
            expression.value
        };
    }
    else if (
        expectedType != nullptr &&
        !expectedType->isArray &&
        isIntegerValueType(expectedType->valueType)
    ) {
        literalType = expectedType->valueType;
    }

    if (
        !isIntegerLiteralInRange(
            literalType,
            expression.value
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") +
            "Integer literal is outside the range of " +
            (
                literalType == ValueType::Byte
                    ? "byte"
                : literalType == ValueType::UByte
                    ? "ubyte"
                : literalType == ValueType::Short
                    ? "short"
                : literalType == ValueType::UShort
                    ? "ushort"
                : literalType == ValueType::Int
                    ? "int"
                : literalType == ValueType::UInt
                    ? "uint"
                : literalType == ValueType::Long
                    ? "long"
                : literalType == ValueType::ULong
                    ? "ulong"
                : literalType == ValueType::Size
                    ? "size"
                : literalType == ValueType::USize
                    ? "usize"
                : "unknown integer type"
            )
        );
    }

    return {
        Type{
            literalType,
            false
        },
        false,
        expression.value
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkFloatLiteral(
    const FloatLiteral& expression
) {
    (void)expression;

    return {
        Type{
            ValueType::Float,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkStringLiteral(
    const StringLiteral& expression
) {
    (void)expression;

    return {
        Type{
            ValueType::String,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkInterpolatedString(
    const InterpolatedString& expression
) {
    for (
        const InterpolatedStringPart& part :
        expression.parts
    ) {
        if (part.expression == nullptr) {
            continue;
        }

        const ExpressionInfo value =
            checkExpression(*part.expression);

        if (value.isNullLiteral) {
            continue;
        }

        const Type& type = value.type;

        if (
            type.isArray ||
            type.isFunction ||
            type.isGenericParameter ||
            type.valueType == ValueType::Object
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Type error: string interpolation does not support arrays, "
                "functions, or object values"
            );
        }

        switch (type.valueType) {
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
            case ValueType::Float:
            case ValueType::String:
            case ValueType::Bool:
            case ValueType::Char:
                break;

            default:
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: unsupported value in string interpolation"
                );
        }
    }

    return {
        Type{
            ValueType::String,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkCharLiteral(
    const CharLiteral& expression
) {
    (void)expression;

    return {
        Type{
            ValueType::Char,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkBoolLiteral(
    const BoolLiteral& expression
) {
    (void)expression;

    return {
        Type{
            ValueType::Bool,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkNullLiteral(
    const NullLiteral& expression
) {
    (void)expression;

    return {
        Type{
            ValueType::Int,
            true
        },
        true,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkIdentifier(
    const Identifier& expression
) {
    for (
        std::size_t i = scopes.size();
        i > 0;
        --i
    ) {
        const auto variable =
            scopes[i - 1].find(
                expression.name
            );

        if (
            variable != scopes[i - 1].end()
        ) {
            for (
                auto it = smartCastScopes.rbegin();
                it != smartCastScopes.rend();
                ++it
            ) {
                const auto smartCast =
                    it->find(
                        expression.name
                    );

                if (
                    smartCast != it->end() &&
                    smartCast->second.scopeIndex == i - 1
                ) {
                    return {
                        smartCast->second.type,
                        false,
                        std::nullopt
                    };
                }
            }

            return {
                variable->second.type,
                false,
                std::nullopt
            };
        }
    }

    if (currentClass != nullptr) {
        for (
            const std::unique_ptr<VariableDeclaration>& field :
            currentClass->fields
        ) {
            if (
                field == nullptr ||
                field->name != expression.name
            ) {
                continue;
            }

            Type classType;

            classType.valueType =
                ValueType::Object;

            classType.nullable =
                false;

            classType.isArray =
                false;

            classType.className =
                currentClass->name;

            for (
                const GenericParameter& parameter :
                currentClass->genericParameters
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

                classType.genericArguments.push_back(
                    genericType
                );
            }

            Type fieldType =
                substituteClassGenericType(
                    field->type,
                    *currentClass,
                    classType
                );

            return {
                fieldType,
                false,
                std::nullopt
            };
        }
    }

    if (currentEnum != nullptr) {
        for (
            const EnumConstant& constant :
            currentEnum->constants
        ) {
            if (
                constant.name ==
                expression.name
            ) {
                return {
                    Type{
                        ValueType::Object,
                        false,
                        false,
                        currentEnum->name
                    },
                    false,
                    std::nullopt
                };
            }
        }
    }

    const auto functionIt =
        functions.find(expression.name);

    if (functionIt != functions.end()) {
        const FunctionDeclaration* selected =
            nullptr;

        for (const FunctionInfo& info : functionIt->second) {
            const FunctionDeclaration* function =
                info.declaration;

            if (
                function == nullptr ||
                !function->ownerClass.empty() ||
                function->isExtern ||
                !function->genericParameters.empty()
            ) {
                continue;
            }

            if (
                !canAccess(
                    function->visibility,
                    info.location.packageName,
                    info.location.moduleName,
                    nullptr
                )
            ) {
                continue;
            }

            if (selected != nullptr) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Cannot use overloaded function '" +
                        expression.name +
                        "' as a value"
                );
            }

            selected = function;
        }

        if (selected != nullptr) {
            Type functionType;
            functionType.isFunction = true;
            functionType.isAsyncFunction =
                selected->isAsync;

            for (
                const FunctionParameter& parameter :
                selected->parameters
            ) {
                functionType.parameterTypes.push_back(
                    resolveType(parameter.type)
                );
            }

            if (selected->hasReturnType) {
                functionType.returnType =
                    std::make_shared<Type>(
                        resolveType(selected->returnType)
                    );
            }

            return {
                functionType,
                false,
                std::nullopt
            };
        }
    }

    const Type globalType =
        lookupGlobalVariable(
            expression.name
        );

    return {
        globalType,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkMemberAccessExpression(
    const MemberAccessExpression& expression
) {
    if (expression.object == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Member access requires an object"
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                expression.object.get()
            )
    ) {
        bool identifierIsValue = false;

        for (
            auto scope = scopes.rbegin();
            scope != scopes.rend();
            ++scope
        ) {
            if (
                scope->find(identifier->name) !=
                scope->end()
            ) {
                identifierIsValue = true;
                break;
            }
        }

        if (
            !identifierIsValue &&
            currentClass != nullptr
        ) {
            for (
                const std::unique_ptr<VariableDeclaration>& field :
                currentClass->fields
            ) {
                if (
                    field != nullptr &&
                    field->name == identifier->name
                ) {
                    identifierIsValue = true;
                    break;
                }
            }
        }

        if (
            !identifierIsValue &&
            currentEnum != nullptr
        ) {
            for (
                const EnumConstant& constant :
                currentEnum->constants
            ) {
                if (
                    constant.name == identifier->name
                ) {
                    identifierIsValue = true;
                    break;
                }
            }
        }

        if (
            !identifierIsValue &&
            globalVariables.find(identifier->name) !=
                globalVariables.end()
        ) {
            identifierIsValue = true;
        }

        if (
            !identifierIsValue &&
            functions.find(identifier->name) !=
                functions.end()
        ) {
            identifierIsValue = true;
        }

                if (!identifierIsValue) {
            const auto enumIt =
                enums.find(identifier->name);

            if (enumIt != enums.end()) {
                const EnumInfo* selected = nullptr;

                for (
                    const EnumInfo& info :
                    enumIt->second
                ) {
                    bool accessible = false;

                    if (info.declaration != nullptr) {
                        accessible = canAccessEnum(
                            info.visibility,
                            info.location.packageName,
                            info.location.moduleName,
                            info.declaration
                        );
                    }
                    else if (info.binaryDeclaration != nullptr) {
                        accessible =
                            info.visibility == Visibility::Public &&
                            currentImports.find(
                                info.location.moduleName
                            ) != currentImports.end();

                        if (
                            !accessible &&
                            info.location.packageName ==
                                currentPackageName
                        ) {
                            accessible = true;
                        }
                    }

                    if (!accessible) {
                        continue;
                    }

                    if (selected != nullptr) {
                        throw CompilerError(
                            DiagnosticKind::TypeMismatch,
                            0,
                            0,
                            "Type error: Ambiguous enum reference: " +
                                identifier->name
                        );
                    }

                    selected = &info;
                }

                if (selected == nullptr) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: No accessible enum: " +
                            identifier->name
                    );
                }

                Type enumType;
                enumType.valueType = ValueType::Object;
                enumType.nullable = false;
                enumType.isArray = false;
                enumType.className = identifier->name;

                if (
                    selected->declaration != nullptr
                ) {
                    const EnumConstant& constant =
                        lookupEnumConstant(
                            *selected->declaration,
                            expression.member
                        );

                    if (
                        constant.hasNumericValue
                    ) {
                        const ExpressionInfo numericValue =
                            checkExpression(
                                *constant.numericValue,
                                constant.hasExplicitNumericType
                                    ? &constant.numericType
                                    : nullptr
                            );

                        return {
                            numericValue.type,
                            false,
                            numericValue.integerLiteral
                        };
                    }
                } else if (
                    selected->binaryDeclaration != nullptr
                ) {
                    const auto& constants =
                        selected->binaryDeclaration->constantIndices;

                    if (
                        constants.find(expression.member) ==
                        constants.end()
                    ) {
                        throw CompilerError(
                            DiagnosticKind::TypeMismatch,
                            0,
                            0,
                            "Type error: Unknown enum constant '" +
                                identifier->name + "." +
                                expression.member + "'"
                        );
                    }
                } else {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Invalid enum declaration: " +
                            identifier->name
                    );
                }

                return {
                    enumType,
                    false,
                    std::nullopt
                };
            }
        }
    }

    const ExpressionInfo object =
        checkExpression(
            *expression.object
        );

    if (object.isNullLiteral) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") +
                "Cannot access member '" +
                expression.member +
                "' on null"
        );
    }

    if (object.type.isArray) {
        if (object.type.nullable) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") +
                    "Cannot access member '" +
                    expression.member +
                    "' on nullable array type " +
                    typeName(object.type)
            );
        }

        if (expression.member == "length") {
            return {
                Type{
                    ValueType::Int,
                    false
                },
                false,
                std::nullopt
            };
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") +
                "Unknown array member '" +
                expression.member +
                "'"
        );
    }

    if (
        object.type.valueType !=
        ValueType::Object
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") +
                "Member access requires an object or array, got " +
                typeName(object.type)
        );
    }

    if (object.type.nullable) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") +
                "Cannot access member '" +
                expression.member +
                "' on nullable object type " +
                typeName(object.type)
        );
    }

    const Type resolvedObjectType =
        resolveType(object.type);

    if (resolvedObjectType.isGenericParameter) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") +
                "Cannot access field '" +
                expression.member +
                "' on generic type '" +
                resolvedObjectType.genericParameterName +
                "'"
        );
    }

    if (
        enums.find(
            resolvedObjectType.className
        ) != enums.end()
    ) {
        const EnumInfo& enumInfo =
            lookupEnumInfo(
                resolvedObjectType.className
            );

        if (enumInfo.declaration != nullptr) {
            const VariableDeclaration& field =
                lookupEnumField(
                    *enumInfo.declaration,
                    expression.member
                );

            return {
                field.type,
                false,
                std::nullopt
            };
        }

        if (enumInfo.binaryDeclaration != nullptr) {
            const ::EnumInfo& binaryEnum =
                *enumInfo.binaryDeclaration;

            const auto fieldIt =
                binaryEnum.fieldIndices.find(
                    expression.member
                );

            if (
                fieldIt == binaryEnum.fieldIndices.end() ||
                fieldIt->second >= binaryEnum.fields.size()
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Unknown enum field '" +
                        resolvedObjectType.className +
                        "." +
                        expression.member +
                        "'"
                    )
                );
            }

            const FieldInfo& field =
                binaryEnum.fields[fieldIt->second];

            std::string packageName =
                KirPath::toGenericUtf8(
                    KirPath::fromUtf8(
                        enumInfo.location.moduleName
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

            if (
                !canAccessEnum(
                    field.visibility,
                    packageName,
                    enumInfo.location.moduleName,
                    nullptr
                )
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Enum field '" +
                        resolvedObjectType.className +
                        "." +
                        expression.member +
                        "' is not accessible"
                );
            }

            return {
                field.type,
                false,
                std::nullopt
            };
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Invalid enum metadata: " +
                resolvedObjectType.className
        );
    }

    const CustomPrimitiveInfo* customPrimitive =
        lookupCustomPrimitive(
            resolvedObjectType.className
        );

    if (customPrimitive != nullptr) {
        for (
            const std::unique_ptr<Statement>& member :
            customPrimitive->declaration->members
        ) {
            const auto* field =
                dynamic_cast<const VariableDeclaration*>(
                    member.get()
                );

            if (
                field == nullptr ||
                field->name != expression.member
            ) {
                continue;
            }

            const bool accessible =
                field->visibility == Visibility::Public ||
                currentCustomPrimitive ==
                    customPrimitive->declaration;

            if (!accessible) {
                error(
                    "Custom primitive member '" +
                    expression.member +
                    "' is private"
                );
            }

            if (!field->hasExplicitType) {
                error(
                    "Custom primitive member '" +
                    expression.member +
                    "' requires an explicit type"
                );
            }

            return {
                resolveType(field->type),
                false,
                std::nullopt
            };
        }

        error(
            "Unknown custom primitive member '" +
            expression.member + "'"
        );
    }

    const ClassDeclaration& classDeclaration =
        lookupClass(
            resolvedObjectType.className
        );

    const VariableDeclaration& field =
        lookupField(
            classDeclaration,
            expression.member
        );

    Type fieldType =
        substituteClassGenericType(
            field.type,
            classDeclaration,
            resolvedObjectType
        );

    return {
        fieldType,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkIndexExpression(
    const IndexExpression& expression
) {
    if (expression.object == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array indexing requires an object"
            )
        );
    }

    if (expression.index == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array indexing requires an index"
            )
        );
    }

    const ExpressionInfo object =
        checkExpression(
            *expression.object
        );

    const ExpressionInfo index =
        checkExpression(
            *expression.index
        );

    if (object.isNullLiteral) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot index null"
            )
        );
    }

    if (!object.type.isArray) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Indexing requires an array, got " +
            typeName(object.type)
            )
        );
    }

    if (object.type.nullable) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot index nullable array type " +
            typeName(object.type)
            )
        );
    }

    if (
        index.isNullLiteral ||
        index.type.valueType != ValueType::Int ||
        index.type.nullable ||
        index.type.isArray
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array index must have type int"
            )
        );
    }

    if (object.type.elementType == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid array type"
            )
        );
    }

    return {
        *object.type.elementType,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkThisExpression(
    const ThisExpression& expression
) {
    (void)expression;

    if (currentCustomPrimitive != nullptr) {
        return {
            customPrimitiveBaseType(
                *currentCustomPrimitive
            ),
            false,
            std::nullopt
        };
    }

    if (currentClass != nullptr) {
        Type type;

        type.valueType = ValueType::Object;
        type.nullable = false;
        type.isArray = false;
        type.className = currentClass->name;

        for (
            const GenericParameter& parameter :
            currentClass->genericParameters
        ) {
            type.genericArguments.push_back(
                makeGenericParameterType(parameter.name)
            );
        }

        return {
            type,
            false,
            std::nullopt
        };
    }

    if (currentEnum != nullptr) {
        return {
            Type{
                ValueType::Object,
                false,
                false,
                currentEnum->name
            },
            false,
            std::nullopt
        };
    }

    error(
        "this is only allowed inside a class, enum or custom primitive"
    );
}

TypeChecker::ExpressionInfo
TypeChecker::checkNewExpression(
    const NewExpression& expression
) {
    if (binaryModuleGraph != nullptr) {
        const ModuleInfo* binaryModule =
            nullptr;

        const ::ClassInfo* binaryClass =
            nullptr;

        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            (void)modulePath;

            for (
                const ::ClassInfo& classInfo :
                module.classes
            ) {
                if (
                    classInfo.name !=
                    expression.className
                ) {
                    continue;
                }

                if (binaryClass != nullptr) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Ambiguous imported class '" +
                            expression.className +
                            "'"
                        )
                    );
                }

                binaryModule =
                    &module;

                binaryClass =
                    &classInfo;
            }
        }

        bool hasGenericSourceDeclaration = false;

        const auto sourceClassesIt =
            classes.find(
                expression.className
            );

        if (
            sourceClassesIt != classes.end()
        ) {
            for (
                const ClassInfo& classInfo :
                sourceClassesIt->second
            ) {
                if (
                    classInfo.declaration != nullptr &&
                    !classInfo.declaration->genericParameters.empty()
                ) {
                    hasGenericSourceDeclaration = true;
                    break;
                }
            }
        }

        if (
            binaryClass != nullptr &&
            !hasGenericSourceDeclaration
        ) {
            if (
                !expression.typeArguments.empty()
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Generic arguments are not "
                    "supported for imported binary class '" +
                    expression.className +
                    "'"
                );
            }

            std::vector<ExpressionInfo> arguments;
            arguments.reserve(
                expression.arguments.size()
            );

            for (
                const std::unique_ptr<Expression>& argument :
                expression.arguments
            ) {
                if (argument == nullptr) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Constructor argument cannot be null expression"
                        )
                    );
                }

                ExpressionInfo argumentInfo =
                    checkExpression(
                        *argument
                    );

                arguments.push_back(
                    argumentInfo
                );
            }

            const ::FunctionInfo* selected =
                nullptr;

            for (
                const ::FunctionInfo& function :
                binaryModule->functions
            ) {
                if (
                    !canAccessBinaryFunction(
                        function,
                        *binaryModule
                    )
                ) {
                    continue;
                }

                if (
                    function.ownerClass !=
                    expression.className
                ) {
                    continue;
                }

                if (
                    !function.isConstructor
                ) {
                    continue;
                }

                if (
                    function.parameterTypes.size() !=
                    arguments.size() + 1
                ) {
                    continue;
                }

                bool matches =
                    true;

                for (
                    std::size_t i = 0;
                    i < arguments.size();
                    ++i
                ) {
                    if (
                        !isAssignable(
                            function.parameterTypes[i + 1],
                            arguments[i]
                        )
                    ) {
                        matches =
                            false;

                        break;
                    }
                }

                if (!matches) {
                    continue;
                }

                if (selected != nullptr) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Ambiguous constructor for imported class '" +
                            expression.className +
                            "'"
                        )
                    );
                }

                selected =
                    &function;
            }

            if (selected == nullptr) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "No matching constructor for imported class '" +
                        expression.className +
                        "' with " +
                        std::to_string(
                            arguments.size()
                        ) +
                        " arguments"
                    )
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
                expression.className;

            return {
                result,
                false,
                std::nullopt
            };
        }
    }

    const ClassDeclaration& classDeclaration =
        lookupClass(
            expression.className
        );

    if (
        classDeclaration.genericParameters.size() !=
        expression.typeArguments.size()
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class '" +
                expression.className +
                "' expects " +
                std::to_string(
                    classDeclaration.genericParameters.size()
                ) +
                " generic argument(s), got " +
                std::to_string(
                    expression.typeArguments.size()
                )
            )
        );
    }

    Type objectType;

    objectType.valueType =
        ValueType::Object;

    objectType.nullable =
        false;

    objectType.isArray =
        false;

    objectType.className =
        classDeclaration.name;

    objectType.genericArguments.reserve(
        expression.typeArguments.size()
    );

    for (
        const Type& argument :
        expression.typeArguments
    ) {
        Type resolved =
            resolveType(argument);

        validateType(
            resolved
        );

        objectType.genericArguments.push_back(
            resolved
        );
    }

    std::vector<ExpressionInfo> arguments;
    arguments.reserve(
        expression.arguments.size()
    );

    for (
        const std::unique_ptr<Expression>& argument :
        expression.arguments
    ) {
        if (argument == nullptr) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Constructor argument cannot be null expression"
                )
            );
        }

        ExpressionInfo argumentInfo =
            checkExpression(
                *argument
            );

        arguments.push_back(
            argumentInfo
        );
    }

    const ConstructorDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const std::unique_ptr<ConstructorDeclaration>& constructor :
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
                substituteClassGenericType(
                    originalParameterType,
                    classDeclaration,
                    objectType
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
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous constructor for class '" +
                    classDeclaration.name +
                    "'"
                )
            );
        }
    }

    if (selected == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No matching constructor for class '" +
                classDeclaration.name +
                "' with " +
                std::to_string(
                    arguments.size()
                ) +
                " arguments"
            )
        );
    }

    const auto locationIt =
        constructorLocations.find(selected);

    if (locationIt == constructorLocations.end()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Constructor declaration location not found"
        );
    }

    const DeclarationLocation& location =
        locationIt->second;

    if (
        !canAccess(
            selected->visibility,
            location.packageName,
            location.moduleName,
            &classDeclaration
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Constructor '" +
                classDeclaration.name +
                "' is private and cannot be accessed here"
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
        classDeclaration.name;

    result.genericArguments =
        objectType.genericArguments;

    return {
        result,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkNewArrayExpression(
    const NewArrayExpression& expression
) {
    if (expression.dimensions.empty()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array creation requires at least one dimension"
            )
        );
    }

    Type baseType =
        expression.elementType;

    Type currentType =
        baseType;

    while (currentType.isArray) {
        if (currentType.elementType == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid array element type"
            )
        );
        }

        currentType =
            *currentType.elementType;
    }


    currentType = resolveType(currentType);

    if (
        currentType.valueType ==
            ValueType::Object &&
        !currentType.isGenericParameter
    ) {
        if (
            classes.find(
                currentType.className
            ) != classes.end()
        ) {
            lookupClass(
                currentType.className
            );
        }
        else {
            lookupEnum(
                currentType.className
            );
        }
    }


    for (
        const std::unique_ptr<Expression>& dimension :
        expression.dimensions
    ) {
        if (dimension == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array dimension requires an expression"
            )
        );
        }

        const ExpressionInfo size =
            checkExpression(
                *dimension
            );

        if (
            size.isNullLiteral ||
            size.type.valueType != ValueType::Int ||
            size.type.nullable ||
            size.type.isArray
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array dimension must have type int"
            )
        );
        }

        if (
            size.integerLiteral.has_value() &&
            *size.integerLiteral < 0
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array dimension cannot be negative"
            )
        );
        }
    }

    Type result =
        baseType;

    for (
        std::size_t i = 0;
        i < expression.dimensions.size();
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

        arrayType.elementType =
            std::make_shared<Type>(
                result
            );

        result =
            arrayType;
    }

    return {
        result,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkArrayLiteralExpression(
    const ArrayLiteralExpression& expression,
    const Type* expectedType
) {
    if (expectedType != nullptr) {
        if (!expectedType->isArray) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array literal cannot be assigned to non-array type " +
                typeName(*expectedType)
            )
        );
        }

        if (expectedType->elementType == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid expected array type"
            )
        );
        }
    }

    if (expression.elements.empty()) {
        if (expectedType == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot infer the type of an empty array literal"
            )
        );
        }

        return {
            *expectedType,
            false,
            std::nullopt
        };
    }

    Type inferredElementType;

    if (expectedType != nullptr) {
        inferredElementType =
            *expectedType->elementType;
    }

    std::vector<ExpressionInfo> elements;

    elements.reserve(
        expression.elements.size()
    );

    for (
        const std::unique_ptr<Expression>& element :
        expression.elements
    ) {
        if (element == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array literal contains an invalid element"
            )
        );
        }

        const Type* elementExpectedType =
            expectedType != nullptr
                ? &inferredElementType
                : nullptr;

        elements.push_back(
            checkExpression(
                *element,
                elementExpectedType
            )
        );
    }

    if (expectedType != nullptr) {
        for (
            const ExpressionInfo& element :
            elements
        ) {
            if (
                !isAssignable(
                    inferredElementType,
                    element
                )
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array element of type " +
                    (
                        element.isNullLiteral
                            ? std::string("null")
                            : typeName(element.type)
                    ) +
                    " is not assignable to " +
                    typeName(inferredElementType)
            )
        );
            }
        }

        return {
            *expectedType,
            false,
            std::nullopt
        };
    }

    const ExpressionInfo& first =
        elements.front();

    if (first.isNullLiteral) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot infer array element type from null"
            )
        );
    }

    inferredElementType =
        first.type;

    for (
        std::size_t i = 1;
        i < elements.size();
        ++i
    ) {
        const ExpressionInfo& current =
            elements[i];

        if (current.isNullLiteral) {
            if (!inferredElementType.nullable) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "null cannot be used in array literal of type " +
                    typeName(inferredElementType)
            )
        );
            }

            continue;
        }

        if (
            !sameType(
                inferredElementType,
                current.type
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Array literal elements must have the same type; got " +
                typeName(inferredElementType) +
                " and " +
                typeName(current.type)
            )
        );
        }
    }

    Type arrayType;

    arrayType.valueType =
        inferredElementType.valueType;

    arrayType.nullable =
        false;

    arrayType.isArray =
        true;

    arrayType.className =
        inferredElementType.className;

    arrayType.elementType =
        std::make_shared<Type>(
            inferredElementType
        );

    return {
        arrayType,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkBinaryExpression(
    const BinaryExpression& expression,
    const Type* expectedType
) {
    if (expression.left == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Binary expression requires a left operand"
            )
        );
    }

    if (expression.right == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Binary expression requires a right operand"
            )
        );
    }

    const ExpressionInfo left =
        checkExpression(
            *expression.left,
            expectedType
        );

    const ExpressionInfo right =
        checkExpression(
            *expression.right,
            expectedType
        );

    if (
        left.isNullLiteral ||
        right.isNullLiteral
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "null cannot be used in binary expressions"
            )
        );
    }

    if (
        left.type.nullable ||
        right.type.nullable
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Binary operands must be non-nullable"
            )
        );
    }

    const bool bitwise =
        expression.operatorType ==
            BinaryOperator::BitAnd ||
        expression.operatorType ==
            BinaryOperator::BitOr ||
        expression.operatorType ==
            BinaryOperator::BitXor;

    const bool shift =
        expression.operatorType ==
            BinaryOperator::ShiftLeft ||
        expression.operatorType ==
            BinaryOperator::ShiftRight;

    if (
        bitwise ||
        shift
    ) {
        if (
            !sameType(
                left.type,
                right.type
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Bitwise operands must have the same type; got " +
                typeName(left.type) +
                " and " +
                typeName(right.type)
            )
        );
        }

        if (
            !isIntegerValueType(
                left.type.valueType
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Bitwise operators require integer operands, got " +
                typeName(left.type)
            )
        );
        }

        return {
            left.type,
            false,
            std::nullopt
        };
    }

    if (
        !sameType(
            left.type,
            right.type
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Binary operands must have the same "
            "non-nullable type; got " +
            typeName(left.type) +
            " and " +
            typeName(right.type)
            )
        );
    }

    if (
        !isNumericValueType(
            left.type.valueType
        ) &&
        !(
            left.type.valueType ==
                ValueType::String &&
            expression.operatorType ==
                BinaryOperator::Add
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Operator is not supported for type " +
            typeName(left.type)
            )
        );
    }

    if (
        left.type.valueType ==
            ValueType::String &&
        expression.operatorType !=
            BinaryOperator::Add
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Only + is supported for string"
            )
        );
    }

    if (
        left.type.valueType ==
            ValueType::Float &&
        expression.operatorType ==
            BinaryOperator::Modulo
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "% is not supported for float"
            )
        );
    }

    return {
        left.type,
        false,
        std::nullopt
    };
}


TypeChecker::ExpressionInfo
TypeChecker::checkComparisonExpression(
    const ComparisonExpression& expression
) {
    const ExpressionInfo left =
        checkExpression(
            *expression.left
        );

    const ExpressionInfo right =
        checkExpression(
            *expression.right
        );

    if (
        left.isNullLiteral ||
        right.isNullLiteral
    ) {
        if (
            expression.operatorType !=
                ComparisonOperator::Equal &&
            expression.operatorType !=
                ComparisonOperator::NotEqual
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "null supports only == and != comparisons"
            )
        );
        }

        return {
            Type{
                ValueType::Bool,
                false
            },
            false,
            std::nullopt
        };
    }

    const bool leftIsIntegerLiteral =
        left.type.valueType == ValueType::Int &&
        !left.type.nullable &&
        !left.type.isArray &&
        left.integerLiteral.has_value();

    const bool rightIsIntegerLiteral =
        right.type.valueType == ValueType::Int &&
        !right.type.nullable &&
        !right.type.isArray &&
        right.integerLiteral.has_value();

    const bool leftAcceptsRightLiteral =
        rightIsIntegerLiteral &&
        isIntegerValueType(
            left.type.valueType
        ) &&
        !left.type.nullable &&
        !left.type.isArray &&
        isIntegerLiteralInRange(
            left.type.valueType,
            *right.integerLiteral
        );

    const bool rightAcceptsLeftLiteral =
        leftIsIntegerLiteral &&
        isIntegerValueType(
            right.type.valueType
        ) &&
        !right.type.nullable &&
        !right.type.isArray &&
        isIntegerLiteralInRange(
            right.type.valueType,
            *left.integerLiteral
        );

    if (
        !sameType(
            left.type,
            right.type
        ) &&
        !leftAcceptsRightLiteral &&
        !rightAcceptsLeftLiteral
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Comparison operands must have the same "
            "type; got " +
            typeName(left.type) +
            " and " +
            typeName(right.type)
            )
        );
    }

    if (
        left.type.nullable ||
        right.type.nullable
    ) {
        if (
            expression.operatorType !=
                ComparisonOperator::Equal &&
            expression.operatorType !=
                ComparisonOperator::NotEqual
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Nullable values support only == and != comparisons"
            )
        );
        }

        return {
            Type{
                ValueType::Bool,
                false
            },
            false,
            std::nullopt
        };
    }

    return {
        Type{
            ValueType::Bool,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkLogicalExpression(
    const LogicalExpression& expression
) {
    if (
        expression.left == nullptr ||
        expression.right == nullptr
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Logical expression requires two operands"
            )
        );
    }

    const ExpressionInfo left =
        checkExpression(
            *expression.left
        );

    if (
        left.isNullLiteral ||
        left.type.valueType != ValueType::Bool ||
        left.type.nullable ||
        left.type.isArray
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Logical operands must have type bool"
            )
        );
    }

    const ConditionFacts leftFacts =
        collectConditionFacts(
            *expression.left
        );

    smartCastScopes.emplace_back();

    if (
        expression.operatorType ==
        LogicalOperator::And
    ) {
        applySmartCastFacts(
            leftFacts.whenTrue
        );
    }
    else {
        applySmartCastFacts(
            leftFacts.whenFalse
        );
    }

    const ExpressionInfo right =
        checkExpression(
            *expression.right
        );

    smartCastScopes.pop_back();

    if (
        right.isNullLiteral ||
        right.type.valueType != ValueType::Bool ||
        right.type.nullable ||
        right.type.isArray
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Logical operands must have type bool"
            )
        );
    }

    return {
        Type{
            ValueType::Bool,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkUnaryExpression(
    const UnaryExpression& expression,
    const Type* expectedType
) {
    if (expression.operand == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unary expression requires an operand"
            )
        );
    }

    if (
        expression.operatorType ==
        UnaryOperator::Minus
    ) {
        const auto* integer =
            dynamic_cast<const IntegerLiteral*>(
                expression.operand.get()
            );

        if (integer != nullptr) {
            const ValueType literalType =
                integer->hasTypeSuffix
                    ? integer->suffixType
                    : (
                        expectedType != nullptr &&
                        !expectedType->isArray &&
                        isSignedIntegerValueType(
                            expectedType->valueType
                        )
                            ? expectedType->valueType
                            : ValueType::Int
                    );

            if (
                isSignedIntegerValueType(
                    literalType
                )
            ) {
                std::int64_t minimum = 0;

                switch (literalType) {
                    case ValueType::Byte:
                        minimum =
                            std::numeric_limits<
                                std::int8_t
                            >::min();
                        break;

                    case ValueType::Short:
                        minimum =
                            std::numeric_limits<
                                std::int16_t
                            >::min();
                        break;

                    case ValueType::Int:
                        minimum =
                            std::numeric_limits<
                                std::int32_t
                            >::min();
                        break;

                    case ValueType::Long:
                        minimum =
                            std::numeric_limits<
                                std::int64_t
                            >::min();
                        break;

                    case ValueType::Size:
                        minimum =
                            sizeof(void*) == 4
                                ? std::numeric_limits<
                                    std::int32_t
                                >::min()
                                : std::numeric_limits<
                                    std::int64_t
                                >::min();
                        break;

                    default:
                        break;
                }

                if (integer->value < 0) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Invalid negative integer literal"
                    );
                }

                const std::uint64_t magnitude =
                    static_cast<std::uint64_t>(
                        integer->value
                    );

                const std::uint64_t maximumMagnitude =
                    static_cast<std::uint64_t>(
                        -(minimum + 1)
                    ) + 1;

                if (
                    magnitude >
                    maximumMagnitude
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Integer literal is outside the range of " +
                        typeName(
                            Type{
                                literalType,
                                false
                            }
                        )
                    );
                }

                const std::int64_t negativeValue =
                    magnitude == maximumMagnitude
                        ? minimum
                        : -static_cast<std::int64_t>(
                            magnitude
                        );

                return {
                    Type{
                        literalType,
                        false
                    },
                    false,
                    negativeValue
                };
            }
        }
    }

    const ExpressionInfo operand =
        checkExpression(
            *expression.operand
        );

    if (
        expression.operatorType ==
            UnaryOperator::Increment ||
        expression.operatorType ==
            UnaryOperator::Decrement
    ) {
        if (
            operand.isNullLiteral ||
            operand.type.nullable ||
            operand.type.isArray ||
            !isNumericValueType(
                operand.type.valueType
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "++ and -- require a non-nullable numeric operand"
            )
        );
        }

        if (
            dynamic_cast<const Identifier*>(
                expression.operand.get()
            ) == nullptr &&
            dynamic_cast<const MemberAccessExpression*>(
                expression.operand.get()
            ) == nullptr &&
            dynamic_cast<const IndexExpression*>(
                expression.operand.get()
            ) == nullptr
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "++ and -- require a modifiable variable, field, or array element"
                )
            );
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    expression.operand.get()
                )
        ) {
            for (
                auto scope = scopes.rbegin();
                scope != scopes.rend();
                ++scope
            ) {
                const auto variable =
                    scope->find(identifier->name);

                if (variable != scope->end()) {
                    if (!variable->second.isMutable) {
                        throw CompilerError(
                            DiagnosticKind::TypeMismatch,
                            0,
                            0,
                            std::string("Type error: ") +
                                "Cannot modify immutable variable '" +
                                identifier->name +
                                "'"
                        );
                    }

                    break;
                }
            }

            invalidateSmartCast(
                identifier->name
            );
        }

        return {
            operand.type,
            false,
            std::nullopt
        };
    }

    if (
        expression.operatorType ==
        UnaryOperator::Not
    ) {
        if (
            operand.isNullLiteral ||
            operand.type.valueType != ValueType::Bool ||
            operand.type.nullable ||
            operand.type.isArray
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "! requires a non-nullable bool"
            )
        );
        }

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
        expression.operatorType ==
        UnaryOperator::Tilde
    ) {
        if (
            operand.isNullLiteral ||
            operand.type.nullable ||
            operand.type.isArray ||
            !isIntegerValueType(
                operand.type.valueType
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "~ requires a non-nullable integer"
            )
        );
        }

        return {
            operand.type,
            false,
            std::nullopt
        };
    }

    if (
        expression.operatorType ==
        UnaryOperator::Plus
    ) {
        if (
            operand.isNullLiteral ||
            operand.type.nullable ||
            operand.type.isArray ||
            (
                !isIntegerValueType(
                    operand.type.valueType
                ) &&
                operand.type.valueType != ValueType::Float
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "unary + requires a non-nullable integer or float"
            )
        );
        }

        return {
            operand.type,
            false,
            operand.integerLiteral
        };
    }

    if (
        expression.operatorType ==
        UnaryOperator::Minus
    ) {
        if (
            operand.isNullLiteral ||
            operand.type.nullable ||
            operand.type.isArray ||
            (
                !isSignedIntegerValueType(
                    operand.type.valueType
                ) &&
                operand.type.valueType != ValueType::Float
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "unary - requires a non-nullable signed integer or float"
            )
        );
        }

        std::optional<std::int64_t> integerLiteral;

        if (operand.integerLiteral.has_value()) {
            const std::int64_t value =
                *operand.integerLiteral;

            if (
                value !=
                std::numeric_limits<std::int64_t>::min()
            ) {
                integerLiteral = -value;
            }
        }

        return {
            operand.type,
            false,
            integerLiteral
        };
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown unary operator"
            )
        );
}

TypeChecker::ExpressionInfo
TypeChecker::checkIsExpression(
    const IsExpression& expression
) {
    if (expression.value == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "is expression requires a value"
            )
        );
    }

    checkExpression(
        *expression.value
    );

    Type targetType =
        expression.type;

    Type currentType =
        targetType;

    while (currentType.isArray) {
        if (currentType.elementType == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid type in is expression"
            )
        );
        }

        currentType =
            *currentType.elementType;
    }

    if (
        currentType.valueType ==
        ValueType::Object
    ) {
        if (
            classes.find(
                currentType.className
            ) != classes.end()
        ) {
            lookupClass(
                currentType.className
            );
        }
        else {
            lookupEnum(
                currentType.className
            );
        }
    }

    return {
        Type{
            ValueType::Bool,
            false
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkRangeExpression(
    const RangeExpression& expression
) {
    const ExpressionInfo start =
        checkExpression(
            *expression.start
        );

    const ExpressionInfo end =
        checkExpression(
            *expression.end
        );

    if (
        start.isNullLiteral ||
        end.isNullLiteral ||
        start.type.nullable ||
        end.type.nullable ||
        start.type.isArray ||
        end.type.isArray ||
        !isIntegerValueType(
            start.type.valueType
        ) ||
        !isIntegerValueType(
            end.type.valueType
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Range endpoints must have non-nullable integer types"
            )
        );
    }

    if (
        !sameType(
            start.type,
            end.type
        )
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Range endpoints must have the same type"
            )
        );
    }

    return {
        start.type,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkAwaitExpression(
    const AwaitExpression& expression
) {
    if (
        currentFunction == nullptr ||
        !currentFunction->isAsync
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: await is only allowed inside an async function"
        );
    }

    if (expression.operand == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: await requires a task"
        );
    }

    const ExpressionInfo task =
        checkExpression(*expression.operand);

    if (!task.type.isTask) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: await requires a Task, got " +
                typeName(task.type)
        );
    }

    if (task.type.isVoid) {
        Type result;
        result.isVoid = true;
        return {
            result,
            false,
            std::nullopt
        };
    }

    if (task.type.taskResultType == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Task result type is missing"
        );
    }

    return {
        *task.type.taskResultType,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkCallExpression(
    const CallExpression& expression
) {
    std::vector<ExpressionInfo> arguments;

    arguments.reserve(
        expression.arguments.size()
    );

    for (
        const std::unique_ptr<Expression>& argument :
        expression.arguments
    ) {
        if (argument == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function argument cannot be null"
            )
        );
        }

        arguments.push_back(
            checkExpression(
                *argument
            )
        );
    }

    bool isLocalFunctionVariable = false;

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                expression.callee.get()
            )
    ) {
        for (
            auto scope = scopes.rbegin();
            scope != scopes.rend();
            ++scope
        ) {
            if (
                scope->find(identifier->name) !=
                scope->end()
            ) {
                isLocalFunctionVariable = true;
                break;
            }
        }
    }

    if (!isLocalFunctionVariable) {
        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    expression.callee.get()
                )
        ) {
            if (binaryModuleGraph != nullptr) {
                for (
                    const auto& [modulePath, binaryModule] :
                    *binaryModuleGraph
                ) {
                    (void)modulePath;

                    if (
                        !currentImports.contains(
                            binaryModule.moduleName
                        )
                    ) {
                        continue;
                    }

                    bool hasMatchingFunction = false;

                    for (
                        const ::FunctionInfo& candidate :
                        binaryModule.functions
                    ) {
                        if (
                            candidate.name != identifier->name ||
                            candidate.parameterTypes.size() !=
                                arguments.size()
                        ) {
                            continue;
                        }

                        bool matches = true;

                        for (
                            std::size_t i = 0;
                            i < arguments.size();
                            ++i
                        ) {
                            if (
                                !isAssignable(
                                    candidate.parameterTypes[i],
                                    arguments[i]
                                )
                            ) {
                                matches = false;
                                break;
                            }
                        }

                        if (matches) {
                            hasMatchingFunction = true;
                            break;
                        }
                    }

                    if (hasMatchingFunction) {
                        if (
                            !expression.typeArguments.empty()
                        ) {
                            throw CompilerError(
                                DiagnosticKind::TypeMismatch,
                                0,
                                0,
                                std::string("Type error: ") + (
                                    "Generic calls to binary modules are not supported"
                                )
                            );
                        }

                        const ::FunctionInfo& binaryFunction =
                            resolveBinaryFunction(
                                identifier->name,
                                arguments,
                                binaryModule.moduleName
                            );

                        if (
                            !binaryFunction.hasReturnType &&
                            !binaryFunction.isAsync
                        ) {
                            throw CompilerError(
                                DiagnosticKind::TypeMismatch,
                                0,
                                0,
                                std::string("Type error: ") + (
                                    "Function '" +
                                    binaryFunction.name +
                                    "' has no return type and cannot be used as an expression"
                                )
                            );
                        }

                        return {
                            makeCallResultType(
                                binaryFunction.isAsync,
                                binaryFunction.hasReturnType,
                                binaryFunction.returnType
                            ),
                            false,
                            std::nullopt
                        };
                    }
                }
            }

            const FunctionDeclaration& function =
                resolveFunction(
                    identifier->name,
                    arguments,
                    expression.typeArguments
                );

            if (
                !expression.typeArguments.empty()
            ) {
                if (
                    function.genericParameters.size() !=
                    expression.typeArguments.size()
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Wrong number of type arguments for function '" +
                            function.name +
                            "'"
                        )
                    );
                }

                for (
                    const Type& typeArgument :
                    expression.typeArguments
                ) {
                    validateType(
                        typeArgument
                    );
                }
            }
            else if (
                !function.genericParameters.empty()
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Generic function '" +
                        function.name +
                        "' requires explicit type arguments"
                    )
                );
            }

            if (
                !function.hasReturnType &&
                !function.isAsync
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Function '" +
                        function.name +
                        "' has no return type and cannot be used as an expression"
                    )
                );
            }

            Type returnType =
                function.returnType;

            if (
                !expression.typeArguments.empty()
            ) {
                std::unordered_map<
                    std::string,
                    Type
                > substitutions;

                for (
                    std::size_t i = 0;
                    i < function.genericParameters.size();
                    ++i
                ) {
                    substitutions.emplace(
                        function.genericParameters[i].name,
                        resolveType(
                            expression.typeArguments[i]
                        )
                    );
                }

                std::function<void(Type&)> substitute =
                    [&](Type& type) {
                        std::string genericName;

                        if (
                            type.isGenericParameter
                        ) {
                            genericName =
                                !type.genericParameterName.empty()
                                    ? type.genericParameterName
                                    : type.className;
                        }
                        else if (
                            type.valueType ==
                                ValueType::Object &&
                            !type.isArray
                        ) {
                            genericName =
                                type.className;
                        }

                        if (
                            !genericName.empty()
                        ) {
                            const auto substitution =
                                substitutions.find(
                                    genericName
                                );

                            if (
                                substitution !=
                                substitutions.end()
                            ) {
                                Type replacement =
                                    substitution->second;

                                replacement.nullable =
                                    replacement.nullable ||
                                    type.nullable;

                                type =
                                    replacement;

                                return;
                            }
                        }

                        if (
                            type.isArray &&
                            type.elementType != nullptr
                        ) {
                            substitute(
                                *type.elementType
                            );

                            type.valueType =
                                type.elementType->valueType;

                            type.className =
                                type.elementType->className;

                            type.genericArguments =
                                type.elementType->genericArguments;
                        }

                        for (
                            Type& genericArgument :
                            type.genericArguments
                        ) {
                            substitute(
                                genericArgument
                            );
                        }
                    };

                substitute(
                    returnType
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

    if (
        const auto* memberAccess =
            dynamic_cast<const MemberAccessExpression*>(
                expression.callee.get()
            )
    ) {
        if (memberAccess->object == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Method call requires an object"
            )
        );
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    memberAccess->object.get()
                )
        ) {
            bool isShadowed = false;

            for (
                auto scope = scopes.rbegin();
                scope != scopes.rend();
                ++scope
            ) {
                if (
                    scope->find(identifier->name) !=
                    scope->end()
                ) {
                    isShadowed = true;
                    break;
                }
            }

            if (
                !isShadowed &&
                currentClass != nullptr
            ) {
                for (
                    const auto& field :
                    currentClass->fields
                ) {
                    if (
                        field != nullptr &&
                        field->name == identifier->name
                    ) {
                        isShadowed = true;
                        break;
                    }
                }
            }

            if (
                !isShadowed &&
                currentEnum != nullptr
            ) {
                for (
                    const EnumConstant& constant :
                    currentEnum->constants
                ) {
                    if (
                        constant.name == identifier->name
                    ) {
                        isShadowed = true;
                        break;
                    }
                }
            }

            if (
                !isShadowed &&
                globalVariables.find(identifier->name) !=
                    globalVariables.end()
            ) {
                isShadowed = true;
            }

            if (
                !isShadowed &&
                currentImportAliases.find(identifier->name) !=
                    currentImportAliases.end()
            ) {
                isShadowed = true;
            }

            const auto enumIt =
                enums.find(identifier->name);

            if (
                !isShadowed &&
                enumIt != enums.end()
            ) {
                const EnumInfo& enumInfo =
                    lookupEnumInfo(
                        identifier->name
                    );

                if (
                    enumInfo.declaration == nullptr
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Enum constructors from binary modules "
                        "are not supported here"
                    );
                }

                const EnumDeclaration& declaration =
                    *enumInfo.declaration;

                const EnumConstant& constant =
                    lookupEnumConstant(
                        declaration,
                        memberAccess->member
                    );

                if (
                    constant.hasNumericValue
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Numeric enum constant '" +
                            declaration.name +
                            "." +
                            constant.name +
                            "' cannot be called"
                    );
                }

                if (
                    !expression.typeArguments.empty()
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Enum constructors do not support "
                        "type arguments"
                    );
                }

                if (
                    declaration.constructor == nullptr
                ) {
                    if (!arguments.empty()) {
                        throw CompilerError(
                            DiagnosticKind::TypeMismatch,
                            0,
                            0,
                            "Type error: Enum '" +
                                declaration.name +
                                "' has no constructor"
                        );
                    }
                }
                else {
                    const FunctionDeclaration& constructor =
                        *declaration.constructor;

                    if (
                        constructor.parameters.size() !=
                        expression.arguments.size()
                    ) {
                        throw CompilerError(
                            DiagnosticKind::TypeMismatch,
                            0,
                            0,
                            "Type error: Wrong enum constructor argument count"
                        );
                    }

                    for (
                        std::size_t i = 0;
                        i < expression.arguments.size();
                        ++i
                    ) {
                        const ExpressionInfo argument =
                            checkExpression(
                                *expression.arguments[i],
                                &constructor.parameters[i].type
                            );

                        if (
                            !isAssignable(
                                constructor.parameters[i].type,
                                argument
                            )
                        ) {
                            throw CompilerError(
                                DiagnosticKind::TypeMismatch,
                                0,
                                0,
                                "Type error: Invalid enum constructor argument"
                            );
                        }
                    }
                }

                Type resultType;

                resultType.valueType =
                    ValueType::Object;

                resultType.nullable =
                    false;

                resultType.isArray =
                    false;

                resultType.className =
                    declaration.name;

                return {
                    resultType,
                    false,
                    std::nullopt
                };
            }
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    memberAccess->object.get()
                )
        ) {
            bool isLocalVariable = false;

            for (
                auto scope = scopes.rbegin();
                scope != scopes.rend();
                ++scope
            ) {
                if (
                    scope->find(identifier->name) !=
                    scope->end()
                ) {
                    isLocalVariable = true;
                    break;
                }
            }

            const auto module =
                currentImportAliases.find(
                    identifier->name
                );

            if (
                module != currentImportAliases.end() &&
                !isLocalVariable
            ) {
                bool isBinaryModule = false;

                if (binaryModuleGraph != nullptr) {
                    for (
                        const auto& [modulePath, binaryModule] :
                        *binaryModuleGraph
                    ) {
                        (void)modulePath;

                        if (
                            binaryModule.moduleName ==
                            module->second
                        ) {
                            isBinaryModule = true;
                            break;
                        }
                    }
                }

                if (isBinaryModule) {
                    const ::FunctionInfo& function =
                        resolveBinaryFunction(
                            memberAccess->member,
                            arguments,
                            module->second
                        );

                    if (
                        !function.hasReturnType &&
                        !function.isAsync
                    ) {
                        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function '" +
                            function.name +
                            "' has no return type and cannot be used as an expression"
            )
        );
                    }

                    return {
                        makeCallResultType(
                            function.isAsync,
                            function.hasReturnType,
                            function.returnType
                        ),
                        false,
                        std::nullopt
                    };
                }

                const FunctionDeclaration& function =
                    resolveFunction(
                        memberAccess->member,
                        arguments,
                        expression.typeArguments,
                        module->second
                    );

                if (
                    !expression.typeArguments.empty()
                ) {
                    if (
                        function.genericParameters.size() !=
                        expression.typeArguments.size()
                    ) {
                        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Wrong number of type arguments for function '" +
                            function.name +
                            "'"
            )
        );
                    }

                    for (
                        const Type& typeArgument :
                        expression.typeArguments
                    ) {
                        validateType(
                            typeArgument
                        );
                    }
                }
                else if (
                    !function.genericParameters.empty()
                ) {
                    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Generic function '" +
                        function.name +
                        "' requires explicit type arguments"
            )
        );
                }

                if (
                    !function.hasReturnType &&
                    !function.isAsync
                ) {
                    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function '" +
                        function.name +
                        "' has no return type and cannot be used as an expression"
            )
        );
                }

                Type returnType =
                    function.returnType;

                if (
                    !expression.typeArguments.empty()
                ) {
                    std::unordered_map<
                        std::string,
                        Type
                    > substitutions;

                    for (
                        std::size_t i = 0;
                        i < function.genericParameters.size();
                        ++i
                    ) {
                        substitutions.emplace(
                            function.genericParameters[i].name,
                            resolveType(
                                expression.typeArguments[i]
                            )
                        );
                    }

                    std::function<void(Type&)> substitute =
                        [&](Type& type) {
                            std::string genericName;

                            if (
                                type.isGenericParameter
                            ) {
                                genericName =
                                    !type.genericParameterName.empty()
                                        ? type.genericParameterName
                                        : type.className;
                            }
                            else if (
                                type.valueType ==
                                    ValueType::Object &&
                                !type.isArray
                            ) {
                                genericName =
                                    type.className;
                            }

                            if (
                                !genericName.empty()
                            ) {
                                const auto substitution =
                                    substitutions.find(
                                        genericName
                                    );

                                if (
                                    substitution !=
                                    substitutions.end()
                                ) {
                                    Type replacement =
                                        substitution->second;

                                    replacement.nullable =
                                        replacement.nullable ||
                                        type.nullable;

                                    type =
                                        replacement;

                                    return;
                                }
                            }

                            if (
                                type.isArray &&
                                type.elementType != nullptr
                            ) {
                                substitute(
                                    *type.elementType
                                );

                                type.valueType =
                                    type.elementType->valueType;

                                type.className =
                                    type.elementType->className;

                                type.genericArguments =
                                    type.elementType->genericArguments;
                            }

                            for (
                                Type& genericArgument :
                                type.genericArguments
                            ) {
                                substitute(
                                    genericArgument
                                );
                            }
                        };

                    substitute(
                        returnType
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

        const ExpressionInfo object =
            checkExpression(
                *memberAccess->object
            );

        if (object.isNullLiteral) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot call method '" +
                memberAccess->member +
                "' on null"
            )
        );
        }

        if (
            object.type.valueType !=
            ValueType::Object ||
            object.type.isArray
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Method call requires an object, got " +
                typeName(object.type)
            )
        );
        }

        if (object.type.nullable) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Cannot call method '" +
                memberAccess->member +
                "' on nullable object type " +
                typeName(object.type)
            )
        );
        }

        Type receiverType =
            resolveType(
                object.type
            );

        if (receiverType.isGenericParameter) {
            const ClassDeclaration& objectClass =
                lookupClass(
                    "Object"
                );

            const FunctionDeclaration& method =
                resolveMethod(
                    objectClass,
                    receiverType,
                    memberAccess->member,
                    arguments,
                    {}
                );

            if (!method.hasReturnType && !method.isAsync) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Method '" + method.name +
                    "' has no return type and cannot be used as an expression"
            )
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
            enums.find(
                receiverType.className
            ) != enums.end()
        ) {
            const EnumInfo& enumInfo =
                lookupEnumInfo(
                    receiverType.className
                );

            if (enumInfo.declaration != nullptr) {
                resolveEnumMethod(
                    *enumInfo.declaration,
                    memberAccess->member,
                    arguments
                );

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
                enumInfo.binaryDeclaration != nullptr
            ) {
                const BinaryMethodResolution method =
                    resolveBinaryEnumMethod(
                        *enumInfo.binaryDeclaration,
                        memberAccess->member,
                        arguments
                    );

                if (
                    !method.function->hasReturnType &&
                    !method.function->isAsync
                ) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        "Type error: Method '" +
                            method.function->name +
                            "' has no return type and cannot be used as an expression"
                    );
                }

                return {
                    makeCallResultType(
                        method.function->isAsync,
                        method.function->hasReturnType,
                        method.function->returnType
                    ),
                    false,
                    std::nullopt
                };
            }

            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Type error: Invalid enum declaration: " +
                    receiverType.className
            );
        }

        const CustomPrimitiveInfo* customPrimitive =
            lookupCustomPrimitive(
                receiverType.className
            );

        if (customPrimitive != nullptr) {
            if (!expression.typeArguments.empty()) {
                error(
                    "Custom primitive methods do not support explicit type arguments"
                );
            }

            const FunctionDeclaration& method =
                resolveCustomPrimitiveMethod(
                    *customPrimitive,
                    memberAccess->member,
                    arguments
                );

            if (
                !method.hasReturnType &&
                !method.isAsync
            ) {
                error(
                    "Method '" + method.name +
                    "' has no return type and cannot be used as an expression"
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

        bool hasGenericSourceDeclaration = false;

        const auto sourceClassesIt =
            classes.find(
                receiverType.className
            );

        if (
            sourceClassesIt != classes.end()
        ) {
            for (
                const ClassInfo& classInfo :
                sourceClassesIt->second
            ) {
                if (
                    classInfo.declaration != nullptr &&
                    !classInfo.declaration->genericParameters.empty()
                ) {
                    hasGenericSourceDeclaration = true;
                    break;
                }
            }
        }

        BinaryMethodResolution importedMethod;

        if (!hasGenericSourceDeclaration) {
            importedMethod =
                resolveBinaryMethod(
                    receiverType.className,
                    memberAccess->member,
                    arguments
                );
        }

        if (importedMethod.module != nullptr) {
            if (!expression.typeArguments.empty()) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Generic methods in binary classes are not supported"
                );
            }

            const ::FunctionInfo& method =
                *importedMethod.function;

            if (!method.hasReturnType && !method.isAsync) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Method '" +
                        method.name +
                        "' has no return type and cannot be used as an expression"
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

        const ClassDeclaration& classDeclaration =
            lookupClass(
                receiverType.className
            );

        const FunctionDeclaration& method =
            resolveMethod(
                classDeclaration,
                receiverType,
                memberAccess->member,
                arguments,
                expression.typeArguments
            );

        if (
            !method.hasReturnType &&
            !method.isAsync
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Method '" +
                method.name +
                "' has no return type and cannot be used as an expression"
            )
        );
        }

        Type returnType =
            substituteClassGenericType(
                method.returnType,
                classDeclaration,
                receiverType
            );

        if (!expression.typeArguments.empty()) {
            std::unordered_map<
                std::string,
                Type
            > substitutions;

            for (
                std::size_t i = 0;
                i < method.genericParameters.size();
                ++i
            ) {
                substitutions.emplace(
                    method.genericParameters[i].name,
                    resolveType(
                        expression.typeArguments[i]
                    )
                );
            }

            std::function<void(Type&)> substitute =
                [&](Type& type) {
                    std::string genericName;

                    if (type.isGenericParameter) {
                        genericName =
                            !type.genericParameterName.empty()
                                ? type.genericParameterName
                                : type.className;
                    }
                    else if (
                        type.valueType == ValueType::Object &&
                        !type.isArray
                    ) {
                        genericName = type.className;
                    }

                    if (!genericName.empty()) {
                        const auto substitution =
                            substitutions.find(genericName);

                        if (substitution != substitutions.end()) {
                            Type replacement =
                                substitution->second;

                            replacement.nullable =
                                replacement.nullable ||
                                type.nullable;

                            type = replacement;
                            return;
                        }
                    }

                    if (
                        type.isArray &&
                        type.elementType != nullptr
                    ) {
                        substitute(*type.elementType);

                        type.valueType =
                            type.elementType->valueType;

                        type.className =
                            type.elementType->className;

                        type.genericArguments =
                            type.elementType->genericArguments;

                        type.isGenericParameter =
                            type.elementType->isGenericParameter;

                        type.genericParameterName =
                            type.elementType->genericParameterName;
                    }

                    for (Type& argument : type.genericArguments) {
                        substitute(argument);
                    }
                };

            substitute(returnType);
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
        const auto* classMethod =
            dynamic_cast<const ClassMethodExpression*>(
                expression.callee.get()
            )
    ) {
        const FunctionDeclaration& method =
            resolveClassMethod(
                *classMethod,
                arguments,
                expression.typeArguments
            );

        if (
            !method.hasReturnType &&
            !method.isAsync
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Method '" +
                method.name +
                "' has no return type and cannot be used as an expression"
            )
        );
        }

        Type returnType =
            method.returnType;

        if (
            !expression.typeArguments.empty()
        ) {
            if (
                method.genericParameters.size() !=
                expression.typeArguments.size()
            ) {
                throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Wrong number of type arguments for method '" +
                    method.name +
                    "'"
            )
        );
            }

            for (
                const Type& typeArgument :
                expression.typeArguments
            ) {
                validateType(
                    typeArgument
                );
            }

            std::unordered_map<
                std::string,
                Type
            > substitutions;

            for (
                std::size_t i = 0;
                i < method.genericParameters.size();
                ++i
            ) {
                substitutions.emplace(
                    method.genericParameters[i].name,
                    resolveType(
                        expression.typeArguments[i]
                    )
                );
            }

            std::function<void(Type&)> substitute =
                [&](Type& type) {
                    std::string genericName;

                    if (
                        type.isGenericParameter
                    ) {
                        genericName =
                            !type.genericParameterName.empty()
                                ? type.genericParameterName
                                : type.className;
                    }
                    else if (
                        type.valueType ==
                            ValueType::Object &&
                        !type.isArray
                    ) {
                        genericName =
                            type.className;
                    }

                    if (
                        !genericName.empty()
                    ) {
                        const auto substitution =
                            substitutions.find(
                                genericName
                            );

                        if (
                            substitution !=
                            substitutions.end()
                        ) {
                            Type replacement =
                                substitution->second;

                            replacement.nullable =
                                replacement.nullable ||
                                type.nullable;

                            type =
                                replacement;

                            return;
                        }
                    }

                    if (
                        type.isArray &&
                        type.elementType != nullptr
                    ) {
                        substitute(
                            *type.elementType
                        );

                        type.valueType =
                            type.elementType->valueType;

                        type.className =
                            type.elementType->className;

                        type.genericArguments =
                            type.elementType->genericArguments;
                    }

                    for (
                        Type& genericArgument :
                        type.genericArguments
                    ) {
                        substitute(
                            genericArgument
                        );
                    }
                };

            substitute(
                returnType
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

    if (expression.callee == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Function call requires a callee"
        );
    }

    const ExpressionInfo callee =
        checkExpression(
            *expression.callee
        );

    if (!callee.type.isFunction) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Expression of type " +
                typeName(callee.type) +
                " is not callable"
        );
    }

    if (
        callee.type.parameterTypes.size() !=
        arguments.size()
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Function expects " +
                std::to_string(
                    callee.type.parameterTypes.size()
                ) +
                " arguments, got " +
                std::to_string(arguments.size())
        );
    }

    for (
        std::size_t i = 0;
        i < arguments.size();
        ++i
    ) {
        if (
            !isAssignable(
                callee.type.parameterTypes[i],
                arguments[i]
            )
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Type error: Argument " +
                    std::to_string(i + 1) +
                    " has type " +
                    typeName(arguments[i].type) +
                    ", expected " +
                    typeName(callee.type.parameterTypes[i])
            );
        }
    }

    if (
        callee.type.returnType == nullptr &&
        !callee.type.isAsyncFunction
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Function has no return type and cannot be used as an expression"
        );
    }

    const Type returnType =
        callee.type.returnType != nullptr
            ? *callee.type.returnType
            : Type{};

    return {
        makeCallResultType(
            callee.type.isAsyncFunction,
            callee.type.returnType != nullptr,
            returnType
        ),
        false,
        std::nullopt
    };
}

TypeChecker::BinaryMethodResolution
TypeChecker::resolveBinaryMethod(
    const std::string& className,
    const std::string& methodName,
    const std::vector<ExpressionInfo>& arguments
) const {
    BinaryMethodResolution result;

    if (binaryModuleGraph == nullptr) {
        return result;
    }

    std::vector<const ::ClassInfo*> hierarchy;

    for (const auto& [modulePath, module] : *binaryModuleGraph) {
        (void)modulePath;

        std::vector<const ::ClassInfo*> candidateHierarchy =
            findBinaryClassHierarchy(
                module,
                className
            );

        if (candidateHierarchy.empty()) {
            continue;
        }

        if (result.module != nullptr) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Type error: Ambiguous imported class '" +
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

    for (const ::ClassInfo* classInfo : hierarchy) {
        bool declaresMethod = false;

        const ::FunctionInfo* levelSelected = nullptr;

        int bestScore = std::numeric_limits<int>::max();

        for (const ::FunctionInfo& function : result.module->functions) {
            if (
                !canAccessBinaryFunction(
                    function,
                    *result.module
                )
            ) {
    continue;
}
            if (
                function.ownerClass != classInfo->name ||
                function.name != methodName ||
                function.isConstructor
            ) {
                continue;
            }

            declaresMethod = true;

            if (
                function.parameterTypes.size() !=
                arguments.size() + 1
            ) {
                continue;
            }

            int score = 0;
            bool matches = true;

            for (std::size_t i = 0; i < arguments.size(); ++i) {
                const Type& target =
                    function.parameterTypes[i + 1];

                const ExpressionInfo& argument =
                    arguments[i];

                if (!isAssignable(target, argument)) {
                    matches = false;
                    break;
                }

                if (argument.isNullLiteral) {
                    ++score;
                    continue;
                }

                if (sameType(target, argument.type)) {
                    continue;
                }

                ++score;
            }

            if (!matches) {
                continue;
            }

            if (score < bestScore) {
                bestScore = score;
                levelSelected = &function;
                continue;
            }

            if (score == bestScore) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: Ambiguous call to binary method '" +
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
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: No matching binary method '" +
                className +
                "." +
                methodName +
                "'"
        );
    }

    result.function = selected;

    return result;
}

TypeChecker::BinaryMethodResolution
TypeChecker::resolveBinaryEnumMethod(
    const ::EnumInfo& enumInfo,
    const std::string& methodName,
    const std::vector<ExpressionInfo>& arguments
) const {
    BinaryMethodResolution result;

    if (binaryModuleGraph == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Binary module graph is not available"
        );
    }

    for (
        const auto& [modulePath, module] :
        *binaryModuleGraph
    ) {
        (void)modulePath;

        bool enumFound = false;

        for (
            const ::EnumInfo& candidate :
            module.enums
        ) {
            if (&candidate == &enumInfo) {
                enumFound = true;
                break;
            }
        }

        if (enumFound) {
            result.module = &module;
            break;
        }
    }

    if (result.module == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: Binary metadata for enum '" +
                enumInfo.name +
                "' was not found"
        );
    }

    const ::FunctionInfo* selected = nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const ::FunctionInfo& function :
        result.module->functions
    ) {
        if (
            function.ownerClass != enumInfo.name ||
            function.name != methodName ||
            function.isConstructor
        ) {
            continue;
        }

        if (
            !canAccessBinaryFunction(
                function,
                *result.module
            )
        ) {
            continue;
        }

        if (
            function.parameterTypes.size() !=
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
                function.parameterTypes[i + 1];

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

            if (argument.isNullLiteral) {
                ++score;
                continue;
            }

            if (!sameType(target, argument.type)) {
                ++score;
            }
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            bestScore = score;
            selected = &function;
            continue;
        }

        if (score == bestScore) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                "Type error: Ambiguous call to binary enum method '" +
                    enumInfo.name +
                    "." +
                    methodName +
                    "'"
            );
        }
    }

    if (selected == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Type error: No matching binary enum method '" +
                enumInfo.name +
                "." +
                methodName +
                "'"
        );
    }

    result.function = selected;

    return result;
}

const ::FunctionInfo& TypeChecker::resolveBinaryFunction(
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments,
    const std::string& moduleName
) const {
    if (binaryModuleGraph == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Binary module graph is not available"
            )
        );
    }

    for (
        const auto& [modulePath, module] :
        *binaryModuleGraph
    ) {
        (void)modulePath;

        if (
            module.moduleName !=
            moduleName
        ) {
            continue;
        }

        const ::FunctionInfo* selected =
            nullptr;

        int bestScore =
            std::numeric_limits<int>::max();

        bool ambiguous = false;

        for (
            const ::FunctionInfo& function :
            module.functions
        ) {
            if (
                function.name !=
                name
            ) {
                continue;
            }

            if (
                !canAccessBinaryFunction(
                    function,
                    module
                )
            ) {
                continue;
            }

            if (
                function.ownerClass.size() != 0 ||
                function.isConstructor
            ) {
                continue;
            }

            if (
                function.parameterTypes.size() !=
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
                    function.parameterTypes[i];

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
                    &function;

                bestScore =
                    score;

                ambiguous = false;
                continue;
            }

            if (
                score == bestScore
            ) {
                ambiguous = true;
            }
        }

        if (ambiguous) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous call to overloaded function '" +
                    name +
                    "' in module '" +
                    moduleName +
                    "'"
                )
            );
        }

        if (selected != nullptr) {
            return *selected;
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible function '" +
                name +
                "' in module '" +
                moduleName +
                "'"
            )
        );
    }

    throw CompilerError(
        DiagnosticKind::TypeMismatch,
        0,
        0,
        std::string("Type error: ") + (
            "Binary module not found: " +
            moduleName
        )
    );
}

const FunctionDeclaration& TypeChecker::resolveFunction(
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments,
    const std::string& moduleName
) const {
    const auto it =
        functions.find(name);

    if (
        it == functions.end()
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown function: " +
            name
            )
        );
    }

    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    bool ambiguous = false;

    for (
        const FunctionInfo& info :
        it->second
    ) {
        const FunctionDeclaration* function =
            info.declaration;

        if (
            function == nullptr
        ) {
            continue;
        }

        if (
            !moduleName.empty() &&
            info.location.moduleName !=
                moduleName
        ) {
            continue;
        }

        if (
            moduleName.empty() &&
            info.location.moduleName != currentModuleName &&
            !currentImports.contains(
                info.location.moduleName
            )
        ) {
            continue;
        }

        const bool accessible =
            canAccess(
                function->visibility,
                info.location.packageName,
                info.location.moduleName,
                nullptr
            );

        if (
            !accessible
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

        std::unordered_map<
            std::string,
            Type
        > substitutions;

        for (
            std::size_t i = 0;
            i < function->genericParameters.size();
            ++i
        ) {
            const Type resolvedTypeArgument =
                resolveType(
                    typeArguments[i]
                );

            validateType(
                resolvedTypeArgument
            );

            substitutions.emplace(
                function->genericParameters[i].name,
                resolvedTypeArgument
            );
        }

        std::function<Type(const Type&)> substitute;

        substitute =
            [&](const Type& type) -> Type {
                Type result =
                    type;

                std::string genericName;

                if (
                    result.isGenericParameter
                ) {
                    genericName =
                        !result.genericParameterName.empty()
                            ? result.genericParameterName
                            : result.className;
                }
                else if (
                    result.valueType ==
                        ValueType::Object &&
                    !result.isArray
                ) {
                    genericName =
                        result.className;
                }

                if (
                    !genericName.empty()
                ) {
                    const auto substitution =
                        substitutions.find(
                            genericName
                        );

                    if (
                        substitution !=
                        substitutions.end()
                    ) {
                        Type substitutedType =
                            substitution->second;

                        substitutedType.nullable =
                            substitutedType.nullable ||
                            result.nullable;

                        return substitutedType;
                    }
                }

                if (
                    result.isArray &&
                    result.elementType != nullptr
                ) {
                    result.elementType =
                        std::make_shared<Type>(
                            substitute(
                                *result.elementType
                            )
                        );
                }

                for (
                    Type& genericArgument :
                    result.genericArguments
                ) {
                    genericArgument =
                        substitute(
                            genericArgument
                        );
                }

                return result;
            };

        int score =
            0;

        bool matches =
            true;

        for (
            std::size_t i = 0;
            i < function->parameters.size();
            ++i
        ) {
            const Type parameterType =
                substitute(
                    function->parameters[i].type
                );

            const ExpressionInfo& argument =
                arguments[i];

            const bool assignable =
                isAssignable(
                    parameterType,
                    argument
                );

            if (
                !assignable
            ) {
                matches =
                    false;

                break;
            }

            const bool exactType =
                sameType(
                    parameterType,
                    argument.type
                );

            if (
                exactType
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
                parameterType.valueType ==
                    ValueType::Byte &&
                !parameterType.nullable &&
                !parameterType.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value()
            ) {
                ++score;

                continue;
            }

            ++score;
        }

        if (
            !matches
        ) {
            continue;
        }

        if (
            score <
            bestScore
        ) {
            bestScore =
                score;

            selected =
                function;

            ambiguous = false;
            continue;
        }

        if (
            score ==
            bestScore
        ) {
            ambiguous = true;
        }
    }

    if (ambiguous) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Ambiguous call to overloaded function '" +
                name +
                "'"
            )
        );
    }

    if (
        selected == nullptr
    ) {
        if (
            moduleName.empty()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible matching overload for function '" +
                name +
                "'"
            )
        );
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible matching overload for function '" +
            name +
            "' in module '" +
            moduleName +
            "'"
            )
        );
    }

    return *selected;
}

const FunctionDeclaration&
TypeChecker::resolveMethod(
    const ClassDeclaration& classDeclaration,
    const Type& objectType,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments
) const {
    std::vector<const FunctionDeclaration*> methods;

    for (
        const std::unique_ptr<FunctionDeclaration>& method :
        classDeclaration.methods
    ) {
        if (
            method->name == name
        ) {
            methods.push_back(
                method.get()
            );
        }
    }

    if (methods.empty()) {
        if (classDeclaration.hasBaseClass) {
            const ClassDeclaration& baseClass =
                lookupBaseClass(
                    classDeclaration
                );

            return resolveMethod(
                baseClass,
                objectType,
                name,
                arguments,
                typeArguments
            );
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown method '" +
                classDeclaration.name +
                "." +
                name +
                "'"
            )
        );
    }

    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const FunctionDeclaration* method :
        methods
    ) {
        if (
            !canAccess(
                method->visibility,
                currentPackageName,
                currentModuleName,
                &classDeclaration
            )
        ) {
            continue;
        }

        if (
            method->parameters.size() !=
                arguments.size() ||
            method->genericParameters.size() !=
                typeArguments.size()
        ) {
            continue;
        }

        std::unordered_map<
            std::string,
            Type
        > substitutions;

        for (
            std::size_t i = 0;
            i < method->genericParameters.size();
            ++i
        ) {
            const Type resolvedTypeArgument =
                resolveType(
                    typeArguments[i]
                );

            validateType(
                resolvedTypeArgument
            );

            substitutions.emplace(
                method->genericParameters[i].name,
                resolvedTypeArgument
            );
        }

        std::function<Type(const Type&)> substitute;

        substitute =
            [&](
                const Type& type
            ) -> Type {
                Type result =
                    substituteClassGenericType(
                        type,
                        classDeclaration,
                        objectType
                    );

                std::string genericName;

                if (
                    result.isGenericParameter
                ) {
                    genericName =
                        !result.genericParameterName.empty()
                            ? result.genericParameterName
                            : result.className;
                }
                else if (
                    result.valueType ==
                        ValueType::Object &&
                    !result.isArray
                ) {
                    genericName =
                        result.className;
                }

                if (
                    !genericName.empty()
                ) {
                    const auto substitution =
                        substitutions.find(
                            genericName
                        );

                    if (
                        substitution !=
                        substitutions.end()
                    ) {
                        Type substitutedType =
                            substitution->second;

                        substitutedType.nullable =
                            substitutedType.nullable ||
                            result.nullable;

                        return substitutedType;
                    }
                }

                if (
                    result.isArray &&
                    result.elementType != nullptr
                ) {
                    result.elementType =
                        std::make_shared<Type>(
                            substitute(
                                *result.elementType
                            )
                        );
                }

                for (
                    Type& genericArgument :
                    result.genericArguments
                ) {
                    genericArgument =
                        substitute(
                            genericArgument
                        );
                }

                return result;
            };

        int score = 0;
        bool matches = true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type parameterType =
                substitute(
                    method->parameters[i].type
                );

            const ExpressionInfo& argument =
                arguments[i];

            if (
                !isAssignable(
                    parameterType,
                    argument
                )
            ) {
                matches = false;
                break;
            }

            if (
                sameType(
                    parameterType,
                    argument.type
                )
            ) {
                continue;
            }

            if (argument.isNullLiteral) {
                ++score;
                continue;
            }

            if (
                parameterType.valueType ==
                    ValueType::Byte &&
                !parameterType.nullable &&
                !parameterType.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value()
            ) {
                ++score;
                continue;
            }

            ++score;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            bestScore = score;
            selected = method;
            continue;
        }

        if (score == bestScore) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous call to overloaded method '" +
                    classDeclaration.name +
                    "." +
                    name +
                    "'"
                )
            );
        }
    }

    if (selected == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible matching overload for method '" +
                classDeclaration.name +
                "." +
                name +
                "'"
            )
        );
    }

    return *selected;
}

const FunctionDeclaration&
TypeChecker::resolveClassMethod(
    const ClassMethodExpression& expression,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments
) const {
    if (
        currentClass == nullptr
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class-qualified method call is only allowed inside a class"
            )
        );
    }

    const ClassDeclaration& targetClass =
        lookupClass(
            expression.className
        );

    const ClassDeclaration* current =
        currentClass;

    bool isAncestor =
        false;

    while (
        current != nullptr
    ) {
        if (
            current == &targetClass
        ) {
            isAncestor =
                true;
            break;
        }

        if (
            !current->hasBaseClass
        ) {
            break;
        }

        current =
            &lookupBaseClass(
                *current
            );
    }

    if (!isAncestor) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class '" +
            expression.className +
            "' is not the current class or an ancestor of '" +
            currentClass->name +
            "'"
            )
        );
    }

    const FunctionDeclaration* selected =
        nullptr;

    for (
        const std::unique_ptr<FunctionDeclaration>& method :
        targetClass.methods
    ) {
        if (
            method->name !=
            expression.method
        ) {
            continue;
        }

        if (
            method->parameters.size() !=
            arguments.size()
        ) {
            continue;
        }

        if (
            method->genericParameters.size() !=
            typeArguments.size()
        ) {
            continue;
        }

        for (
            const Type& typeArgument :
            typeArguments
        ) {
            validateType(typeArgument);
        }

        std::unordered_map<
            std::string,
            Type
        > substitutions;

        for (
            std::size_t i = 0;
            i < method->genericParameters.size();
            ++i
        ) {
            substitutions.emplace(
                method->genericParameters[i].name,
                typeArguments[i]
            );
        }

        std::function<Type(const Type&)> substitute;

        substitute =
            [&](
                const Type& type
            ) -> Type {
                Type result =
                    type;

                if (
                    result.isGenericParameter
                ) {
                    const auto substitution =
                        substitutions.find(
                            result.genericParameterName
                        );

                    if (
                        substitution !=
                        substitutions.end()
                    ) {
                        return substitution->second;
                    }

                    return result;
                }

                if (
                    result.valueType ==
                        ValueType::Object &&
                    !result.isArray
                ) {
                    const auto substitution =
                        substitutions.find(
                            result.className
                        );

                    if (
                        substitution !=
                        substitutions.end()
                    ) {
                        return substitution->second;
                    }
                }

                if (
                    result.elementType != nullptr
                ) {
                    result.elementType =
                        std::make_shared<Type>(
                            substitute(
                                *result.elementType
                            )
                        );
                }

                for (
                    Type& genericArgument :
                    result.genericArguments
                ) {
                    genericArgument =
                        substitute(
                            genericArgument
                        );
                }

                return result;
            };

        bool matches =
            true;

        for (
            std::size_t i = 0;
            i < arguments.size();
            ++i
        ) {
            const Type parameterType =
                substitute(
                    method->parameters[i].type
                );

            if (
                !isAssignable(
                    parameterType,
                    arguments[i]
                )
            ) {
                matches =
                    false;
                break;
            }
        }

        if (!matches) {
            continue;
        }

        if (
            selected != nullptr
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Ambiguous call to class-qualified method '" +
                targetClass.name +
                ":" +
                expression.method +
                "'"
            )
        );
        }

        selected =
            method.get();
    }

    if (
        selected == nullptr
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No matching method '" +
            targetClass.name +
            ":" +
            expression.method +
            "'"
            )
        );
    }

    return *selected;
}

const ConstructorDeclaration&
TypeChecker::resolveConstructor(
    const ClassDeclaration& classDeclaration,
    const std::vector<ExpressionInfo>& arguments,
    const std::vector<Type>& typeArguments
) const {
    const ConstructorDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const std::unique_ptr<ConstructorDeclaration>& constructor :
        classDeclaration.constructors
    ) {
        if (constructor == nullptr) {
            continue;
        }

        if (
            constructor->parameters.size() !=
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
            Type parameterType =
                constructor->parameters[i].type;

            std::function<void(Type&)> substitute =
                [&](Type& type) {
                    if (
                        type.isGenericParameter
                    ) {
                        const std::string genericName =
                            !type.genericParameterName.empty()
                                ? type.genericParameterName
                                : type.className;

                        for (
                            std::size_t j = 0;
                            j < classDeclaration.genericParameters.size();
                            ++j
                        ) {
                            if (
                                classDeclaration.genericParameters[j].name !=
                                genericName
                            ) {
                                continue;
                            }

                            if (
                                j >= typeArguments.size()
                            ) {
                                return;
                            }

                            Type result =
                                typeArguments[j];

                            result.nullable =
                                result.nullable ||
                                type.nullable;

                            type =
                                result;

                            return;
                        }

                        return;
                    }

                    if (
                        type.valueType ==
                            ValueType::Object &&
                        !type.isArray
                    ) {
                        for (
                            std::size_t j = 0;
                            j < classDeclaration.genericParameters.size();
                            ++j
                        ) {
                            if (
                                classDeclaration.genericParameters[j].name !=
                                type.className
                            ) {
                                continue;
                            }

                            if (
                                j >= typeArguments.size()
                            ) {
                                return;
                            }

                            Type result =
                                typeArguments[j];

                            result.nullable =
                                result.nullable ||
                                type.nullable;

                            type =
                                result;

                            return;
                        }
                    }

                    if (
                        type.isArray &&
                        type.elementType != nullptr
                    ) {
                        substitute(
                            *type.elementType
                        );

                        type.valueType =
                            type.elementType->valueType;

                        type.className =
                            type.elementType->className;

                        type.isGenericParameter =
                            false;

                        type.genericParameterName.clear();

                        type.genericArguments =
                            type.elementType->genericArguments;
                    }

                    for (
                        Type& genericArgument :
                        type.genericArguments
                    ) {
                        substitute(
                            genericArgument
                        );
                    }
                };

            substitute(
                parameterType
            );

            const ExpressionInfo& argument =
                arguments[i];

            if (
                !isAssignable(
                    parameterType,
                    argument
                )
            ) {
                matches = false;
                break;
            }

            if (
                sameType(
                    parameterType,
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
                parameterType.valueType ==
                    ValueType::Byte &&
                !parameterType.nullable &&
                !parameterType.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value()
            ) {
                ++score;
                continue;
            }

            ++score;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            bestScore =
                score;

            selected =
                constructor.get();

            continue;
        }

        if (score == bestScore) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Ambiguous constructor call for class '" +
                classDeclaration.name +
                "'"
            )
        );
        }
    }

    if (selected != nullptr) {
        return *selected;
    }

    if (classDeclaration.hasBaseClass) {
        const ClassDeclaration& baseClass =
            lookupBaseClass(
                classDeclaration
            );

        return resolveConstructor(
            baseClass,
            arguments,
            typeArguments
        );
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No matching constructor for class '" +
        classDeclaration.name +
        "'"
            )
        );
}

const FunctionDeclaration&
TypeChecker::resolveEnumMethod(
    const EnumDeclaration& enumDeclaration,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    std::vector<const FunctionDeclaration*> methods;

    for (
        const std::unique_ptr<FunctionDeclaration>& method :
        enumDeclaration.methods
    ) {
        if (
            method->name == name
        ) {
            methods.push_back(
                method.get()
            );
        }
    }

    if (methods.empty()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown method '" +
            enumDeclaration.name +
            "." +
            name +
            "'"
            )
        );
    }

    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const FunctionDeclaration* method :
        methods
    ) {
        if (
            !canAccessEnum(
                method->visibility,
                currentPackageName,
                currentModuleName,
                &enumDeclaration
            )
        ) {
            continue;
        }

        if (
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
            const Type& parameterType =
                method->parameters[i].type;

            const ExpressionInfo& argument =
                arguments[i];

            if (
                !isAssignable(
                    parameterType,
                    argument
                )
            ) {
                matches = false;
                break;
            }

            if (
                sameType(
                    parameterType,
                    argument.type
                )
            ) {
                continue;
            }

            if (argument.isNullLiteral) {
                ++score;
                continue;
            }

            if (
                parameterType.valueType ==
                    ValueType::Byte &&
                !parameterType.nullable &&
                !parameterType.isArray &&
                argument.type.valueType ==
                    ValueType::Int &&
                !argument.type.nullable &&
                !argument.type.isArray &&
                argument.integerLiteral.has_value()
            ) {
                ++score;
                continue;
            }

            ++score;
        }

        if (!matches) {
            continue;
        }

        if (score < bestScore) {
            bestScore = score;
            selected = method;
            continue;
        }

        if (score == bestScore) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Ambiguous call to overloaded enum method '" +
                enumDeclaration.name +
                "." +
                name +
                "'"
            )
        );
        }
    }

    if (selected == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible matching overload for enum method '" +
            enumDeclaration.name +
            "." +
            name +
            "'"
            )
        );
    }

    return *selected;
}

const VariableDeclaration&
TypeChecker::lookupField(
    const ClassDeclaration& classDeclaration,
    const std::string& name
) const {
    for (
        const std::unique_ptr<VariableDeclaration>& field :
        classDeclaration.fields
    ) {
        if (
            field->name != name
        ) {
            continue;
        }

        const auto locationIt =
            classLocations.find(&classDeclaration);

        const std::string& declarationPackage =
            locationIt != classLocations.end()
                ? locationIt->second.packageName
                : currentPackageName;

        const std::string& declarationModule =
            locationIt != classLocations.end()
                ? locationIt->second.moduleName
                : currentModuleName;

        if (
            !canAccess(
                field->visibility,
                declarationPackage,
                declarationModule,
                &classDeclaration
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Field '" +
                classDeclaration.name +
                "." +
                name +
                "' is not accessible"
            )
        );
        }

        return *field;
    }

    if (classDeclaration.hasBaseClass) {
        const ClassDeclaration& baseClass =
            lookupBaseClass(
                classDeclaration
            );

        return lookupField(
            baseClass,
            name
        );
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown field '" +
        classDeclaration.name +
        "." +
        name +
        "'"
            )
        );
}

const VariableDeclaration&
TypeChecker::lookupEnumField(
    const EnumDeclaration& enumDeclaration,
    const std::string& name
) const {
    for (
        const std::unique_ptr<VariableDeclaration>& field :
        enumDeclaration.fields
    ) {
        if (
            field->name != name
        ) {
            continue;
        }

        if (
            !canAccessEnum(
                field->visibility,
                currentPackageName,
                currentModuleName,
                &enumDeclaration
            )
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Field '" +
                enumDeclaration.name +
                "." +
                name +
                "' is not accessible"
            )
        );
        }

        return *field;
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown field '" +
        enumDeclaration.name +
        "." +
        name +
        "'"
            )
        );
}

const EnumConstant&
TypeChecker::lookupEnumConstant(
    const EnumDeclaration& enumDeclaration,
    const std::string& name
) const {
    for (
        const EnumConstant& constant :
        enumDeclaration.constants
    ) {
        if (
            constant.name ==
            name
        ) {
            return constant;
        }
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown enum constant '" +
        enumDeclaration.name +
        "." +
        name +
        "'"
            )
        );
}

const ClassDeclaration&
TypeChecker::lookupClass(
    const std::string& name
) const {

    const auto it =
        classes.find(name);

    if (it == classes.end()) {
        std::string debug =
            "Unknown class: " + name;

        if (currentClass != nullptr) {
            debug +=
                "\nCurrent class: " +
                currentClass->name;
        }

        if (currentFunction != nullptr) {
            debug +=
                "\nCurrent function: " +
                currentFunction->name;
        }

        debug += "\nClass generic parameters:";

        for (
            const std::string& parameter :
            currentClassGenericParameters
        ) {
            debug += " " + parameter;
        }

        debug += "\nFunction generic parameters:";

        for (
            const std::string& parameter :
            currentFunctionGenericParameters
        ) {
            debug += " " + parameter;
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                debug
            )
        );
    }

    const ClassDeclaration* selected =
        nullptr;

    for (
        const ClassInfo& info :
        it->second
    ) {
        if (info.declaration == nullptr) {
            continue;
        }

        if (
            !canAccess(
                info.declaration->visibility,
                info.location.packageName,
                info.location.moduleName,
                nullptr
            )
        ) {
            continue;
        }

        if (selected != nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Ambiguous class reference: " +
                name
            )
        );
        }

        selected =
            info.declaration;
    }

    // A public type can reach this module through another module's
    // signature (parse() returns TomlValue) without a direct import.
    if (selected == nullptr && it->second.size() == 1) {
        const ClassInfo& only = it->second.front();

        if (
            only.declaration != nullptr &&
            only.declaration->visibility == Visibility::Public
        ) {
            selected = only.declaration;
        }
    }

    if (selected == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible class: " +
            name
            )
        );
    }

    return *selected;
}

const TypeChecker::BinaryClassInfo*
TypeChecker::lookupBinaryClass(
    const std::string& name
) const {
    const auto it =
        binaryClasses.find(name);

    if (it == binaryClasses.end()) {
        return nullptr;
    }

    const BinaryClassInfo* selected =
        nullptr;

    for (
        const BinaryClassInfo& info :
        it->second
    ) {
        if (
            info.declaration == nullptr ||
            info.module == nullptr
        ) {
            continue;
        }

        if (
            !canAccess(
                info.declaration->visibility,
                info.location.packageName,
                info.location.moduleName,
                nullptr
            )
        ) {
            continue;
        }

        if (selected != nullptr) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous class reference: " +
                    name
                )
            );
        }

        selected = &info;
    }

    return selected;
}

bool TypeChecker::hasAccessibleClass(
    const std::string& name
) const {
    bool found = false;

    const auto sourceIt =
        classes.find(name);

    if (sourceIt != classes.end()) {
        for (
            const ClassInfo& info :
            sourceIt->second
        ) {
            if (info.declaration == nullptr) {
                continue;
            }

            if (
                !canAccess(
                    info.declaration->visibility,
                    info.location.packageName,
                    info.location.moduleName,
                    nullptr
                )
            ) {
                continue;
            }

            if (found) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Ambiguous class reference: " +
                        name
                    )
                );
            }

            found = true;
        }
    }

    if (lookupBinaryClass(name) != nullptr) {
        if (found) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous class reference: " +
                    name
                )
            );
        }

        found = true;
    }

    return found;
}

bool TypeChecker::isSubclassOf(
    const std::string& className,
    const std::string& baseClassName
) const {
    std::string currentName =
        className;

    std::unordered_set<std::string> visited;

    while (!currentName.empty()) {
        if (
            currentName == baseClassName
        ) {
            return true;
        }

        if (
            !visited.insert(currentName).second
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Inheritance cycle detected involving class '" +
                    currentName +
                    "'"
                )
            );
        }

        const ClassDeclaration* sourceClass =
            nullptr;

        const auto sourceIt =
            classes.find(currentName);

        if (sourceIt != classes.end()) {
            for (
                const ClassInfo& info :
                sourceIt->second
            ) {
                if (info.declaration == nullptr) {
                    continue;
                }

                if (
                    !canAccess(
                        info.declaration->visibility,
                        info.location.packageName,
                        info.location.moduleName,
                        nullptr
                    )
                ) {
                    continue;
                }

                if (sourceClass != nullptr) {
                    throw CompilerError(
                        DiagnosticKind::TypeMismatch,
                        0,
                        0,
                        std::string("Type error: ") + (
                            "Ambiguous class reference: " +
                            currentName
                        )
                    );
                }

                sourceClass =
                    info.declaration;
            }
        }

        const BinaryClassInfo* binaryClass =
            lookupBinaryClass(currentName);

        if (
            sourceClass != nullptr &&
            binaryClass != nullptr
        ) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous class reference: " +
                    currentName
                )
            );
        }

        if (sourceClass != nullptr) {
            if (!sourceClass->hasBaseClass) {
                return false;
            }

            const auto baseIt =
                classBaseDeclarations.find(
                    sourceClass
                );

            if (
                baseIt == classBaseDeclarations.end() ||
                baseIt->second == nullptr
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Unresolved base class for '" +
                        sourceClass->name +
                        "'"
                    )
                );
            }

            currentName =
                baseIt->second->name;

            continue;
        }

        if (binaryClass != nullptr) {
            const ::ClassInfo& declaration =
                *binaryClass->declaration;

            if (!declaration.hasBaseClass) {
                return false;
            }

            if (
                declaration.baseClassId >=
                binaryClass->module->classes.size()
            ) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "Invalid binary base class metadata for '" +
                        declaration.name +
                        "'"
                    )
                );
            }

            currentName =
                binaryClass->module->classes[
                    declaration.baseClassId
                ].name;

            continue;
        }

        return false;
    }

    return false;
}

const ClassDeclaration&
TypeChecker::lookupBaseClass(
    const ClassDeclaration& classDeclaration
) const {
    const auto it =
        classBaseDeclarations.find(
            &classDeclaration
        );

    if (
        it == classBaseDeclarations.end() ||
        it->second == nullptr
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Internal checker error: base class "
            "was not resolved for '" +
            classDeclaration.name +
            "'"
            )
        );
    }

    return *it->second;
}

const TypeChecker::EnumInfo&
TypeChecker::lookupEnumInfo(
    const std::string& name
) const {
    const auto it =
        enums.find(name);

    if (it == enums.end()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown enum: " +
                name
            )
        );
    }

    const EnumInfo* selected = nullptr;

    for (
        const EnumInfo& info :
        it->second
    ) {
        const Visibility visibility =
            info.declaration != nullptr
                ? info.declaration->visibility
                : info.visibility;

        if (
            !canAccessEnum(
                visibility,
                info.location.packageName,
                info.location.moduleName,
                info.declaration
            )
        ) {
            continue;
        }

        if (selected != nullptr) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous enum reference: " +
                    name
                )
            );
        }

        selected = &info;
    }

    if (selected == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible enum: " +
                name
            )
        );
    }

    return *selected;
}

const EnumDeclaration&
TypeChecker::lookupEnum(
    const std::string& name
) const {
    const EnumInfo& info =
        lookupEnumInfo(name);

    if (info.declaration == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Enum '" +
                name +
                "' is available only through binary metadata"
            )
        );
    }

    return *info.declaration;
}

Type TypeChecker::lookupGlobalVariable(
    const std::string& name
) const {
    const auto it =
        globalVariables.find(name);

    if (it == globalVariables.end()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown variable: " +
                name
            )
        );
    }

    const GlobalVariableInfo* selected =
        nullptr;

    for (
        const GlobalVariableInfo& info :
        it->second
    ) {
        if (
            !canAccess(
                info.visibility,
                info.location.packageName,
                info.location.moduleName,
                nullptr
            )
        ) {
            continue;
        }

        if (selected != nullptr) {
            throw CompilerError(
                DiagnosticKind::TypeMismatch,
                0,
                0,
                std::string("Type error: ") + (
                    "Ambiguous global variable: " +
                    name
                )
            );
        }

        selected =
            &info;
    }

    if (selected == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No accessible global variable: " +
                name
            )
        );
    }

    return selected->type;
}

bool TypeChecker::canAccess(
    Visibility visibility,
    const std::string& declarationPackage,
    const std::string& declarationModule,
    const ClassDeclaration* declarationClass
) const {
    if (declarationClass != nullptr) {
        if (
            visibility ==
            Visibility::Public
        ) {
            return true;
        }

        return (
            currentClass ==
            declarationClass
        );
    }

    if (
        declarationPackage ==
        currentPackageName
    ) {
        return true;
    }

    if (
        visibility != Visibility::Public
    ) {
        return false;
    }

    return (
        !declarationModule.empty() &&
        currentImports.find(
            declarationModule
        ) != currentImports.end()
    );
}

bool TypeChecker::canAccessBinaryFunction(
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

bool TypeChecker::canAccessEnum(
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

    return canAccess(
        visibility,
        declarationPackage,
        declarationModule,
        nullptr
    );
}

void TypeChecker::declareVariable(
    const std::string& name,
    const Type& type,
    bool isMutable
) {
    if (scopes.empty()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Internal checker error: no variable scope"
            )
        );
    }

    VariableTable& currentScope =
        scopes.back();

    if (
        currentScope.find(name) !=
        currentScope.end()
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Variable already declared in this scope: " +
                name
            )
        );
    }

    currentScope.emplace(
        name,
        VariableInfo{
            type,
            isMutable
        }
    );
}

Type TypeChecker::lookupVariable(
    const std::string& name
) const {
    for (
        auto it = scopes.rbegin();
        it != scopes.rend();
        ++it
    ) {
        const auto variable =
            it->find(name);

        if (
            variable != it->end()
        ) {
            return variable->second.type;
        }
    }

    if (currentEnum != nullptr) {
        for (
            const EnumConstant& constant :
            currentEnum->constants
        ) {
            if (
                constant.name ==
                name
            ) {
                return Type{
                    ValueType::Object,
                    false,
                    false,
                    currentEnum->name
                };
            }
        }
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown variable: " +
        name
            )
        );
}

Type TypeChecker::resolveType(
    const Type& type
) const {
    Type result = type;

    if (
        type.valueType == ValueType::Object &&
        !type.isArray &&
        isGenericParameter(type.className)
    ) {
        result.isGenericParameter = true;
        result.genericParameterName =
            type.className;
        result.className.clear();
    }

    if (
        result.isArray &&
        result.elementType != nullptr
    ) {
        result.elementType =
            std::make_shared<Type>(
                resolveType(
                    *result.elementType
                )
            );
    }

    if (
        result.isTask &&
        result.taskResultType != nullptr
    ) {
        result.taskResultType =
            std::make_shared<Type>(
                resolveType(*result.taskResultType)
            );
    }

    for (Type& argument : result.genericArguments) {
        argument =
            resolveType(argument);
    }

    return result;
}

void TypeChecker::validateType(
    const Type& type
) const {
    Type resolved =
        resolveType(type);

    if (resolved.isArray) {
        if (resolved.elementType == nullptr) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Invalid array type"
            )
        );
        }

        validateType(
            *resolved.elementType
        );

        return;
    }

    if (
        resolved.isGenericParameter
    ) {
        return;
    }

    if (
        resolved.valueType !=
        ValueType::Object
    ) {
        return;
    }

    if (
        resolved.genericArguments.empty()
    ) {
        if (
            classes.find(
                resolved.className
            ) != classes.end()
        ) {
            lookupClass(
                resolved.className
            );

            return;
        }

        const auto customPrimitiveIt =
            customPrimitives.find(
                resolved.className
            );

        if (
            customPrimitiveIt != customPrimitives.end()
        ) {
            bool accessible = false;

            for (
                const CustomPrimitiveInfo& info :
                customPrimitiveIt->second
            ) {
                if (
                    info.location.packageName ==
                    currentPackageName ||
                    currentImports.find(
                        info.location.moduleName
                    ) != currentImports.end()
                ) {
                    accessible = true;
                    break;
                }
            }

            if (!accessible) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    "Type error: No accessible custom primitive: " +
                        resolved.className
                );
            }

            return;
        }

        if (
            lookupBinaryClass(
                resolved.className
            ) != nullptr
        ) {
            return;
        }

        const auto enumIt =
            enums.find(
                resolved.className
            );

        if (enumIt != enums.end()) {
            bool accessible = false;

            for (
                const EnumInfo& info :
                enumIt->second
            ) {
                if (
                    info.declaration != nullptr
                ) {
                    if (
                        canAccessEnum(
                            info.visibility,
                            info.location.packageName,
                            info.location.moduleName,
                            info.declaration
                        )
                    ) {
                        accessible = true;
                        break;
                    }
                } else if (
                    info.binaryDeclaration != nullptr &&
                    canAccessEnum(
                        info.visibility,
                        info.location.packageName,
                        info.location.moduleName,
                        nullptr
                    )
                ) {
                    accessible = true;
                    break;
                }
            }

            if (!accessible) {
                throw CompilerError(
                    DiagnosticKind::TypeMismatch,
                    0,
                    0,
                    std::string("Type error: ") + (
                        "No accessible enum: " +
                        resolved.className
                    )
                );
            }

            return;
        }

        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown type: " +
            resolved.className
            )
        );
    }

    validateGenericArguments(
        resolved
    );
}

void TypeChecker::validateGenericArguments(
    const Type& type
) const {
    const Type resolved =
        resolveType(type);

    if (resolved.isGenericParameter) {
        return;
    }

    if (
        resolved.valueType !=
        ValueType::Object
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Generic arguments require a class type"
            )
        );
    }

    const ClassDeclaration& classDeclaration =
        lookupClass(
            resolved.className
        );

    if (
        classDeclaration.genericParameters.size() !=
        resolved.genericArguments.size()
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Class '" +
            resolved.className +
            "' expects " +
            std::to_string(
                classDeclaration.genericParameters.size()
            ) +
            " generic argument(s), got " +
            std::to_string(
                resolved.genericArguments.size()
            )
            )
        );
    }

    for (
        const Type& argument :
        resolved.genericArguments
    ) {
        validateType(argument);
    }
}

bool TypeChecker::isGenericParameter(
    const std::string& name
) const {
    return
        isFunctionGenericParameter(name) ||
        isClassGenericParameter(name);
}

bool TypeChecker::isClassGenericParameter(
    const std::string& name
) const {
    return (
        currentClassGenericParameters.find(name) !=
        currentClassGenericParameters.end()
    );
}

bool TypeChecker::isFunctionGenericParameter(
    const std::string& name
) const {
    return (
        currentFunctionGenericParameters.find(name) !=
        currentFunctionGenericParameters.end()
    );
}

const GenericParameter&
TypeChecker::lookupClassGenericParameter(
    const std::string& name
) const {
    if (currentClass == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No current class for generic parameter '" +
            name +
            "'"
            )
        );
    }

    for (
        const GenericParameter& parameter :
        currentClass->genericParameters
    ) {
        if (parameter.name == name) {
            return parameter;
        }
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown class generic parameter: " +
        name
            )
        );
}

const GenericParameter&
TypeChecker::lookupFunctionGenericParameter(
    const std::string& name
) const {
    if (currentFunction == nullptr) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "No current function for generic parameter '" +
            name +
            "'"
            )
        );
    }

    for (
        const GenericParameter& parameter :
        currentFunction->genericParameters
    ) {
        if (parameter.name == name) {
            return parameter;
        }
    }

    throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Unknown function generic parameter: " +
        name
            )
        );
}

void TypeChecker::enterClassGenericParameters(
    const ClassDeclaration& classDeclaration
) {
    currentClassGenericParameters.clear();
    currentFunctionGenericParameters.clear();

    const auto it =
        classGenericParameterRegistry.find(
            &classDeclaration
        );

    if (
        it == classGenericParameterRegistry.end()
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Internal checker error: generic parameters "
            "were not registered for class '" +
            classDeclaration.name +
            "'"
            )
        );
    }

    currentClassGenericParameters =
        it->second;
}

void TypeChecker::enterFunctionGenericParameters(
    const FunctionDeclaration& functionDeclaration
) {
    currentFunctionGenericParameters.clear();

    for (
        const GenericParameter& parameter :
        functionDeclaration.genericParameters
    ) {
        if (
            parameter.name.empty()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Generic parameter cannot have an empty name"
            )
        );
        }

        if (
            currentClassGenericParameters.find(
                parameter.name
            ) !=
            currentClassGenericParameters.end()
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Function generic parameter '" +
                parameter.name +
                "' conflicts with class generic parameter"
            )
        );
        }

        if (
            !currentFunctionGenericParameters.insert(
                parameter.name
            ).second
        ) {
            throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Duplicate function generic parameter: " +
                parameter.name
            )
        );
        }
    }
}

void TypeChecker::clearGenericParameters() {
    currentClassGenericParameters.clear();
    currentFunctionGenericParameters.clear();
}

Type TypeChecker::makeGenericParameterType(
    const std::string& name
) {
    Type type;

    type.valueType =
        ValueType::Object;

    type.isGenericParameter =
        true;

    type.genericParameterName =
        name;

    return type;
}

void TypeChecker::pushScope() {
    scopes.emplace_back();
}

void TypeChecker::popScope() {
    if (scopes.empty()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Internal checker error: scope underflow"
            )
        );
    }

    scopes.pop_back();
}

void TypeChecker::invalidateSmartCast(
    const std::string& name
) {
    for (
        SmartCastTable& scope :
        smartCastScopes
    ) {
        scope.erase(name);
    }
}

TypeChecker::SmartCastTable
TypeChecker::mergeSmartCastFacts(
    const SmartCastTable& left,
    const SmartCastTable& right
) const {
    SmartCastTable result = left;

    for (
        const auto& [name, incoming] :
        right
    ) {
        const auto existing =
            result.find(name);

        if (existing == result.end()) {
            result.emplace(
                name,
                incoming
            );

            continue;
        }

        if (
            existing->second.scopeIndex !=
            incoming.scopeIndex
        ) {
            result.erase(existing);
            continue;
        }

        const ExpressionInfo incomingValue{
            incoming.type,
            false,
            std::nullopt
        };

        const ExpressionInfo existingValue{
            existing->second.type,
            false,
            std::nullopt
        };

        if (
            isAssignable(
                existing->second.type,
                incomingValue
            )
        ) {
            existing->second = incoming;
        }
        else if (
            isAssignable(
                incoming.type,
                existingValue
            )
        ) {
            // Keep the existing, more specific type.
        }
        else {
            result.erase(existing);
        }
    }

    return result;
}

TypeChecker::SmartCastTable
TypeChecker::intersectSmartCastFacts(
    const SmartCastTable& left,
    const SmartCastTable& right
) const {
    SmartCastTable result;

    for (
        const auto& [name, leftInfo] :
        left
    ) {
        const auto rightIt =
            right.find(name);

        if (rightIt == right.end()) {
            continue;
        }

        const SmartCastInfo& rightInfo =
            rightIt->second;

        if (
            leftInfo.scopeIndex !=
            rightInfo.scopeIndex
        ) {
            continue;
        }

        const ExpressionInfo rightValue{
            rightInfo.type,
            false,
            std::nullopt
        };

        const ExpressionInfo leftValue{
            leftInfo.type,
            false,
            std::nullopt
        };

        if (
            isAssignable(
                leftInfo.type,
                rightValue
            )
        ) {
            result.emplace(
                name,
                leftInfo
            );
        }
        else if (
            isAssignable(
                rightInfo.type,
                leftValue
            )
        ) {
            result.emplace(
                name,
                rightInfo
            );
        }
    }

    return result;
}

TypeChecker::ConditionFacts
TypeChecker::collectConditionFacts(
    const Expression& expression
) const {
    ConditionFacts facts;

    const auto findScopedVariable =
        [this](const std::string& name)
            -> std::optional<SmartCastInfo> {

        for (
            std::size_t i = scopes.size();
            i > 0;
            --i
        ) {
            const auto variable =
                scopes[i - 1].find(name);

            if (
                variable != scopes[i - 1].end()
            ) {
                return SmartCastInfo{
                    variable->second.type,
                    i - 1
                };
            }
        }

        return std::nullopt;
    };

    if (
        const auto* unary =
            dynamic_cast<const UnaryExpression*>(
                &expression
            )
    ) {
        if (
            unary->operatorType ==
            UnaryOperator::Not
        ) {
            if (unary->operand == nullptr) {
                return facts;
            }

            const ConditionFacts operandFacts =
                collectConditionFacts(
                    *unary->operand
                );

            facts.whenTrue =
                operandFacts.whenFalse;

            facts.whenFalse =
                operandFacts.whenTrue;

            return facts;
        }
    }

    if (
        const auto* logical =
            dynamic_cast<const LogicalExpression*>(
                &expression
            )
    ) {
        if (
            logical->left == nullptr ||
            logical->right == nullptr
        ) {
            return facts;
        }

        const ConditionFacts leftFacts =
            collectConditionFacts(
                *logical->left
            );

        const ConditionFacts rightFacts =
            collectConditionFacts(
                *logical->right
            );

        if (
            logical->operatorType ==
            LogicalOperator::And
        ) {
            facts.whenTrue =
                mergeSmartCastFacts(
                    leftFacts.whenTrue,
                    rightFacts.whenTrue
                );

            facts.whenFalse =
                intersectSmartCastFacts(
                    leftFacts.whenFalse,
                    rightFacts.whenFalse
                );
        }
        else {
            facts.whenTrue =
                intersectSmartCastFacts(
                    leftFacts.whenTrue,
                    rightFacts.whenTrue
                );

            facts.whenFalse =
                mergeSmartCastFacts(
                    leftFacts.whenFalse,
                    rightFacts.whenFalse
                );
        }

        return facts;
    }

    if (
        const auto* comparison =
            dynamic_cast<const ComparisonExpression*>(
                &expression
            )
    ) {
        if (
            comparison->operatorType !=
                ComparisonOperator::Equal &&
            comparison->operatorType !=
                ComparisonOperator::NotEqual
        ) {
            return facts;
        }

        const Identifier* identifier =
            nullptr;

        if (
            dynamic_cast<const Identifier*>(
                comparison->left.get()
            ) != nullptr &&
            dynamic_cast<const NullLiteral*>(
                comparison->right.get()
            ) != nullptr
        ) {
            identifier =
                dynamic_cast<const Identifier*>(
                    comparison->left.get()
                );
        }
        else if (
            dynamic_cast<const NullLiteral*>(
                comparison->left.get()
            ) != nullptr &&
            dynamic_cast<const Identifier*>(
                comparison->right.get()
            ) != nullptr
        ) {
            identifier =
                dynamic_cast<const Identifier*>(
                    comparison->right.get()
                );
        }

        if (identifier == nullptr) {
            return facts;
        }

        const auto variable =
            findScopedVariable(
                identifier->name
            );

        if (
            !variable.has_value() ||
            !variable->type.nullable
        ) {
            return facts;
        }

        Type narrowedType =
            variable->type;

        narrowedType.nullable = false;

        const SmartCastInfo smartCast{
            narrowedType,
            variable->scopeIndex
        };

        if (
            comparison->operatorType ==
            ComparisonOperator::NotEqual
        ) {
            facts.whenTrue.emplace(
                identifier->name,
                smartCast
            );
        }
        else {
            facts.whenFalse.emplace(
                identifier->name,
                smartCast
            );
        }

        return facts;
    }

    if (
        const auto* isExpression =
            dynamic_cast<const IsExpression*>(
                &expression
            )
    ) {
        if (isExpression->value == nullptr) {
            return facts;
        }

        const auto* identifier =
            dynamic_cast<const Identifier*>(
                isExpression->value.get()
            );

        if (identifier == nullptr) {
            return facts;
        }

        const auto variable =
            findScopedVariable(
                identifier->name
            );

        if (!variable.has_value()) {
            return facts;
        }

        if (
            variable->type.valueType !=
                ValueType::Object ||
            variable->type.isArray ||
            variable->type.isGenericParameter
        ) {
            return facts;
        }

        Type narrowedType =
            resolveType(
                isExpression->type
            );

        if (
            narrowedType.valueType !=
                ValueType::Object ||
            narrowedType.isArray ||
            narrowedType.isGenericParameter
        ) {
            return facts;
        }

        if (
            classes.find(
                narrowedType.className
            ) == classes.end()
        ) {
            return facts;
        }

        narrowedType.nullable = false;

        facts.whenTrue.emplace(
            identifier->name,
            SmartCastInfo{
                narrowedType,
                variable->scopeIndex
            }
        );

        return facts;
    }

    return facts;
}

void TypeChecker::applySmartCastFacts(
    const SmartCastTable& facts
) {
    if (smartCastScopes.empty()) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            std::string("Type error: ") + (
                "Internal checker error: "
            "Smart Cast scope is missing"
            )
        );
    }

    for (
        const auto& [name, fact] :
        facts
    ) {
        if (
            fact.scopeIndex >= scopes.size()
        ) {
            continue;
        }

        const auto variable =
            scopes[fact.scopeIndex].find(
                name
            );

        if (
            variable == scopes[fact.scopeIndex].end()
        ) {
            continue;
        }

        SmartCastInfo effective =
            fact;

        bool compatible = true;

        for (
            const SmartCastTable& activeScope :
            smartCastScopes
        ) {
            const auto existing =
                activeScope.find(name);

            if (
                existing == activeScope.end() ||
                existing->second.scopeIndex !=
                    fact.scopeIndex
            ) {
                continue;
            }

            const ExpressionInfo incomingValue{
                effective.type,
                false,
                std::nullopt
            };

            const ExpressionInfo existingValue{
                existing->second.type,
                false,
                std::nullopt
            };

            if (
                isAssignable(
                    existing->second.type,
                    incomingValue
                )
            ) {
                continue;
            }

            if (
                isAssignable(
                    effective.type,
                    existingValue
                )
            ) {
                effective =
                    existing->second;

                continue;
            }

            compatible = false;
            break;
        }

        if (compatible) {
            smartCastScopes.back().insert_or_assign(
                name,
                effective
            );
        }
    }
}

bool TypeChecker::sameType(
    const Type& left,
    const Type& right
) {
    if (
        left.isFunction !=
        right.isFunction
    ) {
        return false;
    }

    if (
        left.valueType !=
        right.valueType ||
        left.nullable !=
        right.nullable ||
        left.isArray !=
        right.isArray ||
        left.isTask !=
        right.isTask ||
        left.isVoid !=
        right.isVoid
    ) {
        return false;
    }

    if (left.isFunction) {
        if (
            left.isAsyncFunction !=
            right.isAsyncFunction
        ) {
            return false;
        }

        if (
            left.parameterTypes.size() !=
            right.parameterTypes.size()
        ) {
            return false;
        }

        if (
            left.returnType == nullptr ||
            right.returnType == nullptr
        ) {
            return (
                left.returnType ==
                right.returnType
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

    if (left.isArray) {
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
        left.valueType ==
        ValueType::Object
    ) {
        if (
            left.isGenericParameter ||
            right.isGenericParameter
        ) {
            const std::string leftName =
                left.isGenericParameter
                    ? left.genericParameterName
                    : left.className;

            const std::string rightName =
                right.isGenericParameter
                    ? right.genericParameterName
                    : right.className;

            if (
                leftName != rightName ||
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

            return true;
        }

        if (
            left.className !=
                right.className ||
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
    }

    return true;
}

bool TypeChecker::sameTypeIgnoringNullability(
    const Type& left,
    const Type& right
) {
    Type leftType = left;
    Type rightType = right;

    leftType.nullable = false;
    rightType.nullable = false;

    return sameType(
        leftType,
        rightType
    );
}

bool TypeChecker::isAssignable(
    const Type& target,
    const ExpressionInfo& value
) const {
    const Type resolvedTarget =
        resolveType(target);

    const Type resolvedValue =
        resolveType(value.type);

    if (resolvedTarget.isVoid || resolvedValue.isVoid) {
        return false;
    }

    if (value.isNullLiteral) {
        return resolvedTarget.nullable;
    }

    if (
        resolvedValue.nullable &&
        !resolvedTarget.nullable
    ) {
        return false;
    }

    if (resolvedTarget.isGenericParameter) {
        return true;
    }

    if (
        sameTypeIgnoringNullability(
            resolvedTarget,
            resolvedValue
        )
    ) {
        return true;
    }

    if (
        resolvedTarget.valueType == ValueType::Object &&
        !resolvedTarget.isArray &&
        !resolvedTarget.isGenericParameter
    ) {
        const CustomPrimitiveInfo* primitive =
            lookupCustomPrimitive(
                resolvedTarget.className
            );

        if (
            primitive != nullptr &&
            primitive->declaration != nullptr &&
            primitive->declaration->hasBaseType
        ) {
            const Type baseType =
                customPrimitiveBaseType(
                    *primitive->declaration
                );

            if (
                sameTypeIgnoringNullability(
                    baseType,
                    resolvedValue
                )
            ) {
                return true;
            }
        }
    }

    if (
        !resolvedTarget.nullable &&
        !resolvedTarget.isArray &&
        !resolvedTarget.isGenericParameter &&
        !resolvedValue.nullable &&
        !resolvedValue.isArray &&
        resolvedValue.valueType == ValueType::Int &&
        value.integerLiteral.has_value() &&
        isIntegerValueType(
            resolvedTarget.valueType
        )
    ) {
        return isIntegerLiteralInRange(
            resolvedTarget.valueType,
            *value.integerLiteral
        );
    }

    if (
        resolvedValue.isGenericParameter
    ) {
        return (
            resolvedTarget.valueType ==
                ValueType::Object &&
            !resolvedTarget.isArray &&
            !resolvedTarget.isGenericParameter &&
            resolvedTarget.className == "Object" &&
            resolvedTarget.genericArguments.empty()
        );
    }

    if (
        resolvedTarget.valueType ==
            ValueType::Object &&
        resolvedValue.valueType ==
            ValueType::Object &&
        !resolvedTarget.isArray &&
        !resolvedValue.isArray &&
        !resolvedTarget.isGenericParameter &&
        !resolvedValue.isGenericParameter
    ) {
        if (
            !resolvedTarget.genericArguments.empty() ||
            !resolvedValue.genericArguments.empty()
        ) {
            return false;
        }

        return isSubclassOf(
            resolvedValue.className,
            resolvedTarget.className
        );
    }

    return false;
}

bool TypeChecker::isByteLiteralInRange(
    const IntegerLiteral& expression
) {
    return (
        expression.value >=
            std::numeric_limits<std::int8_t>::min() &&
        expression.value <=
            std::numeric_limits<std::int8_t>::max()
    );
}

std::string TypeChecker::typeName(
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

    if (type.isFunction) {
        std::string name = "(";

        for (
            std::size_t i = 0;
            i < type.parameterTypes.size();
            ++i
        ) {
            if (i != 0) {
                name += ", ";
            }

            name += typeName(
                type.parameterTypes[i]
            );
        }

        name += ")";

        if (type.returnType != nullptr) {
            name += ": ";
            name += typeName(*type.returnType);
        }

        if (type.nullable) {
            name += '?';
        }

        return name;
    }

    if (type.isArray) {
        std::string name;

        if (type.elementType == nullptr) {
            name = "<?>";

        }
        else {
            name =
                typeName(
                    *type.elementType
                );
        }

        name += "[]";

        if (type.nullable) {
            name += '?';
        }

        return name;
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

    std::string name;

    switch (type.valueType) {
        case ValueType::Byte:
            name = "byte";
            break;

        case ValueType::UByte:
            name = "ubyte";
            break;

        case ValueType::Short:
            name = "short";
            break;

        case ValueType::UShort:
            name = "ushort";
            break;

        case ValueType::Int:
            name = "int";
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

        case ValueType::Float:
            name = "float";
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

std::string TypeChecker::signatureName(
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

std::string TypeChecker::constructorSignatureName(
    const std::string& className,
    const std::vector<Type>& parameters
) {
    std::ostringstream output;

    output << className << '(';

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

[[noreturn]] void TypeChecker::error(
    const std::string& message
) {
    throw CompilerError(
        DiagnosticKind::TypeMismatch,
        0,
        0,
        "Type error: " + message
    );
}