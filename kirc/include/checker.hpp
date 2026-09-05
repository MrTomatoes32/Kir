#pragma once

#include "tree.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class TypeChecker {
public:
    TypeChecker() = default;

    void check(const Program& program);

private:
    struct ExpressionInfo {
        Type type;
        bool isNullLiteral = false;
        std::optional<std::int64_t> integerLiteral;
    };

    using VariableTable = std::unordered_map<std::string, Type>;

    std::unordered_map<
        std::string,
        std::vector<const FunctionDeclaration*>
    > functions;

    std::vector<VariableTable> scopes;

    const FunctionDeclaration* currentFunction = nullptr;

    void collectFunctions(const Program& program);
    void checkTopLevelStatement(const Statement& statement);
    void checkStatement(const Statement& statement);
    ExpressionInfo checkExpression(const Expression& expression);

    void checkPrintln(const Println& statement);
    void checkVariableDeclaration(const VariableDeclaration& statement);
    void checkAssignment(const Assignment& statement);
    void checkIf(const IfStatement& statement);
    void checkWhile(const WhileStatement& statement);
    void checkFor(const ForStatement& statement);
    void checkBreak(const BreakStatement& statement);
    void checkContinue(const ContinueStatement& statement);
    void checkReturn(const ReturnStatement& statement);
    void checkFunction(const FunctionDeclaration& statement);

    ExpressionInfo checkIntegerLiteral(const IntegerLiteral& expression);
    ExpressionInfo checkFloatLiteral(const FloatLiteral& expression);
    ExpressionInfo checkStringLiteral(const StringLiteral& expression);
    ExpressionInfo checkCharLiteral(const CharLiteral& expression);
    ExpressionInfo checkBoolLiteral(const BoolLiteral& expression);
    ExpressionInfo checkNullLiteral(const NullLiteral& expression);
    ExpressionInfo checkIdentifier(const Identifier& expression);
    ExpressionInfo checkBinaryExpression(const BinaryExpression& expression);
    ExpressionInfo checkComparisonExpression(const ComparisonExpression& expression);
    ExpressionInfo checkLogicalExpression(const LogicalExpression& expression);
    ExpressionInfo checkUnaryExpression(const UnaryExpression& expression);
    ExpressionInfo checkIsExpression(const IsExpression& expression);
    ExpressionInfo checkRangeExpression(const RangeExpression& expression);
    ExpressionInfo checkCallExpression(const CallExpression& expression);

    const FunctionDeclaration& resolveFunction(
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    void declareVariable(const std::string& name, const Type& type);
    Type lookupVariable(const std::string& name) const;

    void pushScope();
    void popScope();

    static bool sameType(const Type& left, const Type& right);
    static bool isAssignable(
        const Type& target,
        const ExpressionInfo& value
    );
    static bool isByteLiteralInRange(const IntegerLiteral& expression);

    static std::string typeName(const Type& type);
    static std::string signatureName(
        const std::string& name,
        const std::vector<Type>& parameters
    );

    [[noreturn]] static void error(const std::string& message);
};
