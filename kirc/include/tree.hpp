#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

enum class ValueType {
    Byte,
    UByte,
    Short,
    UShort,
    Int,
    UInt,
    Long,
    ULong,
    Size,
    USize,
    Float,
    String,
    Bool,
    Char,
    Object
};

struct Type {
    ValueType valueType = ValueType::Int;
    bool nullable = false;
    bool isArray = false;

    std::string className;

    bool isGenericParameter = false;
    std::string genericParameterName;

    std::shared_ptr<Type> elementType;
    std::vector<Type> genericArguments;

    bool isFunction = false;
    bool isAsyncFunction = false;

    bool isTask = false;
    bool isVoid = false;
    std::shared_ptr<Type> taskResultType;

    std::vector<Type> parameterTypes;

    std::shared_ptr<Type> returnType;
};

enum class Visibility {
    Private,
    Public
};

struct GenericParameter {
    std::string name;
};

enum class BinaryOperator {
    Add,
    Subtract,
    Multiply,
    Divide,
    Modulo,
    BitAnd,
    BitOr,
    BitXor,
    ShiftLeft,
    ShiftRight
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
    Not,
    Tilde,
    Plus,
    Minus,
    Increment,
    Decrement
};

struct TreeNode {
    virtual ~TreeNode() = default;
};

struct Expression : TreeNode {};
struct Statement : TreeNode {};

struct ImportDeclaration : Statement {
    std::string path;
    std::string alias;
    bool hasAlias = false;
};

struct ExpressionStatement : Statement {
    std::unique_ptr<Expression> expression;
};

struct IntegerLiteral : Expression {
    long long value;

    bool hasTypeSuffix = false;
    ValueType suffixType = ValueType::Int;
};

struct FloatLiteral : Expression {
    double value;
};

struct StringLiteral : Expression {
    std::string value;
};

struct InterpolatedStringPart {
    std::string text;
    std::unique_ptr<Expression> expression;
};

struct InterpolatedString : Expression {
    std::vector<InterpolatedStringPart> parts;
};

struct CharLiteral : Expression {
    char32_t value;
};

struct BoolLiteral : Expression {
    bool value;
};

struct NullLiteral : Expression {};

struct Identifier : Expression {
    std::string name;
};

struct MemberAccessExpression : Expression {
    std::unique_ptr<Expression> object;
    std::string member;
};

struct IndexExpression : Expression {
    std::unique_ptr<Expression> object;
    std::unique_ptr<Expression> index;
};

struct ThisExpression : Expression {};

struct ClassMethodExpression : Expression {
    std::string className;
    std::string method;
};

struct NewExpression : Expression {
    std::string className;
    std::vector<Type> typeArguments;
    std::vector<std::unique_ptr<Expression>> arguments;
};

struct NewArrayExpression : Expression {
    Type elementType;
    std::vector<std::unique_ptr<Expression>> dimensions;
};

struct ArrayLiteralExpression : Expression {
    std::vector<std::unique_ptr<Expression>> elements;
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
    bool postfix = false;
};

struct IsExpression : Expression {
    std::unique_ptr<Expression> value;
    Type type;
};

struct RangeExpression : Expression {
    std::unique_ptr<Expression> start;
    std::unique_ptr<Expression> end;
};

struct CallExpression : Expression {
    std::unique_ptr<Expression> callee;
    std::vector<Type> typeArguments;
    std::vector<std::unique_ptr<Expression>> arguments;
};

struct AwaitExpression : Expression {
    std::unique_ptr<Expression> operand;
};

struct VariableDeclaration : Statement {
    Visibility visibility = Visibility::Private;
    std::string name;

    bool hasExplicitType = false;
    bool isMutable = true;

    Type type;
    std::unique_ptr<Expression> initializer;
};

struct Assignment : Statement {
    std::unique_ptr<Expression> target;
    std::unique_ptr<Expression> value;
    bool compound = false;
    BinaryOperator operatorType = BinaryOperator::Add;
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

struct BreakStatement : Statement {};

struct ContinueStatement : Statement {};

struct ReturnStatement : Statement {
    std::unique_ptr<Expression> value;
};

struct ThrowStatement : Statement {
    std::unique_ptr<Expression> value;
};

struct CatchClause {
    std::string variableName;

    bool hasType = false;
    Type type;

    std::vector<std::unique_ptr<Statement>> body;
};

struct TryStatement : Statement {
    std::vector<std::unique_ptr<Statement>> tryBody;

    std::vector<CatchClause> catches;

    bool hasFinally = false;
    std::vector<std::unique_ptr<Statement>> finallyBody;
};

struct FunctionParameter {
    std::string name;
    Type type;
};

struct FunctionDeclaration : Statement {
    Visibility visibility = Visibility::Private;
    std::string name;
    
    std::string ownerClass;
    bool isConstructor = false;

    bool isExtern = false;
    bool isAsync = false;
    std::string externLibraryPath;
    bool isVariadic = false;

    std::vector<GenericParameter> genericParameters;

    std::vector<FunctionParameter> parameters;
    bool hasReturnType = false;
    Type returnType;
    std::vector<std::unique_ptr<Statement>> body;
};

struct ExternLibraryDeclaration : Statement {
    std::string path;
    std::vector<std::unique_ptr<FunctionDeclaration>> functions;
};

struct ConstructorDeclaration : Statement {
    Visibility visibility = Visibility::Private;

    std::string name;
    std::vector<FunctionParameter> parameters;
    std::vector<std::unique_ptr<Statement>> body;
};

struct ClassDeclaration : Statement {
    Visibility visibility = Visibility::Private;
    std::string name;

    std::vector<GenericParameter> genericParameters;

    bool hasBaseClass = false;
    std::string baseClassName;

    std::vector<std::unique_ptr<VariableDeclaration>> fields;
    std::vector<std::unique_ptr<ConstructorDeclaration>> constructors;
    std::vector<std::unique_ptr<FunctionDeclaration>> methods;
};

struct CustomPrimitiveDeclaration : Statement {
    std::string name;

    bool hasBaseType = false;
    Type baseType;

    std::vector<std::unique_ptr<Statement>> members;
};

struct EnumConstant {
    std::string name;

    std::vector<std::unique_ptr<Expression>> arguments;

    bool hasNumericValue = false;
    bool hasExplicitNumericType = false;

    Type numericType;

    std::unique_ptr<Expression> numericValue;
};

struct EnumDeclaration : Statement {
    Visibility visibility = Visibility::Private;
    std::string name;
    std::vector<EnumConstant> constants;
    std::vector<std::unique_ptr<VariableDeclaration>> fields;
    std::unique_ptr<FunctionDeclaration> constructor;
    std::vector<std::unique_ptr<FunctionDeclaration>> methods;
};

struct Program : TreeNode {
    std::string packageName;
    std::vector<std::unique_ptr<ImportDeclaration>> imports;
    std::vector<std::unique_ptr<Statement>> statements;

    std::string sourceText;
    std::string binaryModuleName;
};