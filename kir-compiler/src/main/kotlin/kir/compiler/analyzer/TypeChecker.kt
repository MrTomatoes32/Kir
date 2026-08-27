package kir.compiler.analyzer

import kir.compiler.ast.Tree

class TypeChecker {

    private val variables =
        mutableMapOf<String, Tree.Type>()

    private val functions =
        mutableMapOf<String, FunctionInfo>()

    private var loopDepth = 0

    private var currentReturnType:
        Tree.Type? = null

    private var currentFunctionName:
        String? = null

    private data class FunctionInfo(
        val parameters: List<Tree.Parameter>,
        val returnType: Tree.Type?
    )

    fun check(
        program: Tree.Program
    ) {
        variables.clear()
        functions.clear()

        loopDepth = 0
        currentReturnType = null
        currentFunctionName = null

        for (statement in program.statements) {
            if (statement is Tree.Function) {
                registerFunction(statement)
            }
        }

        for (statement in program.statements) {
            checkStatement(statement)
        }
    }

    private fun checkStatement(
        tree: Tree
    ) {
        if (tree is Tree.Call) {
            checkCallStatement(tree)
        } else {
            checkTree(tree)
        }
    }

    private fun registerFunction(
        function: Tree.Function
    ) {
        if (functions.containsKey(function.name)) {
            error(
                "Function '${function.name}' is already declared"
            )
        }

        functions[function.name] =
            FunctionInfo(
                parameters = function.parameters,
                returnType = function.returnType
            )
    }

    private fun checkTree(
        tree: Tree
    ): Tree.Type? {
        return when (tree) {
            is Tree.Program -> {
                tree.statements.forEach {
                    checkStatement(it)
                }
                null
            }

            is Tree.IntLiteral ->
                Tree.Type.INT

            is Tree.ByteLiteral ->
                Tree.Type.BYTE

            is Tree.LongLiteral ->
                Tree.Type.LONG

            is Tree.FloatLiteral ->
                Tree.Type.FLOAT

            is Tree.DoubleLiteral ->
                Tree.Type.DOUBLE

            is Tree.BooleanLiteral ->
                Tree.Type.BOOLEAN

            is Tree.Identifier ->
                variables[tree.name]
                    ?: error(
                        "Variable '${tree.name}' is not declared"
                    )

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

            is Tree.Binary ->
                checkBinary(tree)

            is Tree.Unary ->
                checkUnary(tree)

            is Tree.If -> {
                checkIf(tree)
                null
            }

            is Tree.While -> {
                checkWhile(tree)
                null
            }

            is Tree.For -> {
                checkFor(tree)
                null
            }

            is Tree.Break -> {
                if (loopDepth == 0) {
                    error(
                        "break can only be used inside a loop"
                    )
                }

                null
            }

            is Tree.Continue -> {
                if (loopDepth == 0) {
                    error(
                        "continue can only be used inside a loop"
                    )
                }

                null
            }

            is Tree.Function -> {
                checkFunction(tree)
                null
            }

            is Tree.Return -> {
                checkReturn(tree)
                null
            }

            is Tree.Call ->
                checkCall(tree)

            is Tree.Print -> {
                tree.values.forEach {
                    val type = checkTree(it)

                    if (type == null) {
                        error(
                            "Print argument must be an expression"
                        )
                    }
                }

                null
            }
        }
    }

    private fun checkFunction(
        function: Tree.Function
    ) {
        val previousVariables =
            variables.toMutableMap()

        val previousReturnType =
            currentReturnType

        val previousFunctionName =
            currentFunctionName

        val previousLoopDepth =
            loopDepth

        variables.clear()

        for (parameter in function.parameters) {
            if (variables.containsKey(parameter.name)) {
                error(
                    "Parameter '${parameter.name}' is already declared " +
                        "in function '${function.name}'"
                )
            }

            variables[parameter.name] =
                parameter.type
        }

        currentReturnType =
            function.returnType

        currentFunctionName =
            function.name

        loopDepth = 0

        for (statement in function.body) {
            checkStatement(statement)
        }

        variables.clear()
        variables.putAll(previousVariables)

        currentReturnType =
            previousReturnType

        currentFunctionName =
            previousFunctionName

        loopDepth =
            previousLoopDepth
    }

    private fun checkReturn(
        statement: Tree.Return
    ) {
        val functionName =
            currentFunctionName
                ?: error(
                    "return can only be used inside a function"
                )

        val expectedType =
            currentReturnType

        if (statement.value == null) {
            if (expectedType != null) {
                error(
                    "Function '$functionName' must return $expectedType"
                )
            }

            return
        }

        val actualType =
            checkTree(statement.value)
                ?: error(
                    "Cannot determine return type"
                )

        if (expectedType == null) {
            error(
                "Function '$functionName' does not return a value"
            )
        }

        if (actualType != expectedType) {
            error(
                "Function '$functionName' expects return type " +
                    "$expectedType, got $actualType"
            )
        }

        checkByteRange(
            statement.value,
            expectedType
        )
    }

    private fun checkCallStatement(
        call: Tree.Call
    ) {
        val function =
            functions[call.name]
                ?: error(
                    "Function '${call.name}' is not declared"
                )

        if (
            call.arguments.size !=
            function.parameters.size
        ) {
            error(
                "Function '${call.name}' expects " +
                    "${function.parameters.size} arguments, " +
                    "got ${call.arguments.size}"
            )
        }

        for (index in call.arguments.indices) {
            val actualType =
                checkTree(
                    call.arguments[index]
                )
                    ?: error(
                        "Cannot determine argument type"
                    )

            val expectedType =
                function.parameters[index].type

            if (actualType != expectedType) {
                error(
                    "Argument ${index + 1} of function " +
                        "'${call.name}' expects $expectedType, " +
                        "got $actualType"
                )
            }

            checkByteRange(
                call.arguments[index],
                expectedType
            )
        }
    }

    private fun checkCall(
        call: Tree.Call
    ): Tree.Type {
        val function =
            functions[call.name]
                ?: error(
                    "Function '${call.name}' is not declared"
                )

        if (
            call.arguments.size !=
            function.parameters.size
        ) {
            error(
                "Function '${call.name}' expects " +
                    "${function.parameters.size} arguments, " +
                    "got ${call.arguments.size}"
            )
        }

        for (index in call.arguments.indices) {
            val argument =
                call.arguments[index]

            val actualType =
                checkTree(argument)
                    ?: error(
                        "Cannot determine argument type"
                    )

            val expectedType =
                function.parameters[index].type

            if (actualType != expectedType) {
                error(
                    "Argument ${index + 1} of function " +
                        "'${call.name}' expects $expectedType, " +
                        "got $actualType"
                )
            }

            checkByteRange(
                argument,
                expectedType
            )
        }

        return function.returnType
            ?: error(
                "Function '${call.name}' does not return a value"
            )
    }

    private fun checkIf(
        statement: Tree.If
    ) {
        val conditionType =
            checkTree(statement.condition)
                ?: error(
                    "Cannot determine if condition type"
                )

        if (conditionType != Tree.Type.BOOLEAN) {
            error(
                "If condition must be BOOLEAN, got $conditionType"
            )
        }

        statement.thenBranch.forEach {
            checkStatement(it)
        }

        statement.elseBranch?.let {
            checkStatement(it)
        }
    }

    private fun checkWhile(
        statement: Tree.While
    ) {
        val conditionType =
            checkTree(statement.condition)
                ?: error(
                    "Cannot determine while condition type"
                )

        if (conditionType != Tree.Type.BOOLEAN) {
            error(
                "While condition must be BOOLEAN, got $conditionType"
            )
        }

        loopDepth++

        statement.body.forEach {
            checkStatement(it)
        }

        loopDepth--
    }

    private fun checkFor(
        statement: Tree.For
    ) {
        statement.initialization?.let {
            checkStatement(it)
        }

        val conditionType =
            checkTree(statement.condition)
                ?: error(
                    "Cannot determine for condition type"
                )

        if (conditionType != Tree.Type.BOOLEAN) {
            error(
                "For condition must be BOOLEAN, got $conditionType"
            )
        }

        loopDepth++

        statement.body.forEach {
            checkStatement(it)
        }

        loopDepth--

        statement.update?.let {
            checkStatement(it)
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

        val valueType =
            checkTree(declaration.value)
                ?: error(
                    "Cannot determine type of '${declaration.name}'"
                )

        val finalType =
            declaration.type ?: valueType

        if (
            declaration.type != null &&
            !isAssignable(
                declaration.value,
                valueType,
                declaration.type
            )
        ) {
            error(
                "Type mismatch for variable '${declaration.name}': " +
                    "expected ${declaration.type}, got $valueType"
            )
        }

        checkByteRange(
            declaration.value,
            finalType
        )

        variables[declaration.name] =
            finalType
    }

    private fun checkAssignment(
        assignment: Tree.Assignment
    ) {
        val variableType =
            variables[assignment.name]
                ?: error(
                    "Variable '${assignment.name}' is not declared"
                )

        val valueType =
            checkTree(assignment.value)
                ?: error(
                    "Cannot determine type of assignment"
                )

        if (
            !isAssignable(
                assignment.value,
                valueType,
                variableType
            )
        ) {
            error(
                "Cannot assign $valueType to " +
                    "$variableType variable '${assignment.name}'"
            )
        }

        checkByteRange(
            assignment.value,
            variableType
        )
    }

    private fun checkCompoundAssignment(
    assignment: Tree.CompoundAssignment
) {
    val variableType =
        variables[assignment.name]
            ?: error(
                "Variable '${assignment.name}' is not declared"
            )

    val valueType =
        checkTree(assignment.value)
            ?: error(
                "Cannot determine type of compound assignment"
            )

    val compatible =
        when (variableType) {
            Tree.Type.BYTE ->
                valueType == Tree.Type.BYTE ||
                    (
                        valueType == Tree.Type.INT &&
                            assignment.value is Tree.IntLiteral &&
                            assignment.value.value in -128..127
                        )

            Tree.Type.INT ->
                valueType == Tree.Type.INT

            Tree.Type.LONG ->
                valueType == Tree.Type.LONG

            Tree.Type.FLOAT ->
                valueType == Tree.Type.FLOAT

            Tree.Type.DOUBLE ->
                valueType == Tree.Type.DOUBLE

            Tree.Type.BOOLEAN ->
                false
        }

    if (!compatible) {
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

    checkByteRange(
        assignment.value,
        variableType
    )
}

    private fun checkBinary(
        expression: Tree.Binary
    ): Tree.Type {
        val leftType =
            checkTree(expression.left)
                ?: error(
                    "Cannot determine left operand type"
                )

        val rightType =
            checkTree(expression.right)
                ?: error(
                    "Cannot determine right operand type"
                )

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
            Tree.Operator.NEQ ->
                Tree.Type.BOOLEAN

            Tree.Operator.LT,
            Tree.Operator.GT,
            Tree.Operator.LTE,
            Tree.Operator.GTE -> {
                if (
                    leftType != Tree.Type.BYTE &&
                    leftType != Tree.Type.INT &&
                    leftType != Tree.Type.LONG &&
                    leftType != Tree.Type.FLOAT &&
                    leftType != Tree.Type.DOUBLE
                ) {
                    error(
                        "Operator ${expression.operator} " +
                            "requires numeric operands, " +
                            "got $leftType"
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
            type != Tree.Type.BYTE &&
            type != Tree.Type.INT &&
            type != Tree.Type.LONG &&
            type != Tree.Type.FLOAT &&
            type != Tree.Type.DOUBLE
        ) {
            error(
                "Operator $operator requires numeric operands, " +
                    "got $type"
            )
        }

        return type
    }

    private fun checkUnary(
        expression: Tree.Unary
    ): Tree.Type {
        val valueType =
            checkTree(expression.value)
                ?: error(
                    "Cannot determine unary operand type"
                )

        return when (expression.operator) {
            Tree.Operator.NEGATE -> {
                if (
                    valueType != Tree.Type.BYTE &&
                    valueType != Tree.Type.INT &&
                    valueType != Tree.Type.LONG &&
                    valueType != Tree.Type.FLOAT &&
                    valueType != Tree.Type.DOUBLE
                ) {
                    error(
                        "Operator - requires numeric type, " +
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

    private fun isAssignable(
        value: Tree,
        valueType: Tree.Type,
        targetType: Tree.Type
    ): Boolean {
        if (valueType == targetType) {
            return true
        }

        if (
            targetType == Tree.Type.BYTE &&
            value is Tree.IntLiteral
        ) {
            return value.value in -128..127
        }

        return false
    }

    private fun checkByteRange(
        value: Tree,
        type: Tree.Type
    ) {
        if (
            type == Tree.Type.BYTE &&
            value is Tree.IntLiteral
        ) {
            if (value.value !in -128..127) {
                error(
                    "Value ${value.value} is out of range for BYTE"
                )
            }
        }
    }
}