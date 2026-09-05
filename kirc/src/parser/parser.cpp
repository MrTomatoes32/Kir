#include "parser.hpp"

#include <stdexcept>
#include <string>

Parser::Parser(
    const std::vector<Token>& tokens
)
    : tokens(tokens) {
}

const Token& Parser::current() const {
    if (position >= tokens.size()) {
        throw std::runtime_error(
            "Unexpected end of input"
        );
    }

    return tokens[position];
}

bool Parser::isAtEnd() const {
    return position >= tokens.size();
}

bool Parser::check(TokenKind kind) const {
    return !isAtEnd() &&
           current().kind == kind;
}

const Token& Parser::advance() {
    if (isAtEnd()) {
        throw std::runtime_error(
            "Unexpected end of input"
        );
    }

    return tokens[position++];
}

const Token& Parser::expect(TokenKind kind) {
    if (!check(kind)) {
        throw std::runtime_error(
            "Unexpected token"
        );
    }

    return advance();
}

std::unique_ptr<Program> Parser::parse() {
    auto program =
        std::make_unique<Program>();

    while (!isAtEnd()) {
        program->statements.push_back(
            parseStatement()
        );
    }

    return program;
}

std::unique_ptr<Statement>
Parser::parseStatement() {

    if (check(TokenKind::Let)) {
        return parseVariableDeclaration();
    }

    if (check(TokenKind::Fun)) {
        return parseFunction();
    }

    if (check(TokenKind::Return)) {
        return parseReturn();
    }

    if (check(TokenKind::Println)) {
        return parsePrintln();
    }

    if (check(TokenKind::If)) {
        return parseIf();
    }

    if (check(TokenKind::While)) {
        return parseWhile();
    }

    if (check(TokenKind::For)) {
        return parseFor();
    }

    if (check(TokenKind::Break)) {
        return parseBreak();
    }

    if (check(TokenKind::Continue)) {
        return parseContinue();
    }

    if (check(TokenKind::Identifier)) {
        return parseAssignment();
    }

    throw std::runtime_error(
        "Unexpected token in statement"
    );
}

std::unique_ptr<Expression>
Parser::parseExpression() {
    return parseRange();
}

std::unique_ptr<Expression>
Parser::parseLogicalOr() {

    auto expression =
        parseLogicalAnd();

    while (check(TokenKind::OrOr)) {

        advance();

        auto right =
            parseLogicalAnd();

        auto logical =
            std::make_unique<LogicalExpression>();

        logical->operatorType =
            LogicalOperator::Or;

        logical->left =
            std::move(expression);

        logical->right =
            std::move(right);

        expression =
            std::move(logical);
    }

    return expression;
}

std::unique_ptr<Expression>
Parser::parseLogicalAnd() {

    auto expression =
        parseComparison();

    while (check(TokenKind::AndAnd)) {

        advance();

        auto right =
            parseComparison();

        auto logical =
            std::make_unique<LogicalExpression>();

        logical->operatorType =
            LogicalOperator::And;

        logical->left =
            std::move(expression);

        logical->right =
            std::move(right);

        expression =
            std::move(logical);
    }

    return expression;
}

std::unique_ptr<Expression>
Parser::parseComparison() {

    auto expression =
        parseAddition();

    while (
        check(TokenKind::EqEq) ||
        check(TokenKind::NotEq) ||
        check(TokenKind::Less) ||
        check(TokenKind::Greater) ||
        check(TokenKind::LessEq) ||
        check(TokenKind::GreaterEq) ||
        check(TokenKind::Is)
    ) {

        TokenKind operatorKind =
            current().kind;

        advance();

        if (operatorKind == TokenKind::Is) {

            Type type =
                parseType();

            auto is =
                std::make_unique<IsExpression>();

            is->value =
                std::move(expression);

            is->type =
                type.valueType;

            expression =
                std::move(is);

            continue;
        }

        auto right =
            parseAddition();

        auto comparison =
            std::make_unique<ComparisonExpression>();

        switch (operatorKind) {

            case TokenKind::EqEq:
                comparison->operatorType =
                    ComparisonOperator::Equal;
                break;

            case TokenKind::NotEq:
                comparison->operatorType =
                    ComparisonOperator::NotEqual;
                break;

            case TokenKind::Less:
                comparison->operatorType =
                    ComparisonOperator::Less;
                break;

            case TokenKind::Greater:
                comparison->operatorType =
                    ComparisonOperator::Greater;
                break;

            case TokenKind::LessEq:
                comparison->operatorType =
                    ComparisonOperator::LessEqual;
                break;

            case TokenKind::GreaterEq:
                comparison->operatorType =
                    ComparisonOperator::GreaterEqual;
                break;

            default:
                throw std::runtime_error(
                    "Invalid comparison operator"
                );
        }

        comparison->left =
            std::move(expression);

        comparison->right =
            std::move(right);

        expression =
            std::move(comparison);
    }

    return expression;
}

std::unique_ptr<Expression>
Parser::parseAddition() {

    auto expression =
        parseMultiplication();

    while (
        check(TokenKind::Plus) ||
        check(TokenKind::Minus)
    ) {

        TokenKind operatorKind =
            current().kind;

        advance();

        auto right =
            parseMultiplication();

        auto binary =
            std::make_unique<BinaryExpression>();

        if (operatorKind == TokenKind::Plus) {
            binary->operatorType =
                BinaryOperator::Add;
        } else {
            binary->operatorType =
                BinaryOperator::Subtract;
        }

        binary->left =
            std::move(expression);

        binary->right =
            std::move(right);

        expression =
            std::move(binary);
    }

    return expression;
}

std::unique_ptr<Expression>
Parser::parseMultiplication() {

    auto expression =
        parseUnary();

    while (
        check(TokenKind::Star) ||
        check(TokenKind::Slash) ||
        check(TokenKind::Percent)
    ) {

        TokenKind operatorKind =
            current().kind;

        advance();

        auto right =
            parseUnary();

        auto binary =
            std::make_unique<BinaryExpression>();

        switch (operatorKind) {

            case TokenKind::Star:
                binary->operatorType =
                    BinaryOperator::Multiply;
                break;

            case TokenKind::Slash:
                binary->operatorType =
                    BinaryOperator::Divide;
                break;

            case TokenKind::Percent:
                binary->operatorType =
                    BinaryOperator::Modulo;
                break;

            default:
                throw std::runtime_error(
                    "Invalid multiplication operator"
                );
        }

        binary->left =
            std::move(expression);

        binary->right =
            std::move(right);

        expression =
            std::move(binary);
    }

    return expression;
}

std::unique_ptr<Expression>
Parser::parseUnary() {

    if (check(TokenKind::Not)) {

        advance();

        auto unary =
            std::make_unique<UnaryExpression>();

        unary->operatorType =
            UnaryOperator::Not;

        unary->operand =
            parseUnary();

        return unary;
    }

    return parsePrimary();
}

std::unique_ptr<Expression>
Parser::parsePrimary() {

    std::unique_ptr<Expression>
        expression;

    if (check(TokenKind::IntegerLiteral)) {

        auto integer =
            std::make_unique<IntegerLiteral>();

        integer->value =
            std::stoll(
                advance().text
            );

        expression =
            std::move(integer);

    } else if (
        check(TokenKind::FloatLiteral)
    ) {

        auto floating =
            std::make_unique<FloatLiteral>();

        std::string value =
            advance().text;

        if (!value.empty() &&
            value.back() == 'f') {

            value.pop_back();
        }

        floating->value =
            std::stod(value);

        expression =
            std::move(floating);

    } else if (
        check(TokenKind::StringLiteral)
    ) {

        auto string =
            std::make_unique<StringLiteral>();

        std::string value =
            advance().text;

        if (value.size() < 2 ||
            value.front() != '"' ||
            value.back() != '"') {

            throw std::runtime_error(
                "Invalid string literal"
            );
        }

        string->value =
            value.substr(
                1,
                value.size() - 2
            );

        expression =
            std::move(string);

    } else if (
        check(TokenKind::CharLiteral)
    ) {

        auto character =
            std::make_unique<CharLiteral>();

        std::string value =
            advance().text;

        if (value.size() < 3 ||
            value.front() != '\'' ||
            value.back() != '\'') {

            throw std::runtime_error(
                "Invalid char literal"
            );
        }

        value =
            value.substr(
                1,
                value.size() - 2
            );

        if (value.empty()) {
            throw std::runtime_error(
                "Char literal cannot be empty"
            );
        }

        if (value[0] == '\\') {

            if (value.size() != 2) {
                throw std::runtime_error(
                    "Invalid char escape"
                );
            }

            switch (value[1]) {

                case 'n':
                    character->value =
                        U'\n';
                    break;

                case 'r':
                    character->value =
                        U'\r';
                    break;

                case 't':
                    character->value =
                        U'\t';
                    break;

                case '0':
                    character->value =
                        U'\0';
                    break;

                case '\\':
                    character->value =
                        U'\\';
                    break;

                case '\'':
                    character->value =
                        U'\'';
                    break;

                default:
                    throw std::runtime_error(
                        "Unknown char escape"
                    );
            }

        } else {

            const unsigned char first =
                static_cast<unsigned char>(
                    value[0]
                );

            char32_t codePoint = 0;
            std::size_t length = 0;

            if (first <= 0x7F) {

                codePoint =
                    static_cast<char32_t>(
                        first
                    );

                length = 1;

            } else if (
                first >= 0xC2 &&
                first <= 0xDF
            ) {

                codePoint =
                    static_cast<char32_t>(
                        first & 0x1F
                    );

                length = 2;

            } else if (
                first >= 0xE0 &&
                first <= 0xEF
            ) {

                codePoint =
                    static_cast<char32_t>(
                        first & 0x0F
                    );

                length = 3;

            } else if (
                first >= 0xF0 &&
                first <= 0xF4
            ) {

                codePoint =
                    static_cast<char32_t>(
                        first & 0x07
                    );

                length = 4;

            } else {

                throw std::runtime_error(
                    "Invalid UTF-8 char literal"
                );
            }

            if (value.size() != length) {
                throw std::runtime_error(
                    "Char literal must contain exactly one Unicode character"
                );
            }

            for (std::size_t i = 1;
                 i < length;
                 ++i) {

                const unsigned char byte =
                    static_cast<unsigned char>(
                        value[i]
                    );

                if ((byte & 0xC0) != 0x80) {
                    throw std::runtime_error(
                        "Invalid UTF-8 char literal"
                    );
                }

                codePoint =
                    static_cast<char32_t>(
                        (codePoint << 6) |
                        (byte & 0x3F)
                    );
            }

            if (
                (length == 2 &&
                 codePoint < 0x80) ||
                (length == 3 &&
                 codePoint < 0x800) ||
                (length == 4 &&
                 codePoint < 0x10000)
            ) {
                throw std::runtime_error(
                    "Overlong UTF-8 encoding"
                );
            }

            if (
                codePoint >= 0xD800 &&
                codePoint <= 0xDFFF
            ) {
                throw std::runtime_error(
                    "UTF-8 char literal is a surrogate"
                );
            }

            if (codePoint > 0x10FFFF) {
                throw std::runtime_error(
                    "UTF-8 code point out of range"
                );
            }

            character->value =
                codePoint;
        }

        expression =
            std::move(character);

    } else if (
        check(TokenKind::True)
    ) {

        auto boolean =
            std::make_unique<BoolLiteral>();

        boolean->value = true;

        advance();

        expression =
            std::move(boolean);

    } else if (
        check(TokenKind::False)
    ) {

        auto boolean =
            std::make_unique<BoolLiteral>();

        boolean->value = false;

        advance();

        expression =
            std::move(boolean);

    } else if (
        check(TokenKind::Null)
    ) {

        auto null =
            std::make_unique<NullLiteral>();

        advance();

        expression =
            std::move(null);

    } else if (
        check(TokenKind::Identifier)
    ) {

        auto identifier =
            std::make_unique<Identifier>();

        identifier->name =
            advance().text;

        expression =
            std::move(identifier);

    } else if (
        check(TokenKind::LParen)
    ) {

        advance();

        expression =
            parseExpression();

        expect(TokenKind::RParen);

    } else {

        throw std::runtime_error(
            "Expected expression"
        );
    }

    return parsePostfix(
        std::move(expression)
    );
}

std::unique_ptr<Expression>
Parser::parsePostfix(
    std::unique_ptr<Expression> expression
) {

    while (check(TokenKind::LParen)) {

        advance();

        auto call =
            std::make_unique<CallExpression>();

        call->callee =
            std::move(expression);

        if (!check(TokenKind::RParen)) {

            while (true) {

                call->arguments.push_back(
                    parseExpression()
                );

                if (!check(TokenKind::Comma)) {
                    break;
                }

                advance();
            }
        }

        expect(TokenKind::RParen);

        expression =
            std::move(call);
    }

    return expression;
}

std::unique_ptr<Expression>
Parser::parseRange() {

    auto expression =
        parseLogicalOr();

    if (check(TokenKind::Range)) {

        advance();

        auto range =
            std::make_unique<RangeExpression>();

        range->start =
            std::move(expression);

        range->end =
            parseLogicalOr();

        expression =
            std::move(range);
    }

    return expression;
}

std::unique_ptr<Statement>
Parser::parsePrintln() {

    expect(TokenKind::Println);
    expect(TokenKind::LParen);

    auto statement =
        std::make_unique<Println>();

    if (!check(TokenKind::RParen)) {

        while (true) {

            statement->arguments.push_back(
                parseExpression()
            );

            if (!check(TokenKind::Comma)) {
                break;
            }

            advance();
        }
    }

    expect(TokenKind::RParen);

    return statement;
}

std::unique_ptr<Statement>
Parser::parseVariableDeclaration() {

    expect(TokenKind::Let);

    const Token& name =
        expect(TokenKind::Identifier);

    auto statement =
        std::make_unique<VariableDeclaration>();

    statement->name =
        name.text;

    if (check(TokenKind::Colon)) {

        advance();

        statement->hasExplicitType = true;

        statement->type =
            parseType();
    }

    expect(TokenKind::Eq);

    statement->initializer =
        parseExpression();

    return statement;
}

std::unique_ptr<Statement>
Parser::parseAssignment() {

    const Token& name =
        expect(TokenKind::Identifier);

    auto statement =
        std::make_unique<Assignment>();

    statement->name =
        name.text;

    if (check(TokenKind::Eq)) {

        advance();

    } else if (check(TokenKind::PlusEq)) {

        advance();

        auto left =
            std::make_unique<Identifier>();

        left->name =
            statement->name;

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::Add;

        binary->left =
            std::move(left);

        binary->right =
            parseExpression();

        statement->value =
            std::move(binary);

        return statement;

    } else if (check(TokenKind::MinusEq)) {

        advance();

        auto left =
            std::make_unique<Identifier>();

        left->name =
            statement->name;

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::Subtract;

        binary->left =
            std::move(left);

        binary->right =
            parseExpression();

        statement->value =
            std::move(binary);

        return statement;

    } else if (check(TokenKind::StarEq)) {

        advance();

        auto left =
            std::make_unique<Identifier>();

        left->name =
            statement->name;

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::Multiply;

        binary->left =
            std::move(left);

        binary->right =
            parseExpression();

        statement->value =
            std::move(binary);

        return statement;

    } else if (check(TokenKind::SlashEq)) {

        advance();

        auto left =
            std::make_unique<Identifier>();

        left->name =
            statement->name;

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::Divide;

        binary->left =
            std::move(left);

        binary->right =
            parseExpression();

        statement->value =
            std::move(binary);

        return statement;

    } else if (check(TokenKind::PercentEq)) {

        advance();

        auto left =
            std::make_unique<Identifier>();

        left->name =
            statement->name;

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::Modulo;

        binary->left =
            std::move(left);

        binary->right =
            parseExpression();

        statement->value =
            std::move(binary);

        return statement;

    } else {

        throw std::runtime_error(
            "Expected assignment operator"
        );
    }

    statement->value =
        parseExpression();

    return statement;
}

std::unique_ptr<Statement>
Parser::parseIf() {

    expect(TokenKind::If);

    auto statement =
        std::make_unique<IfStatement>();

    statement->condition =
        parseExpression();

    statement->thenBranch =
        parseBlock();

    while (check(TokenKind::Else)) {

        advance();

        if (check(TokenKind::If)) {

            advance();

            auto elseIf =
                std::make_unique<IfStatement>();

            elseIf->condition =
                parseExpression();

            elseIf->thenBranch =
                parseBlock();

            statement->elseIfBranches.push_back(
                std::move(elseIf)
            );

        } else {

            statement->elseBranch =
                parseBlock();

            break;
        }
    }

    return statement;
}

std::unique_ptr<Statement>
Parser::parseWhile() {

    expect(TokenKind::While);

    auto statement =
        std::make_unique<WhileStatement>();

    statement->condition =
        parseExpression();

    statement->body =
        parseBlock();

    return statement;
}

std::unique_ptr<Statement>
Parser::parseFor() {

    expect(TokenKind::For);

    const Token& variable =
        expect(TokenKind::Identifier);

    expect(TokenKind::In);

    auto statement =
        std::make_unique<ForStatement>();

    statement->variable =
        variable.text;

    statement->range =
        parseRange();

    statement->body =
        parseBlock();

    return statement;
}

std::unique_ptr<Statement>
Parser::parseBreak() {

    expect(TokenKind::Break);

    return std::make_unique<BreakStatement>();
}

std::unique_ptr<Statement>
Parser::parseContinue() {

    expect(TokenKind::Continue);

    return std::make_unique<ContinueStatement>();
}

std::unique_ptr<Statement>
Parser::parseReturn() {

    expect(TokenKind::Return);

    auto statement =
        std::make_unique<ReturnStatement>();

    if (
        !check(TokenKind::RBrace) &&
        !isAtEnd()
    ) {
        statement->value =
            parseExpression();
    }

    return statement;
}

std::unique_ptr<Statement>
Parser::parseFunction() {

    expect(TokenKind::Fun);

    const Token& name =
        expect(TokenKind::Identifier);

    auto function =
        std::make_unique<FunctionDeclaration>();

    function->name =
        name.text;

    expect(TokenKind::LParen);

    if (!check(TokenKind::RParen)) {

        while (true) {

            const Token& parameterName =
                expect(TokenKind::Identifier);

            expect(TokenKind::Colon);

            FunctionParameter parameter;

            parameter.name =
                parameterName.text;

            parameter.type =
                parseType();

            function->parameters.push_back(
                parameter
            );

            if (!check(TokenKind::Comma)) {
                break;
            }

            advance();
        }
    }

    expect(TokenKind::RParen);

    if (check(TokenKind::Colon)) {

        advance();

        function->hasReturnType = true;

        function->returnType =
            parseReturnType();
    }

    function->body =
        parseBlock();

    return function;
}

std::vector<std::unique_ptr<Statement>>
Parser::parseBlock() {

    expect(TokenKind::LBrace);

    std::vector<std::unique_ptr<Statement>>
        statements;

    while (
        !check(TokenKind::RBrace) &&
        !isAtEnd()
    ) {

        statements.push_back(
            parseStatement()
        );
    }

    expect(TokenKind::RBrace);

    return statements;
}

Type Parser::parseType() {

    Type type;

    if (check(TokenKind::Int)) {

        type.valueType =
            ValueType::Int;

    } else if (check(TokenKind::Float)) {

        type.valueType =
            ValueType::Float;

    } else if (check(TokenKind::Byte)) {

        type.valueType =
            ValueType::Byte;

    } else if (check(TokenKind::String)) {

        type.valueType =
            ValueType::String;

    } else if (check(TokenKind::Bool)) {

        type.valueType =
            ValueType::Bool;

    } else if (check(TokenKind::Char)) {

        type.valueType =
            ValueType::Char;

    } else {

        throw std::runtime_error(
            "Expected type"
        );
    }

    advance();

    if (check(TokenKind::Question)) {

        advance();

        type.nullable = true;
    }

    return type;
}

Type Parser::parseReturnType() {
    return parseType();
}