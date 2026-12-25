#include "parser.hpp"
#include "error.hpp"
#include "lexer.hpp"
#include "path.hpp"

#include <algorithm>
#include <string>

Parser::Parser(
    const std::vector<Token>& tokens
)
    : tokens(tokens) {
}

const Token& Parser::current() const {
    if (position >= tokens.size()) {
        const int line =
            tokens.empty()
                ? 1
                : tokens.back().line;

        const int column =
            tokens.empty()
                ? 1
                : tokens.back().column;

        throw CompilerError(
            DiagnosticKind::UnexpectedEof,
            line,
            column,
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

bool Parser::isSyncModifier() const {
    return !isAtEnd() &&
           current().kind == TokenKind::Identifier &&
           current().text == "sync" &&
           position + 1 < tokens.size() &&
           tokens[position + 1].kind == TokenKind::Fun;
}

bool Parser::isNameToken() const {
    return check(TokenKind::Identifier) ||
           check(TokenKind::Size) ||
           check(TokenKind::USize) ||
           check(TokenKind::Byte) ||
           check(TokenKind::UByte) ||
           check(TokenKind::Short) ||
           check(TokenKind::UShort) ||
           check(TokenKind::Int) ||
           check(TokenKind::UInt) ||
           check(TokenKind::Long) ||
           check(TokenKind::ULong) ||
           check(TokenKind::Float) ||
           check(TokenKind::String) ||
           check(TokenKind::Bool) ||
           check(TokenKind::Char) ||
           check(TokenKind::New) ||
           check(TokenKind::This);
}

const Token& Parser::expectName() {
    if (isNameToken()) {
        return advance();
    }

    return expect(TokenKind::Identifier);
}

const Token& Parser::advance() {
    if (isAtEnd()) {
        const int line =
            tokens.empty()
                ? 1
                : tokens.back().line;

        const int column =
            tokens.empty()
                ? 1
                : tokens.back().column;

        throw CompilerError(
            DiagnosticKind::UnexpectedEof,
            line,
            column,
            "Unexpected end of input"
        );
    }

    return tokens[position++];
}

const Token& Parser::expect(TokenKind kind) {
    if (!check(kind)) {
        if (isAtEnd()) {
            const int line =
                tokens.empty()
                    ? 1
                    : tokens.back().line;

            const int column =
                tokens.empty()
                    ? 1
                    : tokens.back().column;

            throw CompilerError(
                DiagnosticKind::UnexpectedEof,
                line,
                column,
                "Unexpected end of input"
            );
        }

        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Unexpected token: " +
            current().text
        );
    }

    return advance();
}

std::unique_ptr<Program> Parser::parse() {

    auto program =
        std::make_unique<Program>();

    if (check(TokenKind::Pkg)) {

        advance();

        const Token& first =
            expect(TokenKind::Identifier);

        program->packageName =
            first.text;

        while (check(TokenKind::Dot)) {

            advance();

            const Token& part =
                expect(TokenKind::Identifier);

            program->packageName += ".";
            program->packageName += part.text;
        }
    }

    while (check(TokenKind::Imp)) {

        advance();

        auto import =
            std::make_unique<ImportDeclaration>();

        import->path =
            parseQualifiedName();

        if (
            current().kind == TokenKind::Identifier &&
            current().text == "as"
        ) {

            advance();

            const Token& alias =
                expect(TokenKind::Identifier);

            import->alias =
                alias.text;

            import->hasAlias =
                true;
        }

        const std::string importAlias =
            import->hasAlias
                ? import->alias
                : KirPath::toUtf8(
                    KirPath::fromUtf8(
                        import->path
                    ).stem()
                );

        importAliases.insert(
            importAlias
        );

        program->imports.push_back(
            std::move(import)
        );
    }

    while (!isAtEnd()) {

        program->statements.push_back(
            parseStatement()
        );
    }

    return program;
}

std::unique_ptr<Statement>
Parser::parseStatement() {

    if (check(TokenKind::Pub)) {

        advance();
        
        if (check(TokenKind::Extern)) {
            return parseExtern(
                Visibility::Public
            );
        }

        if (
            check(TokenKind::Let) ||
            check(TokenKind::Const)
        ) {
            return parseVariableDeclaration(
                Visibility::Public
            );
        }

        if (check(TokenKind::Fun)) {
            return parseFunction(
                Visibility::Public
            );
        }

        if (check(TokenKind::Async)) {
            advance();
            return parseFunction(
                Visibility::Public,
                false,
                true
            );
        }

        if (isSyncModifier()) {
            advance();
            return parseFunction(
                Visibility::Public
            );
        }

        if (check(TokenKind::Class)) {
            return parseClass(
                Visibility::Public
            );
        }

        if (check(TokenKind::Enum)) {
            return parseEnum(
                Visibility::Public
            );
        }

        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Expected declaration after pub"
        );
    }

    if (check(TokenKind::Type)) {
        return parseCustomPrimitive();
    }

    if (
        check(TokenKind::Let) ||
        check(TokenKind::Const)
    ) {
        return parseVariableDeclaration();
    }
    
    if (check(TokenKind::Extern)) {
        return parseExtern();
    }

    if (check(TokenKind::Fun)) {
        return parseFunction();
    }

    if (check(TokenKind::Async)) {
        advance();
        return parseFunction(
            Visibility::Private,
            false,
            true
        );
    }

    if (isSyncModifier()) {
        advance();
        return parseFunction();
    }

    if (check(TokenKind::Class)) {
        return parseClass();
    }

    if (check(TokenKind::Enum)) {
        return parseEnum();
    }

    if (check(TokenKind::Return)) {
        return parseReturn();
    }

    if (check(TokenKind::Throw)) {
        return parseThrow();
    }

    if (check(TokenKind::Try)) {
        return parseTry();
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

    if (isNameToken() ||
        check(TokenKind::This) ||
        check(TokenKind::Await) ||
        check(TokenKind::PlusPlus) ||
        check(TokenKind::MinusMinus)) {

        auto expression =
            parseExpression();

        if (check(TokenKind::Eq) ||
            check(TokenKind::PlusEq) ||
            check(TokenKind::MinusEq) ||
            check(TokenKind::StarEq) ||
            check(TokenKind::SlashEq) ||
            check(TokenKind::PercentEq) ||
            check(TokenKind::BitAndEq) ||
            check(TokenKind::BitOrEq) ||
            check(TokenKind::BitXorEq) ||
            check(TokenKind::ShiftLeftEq) ||
            check(TokenKind::ShiftRightEq)) {

            auto assignment =
                std::make_unique<Assignment>();

            assignment->target =
                std::move(expression);

            if (check(TokenKind::Eq)) {

                advance();

            }
            else if (check(TokenKind::PlusEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::Add;

                advance();

            }
            else if (check(TokenKind::MinusEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::Subtract;

                advance();

            }
            else if (check(TokenKind::StarEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::Multiply;

                advance();

            }
            else if (check(TokenKind::SlashEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::Divide;

                advance();

            }
            else if (check(TokenKind::PercentEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::Modulo;

                advance();

            }
            else if (check(TokenKind::BitAndEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::BitAnd;

                advance();

            }
            else if (check(TokenKind::BitOrEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::BitOr;

                advance();

            }
            else if (check(TokenKind::BitXorEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::BitXor;

                advance();

            }
            else if (check(TokenKind::ShiftLeftEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::ShiftLeft;

                advance();

            }
            else if (check(TokenKind::ShiftRightEq)) {

                assignment->compound = true;
                assignment->operatorType =
                    BinaryOperator::ShiftRight;

                advance();
            }

            assignment->value =
                parseExpression();

            return assignment;
        }

        auto statement =
            std::make_unique<ExpressionStatement>();

        statement->expression =
            std::move(expression);

        return statement;
    }

    throw CompilerError(
        DiagnosticKind::UnexpectedToken,
        current().line,
        current().column,
        "Unexpected token in statement"
    );
}

std::unique_ptr<ConstructorDeclaration>
Parser::parseConstructor(
    const std::string& className,
    Visibility visibility
) {
    const Token& name =
        expect(TokenKind::Identifier);

    if (name.text != className) {
        throw CompilerError(
            DiagnosticKind::InvalidConstructor,
            name.line,
            name.column,
            "Constructor name must match class name"
        );
    }

    auto constructor =
        std::make_unique<ConstructorDeclaration>();

    constructor->visibility =
        visibility;

    constructor->name =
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

            constructor->parameters.push_back(
                std::move(parameter)
            );

            if (!check(TokenKind::Comma)) {
                break;
            }

            advance();
        }
    }

    expect(TokenKind::RParen);

    constructor->body =
        parseBlock();

    return constructor;
}

std::unique_ptr<Statement>
Parser::parseClass(
    Visibility visibility
) {

    expect(TokenKind::Class);

    const Token& name =
        expect(TokenKind::Identifier);

    auto classDeclaration =
        std::make_unique<ClassDeclaration>();

    classDeclaration->visibility =
        visibility;

    classDeclaration->name =
        name.text;

    if (check(TokenKind::Less)) {
        classDeclaration->genericParameters =
            parseGenericParameters();
    }

    if (check(TokenKind::Colon)) {

        advance();

        const Token& baseClass =
            expect(TokenKind::Identifier);

        classDeclaration->hasBaseClass =
            true;

        classDeclaration->baseClassName =
            baseClass.text;
    }

    expect(TokenKind::LBrace);

    while (
        !check(TokenKind::RBrace) &&
        !isAtEnd()
    ) {

        if (
            check(TokenKind::Identifier) &&
            current().text == classDeclaration->name &&
            position + 1 < tokens.size() &&
            tokens[position + 1].kind == TokenKind::LParen
        ) {

            classDeclaration->constructors.push_back(
                parseConstructor(
                    classDeclaration->name,
                    Visibility::Private
                )
            );

            continue;
        }

        if (check(TokenKind::Pub)) {
            advance();

            if (
                check(TokenKind::Identifier) &&
                current().text == classDeclaration->name &&
                position + 1 < tokens.size() &&
                tokens[position + 1].kind == TokenKind::LParen
            ) {
                classDeclaration->constructors.push_back(
                    parseConstructor(
                        classDeclaration->name,
                        Visibility::Public
                    )
                );

                continue;
            }

            if (check(TokenKind::Let)) {
                classDeclaration->fields.push_back(
                    parseClassField(
                        Visibility::Public
                    )
                );

                continue;
            }

            if (check(TokenKind::Fun)) {
                auto method =
                    parseFunction(
                        Visibility::Public
                    );

                classDeclaration->methods.push_back(
                    std::unique_ptr<FunctionDeclaration>(
                        static_cast<FunctionDeclaration*>(
                            method.release()
                        )
                    )
                );

                continue;
            }

            if (check(TokenKind::Async)) {
                advance();
                auto method =
                    parseFunction(
                        Visibility::Public,
                        false,
                        true
                    );

                classDeclaration->methods.push_back(
                    std::unique_ptr<FunctionDeclaration>(
                        static_cast<FunctionDeclaration*>(
                            method.release()
                        )
                    )
                );

                continue;
            }

            if (isSyncModifier()) {
                advance();
                auto method =
                    parseFunction(
                        Visibility::Public
                    );

                classDeclaration->methods.push_back(
                    std::unique_ptr<FunctionDeclaration>(
                        static_cast<FunctionDeclaration*>(
                            method.release()
                        )
                    )
                );

                continue;
            }

            throw CompilerError(
                DiagnosticKind::UnexpectedToken,
                current().line,
                current().column,
                "Expected constructor, field or method after pub"
            );
        }

        if (check(TokenKind::Let)) {
            classDeclaration->fields.push_back(
                parseClassField(
                    Visibility::Private
                )
            );

            continue;
        }

        if (check(TokenKind::Fun)) {
            auto method =
                parseFunction(
                    Visibility::Private
                );

            classDeclaration->methods.push_back(
                std::unique_ptr<FunctionDeclaration>(
                    static_cast<FunctionDeclaration*>(
                        method.release()
                    )
                )
            );

            continue;
        }

        if (check(TokenKind::Async)) {
            advance();
            auto method =
                parseFunction(
                    Visibility::Private,
                    false,
                    true
                );

            classDeclaration->methods.push_back(
                std::unique_ptr<FunctionDeclaration>(
                    static_cast<FunctionDeclaration*>(
                        method.release()
                    )
                )
            );

            continue;
        }

        if (isSyncModifier()) {
            advance();
            auto method =
                parseFunction(
                    Visibility::Private
                );

            classDeclaration->methods.push_back(
                std::unique_ptr<FunctionDeclaration>(
                    static_cast<FunctionDeclaration*>(
                        method.release()
                    )
                )
            );

            continue;
        }

        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Expected constructor, field or method in class body"
        );
    }

    expect(TokenKind::RBrace);

    return classDeclaration;
}

std::unique_ptr<Statement>
Parser::parseCustomPrimitive() {
    expect(TokenKind::Type);
    expect(TokenKind::New);

    const Token& name =
        expect(TokenKind::Identifier);

    auto declaration =
        std::make_unique<CustomPrimitiveDeclaration>();

    declaration->name =
        name.text;

    if (check(TokenKind::Colon)) {
        advance();

        declaration->hasBaseType = true;
        declaration->baseType = parseType();
    }

    expect(TokenKind::LBrace);

    while (
        !check(TokenKind::RBrace) &&
        !isAtEnd()
    ) {
        Visibility visibility =
            Visibility::Private;

        if (check(TokenKind::Pub)) {
            advance();

            visibility =
                Visibility::Public;
        }

        if (
            check(TokenKind::Let) ||
            check(TokenKind::Const)
        ) {
            declaration->members.push_back(
                parseVariableDeclaration(visibility)
            );

            continue;
        }

        if (check(TokenKind::Fun)) {
            declaration->members.push_back(
                parseFunction(visibility)
            );

            continue;
        }

        if (check(TokenKind::Async)) {
            advance();

            declaration->members.push_back(
                parseFunction(
                    visibility,
                    false,
                    true
                )
            );

            continue;
        }

        if (isSyncModifier()) {
            advance();

            declaration->members.push_back(
                parseFunction(visibility)
            );

            continue;
        }

        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Expected let, const, fun or async fun in custom primitive"
        );
    }

    expect(TokenKind::RBrace);

    return declaration;
}

EnumConstant Parser::parseEnumConstant() {
    EnumConstant constant;

    const Token& name =
        expect(TokenKind::Identifier);

    constant.name =
        name.text;

    if (
        check(TokenKind::Colon)
    ) {
        advance();

        constant.hasExplicitNumericType =
            true;

        constant.numericType =
            parseType();
    }

    if (
        check(TokenKind::Eq)
    ) {
        advance();

        constant.hasNumericValue =
            true;

        constant.numericValue =
            parseExpression();

        return constant;
    }

    if (
        constant.hasExplicitNumericType
    ) {
        throw CompilerError(
            DiagnosticKind::TypeMismatch,
            0,
            0,
            "Enum numeric type requires an assigned value"
        );
    }

    if (
        check(TokenKind::LParen)
    ) {
        advance();

        if (
            !check(TokenKind::RParen)
        ) {
            while (true) {
                constant.arguments.push_back(
                    parseExpression()
                );

                if (
                    !check(TokenKind::Comma)
                ) {
                    break;
                }

                advance();
            }
        }

        expect(TokenKind::RParen);
    }

    return constant;
}

std::unique_ptr<Statement>
Parser::parseEnum(
    Visibility visibility
) {

    expect(TokenKind::Enum);

    const Token& name =
        expect(TokenKind::Identifier);

    auto enumDeclaration =
        std::make_unique<EnumDeclaration>();

    enumDeclaration->visibility =
        visibility;

    enumDeclaration->name =
        name.text;

    expect(TokenKind::LBrace);

    bool hasConstants = false;

    while (
        check(TokenKind::Identifier)
    ) {

        if (
            current().text == enumDeclaration->name &&
            position + 1 < tokens.size() &&
            tokens[position + 1].kind == TokenKind::LParen
        ) {
            break;
        }

        enumDeclaration->constants.push_back(
            parseEnumConstant()
        );

        hasConstants = true;

        if (check(TokenKind::Comma)) {

            advance();

            if (check(TokenKind::RBrace) ||
                check(TokenKind::Let) ||
                check(TokenKind::Fun) ||
                check(TokenKind::Async) ||
                isSyncModifier() ||
                check(TokenKind::Pub)) {

                break;
            }

            continue;
        }

        if (
            check(TokenKind::Let) ||
            check(TokenKind::Fun) ||
            check(TokenKind::Async) ||
            isSyncModifier() ||
            check(TokenKind::Pub) ||
            check(TokenKind::RBrace)
        ) {
            break;
        }

        if (
            check(TokenKind::Identifier) &&
            current().text == enumDeclaration->name &&
            position + 1 < tokens.size() &&
            tokens[position + 1].kind == TokenKind::LParen
        ) {
            break;
        }

        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Expected comma or declaration after enum constant"
        );
    }

    while (
        !check(TokenKind::RBrace) &&
        !isAtEnd()
    ) {
        Visibility memberVisibility =
            Visibility::Private;

        if (check(TokenKind::Pub)) {
            advance();

            memberVisibility =
                Visibility::Public;
        }

        if (check(TokenKind::Let)) {
            advance();

            const Token& fieldName =
                expect(TokenKind::Identifier);

            expect(TokenKind::Colon);

            auto field =
                std::make_unique<VariableDeclaration>();

            field->visibility =
                memberVisibility;

            field->name =
                fieldName.text;

            field->hasExplicitType = true;

            field->type =
                parseType();

            enumDeclaration->fields.push_back(
                std::move(field)
            );

            continue;
        }

        if (
            check(TokenKind::Identifier) &&
            current().text == enumDeclaration->name &&
            position + 1 < tokens.size() &&
            tokens[position + 1].kind == TokenKind::LParen
        ) {
            if (
                enumDeclaration->constructor != nullptr
            ) {
                throw CompilerError(
                    DiagnosticKind::InvalidConstructor,
                    current().line,
                    current().column,
                    "Duplicate constructor in enum '" +
                        enumDeclaration->name +
                        "'"
                );
            }

            advance();

            auto constructor =
                std::make_unique<FunctionDeclaration>();

            constructor->visibility =
                memberVisibility;

            constructor->name =
                enumDeclaration->name;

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

                    constructor->parameters.push_back(
                        parameter
                    );

                    if (!check(TokenKind::Comma)) {
                        break;
                    }

                    advance();
                }
            }

            expect(TokenKind::RParen);

            constructor->body =
                parseBlock();

            enumDeclaration->constructor =
                std::move(constructor);

            continue;
        }

        if (
            check(TokenKind::Fun) ||
            check(TokenKind::Async) ||
            isSyncModifier()
        ) {
            const bool isAsync =
                check(TokenKind::Async);

            if (!check(TokenKind::Fun)) {
                advance();
            }

            auto method =
                parseFunction(
                    memberVisibility,
                    false,
                    isAsync
                );

            enumDeclaration->methods.push_back(
                std::unique_ptr<FunctionDeclaration>(
                    static_cast<FunctionDeclaration*>(
                        method.release()
                    )
                )
            );

            continue;
        }

        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            memberVisibility == Visibility::Public
                ? "Expected field, constructor, or method after pub in enum"
                : "Expected field, constructor, or method in enum"
        );
    }

    expect(TokenKind::RBrace);

    return enumDeclaration;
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
        parseBitwiseOr();

    while (check(TokenKind::AndAnd)) {

        advance();

        auto right =
            parseBitwiseOr();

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
Parser::parseBitwiseOr() {

    auto expression =
        parseBitwiseXor();

    while (check(TokenKind::Pipe)) {

        advance();

        auto right =
            parseBitwiseXor();

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::BitOr;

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
Parser::parseBitwiseXor() {

    auto expression =
        parseBitwiseAnd();

    while (check(TokenKind::Caret)) {

        advance();

        auto right =
            parseBitwiseAnd();

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::BitXor;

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
Parser::parseBitwiseAnd() {

    auto expression =
        parseComparison();

    while (check(TokenKind::Ampersand)) {

        advance();

        auto right =
            parseComparison();

        auto binary =
            std::make_unique<BinaryExpression>();

        binary->operatorType =
            BinaryOperator::BitAnd;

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
Parser::parseComparison() {

    auto expression =
        parseShift();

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
                type;

            expression =
                std::move(is);

            continue;
        }

        auto right =
            parseShift();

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
                throw CompilerError(
                    DiagnosticKind::InvalidComparison,
                    current().line,
                    current().column,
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
Parser::parseShift() {

    auto expression =
        parseAddition();

    while (
        check(TokenKind::ShiftLeft) ||
        check(TokenKind::ShiftRight)
    ) {

        TokenKind operatorKind =
            current().kind;

        advance();

        auto right =
            parseAddition();

        auto binary =
            std::make_unique<BinaryExpression>();

        if (operatorKind == TokenKind::ShiftLeft) {

            binary->operatorType =
                BinaryOperator::ShiftLeft;

        }
        else {

            binary->operatorType =
                BinaryOperator::ShiftRight;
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

        }
        else {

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
                throw CompilerError(
                    DiagnosticKind::InvalidArithmetic,
                    current().line,
                    current().column,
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

    if (check(TokenKind::Await)) {
        advance();

        auto awaitExpression =
            std::make_unique<AwaitExpression>();

        awaitExpression->operand =
            parseUnary();

        return awaitExpression;
    }

    if (check(TokenKind::PlusPlus)) {

        advance();

        auto unary =
            std::make_unique<UnaryExpression>();

        unary->operatorType =
            UnaryOperator::Increment;

        unary->operand =
            parseUnary();

        unary->postfix = false;

        return unary;
    }

    if (check(TokenKind::MinusMinus)) {

        advance();

        auto unary =
            std::make_unique<UnaryExpression>();

        unary->operatorType =
            UnaryOperator::Decrement;

        unary->operand =
            parseUnary();

        unary->postfix = false;

        return unary;
    }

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

    if (check(TokenKind::Tilde)) {

        advance();

        auto unary =
            std::make_unique<UnaryExpression>();

        unary->operatorType =
            UnaryOperator::Tilde;

        unary->operand =
            parseUnary();

        return unary;
    }

    if (check(TokenKind::Plus)) {

        advance();

        auto unary =
            std::make_unique<UnaryExpression>();

        unary->operatorType =
            UnaryOperator::Plus;

        unary->operand =
            parseUnary();

        return unary;
    }

    if (check(TokenKind::Minus)) {

        advance();

        auto unary =
            std::make_unique<UnaryExpression>();

        unary->operatorType =
            UnaryOperator::Minus;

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

    if (check(TokenKind::New)) {

        expression =
            parseNew();

    }
    else if (check(TokenKind::LBracket)) {

        expression =
            parseArrayLiteral();

    }
    else if (check(TokenKind::This)) {

        auto thisExpression =
            std::make_unique<ThisExpression>();

        advance();

        expression =
            std::move(thisExpression);

    }
    else if (check(TokenKind::IntegerLiteral)) {

        auto integer =
            std::make_unique<IntegerLiteral>();

        std::string value =
            advance().text;

        struct NumericSuffix {
            const char* text;
            ValueType type;
        };

        static constexpr NumericSuffix suffixes[] = {
            {"usi", ValueType::USize},
            {"si", ValueType::Size},
            {"ul", ValueType::ULong},
            {"us", ValueType::UShort},
            {"ub", ValueType::UByte},
            {"s", ValueType::Short},
            {"u", ValueType::UInt},
            {"l", ValueType::Long},
            {"b", ValueType::Byte}
        };

        for (const NumericSuffix& suffix : suffixes) {
            const std::string suffixText =
                suffix.text;

            if (
                value.size() >= suffixText.size() &&
                value.compare(
                    value.size() - suffixText.size(),
                    suffixText.size(),
                    suffixText
                ) == 0
            ) {
                integer->hasTypeSuffix = true;
                integer->suffixType = suffix.type;

                value.erase(
                    value.size() - suffixText.size()
                );

                break;
            }
        }

        value.erase(
            std::remove(
                value.begin(),
                value.end(),
                '_'
            ),
            value.end()
        );

        int base = 10;

        if (
            value.size() >= 2 &&
            value[0] == '0'
        ) {
            if (
                value[1] == 'x' ||
                value[1] == 'X'
            ) {
                base = 16;
                value = value.substr(2);
            }
            else if (
                value[1] == 'b' ||
                value[1] == 'B'
            ) {
                base = 2;
                value = value.substr(2);
            }
            else if (
                value[1] == 'o' ||
                value[1] == 'O'
            ) {
                base = 8;
                value = value.substr(2);
            }
        }

        integer->value =
            std::stoll(
                value,
                nullptr,
                base
            );

        expression =
            std::move(integer);

    }
    else if (
        check(TokenKind::FloatLiteral)
    ) {

        auto floating =
            std::make_unique<FloatLiteral>();

        std::string value =
            advance().text;

        if (
            !value.empty() &&
            value.back() == 'f'
        ) {

            value.pop_back();
        }

        value.erase(
            std::remove(
                value.begin(),
                value.end(),
                '_'
            ),
            value.end()
        );

        floating->value =
            std::stod(value);

        expression =
            std::move(floating);

    }
    else if (
        check(TokenKind::StringLiteral)
    ) {
        auto string =
            std::make_unique<StringLiteral>();

        std::string value =
            advance().text;

        if (
            value.size() < 2 ||
            value.front() != '"' ||
            value.back() != '"'
        ) {
            throw CompilerError(
                DiagnosticKind::InvalidLiteral,
                current().line,
                current().column,
                "Invalid string literal"
            );
        }

        value = value.substr(
            1,
            value.size() - 2
        );

        const auto decodeStringSegment = [this](
            const std::string& segment
        ) {
            std::string decoded;

            for (
                std::size_t i = 0;
                i < segment.size();
                ++i
            ) {
                if (segment[i] != '\\') {
                    decoded += segment[i];
                    continue;
                }

                if (i + 1 >= segment.size()) {
                    throw CompilerError(
                        DiagnosticKind::InvalidLiteral,
                        current().line,
                        current().column,
                        "Invalid escape sequence"
                    );
                }

                const char escape = segment[++i];

                switch (escape) {
                    case 'n':
                        decoded += '\n';
                        break;

                    case 't':
                        decoded += '\t';
                        break;

                    case '"':
                        decoded += '"';
                        break;

                    case '\\':
                        decoded += '\\';
                        break;

                    case 'b':
                        decoded += '\b';
                        break;

                    case 'f':
                        decoded += '\f';
                        break;

                    case 'r':
                        decoded += '\r';
                        break;

                    default:
                        throw CompilerError(
                            DiagnosticKind::InvalidLiteral,
                            current().line,
                            current().column,
                            "Unknown escape sequence: \\" +
                            std::string(1, escape)
                        );
                }
            }

            return decoded;
        };

        auto interpolated =
            std::make_unique<InterpolatedString>();

        std::string literal;
        bool hasInterpolation = false;

        const auto flushLiteral = [&]() {
            if (literal.empty()) {
                return;
            }

            InterpolatedStringPart part;
            part.text = decodeStringSegment(literal);

            interpolated->parts.push_back(
                std::move(part)
            );

            literal.clear();
        };

        for (
            std::size_t i = 0;
            i < value.size();
        ) {
            if (
                value[i] != '%' ||
                i + 1 >= value.size() ||
                value[i + 1] != '{'
            ) {
                literal += value[i++];
                continue;
            }

            hasInterpolation = true;
            flushLiteral();

            const std::size_t expressionStart = i + 2;
            std::size_t expressionEnd = expressionStart;
            std::size_t braceDepth = 1;

            char quote = '\0';
            std::size_t quoteDelimiterSize = 1;

            while (expressionEnd < value.size()) {
                const char character =
                    value[expressionEnd];

                if (character == '\\') {
                    std::size_t slashCount = 0;

                    while (
                        expressionEnd + slashCount < value.size() &&
                        value[expressionEnd + slashCount] == '\\'
                    ) {
                        ++slashCount;
                    }

                    const std::size_t next =
                        expressionEnd + slashCount;

                    if (
                        next < value.size() &&
                        (
                            value[next] == '"' ||
                            value[next] == '\''
                        )
                    ) {
                        const char escapedQuote =
                            value[next];

                        if (quote == '\0') {
                            if (slashCount % 4 == 1) {
                                quote = escapedQuote;
                        quoteDelimiterSize = 1;
                            }
                        }
                        else if (quote == escapedQuote) {
                            if (
                                ((slashCount - 1) / 2) % 2 == 0
                            ) {
                                quote = '\0';
                        quoteDelimiterSize = 1;
                            }
                        }

                        expressionEnd = next + 1;
                        continue;
                    }

                    expressionEnd += slashCount;
                    continue;
                }

                if (quote != '\0') {
                    if (
                        character == quote &&
                        (
                            quoteDelimiterSize == 1 ||
                            (
                                expressionEnd + 2 < value.size() &&
                        value[expressionEnd + 1] == quote &&
                        value[expressionEnd + 2] == quote
                            )
                        )
                    ) {
                        expressionEnd += quoteDelimiterSize;
                        quote = '\0';
                        quoteDelimiterSize = 1;
                        continue;
                    }

                    ++expressionEnd;
                    continue;
                }

                if (
                    character == '"' ||
                    character == '\''
                ) {
                    quote = character;

                    if (
                        character == '"' &&
                        expressionEnd + 2 < value.size() &&
                        value[expressionEnd + 1] == '"' &&
                        value[expressionEnd + 2] == '"'
                    ) {
                        quoteDelimiterSize = 3;
                        expressionEnd += 3;
                    }
                    else {
                        quoteDelimiterSize = 1;
                        ++expressionEnd;
                    }

                    continue;
                }

                if (character == '{') {
                    ++braceDepth;
                }
                else if (character == '}') {
                    --braceDepth;

                    if (braceDepth == 0) {
                        break;
                    }
                }

                ++expressionEnd;
            }

            if (braceDepth != 0) {
                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "Unterminated string interpolation"
                );
            }

            const std::string expressionSource =
                decodeStringSegment(
                    value.substr(
                        expressionStart,
                        expressionEnd - expressionStart
                    )
                );

            Lexer expressionLexer(expressionSource);
            const std::vector<Token> expressionTokens =
                expressionLexer.tokenize();

            Parser expressionParser(expressionTokens);
            std::unique_ptr<Expression> embeddedExpression =
                expressionParser.parseExpression();

            if (!expressionParser.isAtEnd()) {
                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "Unexpected token in string interpolation: " +
                    expressionParser.current().text
                );
            }

            if (embeddedExpression == nullptr) {
                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "String interpolation requires an expression"
                );
            }

            InterpolatedStringPart part;
            part.expression =
                std::move(embeddedExpression);

            interpolated->parts.push_back(
                std::move(part)
            );

            i = expressionEnd + 1;
        }

        flushLiteral();

        if (hasInterpolation) {
            expression = std::move(interpolated);
        }
        else {
            if (!interpolated->parts.empty()) {
                string->value =
                    std::move(
                        interpolated->parts.front().text
                    );
            }

            expression = std::move(string);
        }
    }
    else if (
        check(TokenKind::CharLiteral)
    ) {

        auto character =
            std::make_unique<CharLiteral>();

        std::string value =
            advance().text;

        if (
            value.size() < 3 ||
            value.front() != '\'' ||
            value.back() != '\''
        ) {

            throw CompilerError(
                DiagnosticKind::InvalidLiteral,
                current().line,
                current().column,
                "Invalid char literal"
            );
        }

        value =
            value.substr(
                1,
                value.size() - 2
            );

        if (value.empty()) {

            throw CompilerError(
                DiagnosticKind::InvalidLiteral,
                current().line,
                current().column,
                "Char literal cannot be empty"
            );
        }

        if (value[0] == '\\') {

            if (value.size() != 2) {

                throw CompilerError(
                    DiagnosticKind::InvalidEscape,
                    current().line,
                    current().column,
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
                    throw CompilerError(
                        DiagnosticKind::InvalidEscape,
                        current().line,
                        current().column,
                        "Unknown char escape"
                    );
            }

        }
        else {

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

            }
            else if (
                first >= 0xC2 &&
                first <= 0xDF
            ) {

                codePoint =
                    static_cast<char32_t>(
                        first & 0x1F
                    );

                length = 2;

            }
            else if (
                first >= 0xE0 &&
                first <= 0xEF
            ) {

                codePoint =
                    static_cast<char32_t>(
                        first & 0x0F
                    );

                length = 3;

            }
            else if (
                first >= 0xF0 &&
                first <= 0xF4
            ) {

                codePoint =
                    static_cast<char32_t>(
                        first & 0x07
                    );

                length = 4;

            }
            else {

                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "Invalid UTF-8 char literal"
                );
            }

            if (value.size() != length) {

                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "Char literal must contain exactly one Unicode character"
                );
            }

            for (
                std::size_t i = 1;
                i < length;
                ++i
            ) {

                const unsigned char byte =
                    static_cast<unsigned char>(
                        value[i]
                    );

                if ((byte & 0xC0) != 0x80) {

                    throw CompilerError(
                        DiagnosticKind::InvalidLiteral,
                        current().line,
                        current().column,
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

                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "Overlong UTF-8 encoding"
                );
            }

            if (
                codePoint >= 0xD800 &&
                codePoint <= 0xDFFF
            ) {

                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "UTF-8 char literal is a surrogate"
                );
            }

            if (codePoint > 0x10FFFF) {

                throw CompilerError(
                    DiagnosticKind::InvalidLiteral,
                    current().line,
                    current().column,
                    "UTF-8 code point out of range"
                );
            }

            character->value =
                codePoint;
        }

        expression =
            std::move(character);

    }
    else if (check(TokenKind::True)) {

        auto boolean =
            std::make_unique<BoolLiteral>();

        boolean->value = true;

        advance();

        expression =
            std::move(boolean);

    }
    else if (check(TokenKind::False)) {

        auto boolean =
            std::make_unique<BoolLiteral>();

        boolean->value = false;

        advance();

        expression =
            std::move(boolean);

    }
    else if (check(TokenKind::Null)) {

        auto null =
            std::make_unique<NullLiteral>();

        advance();

        expression =
            std::move(null);

    }
    else if (isNameToken()) {
        auto identifier =
            std::make_unique<Identifier>();

        identifier->name =
            advance().text;

        expression =
            std::move(identifier);

    }
    else if (check(TokenKind::LParen)) {

        advance();

        expression =
            parseExpression();

        expect(TokenKind::RParen);

    }
    else {

        throw CompilerError(
            DiagnosticKind::ExpectedExpression,
            current().line,
            current().column,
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
    while (true) {
        if (check(TokenKind::Less)) {
            const std::size_t savedPosition = position;

            try {
                auto typeArguments = parseTypeArguments();

                if (check(TokenKind::LParen)) {
                    advance();

                    auto call = std::make_unique<CallExpression>();
                    call->callee = std::move(expression);
                    call->typeArguments = std::move(typeArguments);

                    if (!check(TokenKind::RParen)) {
                        while (true) {
                            call->arguments.push_back(parseExpression());

                            if (!check(TokenKind::Comma)) {
                                break;
                            }

                            advance();
                        }
                    }

                    expect(TokenKind::RParen);
                    expression = std::move(call);
                    continue;
                }

                position = savedPosition;
            }
            catch (const std::exception&) {
                position = savedPosition;
            }
        }

        if (check(TokenKind::LParen)) {
            advance();

            auto call = std::make_unique<CallExpression>();
            call->callee = std::move(expression);

            if (!check(TokenKind::RParen)) {
                while (true) {
                    call->arguments.push_back(parseExpression());

                    if (!check(TokenKind::Comma)) {
                        break;
                    }

                    advance();
                }
            }

            expect(TokenKind::RParen);
            expression = std::move(call);
            continue;
        }

        if (check(TokenKind::LBracket)) {
            advance();

            auto index = std::make_unique<IndexExpression>();
            index->object = std::move(expression);
            index->index = parseExpression();

            expect(TokenKind::RBracket);

            expression = std::move(index);
            continue;
        }

        if (check(TokenKind::Dot)) {
            advance();

            const Token& name = expectName();

            auto member = std::make_unique<MemberAccessExpression>();
            member->object = std::move(expression);
            member->member = name.text;

            expression = std::move(member);
            continue;
        }

        if (check(TokenKind::Colon)) {
            expression = parseClassMethod(std::move(expression));
            continue;
        }

        if (check(TokenKind::PlusPlus)) {
            if (
                dynamic_cast<const Identifier*>(expression.get()) == nullptr &&
                dynamic_cast<const MemberAccessExpression*>(expression.get()) == nullptr &&
                dynamic_cast<const IndexExpression*>(expression.get()) == nullptr
            ) {
                break;
            }

            advance();

            auto unary = std::make_unique<UnaryExpression>();
            unary->operatorType = UnaryOperator::Increment;
            unary->operand = std::move(expression);
            unary->postfix = true;

            expression = std::move(unary);
            continue;
        }

        if (check(TokenKind::MinusMinus)) {
            if (
                dynamic_cast<const Identifier*>(expression.get()) == nullptr &&
                dynamic_cast<const MemberAccessExpression*>(expression.get()) == nullptr &&
                dynamic_cast<const IndexExpression*>(expression.get()) == nullptr
            ) {
                break;
            }

            advance();

            auto unary = std::make_unique<UnaryExpression>();
            unary->operatorType = UnaryOperator::Decrement;
            unary->operand = std::move(expression);
            unary->postfix = true;

            expression = std::move(unary);
            continue;
        }

        break;
    }

    return expression;
}

std::unique_ptr<Expression>
Parser::parseClassMethod(
    std::unique_ptr<Expression> expression
) {

    const auto* identifier =
        dynamic_cast<
            const Identifier*
        >(
            expression.get()
        );

    if (identifier == nullptr) {

        throw CompilerError(
            DiagnosticKind::ExpectedIdentifier,
            current().line,
            current().column,
            "Expected class name before :"
        );
    }

    const std::string className =
        identifier->name;

    advance();

    const Token& methodName =
        expectName();

    if (
        importAliases.contains(
            className
        )
    ) {

        auto member =
            std::make_unique<MemberAccessExpression>();

        member->object =
            std::move(expression);

        member->member =
            methodName.text;

        return member;
    }

    auto classMethod =
        std::make_unique<ClassMethodExpression>();

    classMethod->className =
        className;

    classMethod->method =
        methodName.text;

    return classMethod;
}

std::unique_ptr<Expression>
Parser::parseNew() {
    expect(TokenKind::New);

    Type baseType;

    if (check(TokenKind::Byte)) {
        baseType.valueType = ValueType::Byte;
        advance();
    }
    else if (check(TokenKind::UByte)) {
        baseType.valueType = ValueType::UByte;
        advance();
    }
    else if (check(TokenKind::Short)) {
        baseType.valueType = ValueType::Short;
        advance();
    }
    else if (check(TokenKind::UShort)) {
        baseType.valueType = ValueType::UShort;
        advance();
    }
    else if (check(TokenKind::Int)) {
        baseType.valueType = ValueType::Int;
        advance();
    }
    else if (check(TokenKind::UInt)) {
        baseType.valueType = ValueType::UInt;
        advance();
    }
    else if (check(TokenKind::Long)) {
        baseType.valueType = ValueType::Long;
        advance();
    }
    else if (check(TokenKind::ULong)) {
        baseType.valueType = ValueType::ULong;
        advance();
    }
    else if (check(TokenKind::Size)) {
        baseType.valueType = ValueType::Size;
        advance();
    }
    else if (check(TokenKind::USize)) {
        baseType.valueType = ValueType::USize;
        advance();
    }
    else if (check(TokenKind::Float)) {
        baseType.valueType = ValueType::Float;
        advance();
    }
    else if (check(TokenKind::String)) {
        baseType.valueType = ValueType::String;
        advance();
    }
    else if (check(TokenKind::Bool)) {
        baseType.valueType = ValueType::Bool;
        advance();
    }
    else if (check(TokenKind::Char)) {
        baseType.valueType = ValueType::Char;
        advance();
    }
    else if (check(TokenKind::Identifier)) {
        baseType.valueType = ValueType::Object;
        baseType.className = advance().text;

        if (check(TokenKind::Less)) {
            baseType.genericArguments = parseTypeArguments();
        }
    }
    else {
        throw CompilerError(
            DiagnosticKind::ExpectedType,
            current().line,
            current().column,
            "Expected type after new"
        );
    }

    if (check(TokenKind::Question)) {
        advance();
        baseType.nullable = true;
    }

    if (
        baseType.valueType == ValueType::Object &&
        check(TokenKind::LParen)
    ) {
        auto newExpression =
            std::make_unique<NewExpression>();

        newExpression->className =
            baseType.className;

        newExpression->typeArguments =
            baseType.genericArguments;

        expect(TokenKind::LParen);

        if (!check(TokenKind::RParen)) {
            while (true) {
                newExpression->arguments.push_back(
                    parseExpression()
                );

                if (!check(TokenKind::Comma)) {
                    break;
                }

                advance();
            }
        }

        expect(TokenKind::RParen);

        return newExpression;
    }

    if (!check(TokenKind::LBracket)) {
        throw CompilerError(
            DiagnosticKind::ExpectedToken,
            current().line,
            current().column,
            "Expected array dimension after new type"
        );
    }

    auto newArray =
        std::make_unique<NewArrayExpression>();

    newArray->elementType =
        baseType;

    while (check(TokenKind::LBracket)) {
        advance();

        newArray->dimensions.push_back(
            parseExpression()
        );

        expect(TokenKind::RBracket);
    }

    return newArray;
}

std::unique_ptr<Expression>
Parser::parseArrayLiteral() {

    expect(TokenKind::LBracket);

    auto array =
        std::make_unique<ArrayLiteralExpression>();

    if (!check(TokenKind::RBracket)) {

        while (true) {

            array->elements.push_back(
                parseExpression()
            );

            if (!check(TokenKind::Comma)) {
                break;
            }

            advance();
        }
    }

    expect(TokenKind::RBracket);

    return array;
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

std::unique_ptr<VariableDeclaration>
Parser::parseClassField(
    Visibility visibility
) {

    expect(TokenKind::Let);

    const Token& name =
        expect(TokenKind::Identifier);

    auto field =
        std::make_unique<VariableDeclaration>();

    field->visibility =
        visibility;

    field->name =
        name.text;

    if (check(TokenKind::Colon)) {

        advance();

        field->hasExplicitType = true;

        field->type =
            parseType();

        if (check(TokenKind::Eq)) {

            advance();

            field->initializer =
                parseExpression();
        }

        return field;
    }

    expect(TokenKind::Eq);

    field->initializer =
        parseExpression();

    return field;
}

std::unique_ptr<Statement>
Parser::parseVariableDeclaration(
    Visibility visibility
) {
    const bool isMutable =
        check(TokenKind::Let);

    if (isMutable) {
        advance();
    }
    else {
        expect(TokenKind::Const);
    }

    const Token& name =
        expect(TokenKind::Identifier);

    auto statement =
        std::make_unique<VariableDeclaration>();

    statement->visibility =
        visibility;

    statement->name =
        name.text;

    statement->isMutable =
        isMutable;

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

    auto statement =
        std::make_unique<Assignment>();

    statement->target =
        parsePrimary();

    if (check(TokenKind::Eq)) {

        advance();

        statement->value =
            parseExpression();

        return statement;
    }

    if (check(TokenKind::PlusEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::Add;

        advance();

    }
    else if (check(TokenKind::MinusEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::Subtract;

        advance();

    }
    else if (check(TokenKind::StarEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::Multiply;

        advance();

    }
    else if (check(TokenKind::SlashEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::Divide;

        advance();

    }
    else if (check(TokenKind::PercentEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::Modulo;

        advance();

    }
    else if (check(TokenKind::BitAndEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::BitAnd;

        advance();

    }
    else if (check(TokenKind::BitOrEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::BitOr;

        advance();

    }
    else if (check(TokenKind::BitXorEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::BitXor;

        advance();

    }
    else if (check(TokenKind::ShiftLeftEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::ShiftLeft;

        advance();

    }
    else if (check(TokenKind::ShiftRightEq)) {

        statement->compound = true;
        statement->operatorType =
            BinaryOperator::ShiftRight;

        advance();

    }
    else {

        throw CompilerError(
            DiagnosticKind::ExpectedToken,
            current().line,
            current().column,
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

        }
        else {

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
Parser::parseThrow() {

    expect(TokenKind::Throw);

    auto statement =
        std::make_unique<ThrowStatement>();

    statement->value =
        parseExpression();

    if (!statement->value) {
        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Expected exception object after throw"
        );
    }

    return statement;
}

std::unique_ptr<Statement>
Parser::parseTry() {

    expect(TokenKind::Try);

    auto statement =
        std::make_unique<TryStatement>();

    statement->tryBody =
        parseBlock();

    while (check(TokenKind::Catch)) {

        expect(TokenKind::Catch);

        CatchClause clause;

        const Token& variable =
            expect(TokenKind::Identifier);

        clause.variableName =
            variable.text;

        if (check(TokenKind::Colon)) {

            advance();

            clause.hasType = true;
            clause.type = parseType();
        }

        clause.body =
            parseBlock();

        statement->catches.push_back(
            std::move(clause)
        );
    }

    if (check(TokenKind::Finally)) {

        advance();

        statement->hasFinally = true;

        statement->finallyBody =
            parseBlock();
    }

    if (
        statement->catches.empty() &&
        !statement->hasFinally
    ) {
        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Expected catch or finally after try"
        );
    }

    return statement;
}

std::unique_ptr<Statement>
Parser::parseExtern(
    Visibility visibility
) {
    expect(TokenKind::Extern);

    if (check(TokenKind::Fun)) {
        return parseFunction(
            visibility,
            true
        );
    }

    if (check(TokenKind::StringLiteral)) {
        const Token& pathToken =
            expect(TokenKind::StringLiteral);

        std::string path =
            pathToken.text;

        if (
            path.size() < 2 ||
            path.front() != '"' ||
            path.back() != '"'
        ) {
            throw CompilerError(
                DiagnosticKind::InvalidLiteral,
                pathToken.line,
                pathToken.column,
                "Invalid extern library path"
            );
        }

        auto library =
            std::make_unique<ExternLibraryDeclaration>();

        library->path =
            path.substr(
                1,
                path.size() - 2
            );

        expect(TokenKind::LBrace);

        while (
            !check(TokenKind::RBrace) &&
            !isAtEnd()
        ) {
            Visibility visibility =
                Visibility::Private;

            if (check(TokenKind::Pub)) {
                advance();
                visibility =
                    Visibility::Public;
            }

            if (check(TokenKind::Fun)) {
                auto function =
                    parseFunction(
                        visibility,
                        true
                    );

                auto* functionDeclaration =
                    static_cast<FunctionDeclaration*>(
                        function.release()
                    );

                functionDeclaration->externLibraryPath =
                    library->path;

                library->functions.push_back(
                    std::unique_ptr<FunctionDeclaration>(
                        functionDeclaration
                    )
                );

                continue;
            }

            throw CompilerError(
                DiagnosticKind::UnexpectedToken,
                current().line,
                current().column,
                "Expected extern function"
            );
        }

        expect(TokenKind::RBrace);

        return library;
    }

    throw CompilerError(
        DiagnosticKind::UnexpectedToken,
        current().line,
        current().column,
        "Expected extern function or library"
    );
}

std::unique_ptr<Statement>
Parser::parseFunction(
    Visibility visibility,
    bool isExtern,
    bool isAsync
) {
    expect(TokenKind::Fun);

    if (isExtern && isAsync) {
        throw CompilerError(
            DiagnosticKind::UnexpectedToken,
            current().line,
            current().column,
            "Extern functions cannot be async"
        );
    }

    const Token& name =
        expectName();

    auto function =
        std::make_unique<FunctionDeclaration>();

    function->visibility =
        visibility;

    function->name =
        name.text;

    function->isExtern =
        isExtern;

    function->isAsync =
        isAsync;

    if (check(TokenKind::Less)) {
        function->genericParameters =
            parseGenericParameters();
    }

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

            if (check(TokenKind::Ellipsis)) {
                advance();

                function->isVariadic =
                    true;

                break;
            }
        }
    }

    expect(TokenKind::RParen);

    if (check(TokenKind::Colon)) {
        advance();

        function->hasReturnType =
            true;

        function->returnType =
            parseReturnType();
    }

    if (!isExtern) {
        function->body =
            parseBlock();
    }

    return function;
}

std::vector<GenericParameter>
Parser::parseGenericParameters() {

    std::vector<GenericParameter>
        parameters;

    expect(TokenKind::Less);

    if (check(TokenKind::Greater)) {
        throw CompilerError(
            DiagnosticKind::InvalidGenericType,
            current().line,
            current().column,
            "Generic parameter list cannot be empty"
        );
    }

    while (true) {

        const Token& name =
            expect(TokenKind::Identifier);

        GenericParameter parameter;

        parameter.name =
            name.text;

        parameters.push_back(
            parameter
        );

        if (!check(TokenKind::Comma)) {
            break;
        }

        advance();
    }

    expect(TokenKind::Greater);

    return parameters;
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

    Type baseType;
    
    if (check(TokenKind::LParen)) {
        advance();

        baseType.isFunction = true;

        if (!check(TokenKind::RParen)) {
            while (true) {
                baseType.parameterTypes.push_back(
                    parseType()
                );

                if (!check(TokenKind::Comma)) {
                    break;
                }

                advance();
            }
        }

        expect(TokenKind::RParen);

        expect(TokenKind::Colon);

        baseType.returnType =
            std::make_shared<Type>(
                parseType()
            );
    }
    else if (check(TokenKind::Byte)) {

        baseType.valueType =
            ValueType::Byte;

        advance();

    }
    else if (check(TokenKind::UByte)) {

        baseType.valueType =
            ValueType::UByte;

        advance();

    }
    else if (check(TokenKind::Short)) {

        baseType.valueType =
            ValueType::Short;

        advance();

    }
    else if (check(TokenKind::UShort)) {

        baseType.valueType =
            ValueType::UShort;

        advance();

    }
    else if (check(TokenKind::Int)) {

        baseType.valueType =
            ValueType::Int;

        advance();

    }
    else if (check(TokenKind::UInt)) {

        baseType.valueType =
            ValueType::UInt;

        advance();

    }
    else if (check(TokenKind::Long)) {

        baseType.valueType =
            ValueType::Long;

        advance();

    }
    else if (check(TokenKind::ULong)) {

        baseType.valueType =
            ValueType::ULong;

        advance();

    }
    else if (check(TokenKind::Size)) {

        baseType.valueType =
            ValueType::Size;

        advance();

    }
    else if (check(TokenKind::USize)) {

        baseType.valueType =
            ValueType::USize;

        advance();

    }
    else if (check(TokenKind::Float)) {

        baseType.valueType =
            ValueType::Float;

        advance();

    }
    else if (check(TokenKind::String)) {

        baseType.valueType =
            ValueType::String;

        advance();

    }
    else if (check(TokenKind::Bool)) {

        baseType.valueType =
            ValueType::Bool;

        advance();

    }
    else if (check(TokenKind::Char)) {

        baseType.valueType =
            ValueType::Char;

        advance();

    }
    else if (check(TokenKind::Identifier)) {

        baseType.valueType =
            ValueType::Object;

        baseType.className =
            advance().text;

        if (check(TokenKind::Less)) {

            baseType.genericArguments =
                parseTypeArguments();
        }

    }
    else {

        throw CompilerError(
            DiagnosticKind::ExpectedType,
            current().line,
            current().column,
            "Expected type"
        );
    }

    if (check(TokenKind::Question)) {

        advance();

        baseType.nullable = true;
    }

    Type result =
        baseType;

    while (check(TokenKind::LBracket)) {

        advance();

        expect(TokenKind::RBracket);

        Type arrayType;

        arrayType.valueType =
            baseType.valueType;

        arrayType.nullable =
            false;

        arrayType.isArray =
            true;

        arrayType.className =
            baseType.className;

        arrayType.genericArguments =
            baseType.genericArguments;

        arrayType.elementType =
            std::make_shared<Type>(
                baseType
            );

        baseType =
            arrayType;

        result =
            baseType;
    }

    return result;
}

std::vector<Type>
Parser::parseTypeArguments() {

    std::vector<Type>
        arguments;

    expect(TokenKind::Less);

    if (check(TokenKind::Greater)) {
        throw CompilerError(
            DiagnosticKind::InvalidGenericArgument,
            current().line,
            current().column,
            "Generic type argument list cannot be empty"
        );
    }

    while (true) {

        arguments.push_back(
            parseType()
        );

        if (!check(TokenKind::Comma)) {
            break;
        }

        advance();
    }

    expect(TokenKind::Greater);

    return arguments;
}

Type Parser::parseReturnType() {
    return parseType();
}

std::string Parser::parseQualifiedName() {

    const Token& pathToken =
        expect(TokenKind::StringLiteral);

    std::string path =
        pathToken.text;

    if (
        path.size() < 2 ||
        path.front() != '"' ||
        path.back() != '"'
    ) {

        throw CompilerError(
            DiagnosticKind::InvalidLiteral,
            pathToken.line,
            pathToken.column,
            "Invalid module path"
        );
    }

    return path.substr(
        1,
        path.size() - 2
    );
}