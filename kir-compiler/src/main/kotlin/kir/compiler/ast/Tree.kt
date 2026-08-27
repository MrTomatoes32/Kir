package kir.compiler.ast

sealed class Tree {

    data class Program(
        val statements: List<Tree>
    ) : Tree()

    data class IntLiteral(
        val value: Int
    ) : Tree()

    data class ByteLiteral(
        val value: Byte
    ) : Tree()

    data class FloatLiteral(
        val value: Float
    ) : Tree()

    data class DoubleLiteral(
        val value: Double
    ) : Tree()

    data class LongLiteral(
        val value: Long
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

    data class If(
        val condition: Tree,
        val thenBranch: List<Tree>,
        val elseBranch: Tree?
    ) : Tree()

    data class While(
        val condition: Tree,
        val body: List<Tree>
    ) : Tree()

    data class For(
        val initialization: Tree?,
        val condition: Tree,
        val update: Tree?,
        val body: List<Tree>
    ) : Tree()

    data object Break : Tree()

    data object Continue : Tree()

    data class Function(
        val name: String,
        val parameters: List<Parameter>,
        val returnType: Type?,
        val body: List<Tree>
    ) : Tree()

    data class Parameter(
        val name: String,
        val type: Type
    )

    data class Return(
        val value: Tree?
    ) : Tree()

    data class Call(
        val name: String,
        val arguments: List<Tree>
    ) : Tree()

    data class Print(
        val values: List<Tree>
    ) : Tree()

    enum class Type {
        BYTE,
        INT,
        FLOAT,
        DOUBLE,
        LONG,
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