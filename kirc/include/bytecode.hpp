#pragma once

#include "opcodes.hpp"
#include "tree.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

struct NullValue {
    friend bool operator==(
        const NullValue&,
        const NullValue&
    ) {
        return true;
    }

    friend bool operator!=(
        const NullValue&,
        const NullValue&
    ) {
        return false;
    }
};

using Constant = std::variant<
    std::int64_t,
    double,
    std::string,
    bool,
    char32_t,
    NullValue,
    std::uint8_t
>;

struct ConstantPool {
    std::vector<Constant> constants;

    std::uint16_t add(Constant constant) {
        if (constants.size() >= 65535) {
            throw std::runtime_error(
                "Constant pool limit exceeded"
            );
        }

        constants.push_back(
            std::move(constant)
        );

        return static_cast<std::uint16_t>(
            constants.size() - 1
        );
    }
};

struct Instruction {
    OpCode opcode;

    std::uint8_t dst = 0;
    std::uint8_t src1 = 0;
    std::uint8_t src2 = 0;

    std::uint16_t operand = 0;
};

struct FunctionInfo {
    std::string name;

    std::uint16_t address = 0;

    std::uint8_t parameterCount = 0;
    std::uint8_t registerCount = 0;
};

struct Bytecode {
    ConstantPool constantPool;

    std::vector<Instruction> instructions;

    std::vector<FunctionInfo> functions;
};

class BytecodeGenerator {
public:
    BytecodeGenerator() = default;

    Bytecode generate(const Program& program);

private:
    struct LoopContext {
        std::vector<std::size_t> breakJumps;
        std::vector<std::size_t> continueJumps;
    };

    struct ExpressionInfo {
        Type type;
        bool isNullLiteral = false;
        std::optional<std::int64_t> integerLiteral;
    };

    Bytecode bytecode;

    std::uint8_t nextRegister = 0;

    std::unordered_map<std::string, std::uint8_t> variables;
    std::unordered_map<std::string, Type> variableTypes;

    std::unordered_map<std::string, std::uint16_t> functions;
    std::unordered_map<
        std::string,
        const FunctionDeclaration*
    > functionDeclarations;

    std::vector<LoopContext> loopStack;

    bool insideFunction = false;

    std::uint16_t currentFunctionIndex = 0;
    const FunctionDeclaration* currentFunction = nullptr;

    std::uint8_t allocateRegister();

    void generateStatement(
        const Statement& statement
    );

    std::uint8_t generateExpression(
        const Expression& expression,
        const Type* expectedType = nullptr
    );

    std::uint8_t generateIntegerLiteral(
        const IntegerLiteral& expression,
        const Type* expectedType
    );

    std::uint8_t generateFloatLiteral(
        const FloatLiteral& expression
    );

    std::uint8_t generateStringLiteral(
        const StringLiteral& expression
    );

    std::uint8_t generateCharLiteral(
        const CharLiteral& expression
    );

    std::uint8_t generateBoolLiteral(
        const BoolLiteral& expression
    );

    std::uint8_t generateNullLiteral(
        const NullLiteral& expression
    );

    std::uint8_t generateIdentifier(
        const Identifier& expression
    );

    std::uint8_t generateBinaryExpression(
        const BinaryExpression& expression
    );

    std::uint8_t generateComparisonExpression(
        const ComparisonExpression& expression
    );

    std::uint8_t generateLogicalExpression(
        const LogicalExpression& expression
    );

    std::uint8_t generateUnaryExpression(
        const UnaryExpression& expression
    );

    std::uint8_t generateIsExpression(
        const IsExpression& expression
    );

    std::uint8_t generateRangeExpression(
        const RangeExpression& expression
    );

    std::uint8_t generateCallExpression(
        const CallExpression& expression
    );

    void generateVariableDeclaration(
        const VariableDeclaration& statement
    );

    void generateAssignment(
        const Assignment& statement
    );

    void generateIf(
        const IfStatement& statement
    );

    void generateWhile(
        const WhileStatement& statement
    );

    void generateFor(
        const ForStatement& statement
    );

    void generateReturn(
        const ReturnStatement& statement
    );

    void generateFunction(
        const FunctionDeclaration& statement,
        std::uint16_t functionIndex
    );

    void generateBreak();

    void generateContinue();

    ExpressionInfo expressionInfo(
        const Expression& expression
    ) const;

    const FunctionDeclaration& resolveFunction(
        const std::string& name,
        const std::vector<ExpressionInfo>& arguments
    ) const;

    void registerFunction(
        const FunctionDeclaration& function,
        std::uint16_t index
    );

    static bool sameType(
        const Type& left,
        const Type& right
    );

    static bool isAssignable(
        const Type& target,
        const ExpressionInfo& value
    );

    static std::string typeName(
        const Type& type
    );

    static std::string signatureName(
        const std::string& name,
        const std::vector<Type>& parameters
    );
};
