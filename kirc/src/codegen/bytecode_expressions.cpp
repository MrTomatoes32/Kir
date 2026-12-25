#include "bytecode.hpp"

#include <algorithm>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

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

}

RegisterIndex BytecodeGenerator::generateExpression(
    const Expression& expression,
    const Type* expectedType
) {
    if (
        const auto* value =
            dynamic_cast<
                const IntegerLiteral*
            >(&expression)
    ) {
        return generateIntegerLiteral(
            *value,
            expectedType
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const FloatLiteral*
            >(&expression)
    ) {
        return generateFloatLiteral(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const StringLiteral*
            >(&expression)
    ) {
        return generateStringLiteral(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const InterpolatedString*
            >(&expression)
    ) {
        return generateInterpolatedString(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const CharLiteral*
            >(&expression)
    ) {
        return generateCharLiteral(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const BoolLiteral*
            >(&expression)
    ) {
        return generateBoolLiteral(
            *value
        );
    }

    if (
        dynamic_cast<
            const NullLiteral*
        >(&expression) != nullptr
    ) {
        return generateNullLiteral(
            NullLiteral{}
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const Identifier*
            >(&expression)
    ) {
        return generateIdentifier(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const MemberAccessExpression*
            >(&expression)
    ) {
        return generateMemberAccessExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const IndexExpression*
            >(&expression)
    ) {
        return generateIndexExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const ThisExpression*
            >(&expression)
    ) {
        return generateThisExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const ClassMethodExpression*
            >(&expression)
    ) {
        return generateClassMethodExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const NewExpression*
            >(&expression)
    ) {
        return generateNewExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const NewArrayExpression*
            >(&expression)
    ) {
        return generateNewArrayExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const ArrayLiteralExpression*
            >(&expression)
    ) {
        return generateArrayLiteralExpression(
            *value,
            expectedType
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const BinaryExpression*
            >(&expression)
    ) {
        return generateBinaryExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const ComparisonExpression*
            >(&expression)
    ) {
        return generateComparisonExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const LogicalExpression*
            >(&expression)
    ) {
        return generateLogicalExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const UnaryExpression*
            >(&expression)
    ) {
        return generateUnaryExpression(
            *value,
            expectedType
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const AwaitExpression*
            >(&expression)
    ) {
        return generateAwaitExpression(*value);
    }

    if (
        const auto* value =
            dynamic_cast<
                const IsExpression*
            >(&expression)
    ) {
        return generateIsExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const RangeExpression*
            >(&expression)
    ) {
        return generateRangeExpression(
            *value
        );
    }

    if (
        const auto* value =
            dynamic_cast<
                const CallExpression*
            >(&expression)
    ) {
        return generateCallExpression(
            *value
        );
    }

    BytecodeError::error(
        DiagnosticKind::CodegenError,
        "Unsupported expression in bytecode generator"
    );
}

RegisterIndex BytecodeGenerator::generateIntegerLiteral(
    const IntegerLiteral& expression,
    const Type* expectedType
) {
    const RegisterIndex result =
        allocateRegister();

    Type customPrimitiveBase;
    const Type* literalExpectedType =
        expectedType;

    if (
        literalExpectedType != nullptr &&
        literalExpectedType->valueType == ValueType::Object &&
        !literalExpectedType->isArray &&
        !literalExpectedType->isGenericParameter &&
        customPrimitiveDeclarations.contains(
            literalExpectedType->className
        )
    ) {
        const CustomPrimitiveDeclaration& declaration =
            lookupCustomPrimitive(
                literalExpectedType->className
            );

        if (declaration.hasBaseType) {
            customPrimitiveBase =
                declaration.baseType;

            literalExpectedType =
                &customPrimitiveBase;
        }
    }

    ValueType type =
        ValueType::Int;

    if (
        literalExpectedType != nullptr &&
        !literalExpectedType->isArray
    ) {
        type =
            literalExpectedType->valueType;
    }

    switch (type) {
        case ValueType::Byte:
            if (
                expression.value <
                    std::numeric_limits<std::int8_t>::min() ||
                expression.value >
                    std::numeric_limits<std::int8_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside byte range"
                );
            }

            break;

        case ValueType::UByte:
            if (
                expression.value < 0 ||
                expression.value >
                    std::numeric_limits<std::uint8_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside ubyte range"
                );
            }

            break;

        case ValueType::Short:
            if (
                expression.value <
                    std::numeric_limits<std::int16_t>::min() ||
                expression.value >
                    std::numeric_limits<std::int16_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside short range"
                );
            }

            break;

        case ValueType::UShort:
            if (
                expression.value < 0 ||
                expression.value >
                    std::numeric_limits<std::uint16_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside ushort range"
                );
            }

            break;

        case ValueType::Int:
            if (
                expression.value <
                    std::numeric_limits<std::int32_t>::min() ||
                expression.value >
                    std::numeric_limits<std::int32_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside int range"
                );
            }

            break;

        case ValueType::UInt:
            if (
                expression.value < 0 ||
                expression.value >
                    std::numeric_limits<std::uint32_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside uint range"
                );
            }

            break;

        case ValueType::Long:
            break;

        case ValueType::ULong:
            if (expression.value < 0) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside ulong range"
                );
            }

            break;

        case ValueType::Size:
            if (
                sizeof(std::intptr_t) == 4
            ) {
                if (
                    expression.value <
                        std::numeric_limits<std::int32_t>::min() ||
                    expression.value >
                        std::numeric_limits<std::int32_t>::max()
                ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside size range"
                );
                }
            }

            break;

        case ValueType::USize:
            if (
                expression.value < 0
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside usize range"
                );
            }

            if (
                sizeof(std::uintptr_t) == 4 &&
                static_cast<std::uint64_t>(
                    expression.value
                ) >
                    std::numeric_limits<std::uint32_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside usize range"
                );
            }

            break;

        default:
            break;
    }

    Constant constant;

    switch (type) {
        case ValueType::Byte:
            constant =
                static_cast<std::int8_t>(
                    expression.value
                );
            break;

        case ValueType::UByte:
            constant =
                static_cast<std::uint8_t>(
                    expression.value
                );
            break;

        case ValueType::Short:
            constant =
                static_cast<std::int16_t>(
                    expression.value
                );
            break;

        case ValueType::UShort:
            constant =
                static_cast<std::uint16_t>(
                    expression.value
                );
            break;

        case ValueType::Int:
            constant =
                static_cast<std::int32_t>(
                    expression.value
                );
            break;

        case ValueType::UInt:
            constant =
                static_cast<std::uint32_t>(
                    expression.value
                );
            break;

        case ValueType::Long:
            constant =
                static_cast<std::int64_t>(
                    expression.value
                );
            break;

        case ValueType::ULong:
            constant =
                static_cast<std::uint64_t>(
                    expression.value
                );
            break;

        case ValueType::Size:
            constant =
                KirSize{
                    static_cast<std::intptr_t>(
                        expression.value
                    )
                };
            break;

        case ValueType::USize:
            constant =
                KirUSize{
                    static_cast<std::uintptr_t>(
                        expression.value
                    )
                };
            break;

        case ValueType::Float:
            constant =
                static_cast<double>(
                    expression.value
                );
            break;

        default:
            constant =
                static_cast<std::int32_t>(
                    expression.value
                );
            break;
    }

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            std::move(constant)
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        result,
        0,
        0,
        constantIndex
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateFloatLiteral(
    const FloatLiteral& expression
) {
    const RegisterIndex result =
        allocateRegister();

    const std::uint16_t constant =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        result,
        0,
        0,
        constant
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateStringLiteral(
    const StringLiteral& expression
) {
    const RegisterIndex result =
        allocateRegister();

    const std::uint16_t constant =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        result,
        0,
        0,
        constant
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateInterpolatedString(
    const InterpolatedString& expression
) {
    StringLiteral emptyString;
    emptyString.value = "";

    RegisterIndex result =
        generateStringLiteral(emptyString);

    for (
        const InterpolatedStringPart& part :
        expression.parts
    ) {
        RegisterIndex valueRegister = 0;

        if (part.expression != nullptr) {
            valueRegister =
                generateExpression(
                    *part.expression
                );
        }
        else {
            StringLiteral literal;
            literal.value = part.text;

            valueRegister =
                generateStringLiteral(literal);
        }

        const RegisterIndex concatenated =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::ADD,
            concatenated,
            result,
            valueRegister,
            0
        });

        result = concatenated;
    }

    return result;
}

RegisterIndex BytecodeGenerator::generateCharLiteral(
    const CharLiteral& expression
) {
    const RegisterIndex result =
        allocateRegister();

    const std::uint16_t constant =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        result,
        0,
        0,
        constant
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateBoolLiteral(
    const BoolLiteral& expression
) {
    const RegisterIndex result =
        allocateRegister();

    const std::uint16_t constant =
        bytecode.constantPool.add(
            expression.value
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        result,
        0,
        0,
        constant
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateNullLiteral(
    const NullLiteral&
) {
    const RegisterIndex result =
        allocateRegister();

    const std::uint16_t constant =
        bytecode.constantPool.add(
            NullValue{}
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        result,
        0,
        0,
        constant
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateIdentifier(
    const Identifier& expression
) {
    const auto localIt =
        variables.find(
            expression.name
        );

    if (localIt != variables.end()) {
        return localIt->second.reg;
    }

    const auto globalIndex =
        resolveGlobalVariableIndex(
            expression.name
        );

    if (globalIndex.has_value()) {
        const RegisterIndex destination =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::LOAD_GLOBAL,
            destination,
            0,
            0,
            *globalIndex
        });

        return destination;
    }

    const FunctionDeclaration* selectedFunction =
        nullptr;

    std::uint16_t selectedIndex = 0;

    for (
        const auto& [key, function] :
        functionDeclarations
    ) {
        (void)key;

        if (
            function == nullptr ||
            function->name != expression.name
        ) {
            continue;
        }

        const auto indexIt =
            functionIndices.find(
                function
            );

        if (
            indexIt == functionIndices.end()
        ) {
            continue;
        }

        if (
            selectedFunction != nullptr
        ) {
            BytecodeError::error(
                DiagnosticKind::AmbiguousOverload,
                "Ambiguous function reference '" +
                expression.name +
                "'"
            );
        }

        selectedFunction =
            function;

        selectedIndex =
            indexIt->second;
    }

    if (selectedFunction != nullptr) {
        const RegisterIndex destination =
            allocateRegister();

        const std::uint16_t constant =
            bytecode.constantPool.add(
                selectedIndex
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            destination,
            0,
            0,
            constant
        });

        return destination;
    }

    BytecodeError::error(
        DiagnosticKind::UndefinedVariable,
        "Undefined variable '" +
        expression.name +
        "'"
    );

    return 0;
}

RegisterIndex BytecodeGenerator::generateThisExpression(
    const ThisExpression&
) {
    if (
        currentClass == nullptr &&
        currentEnum == nullptr &&
        currentCustomPrimitive == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidThis,
            "'this' is only available inside a class, enum or custom primitive"
        );
    }

    return thisRegister;
}

RegisterIndex BytecodeGenerator::generateClassMethodExpression(
    const ClassMethodExpression& expression
) {
    if (currentClass == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidMethodCall,
            "Class-qualified method call is only allowed inside a class"
        );
    }

    std::vector<ExpressionInfo> arguments;

    const FunctionDeclaration& method =
        resolveClassMethod(
            expression,
            arguments
        );

    return thisRegister;
}

RegisterIndex BytecodeGenerator::generateMemberAccessExpression(
    const MemberAccessExpression& expression
) {
    if (expression.object == nullptr) {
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
                expression.object.get()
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
            enumInfo != nullptr
        ) {
            const auto constantIt =
                enumInfo->constantIndices.find(
                    expression.member
                );

            if (
                constantIt != enumInfo->constantIndices.end()
            ) {
                const std::string globalName =
                    enumConstantGlobalName(
                        enumInfo->name,
                        expression.member
                    );

                std::optional<std::uint16_t> globalIndex;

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

                        const bool containsEnum =
                            std::any_of(
                                module.enums.begin(),
                                module.enums.end(),
                                [&enumInfo](
                                    const ::EnumInfo& binaryEnum
                                ) {
                                    return binaryEnum.name ==
                                        enumInfo->name;
                                }
                            );

                        if (!containsEnum) {
                            continue;
                        }

                        for (
                            const GlobalVariableInfo& global :
                            module.globals
                        ) {
                            if (global.name != globalName) {
                                continue;
                            }

                            const auto globalIt =
                                globalVariables.find(
                                    globalVariableKey(
                                        global.moduleName,
                                        global.name
                                    )
                                );

                            if (
                                globalIt !=
                                globalVariables.end()
                            ) {
                                globalIndex =
                                    globalIt->second;
                                break;
                            }
                        }

                        if (globalIndex.has_value()) {
                            break;
                        }
                    }
                }

                if (!globalIndex.has_value()) {
                    const auto globalIt =
                        globalVariables.find(
                            globalVariableKey(
                                enumInfo->moduleName,
                                globalName
                            )
                        );

                    if (
                        globalIt != globalVariables.end()
                    ) {
                        globalIndex =
                            globalIt->second;
                    }
                }

                if (!globalIndex.has_value()) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Internal error: enum constant global not found"
                    );
                }

                const RegisterIndex result =
                    allocateRegister();

                bytecode.instructions.push_back({
                    OpCode::LOAD_GLOBAL,
                    result,
                    0,
                    0,
                    *globalIndex
                });

                return result;
            }
        }
    }

    const ExpressionInfo objectInfo =
        expressionInfo(
            *expression.object
        );

    if (
        expression.member == "length"
    ) {
        if (!objectInfo.type.isArray) {
            BytecodeError::error(
                DiagnosticKind::NotAnArray,
                "Property 'length' requires an array"
            );
        }

        const RegisterIndex objectRegister =
            generateExpression(
                *expression.object
            );

        const RegisterIndex result =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::ARRAY_LENGTH,
            result,
            objectRegister
        });

        return result;
    }

    if (
        objectInfo.type.valueType !=
        ValueType::Object
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidFieldAccess,
            "Member access requires an object"
        );
    }

    const ClassInfo& classInfo =
        getClassInfo(
            objectInfo.type.className
        );

    const FieldInfo& field =
        getFieldInfo(
            classInfo,
            expression.member
        );

    const RegisterIndex objectRegister =
        generateExpression(
            *expression.object
        );

    const RegisterIndex result =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::GET_FIELD,
        result,
        objectRegister,
        0,
        field.index
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateIndexExpression(
    const IndexExpression& expression
) {
    if (
        expression.object == nullptr ||
        expression.index == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidIndexOperation,
            "Invalid index expression"
        );
    }

    const ExpressionInfo objectInfo =
        expressionInfo(
            *expression.object
        );

    if (!objectInfo.type.isArray) {
        BytecodeError::error(
            DiagnosticKind::NotAnArray,
            "Indexing requires an array"
        );
    }

    const RegisterIndex objectRegister =
        generateExpression(
            *expression.object
        );

    const RegisterIndex indexRegister =
        generateExpression(
            *expression.index
        );

    const RegisterIndex result =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::GET_INDEX,
        result,
        objectRegister,
        indexRegister
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateNewExpression(
    const NewExpression& expression
) {
    const auto sourceClassIt =
        classDeclarations.find(
            expression.className
        );

    const bool hasGenericSourceDeclaration =
        sourceClassIt != classDeclarations.end() &&
        sourceClassIt->second != nullptr &&
        !sourceClassIt->second->genericParameters.empty();

    if (
        binaryModuleGraph != nullptr &&
        !hasGenericSourceDeclaration
    ) {
        const ModuleInfo* binaryModule = nullptr;
        const ClassInfo* binaryClass = nullptr;

        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            (void)modulePath;

            for (
                const ClassInfo& classInfo :
                module.classes
            ) {
                if (
                    classInfo.name !=
                    expression.className
                ) {
                    continue;
                }

                if (binaryClass != nullptr) {
                    BytecodeError::error(
                        DiagnosticKind::AmbiguousOverload,
                        "Ambiguous imported class '" + expression.className + "'"
                    );
                }

                binaryModule = &module;
                binaryClass = &classInfo;
            }
        }

        const auto sourceClassIt =
            classDeclarations.find(
                expression.className
            );

        const bool hasGenericSourceDeclaration =
            sourceClassIt != classDeclarations.end() &&
            sourceClassIt->second != nullptr &&
            !sourceClassIt->second->genericParameters.empty();

        if (
            binaryClass != nullptr &&
            !hasGenericSourceDeclaration
        ) {
            const FunctionInfo* constructor = nullptr;

            for (
                const FunctionInfo& function :
                binaryModule->functions
            ) {
                if (
                    function.ownerClass ==
                        expression.className &&
                    function.isConstructor
                ) {
                    if (
                        function.parameterTypes.size() !=
                        expression.arguments.size() + 1
                    ) {
                        continue;
                    }

                    bool matches = true;

                    for (
                        std::size_t i = 0;
                        i < expression.arguments.size();
                        ++i
                    ) {
                        const ExpressionInfo argumentInfo =
                            expressionInfo(
                                *expression.arguments[i]
                            );

                        if (
                            !isAssignable(
                                function.parameterTypes[i + 1],
                                argumentInfo
                            )
                        ) {
                            matches = false;
                            break;
                        }
                    }

                    if (!matches) {
                        continue;
                    }

                    if (constructor != nullptr) {
                        BytecodeError::error(
                            DiagnosticKind::AmbiguousConstructor,
                            "Ambiguous constructor for imported class '" +
                                expression.className + "'"
                        );
                    }

                    constructor = &function;
                }
            }

            if (constructor == nullptr) {
                BytecodeError::error(
                    DiagnosticKind::NoMatchingConstructor,
                    "No matching constructor for imported class '" +
                        expression.className + "'"
                );
            }

            std::uint16_t functionIndex = 0;
            bool foundImport = false;

            for (
                const BytecodeImport& import :
                bytecode.imports
            ) {
                if (
                    import.functionIndex >=
                    bytecode.functions.size()
                ) {
                    continue;
                }

                const FunctionInfo& info =
                    bytecode.functions[
                        import.functionIndex
                    ];

                if (
                    import.moduleName ==
                        binaryModule->moduleName &&
                    import.functionName ==
                        constructor->name &&
                    import.ownerClass ==
                        constructor->ownerClass &&
                    import.isConstructor &&
                    info.parameterTypes.size() ==
                        constructor->parameterTypes.size() &&
                    signatureName(
                        info.name,
                        info.parameterTypes
                    ) ==
                        signatureName(
                            constructor->name,
                            constructor->parameterTypes
                        )
                ) {
                    functionIndex =
                        import.functionIndex;

                    foundImport = true;
                    break;
                }
            }

            if (!foundImport) {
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

                functionIndex =
                    static_cast<
                        std::uint16_t
                    >(
                        bytecode.functions.size()
                    );

                FunctionInfo info =
                    *constructor;

                info.address = 0;
                info.registerCount = 0;
                info.genericArguments.clear();

                bytecode.functions.push_back(
                    std::move(info)
                );

                BytecodeImport import;

                import.functionIndex =
                    functionIndex;

                import.moduleName =
                    binaryModule->moduleName;

                import.functionName =
                    constructor->name;

                import.ownerClass =
                    constructor->ownerClass;

                import.isConstructor =
                    true;

                bytecode.imports.push_back(
                    std::move(import)
                );
            }

            const RegisterIndex objectRegister =
                allocateRegister();

            bytecode.instructions.push_back({
                OpCode::NEW_OBJECT,
                objectRegister,
                0,
                0,
                binaryClass->id
            });

            std::vector<RegisterIndex> argumentRegisters;

            argumentRegisters.reserve(
                expression.arguments.size() + 1
            );

            argumentRegisters.push_back(
                objectRegister
            );

            for (
                std::size_t i = 0;
                i < expression.arguments.size();
                ++i
            ) {
                argumentRegisters.push_back(
                    generateExpression(
                        *expression.arguments[i],
                        &constructor->parameterTypes[i + 1]
                    )
                );
            }

            if (
                argumentRegisters.size() >
                std::numeric_limits<std::uint8_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::WrongConstructorArgumentCount,
                    "Too many constructor arguments"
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

            const RegisterIndex argumentBase =
                callRegisters.empty()
                    ? 0
                    : callRegisters.front();

            bytecode.instructions.push_back({
                OpCode::CALL,
                constructorResultRegister,
                argumentBase,
                static_cast<std::uint16_t>(
                    callRegisters.size()
                ),
                functionIndex
            });

            return objectRegister;
        }
    }

    const ClassDeclaration& classDeclaration =
        lookupClass(
            expression.className
        );

    if (
        enums.contains(
            expression.className
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidConstructor,
            "Enum '" + expression.className + "' cannot be instantiated"
        );
    }

    std::vector<Type> resolvedTypeArguments =
        expression.typeArguments;

    if (
        currentClass != nullptr &&
        !currentClass->genericParameters.empty()
    ) {
        const auto thisIt =
            variables.find("this");

        if (thisIt != variables.end()) {
            const std::vector<Type>& classArguments =
                thisIt->second.type.genericArguments;

            if (
                classArguments.size() ==
                currentClass->genericParameters.size()
            ) {
                for (Type& type : resolvedTypeArguments) {
                    type =
                        substituteGenericType(
                            type,
                            currentClass->genericParameters,
                            classArguments
                        );
                }
            }
        }
    }

    if (
        currentFunction != nullptr &&
        !currentFunction->genericParameters.empty() &&
        currentFunctionIndex < bytecode.functions.size()
    ) {
        const std::vector<Type>& functionArguments =
            bytecode.functions[
                currentFunctionIndex
            ].genericArguments;

        if (
            functionArguments.size() ==
            currentFunction->genericParameters.size()
        ) {
            for (Type& type : resolvedTypeArguments) {
                type =
                    substituteGenericType(
                        type,
                        currentFunction->genericParameters,
                        functionArguments
                    );
            }
        }
    }

    if (
        classDeclaration.genericParameters.size() !=
        resolvedTypeArguments.size()
    ) {
        BytecodeError::error(
            DiagnosticKind::WrongGenericArgumentCount,
            "Generic argument count mismatch for class '" +
                expression.className + "'"
        );
    }

    std::vector<ExpressionInfo> arguments;

    arguments.reserve(
        expression.arguments.size()
    );

    for (
        const auto& argument :
        expression.arguments
    ) {
        if (argument == nullptr) {
            BytecodeError::error(
                DiagnosticKind::InvalidConstructorCall,
                "Constructor argument cannot be null"
            );
        }

        arguments.push_back(
            expressionInfo(
                *argument
            )
        );
    }

    const ConstructorDeclaration& constructor =
        resolveConstructor(
            classDeclaration,
            arguments,
            resolvedTypeArguments
        );

    std::uint16_t classIndex;

    if (
        resolvedTypeArguments.empty()
    ) {
        const ClassInfo& classInfo =
            getClassInfo(
                expression.className
            );

        classIndex =
            classInfo.id;
    }
    else {
        classIndex =
            specializeClass(
                classDeclaration,
                resolvedTypeArguments
            );
    }

    const RegisterIndex objectRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::NEW_OBJECT,
        objectRegister,
        0,
        0,
        classIndex
    });

    std::vector<RegisterIndex> argumentRegisters;

    argumentRegisters.reserve(
        expression.arguments.size() + 1
    );

    argumentRegisters.push_back(
        objectRegister
    );

    for (
        std::size_t i = 0;
        i < expression.arguments.size();
        ++i
    ) {
        Type parameterType =
            constructor.parameters[i].type;

        if (
            !resolvedTypeArguments.empty()
        ) {
            parameterType =
                substituteGenericType(
                    parameterType,
                    classDeclaration.genericParameters,
                    resolvedTypeArguments
                );
        }

        argumentRegisters.push_back(
            generateExpression(
                *expression.arguments[i],
                &parameterType
            )
        );
    }

    const auto constructorIt =
        constructorIndices.find(
            &constructor
        );

    if (
        constructorIt ==
        constructorIndices.end()
    ) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Internal error: constructor not registered"
        );
    }

    if (
        argumentRegisters.size() >
        std::numeric_limits<std::uint8_t>::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::WrongConstructorArgumentCount,
            "Too many constructor arguments"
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

    const RegisterIndex argumentBase =
        callRegisters.empty()
            ? 0
            : callRegisters.front();

    bytecode.instructions.push_back({
        OpCode::CALL,
        constructorResultRegister,
        argumentBase,
        static_cast<std::uint16_t>(
            callRegisters.size()
        ),
        constructorIt->second
    });

    return objectRegister;
}

RegisterIndex BytecodeGenerator::generateNewArrayExpression(
    const NewArrayExpression& expression
) {
    if (expression.dimensions.empty()) {
        BytecodeError::error(
            DiagnosticKind::InvalidArrayInitializer,
            "Array creation requires at least one dimension"
        );
    }

    const RegisterIndex result =
        allocateRegister();

    for (
        const auto& dimension :
        expression.dimensions
    ) {
        if (dimension == nullptr) {
            BytecodeError::error(
                DiagnosticKind::InvalidArrayIndex,
                "Array dimension cannot be null"
            );
        }

        const ExpressionInfo dimensionInfo =
            expressionInfo(
                *dimension
            );

        if (
            dimensionInfo.type.valueType !=
                ValueType::Int ||
            dimensionInfo.type.nullable ||
            dimensionInfo.type.isArray
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidArrayIndex,
                "Array dimension must be a non-nullable int"
            );
        }
    }

    const RegisterIndex dimensionRegister =
        generateExpression(
            *expression.dimensions.front()
        );

    bytecode.instructions.push_back({
        OpCode::NEW_ARRAY,
        result,
        dimensionRegister,
        0,
        0
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateArrayLiteralExpression(
    const ArrayLiteralExpression& expression,
    const Type* expectedType
) {
    if (
        expression.elements.empty() &&
        (
            expectedType == nullptr ||
            !expectedType->isArray ||
            expectedType->elementType == nullptr
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::CannotInferType,
            "Cannot infer type of empty array literal"
        );
    }

    Type elementType;

    if (
        expectedType != nullptr &&
        expectedType->isArray &&
        expectedType->elementType != nullptr
    ) {
        elementType =
            *expectedType->elementType;
    }
    else {
        elementType =
            expressionInfo(
                *expression.elements.front()
            ).type;
    }

    const RegisterIndex lengthRegister =
        allocateRegister();

    const std::uint16_t lengthConstant =
        bytecode.constantPool.add(
            static_cast<std::int64_t>(
                expression.elements.size()
            )
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        lengthRegister,
        0,
        0,
        lengthConstant
    });

    const RegisterIndex arrayRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::NEW_ARRAY,
        arrayRegister,
        lengthRegister
    });

    for (
        std::size_t i = 0;
        i < expression.elements.size();
        ++i
    ) {
        const RegisterIndex indexRegister =
            allocateRegister();

        const std::uint16_t indexConstant =
            bytecode.constantPool.add(
                static_cast<std::int64_t>(
                    i
                )
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            indexRegister,
            0,
            0,
            indexConstant
        });

        const RegisterIndex valueRegister =
            generateExpression(
                *expression.elements[i],
                &elementType
            );

        bytecode.instructions.push_back({
            OpCode::SET_INDEX,
            valueRegister,
            arrayRegister,
            indexRegister,
            0
        });
    }

    return arrayRegister;
}

RegisterIndex BytecodeGenerator::generateBinaryExpression(
    const BinaryExpression& expression
) {
    if (
        expression.left == nullptr ||
        expression.right == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBinaryOperation,
            "Binary expression requires two operands"
        );
    }

    const ExpressionInfo leftInfo =
        expressionInfo(
            *expression.left
        );

    const ExpressionInfo rightInfo =
        expressionInfo(
            *expression.right
        );

    const Type* leftExpectedType = nullptr;
    const Type* rightExpectedType = nullptr;

    if (
        leftInfo.integerLiteral.has_value() &&
        !rightInfo.integerLiteral.has_value()
    ) {
        leftExpectedType =
            &rightInfo.type;
    }

    if (
        rightInfo.integerLiteral.has_value() &&
        !leftInfo.integerLiteral.has_value()
    ) {
        rightExpectedType =
            &leftInfo.type;
    }

    const RegisterIndex left =
        generateExpression(
            *expression.left,
            leftExpectedType
        );

    const RegisterIndex right =
        generateExpression(
            *expression.right,
            rightExpectedType
        );

    const RegisterIndex result =
        allocateRegister();

    OpCode opcode;

    switch (expression.operatorType) {
        case BinaryOperator::Add:
            opcode = OpCode::ADD;
            break;

        case BinaryOperator::Subtract:
            opcode = OpCode::SUB;
            break;

        case BinaryOperator::Multiply:
            opcode = OpCode::MUL;
            break;

        case BinaryOperator::Divide:
            opcode = OpCode::DIV;
            break;

        case BinaryOperator::Modulo:
            opcode = OpCode::MOD;
            break;

        case BinaryOperator::BitAnd:
            opcode = OpCode::BIT_AND;
            break;

        case BinaryOperator::BitOr:
            opcode = OpCode::BIT_OR;
            break;

        case BinaryOperator::BitXor:
            opcode = OpCode::BIT_XOR;
            break;

        case BinaryOperator::ShiftLeft:
            opcode = OpCode::SHIFT_LEFT;
            break;

        case BinaryOperator::ShiftRight:
            opcode = OpCode::SHIFT_RIGHT;
            break;
    }

    bytecode.instructions.push_back({
        opcode,
        result,
        left,
        right
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateComparisonExpression(
    const ComparisonExpression& expression
) {
    if (
        expression.left == nullptr ||
        expression.right == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidComparison,
            "Comparison requires two operands"
        );
    }

    const ExpressionInfo leftInfo =
        expressionInfo(
            *expression.left
        );

    const ExpressionInfo rightInfo =
        expressionInfo(
            *expression.right
        );

    const Type* leftExpectedType = nullptr;
    const Type* rightExpectedType = nullptr;

    if (
        leftInfo.integerLiteral.has_value()
    ) {
        leftExpectedType =
            &rightInfo.type;
    }

    if (
        rightInfo.integerLiteral.has_value()
    ) {
        rightExpectedType =
            &leftInfo.type;
    }

    const RegisterIndex left =
        generateExpression(
            *expression.left,
            leftExpectedType
        );

    const RegisterIndex right =
        generateExpression(
            *expression.right,
            rightExpectedType
        );

    const RegisterIndex result =
        allocateRegister();

    OpCode opcode;

    switch (expression.operatorType) {
        case ComparisonOperator::Equal:
            opcode = OpCode::EQ;
            break;

        case ComparisonOperator::NotEqual:
            opcode = OpCode::NE;
            break;

        case ComparisonOperator::Less:
            opcode = OpCode::LT;
            break;

        case ComparisonOperator::Greater:
            opcode = OpCode::GT;
            break;

        case ComparisonOperator::LessEqual:
            opcode = OpCode::LE;
            break;

        case ComparisonOperator::GreaterEqual:
            opcode = OpCode::GE;
            break;
    }

    bytecode.instructions.push_back({
        opcode,
        result,
        left,
        right
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateLogicalExpression(
    const LogicalExpression& expression
) {
    if (
        expression.left == nullptr ||
        expression.right == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidLogicalOperation,
            "Logical expression requires two operands"
        );
    }

    if (
        expression.operatorType != LogicalOperator::And &&
        expression.operatorType != LogicalOperator::Or
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidLogicalOperation,
            "Unsupported logical operator"
        );
    }

    const RegisterIndex left =
        generateExpression(
            *expression.left
        );

    const ConditionFacts leftFacts =
        collectConditionFacts(
            *expression.left
        );

    const RegisterIndex result =
        allocateRegister();

    if (
        expression.operatorType ==
        LogicalOperator::And
    ) {
        const std::size_t jumpIfFalse =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP_IF_FALSE,
            0,
            left,
            0,
            0
        });

        smartCastScopes.emplace_back();

        applySmartCastFacts(
            leftFacts.whenTrue
        );

        const RegisterIndex right =
            generateExpression(
                *expression.right
            );

        smartCastScopes.pop_back();

        bytecode.instructions.push_back({
            OpCode::MOVE,
            result,
            right
        });

        const std::size_t jumpToEnd =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP,
            0,
            0,
            0,
            0
        });

        const std::size_t falseTarget =
            bytecode.instructions.size();

        const std::uint16_t falseConstant =
            bytecode.constantPool.add(false);

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            result,
            0,
            0,
            falseConstant
        });

        const std::size_t end =
            bytecode.instructions.size();

        bytecode.instructions[jumpIfFalse].operand =
            instructionAddress(
                falseTarget
            );

        bytecode.instructions[jumpToEnd].operand =
            instructionAddress(
                end
            );

        return result;
    }

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        left,
        0,
        0
    });

    const std::uint16_t trueConstant =
        bytecode.constantPool.add(true);

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        result,
        0,
        0,
        trueConstant
    });

    const std::size_t jumpToEnd =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    const std::size_t rightTarget =
        bytecode.instructions.size();

    bytecode.instructions[jumpIfFalse].operand =
        instructionAddress(
            rightTarget
        );

    smartCastScopes.emplace_back();

    applySmartCastFacts(
        leftFacts.whenFalse
    );

    const RegisterIndex right =
        generateExpression(
            *expression.right
        );

    smartCastScopes.pop_back();

    bytecode.instructions.push_back({
        OpCode::MOVE,
        result,
        right
    });

    const std::size_t end =
        bytecode.instructions.size();

    bytecode.instructions[jumpToEnd].operand =
        instructionAddress(
            end
        );

    return result;
}

RegisterIndex BytecodeGenerator::generateUnaryExpression(
    const UnaryExpression& expression,
    const Type* expectedType
) {
    if (expression.operand == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidUnaryOperation,
            "Unary expression requires an operand"
        );
    }

    if (
        expression.operatorType == UnaryOperator::Minus
    ) {
        if (
            const auto* literal =
                dynamic_cast<const IntegerLiteral*>(
                    expression.operand.get()
                )
        ) {
            if (
                literal->value ==
                std::numeric_limits<long long>::min()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidLiteral,
                    "Integer literal is outside supported range"
                );
            }

            IntegerLiteral negativeLiteral;
            negativeLiteral.value = -literal->value;

            return generateIntegerLiteral(
                negativeLiteral,
                expectedType
            );
        }
    }

    if (
        expression.operatorType == UnaryOperator::Increment ||
        expression.operatorType == UnaryOperator::Decrement
    ) {
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                expression.operand.get()
            );

        if (identifier == nullptr) {
            BytecodeError::error(
                DiagnosticKind::InvalidUnaryOperation,
                "++ and -- currently require a variable"
            );
        }

        const RegisterIndex variableRegister =
            generateExpression(
                *expression.operand
            );

        Type variableType;
        const auto localIt =
            variables.find(identifier->name);

        const bool isLocal =
            localIt != variables.end();

        std::optional<std::uint16_t> globalIndex;

        if (isLocal) {
            variableType = localIt->second.type;
        } else {
            globalIndex =
                resolveGlobalVariableIndex(
                    identifier->name
                );

            if (!globalIndex.has_value()) {
                BytecodeError::error(
                    DiagnosticKind::InvalidUnaryOperation,
                    "Cannot resolve type of variable '" +
                    identifier->name + "'"
                );
            }

            variableType =
                bytecode.globals[*globalIndex].type;
        }

        RegisterIndex previousRegister = 0;

        if (expression.postfix) {
            previousRegister = allocateRegister();

            bytecode.instructions.push_back({
                OpCode::MOVE,
                previousRegister,
                variableRegister
            });
        }

        IntegerLiteral one;
        one.value = 1;

        const RegisterIndex oneRegister =
            generateIntegerLiteral(
                one,
                &variableType
            );

        const RegisterIndex resultRegister =
            allocateRegister();

        bytecode.instructions.push_back({
            expression.operatorType == UnaryOperator::Increment
                ? OpCode::ADD
                : OpCode::SUB,
            resultRegister,
            variableRegister,
            oneRegister
        });

        if (isLocal) {
            bytecode.instructions.push_back({
                OpCode::MOVE,
                variableRegister,
                resultRegister
            });
        } else {
            bytecode.instructions.push_back({
                OpCode::STORE_GLOBAL,
                0,
                resultRegister,
                0,
                *globalIndex
            });
        }

        return expression.postfix
            ? previousRegister
            : resultRegister;
    }

    const RegisterIndex operand =
        generateExpression(
            *expression.operand,
            expectedType
        );

    switch (expression.operatorType) {
        case UnaryOperator::Plus:
            return operand;

        case UnaryOperator::Not: {
            const RegisterIndex result = allocateRegister();

            bytecode.instructions.push_back({
                OpCode::NOT,
                result,
                operand
            });

            return result;
        }

        case UnaryOperator::Tilde: {
            const RegisterIndex result = allocateRegister();

            bytecode.instructions.push_back({
                OpCode::BIT_NOT,
                result,
                operand
            });

            return result;
        }

        case UnaryOperator::Minus: {
            const RegisterIndex result = allocateRegister();

            bytecode.instructions.push_back({
                OpCode::NEGATE,
                result,
                operand
            });

            return result;
        }

        case UnaryOperator::Increment:
        case UnaryOperator::Decrement:
            break;
    }

    BytecodeError::error(
        DiagnosticKind::InvalidUnaryOperation,
        "Unsupported unary operator"
    );
}

RegisterIndex BytecodeGenerator::generateAwaitExpression(
    const AwaitExpression& expression
) {
    if (expression.operand == nullptr) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "Await expression requires a task"
        );
    }

    const RegisterIndex taskRegister =
        generateExpression(*expression.operand);

    const RegisterIndex resultRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::AWAIT,
        resultRegister,
        taskRegister
    });

    return resultRegister;
}

RegisterIndex BytecodeGenerator::generateIsExpression(
    const IsExpression& expression
) {
    if (expression.value == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidComparison,
            "'is' expression requires a value"
        );
    }

    const RegisterIndex value =
        generateExpression(
            *expression.value
        );

    const RegisterIndex result =
        allocateRegister();

    const Type& targetType =
        expression.type;

    IsTargetKind targetKind;

    std::uint16_t targetOperand = 0;

    if (
        targetType.isArray
    ) {
        targetKind =
            IsTargetKind::ValueType;

        targetOperand =
            static_cast<std::uint16_t>(
                ValueType::Object
            ) + 1;
    }
    else if (
        targetType.isGenericParameter
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidGenericArgument,
            "Generic parameter cannot be used as an 'is' target"
        );
    }
    else if (
        targetType.valueType ==
        ValueType::Object
    ) {
        targetKind =
            IsTargetKind::Class;

        if (
            !targetType.genericArguments.empty()
        ) {
            const ClassDeclaration& classDeclaration =
                lookupClass(
                    targetType.className
                );

            targetOperand =
                specializeClass(
                    classDeclaration,
                    targetType.genericArguments
                );
        }
        else {
            const auto classIt =
                classes.find(
                    targetType.className
                );

            if (
                classIt == classes.end()
            ) {
                BytecodeError::error(
                    DiagnosticKind::UnknownType,
                    "Unknown type in 'is' expression: " + targetType.className
                );
            }

            targetOperand =
                classIt->second;
        }
    }
    else {
        targetKind =
            IsTargetKind::ValueType;

        targetOperand =
            static_cast<std::uint16_t>(
                targetType.valueType
            );
    }

    bytecode.instructions.push_back({
        OpCode::IS,
        result,
        value,
        static_cast<RegisterIndex>(
            targetKind
        ),
        targetOperand
    });

    return result;
}

RegisterIndex BytecodeGenerator::generateRangeExpression(
    const RangeExpression& expression
) {
    if (
        expression.start == nullptr ||
        expression.end == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBinaryOperation,
            "Range expression requires two operands"
        );
    }

    return generateExpression(
        *expression.start
    );
}

RegisterIndex BytecodeGenerator::generateCallExpression(
    const CallExpression& expression,
    bool allowNoReturn
) {
    if (
        expression.callee == nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidFunctionCall,
            "Call expression requires a callee"
        );
    }

    std::vector<
        ExpressionInfo
    > arguments;

    arguments.reserve(
        expression.arguments.size()
    );

    for (
        const auto& argument :
        expression.arguments
    ) {
        if (
            argument == nullptr
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidFunctionCall,
                "Function argument cannot be null"
            );
        }

        arguments.push_back(
            expressionInfo(
                *argument
            )
        );
    }

    const auto* member =
        dynamic_cast<
            const MemberAccessExpression*
        >(
            expression.callee.get()
        );

    const auto* classMethod =
        dynamic_cast<
            const ClassMethodExpression*
        >(
            expression.callee.get()
        );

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
                const EnumDeclaration* declaration =
                    enumDeclarationIt->second;

                if (declaration == nullptr) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Enum declaration is null"
                    );
                }

                const EnumInfo& enumInfo =
                    bytecode.enums[
                        enumIndexIt->second
                    ];

                const auto variantIt =
                    enumInfo.constantIndices.find(
                        member->member
                    );

                if (
                    variantIt ==
                    enumInfo.constantIndices.end()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidFunctionCall,
                        "Unknown enum variant '" +
                            declaration->name +
                            "." +
                            member->member +
                            "'"
                    );
                }

                const auto constantIt =
                    std::find_if(
                        declaration->constants.begin(),
                        declaration->constants.end(),
                        [&member](
                            const EnumConstant& constant
                        ) {
                            return constant.name ==
                                member->member;
                        }
                    );

                if (
                    constantIt ==
                    declaration->constants.end()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Enum constant declaration not found"
                    );
                }

                if (
                    constantIt->hasNumericValue
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidFunctionCall,
                        "Numeric enum constants cannot be called"
                    );
                }

                if (
                    declaration->constructor == nullptr
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidConstructorCall,
                        "Enum has no constructor"
                    );
                }

                const FunctionInfo& constructor =
                    bytecode.functions[
                        enumInfo.constructorFunctionIndex
                    ];

                if (
                    constructor.parameterCount !=
                    expression.arguments.size() + 1
                ) {
                    BytecodeError::error(
                        DiagnosticKind::WrongArgumentCount,
                        "Wrong enum constructor argument count"
                    );
                }

                if (
                    constructor.parameterTypes.size() !=
                    expression.arguments.size() + 1
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidConstructorCall,
                        "Invalid enum constructor metadata"
                    );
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

                const auto variantFieldIt =
                    enumInfo.fieldIndices.find(
                        enumVariantFieldName
                    );

                if (
                    variantFieldIt ==
                    enumInfo.fieldIndices.end()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Enum variant field is missing"
                    );
                }

                bytecode.instructions.push_back({
                    OpCode::SET_FIELD,
                    0,
                    objectRegister,
                    variantRegister,
                    variantFieldIt->second
                });

                std::vector<RegisterIndex> argumentRegisters;

                argumentRegisters.reserve(
                    expression.arguments.size() + 1
                );

                argumentRegisters.push_back(
                    objectRegister
                );

                for (
                    std::size_t i = 0;
                    i < expression.arguments.size();
                    ++i
                ) {
                    argumentRegisters.push_back(
                        generateExpression(
                            *expression.arguments[i],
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

                const RegisterIndex constructorResult =
                    allocateRegister();

                bytecode.instructions.push_back({
                    OpCode::CALL,
                    constructorResult,
                    callRegisters.front(),
                    static_cast<RegisterIndex>(
                        callRegisters.size()
                    ),
                    enumInfo.constructorFunctionIndex
                });

                return objectRegister;
            }
        }
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                expression.callee.get()
            )
    ) {
        const auto variableIt =
            variables.find(
                identifier->name
            );

        if (
            variableIt != variables.end() &&
            variableIt->second.type.isFunction
        ) {
            const Type functionType =
                expressionInfo(
                    *expression.callee
                ).type;

            if (
                functionType.parameterTypes.size() !=
                expression.arguments.size()
            ) {
                BytecodeError::error(
                    DiagnosticKind::WrongArgumentCount,
                    "Function variable argument count mismatch"
                );
            }

            if (
                functionType.returnType == nullptr &&
                !functionType.isAsyncFunction &&
                !allowNoReturn
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidFunctionReturn,
                    "Function variable has no return type"
                );
            }

            const RegisterIndex functionRegister =
                generateExpression(
                    *expression.callee
                );

            std::vector<RegisterIndex> argumentRegisters;

            argumentRegisters.reserve(
                expression.arguments.size()
            );

            for (
                std::size_t i = 0;
                i < expression.arguments.size();
                ++i
            ) {
                argumentRegisters.push_back(
                    generateExpression(
                        *expression.arguments[i],
                        &functionType.parameterTypes[i]
                    )
                );
            }

            if (
                argumentRegisters.size() >
                std::numeric_limits<std::uint8_t>::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::WrongArgumentCount,
                    "Too many function arguments"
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

            const RegisterIndex result =
                allowNoReturn &&
                functionType.returnType == nullptr &&
                !functionType.isAsyncFunction
                    ? 0
                    : allocateRegister();

            const RegisterIndex argumentBase =
                callRegisters.empty()
                    ? 0
                    : callRegisters.front();

            bytecode.instructions.push_back({
                OpCode::CALL_INDIRECT,
                result,
                functionRegister,
                argumentBase,
                static_cast<std::uint16_t>(
                    callRegisters.size()
                )
            });

            return result;
        }
    }

    bool isImportedCall = false;

    std::string importedModuleName;
    std::string importedFunctionName;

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

            const auto importIt =
                currentImportAliases.find(
                    identifier->name
                );

            if (
                variableIt == variables.end() &&
                importIt != currentImportAliases.end()
            ) {
                isImportedCall = true;

                importedModuleName =
                    importIt->second;

                importedFunctionName =
                    member->member;
            }
        }
    }
    else if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                expression.callee.get()
            )
    ) {
        if (binaryModuleGraph != nullptr) {
            const ModuleInfo* selectedModule =
                nullptr;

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

                bool hasMatchingFunction = false;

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

                if (!hasMatchingFunction) {
                    continue;
                }

                if (selectedModule != nullptr) {
                    BytecodeError::error(
                        DiagnosticKind::AmbiguousOverload,
                        "Ambiguous imported function '" +
                            identifier->name +
                            "'"
                    );
                }

                selectedModule = &module;
            }

            if (selectedModule != nullptr) {
                isImportedCall = true;

                importedModuleName =
                    selectedModule->moduleName;

                importedFunctionName =
                    identifier->name;
            }
        }
    }

    if (
        isImportedCall &&
        binaryModuleGraph != nullptr
    ) {
        const ModuleInfo* binaryModule =
            nullptr;

        for (
            const auto& [modulePath, module] :
            *binaryModuleGraph
        ) {
            (void)modulePath;

            if (
                module.moduleName ==
                importedModuleName
            ) {
                binaryModule =
                    &module;

                break;
            }
        }

        if (
            binaryModule != nullptr
        ) {
            if (
                !expression.typeArguments.empty()
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidGenericType,
                    "Generic calls to binary modules are not supported"
                );
            }

            const ::FunctionInfo* function =
                nullptr;

            int bestScore =
                std::numeric_limits<int>::max();

            bool ambiguous = false;

            for (
                const ::FunctionInfo& candidate :
                binaryModule->functions
            ) {
                if (
                    !canAccessBinaryFunction(
                        candidate,
                        *binaryModule
                    )
                ) {
                    continue;
                }

                if (
                    candidate.name !=
                    importedFunctionName
                ) {
                    continue;
                }

                if (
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
                    function =
                        &candidate;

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
                BytecodeError::error(
                    DiagnosticKind::AmbiguousOverload,
                    "Ambiguous call to overloaded function '" +
                        importedFunctionName +
                        "' in module '" +
                        importedModuleName +
                        "'"
                );
            }

            if (
                function == nullptr
            ) {
                BytecodeError::error(
                    DiagnosticKind::UndefinedFunction,
                    "No matching function '" +
                        importedFunctionName +
                        "' in module '" +
                        importedModuleName +
                        "'"
                );
            }

            if (
                !function->hasReturnType &&
                !function->isAsync &&
                !allowNoReturn
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidFunctionReturn,
                    "Function '" + function->name + "' has no return type"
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

            const std::string importKey =
                importedModuleName +
                "::" +
                signatureName(
                    function->name,
                    function->parameterTypes
                );

            std::uint16_t functionIndex =
                0;

            bool foundImport =
                false;

            for (
                const BytecodeImport& import :
                bytecode.imports
            ) {
                if (
                    import.functionIndex >=
                    bytecode.functions.size()
                ) {
                    continue;
                }

                const FunctionInfo& info =
                    bytecode.functions[
                        import.functionIndex
                    ];

                if (
                    import.moduleName ==
                        importedModuleName &&
                    import.functionName ==
                        function->name &&
                    import.ownerClass.empty() &&
                    !import.isConstructor &&
                    info.specializationKey ==
                        importKey
                ) {
                    functionIndex =
                        import.functionIndex;

                    foundImport =
                        true;

                    break;
                }
            }

            if (
                !foundImport
            ) {
                functionIndex =
                    static_cast<
                        std::uint16_t
                    >(
                        bytecode.functions.size()
                    );

                FunctionInfo info =
                    *function;

                info.address =
                    0;

                info.registerCount =
                    0;

                info.genericArguments.clear();

                info.specializationKey =
                    importKey;

                bytecode.functions.push_back(
                    std::move(
                        info
                    )
                );

                BytecodeImport import;

                import.functionIndex =
                    functionIndex;

                import.moduleName =
                    importedModuleName;

                import.functionName =
                    function->name;

                import.ownerClass =
                    "";

                import.isConstructor =
                    false;

                bytecode.imports.push_back(
                    std::move(
                        import
                    )
                );
            }

            std::vector<
                RegisterIndex
            > argumentRegisters;

            argumentRegisters.reserve(
                expression.arguments.size()
            );

            for (
                std::size_t i = 0;
                i < expression.arguments.size();
                ++i
            ) {
                argumentRegisters.push_back(
                    generateExpression(
                        *expression.arguments[i],
                        &function->parameterTypes[i]
                    )
                );
            }

            if (
                argumentRegisters.size() >
                std::numeric_limits<
                    RegisterIndex
                >::max()
            ) {
                BytecodeError::error(
                    DiagnosticKind::WrongArgumentCount,
                    "Too many function arguments"
                );
            }

            std::vector<
                RegisterIndex
            > callRegisters;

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

            const RegisterIndex result =
                allowNoReturn &&
                !function->hasReturnType &&
                !function->isAsync
                    ? 0
                    : allocateRegister();

            const RegisterIndex argumentBase =
                callRegisters.empty()
                    ? 0
                    : callRegisters.front();

            bytecode.instructions.push_back({
                OpCode::CALL,
                result,
                argumentBase,
                static_cast<
                    RegisterIndex
                >(
                    callRegisters.size()
                ),
                functionIndex
            });

            return result;
        }
    }

    const RegisterIndex objectRegister =
        member != nullptr &&
        !isImportedCall
            ? generateExpression(
                *member->object
            )
            : 0;

    if (
        member != nullptr &&
        !isImportedCall &&
        binaryModuleGraph != nullptr
    ) {
        const ExpressionInfo objectInfo =
            expressionInfo(
                *member->object
            );

        if (
            objectInfo.type.valueType ==
                ValueType::Object &&
            !objectInfo.type.isArray &&
            !objectInfo.type.nullable
        ) {
        const BinaryMethodResolution importedMethod =
            resolveBinaryMethod(
                objectInfo.type.className,
                member->member,
                arguments
            );

        const ::FunctionInfo* binaryFunction =
            importedMethod.function;

        const std::string binaryModuleName =
            importedMethod.module != nullptr
                ? importedMethod.module->moduleName
                : "";

            if (
                binaryFunction !=
                nullptr
            ) {
                if (
                    !expression.typeArguments.empty()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidGenericType,
                        "Generic methods in binary classes are not supported"
                    );
                }

                if (
                    !binaryFunction->hasReturnType &&
                    !binaryFunction->isAsync &&
                    !allowNoReturn
                ) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidFunctionReturn,
                        "Method '" + binaryFunction->name + "' has no return type"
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

                const std::string importKey =
                    binaryModuleName +
                    "::" +
                    binaryFunction->ownerClass +
                    "::" +
                    signatureName(
                        binaryFunction->name,
                        binaryFunction->parameterTypes
                    );

                std::uint16_t functionIndex =
                    0;

                bool foundImport =
                    false;

                for (
                    const BytecodeImport& import :
                    bytecode.imports
                ) {
                    if (
                        import.functionIndex >=
                        bytecode.functions.size()
                    ) {
                        continue;
                    }

                    const FunctionInfo& info =
                        bytecode.functions[
                            import.functionIndex
                        ];

                    if (
                        import.moduleName ==
                            binaryModuleName &&
                        import.functionName ==
                            binaryFunction->name &&
                        import.ownerClass ==
                            binaryFunction->ownerClass &&
                        !import.isConstructor &&
                        info.specializationKey ==
                            importKey
                    ) {
                        functionIndex =
                            import.functionIndex;

                        foundImport =
                            true;

                        break;
                    }
                }

                if (
                    !foundImport
                ) {
                    functionIndex =
                        static_cast<
                            std::uint16_t
                        >(
                            bytecode.functions.size()
                        );

                    FunctionInfo info =
                        *binaryFunction;

                    info.address =
                        0;

                    info.registerCount =
                        0;

                    info.genericArguments.clear();

                    info.specializationKey =
                        importKey;

                    bytecode.functions.push_back(
                        std::move(
                            info
                        )
                    );

                    BytecodeImport import;

                    import.functionIndex =
                        functionIndex;

                    import.moduleName =
                        binaryModuleName;

                    import.functionName =
                        binaryFunction->name;

                    import.ownerClass =
                        binaryFunction->ownerClass;

                    import.isConstructor =
                        false;

                    bytecode.imports.push_back(
                        std::move(
                            import
                        )
                    );
                }

                std::vector<
                    RegisterIndex
                > argumentRegisters;

                argumentRegisters.reserve(
                    expression.arguments.size() + 1
                );

                argumentRegisters.push_back(
                    objectRegister
                );

                for (
                    std::size_t i = 0;
                    i < expression.arguments.size();
                    ++i
                ) {
                    argumentRegisters.push_back(
                        generateExpression(
                            *expression.arguments[i],
                            &binaryFunction->parameterTypes[i + 1]
                        )
                    );
                }

                if (
                    argumentRegisters.size() >
                    std::numeric_limits<
                        RegisterIndex
                    >::max()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::WrongArgumentCount,
                        "Too many function arguments"
                    );
                }

                std::vector<
                    RegisterIndex
                > callRegisters;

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

                const RegisterIndex result =
                    allowNoReturn &&
                    !binaryFunction->hasReturnType &&
                    !binaryFunction->isAsync
                        ? 0
                        : allocateRegister();

                const RegisterIndex argumentBase =
                    callRegisters.empty()
                        ? 0
                        : callRegisters.front();

                bytecode.instructions.push_back({
                    OpCode::CALL,
                    result,
                    argumentBase,
                    static_cast<
                        RegisterIndex
                    >(
                        callRegisters.size()
                    ),
                    functionIndex
                });

                return result;
            }
        }
    }

    const FunctionDeclaration*
        functionDeclaration =
            nullptr;

    if (
        const auto* identifier =
            dynamic_cast<
                const Identifier*
            >(
                expression.callee.get()
            )
    ) {
        const FunctionDeclaration& function =
            resolveFunction(
                identifier->name,
                arguments,
                expression.typeArguments
            );

        functionDeclaration =
            &function;
    }
    else if (
        member != nullptr &&
        isImportedCall
    ) {
        const Program& importedModule =
            resolveImportedModule(
                importedModuleName
            );

        const FunctionDeclaration& function =
            resolveImportedFunction(
                importedModule,
                member->member,
                arguments,
                expression.typeArguments
            );

        functionDeclaration =
            &function;
    }
    else if (
        member != nullptr
    ) {
        const ExpressionInfo objectInfo =
            expressionInfo(
                *member->object
            );

        if (
            objectInfo.type.valueType !=
                ValueType::Object ||
            objectInfo.type.isArray
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidMethodCall,
                "Method call requires an object"
            );
        }

        if (
            objectInfo.type.nullable
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidMethodCall,
                "Cannot call a method on nullable object"
            );
        }

        if (
            customPrimitiveDeclarations.contains(
                objectInfo.type.className
            )
        ) {
            const CustomPrimitiveDeclaration& declaration =
                lookupCustomPrimitive(
                    objectInfo.type.className
                );

            functionDeclaration =
                &resolveCustomPrimitiveMethod(
                    declaration,
                    member->member,
                    arguments
                );
        }
        else if (
            enums.contains(
                objectInfo.type.className
            )
        ) {
            const EnumDeclaration& enumDeclaration =
                lookupEnum(
                    objectInfo.type.className
                );

            functionDeclaration =
                &resolveEnumMethod(
                    enumDeclaration,
                    member->member,
                    arguments
                );
        }
        else {
            const ClassDeclaration& classDeclaration =
                lookupClass(
                    objectInfo.type.isGenericParameter
                        ? "Object"
                        : objectInfo.type.className
                );

            functionDeclaration =
                &resolveMethod(
                    classDeclaration,
                    objectInfo.type,
                    member->member,
                    arguments,
                    expression.typeArguments
                );
        }
    }
    else if (
        classMethod != nullptr
    ) {
        functionDeclaration =
            &resolveClassMethod(
                *classMethod,
                arguments
            );
    }
    else {
        BytecodeError::error(
            DiagnosticKind::InvalidFunctionCall,
            "Unsupported call target"
        );
    }

    const FunctionDeclaration& function =
        *functionDeclaration;

    if (
        function.genericParameters.size() !=
        expression.typeArguments.size()
    ) {
        BytecodeError::error(
            DiagnosticKind::WrongGenericArgumentCount,
            "Generic argument count mismatch for function '" +
                function.name +
                "'"
        );
    }

    if (
        !function.hasReturnType &&
        !function.isAsync &&
        !allowNoReturn
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidFunctionReturn,
            "Function '" + function.name + "' has no return type"
        );
    }

    const bool isGenericSpecialization =
        !expression.typeArguments.empty();

    std::uint16_t functionIndex =
        0;

    if (
        isImportedCall
    ) {
        std::vector<
            Type
        > importedParameterTypes;

        importedParameterTypes.reserve(
            function.parameters.size()
        );

        for (
            const auto& parameter :
            function.parameters
        ) {
            importedParameterTypes.push_back(
                substituteGenericType(
                    parameter.type,
                    function.genericParameters,
                    expression.typeArguments
                )
            );
        }

        const std::string importKey =
            importedModuleName +
            "::" +
            signatureName(
                function.name,
                importedParameterTypes
            );

        bool foundImport =
            false;

        for (
            const BytecodeImport& import :
            bytecode.imports
        ) {
            if (
                import.functionIndex >=
                bytecode.functions.size()
            ) {
                continue;
            }

            const FunctionInfo& info =
                bytecode.functions[
                    import.functionIndex
                ];

            if (
                import.moduleName ==
                    importedModuleName &&
                import.functionName ==
                    function.name &&
                info.specializationKey ==
                    importKey
            ) {
                functionIndex =
                    import.functionIndex;

                foundImport =
                    true;

                break;
            }
        }

        if (
            !foundImport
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

            functionIndex =
                static_cast<
                    std::uint16_t
                >(
                    bytecode.functions.size()
                );

            FunctionInfo info;

            info.name =
                function.name;

            info.ownerClass =
                function.ownerClass;

            info.isConstructor =
                function.isConstructor;

            info.address =
                0;

            info.parameterCount =
                static_cast<
                    RegisterIndex
                >(
                    function.parameters.size()
                );

            info.registerCount =
                0;

            info.parameterTypes =
                importedParameterTypes;

            info.hasReturnType =
                function.hasReturnType;

            if (
                function.hasReturnType
            ) {
                info.returnType =
                    substituteGenericType(
                        function.returnType,
                        function.genericParameters,
                        expression.typeArguments
                    );
            }

            info.genericArguments =
                expression.typeArguments;

            info.specializationKey =
                importKey;

            bytecode.functions.push_back(
                std::move(
                    info
                )
            );

            BytecodeImport import;

            import.functionIndex =
                functionIndex;

            import.moduleName =
                importedModuleName;

            import.functionName =
                function.name;

            import.ownerClass =
                function.ownerClass;

            import.isConstructor =
                function.isConstructor;

            bytecode.imports.push_back(
                std::move(
                    import
                )
            );
        }
    }
    else if (
        !isGenericSpecialization
    ) {
        if (
            const auto* identifier =
                dynamic_cast<
                    const Identifier*
                >(
                    expression.callee.get()
                )
        ) {
            const FunctionDeclaration& resolved =
                resolveFunction(
                    identifier->name,
                    arguments,
                    expression.typeArguments
                );

            const auto it =
                functionIndices.find(
                    &resolved
                );

            if (
                it == functionIndices.end()
            ) {
                BytecodeError::error(
                    DiagnosticKind::CodegenError,
                    "Internal error: function not registered"
                );
            }

            functionIndex =
                it->second;
        }
        else if (
            classMethod != nullptr
        ) {
            const FunctionDeclaration& resolved =
                resolveClassMethod(
                    *classMethod,
                    arguments
                );

            const auto it =
                methodIndices.find(
                    &resolved
                );

            if (
                it == methodIndices.end()
            ) {
                BytecodeError::error(
                    DiagnosticKind::CodegenError,
                    "Internal error: class-qualified method not registered"
                );
            }

            functionIndex =
                it->second;
        }
        else if (
            member != nullptr
        ) {
            const ExpressionInfo objectInfo =
                expressionInfo(
                    *member->object
                );

            if (
                customPrimitiveDeclarations.contains(
                    objectInfo.type.className
                )
            ) {
                const auto it =
                    methodIndices.find(
                        functionDeclaration
                    );

                if (
                    it == methodIndices.end()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Internal error: custom primitive method not registered"
                    );
                }

                functionIndex =
                    it->second;
            }
            else if (
                enums.contains(
                    objectInfo.type.className
                )
            ) {
                const EnumDeclaration& enumDeclaration =
                    lookupEnum(
                        objectInfo.type.className
                    );

                const FunctionDeclaration& resolved =
                    resolveEnumMethod(
                        enumDeclaration,
                        member->member,
                        arguments
                    );

                const auto it =
                    methodIndices.find(
                        &resolved
                    );

                if (
                    it == methodIndices.end()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Internal error: enum method not registered"
                    );
                }

                functionIndex =
                    it->second;
            }
            else {
                const ClassDeclaration& classDeclaration =
                    lookupClass(
                        objectInfo.type.isGenericParameter
                            ? "Object"
                            : objectInfo.type.className
                    );

                const FunctionDeclaration& resolved =
                    resolveMethod(
                        classDeclaration,
                        objectInfo.type,
                        member->member,
                        arguments,
                        expression.typeArguments
                    );

                const auto it =
                    methodIndices.find(
                        &resolved
                    );

                if (
                    it == methodIndices.end()
                ) {
                    BytecodeError::error(
                        DiagnosticKind::CodegenError,
                        "Internal error: method not registered"
                    );
                }

                functionIndex =
                    it->second;
            }
        }
    }
    else {
        if (
            dynamic_cast<
                const Identifier*
            >(
                expression.callee.get()
            ) != nullptr
        ) {
            functionIndex =
                specializeFunction(
                    function,
                    expression.typeArguments
                );
        }
        else if (
            classMethod != nullptr
        ) {
            if (
                currentClass == nullptr
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidMethodCall,
                    "Generic class-qualified method call requires a current class"
                );
            }

            functionIndex =
                specializeMethod(
                    *currentClass,
                    function,
                    expression.typeArguments
                );
        }
        else if (
            member != nullptr &&
            !isImportedCall
        ) {
            const ExpressionInfo objectInfo =
                expressionInfo(
                    *member->object
                );

            if (
                objectInfo.type.valueType !=
                ValueType::Object
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidMethodCall,
                    "Generic method call requires an object"
                );
            }

            const ClassDeclaration& classDeclaration =
                lookupClass(
                    objectInfo.type.isGenericParameter
                        ? "Object"
                        : objectInfo.type.className
                );

            functionIndex =
                specializeMethod(
                    classDeclaration,
                    function,
                    expression.typeArguments
                );
        }
        else if (
            member != nullptr &&
            isImportedCall
        ) {
            bool foundImport =
                false;

            std::vector<
                Type
            > importedParameterTypes;

            importedParameterTypes.reserve(
                function.parameters.size()
            );

            for (
                const auto& parameter :
                function.parameters
            ) {
                importedParameterTypes.push_back(
                    substituteGenericType(
                        parameter.type,
                        function.genericParameters,
                        expression.typeArguments
                    )
                );
            }

            const std::string importKey =
                importedModuleName +
                "::" +
                signatureName(
                    function.name,
                    importedParameterTypes
                );

            for (
                const BytecodeImport& import :
                bytecode.imports
            ) {
                if (
                    import.functionIndex >=
                    bytecode.functions.size()
                ) {
                    continue;
                }

                const FunctionInfo& info =
                    bytecode.functions[
                        import.functionIndex
                    ];

                if (
                    import.moduleName ==
                        importedModuleName &&
                    import.functionName ==
                        function.name &&
                    info.specializationKey ==
                        importKey
                ) {
                    functionIndex =
                        import.functionIndex;

                    foundImport =
                        true;

                    break;
                }
            }

            if (
                !foundImport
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

                functionIndex =
                    static_cast<
                        std::uint16_t
                    >(
                        bytecode.functions.size()
                    );

                FunctionInfo info;

                info.name =
                    function.name;

                info.address =
                    0;

                info.parameterCount =
                    static_cast<
                        RegisterIndex
                    >(
                        function.parameters.size()
                    );

                info.registerCount =
                    0;

                info.parameterTypes =
                    importedParameterTypes;

                info.hasReturnType =
                    function.hasReturnType;

                if (
                    function.hasReturnType
                ) {
                    info.returnType =
                        substituteGenericType(
                            function.returnType,
                            function.genericParameters,
                            expression.typeArguments
                        );
                }

                info.genericArguments =
                    expression.typeArguments;

                info.specializationKey =
                    importKey;

                bytecode.functions.push_back(
                    std::move(
                        info
                    )
                );

                BytecodeImport import;

                import.functionIndex =
                    functionIndex;

                import.moduleName =
                    importedModuleName;

                import.functionName =
                    function.name;

                import.ownerClass =
                    function.ownerClass;

                import.isConstructor =
                    function.isConstructor;

                bytecode.imports.push_back(
                    std::move(
                        import
                    )
                );
            }
        }
        else {
            BytecodeError::error(
                DiagnosticKind::InvalidFunctionCall,
                "Unsupported generic call target"
            );
        }
    }

    std::vector<
        RegisterIndex
    > argumentRegisters;

    argumentRegisters.reserve(
        expression.arguments.size() +
        (
            (
                member != nullptr &&
                !isImportedCall
            ) ||
            classMethod != nullptr
                ? 1
                : 0
        )
    );

    if (
        member != nullptr &&
        !isImportedCall
    ) {
        argumentRegisters.push_back(
            objectRegister
        );
    }
    else if (
        classMethod != nullptr
    ) {
        argumentRegisters.push_back(
            thisRegister
        );
    }

    for (
        std::size_t i = 0;
        i < expression.arguments.size();
        ++i
    ) {
        Type parameterType =
            function.parameters[i].type;

        if (
            isGenericSpecialization
        ) {
            parameterType =
                substituteGenericType(
                    parameterType,
                    function.genericParameters,
                    expression.typeArguments
                );
        }

        const RegisterIndex argumentRegister =
            generateExpression(
                *expression.arguments[i],
                &parameterType
            );

        argumentRegisters.push_back(
            argumentRegister
        );
    }

    if (
        argumentRegisters.size() >
        std::numeric_limits<
            RegisterIndex
        >::max()
    ) {
        BytecodeError::error(
            DiagnosticKind::WrongArgumentCount,
            "Too many function arguments"
        );
    }

    std::vector<
        RegisterIndex
    > callRegisters;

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

    const RegisterIndex result =
        allowNoReturn &&
        !function.hasReturnType &&
        !function.isAsync
            ? 0
            : allocateRegister();

    const RegisterIndex argumentBase =
        callRegisters.empty()
            ? 0
            : callRegisters.front();

    bytecode.instructions.push_back({
        OpCode::CALL,
        result,
        argumentBase,
        static_cast<
            RegisterIndex
        >(
            callRegisters.size()
        ),
        functionIndex
    });

    return result;
}