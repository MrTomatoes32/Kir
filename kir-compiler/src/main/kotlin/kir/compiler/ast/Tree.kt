package kir.compiler.ast

sealed class Tree {

    data class Program(
        val statements: List<Tree>
    ) : Tree()

    data class IntLiteral(
        val value: Int
    ) : Tree()

    data class FloatLiteral(
        val value: Float
    ) : Tree()

    data class BooleanLiteral(
        val value: Boolean
    ) : Tree()

    data class Identifier(
        val name: String
    ) : Tree()

    data class VariableDeclaration(
        val name: String,
        val type: Type?,
        val value: Tree
    ) : Tree()

    data class Assignment(
        val name: String,
        val value: Tree
    ) : Tree()

    data class CompoundAssignment(
        val name: String,
        val operator: Operator,
        val value: Tree
    ) : Tree()

    data class Binary(
        val left: Tree,
        val operator: Operator,
        val right: Tree
    ) : Tree()

    data class Unary(
        val operator: Operator,
        val value: Tree
    ) : Tree()

    data class Call(
        val name: String,
        val arguments: List<Tree>
    ) : Tree()

    data class Print(
        val values: List<Tree>
    ) : Tree()

    enum class Type {
        INT,
        FLOAT,
        BOOLEAN
    }

    enum class Operator {
        ADD,
        SUB,
        MUL,
        DIV,
        MOD,

        ADD_ASSIGN,
        SUB_ASSIGN,
        MUL_ASSIGN,
        DIV_ASSIGN,
        MOD_ASSIGN,

        EQ,
        NEQ,
        LT,
        GT,
        LTE,
        GTE,

        AND,
        OR,

        NEGATE,
        NOT
    }
}