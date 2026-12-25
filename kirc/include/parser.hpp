#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <unordered_set>

#include "token.hpp"
#include "tree.hpp"

class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);

    std::unique_ptr<Program> parse();

private:
    const std::vector<Token>& tokens;
    std::size_t position = 0;

    std::unordered_set<std::string> importAliases;

    const Token& current() const;
    bool isAtEnd() const;
    bool check(TokenKind kind) const;
    bool isSyncModifier() const;
    bool isNameToken() const;
    const Token& expectName();
    const Token& advance();
    const Token& expect(TokenKind kind);

    std::unique_ptr<Statement> parseStatement();

    std::unique_ptr<Statement> parseClass(
        Visibility visibility = Visibility::Private
    );

    std::unique_ptr<Statement> parseCustomPrimitive();

    std::unique_ptr<ConstructorDeclaration> parseConstructor(
        const std::string& className,
        Visibility visibility = Visibility::Private
    );

    std::unique_ptr<Statement> parseEnum(
        Visibility visibility = Visibility::Private
    );

    EnumConstant parseEnumConstant();

    std::unique_ptr<Statement> parsePackage();
    std::unique_ptr<Statement> parseImport();

    std::unique_ptr<Statement> parseExtern(
        Visibility visibility = Visibility::Private
    );

    std::unique_ptr<Expression> parseExpression();
    std::unique_ptr<Expression> parseLogicalOr();
    std::unique_ptr<Expression> parseLogicalAnd();
    std::unique_ptr<Expression> parseBitwiseOr();
    std::unique_ptr<Expression> parseBitwiseXor();
    std::unique_ptr<Expression> parseBitwiseAnd();
    std::unique_ptr<Expression> parseComparison();
    std::unique_ptr<Expression> parseShift();
    std::unique_ptr<Expression> parseAddition();
    std::unique_ptr<Expression> parseMultiplication();
    std::unique_ptr<Expression> parseUnary();
    std::unique_ptr<Expression> parsePrimary();

    std::unique_ptr<Expression> parsePostfix(
        std::unique_ptr<Expression> expression
    );

    std::unique_ptr<Expression> parseClassMethod(
        std::unique_ptr<Expression> expression
    );

    std::unique_ptr<Expression> parseRange();
    std::unique_ptr<Expression> parseNew();
    std::unique_ptr<Expression> parseArrayLiteral();

    std::unique_ptr<Statement> parseVariableDeclaration(
        Visibility visibility = Visibility::Private
    );

    std::unique_ptr<VariableDeclaration> parseClassField(
        Visibility visibility = Visibility::Private
    );

    std::unique_ptr<Statement> parseAssignment();
    std::unique_ptr<Statement> parseIf();
    std::unique_ptr<Statement> parseWhile();
    std::unique_ptr<Statement> parseFor();
    std::unique_ptr<Statement> parseBreak();
    std::unique_ptr<Statement> parseContinue();
    std::unique_ptr<Statement> parseReturn();
    std::unique_ptr<Statement> parseThrow();
    std::unique_ptr<Statement> parseTry();

    std::unique_ptr<Statement> parseFunction(
        Visibility visibility = Visibility::Private,
        bool isExtern = false,
        bool isAsync = false
    );

    std::vector<std::unique_ptr<Statement>> parseBlock();

    Type parseType();
    Type parseReturnType();

    std::vector<GenericParameter> parseGenericParameters();
    std::vector<Type> parseTypeArguments();

    std::string parseQualifiedName();
};