package kir.compiler.parser

class Lexer(
    private val source: String
) {
    private var position = 0

    fun tokenize(): List<Token> {
        val tokens = mutableListOf<Token>()

        while (position < source.length) {
            val start = position

            when (val current = source[position]) {
                ' ', '\t', '\r', '\n' -> {
                    position++
                }

                '#' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '*'
                    ) {
                        position++

                        var closed = false

                        while (position < source.length) {
                            if (
                                source[position] == '*' &&
                                position + 1 < source.length &&
                                source[position + 1] == '#'
                            ) {
                                position += 2
                                closed = true
                                break
                            }

                            position++
                        }

                        if (!closed) {
                            error(
                                "Unterminated multi-line comment " +
                                    "at position $start"
                            )
                        }
                    } else {
                        while (
                            position < source.length &&
                            source[position] != '\n'
                        ) {
                            position++
                        }
                    }
                }

                '+' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.PLUS_EQ,
                            "+=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.PLUS,
                            "+",
                            start
                        )
                    }
                }

                '-' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.MINUS_EQ,
                            "-=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.MINUS,
                            "-",
                            start
                        )
                    }
                }

                '*' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.STAR_EQ,
                            "*=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.STAR,
                            "*",
                            start
                        )
                    }
                }

                '/' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.SLASH_EQ,
                            "/=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.SLASH,
                            "/",
                            start
                        )
                    }
                }

                '%' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.PERCENT_EQ,
                            "%=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.PERCENT,
                            "%",
                            start
                        )
                    }
                }

                '!' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.NEQ,
                            "!=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.NOT,
                            "!",
                            start
                        )
                    }
                }

                '=' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.EQEQ,
                            "==",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.EQ,
                            "=",
                            start
                        )
                    }
                }

                '&' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '&'
                    ) {
                        tokens += Token(
                            TokenKind.AND,
                            "&&",
                            start
                        )
                        position++
                    } else {
                        error(
                            "Unexpected character '&' " +
                                "at position $start"
                        )
                    }
                }

                '|' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '|'
                    ) {
                        tokens += Token(
                            TokenKind.OR,
                            "||",
                            start
                        )
                        position++
                    } else {
                        error(
                            "Unexpected character '|' " +
                                "at position $start"
                        )
                    }
                }

                '<' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.LTE,
                            "<=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.LT,
                            "<",
                            start
                        )
                    }
                }

                '>' -> {
                    position++

                    if (
                        position < source.length &&
                        source[position] == '='
                    ) {
                        tokens += Token(
                            TokenKind.GTE,
                            ">=",
                            start
                        )
                        position++
                    } else {
                        tokens += Token(
                            TokenKind.GT,
                            ">",
                            start
                        )
                    }
                }

                '.' -> {
                    tokens += Token(
                        TokenKind.DOT,
                        current.toString(),
                        start
                    )
                    position++
                }

                ':' -> {
                    tokens += Token(
                        TokenKind.COLON,
                        current.toString(),
                        start
                    )
                    position++
                }

                ',' -> {
                    tokens += Token(
                        TokenKind.COMMA,
                        current.toString(),
                        start
                    )
                    position++
                }

                ';' -> {
                    tokens += Token(
                        TokenKind.SEMICOLON,
                        current.toString(),
                        start
                    )
                    position++
                }

                '[' -> {
                    tokens += Token(
                        TokenKind.LBRACKET,
                        current.toString(),
                        start
                    )
                    position++
                }

                ']' -> {
                    tokens += Token(
                        TokenKind.RBRACKET,
                        current.toString(),
                        start
                    )
                    position++
                }

                '(' -> {
                    tokens += Token(
                        TokenKind.LPAREN,
                        current.toString(),
                        start
                    )
                    position++
                }

                ')' -> {
                    tokens += Token(
                        TokenKind.RPAREN,
                        current.toString(),
                        start
                    )
                    position++
                }

                '{' -> {
                    tokens += Token(
                        TokenKind.LBRACE,
                        current.toString(),
                        start
                    )
                    position++
                }

                '}' -> {
                    tokens += Token(
                        TokenKind.RBRACE,
                        current.toString(),
                        start
                    )
                    position++
                }

                in '0'..'9' -> {
                    tokens += readNumber()
                }

                else -> {
                    if (
                        current.isLetter() ||
                        current == '_'
                    ) {
                        tokens += readIdentifier()
                    } else {
                        error(
                            "Unexpected character '$current' " +
                                "at position $position"
                        )
                    }
                }
            }
        }

        return tokens
    }

    private fun readNumber(): Token {
        val start = position
        var hasDot = false

        while (position < source.length) {
            when {
                source[position].isDigit() -> {
                    position++
                }

                source[position] == '.' && !hasDot -> {
                    hasDot = true
                    position++
                }

                else -> break
            }
        }

        val lexeme: String
        val kind: TokenKind

        if (hasDot) {
            if (
                position < source.length &&
                source[position] == 'f'
            ) {
                position++

                lexeme = source.substring(
                    start,
                    position
                )

                kind = TokenKind.FLOAT
            } else {
                lexeme = source.substring(
                    start,
                    position
                )

                kind = TokenKind.DOUBLE
            }
        } else if (
            position < source.length &&
            source[position] == 'L'
        ) {
            position++

            lexeme = source.substring(
                start,
                position
            )

            kind = TokenKind.LONG
        } else {
            lexeme = source.substring(
                start,
                position
            )

            kind = TokenKind.INT
        }

        return Token(
            kind = kind,
            lexeme = lexeme,
            position = start
        )
    }

    private fun readIdentifier(): Token {
        val start = position

        while (position < source.length) {
            val current = source[position]

            if (
                current.isLetterOrDigit() ||
                current == '_'
            ) {
                position++
            } else {
                break
            }
        }

        val lexeme = source.substring(
            start,
            position
        )

        val kind = when (lexeme) {
            "let" -> TokenKind.LET
            "fun" -> TokenKind.FUN
            "return" -> TokenKind.RETURN
            "byte" -> TokenKind.BYTE
            "true" -> TokenKind.TRUE
            "false" -> TokenKind.FALSE
            "println" -> TokenKind.PRINTLN
            "if" -> TokenKind.IF
            "else" -> TokenKind.ELSE
            "while" -> TokenKind.WHILE
            "for" -> TokenKind.FOR
            "break" -> TokenKind.BREAK
            "continue" -> TokenKind.CONTINUE
            else -> TokenKind.IDENTIFIER
        }

        return Token(
            kind = kind,
            lexeme = lexeme,
            position = start
        )
    }
}