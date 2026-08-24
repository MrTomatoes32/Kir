package kir.compiler.parser

import kir.compiler.ast.Tree

class Parser(
    private val tokens: List<Token>
) {
    private var position = 0

    fun parse(): Tree.Program {
        val statements = mutableListOf<Tree>()

        while (!isAtEnd()) {
            statements += parseStatement()
        }

        return Tree.Program(statements)
    }

    private fun parseStatement(): Tree {
        return when (peek().kind) {
            TokenKind.LET -> parseVariableDeclaration()

            TokenKind.IDENTIFIER -> {
                if (peekNextKind() == TokenKind.EQ) {
                    parseAssignment()
                } else {
                    parseExpression()
                }
            }

            else -> parseExpression()
        }
    }

    private fun parseVariableDeclaration(): Tree {
        expect(TokenKind.LET)

        val name = expect(TokenKind.IDENTIFIER).lexeme

        val type = if (peek().kind == TokenKind.COLON) {
            advance()

            val typeName = expect(TokenKind.IDENTIFIER)

            when (typeName.lexeme) {
                "int" -> Tree.Type.INT
                "float" -> Tree.Type.FLOAT
                "boolean" -> Tree.Type.BOOLEAN

                else -> error(
                    "Unknown type '${typeName.lexeme}' " +
                        "at position ${typeName.position}"
                )
            }
        } else {
            null
        }

        expect(TokenKind.EQ)

        val value = parseExpression()

        return Tree.VariableDeclaration(
            name = name,
            type = type,
            value = value
        )
    }

    private fun parseAssignment(): Tree {
        val name = expect(TokenKind.IDENTIFIER).lexeme

        expect(TokenKind.EQ)

        val value = parseExpression()

        return Tree.Assignment(
            name = name,
            value = value
        )
    }

    private fun parseExpression(): Tree {
        return parseComparison()
    }

    private fun parseComparison(): Tree {
        var expression = parseAddition()

        while (!isAtEnd()) {
            val operator = when (peek().kind) {
                TokenKind.EQEQ -> Tree.Operator.EQ
                TokenKind.NEQ -> Tree.Operator.NEQ
                TokenKind.LT -> Tree.Operator.LT
                TokenKind.GT -> Tree.Operator.GT
                TokenKind.LTE -> Tree.Operator.LTE
                TokenKind.GTE -> Tree.Operator.GTE
                else -> break
            }

            advance()

            val right = parseAddition()

            expression = Tree.Binary(
                left = expression,
                operator = operator,
                right = right
            )
        }

        return expression
    }

    private fun parseAddition(): Tree {
        var expression = parseMultiplication()

        while (!isAtEnd()) {
            val operator = when (peek().kind) {
                TokenKind.PLUS -> Tree.Operator.ADD
                TokenKind.MINUS -> Tree.Operator.SUB
                else -> break
            }

            advance()

            val right = parseMultiplication()

            expression = Tree.Binary(
                left = expression,
                operator = operator,
                right = right
            )
        }

        return expression
    }

    private fun parseMultiplication(): Tree {
        var expression = parseUnary()

        while (!isAtEnd()) {
            val operator = when (peek().kind) {
                TokenKind.STAR -> Tree.Operator.MUL
                TokenKind.SLASH -> Tree.Operator.DIV
                TokenKind.PERCENT -> Tree.Operator.MOD
                else -> break
            }

            advance()

            val right = parseUnary()

            expression = Tree.Binary(
                left = expression,
                operator = operator,
                right = right
            )
        }

        return expression
    }

    private fun parseUnary(): Tree {
        return when (peek().kind) {
            TokenKind.MINUS -> {
                advance()

                Tree.Unary(
                    operator = Tree.Operator.NEGATE,
                    value = parseUnary()
                )
            }

            TokenKind.NOT -> {
                advance()

                Tree.Unary(
                    operator = Tree.Operator.NOT,
                    value = parseUnary()
                )
            }

            else -> parsePrimary()
        }
    }

    private fun parsePrimary(): Tree {
        return when (peek().kind) {
            TokenKind.INT -> {
                val token = advance()

                Tree.IntLiteral(
                    token.lexeme.toInt()
                )
            }

            TokenKind.FLOAT -> {
                val token = advance()

                Tree.FloatLiteral(
                    token.lexeme.removeSuffix("f").toFloat()
                )
            }

            TokenKind.TRUE -> {
                advance()

                Tree.BooleanLiteral(true)
            }

            TokenKind.FALSE -> {
                advance()

                Tree.BooleanLiteral(false)
            }

            TokenKind.IDENTIFIER -> {
                val token = advance()

                Tree.Identifier(
                    token.lexeme
                )
            }

            TokenKind.PRINTLN -> {
                parsePrint()
            }

            TokenKind.LPAREN -> {
                advance()

                val expression = parseExpression()

                expect(TokenKind.RPAREN)

                expression
            }

            else -> {
                error(
                    "Unexpected token '${peek().lexeme}' " +
                        "at position ${peek().position}"
                )
            }
        }
    }

    private fun parsePrint(): Tree {
        advance()

        expect(TokenKind.LPAREN)

        val values = mutableListOf<Tree>()

        if (peek().kind != TokenKind.RPAREN) {
            values += parseExpression()

            while (peek().kind == TokenKind.COMMA) {
                advance()
                values += parseExpression()
            }
        }

        expect(TokenKind.RPAREN)

        return Tree.Print(values)
    }

    private fun expect(kind: TokenKind): Token {
        if (peek().kind != kind) {
            error(
                "Expected $kind, but found '${peek().lexeme}' " +
                    "at position ${peek().position}"
            )
        }

        return advance()
    }

    private fun peekNextKind(): TokenKind? {
        return if (position + 1 < tokens.size) {
            tokens[position + 1].kind
        } else {
            null
        }
    }

    private fun advance(): Token {
        return tokens[position++]
    }

    private fun peek(): Token {
        if (isAtEnd()) {
            error("Unexpected end of input")
        }

        return tokens[position]
    }

    private fun isAtEnd(): Boolean {
        return position >= tokens.size
    }
}