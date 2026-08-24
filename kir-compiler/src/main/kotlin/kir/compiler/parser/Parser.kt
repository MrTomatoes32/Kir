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
                when (peekNextKind()) {
                    TokenKind.EQ -> parseAssignment()

                    TokenKind.PLUS_EQ,
                    TokenKind.MINUS_EQ,
                    TokenKind.STAR_EQ,
                    TokenKind.SLASH_EQ,
                    TokenKind.PERCENT_EQ -> parseCompoundAssignment()

                    else -> parseExpression()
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

    private fun parseCompoundAssignment(): Tree {
        val name = expect(TokenKind.IDENTIFIER).lexeme

        val operator = when (peek().kind) {
            TokenKind.PLUS_EQ -> Tree.Operator.ADD_ASSIGN
            TokenKind.MINUS_EQ -> Tree.Operator.SUB_ASSIGN
            TokenKind.STAR_EQ -> Tree.Operator.MUL_ASSIGN
            TokenKind.SLASH_EQ -> Tree.Operator.DIV_ASSIGN
            TokenKind.PERCENT_EQ -> Tree.Operator.MOD_ASSIGN

            else -> error(
                "Expected compound assignment operator"
            )
        }

        advance()

        val value = parseExpression()

        return Tree.CompoundAssignment(
            name = name,
            operator = operator,
            value = value
        )
    }

    private fun parseExpression(): Tree {
        return parseLogicalOr()
    }

    private fun parseLogicalOr(): Tree {
        var expression = parseLogicalAnd()

        while (!isAtEnd()) {
            if (peek().kind != TokenKind.OR) {
                break
            }

            advance()

            val right = parseLogicalAnd()

            expression = Tree.Binary(
                left = expression,
                operator = Tree.Operator.OR,
                right = right
            )
        }

        return expression
    }

    private fun parseLogicalAnd(): Tree {
        var expression = parseComparison()

        while (!isAtEnd()) {
            if (peek().kind != TokenKind.AND) {
                break
            }

            advance()

            val right = parseComparison()

            expression = Tree.Binary(
                left = expression,
                operator = Tree.Operator.AND,
                right = right
            )
        }

        return expression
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