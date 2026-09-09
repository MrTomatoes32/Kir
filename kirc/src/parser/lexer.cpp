#include "lexer.hpp"

#include <cctype>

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

        if (std::isdigit(
                static_cast<unsigned char>(current))) {

            std::size_t start = position;
            int startColumn = column;
            bool isFloat = false;

            while (position < source.size() &&
                   std::isdigit(
                       static_cast<unsigned char>(
                           source[position]))) {

                ++position;
                ++column;
            }

            if (position < source.size() &&
                source[position] == '.' &&
                position + 1 < source.size() &&
                source[position + 1] != '.' &&
                std::isdigit(
                    static_cast<unsigned char>(
                        source[position + 1]))) {

                isFloat = true;

                ++position;
                ++column;

                while (position < source.size() &&
                       std::isdigit(
                           static_cast<unsigned char>(
                               source[position]))) {

                    ++position;
                    ++column;
                }
            }

            if (isFloat &&
                position < source.size() &&
                source[position] == 'f') {

                ++position;
                ++column;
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
            else if (text == "pkg") {
                kind = TokenKind::Pkg;
            }
            else if (text == "imp") {
                kind = TokenKind::Imp;
            }
            else if (text == "pub") {
                kind = TokenKind::Pub;
            }
            else if (text == "fun") {
                kind = TokenKind::Fun;
            }
            else if (text == "return") {
                kind = TokenKind::Return;
            }
            else if (text == "class") {
                kind = TokenKind::Class;
            }
            else if (text == "enum") {
                kind = TokenKind::Enum;
            }
            else if (text == "new") {
                kind = TokenKind::New;
            }
            else if (text == "this") {
                kind = TokenKind::This;
            }
            else if (text == "int") {
                kind = TokenKind::Int;
            }
            else if (text == "float") {
                kind = TokenKind::Float;
            }
            else if (text == "byte") {
                kind = TokenKind::Byte;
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
            else if (text == "println") {
                kind = TokenKind::Println;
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
            std::size_t start = position;
            int startColumn = column;

            ++position;
            ++column;

            while (position < source.size() &&
                   source[position] != '"') {

                ++position;
                ++column;
            }

            if (position < source.size()) {
                ++position;
                ++column;
            }

            tokens.push_back({
                TokenKind::StringLiteral,
                source.substr(
                    start,
                    position - start
                ),
                line,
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
        }

        if (position + 1 < source.size()) {
            const char next =
                source[position + 1];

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
                ++position;
                ++column;
                continue;
        }

        ++position;
        ++column;
    }

    return tokens;
}