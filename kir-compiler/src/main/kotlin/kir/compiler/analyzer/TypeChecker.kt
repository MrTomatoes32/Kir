package kir.compiler.analyzer

import kir.compiler.ast.Tree

class TypeChecker {

    private val variables = mutableMapOf<String, Tree.Type>()

    fun check(program: Tree.Program) {
        variables.clear()

        for (statement in program.statements) {
            checkTree(statement)
        }
    }

    private fun checkTree(tree: Tree): Tree.Type? {
        return when (tree) {
            is Tree.Program -> {
                tree.statements.forEach {
                    checkTree(it)
                }
                null
            }

            is Tree.IntLiteral -> {
                Tree.Type.INT
            }

            is Tree.FloatLiteral -> {
                Tree.Type.FLOAT
            }

            is Tree.BooleanLiteral -> {
                Tree.Type.BOOLEAN
            }

            is Tree.Identifier -> {
                variables[tree.name]
                    ?: error(
                        "Variable '${tree.name}' is not declared"
                    )
            }

            is Tree.VariableDeclaration -> {
                checkVariableDeclaration(tree)
                null
            }

            is Tree.Assignment -> {
                checkAssignment(tree)
                null
            }

            is Tree.CompoundAssignment -> {
                checkCompoundAssignment(tree)
                null
            }

            is Tree.Binary -> {
                checkBinary(tree)
            }

            is Tree.Unary -> {
                checkUnary(tree)
            }

            is Tree.Print -> {
                tree.values.forEach {
                    checkTree(it)
                }
                null
            }

            is Tree.Call -> {
                error(
                    "Function calls are not implemented yet: ${tree.name}"
                )
            }
        }
    }

    private fun checkVariableDeclaration(
        declaration: Tree.VariableDeclaration
    ) {
        if (variables.containsKey(declaration.name)) {
            error(
                "Variable '${declaration.name}' is already declared"
            )
        }

        val valueType = checkTree(declaration.value)
            ?: error(
                "Cannot determine type of '${declaration.name}'"
            )

        val finalType = declaration.type ?: valueType

        if (
            declaration.type != null &&
            declaration.type != valueType
        ) {
            error(
                "Type mismatch for variable '${declaration.name}': " +
                    "expected ${declaration.type}, got $valueType"
            )
        }

        variables[declaration.name] = finalType
    }

    private fun checkAssignment(
        assignment: Tree.Assignment
    ) {
        val variableType = variables[assignment.name]
            ?: error(
                "Variable '${assignment.name}' is not declared"
            )

        val valueType = checkTree(assignment.value)
            ?: error(
                "Cannot determine type of assignment"
            )

        if (variableType != valueType) {
            error(
                "Cannot assign $valueType to " +
                    "$variableType variable '${assignment.name}'"
            )
        }
    }

    private fun checkCompoundAssignment(
        assignment: Tree.CompoundAssignment
    ) {
        val variableType = variables[assignment.name]
            ?: error(
                "Variable '${assignment.name}' is not declared"
            )

        val valueType = checkTree(assignment.value)
            ?: error(
                "Cannot determine type of compound assignment"
            )

        if (variableType != valueType) {
            error(
                "Cannot apply ${assignment.operator} to " +
                    "$variableType and $valueType"
            )
        }

        when (assignment.operator) {
            Tree.Operator.ADD_ASSIGN,
            Tree.Operator.SUB_ASSIGN,
            Tree.Operator.MUL_ASSIGN,
            Tree.Operator.DIV_ASSIGN,
            Tree.Operator.MOD_ASSIGN -> {
                checkArithmetic(
                    assignment.operator,
                    variableType
                )
            }

            else -> {
                error(
                    "${assignment.operator} is not a compound assignment operator"
                )
            }
        }
    }

    private fun checkBinary(
        expression: Tree.Binary
    ): Tree.Type {
        val leftType = checkTree(expression.left)
            ?: error("Cannot determine left operand type")

        val rightType = checkTree(expression.right)
            ?: error("Cannot determine right operand type")

        if (leftType != rightType) {
            error(
                "Cannot apply ${expression.operator} to " +
                    "$leftType and $rightType"
            )
        }

        return when (expression.operator) {
            Tree.Operator.ADD,
            Tree.Operator.SUB,
            Tree.Operator.MUL,
            Tree.Operator.DIV,
            Tree.Operator.MOD -> {
                checkArithmetic(
                    expression.operator,
                    leftType
                )
            }

            Tree.Operator.EQ,
            Tree.Operator.NEQ -> {
                Tree.Type.BOOLEAN
            }

            Tree.Operator.LT,
            Tree.Operator.GT,
            Tree.Operator.LTE,
            Tree.Operator.GTE -> {
                if (
                    leftType != Tree.Type.INT &&
                    leftType != Tree.Type.FLOAT
                ) {
                    error(
                        "Operator ${expression.operator} " +
                            "requires INT or FLOAT, got $leftType"
                    )
                }

                Tree.Type.BOOLEAN
            }

            Tree.Operator.AND,
            Tree.Operator.OR -> {
                if (leftType != Tree.Type.BOOLEAN) {
                    error(
                        "Operator ${expression.operator} " +
                            "requires BOOLEAN, got $leftType"
                    )
                }

                Tree.Type.BOOLEAN
            }

            Tree.Operator.ADD_ASSIGN,
            Tree.Operator.SUB_ASSIGN,
            Tree.Operator.MUL_ASSIGN,
            Tree.Operator.DIV_ASSIGN,
            Tree.Operator.MOD_ASSIGN,
            Tree.Operator.NEGATE,
            Tree.Operator.NOT -> {
                error(
                    "${expression.operator} cannot be used " +
                        "as a binary operator"
                )
            }
        }
    }

    private fun checkArithmetic(
        operator: Tree.Operator,
        type: Tree.Type
    ): Tree.Type {
        if (
            type != Tree.Type.INT &&
            type != Tree.Type.FLOAT
        ) {
            error(
                "Operator $operator requires INT or FLOAT, " +
                    "got $type"
            )
        }

        return type
    }

    private fun checkUnary(
        expression: Tree.Unary
    ): Tree.Type {
        val valueType = checkTree(expression.value)
            ?: error(
                "Cannot determine unary operand type"
            )

        return when (expression.operator) {
            Tree.Operator.NEGATE -> {
                if (
                    valueType != Tree.Type.INT &&
                    valueType != Tree.Type.FLOAT
                ) {
                    error(
                        "Operator - requires INT or FLOAT, " +
                            "got $valueType"
                    )
                }

                valueType
            }

            Tree.Operator.NOT -> {
                if (valueType != Tree.Type.BOOLEAN) {
                    error(
                        "Operator ! requires BOOLEAN, " +
                            "got $valueType"
                    )
                }

                Tree.Type.BOOLEAN
            }

            else -> {
                error(
                    "${expression.operator} cannot be used " +
                        "as a unary operator"
                )
            }
        }
    }
}