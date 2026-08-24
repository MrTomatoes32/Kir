package kir.compiler.analyzer

import kir.compiler.ast.Tree

class SemanticResolver {

    data class Symbol(
        val name: String,
        val declaration: Tree.VariableDeclaration
    )

    private val symbols = mutableMapOf<String, Symbol>()

    fun resolve(program: Tree.Program): Map<String, Symbol> {
        symbols.clear()

        for (statement in program.statements) {
            resolveTree(statement)
        }

        return symbols.toMap()
    }

    private fun resolveTree(tree: Tree) {
        when (tree) {
            is Tree.Program -> {
                tree.statements.forEach {
                    resolveTree(it)
                }
            }

            is Tree.VariableDeclaration -> {
                resolveVariableDeclaration(tree)
            }

            is Tree.Assignment -> {
                resolveAssignment(tree)
            }

            is Tree.CompoundAssignment -> {
                resolveCompoundAssignment(tree)
            }

            is Tree.Identifier -> {
                resolveIdentifier(tree)
            }

            is Tree.Binary -> {
                resolveTree(tree.left)
                resolveTree(tree.right)
            }

            is Tree.Unary -> {
                resolveTree(tree.value)
            }

            is Tree.Print -> {
                tree.values.forEach {
                    resolveTree(it)
                }
            }

            is Tree.Call -> {
                tree.arguments.forEach {
                    resolveTree(it)
                }
            }

            is Tree.IntLiteral,
            is Tree.FloatLiteral,
            is Tree.BooleanLiteral -> {
            }
        }
    }

    private fun resolveVariableDeclaration(
        declaration: Tree.VariableDeclaration
    ) {
        if (symbols.containsKey(declaration.name)) {
            error(
                "Variable '${declaration.name}' is already declared"
            )
        }

        resolveTree(declaration.value)

        symbols[declaration.name] = Symbol(
            name = declaration.name,
            declaration = declaration
        )
    }

    private fun resolveAssignment(
        assignment: Tree.Assignment
    ) {
        if (!symbols.containsKey(assignment.name)) {
            error(
                "Variable '${assignment.name}' is not declared"
            )
        }

        resolveTree(assignment.value)
    }

    private fun resolveCompoundAssignment(
        assignment: Tree.CompoundAssignment
    ) {
        if (!symbols.containsKey(assignment.name)) {
            error(
                "Variable '${assignment.name}' is not declared"
            )
        }

        resolveTree(assignment.value)
    }

    private fun resolveIdentifier(
        identifier: Tree.Identifier
    ) {
        if (!symbols.containsKey(identifier.name)) {
            error(
                "Variable '${identifier.name}' is not declared"
            )
        }
    }
}