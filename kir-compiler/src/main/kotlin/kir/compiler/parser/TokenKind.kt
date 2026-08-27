package kir.compiler.parser

enum class TokenKind {
    INT, // Integer: 1, 4
    BYTE, // Byte: 1, 127
    FLOAT, // Float: 0.1f, 0.4f
    DOUBLE, // Double: 0.1, 3.14
    LONG, // Long: 1L, 123456789L

    IDENTIFIER, // Identifier

    LET, // let x = 1
    FUN, // fun add(a: int, b: int): int { ... }
    RETURN, // return x
    PRINTLN, // println(1), println(0.1, 0.3)

    TRUE, // true
    FALSE, // false

    NOT, // !

    PLUS, // +
    MINUS, // -
    STAR, // *
    SLASH, // /
    PERCENT, // %

    PLUS_EQ, // +=
    MINUS_EQ, // -=
    STAR_EQ, // *=
    SLASH_EQ, // /=
    PERCENT_EQ, // %=

    AND, // &&
    OR, // ||

    EQ, // =
    EQEQ, // ==
    NEQ, // !=
    LT, // <
    GT, // >
    LTE, // <=
    GTE, // >=

    IF, // if
    ELSE, // else
    WHILE, // while
    FOR, // for
    BREAK, // break
    CONTINUE, // continue

    DOT, // .
    COLON, // :
    COMMA, // ,
    SEMICOLON, // ;

    LBRACKET, // [
    RBRACKET, // ]
    LPAREN, // (
    RPAREN, // )
    LBRACE, // {
    RBRACE // }
}