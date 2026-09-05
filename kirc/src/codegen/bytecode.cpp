#include "bytecode.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

std::uint16_t instructionAddress(std::size_t value) {
    if (value > std::numeric_limits<std::uint16_t>::max()) {
        throw std::runtime_error(
            "Instruction address limit exceeded"
        );
    }

    return static_cast<std::uint16_t>(value);
}

}

Bytecode BytecodeGenerator::generate(const Program& program) {
    bytecode = {};
    nextRegister = 0;
    variables.clear();
    variableTypes.clear();
    functions.clear();
    functionDeclarations.clear();
    loopStack.clear();

    insideFunction = false;
    currentFunctionIndex = 0;
    currentFunction = nullptr;

    for (const auto& statement : program.statements) {
        const auto* function =
            dynamic_cast<const FunctionDeclaration*>(statement.get());

        if (function == nullptr) {
            continue;
        }

        if (
            bytecode.functions.size() >=
            std::numeric_limits<std::uint16_t>::max()
        ) {
            throw std::runtime_error(
                "Function count limit exceeded"
            );
        }

        const std::uint16_t index =
            static_cast<std::uint16_t>(
                bytecode.functions.size()
            );

        registerFunction(*function, index);

        FunctionInfo info;

        info.name = function->name;
        info.address = 0;

        if (
            function->parameters.size() >
            std::numeric_limits<std::uint8_t>::max()
        ) {
            throw std::runtime_error(
                "Too many function parameters"
            );
        }

        info.parameterCount =
            static_cast<std::uint8_t>(
                function->parameters.size()
            );

        info.registerCount = 0;

        bytecode.functions.push_back(std::move(info));
    }

    const std::size_t jumpToMain =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    for (std::size_t i = 0; i < program.statements.size(); ++i) {
        const auto* function =
            dynamic_cast<const FunctionDeclaration*>(
                program.statements[i].get()
            );

        if (function == nullptr) {
            continue;
        }

        std::vector<Type> parameterTypes;
        parameterTypes.reserve(function->parameters.size());

        for (const FunctionParameter& parameter : function->parameters) {
            parameterTypes.push_back(parameter.type);
        }

        const auto functionIt =
            functions.find(
                signatureName(function->name, parameterTypes)
            );

        if (functionIt == functions.end()) {
            throw std::runtime_error(
                "Internal error: function not registered"
            );
        }

        generateFunction(*function, functionIt->second);
    }

    const std::size_t mainAddress =
        bytecode.instructions.size();

    bytecode.instructions[jumpToMain].operand =
        instructionAddress(mainAddress);

    for (const auto& statement : program.statements) {
        if (
            dynamic_cast<const FunctionDeclaration*>(
                statement.get()
            ) != nullptr
        ) {
            continue;
        }

        generateStatement(*statement);
    }

    bytecode.instructions.push_back({
        OpCode::RETURN
    });

    return std::move(bytecode);
}

void BytecodeGenerator::registerFunction(
    const FunctionDeclaration& function,
    std::uint16_t index
) {
    std::vector<Type> parameterTypes;
    parameterTypes.reserve(function.parameters.size());

    for (const FunctionParameter& parameter : function.parameters) {
        parameterTypes.push_back(parameter.type);
    }

    const std::string signature =
        signatureName(function.name, parameterTypes);

    if (functions.contains(signature)) {
        throw std::runtime_error(
            "Function '" + signature + "' already declared"
        );
    }

    functions.emplace(signature, index);
    functionDeclarations.emplace(signature, &function);
}

std::uint8_t BytecodeGenerator::allocateRegister() {
    if (nextRegister >= 255) {
        throw std::runtime_error(
            "Register limit exceeded"
        );
    }

    return nextRegister++;
}

void BytecodeGenerator::generateStatement(
    const Statement& statement
) {
    if (
        const auto* variable =
            dynamic_cast<const VariableDeclaration*>(&statement)
    ) {
        generateVariableDeclaration(*variable);
        return;
    }

    if (
        const auto* assignment =
            dynamic_cast<const Assignment*>(&statement)
    ) {
        generateAssignment(*assignment);
        return;
    }

    if (
        const auto* println =
            dynamic_cast<const Println*>(&statement)
    ) {
        for (const auto& argument : println->arguments) {
            const std::uint8_t argumentRegister =
                generateExpression(*argument);

            bytecode.instructions.push_back({
                OpCode::PRINTLN,
                argumentRegister
            });
        }

        return;
    }

    if (
        const auto* ifStatement =
            dynamic_cast<const IfStatement*>(&statement)
    ) {
        generateIf(*ifStatement);
        return;
    }

    if (
        const auto* whileStatement =
            dynamic_cast<const WhileStatement*>(&statement)
    ) {
        generateWhile(*whileStatement);
        return;
    }

    if (
        const auto* forStatement =
            dynamic_cast<const ForStatement*>(&statement)
    ) {
        generateFor(*forStatement);
        return;
    }

    if (
        const auto* returnStatement =
            dynamic_cast<const ReturnStatement*>(&statement)
    ) {
        generateReturn(*returnStatement);
        return;
    }

    if (
        dynamic_cast<const BreakStatement*>(&statement) != nullptr
    ) {
        generateBreak();
        return;
    }

    if (
        dynamic_cast<const ContinueStatement*>(&statement) != nullptr
    ) {
        generateContinue();
        return;
    }

    if (
        dynamic_cast<const FunctionDeclaration*>(&statement) != nullptr
    ) {
        throw std::runtime_error(
            "Nested functions are not supported"
        );
    }

    throw std::runtime_error(
        "Unsupported statement in bytecode generator"
    );
}

std::uint8_t BytecodeGenerator::generateExpression(
    const Expression& expression,
    const Type* expectedType
) {
    if (
        const auto* integer =
            dynamic_cast<const IntegerLiteral*>(&expression)
    ) {
        return generateIntegerLiteral(*integer, expectedType);
    }

    if (
        const auto* floating =
            dynamic_cast<const FloatLiteral*>(&expression)
    ) {
        return generateFloatLiteral(*floating);
    }

    if (
        const auto* string =
            dynamic_cast<const StringLiteral*>(&expression)
    ) {
        return generateStringLiteral(*string);
    }

    if (
        const auto* character =
            dynamic_cast<const CharLiteral*>(&expression)
    ) {
        return generateCharLiteral(*character);
    }

    if (
        const auto* boolean =
            dynamic_cast<const BoolLiteral*>(&expression)
    ) {
        return generateBoolLiteral(*boolean);
    }

    if (
        const auto* nullLiteral =
            dynamic_cast<const NullLiteral*>(&expression)
    ) {
        return generateNullLiteral(*nullLiteral);
    }

    if (
        const auto* identifier =
            dynamic_cast<const Identifier*>(&expression)
    ) {
        return generateIdentifier(*identifier);
    }

    if (
        const auto* binary =
            dynamic_cast<const BinaryExpression*>(&expression)
    ) {
        return generateBinaryExpression(*binary);
    }

    if (
        const auto* comparison =
            dynamic_cast<const ComparisonExpression*>(&expression)
    ) {
        return generateComparisonExpression(*comparison);
    }

    if (
        const auto* logical =
            dynamic_cast<const LogicalExpression*>(&expression)
    ) {
        return generateLogicalExpression(*logical);
    }

    if (
        const auto* unary =
            dynamic_cast<const UnaryExpression*>(&expression)
    ) {
        return generateUnaryExpression(*unary);
    }

    if (
        const auto* isExpression =
            dynamic_cast<const IsExpression*>(&expression)
    ) {
        return generateIsExpression(*isExpression);
    }

    if (
        const auto* range =
            dynamic_cast<const RangeExpression*>(&expression)
    ) {
        return generateRangeExpression(*range);
    }

    if (
        const auto* call =
            dynamic_cast<const CallExpression*>(&expression)
    ) {
        return generateCallExpression(*call);
    }

    throw std::runtime_error(
        "Unsupported expression in bytecode generator"
    );
}

std::uint8_t BytecodeGenerator::generateIntegerLiteral(
    const IntegerLiteral& expression,
    const Type* expectedType
) {
    if (expectedType != nullptr &&
        expectedType->valueType == ValueType::Byte &&
        expectedType->nullable == false) {
        if (expression.value < 0 || expression.value > 255) {
            throw std::runtime_error(
                "Integer literal is out of byte range"
            );
        }

        const std::uint8_t destination =
            allocateRegister();

        const std::uint16_t constantIndex =
            bytecode.constantPool.add(
                static_cast<std::uint8_t>(expression.value)
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            destination,
            0,
            0,
            constantIndex
        });

        return destination;
    }

    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(
            static_cast<std::int64_t>(expression.value)
        );

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateFloatLiteral(
    const FloatLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(expression.value);

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateStringLiteral(
    const StringLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(expression.value);

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateCharLiteral(
    const CharLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(expression.value);

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateBoolLiteral(
    const BoolLiteral& expression
) {
    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(expression.value);

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateNullLiteral(
    const NullLiteral& expression
) {
    (void)expression;

    const std::uint8_t destination =
        allocateRegister();

    const std::uint16_t constantIndex =
        bytecode.constantPool.add(NullValue{});

    bytecode.instructions.push_back({
        OpCode::LOAD_CONST,
        destination,
        0,
        0,
        constantIndex
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateIdentifier(
    const Identifier& expression
) {
    const auto it =
        variables.find(expression.name);

    if (it == variables.end()) {
        throw std::runtime_error(
            "Undefined variable '" +
            expression.name +
            "'"
        );
    }

    return it->second;
}

std::uint8_t BytecodeGenerator::generateBinaryExpression(
    const BinaryExpression& expression
) {
    const std::uint8_t leftRegister =
        generateExpression(*expression.left);

    const std::uint8_t rightRegister =
        generateExpression(*expression.right);

    const std::uint8_t destination =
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

        default:
            throw std::runtime_error(
                "Unsupported binary operator"
            );
    }

    bytecode.instructions.push_back({
        opcode,
        destination,
        leftRegister,
        rightRegister
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateComparisonExpression(
    const ComparisonExpression& expression
) {
    const std::uint8_t leftRegister =
        generateExpression(*expression.left);

    const std::uint8_t rightRegister =
        generateExpression(*expression.right);

    const std::uint8_t destination =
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

        default:
            throw std::runtime_error(
                "Unsupported comparison operator"
            );
    }

    bytecode.instructions.push_back({
        opcode,
        destination,
        leftRegister,
        rightRegister
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateLogicalExpression(
    const LogicalExpression& expression
) {
    const std::uint8_t leftRegister =
        generateExpression(*expression.left);

    const std::uint8_t rightRegister =
        generateExpression(*expression.right);

    const std::uint8_t destination =
        allocateRegister();

    OpCode opcode;

    switch (expression.operatorType) {
        case LogicalOperator::And:
            opcode = OpCode::AND;
            break;

        case LogicalOperator::Or:
            opcode = OpCode::OR;
            break;

        default:
            throw std::runtime_error(
                "Unsupported logical operator"
            );
    }

    bytecode.instructions.push_back({
        opcode,
        destination,
        leftRegister,
        rightRegister
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateUnaryExpression(
    const UnaryExpression& expression
) {
    const std::uint8_t operandRegister =
        generateExpression(*expression.operand);

    const std::uint8_t destination =
        allocateRegister();

    OpCode opcode;

    switch (expression.operatorType) {
        case UnaryOperator::Not:
            opcode = OpCode::NOT;
            break;

        default:
            throw std::runtime_error(
                "Unsupported unary operator"
            );
    }

    bytecode.instructions.push_back({
        opcode,
        destination,
        operandRegister
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateIsExpression(
    const IsExpression& expression
) {
    const std::uint8_t valueRegister =
        generateExpression(*expression.value);

    const std::uint8_t destination =
        allocateRegister();

    std::uint16_t typeCode;

    switch (expression.type) {
        case ValueType::Int:
            typeCode = 0;
            break;

        case ValueType::Float:
            typeCode = 1;
            break;

        case ValueType::String:
            typeCode = 2;
            break;

        case ValueType::Bool:
            typeCode = 3;
            break;

        case ValueType::Char:
            typeCode = 4;
            break;

        case ValueType::Byte:
            typeCode = 5;
            break;

        default:
            throw std::runtime_error(
                "Unsupported type in is expression"
            );
    }

    bytecode.instructions.push_back({
        OpCode::IS,
        destination,
        valueRegister,
        0,
        typeCode
    });

    return destination;
}

std::uint8_t BytecodeGenerator::generateRangeExpression(
    const RangeExpression& expression
) {
    if (
        expression.start == nullptr ||
        expression.end == nullptr
    ) {
        throw std::runtime_error(
            "Invalid range expression"
        );
    }

    // Range expressions are represented by their start and end values.
    // The for-loop generator consumes the RangeExpression directly.
    const std::uint8_t startRegister =
        generateExpression(*expression.start);

    (void)generateExpression(*expression.end);

    return startRegister;
}

std::uint8_t BytecodeGenerator::generateCallExpression(
    const CallExpression& expression
) {
    const auto* identifier =
        dynamic_cast<const Identifier*>(
            expression.callee.get()
        );

    if (identifier == nullptr) {
        throw std::runtime_error(
            "Only function identifiers can be called"
        );
    }

    std::vector<ExpressionInfo> argumentInfo;
    argumentInfo.reserve(expression.arguments.size());

    for (const auto& argument : expression.arguments) {
        argumentInfo.push_back(
            expressionInfo(*argument)
        );
    }

    const FunctionDeclaration& function =
        resolveFunction(
            identifier->name,
            argumentInfo
        );

    if (!function.hasReturnType) {
        throw std::runtime_error(
            "Function '" +
            function.name +
            "' has no return type and cannot be used as an expression"
        );
    }

    std::vector<Type> parameterTypes;
    parameterTypes.reserve(function.parameters.size());

    for (const FunctionParameter& parameter : function.parameters) {
        parameterTypes.push_back(parameter.type);
    }

    const auto functionIt =
        functions.find(
            signatureName(
                function.name,
                parameterTypes
            )
        );

    if (functionIt == functions.end()) {
        throw std::runtime_error(
            "Internal error: resolved function is not registered"
        );
    }

    if (
        expression.arguments.size() !=
        function.parameters.size()
    ) {
        throw std::runtime_error(
            "Function '" +
            identifier->name +
            "' expects " +
            std::to_string(function.parameters.size()) +
            " arguments, but got " +
            std::to_string(expression.arguments.size())
        );
    }

    std::vector<std::uint8_t> argumentRegisters;

    argumentRegisters.reserve(
        expression.arguments.size()
    );

    for (std::size_t i = 0; i < expression.arguments.size(); ++i) {
        argumentRegisters.push_back(
            generateExpression(
                *expression.arguments[i],
                &function.parameters[i].type
            )
        );
    }

    std::uint8_t firstArgumentRegister = 0;

    if (!argumentRegisters.empty()) {
        firstArgumentRegister =
            allocateRegister();

        for (
            std::size_t i = 0;
            i < argumentRegisters.size();
            ++i
        ) {
            if (
                i >
                static_cast<std::size_t>(
                    std::numeric_limits<std::uint8_t>::max() -
                    firstArgumentRegister
                )
            ) {
                throw std::runtime_error(
                    "Register limit exceeded"
                );
            }

            const std::uint8_t destination =
                static_cast<std::uint8_t>(
                    firstArgumentRegister + i
                );

            if (
                destination !=
                argumentRegisters[i]
            ) {
                bytecode.instructions.push_back({
                    OpCode::MOVE,
                    destination,
                    argumentRegisters[i]
                });
            }

            if (
                i + 1 <
                argumentRegisters.size()
            ) {
                allocateRegister();
            }
        }
    }

    if (
        argumentRegisters.size() >
        std::numeric_limits<std::uint8_t>::max()
    ) {
        throw std::runtime_error(
            "Too many function arguments"
        );
    }

    const std::uint8_t destination =
        allocateRegister();

    bytecode.instructions.push_back({
        OpCode::CALL,
        destination,
        firstArgumentRegister,
        static_cast<std::uint8_t>(
            argumentRegisters.size()
        ),
        functionIt->second
    });

    return destination;
}

void BytecodeGenerator::generateVariableDeclaration(
    const VariableDeclaration& statement
) {
    if (variables.contains(statement.name)) {
        throw std::runtime_error(
            "Variable '" +
            statement.name +
            "' already declared"
        );
    }

    if (statement.initializer == nullptr) {
        throw std::runtime_error(
            "Variable '" +
            statement.name +
            "' requires an initializer"
        );
    }

    const Type inferredType =
        expressionInfo(*statement.initializer).type;

    const Type variableType =
        statement.hasExplicitType
            ? statement.type
            : inferredType;

    const std::uint8_t valueRegister =
        generateExpression(
            *statement.initializer,
            statement.hasExplicitType
                ? &statement.type
                : nullptr
        );

    variables[statement.name] =
        valueRegister;

    variableTypes[statement.name] =
        variableType;
}

void BytecodeGenerator::generateAssignment(
    const Assignment& statement
) {
    const auto it =
        variables.find(statement.name);

    if (it == variables.end()) {
        throw std::runtime_error(
            "Undefined variable '" +
            statement.name +
            "'"
        );
    }

    const auto typeIt =
        variableTypes.find(statement.name);

    if (typeIt == variableTypes.end()) {
        throw std::runtime_error(
            "Internal error: variable type is not registered"
        );
    }

    const std::uint8_t valueRegister =
        generateExpression(
            *statement.value,
            &typeIt->second
        );

    if (valueRegister != it->second) {
        bytecode.instructions.push_back({
            OpCode::MOVE,
            it->second,
            valueRegister
        });
    }
}

void BytecodeGenerator::generateIf(
    const IfStatement& statement
) {
    std::vector<std::size_t> endJumps;

    const std::uint8_t conditionRegister =
        generateExpression(*statement.condition);

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    for (const auto& branchStatement :
         statement.thenBranch) {
        generateStatement(*branchStatement);
    }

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
        instructionAddress(
            bytecode.instructions.size()
        );

    for (const auto& elseIf :
         statement.elseIfBranches) {
        const std::uint8_t elseIfCondition =
            generateExpression(*elseIf->condition);

        const std::size_t elseIfJumpIfFalse =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP_IF_FALSE,
            0,
            elseIfCondition,
            0,
            0
        });

        for (const auto& branchStatement :
             elseIf->thenBranch) {
            generateStatement(*branchStatement);
        }

        const std::size_t elseIfJumpToEnd =
            bytecode.instructions.size();

        bytecode.instructions.push_back({
            OpCode::JUMP,
            0,
            0,
            0,
            0
        });

        endJumps.push_back(
            elseIfJumpToEnd
        );

        bytecode.instructions[elseIfJumpIfFalse].operand =
            instructionAddress(
                bytecode.instructions.size()
            );
    }

    for (const auto& branchStatement :
         statement.elseBranch) {
        generateStatement(*branchStatement);
    }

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
    const std::size_t condition =
        bytecode.instructions.size();

    const std::uint8_t conditionRegister =
        generateExpression(*statement.condition);

    const std::size_t jumpIfFalse =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP_IF_FALSE,
        0,
        conditionRegister,
        0,
        0
    });

    loopStack.push_back({});

    for (const auto& bodyStatement :
         statement.body) {
        generateStatement(*bodyStatement);
    }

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
    if (variables.contains(statement.variable)) {
        throw std::runtime_error(
            "Variable '" +
            statement.variable +
            "' already declared"
        );
    }

    const auto* range =
        dynamic_cast<const RangeExpression*>(
            statement.range.get()
        );

    if (range == nullptr) {
        throw std::runtime_error(
            "For loop requires a range expression"
        );
    }

    const Type startType =
        expressionInfo(*range->start).type;

    const Type endType =
        expressionInfo(*range->end).type;

    if (!sameType(startType, endType) || startType.nullable) {
        throw std::runtime_error(
            "For range endpoints must have the same non-nullable type"
        );
    }

    if (startType.valueType != ValueType::Int &&
        startType.valueType != ValueType::Byte) {
        throw std::runtime_error(
            "For range endpoints must have type int or byte"
        );
    }

    const std::uint8_t startRegister =
        generateExpression(*range->start, &startType);

    const std::uint8_t endRegister =
        generateExpression(*range->end, &endType);

    variables[statement.variable] =
        startRegister;

    variableTypes[statement.variable] =
        startType;

    const std::uint8_t oneRegister =
        allocateRegister();

    if (startType.valueType == ValueType::Byte) {
        const std::uint16_t oneConstant =
            bytecode.constantPool.add(
                static_cast<std::uint8_t>(1)
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            oneRegister,
            0,
            0,
            oneConstant
        });
    }
    else {
        const std::uint16_t oneConstant =
            bytecode.constantPool.add(
                static_cast<std::int64_t>(1)
            );

        bytecode.instructions.push_back({
            OpCode::LOAD_CONST,
            oneRegister,
            0,
            0,
            oneConstant
        });
    }

    const std::size_t condition =
        bytecode.instructions.size();

    const std::uint8_t conditionRegister =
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

    loopStack.push_back({});

    for (const auto& bodyStatement :
         statement.body) {
        generateStatement(*bodyStatement);
    }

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

    variables.erase(statement.variable);
    variableTypes.erase(statement.variable);
}

void BytecodeGenerator::generateReturn(
    const ReturnStatement& statement
) {
    if (!insideFunction) {
        throw std::runtime_error(
            "'return' used outside of a function"
        );
    }

    if (currentFunction == nullptr) {
        throw std::runtime_error(
            "Internal error: current function is not set"
        );
    }

    if (statement.value != nullptr) {
        const Type* expectedType = nullptr;

        if (currentFunction->hasReturnType) {
            expectedType = &currentFunction->returnType;
        }

        const std::uint8_t valueRegister =
            generateExpression(
                *statement.value,
                expectedType
            );

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            valueRegister
        });

        return;
    }

    const std::uint8_t nullRegister =
        generateNullLiteral(NullLiteral{});

    bytecode.instructions.push_back({
        OpCode::RETURN,
        0,
        nullRegister
    });
}

void BytecodeGenerator::generateFunction(
    const FunctionDeclaration& statement,
    std::uint16_t functionIndex
) {
    const std::size_t address =
        bytecode.instructions.size();

    bytecode.functions[functionIndex].address =
        instructionAddress(address);

    auto previousVariables =
        std::move(variables);

    auto previousVariableTypes =
        std::move(variableTypes);

    auto previousLoopStack =
        std::move(loopStack);

    const std::uint8_t previousNextRegister =
        nextRegister;

    const bool previousInsideFunction =
        insideFunction;

    const std::uint16_t previousFunctionIndex =
        currentFunctionIndex;

    const FunctionDeclaration* previousFunction =
        currentFunction;

    variables.clear();
    variableTypes.clear();
    loopStack.clear();

    nextRegister = 0;
    insideFunction = true;
    currentFunctionIndex = functionIndex;
    currentFunction = &statement;

    for (const auto& parameter :
         statement.parameters) {
        if (variables.contains(parameter.name)) {
            throw std::runtime_error(
                "Duplicate parameter '" +
                parameter.name +
                "' in function '" +
                statement.name +
                "'"
            );
        }

        const std::uint8_t parameterRegister =
            allocateRegister();

        variables[parameter.name] =
            parameterRegister;

        variableTypes[parameter.name] =
            parameter.type;
    }

    for (const auto& bodyStatement :
         statement.body) {
        generateStatement(*bodyStatement);
    }

    const bool endsWithReturn =
        !statement.body.empty() &&
        dynamic_cast<const ReturnStatement*>(
            statement.body.back().get()
        ) != nullptr;

    if (!endsWithReturn) {
        const std::uint8_t nullRegister =
            generateNullLiteral(NullLiteral{});

        bytecode.instructions.push_back({
            OpCode::RETURN,
            0,
            nullRegister
        });
    }

    bytecode.functions[functionIndex].registerCount =
        nextRegister;

    variables =
        std::move(previousVariables);

    variableTypes =
        std::move(previousVariableTypes);

    loopStack =
        std::move(previousLoopStack);

    nextRegister =
        previousNextRegister;

    insideFunction =
        previousInsideFunction;

    currentFunctionIndex =
        previousFunctionIndex;

    currentFunction =
        previousFunction;
}

void BytecodeGenerator::generateBreak() {
    if (loopStack.empty()) {
        throw std::runtime_error(
            "'break' used outside of a loop"
        );
    }

    const std::size_t jump =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    loopStack.back().breakJumps.push_back(jump);
}

void BytecodeGenerator::generateContinue() {
    if (loopStack.empty()) {
        throw std::runtime_error(
            "'continue' used outside of a loop"
        );
    }

    const std::size_t jump =
        bytecode.instructions.size();

    bytecode.instructions.push_back({
        OpCode::JUMP,
        0,
        0,
        0,
        0
    });

    loopStack.back().continueJumps.push_back(jump);
}

BytecodeGenerator::ExpressionInfo BytecodeGenerator::expressionInfo(
    const Expression& expression
) const {
    if (const auto* value =
            dynamic_cast<const IntegerLiteral*>(&expression)) {
        return {
            Type{ValueType::Int, false},
            false,
            static_cast<std::int64_t>(value->value)
        };
    }

    if (dynamic_cast<const FloatLiteral*>(&expression) != nullptr) {
        return {
            Type{ValueType::Float, false},
            false,
            std::nullopt
        };
    }

    if (dynamic_cast<const StringLiteral*>(&expression) != nullptr) {
        return {
            Type{ValueType::String, false},
            false,
            std::nullopt
        };
    }

    if (dynamic_cast<const CharLiteral*>(&expression) != nullptr) {
        return {
            Type{ValueType::Char, false},
            false,
            std::nullopt
        };
    }

    if (dynamic_cast<const BoolLiteral*>(&expression) != nullptr) {
        return {
            Type{ValueType::Bool, false},
            false,
            std::nullopt
        };
    }

    if (dynamic_cast<const NullLiteral*>(&expression) != nullptr) {
        return {
            Type{ValueType::Int, true},
            true,
            std::nullopt
        };
    }

    if (const auto* value =
            dynamic_cast<const Identifier*>(&expression)) {
        const auto it =
            variableTypes.find(value->name);

        if (it == variableTypes.end()) {
            throw std::runtime_error(
                "Undefined variable '" + value->name + "'"
            );
        }

        return {
            it->second,
            false,
            std::nullopt
        };
    }

    if (const auto* value =
            dynamic_cast<const BinaryExpression*>(&expression)) {
        const ExpressionInfo left =
            expressionInfo(*value->left);

        return {
            left.type,
            false,
            std::nullopt
        };
    }

    if (
        dynamic_cast<const ComparisonExpression*>(&expression) != nullptr ||
        dynamic_cast<const LogicalExpression*>(&expression) != nullptr ||
        dynamic_cast<const UnaryExpression*>(&expression) != nullptr ||
        dynamic_cast<const IsExpression*>(&expression) != nullptr
    ) {
        return {
            Type{ValueType::Bool, false},
            false,
            std::nullopt
        };
    }

    if (const auto* value =
            dynamic_cast<const RangeExpression*>(&expression)) {
        const ExpressionInfo start =
            expressionInfo(*value->start);

        return {
            start.type,
            false,
            std::nullopt
        };
    }

    if (const auto* value =
            dynamic_cast<const CallExpression*>(&expression)) {
        const auto* identifier =
            dynamic_cast<const Identifier*>(
                value->callee.get()
            );

        if (identifier == nullptr) {
            throw std::runtime_error(
                "Only function identifiers can be called"
            );
        }

        std::vector<ExpressionInfo> arguments;
        arguments.reserve(value->arguments.size());

        for (const auto& argument : value->arguments) {
            arguments.push_back(
                expressionInfo(*argument)
            );
        }

        const FunctionDeclaration& function =
            resolveFunction(
                identifier->name,
                arguments
            );

        if (!function.hasReturnType) {
            throw std::runtime_error(
                "Function '" +
                function.name +
                "' has no return type"
            );
        }

        return {
            function.returnType,
            false,
            std::nullopt
        };
    }

    throw std::runtime_error(
        "Unsupported expression for type information"
    );
}

const FunctionDeclaration& BytecodeGenerator::resolveFunction(
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const FunctionDeclaration* selected = nullptr;
    int bestScore = std::numeric_limits<int>::max();

    for (const auto& entry : functionDeclarations) {
        const FunctionDeclaration* function = entry.second;

        if (function->name != name ||
            function->parameters.size() != arguments.size()) {
            continue;
        }

        int score = 0;
        bool matches = true;

        for (std::size_t i = 0; i < arguments.size(); ++i) {
            const Type& target =
                function->parameters[i].type;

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

            if (sameType(target, argument.type)) {
                continue;
            }

            if (
                target.valueType == ValueType::Byte &&
                !target.nullable &&
                argument.type.valueType == ValueType::Int &&
                !argument.type.nullable &&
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
            selected = function;
            bestScore = score;
            continue;
        }

        if (score == bestScore) {
            throw std::runtime_error(
                "Ambiguous call to overloaded function '" +
                name +
                "'"
            );
        }
    }

    if (selected == nullptr) {
        throw std::runtime_error(
            "No matching overload for function '" +
            name +
            "'"
        );
    }

    return *selected;
}

bool BytecodeGenerator::sameType(
    const Type& left,
    const Type& right
) {
    return left.valueType == right.valueType &&
           left.nullable == right.nullable;
}

bool BytecodeGenerator::isAssignable(
    const Type& target,
    const ExpressionInfo& value
) {
    if (value.isNullLiteral) {
        return target.nullable;
    }

    return sameType(target, value.type);
}

std::string BytecodeGenerator::typeName(
    const Type& type
) {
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

    for (std::size_t i = 0; i < parameters.size(); ++i) {
        if (i != 0) {
            output << ", ";
        }

        output << typeName(parameters[i]);
    }

    output << ')';

    return output.str();
}
