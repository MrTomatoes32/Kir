package kir.compiler.analyzer

import kir.compiler.ast.Tree

class SemanticResolver {

    data class Symbol(
        val name: String,
        val declaration: Tree.VariableDeclaration
    )

    data class FunctionSymbol(
        val name: String,
        val declaration: Tree.Function
    )

    private val symbols = mutableMapOf<String, Symbol>()
    private val functions = mutableMapOf<String, FunctionSymbol>()

    private var loopDepth = 0
    private var functionDepth = 0

    fun resolve(
        program: Tree.Program
    ): Map<String, Symbol> {
        symbols.clear()
        functions.clear()
        loopDepth = 0
        functionDepth = 0

        for (statement in program.statements) {
            if (statement is Tree.Function) {
                resolveFunctionDeclaration(statement)
            }
        }

        for (statement in program.statements) {
            resolveTree(statement)
        }

        return symbols.toMap()
    }

    private fun resolveTree(
        tree: Tree
    ) {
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

            is Tree.If -> {
                resolveIf(tree)
            }

            is Tree.While -> {
                resolveWhile(tree)
            }

            is Tree.For -> {
                resolveFor(tree)
            }

            is Tree.Break -> {
                if (loopDepth == 0) {
                    error(
                        "break can only be used inside a loop"
                    )
                }
            }

            is Tree.Continue -> {
                if (loopDepth == 0) {
                    error(
                        "continue can only be used inside a loop"
                    )
                }
            }

            is Tree.Function -> {
                resolveFunction(tree)
            }

            is Tree.Return -> {
                if (functionDepth == 0) {
                    error(
                        "return can only be used inside a function"
                    )
                }

                tree.value?.let {
                    resolveTree(it)
                }
            }

            is Tree.Call -> {
                resolveCall(tree)
            }

            is Tree.Print -> {
                tree.values.forEach {
                    resolveTree(it)
                }
            }

            is Tree.ByteLiteral,
            is Tree.IntLiteral,
            is Tree.LongLiteral,
            is Tree.FloatLiteral,
            is Tree.DoubleLiteral,
            is Tree.BooleanLiteral -> {
            }
        }
    }

    private fun resolveFunctionDeclaration(
        declaration: Tree.Function
    ) {
        if (functions.containsKey(declaration.name)) {
            error(
                "Function '${declaration.name}' is already declared"
            )
        }

        val duplicateParameter =
            declaration.parameters
                .groupingBy { it.name }
                .eachCount()
                .filterValues { it > 1 }
                .keys
                .firstOrNull()

        if (duplicateParameter != null) {
            error(
                "Parameter '$duplicateParameter' is already declared " +
                    "in function '${declaration.name}'"
            )
        }

        functions[declaration.name] = FunctionSymbol(
            name = declaration.name,
            declaration = declaration
        )
    }

    private fun resolveFunction(
        function: Tree.Function
    ) {
        val previousSymbols =
            symbols.toMutableMap()

        val previousLoopDepth =
            loopDepth

        val previousFunctionDepth =
            functionDepth

        symbols.clear()

        loopDepth = 0
        functionDepth++

        val parameters =
            mutableSetOf<String>()

        for (parameter in function.parameters) {
            if (!parameters.add(parameter.name)) {
                error(
                    "Parameter '${parameter.name}' is already declared " +
                        "in function '${function.name}'"
                )
            }
        }

        for (statement in function.body) {
            resolveFunctionTree(
                statement,
                parameters
            )
        }

        symbols.clear()
        symbols.putAll(previousSymbols)

        loopDepth =
            previousLoopDepth

        functionDepth =
            previousFunctionDepth
    }

    private fun resolveFunctionTree(
        tree: Tree,
        parameters: Set<String>
    ) {
        when (tree) {
            is Tree.Program -> {
                tree.statements.forEach {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }
            }

            is Tree.VariableDeclaration -> {
                if (parameters.contains(tree.name)) {
                    error(
                        "Variable '${tree.name}' conflicts with " +
                            "function parameter"
                    )
                }

                if (symbols.containsKey(tree.name)) {
                    error(
                        "Variable '${tree.name}' is already declared"
                    )
                }

                resolveFunctionTree(
                    tree.value,
                    parameters
                )

                symbols[tree.name] =
                    Symbol(
                        name = tree.name,
                        declaration = tree
                    )
            }

            is Tree.Assignment -> {
                if (
                    !parameters.contains(tree.name) &&
                    !symbols.containsKey(tree.name)
                ) {
                    error(
                        "Variable '${tree.name}' is not declared"
                    )
                }

                resolveFunctionTree(
                    tree.value,
                    parameters
                )
            }

            is Tree.CompoundAssignment -> {
                if (
                    !parameters.contains(tree.name) &&
                    !symbols.containsKey(tree.name)
                ) {
                    error(
                        "Variable '${tree.name}' is not declared"
                    )
                }

                resolveFunctionTree(
                    tree.value,
                    parameters
                )
            }

            is Tree.Identifier -> {
                if (
                    !parameters.contains(tree.name) &&
                    !symbols.containsKey(tree.name)
                ) {
                    error(
                        "Variable '${tree.name}' is not declared"
                    )
                }
            }

            is Tree.Binary -> {
                resolveFunctionTree(
                    tree.left,
                    parameters
                )

                resolveFunctionTree(
                    tree.right,
                    parameters
                )
            }

            is Tree.Unary -> {
                resolveFunctionTree(
                    tree.value,
                    parameters
                )
            }

            is Tree.If -> {
                resolveFunctionTree(
                    tree.condition,
                    parameters
                )

                tree.thenBranch.forEach {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }

                tree.elseBranch?.let {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }
            }

            is Tree.While -> {
                resolveFunctionTree(
                    tree.condition,
                    parameters
                )

                loopDepth++

                tree.body.forEach {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }

                loopDepth--
            }

            is Tree.For -> {
                tree.initialization?.let {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }

                resolveFunctionTree(
                    tree.condition,
                    parameters
                )

                loopDepth++

                tree.body.forEach {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }

                loopDepth--

                tree.update?.let {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }
            }

            is Tree.Break -> {
                if (loopDepth == 0) {
                    error(
                        "break can only be used inside a loop"
                    )
                }
            }

            is Tree.Continue -> {
                if (loopDepth == 0) {
                    error(
                        "continue can only be used inside a loop"
                    )
                }
            }

            is Tree.Return -> {
                if (functionDepth == 0) {
                    error(
                        "return can only be used inside a function"
                    )
                }

                tree.value?.let {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }
            }

            is Tree.Call -> {
                if (!functions.containsKey(tree.name)) {
                    error(
                        "Function '${tree.name}' is not declared"
                    )
                }

                tree.arguments.forEach {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }
            }

            is Tree.Print -> {
                tree.values.forEach {
                    resolveFunctionTree(
                        it,
                        parameters
                    )
                }
            }

            is Tree.Function -> {
                error(
                    "Nested functions are not supported"
                )
            }

            is Tree.ByteLiteral,
            is Tree.IntLiteral,
            is Tree.LongLiteral,
            is Tree.FloatLiteral,
            is Tree.DoubleLiteral,
            is Tree.BooleanLiteral -> {
            }
        }
    }

    private fun resolveCall(
        call: Tree.Call
    ) {
        if (!functions.containsKey(call.name)) {
            error(
                "Function '${call.name}' is not declared"
            )
        }

        call.arguments.forEach {
            resolveTree(it)
        }
    }

    private fun resolveIf(
        statement: Tree.If
    ) {
        resolveTree(statement.condition)

        statement.thenBranch.forEach {
            resolveTree(it)
        }

        statement.elseBranch?.let {
            resolveTree(it)
        }
    }

    private fun resolveWhile(
        statement: Tree.While
    ) {
        resolveTree(statement.condition)

        loopDepth++

        statement.body.forEach {
            resolveTree(it)
        }

        loopDepth--
    }

    private fun resolveFor(
        statement: Tree.For
    ) {
        statement.initialization?.let {
            resolveTree(it)
        }

        resolveTree(statement.condition)

        loopDepth++

        statement.body.forEach {
            resolveTree(it)
        }

        loopDepth--

        statement.update?.let {
            resolveTree(it)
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

        symbols[declaration.name] =
            Symbol(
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