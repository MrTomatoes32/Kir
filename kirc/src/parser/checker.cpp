#include "checker.hpp"

#include <cstdint>
#include <filesystem>
#include <limits>
#include <sstream>
#include <stdexcept>

void TypeChecker::check(
    const Program& program
) {
    functions.clear();
    classes.clear();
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
    currentEnum = nullptr;
    currentProgram = nullptr;

    currentPackageName.clear();
    currentModuleName.clear();
    currentImports.clear();

    moduleGraph = nullptr;

    collectClasses(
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
}

void TypeChecker::check(
    const Program& program,
    const std::unordered_map<
        std::string,
        std::unique_ptr<Program>
    >& modules
) {
    functions.clear();
    classes.clear();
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
    currentEnum = nullptr;
    currentProgram = nullptr;

    currentPackageName.clear();
    currentModuleName.clear();
    currentImports.clear();

    moduleGraph = &modules;

    prepareModules(modules);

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
        error(
            "Internal checker error: entry module is not "
            "present in the module graph"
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
    moduleGraph = nullptr;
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

    currentProgram = &program;

    currentPackageName =
        program.packageName;

    currentModuleName.clear();
    currentImports.clear();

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
        currentImports.insert(
            import->path
        );
    }

    pushScope();

    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        checkTopLevelStatement(*statement);
    }

    popScope();

    currentProgram = nullptr;

    currentPackageName =
        previousPackage;

    currentModuleName =
        previousModule;

    currentImports =
        previousImports;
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

        if (
            enums.find(
                classDeclaration->name
            ) != enums.end()
        ) {
            error(
                "Class and enum cannot have the same name: " +
                classDeclaration->name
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
                error(
                    "Duplicate class declaration: " +
                    classDeclaration->name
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
                error(
                    "Class '" +
                    classDeclaration->name +
                    "' contains an invalid constructor"
                );
            }

            if (
                constructor->name !=
                classDeclaration->name
            ) {
                error(
                    "Constructor name must match class name: " +
                    classDeclaration->name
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

                    error(
                        "Duplicate constructor signature: " +
                        constructorSignatureName(
                            classDeclaration->name,
                            types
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
            error(
                "Class and enum cannot have the same name: " +
                enumDeclaration->name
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
                error(
                    "Duplicate enum declaration: " +
                    enumDeclaration->name
                );
            }
        }

        entries.push_back(
            EnumInfo{
                enumDeclaration,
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
    for (
        const std::unique_ptr<Statement>& statement :
        program.statements
    ) {
        const auto* function =
            dynamic_cast<const FunctionDeclaration*>(
                statement.get()
            );

        if (function == nullptr) {
            continue;
        }

        const DeclarationLocation location{
            program.packageName,
            moduleName
        };

        std::vector<FunctionInfo>& overloads =
            functions[function->name];

        for (
            const FunctionInfo& existing :
            overloads
        ) {
            if (
                existing.location.packageName !=
                location.packageName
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

            error(
                "Duplicate function signature: " +
                signatureName(
                    function->name,
                    types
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
                error(
                    "Duplicate global variable declaration: " +
                    variable->name
                );
            }
        }

        variables.push_back(
            GlobalVariableInfo{
                variable,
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
    const std::filesystem::path path(
        modulePath
    );

    const std::string filename =
        path.stem().string();

    if (filename.empty()) {
        return "";
    }

    std::ostringstream output;

    bool first = true;

    for (
        const auto& component :
        path.parent_path()
    ) {
        const std::string value =
            component.string();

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

std::string TypeChecker::moduleNameFromProgram(
    const Program& program,
    const std::string& modulePath
) {
    const std::string filename =
        std::filesystem::path(
            modulePath
        ).stem().string();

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
            dynamic_cast<const Println*>(
                &statement
            )
    ) {
        checkPrintln(*value);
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

    error(
        "Unknown statement node"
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
        return checkIntegerLiteral(*value);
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
        return checkBinaryExpression(*value);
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
        return checkUnaryExpression(*value);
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

    error(
        "Unknown expression node"
    );
}

void TypeChecker::checkPrintln(
    const Println& statement
) {
    for (
        const std::unique_ptr<Expression>& argument :
        statement.arguments
    ) {
        checkExpression(
            *argument
        );
    }
}

void TypeChecker::checkExpressionStatement(
    const ExpressionStatement& statement
) {
    if (statement.expression == nullptr) {
        error(
            "Expression statement requires an expression"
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
        resolveFunction(
            identifier->name,
            arguments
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
            error(
                "Method call requires an object"
            );
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    memberAccess->object.get()
                )
        ) {
            const auto enumIt =
                enums.find(
                    identifier->name
                );

            if (enumIt != enums.end()) {
                const EnumDeclaration& enumDeclaration =
                    lookupEnum(
                        identifier->name
                    );

                const FunctionDeclaration& method =
                    resolveEnumMethod(
                        enumDeclaration,
                        memberAccess->member,
                        arguments
                    );

                (void)method;

                return;
            }
        }

        const ExpressionInfo object =
            checkExpression(
                *memberAccess->object
            );

        if (object.isNullLiteral) {
            error(
                "Cannot call method '" +
                memberAccess->member +
                "' on null"
            );
        }

        if (
            object.type.valueType !=
            ValueType::Object ||
            object.type.isArray
        ) {
            error(
                "Method call requires an object, got " +
                typeName(object.type)
            );
        }

        if (object.type.nullable) {
            error(
                "Cannot call method '" +
                memberAccess->member +
                "' on nullable object type " +
                typeName(object.type)
            );
        }

        if (
            enums.find(
                object.type.className
            ) != enums.end()
        ) {
            const EnumDeclaration& enumDeclaration =
                lookupEnum(
                    object.type.className
                );

            resolveEnumMethod(
                enumDeclaration,
                memberAccess->member,
                arguments
            );

            return;
        }

        const ClassDeclaration& classDeclaration =
            lookupClass(
                object.type.className
            );

        resolveMethod(
            classDeclaration,
            memberAccess->member,
            arguments
        );

        return;
    }

    error(
        "Only named functions and methods can be called"
    );
}

void TypeChecker::checkVariableDeclaration(
    const VariableDeclaration& statement
) {
    if (statement.initializer == nullptr) {
        error(
            "Variable '" +
            statement.name +
            "' requires an initializer"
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
                error(
                    "Invalid array type for variable '" +
                    statement.name +
                    "'"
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

        if (
            !isAssignable(
                variableType,
                value
            )
        ) {
            error(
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
            );
        }
    }
    else {
        value =
            checkExpression(
                *statement.initializer
            );

        if (value.isNullLiteral) {
            error(
                "Cannot infer a type for variable '" +
                statement.name +
                "' from null"
            );
        }

        variableType =
            value.type;
    }

    declareVariable(
        statement.name,
        variableType
    );
}

void TypeChecker::checkAssignment(
    const Assignment& statement
) {
    if (statement.target == nullptr) {
        error(
            "Assignment requires a target"
        );
    }

    if (statement.value == nullptr) {
        error(
            "Assignment requires a value"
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
        targetType =
            lookupVariable(
                identifier->name
            );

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
            error(
                "Member assignment requires an object"
            );
        }

        const ExpressionInfo object =
            checkExpression(
                *memberAccess->object
            );

        if (object.isNullLiteral) {
            error(
                "Cannot assign to member '" +
                memberAccess->member +
                "' on null"
            );
        }

        if (
            object.type.valueType !=
            ValueType::Object ||
            object.type.isArray
        ) {
            error(
                "Member assignment requires an object, got " +
                typeName(object.type)
            );
        }

        if (object.type.nullable) {
            error(
                "Cannot assign to member '" +
                memberAccess->member +
                "' on nullable object type " +
                typeName(object.type)
            );
        }

        if (
            enums.find(
                object.type.className
            ) != enums.end()
        ) {
            const EnumDeclaration& enumDeclaration =
                lookupEnum(
                    object.type.className
                );

            const VariableDeclaration& field =
                lookupEnumField(
                    enumDeclaration,
                    memberAccess->member
                );

            targetType =
                field.type;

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
                field.type;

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
        error(
            "Assignment target must be a variable, object field, or array element"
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
            error(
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
            );
        }

        return;
    }

    if (targetType.isArray) {
        error(
            "Compound assignment is not supported for array elements"
        );
    }

    if (value.isNullLiteral) {
        error(
            "null cannot be used in compound assignment"
        );
    }

    if (
        targetType.nullable ||
        value.type.nullable
    ) {
        error(
            "Compound assignment requires non-nullable operands"
        );
    }

    if (
        !sameType(
            targetType,
            value.type
        )
    ) {
        error(
            "Compound assignment operands must have the same "
            "non-nullable type; got " +
            typeName(targetType) +
            " and " +
            typeName(value.type)
        );
    }

    const bool bitwise =
        statement.operatorType ==
            BinaryOperator::BitAnd ||
        statement.operatorType ==
            BinaryOperator::BitOr ||
        statement.operatorType ==
            BinaryOperator::BitXor;

    const bool shift =
        statement.operatorType ==
            BinaryOperator::ShiftLeft ||
        statement.operatorType ==
            BinaryOperator::ShiftRight;

    if (bitwise || shift) {
        if (
            targetType.valueType != ValueType::Int &&
            targetType.valueType != ValueType::Byte
        ) {
            error(
                "Bitwise operators require int or byte operands, got " +
                typeName(targetType)
            );
        }

        return;
    }

    const ValueType valueType =
        targetType.valueType;

    if (
        valueType != ValueType::Int &&
        valueType != ValueType::Float &&
        valueType != ValueType::Byte &&
        !(
            valueType == ValueType::String &&
            statement.operatorType ==
                BinaryOperator::Add
        )
    ) {
        error(
            "Operator is not supported for type " +
            typeName(targetType)
        );
    }

    if (
        valueType == ValueType::String &&
        statement.operatorType !=
            BinaryOperator::Add
    ) {
        error(
            "Only + is supported for string"
        );
    }

    if (
        valueType == ValueType::Float &&
        statement.operatorType ==
            BinaryOperator::Modulo
    ) {
        error(
            "% is not supported for float"
        );
    }
}

void TypeChecker::checkIf(
    const IfStatement& statement
) {
    if (statement.condition == nullptr) {
        error(
            "If statement requires a condition"
        );
    }

    const ExpressionInfo condition =
        checkExpression(
            *statement.condition
        );

    if (
        condition.isNullLiteral ||
        condition.type.valueType !=
            ValueType::Bool ||
        condition.type.nullable
    ) {
        error(
            "If condition must have type bool"
        );
    }

    pushScope();

    for (
        const std::unique_ptr<Statement>& bodyStatement :
        statement.thenBranch
    ) {
        checkStatement(
            *bodyStatement
        );
    }

    popScope();

    for (
        const std::unique_ptr<IfStatement>& elseIf :
        statement.elseIfBranches
    ) {
        checkIf(*elseIf);
    }

    if (!statement.elseBranch.empty()) {
        pushScope();

        for (
            const std::unique_ptr<Statement>& bodyStatement :
            statement.elseBranch
        ) {
            checkStatement(
                *bodyStatement
            );
        }

        popScope();
    }
}

void TypeChecker::checkWhile(
    const WhileStatement& statement
) {
    if (statement.condition == nullptr) {
        error(
            "While statement requires a condition"
        );
    }

    const ExpressionInfo condition =
        checkExpression(
            *statement.condition
        );

    if (
        condition.isNullLiteral ||
        condition.type.valueType !=
            ValueType::Bool ||
        condition.type.nullable
    ) {
        error(
            "While condition must have type bool"
        );
    }

    pushScope();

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

void TypeChecker::checkFor(
    const ForStatement& statement
) {
    if (statement.range == nullptr) {
        error(
            "For statement requires a range"
        );
    }

    const ExpressionInfo range =
        checkExpression(
            *statement.range
        );

    if (
        range.isNullLiteral ||
        range.type.valueType !=
            ValueType::Int ||
        range.type.nullable
    ) {
        error(
            "For range must have type int"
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
        error(
            "return is not allowed inside a constructor"
        );
    }

    if (currentFunction == nullptr) {
        error(
            "return is only allowed inside a function"
        );
    }

    if (!currentFunction->hasReturnType) {
        if (statement.value != nullptr) {
            error(
                "Function '" +
                currentFunction->name +
                "' has no return type"
            );
        }

        return;
    }

    if (statement.value == nullptr) {
        error(
            "Function '" +
            currentFunction->name +
            "' must return " +
            typeName(
                currentFunction->returnType
            )
        );
    }

    const ExpressionInfo value =
        checkExpression(
            *statement.value,
            &currentFunction->returnType
        );

    if (
        !isAssignable(
            currentFunction->returnType,
            value
        )
    ) {
        error(
            "Function '" +
            currentFunction->name +
            "' cannot return " +
            (
                value.isNullLiteral
                    ? std::string("null")
                    : typeName(value.type)
            ) +
            "; expected " +
            typeName(
                currentFunction->returnType
            )
        );
    }
}

void TypeChecker::checkFunction(
    const FunctionDeclaration& statement
) {
    const FunctionDeclaration* previousFunction =
        currentFunction;

    const ConstructorDeclaration* previousConstructor =
        currentConstructor;

    currentFunction =
        &statement;

    currentConstructor =
        nullptr;

    pushScope();

    for (
        const FunctionParameter& parameter :
        statement.parameters
    ) {
        Type currentType =
            parameter.type;

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                error(
                    "Invalid array parameter type"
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

        declareVariable(
            parameter.name,
            parameter.type
        );
    }

    if (statement.hasReturnType) {
        Type currentType =
            statement.returnType;

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                error(
                    "Invalid array return type"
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

    currentFunction =
        previousFunction;

    currentConstructor =
        previousConstructor;
}

void TypeChecker::checkConstructor(
    const ConstructorDeclaration& statement
) {
    if (currentClass == nullptr) {
        error(
            "Constructor is only allowed inside a class"
        );
    }

    if (
        statement.name !=
        currentClass->name
    ) {
        error(
            "Constructor name must match class name"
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
            parameter.type;

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                error(
                    "Invalid array constructor parameter type"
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

        declareVariable(
            parameter.name,
            parameter.type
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

    const ConstructorDeclaration* previousConstructor =
        currentConstructor;

    currentClass =
        &statement;

    currentConstructor =
        nullptr;
    
    if (statement.hasBaseClass) {
        if (statement.baseClassName == statement.name) {
            error(
                "Class cannot inherit from itself: " +
                statement.name
            );
        }

        lookupClass(
            statement.baseClassName
        );
    }

    std::unordered_map<
        std::string,
        const VariableDeclaration*
    > fields;

    for (
        const std::unique_ptr<VariableDeclaration>& field :
        statement.fields
    ) {
        if (
            fields.find(field->name) !=
            fields.end()
        ) {
            error(
                "Duplicate field '" +
                field->name +
                "' in class '" +
                statement.name +
                "'"
            );
        }

        if (!field->hasExplicitType) {
            error(
                "Class field '" +
                statement.name +
                "." +
                field->name +
                "' requires an explicit type"
            );
        }

        Type currentType =
            field->type;

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                error(
                    "Invalid array field type"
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

        if (field->initializer == nullptr) {
            error(
                "Class field '" +
                statement.name +
                "." +
                field->name +
                "' requires an initializer"
            );
        }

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
            error(
                "Cannot initialize field '" +
                statement.name +
                "." +
                field->name +
                "' of type " +
                typeName(field->type) +
                " with " +
                (
                    value.isNullLiteral
                        ? std::string("null")
                        : typeName(value.type)
                )
            );
        }

        fields.emplace(
            field->name,
            field.get()
        );
    }

    for (
        const std::unique_ptr<ConstructorDeclaration>& constructor :
        statement.constructors
    ) {
        checkConstructor(
            *constructor
        );
    }

    for (
        const std::unique_ptr<FunctionDeclaration>& method :
        statement.methods
    ) {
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

                error(
                    "Duplicate method signature in class '" +
                    statement.name +
                    "': " +
                    signatureName(
                        method->name,
                        types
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

    currentConstructor =
        previousConstructor;

    currentClass =
        previousClass;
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
            error(
                "Enum '" +
                statement.name +
                "' contains an invalid field"
            );
        }

        if (
            fields.find(field->name) !=
            fields.end()
        ) {
            error(
                "Duplicate field '" +
                field->name +
                "' in enum '" +
                statement.name +
                "'"
            );
        }

        if (!field->hasExplicitType) {
            error(
                "Enum field '" +
                statement.name +
                "." +
                field->name +
                "' requires an explicit type"
            );
        }

        if (field->initializer != nullptr) {
            error(
                "Enum field '" +
                statement.name +
                "." +
                field->name +
                "' cannot have an initializer"
            );
        }

        Type currentType =
            field->type;

        while (currentType.isArray) {
            if (currentType.elementType == nullptr) {
                error(
                    "Invalid array field type"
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
            error(
                "Enum constructor must have the same name as enum '" +
                statement.name +
                "'"
            );
        }

        if (
            statement.constructor->hasReturnType
        ) {
            error(
                "Enum constructor cannot have a return type"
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
            error(
                "Enum '" +
                statement.name +
                "' contains an invalid method"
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

                error(
                    "Duplicate method signature in enum '" +
                    statement.name +
                    "': " +
                    signatureName(
                        method->name,
                        types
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
        error(
            "Enum constant cannot have the same name as enum '" +
            enumDeclaration.name +
            "'"
        );
    }

    if (
        enumDeclaration.constructor == nullptr
    ) {
        if (!constant.arguments.empty()) {
            error(
                "Enum constant '" +
                enumDeclaration.name +
                "." +
                constant.name +
                "' has arguments but enum has no constructor"
            );
        }

        for (
            const std::unique_ptr<Expression>& argument :
            constant.arguments
        ) {
            if (argument == nullptr) {
                error(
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
        error(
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
            error(
                "Enum constant '" +
                enumDeclaration.name +
                "." +
                constant.name +
                "' contains an invalid argument"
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
            error(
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
            );
        }
    }
}

TypeChecker::ExpressionInfo
TypeChecker::checkIntegerLiteral(
    const IntegerLiteral& expression
) {
    return {
        Type{
            ValueType::Int,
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

TypeChecker::ExpressionInfo
TypeChecker::checkIdentifier(
    const Identifier& expression
) {
    for (
        auto it = scopes.rbegin();
        it != scopes.rend();
        ++it
    ) {
        const auto variable =
            it->find(
                expression.name
            );

        if (
            variable != it->end()
        ) {
            return {
                variable->second,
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

    const VariableDeclaration& global =
        lookupGlobalVariable(
            expression.name
        );

    return {
        global.type,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkMemberAccessExpression(
    const MemberAccessExpression& expression
) {
    if (expression.object == nullptr) {
        error(
            "Member access requires an object"
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                expression.object.get()
            )
    ) {
        if (
            enums.find(
                identifier->name
            ) != enums.end()
        ) {
            const EnumDeclaration& enumDeclaration =
                lookupEnum(
                    identifier->name
                );

            const EnumConstant& constant =
                lookupEnumConstant(
                    enumDeclaration,
                    expression.member
                );

            (void)constant;

            return {
                Type{
                    ValueType::Object,
                    false,
                    false,
                    enumDeclaration.name
                },
                false,
                std::nullopt
            };
        }
    }

    const ExpressionInfo object =
        checkExpression(
            *expression.object
        );

    if (object.isNullLiteral) {
        error(
            "Cannot access member '" +
            expression.member +
            "' on null"
        );
    }

    if (object.type.isArray) {
        if (object.type.nullable) {
            error(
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

        error(
            "Unknown array member '" +
            expression.member +
            "'"
        );
    }

    if (
        object.type.valueType !=
        ValueType::Object
    ) {
        error(
            "Member access requires an object or array, got " +
            typeName(object.type)
        );
    }

    if (object.type.nullable) {
        error(
            "Cannot access member '" +
            expression.member +
            "' on nullable object type " +
            typeName(object.type)
        );
    }

    if (
        enums.find(
            object.type.className
        ) != enums.end()
    ) {
        const EnumDeclaration& enumDeclaration =
            lookupEnum(
                object.type.className
            );

        const VariableDeclaration& field =
            lookupEnumField(
                enumDeclaration,
                expression.member
            );

        return {
            field.type,
            false,
            std::nullopt
        };
    }

    const ClassDeclaration& classDeclaration =
        lookupClass(
            object.type.className
        );

    const VariableDeclaration& field =
        lookupField(
            classDeclaration,
            expression.member
        );

    return {
        field.type,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkIndexExpression(
    const IndexExpression& expression
) {
    if (expression.object == nullptr) {
        error(
            "Array indexing requires an object"
        );
    }

    if (expression.index == nullptr) {
        error(
            "Array indexing requires an index"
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
        error(
            "Cannot index null"
        );
    }

    if (!object.type.isArray) {
        error(
            "Indexing requires an array, got " +
            typeName(object.type)
        );
    }

    if (object.type.nullable) {
        error(
            "Cannot index nullable array type " +
            typeName(object.type)
        );
    }

    if (
        index.isNullLiteral ||
        index.type.valueType != ValueType::Int ||
        index.type.nullable ||
        index.type.isArray
    ) {
        error(
            "Array index must have type int"
        );
    }

    if (object.type.elementType == nullptr) {
        error(
            "Invalid array type"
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

    if (currentClass != nullptr) {
        return {
            Type{
                ValueType::Object,
                false,
                false,
                currentClass->name
            },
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
        "this is only allowed inside a class or enum method"
    );
}

TypeChecker::ExpressionInfo
TypeChecker::checkNewExpression(
    const NewExpression& expression
) {
    const ClassDeclaration& classDeclaration =
        lookupClass(
            expression.className
        );

    std::vector<ExpressionInfo> arguments;

    arguments.reserve(
        expression.arguments.size()
    );

    for (
        const std::unique_ptr<Expression>& argument :
        expression.arguments
    ) {
        if (argument == nullptr) {
            error(
                "Constructor argument cannot be null expression"
            );
        }

        arguments.push_back(
            checkExpression(
                *argument
            )
        );
    }

    if (
        classDeclaration.constructors.empty()
    ) {
        if (!arguments.empty()) {
            error(
                "Class '" +
                classDeclaration.name +
                "' has no constructor accepting arguments"
            );
        }
    }
    else {
        resolveConstructor(
            classDeclaration,
            arguments
        );
    }

    return {
        Type{
            ValueType::Object,
            false,
            false,
            classDeclaration.name
        },
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo
TypeChecker::checkNewArrayExpression(
    const NewArrayExpression& expression
) {
    if (expression.dimensions.empty()) {
        error(
            "Array creation requires at least one dimension"
        );
    }

    Type baseType =
        expression.elementType;

    Type currentType =
        baseType;

    while (currentType.isArray) {
        if (currentType.elementType == nullptr) {
            error(
                "Invalid array element type"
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

    for (
        const std::unique_ptr<Expression>& dimension :
        expression.dimensions
    ) {
        if (dimension == nullptr) {
            error(
                "Array dimension requires an expression"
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
            error(
                "Array dimension must have type int"
            );
        }

        if (
            size.integerLiteral.has_value() &&
            *size.integerLiteral < 0
        ) {
            error(
                "Array dimension cannot be negative"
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
            error(
                "Array literal cannot be assigned to non-array type " +
                typeName(*expectedType)
            );
        }

        if (expectedType->elementType == nullptr) {
            error(
                "Invalid expected array type"
            );
        }
    }

    if (expression.elements.empty()) {
        if (expectedType == nullptr) {
            error(
                "Cannot infer the type of an empty array literal"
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
            error(
                "Array literal contains an invalid element"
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
                error(
                    "Array element of type " +
                    (
                        element.isNullLiteral
                            ? std::string("null")
                            : typeName(element.type)
                    ) +
                    " is not assignable to " +
                    typeName(inferredElementType)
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
        error(
            "Cannot infer array element type from null"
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
                error(
                    "null cannot be used in array literal of type " +
                    typeName(inferredElementType)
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
            error(
                "Array literal elements must have the same type; got " +
                typeName(inferredElementType) +
                " and " +
                typeName(current.type)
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
    const BinaryExpression& expression
) {
    if (expression.left == nullptr) {
        error(
            "Binary expression requires a left operand"
        );
    }

    if (expression.right == nullptr) {
        error(
            "Binary expression requires a right operand"
        );
    }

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
        error(
            "null cannot be used in binary expressions"
        );
    }

    if (
        left.type.nullable ||
        right.type.nullable
    ) {
        error(
            "Binary operands must be non-nullable"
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
            error(
                "Bitwise operands must have the same type; got " +
                typeName(left.type) +
                " and " +
                typeName(right.type)
            );
        }

        if (
            left.type.valueType != ValueType::Int &&
            left.type.valueType != ValueType::Byte
        ) {
            error(
                "Bitwise operators require int or byte operands, got " +
                typeName(left.type)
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
        error(
            "Binary operands must have the same "
            "non-nullable type; got " +
            typeName(left.type) +
            " and " +
            typeName(right.type)
        );
    }

    if (
        left.type.valueType != ValueType::Int &&
        left.type.valueType != ValueType::Float &&
        left.type.valueType != ValueType::Byte &&
        !(
            left.type.valueType ==
                ValueType::String &&
            expression.operatorType ==
                BinaryOperator::Add
        )
    ) {
        error(
            "Operator is not supported for type " +
            typeName(left.type)
        );
    }

    if (
        left.type.valueType ==
            ValueType::String &&
        expression.operatorType !=
            BinaryOperator::Add
    ) {
        error(
            "Only + is supported for string"
        );
    }

    if (
        left.type.valueType ==
            ValueType::Float &&
        expression.operatorType ==
            BinaryOperator::Modulo
    ) {
        error(
            "% is not supported for float"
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
            error(
                "null supports only == and != comparisons"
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
        !sameType(
            left.type,
            right.type
        )
    ) {
        error(
            "Comparison operands must have the same "
            "type; got " +
            typeName(left.type) +
            " and " +
            typeName(right.type)
        );
    }

    if (left.type.nullable) {
        if (
            expression.operatorType !=
                ComparisonOperator::Equal &&
            expression.operatorType !=
                ComparisonOperator::NotEqual
        ) {
            error(
                "Nullable values support only == and != comparisons"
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
        right.isNullLiteral ||
        left.type.valueType != ValueType::Bool ||
        right.type.valueType != ValueType::Bool ||
        left.type.nullable ||
        right.type.nullable ||
        left.type.isArray ||
        right.type.isArray
    ) {
        error(
            "Logical operands must have type bool"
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
    const UnaryExpression& expression
) {
    if (expression.operand == nullptr) {
        error(
            "Unary expression requires an operand"
        );
    }

    const ExpressionInfo operand =
        checkExpression(
            *expression.operand
        );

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
            error(
                "! requires a non-nullable bool"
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
            (
                operand.type.valueType != ValueType::Int &&
                operand.type.valueType != ValueType::Byte
            )
        ) {
            error(
                "~ requires a non-nullable int or byte"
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
                operand.type.valueType != ValueType::Int &&
                operand.type.valueType != ValueType::Float &&
                operand.type.valueType != ValueType::Byte
            )
        ) {
            error(
                "unary + requires a non-nullable int, float, or byte"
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
        UnaryOperator::Minus
    ) {
        if (
            operand.isNullLiteral ||
            operand.type.nullable ||
            operand.type.isArray ||
            (
                operand.type.valueType != ValueType::Int &&
                operand.type.valueType != ValueType::Float
            )
        ) {
            error(
                "unary - requires a non-nullable int or float"
            );
        }

        return {
            operand.type,
            false,
            std::nullopt
        };
    }

    error(
        "Unknown unary operator"
    );
}

TypeChecker::ExpressionInfo
TypeChecker::checkIsExpression(
    const IsExpression& expression
) {
    if (expression.value == nullptr) {
        error(
            "is expression requires a value"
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
            error(
                "Invalid type in is expression"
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
        start.type.valueType != ValueType::Int ||
        end.type.valueType != ValueType::Int ||
        start.type.nullable ||
        end.type.nullable ||
        start.type.isArray ||
        end.type.isArray
    ) {
        error(
            "Range endpoints must have type int"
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

TypeChecker::ExpressionInfo
TypeChecker::checkCallExpression(
    const CallExpression& expression
) {
    if (expression.callee == nullptr) {
        error(
            "Call requires a callee"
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
        arguments.push_back(
            checkExpression(
                *argument
            )
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                expression.callee.get()
            )
    ) {
        const FunctionDeclaration& function =
            resolveFunction(
                identifier->name,
                arguments
            );

        if (!function.hasReturnType) {
            error(
                "Function '" +
                function.name +
                "' has no return type and "
                "cannot be used as an expression"
            );
        }

        return {
            function.returnType,
            false,
            std::nullopt
        };
    }

    if (
        const auto* memberAccess =
            dynamic_cast<const MemberAccessExpression*>(
                expression.callee.get()
            )
    ) {
        if (memberAccess->object == nullptr) {
            error(
                "Method call requires an object"
            );
        }

        if (
            const auto* identifier =
                dynamic_cast<const Identifier*>(
                    memberAccess->object.get()
                )
        ) {
            if (
                enums.find(
                    identifier->name
                ) != enums.end()
            ) {
                const EnumDeclaration& enumDeclaration =
                    lookupEnum(
                        identifier->name
                    );

                const FunctionDeclaration& method =
                    resolveEnumMethod(
                        enumDeclaration,
                        memberAccess->member,
                        arguments
                    );

                if (!method.hasReturnType) {
                    error(
                        "Enum method '" +
                        enumDeclaration.name +
                        "." +
                        method.name +
                        "' has no return type and "
                        "cannot be used as an expression"
                    );
                }

                return {
                    method.returnType,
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
            error(
                "Cannot call method '" +
                memberAccess->member +
                "' on null"
            );
        }

        if (
            object.type.valueType !=
            ValueType::Object ||
            object.type.isArray
        ) {
            error(
                "Method call requires an object, got " +
                typeName(object.type)
            );
        }

        if (object.type.nullable) {
            error(
                "Cannot call method '" +
                memberAccess->member +
                "' on nullable object type " +
                typeName(object.type)
            );
        }

        if (
            enums.find(
                object.type.className
            ) != enums.end()
        ) {
            const EnumDeclaration& enumDeclaration =
                lookupEnum(
                    object.type.className
                );

            const FunctionDeclaration& method =
                resolveEnumMethod(
                    enumDeclaration,
                    memberAccess->member,
                    arguments
                );

            if (!method.hasReturnType) {
                error(
                    "Enum method '" +
                    enumDeclaration.name +
                    "." +
                    method.name +
                    "' has no return type and "
                    "cannot be used as an expression"
                );
            }

            return {
                method.returnType,
                false,
                std::nullopt
            };
        }

        const ClassDeclaration& classDeclaration =
            lookupClass(
                object.type.className
            );

        const FunctionDeclaration& method =
            resolveMethod(
                classDeclaration,
                memberAccess->member,
                arguments
            );

        if (!method.hasReturnType) {
            error(
                "Method '" +
                classDeclaration.name +
                "." +
                method.name +
                "' has no return type and "
                "cannot be used as an expression"
            );
        }

        return {
            method.returnType,
            false,
            std::nullopt
        };
    }

    error(
        "Only named functions and methods can be called"
    );
}

const FunctionDeclaration&
TypeChecker::resolveFunction(
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const auto it =
        functions.find(name);

    if (it == functions.end()) {
        error(
            "Unknown function: " +
            name
        );
    }

    const FunctionDeclaration* selected =
        nullptr;

    int bestScore =
        std::numeric_limits<int>::max();

    for (
        const FunctionInfo& info :
        it->second
    ) {
        const FunctionDeclaration* function =
            info.declaration;

        if (function == nullptr) {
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

        if (
            function->parameters.size() !=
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
                function->parameters[i].type;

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
            selected = function;
            continue;
        }

        if (score == bestScore) {
            error(
                "Ambiguous call to overloaded function '" +
                name +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        error(
            "No accessible matching overload for function '" +
            name +
            "'"
        );
    }

    return *selected;
}

const FunctionDeclaration&
TypeChecker::resolveMethod(
    const ClassDeclaration& classDeclaration,
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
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
                lookupClass(
                    classDeclaration.baseClassName
                );

            return resolveMethod(
                baseClass,
                name,
                arguments
            );
        }

        error(
            "Unknown method '" +
            classDeclaration.name +
            "." +
            name +
            "'"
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
            error(
                "Ambiguous call to overloaded method '" +
                classDeclaration.name +
                "." +
                name +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        error(
            "No accessible matching overload for method '" +
            classDeclaration.name +
            "." +
            name +
            "'"
        );
    }

    return *selected;
}

const ConstructorDeclaration&
TypeChecker::resolveConstructor(
    const ClassDeclaration& classDeclaration,
    const std::vector<ExpressionInfo>& arguments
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
            const Type& parameterType =
                constructor->parameters[i].type;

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
            bestScore =
                score;

            selected =
                constructor.get();

            continue;
        }

        if (score == bestScore) {
            error(
                "Ambiguous constructor call for class '" +
                classDeclaration.name +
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

        return resolveConstructor(
            baseClass,
            arguments
        );
    }

    error(
        "No matching constructor for class '" +
        classDeclaration.name +
        "'"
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
        error(
            "Unknown method '" +
            enumDeclaration.name +
            "." +
            name +
            "'"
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
            error(
                "Ambiguous call to overloaded enum method '" +
                enumDeclaration.name +
                "." +
                name +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        error(
            "No accessible matching overload for enum method '" +
            enumDeclaration.name +
            "." +
            name +
            "'"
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

        if (
            !canAccess(
                field->visibility,
                currentPackageName,
                currentModuleName,
                &classDeclaration
            )
        ) {
            error(
                "Field '" +
                classDeclaration.name +
                "." +
                name +
                "' is not accessible"
            );
        }

        return *field;
    }

    if (classDeclaration.hasBaseClass) {
        const ClassDeclaration& baseClass =
            lookupClass(
                classDeclaration.baseClassName
            );

        return lookupField(
            baseClass,
            name
        );
    }

    error(
        "Unknown field '" +
        classDeclaration.name +
        "." +
        name +
        "'"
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
            error(
                "Field '" +
                enumDeclaration.name +
                "." +
                name +
                "' is not accessible"
            );
        }

        return *field;
    }

    error(
        "Unknown field '" +
        enumDeclaration.name +
        "." +
        name +
        "'"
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

    error(
        "Unknown enum constant '" +
        enumDeclaration.name +
        "." +
        name +
        "'"
    );
}

const ClassDeclaration&
TypeChecker::lookupClass(
    const std::string& name
) const {
    const auto it =
        classes.find(name);

    if (it == classes.end()) {
        error(
            "Unknown class: " +
            name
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
            error(
                "Ambiguous class reference: " +
                name
            );
        }

        selected =
            info.declaration;
    }

    if (selected == nullptr) {
        error(
            "No accessible class: " +
            name
        );
    }

    return *selected;
}

const EnumDeclaration&
TypeChecker::lookupEnum(
    const std::string& name
) const {
    const auto it =
        enums.find(name);

    if (it == enums.end()) {
        error(
            "Unknown enum: " +
            name
        );
    }

    const EnumDeclaration* selected =
        nullptr;

    for (
        const EnumInfo& info :
        it->second
    ) {
        if (info.declaration == nullptr) {
            continue;
        }

        if (
            !canAccessEnum(
                info.declaration->visibility,
                info.location.packageName,
                info.location.moduleName,
                nullptr
            )
        ) {
            continue;
        }

        if (selected != nullptr) {
            error(
                "Ambiguous enum reference: " +
                name
            );
        }

        selected =
            info.declaration;
    }

    if (selected == nullptr) {
        error(
            "No accessible enum: " +
            name
        );
    }

    return *selected;
}

const VariableDeclaration&
TypeChecker::lookupGlobalVariable(
    const std::string& name
) const {
    const auto it =
        globalVariables.find(name);

    if (it == globalVariables.end()) {
        error(
            "Unknown variable: " +
            name
        );
    }

    const VariableDeclaration* selected =
        nullptr;

    for (
        const GlobalVariableInfo& info :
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
            error(
                "Ambiguous global variable: " +
                name
            );
        }

        selected =
            info.declaration;
    }

    if (selected == nullptr) {
        error(
            "No accessible global variable: " +
            name
        );
    }

    return *selected;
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

bool TypeChecker::canAccessEnum(
    Visibility visibility,
    const std::string& declarationPackage,
    const std::string& declarationModule,
    const EnumDeclaration* declarationEnum
) const {
    if (declarationEnum != nullptr) {
        if (
            visibility ==
            Visibility::Public
        ) {
            return true;
        }

        return (
            currentEnum ==
            declarationEnum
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

void TypeChecker::declareVariable(
    const std::string& name,
    const Type& type
) {
    if (scopes.empty()) {
        error(
            "Internal checker error: no variable scope"
        );
    }

    VariableTable& currentScope =
        scopes.back();

    if (
        currentScope.find(name) !=
        currentScope.end()
    ) {
        error(
            "Variable already declared in this scope: " +
            name
        );
    }

    currentScope.emplace(
        name,
        type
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
            return variable->second;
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

    error(
        "Unknown variable: " +
        name
    );
}

void TypeChecker::pushScope() {
    scopes.emplace_back();
}

void TypeChecker::popScope() {
    if (scopes.empty()) {
        error(
            "Internal checker error: scope underflow"
        );
    }

    scopes.pop_back();
}

bool TypeChecker::sameType(
    const Type& left,
    const Type& right
) {
    if (
        left.valueType !=
        right.valueType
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
        left.isArray !=
        right.isArray
    ) {
        return false;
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
        return (
            left.className ==
            right.className
        );
    }

    return true;
}

bool TypeChecker::isAssignable(
    const Type& target,
    const ExpressionInfo& value
) {
    if (value.isNullLiteral) {
        return target.nullable;
    }

    if (
        sameType(
            target,
            value.type
        )
    ) {
        return true;
    }

    if (
        target.valueType ==
            ValueType::Byte &&
        !target.nullable &&
        !target.isArray &&
        value.type.valueType ==
            ValueType::Int &&
        !value.type.nullable &&
        !value.type.isArray &&
        value.integerLiteral.has_value()
    ) {
        return (
            *value.integerLiteral >= 0 &&
            *value.integerLiteral <= 255
        );
    }

    return false;
}

bool TypeChecker::isByteLiteralInRange(
    const IntegerLiteral& expression
) {
    return (
        expression.value >= 0 &&
        expression.value <= 255
    );
}

std::string TypeChecker::typeName(
    const Type& type
) {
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

        case ValueType::Object:
            name = type.className;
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
    throw std::runtime_error(
        "Type error: " +
        message
    );
}