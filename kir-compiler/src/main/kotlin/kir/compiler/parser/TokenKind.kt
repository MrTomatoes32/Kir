package kir.compiler.parser

enum class TokenKind {
    INT, // Integer: 1, 4
    FLOAT, // Float: 0.1f, 0.4f
    IDENTIFIER, // Identifier
    LET, // let x = 1
    PRINTLN, // println(1), println(0.1, 0.3)

    TRUE, // true
    FALSE, // false

    NOT, // !

    PLUS, // +
    MINUS, // -
    STAR, // *
    SLASH, // /
    PERCENT, // %

    EQ, // =
    EQEQ, // ==
    NEQ, // !=
    LT, // <
    GT, // >
    LTE, // <=
    GTE, // >=

    DOT, // .
    COLON, // :
    COMMA, // ,

    LBRACKET, // [
    RBRACKET, // ]
    LPAREN, // (
    RPAREN, // )
    LBRACE, // {
    RBRACE // }
}