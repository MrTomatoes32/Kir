#include "checker.hpp"

#include <cstdint>
#include <sstream>
#include <stdexcept>

void TypeChecker::check(const Program& program) {
    functions.clear();
    scopes.clear();
    currentFunction = nullptr;

    collectFunctions(program);

    pushScope();

    for (const std::unique_ptr<Statement>& statement : program.statements) {
        checkTopLevelStatement(*statement);
    }

    popScope();
}

void TypeChecker::collectFunctions(const Program& program) {
    for (const std::unique_ptr<Statement>& statement : program.statements) {
        const auto* function =
            dynamic_cast<const FunctionDeclaration*>(statement.get());

        if (!function) {
            continue;
        }

        std::vector<const FunctionDeclaration*>& overloads =
            functions[function->name];

        for (const FunctionDeclaration* existing : overloads) {
            if (existing->parameters.size() != function->parameters.size()) {
                continue;
            }

            bool sameSignature = true;

            for (std::size_t i = 0; i < function->parameters.size(); ++i) {
                if (!sameType(
                        existing->parameters[i].type,
                        function->parameters[i].type
                    )) {
                    sameSignature = false;
                    break;
                }
            }

            if (sameSignature) {
                error(
                    "Duplicate function signature: " +
                    signatureName(
                        function->name,
                        [&]() {
                            std::vector<Type> types;
                            types.reserve(function->parameters.size());

                            for (const FunctionParameter& parameter :
                                 function->parameters) {
                                types.push_back(parameter.type);
                            }

                            return types;
                        }()
                    )
                );
            }
        }

        overloads.push_back(function);
    }
}

void TypeChecker::checkTopLevelStatement(
    const Statement& statement
) {
    if (dynamic_cast<const FunctionDeclaration*>(&statement)) {
        return;
    }

    checkStatement(statement);
}

void TypeChecker::checkStatement(const Statement& statement) {
    if (const auto* value = dynamic_cast<const Println*>(&statement)) {
        checkPrintln(*value);
        return;
    }

    if (const auto* value =
            dynamic_cast<const VariableDeclaration*>(&statement)) {
        checkVariableDeclaration(*value);
        return;
    }

    if (const auto* value = dynamic_cast<const Assignment*>(&statement)) {
        checkAssignment(*value);
        return;
    }

    if (const auto* value = dynamic_cast<const IfStatement*>(&statement)) {
        checkIf(*value);
        return;
    }

    if (const auto* value = dynamic_cast<const WhileStatement*>(&statement)) {
        checkWhile(*value);
        return;
    }

    if (const auto* value = dynamic_cast<const ForStatement*>(&statement)) {
        checkFor(*value);
        return;
    }

    if (const auto* value = dynamic_cast<const BreakStatement*>(&statement)) {
        checkBreak(*value);
        return;
    }

    if (const auto* value =
            dynamic_cast<const ContinueStatement*>(&statement)) {
        checkContinue(*value);
        return;
    }

    if (const auto* value = dynamic_cast<const ReturnStatement*>(&statement)) {
        checkReturn(*value);
        return;
    }

    if (const auto* value =
            dynamic_cast<const FunctionDeclaration*>(&statement)) {
        checkFunction(*value);
        return;
    }

    error("Unknown statement node");
}

TypeChecker::ExpressionInfo TypeChecker::checkExpression(
    const Expression& expression
) {
    if (const auto* value =
            dynamic_cast<const IntegerLiteral*>(&expression)) {
        return checkIntegerLiteral(*value);
    }

    if (const auto* value =
            dynamic_cast<const FloatLiteral*>(&expression)) {
        return checkFloatLiteral(*value);
    }

    if (const auto* value =
            dynamic_cast<const StringLiteral*>(&expression)) {
        return checkStringLiteral(*value);
    }

    if (const auto* value =
            dynamic_cast<const CharLiteral*>(&expression)) {
        return checkCharLiteral(*value);
    }

    if (const auto* value =
            dynamic_cast<const BoolLiteral*>(&expression)) {
        return checkBoolLiteral(*value);
    }

    if (const auto* value =
            dynamic_cast<const NullLiteral*>(&expression)) {
        return checkNullLiteral(*value);
    }

    if (const auto* value =
            dynamic_cast<const Identifier*>(&expression)) {
        return checkIdentifier(*value);
    }

    if (const auto* value =
            dynamic_cast<const BinaryExpression*>(&expression)) {
        return checkBinaryExpression(*value);
    }

    if (const auto* value =
            dynamic_cast<const ComparisonExpression*>(&expression)) {
        return checkComparisonExpression(*value);
    }

    if (const auto* value =
            dynamic_cast<const LogicalExpression*>(&expression)) {
        return checkLogicalExpression(*value);
    }

    if (const auto* value =
            dynamic_cast<const UnaryExpression*>(&expression)) {
        return checkUnaryExpression(*value);
    }

    if (const auto* value =
            dynamic_cast<const IsExpression*>(&expression)) {
        return checkIsExpression(*value);
    }

    if (const auto* value =
            dynamic_cast<const RangeExpression*>(&expression)) {
        return checkRangeExpression(*value);
    }

    if (const auto* value =
            dynamic_cast<const CallExpression*>(&expression)) {
        return checkCallExpression(*value);
    }

    error("Unknown expression node");
}

void TypeChecker::checkPrintln(const Println& statement) {
    for (const std::unique_ptr<Expression>& argument : statement.arguments) {
        checkExpression(*argument);
    }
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

    const ExpressionInfo value =
        checkExpression(*statement.initializer);

    Type variableType;

    if (statement.hasExplicitType) {
        variableType = statement.type;

        if (!isAssignable(variableType, value)) {
            error(
                "Cannot initialize variable '" +
                statement.name +
                "' of type " +
                typeName(variableType) +
                " with " +
                (value.isNullLiteral
                    ? std::string("null")
                    : typeName(value.type))
            );
        }
    } else {
        if (value.isNullLiteral) {
            error(
                "Cannot infer a type for variable '" +
                statement.name +
                "' from null"
            );
        }

        variableType = value.type;
    }

    declareVariable(statement.name, variableType);
}

void TypeChecker::checkAssignment(const Assignment& statement) {
    const Type targetType = lookupVariable(statement.name);
    const ExpressionInfo value = checkExpression(*statement.value);

    if (!isAssignable(targetType, value)) {
        error(
            "Cannot assign " +
            (value.isNullLiteral
                ? std::string("null")
                : typeName(value.type)) +
            " to variable '" +
            statement.name +
            "' of type " +
            typeName(targetType)
        );
    }
}

void TypeChecker::checkIf(const IfStatement& statement) {
    const ExpressionInfo condition =
        checkExpression(*statement.condition);

    if (condition.isNullLiteral ||
        condition.type.valueType != ValueType::Bool ||
        condition.type.nullable) {
        error("If condition must have type bool");
    }

    pushScope();

    for (const std::unique_ptr<Statement>& bodyStatement :
         statement.thenBranch) {
        checkStatement(*bodyStatement);
    }

    popScope();

    for (const std::unique_ptr<IfStatement>& elseIf :
         statement.elseIfBranches) {
        checkIf(*elseIf);
    }

    if (!statement.elseBranch.empty()) {
        pushScope();

        for (const std::unique_ptr<Statement>& bodyStatement :
             statement.elseBranch) {
            checkStatement(*bodyStatement);
        }

        popScope();
    }
}

void TypeChecker::checkWhile(const WhileStatement& statement) {
    const ExpressionInfo condition =
        checkExpression(*statement.condition);

    if (condition.isNullLiteral ||
        condition.type.valueType != ValueType::Bool ||
        condition.type.nullable) {
        error("While condition must have type bool");
    }

    pushScope();

    for (const std::unique_ptr<Statement>& bodyStatement : statement.body) {
        checkStatement(*bodyStatement);
    }

    popScope();
}

void TypeChecker::checkFor(const ForStatement& statement) {
    const ExpressionInfo range = checkExpression(*statement.range);

    if (range.isNullLiteral ||
        range.type.valueType != ValueType::Int ||
        range.type.nullable) {
        error("For range must have type int");
    }

    pushScope();
    declareVariable(statement.variable, range.type);

    for (const std::unique_ptr<Statement>& bodyStatement : statement.body) {
        checkStatement(*bodyStatement);
    }

    popScope();
}

void TypeChecker::checkBreak(const BreakStatement&) {
    // Control-flow validation is performed by the parser/generator layer for
    // now. The node itself carries no additional type information.
}

void TypeChecker::checkContinue(const ContinueStatement&) {
    // Control-flow validation is performed by the parser/generator layer for
    // now. The node itself carries no additional type information.
}

void TypeChecker::checkReturn(const ReturnStatement& statement) {
    if (currentFunction == nullptr) {
        error("return is only allowed inside a function");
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
            typeName(currentFunction->returnType)
        );
    }

    const ExpressionInfo value =
        checkExpression(*statement.value);

    if (!isAssignable(currentFunction->returnType, value)) {
        error(
            "Function '" +
            currentFunction->name +
            "' cannot return " +
            (value.isNullLiteral
                ? std::string("null")
                : typeName(value.type)) +
            "; expected " +
            typeName(currentFunction->returnType)
        );
    }
}

void TypeChecker::checkFunction(const FunctionDeclaration& statement) {
    const FunctionDeclaration* previousFunction = currentFunction;
    currentFunction = &statement;

    pushScope();

    for (const FunctionParameter& parameter : statement.parameters) {
        declareVariable(parameter.name, parameter.type);
    }

    for (const std::unique_ptr<Statement>& bodyStatement : statement.body) {
        checkStatement(*bodyStatement);
    }

    popScope();

    currentFunction = previousFunction;
}

TypeChecker::ExpressionInfo TypeChecker::checkIntegerLiteral(
    const IntegerLiteral& expression
) {
    return {
        Type{ValueType::Int, false},
        false,
        expression.value
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkFloatLiteral(
    const FloatLiteral& expression
) {
    (void)expression;

    return {
        Type{ValueType::Float, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkStringLiteral(
    const StringLiteral& expression
) {
    (void)expression;

    return {
        Type{ValueType::String, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkCharLiteral(
    const CharLiteral& expression
) {
    (void)expression;

    return {
        Type{ValueType::Char, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkBoolLiteral(
    const BoolLiteral& expression
) {
    (void)expression;

    return {
        Type{ValueType::Bool, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkNullLiteral(
    const NullLiteral& expression
) {
    (void)expression;

    return {
        Type{ValueType::Int, true},
        true,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkIdentifier(
    const Identifier& expression
) {
    return {
        lookupVariable(expression.name),
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkBinaryExpression(
    const BinaryExpression& expression
) {
    const ExpressionInfo left =
        checkExpression(*expression.left);

    const ExpressionInfo right =
        checkExpression(*expression.right);

    if (left.isNullLiteral || right.isNullLiteral) {
        error("null cannot be used in arithmetic expressions");
    }

    if (!sameType(left.type, right.type) || left.type.nullable) {
        error(
            "Binary operands must have the same non-nullable type; got " +
            typeName(left.type) +
            " and " +
            typeName(right.type)
        );
    }

    if (left.type.valueType != ValueType::Int &&
        left.type.valueType != ValueType::Float &&
        left.type.valueType != ValueType::Byte &&
        !(left.type.valueType == ValueType::String &&
          expression.operatorType == BinaryOperator::Add)) {
        error(
            "Operator is not supported for type " +
            typeName(left.type)
        );
    }

    if (left.type.valueType == ValueType::String &&
        expression.operatorType != BinaryOperator::Add) {
        error("Only + is supported for string");
    }

    if (left.type.valueType == ValueType::Float &&
        expression.operatorType == BinaryOperator::Modulo) {
        error("% is not supported for float");
    }

    return {
        left.type,
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkComparisonExpression(
    const ComparisonExpression& expression
) {
    const ExpressionInfo left =
        checkExpression(*expression.left);

    const ExpressionInfo right =
        checkExpression(*expression.right);

    if (left.isNullLiteral || right.isNullLiteral) {
        if (expression.operatorType != ComparisonOperator::Equal &&
            expression.operatorType != ComparisonOperator::NotEqual) {
            error("null supports only == and != comparisons");
        }

        return {
            Type{ValueType::Bool, false},
            false,
            std::nullopt
        };
    }

    if (!sameType(left.type, right.type)) {
        error(
            "Comparison operands must have the same type; got " +
            typeName(left.type) +
            " and " +
            typeName(right.type)
        );
    }

    if (left.type.nullable) {
        if (expression.operatorType != ComparisonOperator::Equal &&
            expression.operatorType != ComparisonOperator::NotEqual) {
            error("Nullable values support only == and != comparisons");
        }

        return {
            Type{ValueType::Bool, false},
            false,
            std::nullopt
        };
    }

    return {
        Type{ValueType::Bool, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkLogicalExpression(
    const LogicalExpression& expression
) {
    const ExpressionInfo left =
        checkExpression(*expression.left);

    const ExpressionInfo right =
        checkExpression(*expression.right);

    if (left.isNullLiteral || right.isNullLiteral ||
        left.type.valueType != ValueType::Bool ||
        right.type.valueType != ValueType::Bool ||
        left.type.nullable ||
        right.type.nullable) {
        error("Logical operands must have type bool");
    }

    return {
        Type{ValueType::Bool, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkUnaryExpression(
    const UnaryExpression& expression
) {
    const ExpressionInfo operand =
        checkExpression(*expression.operand);

    if (expression.operatorType != UnaryOperator::Not) {
        error("Unknown unary operator");
    }

    if (operand.isNullLiteral ||
        operand.type.valueType != ValueType::Bool ||
        operand.type.nullable) {
        error("! requires a non-nullable bool");
    }

    return {
        Type{ValueType::Bool, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkIsExpression(
    const IsExpression& expression
) {
    checkExpression(*expression.value);

    return {
        Type{ValueType::Bool, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkRangeExpression(
    const RangeExpression& expression
) {
    const ExpressionInfo start =
        checkExpression(*expression.start);

    const ExpressionInfo end =
        checkExpression(*expression.end);

    if (start.isNullLiteral || end.isNullLiteral ||
        start.type.valueType != ValueType::Int ||
        end.type.valueType != ValueType::Int ||
        start.type.nullable ||
        end.type.nullable) {
        error("Range endpoints must have type int");
    }

    return {
        Type{ValueType::Int, false},
        false,
        std::nullopt
    };
}

TypeChecker::ExpressionInfo TypeChecker::checkCallExpression(
    const CallExpression& expression
) {
    const auto* identifier =
        dynamic_cast<const Identifier*>(expression.callee.get());

    if (identifier == nullptr) {
        error("Only named functions can be called");
    }

    std::vector<ExpressionInfo> arguments;
    arguments.reserve(expression.arguments.size());

    for (const std::unique_ptr<Expression>& argument : expression.arguments) {
        arguments.push_back(checkExpression(*argument));
    }

    const FunctionDeclaration& function =
        resolveFunction(identifier->name, arguments);

    if (!function.hasReturnType) {
        error(
            "Function '" +
            function.name +
            "' has no return type and cannot be used as an expression"
        );
    }

    return {
        function.returnType,
        false,
        std::nullopt
    };
}

const FunctionDeclaration& TypeChecker::resolveFunction(
    const std::string& name,
    const std::vector<ExpressionInfo>& arguments
) const {
    const auto it = functions.find(name);

    if (it == functions.end()) {
        error("Unknown function: " + name);
    }

    const FunctionDeclaration* selected = nullptr;

    for (const FunctionDeclaration* function : it->second) {
        if (function->parameters.size() != arguments.size()) {
            continue;
        }

        bool matches = true;

        for (std::size_t i = 0; i < arguments.size(); ++i) {
            if (!isAssignable(
                    function->parameters[i].type,
                    arguments[i]
                )) {
                matches = false;
                break;
            }
        }

        if (!matches) {
            continue;
        }

        if (selected != nullptr) {
            error(
                "Ambiguous call to overloaded function '" +
                name +
                "'"
            );
        }

        selected = function;
    }

    if (selected == nullptr) {
        error(
            "No matching overload for function '" +
            name +
            "'"
        );
    }

    return *selected;
}

void TypeChecker::declareVariable(
    const std::string& name,
    const Type& type
) {
    if (scopes.empty()) {
        error("Internal checker error: no variable scope");
    }

    VariableTable& currentScope = scopes.back();

    if (currentScope.find(name) != currentScope.end()) {
        error("Variable already declared in this scope: " + name);
    }

    currentScope.emplace(name, type);
}

Type TypeChecker::lookupVariable(const std::string& name) const {
    for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
        const auto variable = it->find(name);

        if (variable != it->end()) {
            return variable->second;
        }
    }

    error("Unknown variable: " + name);
}

void TypeChecker::pushScope() {
    scopes.emplace_back();
}

void TypeChecker::popScope() {
    if (scopes.empty()) {
        error("Internal checker error: scope underflow");
    }

    scopes.pop_back();
}

bool TypeChecker::sameType(
    const Type& left,
    const Type& right
) {
    return left.valueType == right.valueType &&
           left.nullable == right.nullable;
}

bool TypeChecker::isAssignable(
    const Type& target,
    const ExpressionInfo& value
) {
    if (value.isNullLiteral) {
        return target.nullable;
    }

    if (sameType(target, value.type)) {
        return true;
    }

    // Integer literals have no byte suffix in Kir. Therefore an integer
    // literal may initialize a byte when it is representable by uint8_t.
    if (target.valueType == ValueType::Byte &&
        !target.nullable &&
        value.type.valueType == ValueType::Int &&
        !value.type.nullable &&
        value.integerLiteral.has_value()) {
        return *value.integerLiteral >= 0 &&
               *value.integerLiteral <= 255;
    }

    return false;
}

bool TypeChecker::isByteLiteralInRange(
    const IntegerLiteral& expression
) {
    return expression.value >= 0 && expression.value <= 255;
}

std::string TypeChecker::typeName(const Type& type) {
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

std::string TypeChecker::signatureName(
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

[[noreturn]] void TypeChecker::error(
    const std::string& message
) {
    throw std::runtime_error("Type error: " + message);
}
