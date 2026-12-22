#include "lexer.hpp"
#include "error.hpp"

#include <cctype>
#include <stdexcept>
#include <string>

Lexer::Lexer(const std::string& source)
    : source(source) {
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;

    while (position < source.size()) {
        char current = source[position];

        if (std::isspace(
                static_cast<unsigned char>(current))) {

            if (current == '\n') {
                ++line;
                column = 1;
            }
            else {
                ++column;
            }

            ++position;
            continue;
        }

        if (current == '#') {
            if (
                position + 1 < source.size() &&
                source[position + 1] == '*'
            ) {
                const int startLine = line;
                const int startColumn = column;

                position += 2;
                column += 2;

                bool closed = false;

                while (position < source.size()) {
                    if (
                        position + 1 < source.size() &&
                        source[position] == '*' &&
                        source[position + 1] == '#'
                    ) {
                        position += 2;
                        column += 2;
                        closed = true;
                        break;
                    }

                    if (source[position] == '\n') {
                        ++position;
                        ++line;
                        column = 1;
                        continue;
                    }

                    ++position;
                    ++column;
                }

                if (!closed) {
                    throw std::runtime_error(
                        "Unterminated comment at line " +
                        std::to_string(startLine) +
                        ", column " +
                        std::to_string(startColumn)
                    );
                }

                continue;
            }

            ++position;
            ++column;

            while (
                position < source.size() &&
                source[position] != '\n'
            ) {
                ++position;
                ++column;
            }

            continue;
        }

        if (std::isdigit(
                static_cast<unsigned char>(current))) {

            const std::size_t start = position;
            const int startColumn = column;

            bool isFloat = false;
            int base = 10;

            const auto consumeIntegerSuffix = [this]() -> bool {
                static constexpr const char* suffixes[] = {
                    "usi",
                    "si",
                    "ul",
                    "us",
                    "ub",
                    "s",
                    "u",
                    "l",
                    "b"
                };

                for (const char* suffix : suffixes) {
                    const std::string value = suffix;

                    if (
                        source.compare(
                            position,
                            value.size(),
                            value
                        ) == 0
                    ) {
                        position += value.size();
                        column += static_cast<int>(
                            value.size()
                        );

                        return true;
                    }
                }

                return false;
            };

            const bool prefixed =
                current == '0' &&
                position + 1 < source.size() &&
                (
                    source[position + 1] == 'x' ||
                    source[position + 1] == 'X' ||
                    source[position + 1] == 'b' ||
                    source[position + 1] == 'B' ||
                    source[position + 1] == 'o' ||
                    source[position + 1] == 'O'
                );

            if (prefixed) {
                const char prefix =
                    source[position + 1];

                if (
                    prefix == 'x' ||
                    prefix == 'X'
                ) {
                    base = 16;
                }
                else if (
                    prefix == 'b' ||
                    prefix == 'B'
                ) {
                    base = 2;
                }
                else {
                    base = 8;
                }

                position += 2;
                column += 2;

                bool hasDigit = false;
                bool previousWasDigit = false;

                while (position < source.size()) {
                    const char character =
                        source[position];

                    bool validDigit = false;

                    if (base == 16) {
                        validDigit =
                            std::isxdigit(
                                static_cast<unsigned char>(
                                    character
                                )
                            );
                    }
                    else if (base == 8) {
                        validDigit =
                            character >= '0' &&
                            character <= '7';
                    }
                    else {
                        validDigit =
                            character == '0' ||
                            character == '1';
                    }

                    if (validDigit) {
                        hasDigit = true;
                        previousWasDigit = true;

                        ++position;
                        ++column;

                        continue;
                    }

                    if (character == '_') {
                        if (
                            !previousWasDigit ||
                            position + 1 >= source.size()
                        ) {
                            throw std::runtime_error(
                                "Invalid numeric literal at line " +
                                std::to_string(line) +
                                ", column " +
                                std::to_string(column)
                            );
                        }

                        const char next =
                            source[position + 1];

                        bool nextIsDigit = false;

                        if (base == 16) {
                            nextIsDigit =
                                std::isxdigit(
                                    static_cast<unsigned char>(
                                        next
                                    )
                                );
                        }
                        else if (base == 8) {
                            nextIsDigit =
                                next >= '0' &&
                                next <= '7';
                        }
                        else {
                            nextIsDigit =
                                next == '0' ||
                                next == '1';
                        }

                        if (!nextIsDigit) {
                            throw std::runtime_error(
                                "Invalid numeric literal at line " +
                                std::to_string(line) +
                                ", column " +
                                std::to_string(column)
                            );
                        }

                        previousWasDigit = false;

                        ++position;
                        ++column;

                        continue;
                    }

                    break;
                }

                if (!hasDigit) {
                    throw std::runtime_error(
                        "Invalid numeric literal at line " +
                        std::to_string(line) +
                        ", column " +
                        std::to_string(startColumn)
                    );
                }

                consumeIntegerSuffix();

                if (
                    position < source.size() &&
                    (
                        std::isalnum(
                            static_cast<unsigned char>(
                                source[position]
                            )
                        ) ||
                        source[position] == '_'
                    )
                ) {
                    throw std::runtime_error(
                        "Invalid numeric literal at line " +
                        std::to_string(line) +
                        ", column " +
                        std::to_string(startColumn)
                    );
                }

                tokens.push_back({
                    TokenKind::IntegerLiteral,
                    source.substr(
                        start,
                        position - start
                    ),
                    line,
                    startColumn
                });

                continue;
            }

            bool previousWasDigit = false;

            while (position < source.size()) {
                const char character =
                    source[position];

                if (
                    std::isdigit(
                        static_cast<unsigned char>(
                            character
                        )
                    )
                ) {
                    previousWasDigit = true;

                    ++position;
                    ++column;

                    continue;
                }

                if (character == '_') {
                    if (
                        !previousWasDigit ||
                        position + 1 >= source.size() ||
                        !std::isdigit(
                            static_cast<unsigned char>(
                                source[position + 1]
                            )
                        )
                    ) {
                        throw std::runtime_error(
                            "Invalid numeric literal at line " +
                            std::to_string(line) +
                            ", column " +
                            std::to_string(column)
                        );
                    }

                    previousWasDigit = false;

                    ++position;
                    ++column;

                    continue;
                }

                break;
            }

            if (
                position < source.size() &&
                source[position] == '.' &&
                position + 1 < source.size() &&
                source[position + 1] != '.' &&
                (
                    std::isdigit(
                        static_cast<unsigned char>(
                            source[position + 1]
                        )
                    ) ||
                    source[position + 1] == '_'
                )
            ) {
                if (source[position + 1] == '_') {
                    throw std::runtime_error(
                        "Invalid numeric literal at line " +
                        std::to_string(line) +
                        ", column " +
                        std::to_string(column)
                    );
                }

                isFloat = true;

                ++position;
                ++column;

                previousWasDigit = false;

                while (position < source.size()) {
                    const char character =
                        source[position];

                    if (
                        std::isdigit(
                            static_cast<unsigned char>(
                                character
                            )
                        )
                    ) {
                        previousWasDigit = true;

                        ++position;
                        ++column;

                        continue;
                    }

                    if (character == '_') {
                        if (
                            !previousWasDigit ||
                            position + 1 >= source.size() ||
                            !std::isdigit(
                                static_cast<unsigned char>(
                            source[position + 1]
                                )
                            )
                        ) {
                            throw std::runtime_error(
                                "Invalid numeric literal at line " +
                                std::to_string(line) +
                                ", column " +
                                std::to_string(column)
                            );
                        }

                        previousWasDigit = false;

                        ++position;
                        ++column;

                        continue;
                    }

                    break;
                }
            }

            if (
                position < source.size() &&
                source[position] == 'f'
            ) {
                isFloat = true;

                ++position;
                ++column;
            }
            else if (!isFloat) {
                consumeIntegerSuffix();
            }

            if (
                position < source.size() &&
                (
                    std::isalpha(
                        static_cast<unsigned char>(
                            source[position]
                        )
                    ) ||
                    source[position] == '_'
                )
            ) {
                throw std::runtime_error(
                    "Invalid numeric literal at line " +
                    std::to_string(line) +
                    ", column " +
                    std::to_string(startColumn)
                );
            }

            tokens.push_back({
                isFloat
                    ? TokenKind::FloatLiteral
                    : TokenKind::IntegerLiteral,
                source.substr(
                    start,
                    position - start
                ),
                line,
                startColumn
            });

            continue;
        }

        if (std::isalpha(
                static_cast<unsigned char>(current)) ||
            current == '_') {

            std::size_t start = position;
            int startColumn = column;

            while (position < source.size() &&
                   (std::isalnum(
                       static_cast<unsigned char>(
                           source[position])) ||
                    source[position] == '_')) {

                ++position;
                ++column;
            }

            std::string text =
                source.substr(
                    start,
                    position - start
                );

            TokenKind kind =
                TokenKind::Identifier;

            if (text == "let") {
                kind = TokenKind::Let;
            }
            else if (text == "const") {
                kind = TokenKind::Const;
            }
            else if (text == "pkg") {
                kind = TokenKind::Pkg;
            }
            else if (text == "imp") {
                kind = TokenKind::Imp;
            }
            else if (text == "pub") {
                kind = TokenKind::Pub;
            }
            else if (text == "extern") {
                kind = TokenKind::Extern;
            }
            else if (text == "fun") {
                kind = TokenKind::Fun;
            }
            else if (text == "async") {
                kind = TokenKind::Async;
            }
            else if (text == "await") {
                kind = TokenKind::Await;
            }
            else if (text == "return") {
                kind = TokenKind::Return;
            }
            else if (text == "throw") {
                kind = TokenKind::Throw;
            }
            else if (text == "try") {
                kind = TokenKind::Try;
            }
            else if (text == "catch") {
                kind = TokenKind::Catch;
            }
            else if (text == "finally") {
                kind = TokenKind::Finally;
            }
            else if (text == "class") {
                kind = TokenKind::Class;
            }
            else if (text == "enum") {
                kind = TokenKind::Enum;
            }
            else if (text == "type") {
                kind = TokenKind::Type;
            }
            else if (text == "new") {
                kind = TokenKind::New;
            }
            else if (text == "this") {
                kind = TokenKind::This;
            }
            else if (text == "byte") {
                kind = TokenKind::Byte;
            }
            else if (text == "ubyte") {
                kind = TokenKind::UByte;
            }
            else if (text == "short") {
                kind = TokenKind::Short;
            }
            else if (text == "ushort") {
                kind = TokenKind::UShort;
            }
            else if (text == "int") {
                kind = TokenKind::Int;
            }
            else if (text == "uint") {
                kind = TokenKind::UInt;
            }
            else if (text == "long") {
                kind = TokenKind::Long;
            }
            else if (text == "ulong") {
                kind = TokenKind::ULong;
            }
            else if (text == "size") {
                kind = TokenKind::Size;
            }
            else if (text == "usize") {
                kind = TokenKind::USize;
            }
            else if (text == "float") {
                kind = TokenKind::Float;
            }
            else if (text == "string") {
                kind = TokenKind::String;
            }
            else if (text == "bool") {
                kind = TokenKind::Bool;
            }
            else if (text == "char") {
                kind = TokenKind::Char;
            }
            else if (text == "null") {
                kind = TokenKind::Null;
            }
            else if (text == "true") {
                kind = TokenKind::True;
            }
            else if (text == "false") {
                kind = TokenKind::False;
            }
            else if (text == "if") {
                kind = TokenKind::If;
            }
            else if (text == "else") {
                kind = TokenKind::Else;
            }
            else if (text == "while") {
                kind = TokenKind::While;
            }
            else if (text == "for") {
                kind = TokenKind::For;
            }
            else if (text == "is") {
                kind = TokenKind::Is;
            }
            else if (text == "in") {
                kind = TokenKind::In;
            }
            else if (text == "break") {
                kind = TokenKind::Break;
            }
            else if (text == "continue") {
                kind = TokenKind::Continue;
            }

            tokens.push_back({
                kind,
                text,
                line,
                startColumn
            });

            continue;
        }

        if (current == '"') {
            const std::size_t start = position;
            const int startLine = line;
            const int startColumn = column;

            const bool isTriple =
                position + 2 < source.size() &&
                source[position + 1] == '"' &&
                source[position + 2] == '"';

            const std::size_t delimiterSize =
                isTriple ? 3 : 1;

            position += delimiterSize;
            column += static_cast<int>(delimiterSize);

            bool closed = false;

            while (position < source.size()) {
                if (isTriple) {
                    if (
                        position + 2 < source.size() &&
                        source[position] == '"' &&
                        source[position + 1] == '"' &&
                        source[position + 2] == '"'
                    ) {
                        closed = true;
                        break;
                    }
                }
                else if (source[position] == '"') {
                    closed = true;
                    break;
                }

                if (source[position] == '\\') {
                    ++position;
                    ++column;

                    if (position >= source.size()) {
                        break;
                    }

                    if (source[position] == '\n') {
                        ++position;
                        ++line;
                        column = 1;
                    }
                    else {
                        ++position;
                        ++column;
                    }

                    continue;
                }

                if (source[position] == '\n') {
                    ++position;
                    ++line;
                    column = 1;
                }
                else {
                    ++position;
                    ++column;
                }
            }

            if (!closed) {
                throw std::runtime_error(
                    "Unterminated string literal at line " +
                    std::to_string(startLine) +
                    ", column " +
                    std::to_string(startColumn)
                );
            }

            const std::size_t contentStart =
                start + delimiterSize;

            const std::size_t contentLength =
                position - contentStart;

            std::string value =
                source.substr(
                    contentStart,
                    contentLength
                );

            position += delimiterSize;
            column += static_cast<int>(delimiterSize);

            if (isTriple) {
                if (value.starts_with("\r\n")) {
                    value.erase(0, 2);
                }
                else if (value.starts_with("\n")) {
                    value.erase(0, 1);
                }

                if (value.ends_with("\r\n")) {
                    value.erase(value.size() - 2);
                }
                else if (value.ends_with("\n")) {
                    value.pop_back();
                }

                value = "\"" + value + "\"";
            }
            else {
                value = source.substr(
                    start,
                    position - start
                );
            }

            tokens.push_back({
                TokenKind::StringLiteral,
                value,
                startLine,
                startColumn
            });

            continue;
        }

        if (current == '\'') {
            std::size_t start = position;
            int startColumn = column;

            ++position;
            ++column;

            while (position < source.size() &&
                   source[position] != '\'') {

                if (source[position] == '\\' &&
                    position + 1 < source.size()) {

                    ++position;
                    ++column;
                }

                ++position;
                ++column;
            }

            if (position < source.size()) {
                ++position;
                ++column;
            }

            tokens.push_back({
                TokenKind::CharLiteral,
                source.substr(
                    start,
                    position - start
                ),
                line,
                startColumn
            });

            continue;
        }

        if (position + 2 < source.size()) {
            const char next =
                source[position + 1];

            const char nextNext =
                source[position + 2];

            if (current == '<' &&
                next == '<' &&
                nextNext == '=') {

                tokens.push_back({
                    TokenKind::ShiftLeftEq,
                    "<<=",
                    line,
                    column
                });

                position += 3;
                column += 3;
                continue;
            }

            if (current == '>' &&
                next == '>' &&
                nextNext == '=') {

                tokens.push_back({
                    TokenKind::ShiftRightEq,
                    ">>=",
                    line,
                    column
                });

                position += 3;
                column += 3;
                continue;
            }

            if (current == '.' &&
                next == '.' &&
            nextNext == '.') {

                tokens.push_back({
                    TokenKind::Ellipsis,
                    "...",
                    line,
                    column
                });

                position += 3;
                column += 3;
                continue;
            }
        }

        if (position + 1 < source.size()) {
            const char next =
                source[position + 1];

            if (current == '+' &&
                next == '+') {

                tokens.push_back({
                    TokenKind::PlusPlus,
                    "++",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '-' &&
                next == '-') {

                tokens.push_back({
                    TokenKind::MinusMinus,
                    "--",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '=' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::EqEq,
                    "==",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '!' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::NotEq,
                    "!=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '<' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::LessEq,
                    "<=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '>' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::GreaterEq,
                    ">=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '<' &&
                next == '<') {

                tokens.push_back({
                    TokenKind::ShiftLeft,
                    "<<",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '>' &&
                next == '>') {

                tokens.push_back({
                    TokenKind::ShiftRight,
                    ">>",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '+' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::PlusEq,
                    "+=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '-' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::MinusEq,
                    "-=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '*' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::StarEq,
                    "*=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '/' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::SlashEq,
                    "/=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '%' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::PercentEq,
                    "%=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '&' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::BitAndEq,
                    "&=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '^' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::BitXorEq,
                    "^=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '|' &&
                next == '=') {

                tokens.push_back({
                    TokenKind::BitOrEq,
                    "|=",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '&' &&
                next == '&') {

                tokens.push_back({
                    TokenKind::AndAnd,
                    "&&",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '|' &&
                next == '|') {

                tokens.push_back({
                    TokenKind::OrOr,
                    "||",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }

            if (current == '.' &&
                next == '.') {

                tokens.push_back({
                    TokenKind::Range,
                    "..",
                    line,
                    column
                });

                position += 2;
                column += 2;
                continue;
            }
        }

        switch (current) {
            case '(':
                tokens.push_back({
                    TokenKind::LParen,
                    "(",
                    line,
                    column
                });
                break;

            case ')':
                tokens.push_back({
                    TokenKind::RParen,
                    ")",
                    line,
                    column
                });
                break;

            case '[':
                tokens.push_back({
                    TokenKind::LBracket,
                    "[",
                    line,
                    column
                });
                break;

            case ']':
                tokens.push_back({
                    TokenKind::RBracket,
                    "]",
                    line,
                    column
                });
                break;

            case '{':
                tokens.push_back({
                    TokenKind::LBrace,
                    "{",
                    line,
                    column
                });
                break;

            case '}':
                tokens.push_back({
                    TokenKind::RBrace,
                    "}",
                    line,
                    column
                });
                break;

            case ',':
                tokens.push_back({
                    TokenKind::Comma,
                    ",",
                    line,
                    column
                });
                break;

            case '.':
                tokens.push_back({
                    TokenKind::Dot,
                    ".",
                    line,
                    column
                });
                break;

            case ':':
                tokens.push_back({
                    TokenKind::Colon,
                    ":",
                    line,
                    column
                });
                break;

            case '?':
                tokens.push_back({
                    TokenKind::Question,
                    "?",
                    line,
                    column
                });
                break;

            case '=':
                tokens.push_back({
                    TokenKind::Eq,
                    "=",
                    line,
                    column
                });
                break;

            case '!':
                tokens.push_back({
                    TokenKind::Not,
                    "!",
                    line,
                    column
                });
                break;

            case '<':
                tokens.push_back({
                    TokenKind::Less,
                    "<",
                    line,
                    column
                });
                break;

            case '>':
                tokens.push_back({
                    TokenKind::Greater,
                    ">",
                    line,
                    column
                });
                break;

            case '+':
                tokens.push_back({
                    TokenKind::Plus,
                    "+",
                    line,
                    column
                });
                break;

            case '-':
                tokens.push_back({
                    TokenKind::Minus,
                    "-",
                    line,
                    column
                });
                break;

            case '*':
                tokens.push_back({
                    TokenKind::Star,
                    "*",
                    line,
                    column
                });
                break;

            case '/':
                tokens.push_back({
                    TokenKind::Slash,
                    "/",
                    line,
                    column
                });
                break;

            case '%':
                tokens.push_back({
                    TokenKind::Percent,
                    "%",
                    line,
                    column
                });
                break;

            case '&':
                tokens.push_back({
                    TokenKind::Ampersand,
                    "&",
                    line,
                    column
                });
                break;

            case '^':
                tokens.push_back({
                    TokenKind::Caret,
                    "^",
                    line,
                    column
                });
                break;

            case '|':
                tokens.push_back({
                    TokenKind::Pipe,
                    "|",
                    line,
                    column
                });
                break;

            case '~':
                tokens.push_back({
                    TokenKind::Tilde,
                    "~",
                    line,
                    column
                });
                break;

            default:
                throw CompilerError(
                    DiagnosticKind::InvalidSyntax,
                    line,
                    column,
                    "Unexpected character: '" +
                    std::string(1, current) +
                    "'"
                );
        }

        ++position;
        ++column;
    }

    return tokens;
}