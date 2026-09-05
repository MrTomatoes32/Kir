#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

enum class ValueType {
    Int,
    Float,
    Byte,
    String,
    Bool,
    Char
};

struct Type {
    ValueType valueType = ValueType::Int;
    bool nullable = false;
};

enum class BinaryOperator {
    Add,
    Subtract,
    Multiply,
    Divide,
    Modulo
};

enum class ComparisonOperator {
    Equal,
    NotEqual,
    Less,
    Greater,
    LessEqual,
    GreaterEqual
};

enum class LogicalOperator {
    And,
    Or
};

enum class UnaryOperator {
    Not
};

struct TreeNode {
    virtual ~TreeNode() = default;
};

struct Expression : TreeNode {
};

struct Statement : TreeNode {
};

struct IntegerLiteral : Expression {
    long long value;
};

struct FloatLiteral : Expression {
    double value;
};

struct StringLiteral : Expression {
    std::string value;
};

struct CharLiteral : Expression {
    char32_t value;
};

struct BoolLiteral : Expression {
    bool value;
};

struct NullLiteral : Expression {
};

struct Identifier : Expression {
    std::string name;
};

struct BinaryExpression : Expression {
    BinaryOperator operatorType;

    std::unique_ptr<Expression> left;
    std::unique_ptr<Expression> right;
};

struct ComparisonExpression : Expression {
    ComparisonOperator operatorType;

    std::unique_ptr<Expression> left;
    std::unique_ptr<Expression> right;
};

struct LogicalExpression : Expression {
    LogicalOperator operatorType;

    std::unique_ptr<Expression> left;
    std::unique_ptr<Expression> right;
};

struct UnaryExpression : Expression {
    UnaryOperator operatorType;

    std::unique_ptr<Expression> operand;
};

struct IsExpression : Expression {
    std::unique_ptr<Expression> value;

    ValueType type = ValueType::Int;
};

struct RangeExpression : Expression {
    std::unique_ptr<Expression> start;
    std::unique_ptr<Expression> end;
};

struct CallExpression : Expression {
    std::unique_ptr<Expression> callee;

    std::vector<std::unique_ptr<Expression>> arguments;
};

struct Println : Statement {
    std::vector<std::unique_ptr<Expression>> arguments;
};

struct VariableDeclaration : Statement {
    std::string name;

    bool hasExplicitType = false;
    Type type;

    std::unique_ptr<Expression> initializer;
};

struct Assignment : Statement {
    std::string name;

    std::unique_ptr<Expression> value;
};

struct IfStatement : Statement {
    std::unique_ptr<Expression> condition;

    std::vector<std::unique_ptr<Statement>> thenBranch;

    std::vector<std::unique_ptr<IfStatement>> elseIfBranches;

    std::vector<std::unique_ptr<Statement>> elseBranch;
};

struct WhileStatement : Statement {
    std::unique_ptr<Expression> condition;

    std::vector<std::unique_ptr<Statement>> body;
};

struct ForStatement : Statement {
    std::string variable;

    std::unique_ptr<Expression> range;

    std::vector<std::unique_ptr<Statement>> body;
};

struct BreakStatement : Statement {
};

struct ContinueStatement : Statement {
};

struct ReturnStatement : Statement {
    std::unique_ptr<Expression> value;
};

struct FunctionParameter {
    std::string name;
    Type type;
};

struct FunctionDeclaration : Statement {
    std::string name;

    std::vector<FunctionParameter> parameters;

    bool hasReturnType = false;
    Type returnType;

    std::vector<std::unique_ptr<Statement>> body;
};

struct Program : TreeNode {
    std::vector<std::unique_ptr<Statement>> statements;
};