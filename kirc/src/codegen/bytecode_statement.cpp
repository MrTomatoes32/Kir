#include "bytecode.hpp"

#include <limits>
#include <stdexcept>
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
            DiagnosticKind::BytecodeLimitExceeded,
            "Instruction address limit exceeded"
        );
    }

    return static_cast<std::uint16_t>(
        value
    );
}

OpCode compoundOpcode(
    BinaryOperator operatorType
) {
    switch (operatorType) {
        case BinaryOperator::Add:
            return OpCode::ADD;

        case BinaryOperator::Subtract:
            return OpCode::SUB;

        case BinaryOperator::Multiply:
            return OpCode::MUL;

        case BinaryOperator::Divide:
            return OpCode::DIV;

        case BinaryOperator::Modulo:
            return OpCode::MOD;

        case BinaryOperator::BitAnd:
            return OpCode::BIT_AND;

        case BinaryOperator::BitOr:
            return OpCode::BIT_OR;

        case BinaryOperator::BitXor:
            return OpCode::BIT_XOR;

        case BinaryOperator::ShiftLeft:
            return OpCode::SHIFT_LEFT;

        case BinaryOperator::ShiftRight:
            return OpCode::SHIFT_RIGHT;
    }

    BytecodeError::error(
        DiagnosticKind::UnsupportedBytecodeFeature,
        "Unsupported compound assignment operator"
    );
}

}

void BytecodeGenerator::generateStatement(
    const Statement& statement
) {
    if (
        const auto* variable =
            dynamic_cast<
                const VariableDeclaration*
            >(&statement)
    ) {
        generateVariableDeclaration(
            *variable
        );

        return;
    }

    if (
        const auto* assignment =
            dynamic_cast<
                const Assignment*
            >(&statement)
    ) {
        generateAssignment(
            *assignment
        );

        return;
    }

    if (
        const auto* expression =
            dynamic_cast<
                const ExpressionStatement*
            >(&statement)
    ) {
        generateExpressionStatement(
            *expression
        );

        return;
    }

    if (
        const auto* ifStatement =
            dynamic_cast<
                const IfStatement*
            >(&statement)
    ) {
        generateIf(
            *ifStatement
        );

        return;
    }

    if (
        const auto* whileStatement =
            dynamic_cast<
                const WhileStatement*
            >(&statement)
    ) {
        generateWhile(
            *whileStatement
        );

        return;
    }

    if (
        const auto* forStatement =
            dynamic_cast<
                const ForStatement*
            >(&statement)
    ) {
        generateFor(
            *forStatement
        );

        return;
    }

    if (
        const auto* returnStatement =
            dynamic_cast<
                const ReturnStatement*
            >(&statement)
    ) {
        generateReturn(
            *returnStatement
        );

        return;
    }

    if (
        const auto* throwStatement =
            dynamic_cast<
                const ThrowStatement*
            >(&statement)
    ) {
        generateThrow(
            *throwStatement
        );

        return;
    }

    if (
        const auto* tryStatement =
            dynamic_cast<
                const TryStatement*
            >(&statement)
    ) {
        generateTry(
            *tryStatement
        );

        return;
    }

    if (
        dynamic_cast<
            const BreakStatement*
        >(&statement) != nullptr
    ) {
        generateBreak();
        return;
    }

    if (
        dynamic_cast<
            const ContinueStatement*
        >(&statement) != nullptr
    ) {
        generateContinue();
        return;
    }

    if (
        dynamic_cast<
            const FunctionDeclaration*
        >(&statement) != nullptr
    ) {
        BytecodeError::error(
            DiagnosticKind::UnsupportedBytecodeFeature,
            "Nested functions are not supported"
        );
    }

    if (
        dynamic_cast<
            const ClassDeclaration*
        >(&statement) != nullptr
    ) {
        return;
    }

    if (
        dynamic_cast<
            const EnumDeclaration*
        >(&statement) != nullptr
    ) {
        return;
    }

    if (
        dynamic_cast<
            const CustomPrimitiveDeclaration*
        >(&statement) != nullptr
    ) {
        return;
    }

    BytecodeError::error(
        DiagnosticKind::UnsupportedBytecodeFeature,
        "Unsupported statement in bytecode generator"
    );
}

void BytecodeGenerator::generateExpressionStatement(
    const ExpressionStatement& statement
) {
    if (statement.expression == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecodeState,
            "Expression statement requires an expression"
        );
    }

    if (
        const auto* call =
            dynamic_cast<
                const CallExpression*
            >(
                statement.expression.get()
            )
    ) {
        generateCallExpression(
            *call,
            true
        );

        return;
    }

    generateExpression(
        *statement.expression
    );
}

void BytecodeGenerator::generateVariableDeclaration(
    const VariableDeclaration& statement
) {
    if (statement.initializer == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidDeclaration,
            "Variable '" +
            statement.name +
            "' requires an initializer"
        );
    }

    Type variableType =
        statement.hasExplicitType
            ? statement.type
            : expressionInfo(
                *statement.initializer
            ).type;

    const auto globalIt =
        globalVariableIndices.find(
            &statement
        );

    if (
        globalIt !=
        globalVariableIndices.end()
    ) {
        const RegisterIndex valueRegister =
            generateExpression(
                *statement.initializer,
                statement.hasExplicitType
                    ? &variableType
                    : nullptr
            );

        bytecode.instructions.push_back({
            OpCode::STORE_GLOBAL,
            0,
            valueRegister,
            0,
            globalIt->second
        });

        return;
    }

    if (
        variables.contains(
            statement.name
        )
    ) {
        BytecodeError::error(
            DiagnosticKind::DuplicateVariable,
            "Variable '" +
            statement.name +
            "' already declared"
        );
    }

    if (
        statement.hasExplicitType &&
        currentClass != nullptr &&
        !currentClass->genericParameters.empty()
    ) {
        std::vector<Type> genericArguments;

        genericArguments.reserve(
            currentClass->genericParameters.size()
        );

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

            genericArguments.push_back(
                genericType
            );
        }

        variableType =
            substituteGenericType(
                variableType,
                currentClass->genericParameters,
                genericArguments
            );
    }

    const RegisterIndex valueRegister =
        generateExpression(
            *statement.initializer,
            statement.hasExplicitType
                ? &variableType
                : nullptr
        );

    const RegisterIndex variableRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::MOVE,
        variableRegister,
        valueRegister
    });

    variables.emplace(
        statement.name,
        VariableInfo{
            variableRegister,
            variableType
        }
    );
}

void BytecodeGenerator::generateAssignment(
    const Assignment& statement
) {
    if (statement.target == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidAssignment,
            "Assignment requires a target"
        );
    }

    if (statement.value == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidAssignment,
            "Assignment requires a value"
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<
                const Identifier*
            >(
                statement.target.get()
            )
    ) {
        const auto it =
            variables.find(
                identifier->name
            );

        if (it == variables.end()) {
            const auto globalIndex =
                resolveGlobalVariableIndex(
                    identifier->name
                );

            if (!globalIndex.has_value()) {
                BytecodeError::error(
                    DiagnosticKind::UndefinedVariable,
                    "Undefined variable '" +
                    identifier->name +
                    "'"
                );
            }

            const std::uint16_t resolvedGlobalIndex =
                *globalIndex;

            const Type& globalType =
                bytecode.globals[resolvedGlobalIndex].type;

            if (!statement.compound) {
                const ExpressionInfo valueInfo =
                    expressionInfo(
                        *statement.value
                    );

                if (
                    !isAssignable(
                        globalType,
                        valueInfo
                    )
                ) {
                    BytecodeError::error(
                        DiagnosticKind::TypeMismatch,
                        "Cannot assign value to global variable '" +
                        identifier->name +
                        "'"
                    );
                }

                const RegisterIndex valueRegister =
                    generateExpression(
                        *statement.value,
                        &globalType
                    );

                bytecode.instructions.push_back({
                    OpCode::STORE_GLOBAL,
                    0,
                    valueRegister,
                    0,
                    resolvedGlobalIndex
                });

                return;
            }

            const RegisterIndex currentValueRegister =
                allocateRegister();

            bytecode.instructions.push_back({
                OpCode::LOAD_GLOBAL,
                currentValueRegister,
                0,
                0,
                resolvedGlobalIndex
            });

            const RegisterIndex rightRegister =
                generateExpression(
                    *statement.value,
                    &globalType
                );

            const RegisterIndex destination =
                allocateRegister();

            bytecode.instructions.push_back({
                compoundOpcode(
                    statement.operatorType
                ),
                destination,
                currentValueRegister,
                rightRegister
            });

            bytecode.instructions.push_back({
                OpCode::STORE_GLOBAL,
                0,
                destination,
                0,
                resolvedGlobalIndex
            });

            return;
        }

        const VariableInfo& variable =
            it->second;

        if (!statement.compound) {
            const ExpressionInfo valueInfo =
                expressionInfo(
                    *statement.value
                );

            if (
                !isAssignable(
                    variable.type,
                    valueInfo
                )
            ) {
                BytecodeError::error(
                    DiagnosticKind::TypeMismatch,
                    "Cannot assign value of type '" +
                    typeName(valueInfo.type) +
                    "' to variable '" +
                    identifier->name +
                    "' of type '" +
                    typeName(variable.type) +
                    "'"
                );
            }

            const RegisterIndex valueRegister =
                generateExpression(
                    *statement.value,
                    &variable.type
                );

            if (
                valueRegister !=
                variable.reg
            ) {
                bytecode.instructions.push_back({
                    OpCode::MOVE,
                    variable.reg,
                    valueRegister
                });
            }

            invalidateSmartCast(
                identifier->name
            );

            return;
        }

        const RegisterIndex rightRegister =
            generateExpression(
                *statement.value,
                &variable.type
            );

        const RegisterIndex destination =
            allocateRegister();

        bytecode.instructions.push_back({
            compoundOpcode(
                statement.operatorType
            ),
            destination,
            variable.reg,
            rightRegister
        });

        bytecode.instructions.push_back({
            OpCode::MOVE,
            variable.reg,
            destination
        });

        invalidateSmartCast(
            identifier->name
        );

        return;
    }

    if (
        const auto* indexExpression =
            dynamic_cast<
                const IndexExpression*
            >(
                statement.target.get()
            )
    ) {
        if (
            indexExpression->object == nullptr ||
            indexExpression->index == nullptr
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidIndexOperation,
                "Invalid index assignment"
            );
        }

        const ExpressionInfo objectInfo =
            expressionInfo(
                *indexExpression->object
            );

        if (!objectInfo.type.isArray) {
            BytecodeError::error(
                DiagnosticKind::NotAnArray,
                "Index assignment requires an array"
            );
        }

        if (
            objectInfo.type.elementType ==
            nullptr
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidArrayType,
                "Invalid array type"
            );
        }

        const Type elementType =
            *objectInfo.type.elementType;

        const ExpressionInfo indexInfo =
            expressionInfo(
                *indexExpression->index
            );

        if (
            indexInfo.type.valueType !=
                ValueType::Int ||
            indexInfo.type.nullable ||
            indexInfo.type.isArray
        ) {
            BytecodeError::error(
                DiagnosticKind::ArrayIndexNotInteger,
                "Array index must be a non-nullable int"
            );
        }

        const RegisterIndex objectRegister =
            generateExpression(
                *indexExpression->object
            );

        const RegisterIndex indexRegister =
            generateExpression(
                *indexExpression->index
            );

        if (!statement.compound) {
            const ExpressionInfo valueInfo =
                expressionInfo(
                    *statement.value
                );

            if (
                !isAssignable(
                    elementType,
                    valueInfo
                )
            ) {
                BytecodeError::error(
                    DiagnosticKind::ArrayElementTypeMismatch,
                    "Array element assignment type mismatch"
                );
            }

            const RegisterIndex valueRegister =
                generateExpression(
                    *statement.value,
                    &elementType
                );

            bytecode.instructions.push_back({
                OpCode::SET_INDEX,
                valueRegister,
                objectRegister,
                indexRegister,
                0
            });

            return;
        }

        const RegisterIndex currentValueRegister =
            allocateRegister();

        bytecode.instructions.push_back({
            OpCode::GET_INDEX,
            currentValueRegister,
            objectRegister,
            indexRegister
        });

        const RegisterIndex rightRegister =
            generateExpression(
                *statement.value,
                &elementType
            );

        const RegisterIndex destination =
            allocateRegister();

        bytecode.instructions.push_back({
            compoundOpcode(
                statement.operatorType
            ),
            destination,
            currentValueRegister,
            rightRegister
        });

        bytecode.instructions.push_back({
            OpCode::SET_INDEX,
            destination,
            objectRegister,
            indexRegister,
            0
        });

        return;
    }

    const auto* memberAccess =
        dynamic_cast<
            const MemberAccessExpression*
        >(
            statement.target.get()
        );

    if (memberAccess == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidAssignment,
            "Assignment target must be a variable, object field, or array element"
        );
    }

    if (
        const auto* identifier =
            dynamic_cast<
                const Identifier*
            >(
                memberAccess->object.get()
            )
    ) {
        if (
            enums.contains(
                identifier->name
            )
        ) {
            const EnumInfo& enumInfo =
                getEnumInfo(
                    identifier->name
                );

            if (
                enumInfo.constantIndices.contains(
                    memberAccess->member
                )
            ) {
                BytecodeError::error(
                    DiagnosticKind::ImmutableVariable,
                    "Enum constants are read-only"
                );
            }
        }
    }

    const ExpressionInfo objectInfo =
        expressionInfo(
            *memberAccess->object
        );

    if (
        objectInfo.type.valueType !=
            ValueType::Object ||
        objectInfo.type.isArray
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidFieldAccess,
            "Member assignment requires an object"
        );
    }

    if (objectInfo.type.nullable) {
        BytecodeError::error(
            DiagnosticKind::InvalidFieldAccess,
            "Cannot assign a member on nullable object"
        );
    }

    if (memberAccess->member == "length") {
        BytecodeError::error(
            DiagnosticKind::ImmutableVariable,
            "Array length is read-only"
        );
    }

    const FieldInfo* field =
        nullptr;

    if (
        enums.contains(
            objectInfo.type.className
        )
    ) {
        const EnumInfo& enumInfo =
            getEnumInfo(
                objectInfo.type.className
            );

        field =
            &getEnumFieldInfo(
                enumInfo,
                memberAccess->member
            );
    }
    else {
        const ClassInfo& classInfo =
            getClassInfo(
                objectInfo.type.className
            );

        field =
            &getFieldInfo(
                classInfo,
                memberAccess->member
            );
    }

    Type fieldType =
        field->type;

    if (
        !objectInfo.type.genericArguments.empty()
    ) {
        const ClassDeclaration& classDeclaration =
            lookupClass(
                objectInfo.type.className
            );

        fieldType =
            substituteGenericType(
                fieldType,
                classDeclaration.genericParameters,
                objectInfo.type.genericArguments
            );
    }

    const RegisterIndex objectRegister =
        generateExpression(
            *memberAccess->object
        );

    if (!statement.compound) {
        const ExpressionInfo valueInfo =
            expressionInfo(
                *statement.value
            );

        if (
            !isAssignable(
                fieldType,
                valueInfo
            )
        ) {
            BytecodeError::error(
                DiagnosticKind::TypeMismatch,
                "Member assignment type mismatch"
            );
        }

        const RegisterIndex valueRegister =
            generateExpression(
                *statement.value,
                &fieldType
            );

        bytecode.instructions.push_back({
            OpCode::SET_FIELD,
            0,
            objectRegister,
            valueRegister,
            field->index
        });

        return;
    }

    const RegisterIndex currentValueRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::GET_FIELD,
        currentValueRegister,
        objectRegister,
        0,
        field->index
    });

    const RegisterIndex rightRegister =
        generateExpression(
            *statement.value,
            &fieldType
        );

    const RegisterIndex destination =
        allocateRegister();

    bytecode.instructions.push_back({
        compoundOpcode(
            statement.operatorType
        ),
        destination,
        currentValueRegister,
        rightRegister
    });

    bytecode.instructions.push_back({
        OpCode::SET_FIELD,
        0,
        objectRegister,
        destination,
        field->index
    });
}

void BytecodeGenerator::generateIf(
    const IfStatement& statement
) {
    if (statement.condition == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidCondition,
            "If condition cannot be null"
        );
    }

    auto generateScopedBlock =
        [this](
            const std::vector<
                std::unique_ptr<Statement>
            >& body
        ) {
            const auto previousVariables =
                variables;

            for (const auto& branch : body) {
                if (branch == nullptr) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidBytecodeState,
                        "Invalid statement in conditional block"
                    );
                }

                generateStatement(*branch);
            }

            variables = previousVariables;
        };

    const RegisterIndex conditionRegister =
        generateExpression(*statement.condition);

    const ConditionFacts facts =
        collectConditionFacts(*statement.condition);

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    smartCastScopes.emplace_back();

    applySmartCastFacts(facts.whenTrue);

    generateScopedBlock(statement.thenBranch);

    smartCastScopes.pop_back();

    std::vector<std::size_t> endJumps;

    const std::size_t jumpToEnd =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    endJumps.push_back(jumpToEnd);

    bytecode.instructions[jumpIfFalse].operand =
        instructionAddress(bytecode.instructions.size());

    smartCastScopes.emplace_back();

    applySmartCastFacts(facts.whenFalse);

    for (const auto& elseIf : statement.elseIfBranches) {
        if (
            elseIf == nullptr ||
            elseIf->condition == nullptr
        ) {
            BytecodeError::error(
                DiagnosticKind::InvalidCondition,
                "Invalid else-if branch"
            );
        }

        const ConditionFacts elseIfFacts =
            collectConditionFacts(*elseIf->condition);

        const RegisterIndex elseIfCondition =
            generateExpression(*elseIf->condition);

        const std::size_t branchJump =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP_IF_FALSE,
            0,
            elseIfCondition,
            0,
            0
        });

        smartCastScopes.emplace_back();

        applySmartCastFacts(elseIfFacts.whenTrue);

        generateScopedBlock(elseIf->thenBranch);

        smartCastScopes.pop_back();

        const std::size_t branchEnd =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP,
            0,
            0,
            0,
            0
        });

        endJumps.push_back(branchEnd);

        bytecode.instructions[branchJump].operand =
            instructionAddress(bytecode.instructions.size());

        smartCastScopes.back() =
            mergeSmartCastFacts(
                smartCastScopes.back(),
                elseIfFacts.whenFalse
            );
    }

    generateScopedBlock(statement.elseBranch);

    smartCastScopes.pop_back();

    const std::size_t end =
        bytecode.instructions.size();

    for (const std::size_t jump : endJumps) {
        bytecode.instructions[jump].operand =
            instructionAddress(end);
    }
}

void BytecodeGenerator::generateWhile(
    const WhileStatement& statement
) {
    if (statement.condition == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidLoopCondition,
            "While condition cannot be null"
        );
    }

    const std::size_t condition =
        bytecode.instructions.size();

    const RegisterIndex conditionRegister =
        generateExpression(*statement.condition);

    const ConditionFacts facts =
        collectConditionFacts(*statement.condition);

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    loopStack.push_back({
        {},
        {},
        tryStack.size()
    });

    smartCastScopes.emplace_back();

    applySmartCastFacts(facts.whenTrue);

    const auto previousVariables =
        variables;

    for (const auto& body : statement.body) {
        if (body == nullptr) {
            BytecodeError::error(
                DiagnosticKind::InvalidBytecodeState,
                "Invalid statement in while block"
            );
        }

        generateStatement(*body);
    }

    variables = previousVariables;

    smartCastScopes.pop_back();

    const std::size_t continueTarget =
        bytecode.instructions.size();

    for (
        const std::size_t jump :
        loopStack.back().continueJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(continueTarget);
    }

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        instructionAddress(condition)
    });

    const std::size_t end =
        bytecode.instructions.size();

    bytecode.instructions[jumpIfFalse].operand =
        instructionAddress(end);

    for (
        const std::size_t jump :
        loopStack.back().breakJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(end);
    }

    loopStack.pop_back();
}

void BytecodeGenerator::generateFor(
    const ForStatement& statement
) {
    if (statement.range == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidLoopCondition,
            "For loop requires a range expression"
        );
    }

    const auto* range =
        dynamic_cast<
            const RangeExpression*
        >(
            statement.range.get()
        );

    if (range == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecodeState,
            "For loop requires a range expression"
        );
    }

    const Type startType =
        expressionInfo(
            *range->start
        ).type;

    const Type endType =
        expressionInfo(
            *range->end
        ).type;

    if (
        !sameType(
            startType,
            endType
        ) ||
        startType.nullable
    ) {
        BytecodeError::error(
            DiagnosticKind::TypeMismatch,
            "For range endpoints must have the same non-nullable type"
        );
    }

    switch (startType.valueType) {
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
            break;

        default:
            BytecodeError::error(
                DiagnosticKind::InvalidType,
                "For range endpoints must have an integer type"
            );
    }

    const RegisterIndex startRegister =
        generateExpression(
            *range->start,
            &startType
        );

    const RegisterIndex endRegister =
        generateExpression(
            *range->end,
            &endType
        );

    const auto previousVariables =
        variables;

    variables.insert_or_assign(
        statement.variable,
        VariableInfo{
            startRegister,
            startType
        }
    );

    IntegerLiteral oneLiteral;
    oneLiteral.value = 1;

    const RegisterIndex oneRegister =
        generateIntegerLiteral(
            oneLiteral,
            &startType
        );

    const std::size_t condition =
        bytecode.instructions.size();

    const RegisterIndex conditionRegister =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::LE,
        conditionRegister,
        startRegister,
        endRegister
    });

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    loopStack.push_back({
        {},
        {},
        tryStack.size()
    });

    for (const auto& body : statement.body) {
        if (body == nullptr) {
            BytecodeError::error(
                DiagnosticKind::InvalidBytecodeState,
                "Invalid statement in for block"
            );
        }

        generateStatement(*body);
    }

    const std::size_t continueTarget =
        bytecode.instructions.size();

    for (
        const std::size_t jump :
        loopStack.back().continueJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(
                continueTarget
            );
    }

    bytecode.instructions.push_back({
        OpCode::ADD,
        startRegister,
        startRegister,
        oneRegister
    });

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        instructionAddress(condition)
    });

    const std::size_t end =
        bytecode.instructions.size();

    bytecode.instructions[
        jumpIfFalse
    ].operand =
        instructionAddress(end);

    for (
        const std::size_t jump :
        loopStack.back().breakJumps
    ) {
        bytecode.instructions[jump].operand =
            instructionAddress(end);
    }

    loopStack.pop_back();

    variables = previousVariables;
}

void BytecodeGenerator::generateReturn(
    const ReturnStatement& statement
) {
    if (!insideFunction) {
        BytecodeError::error(
            DiagnosticKind::ReturnOutsideFunction,
            "'return' used outside of a function"
        );
    }

    if (currentConstructor != nullptr) {
        if (statement.value != nullptr) {
            BytecodeError::error(
                DiagnosticKind::ReturnValueNotAllowed,
                "Constructor cannot return a value"
            );
        }

        const RegisterIndex nullRegister =
            generateNullLiteral(NullLiteral{});

        emitControlExit(0);

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            nullRegister
        });

        return;
    }

    if (statement.value != nullptr) {
        const Type* expectedType = nullptr;

        if (
            currentFunction != nullptr &&
            currentFunction->hasReturnType
        ) {
            expectedType =
                &currentFunction->returnType;
        }

        const RegisterIndex valueRegister =
            generateExpression(
                *statement.value,
                expectedType
            );

        emitControlExit(0);

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            valueRegister
        });

        return;
    }

    const RegisterIndex nullRegister =
        generateNullLiteral(NullLiteral{});

    emitControlExit(0);

    bytecode.instructions.push_back({
        OpCode::RETURN,
        0,
        nullRegister
    });
}

void BytecodeGenerator::generateThrow(
    const ThrowStatement& statement
) {
    if (!insideFunction) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "'throw' used outside of a function"
        );
    }

    if (statement.value == nullptr) {
        BytecodeError::error(
            DiagnosticKind::InvalidType,
            "Throw statement requires an exception object"
        );
    }

    const RegisterIndex exceptionRegister =
        generateExpression(
            *statement.value
        );

    bytecode.instructions.push_back({
        OpCode::THROW,
        0,
        exceptionRegister
    });
}

void BytecodeGenerator::emitControlExit(
    std::size_t targetTryDepth
) {
    if (targetTryDepth > tryStack.size()) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecodeState,
            "Invalid try context depth"
        );
    }

    const auto previousTryStack =
        tryStack;

    const auto previousVariables =
        variables;

    while (
        tryStack.size() > targetTryDepth
    ) {
        const TryContext context =
            tryStack.back();

        tryStack.pop_back();

        bytecode.instructions.push_back({
            OpCode::POP_HANDLER
        });

        if (context.finallyBody == nullptr) {
            continue;
        }

        const auto finallyVariables =
            variables;

        for (
            const std::unique_ptr<Statement>& bodyStatement :
            *context.finallyBody
        ) {
            if (bodyStatement == nullptr) {
                BytecodeError::error(
                    DiagnosticKind::InvalidBytecodeState,
                    "Invalid statement in finally block"
                );
            }

            generateStatement(
                *bodyStatement
            );
        }

        variables = finallyVariables;
    }

    tryStack = previousTryStack;
    variables = previousVariables;
}

void BytecodeGenerator::generateTry(
    const TryStatement& statement
) {
    if (!insideFunction) {
        BytecodeError::error(
            DiagnosticKind::CodegenError,
            "'try' used outside of a function"
        );
    }

    if (
        statement.catches.empty() &&
        !statement.hasFinally
    ) {
        BytecodeError::error(
            DiagnosticKind::InvalidBytecodeState,
            "Try statement requires catch or finally"
        );
    }

    auto generateBlock =
        [this](
            const std::vector<
                std::unique_ptr<Statement>
            >& body
        ) {
            const auto previousVariables =
                variables;

            for (
                const std::unique_ptr<Statement>& bodyStatement :
                body
            ) {
                if (bodyStatement == nullptr) {
                    BytecodeError::error(
                        DiagnosticKind::InvalidBytecodeState,
                        "Invalid statement in exception block"
                    );
                }

                generateStatement(
                    *bodyStatement
                );
            }

            variables = previousVariables;
        };

    const RegisterIndex exceptionRegister =
        allocateRegister();

    const std::size_t handlerPush =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::PUSH_HANDLER,
        exceptionRegister,
        0,
        0,
        0
    });

    tryStack.push_back({
        statement.hasFinally
            ? &statement.finallyBody
            : nullptr
    });

    generateBlock(
        statement.tryBody
    );

    tryStack.pop_back();

    bytecode.instructions.push_back({
        OpCode::POP_HANDLER
    });

    if (statement.hasFinally) {
        generateBlock(
            statement.finallyBody
        );
    }

    std::vector<std::size_t> endJumps;

    auto addEndJump =
        [this, &endJumps]() {
            const std::size_t jump =
                bytecode.instructions.size();

            bytecode.instructions.push_back({
                OpCode::JUMP,
                0,
                0,
                0,
                0
            });

            endJumps.push_back(jump);
        };

    addEndJump();

    bytecode.instructions[
        handlerPush
    ].operand =
        instructionAddress(
            bytecode.instructions.size()
        );

    Type exceptionType;
    exceptionType.valueType =
        ValueType::Object;
    exceptionType.className =
        "Exception";

    struct CatchFinalizerHandler {
        std::size_t instructionIndex;
        RegisterIndex exceptionRegister;
    };

    std::vector<CatchFinalizerHandler>
        catchFinalizerHandlers;

    for (
        const CatchClause& clause :
        statement.catches
    ) {
        std::size_t failedTypeJump = 0;
        bool hasFailedTypeJump = false;

        Type catchType =
            exceptionType;

        if (clause.hasType) {
            catchType =
                clause.type;

            if (
                catchType.valueType != ValueType::Object ||
                catchType.isArray ||
                catchType.isGenericParameter ||
                catchType.nullable
            ) {
                BytecodeError::error(
                    DiagnosticKind::InvalidType,
                    "Invalid catch type"
                );
            }

            const auto classIt =
                classes.find(
                    catchType.className
                );

            if (classIt == classes.end()) {
                BytecodeError::error(
                    DiagnosticKind::UndefinedClass,
                    "Unknown catch class: " +
                    catchType.className
                );
            }

            const RegisterIndex matchRegister =
                allocateRegister();

            bytecode.instructions.push_back({
                OpCode::IS,
                matchRegister,
                exceptionRegister,
                static_cast<std::uint8_t>(
                    IsTargetKind::Class
                ),
                classIt->second
            });

            failedTypeJump =
                bytecode.instructions.size();

            hasFailedTypeJump = true;

            bytecode.instructions.push_back({
                OpCode::JUMP_IF_FALSE,
                0,
                matchRegister,
                0,
                0
            });
        }

        const auto previousVariables =
            variables;

        variables.insert_or_assign(
            clause.variableName,
            VariableInfo{
                exceptionRegister,
                catchType
            }
        );

        if (statement.hasFinally) {
            const RegisterIndex catchExceptionRegister =
                allocateRegister();

            const std::size_t catchHandler =
                bytecode.instructions.size();

            bytecode.instructions.push_back({
                OpCode::PUSH_HANDLER,
                catchExceptionRegister,
                0,
                0,
                0
            });

            catchFinalizerHandlers.push_back({
                catchHandler,
                catchExceptionRegister
            });

            tryStack.push_back({
                &statement.finallyBody
            });
        }

        generateBlock(
            clause.body
        );

        variables = previousVariables;

        if (statement.hasFinally) {
            tryStack.pop_back();

            bytecode.instructions.push_back({
                OpCode::POP_HANDLER
            });

            generateBlock(
                statement.finallyBody
            );
        }

        addEndJump();

        if (hasFailedTypeJump) {
            bytecode.instructions[
                failedTypeJump
            ].operand =
                instructionAddress(
                    bytecode.instructions.size()
                );
        }
    }

    if (statement.hasFinally) {
        generateBlock(
            statement.finallyBody
        );
    }

    bytecode.instructions.push_back({
        OpCode::THROW,
        0,
        exceptionRegister
    });

    for (
        const CatchFinalizerHandler& handler :
        catchFinalizerHandlers
    ) {
        bytecode.instructions[
            handler.instructionIndex
        ].operand =
            instructionAddress(
                bytecode.instructions.size()
            );

        generateBlock(
            statement.finallyBody
        );

        bytecode.instructions.push_back({
            OpCode::THROW,
            0,
            handler.exceptionRegister
        });
    }

    const std::size_t end =
        bytecode.instructions.size();

    for (
        const std::size_t jump :
        endJumps
    ) {
        bytecode.instructions[
            jump
        ].operand =
            instructionAddress(end);
    }
}

void BytecodeGenerator::generateBreak() {
    if (loopStack.empty()) {
        BytecodeError::error(
            DiagnosticKind::BreakOutsideLoop,
            "'break' used outside of a loop"
        );
    }

    const std::size_t targetTryDepth =
        loopStack.back().tryDepth;

    emitControlExit(
        targetTryDepth
    );

    const std::size_t jump =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    loopStack.back().breakJumps.push_back(
        jump
    );
}

void BytecodeGenerator::generateContinue() {
    if (loopStack.empty()) {
        BytecodeError::error(
            DiagnosticKind::ContinueOutsideLoop,
            "'continue' used outside of a loop"
        );
    }

    const std::size_t targetTryDepth =
        loopStack.back().tryDepth;

    emitControlExit(
        targetTryDepth
    );

    const std::size_t jump =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    loopStack.back().continueJumps.push_back(
        jump
    );
}