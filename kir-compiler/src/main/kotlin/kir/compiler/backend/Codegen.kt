package kir.compiler.backend

import kir.compiler.ast.Tree
import org.objectweb.asm.ClassWriter
import org.objectweb.asm.Label
import org.objectweb.asm.MethodVisitor
import org.objectweb.asm.Opcodes

class Codegen(
    private val className: String = "Generated"
) {
    internal val variables =
        mutableMapOf<String, Variable>()

    internal data class Variable(
        val slot: Int,
        val type: Tree.Type
    )

    private data class FunctionInfo(
        val name: String,
        val parameters: List<Tree.Parameter>,
        val returnType: Tree.Type?
    )

    private data class LoopContext(
        val breakLabel: Label,
        val continueLabel: Label
    )

    private val functions =
        mutableMapOf<String, FunctionInfo>()

    private val loopContexts =
        ArrayDeque<LoopContext>()

    internal var nextSlot = 1

    private var currentFunctionReturnType: Tree.Type? = null
    private var currentFunctionName: String? = null

    fun generate(
        tree: Tree.Program
    ): ByteArray {
        variables.clear()
        functions.clear()
        loopContexts.clear()

        nextSlot = 1
        currentFunctionReturnType = null
        currentFunctionName = null

        for (statement in tree.statements) {
            if (statement is Tree.Function) {
                registerFunction(statement)
            }
        }

        val classWriter = ClassWriter(
            ClassWriter.COMPUTE_FRAMES or
                ClassWriter.COMPUTE_MAXS
        )

        classWriter.visit(
            Opcodes.V17,
            Opcodes.ACC_PUBLIC or
                Opcodes.ACC_FINAL,
            className,
            null,
            "java/lang/Object",
            null
        )

        generateConstructor(
            classWriter
        )

        for (statement in tree.statements) {
            if (statement is Tree.Function) {
                generateFunction(
                    classWriter,
                    statement
                )
            }
        }

        generateMain(
            classWriter,
            tree
        )

        classWriter.visitEnd()

        return classWriter.toByteArray()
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
                name = function.name,
                parameters = function.parameters,
                returnType = function.returnType
            )
    }

    private fun generateConstructor(
        classWriter: ClassWriter
    ) {
        val method = classWriter.visitMethod(
            Opcodes.ACC_PUBLIC,
            "<init>",
            "()V",
            null,
            null
        )

        method.visitCode()

        method.visitVarInsn(
            Opcodes.ALOAD,
            0
        )

        method.visitMethodInsn(
            Opcodes.INVOKESPECIAL,
            "java/lang/Object",
            "<init>",
            "()V",
            false
        )

        method.visitInsn(
            Opcodes.RETURN
        )

        method.visitMaxs(
            0,
            0
        )

        method.visitEnd()
    }

    private fun generateMain(
        classWriter: ClassWriter,
        program: Tree.Program
    ) {
        variables.clear()
        loopContexts.clear()

        nextSlot = 1

        currentFunctionReturnType = null
        currentFunctionName = null

        val method = classWriter.visitMethod(
            Opcodes.ACC_PUBLIC or
                Opcodes.ACC_STATIC,
            "main",
            "([Ljava/lang/String;)V",
            null,
            null
        )

        method.visitCode()

        for (statement in program.statements) {
            if (statement is Tree.Function) {
                continue
            }

            generateTree(
                method,
                statement
            )
        }

        method.visitInsn(
            Opcodes.RETURN
        )

        method.visitMaxs(
            0,
            0
        )

        method.visitEnd()
    }

    private fun generateFunction(
        classWriter: ClassWriter,
        function: Tree.Function
    ) {
        variables.clear()
        loopContexts.clear()

        nextSlot = 0

        currentFunctionName =
            function.name

        currentFunctionReturnType =
            function.returnType

        val descriptor =
            buildFunctionDescriptor(
                function
            )

        val method = classWriter.visitMethod(
            Opcodes.ACC_PUBLIC or
                Opcodes.ACC_STATIC,
            function.name,
            descriptor,
            null,
            null
        )

        method.visitCode()

        for (parameter in function.parameters) {
            val slot = nextSlot

            variables[parameter.name] =
                Variable(
                    slot = slot,
                    type = parameter.type
                )

            nextSlot += slotSize(
                parameter.type
            )
        }

        for (statement in function.body) {
            generateTree(
                method,
                statement
            )
        }

        if (function.returnType == null) {
            method.visitInsn(
                Opcodes.RETURN
            )
        }

        method.visitMaxs(
            0,
            0
        )

        method.visitEnd()

        variables.clear()
        loopContexts.clear()

        nextSlot = 1

        currentFunctionName = null
        currentFunctionReturnType = null
    }

    private fun buildFunctionDescriptor(
        function: Tree.Function
    ): String {
        return buildString {
            append("(")

            for (parameter in function.parameters) {
                append(
                    descriptor(
                        parameter.type
                    )
                )
            }

            append(")")

            append(
                if (function.returnType == null) {
                    "V"
                } else {
                    descriptor(
                        function.returnType
                    )
                }
            )
        }
    }

    private fun descriptor(
        type: Tree.Type
    ): String {
        return when (type) {
            Tree.Type.BYTE ->
                "B"

            Tree.Type.INT ->
                "I"

            Tree.Type.LONG ->
                "J"

            Tree.Type.FLOAT ->
                "F"

            Tree.Type.DOUBLE ->
                "D"

            Tree.Type.BOOLEAN ->
                "Z"
        }
    }

    internal fun generateTree(
        method: MethodVisitor,
        tree: Tree
    ) {
        when (tree) {
            is Tree.Program -> {
                tree.statements.forEach {
                    generateTree(
                        method,
                        it
                    )
                }
            }

            is Tree.ByteLiteral -> {
                pushInt(
                    method,
                    tree.value.toInt()
                )
            }

            is Tree.IntLiteral -> {
                pushInt(
                    method,
                    tree.value
                )
            }

            is Tree.LongLiteral -> {
                method.visitLdcInsn(
                    tree.value
                )
            }

            is Tree.FloatLiteral -> {
                method.visitLdcInsn(
                    tree.value
                )
            }

            is Tree.DoubleLiteral -> {
                method.visitLdcInsn(
                    tree.value
                )
            }

            is Tree.BooleanLiteral -> {
                pushBoolean(
                    method,
                    tree.value
                )
            }

            is Tree.Identifier -> {
                generateIdentifier(
                    method,
                    tree
                )
            }

            is Tree.VariableDeclaration -> {
                generateVariableDeclaration(
                    method,
                    tree
                )
            }

            is Tree.Assignment -> {
                generateAssignment(
                    method,
                    tree
                )
            }

            is Tree.CompoundAssignment -> {
                generateCompoundAssignment(
                    method,
                    tree
                )
            }

            is Tree.Binary -> {
                generateBinary(
                    method,
                    tree
                )
            }

            is Tree.Unary -> {
                generateUnary(
                    method,
                    tree
                )
            }

            is Tree.If -> {
                generateIf(
                    method,
                    tree
                )
            }

            is Tree.While -> {
                generateWhile(
                    method,
                    tree
                )
            }

            is Tree.For -> {
                generateFor(
                    method,
                    tree
                )
            }

            is Tree.Break -> {
                generateBreak(
                    method
                )
            }

            is Tree.Continue -> {
                generateContinue(
                    method
                )
            }

            is Tree.Function -> {
                error(
                    "Function '${tree.name}' " +
                        "cannot be generated inside another method"
                )
            }

            is Tree.Return -> {
                generateReturn(
                    method,
                    tree
                )
            }

            is Tree.Call -> {
                generateCall(
                    method,
                    tree
                )
            }

            is Tree.Print -> {
                generatePrint(
                    method,
                    tree.values
                )
            }
        }
    }

    private fun generateReturn(
        method: MethodVisitor,
        statement: Tree.Return
    ) {
        val functionName =
            currentFunctionName
                ?: error(
                    "return cannot be generated inside main"
                )

        val expectedType =
            currentFunctionReturnType

        if (statement.value == null) {
            if (expectedType != null) {
                error(
                    "Function '$functionName' " +
                        "must return $expectedType"
                )
            }

            method.visitInsn(
                Opcodes.RETURN
            )

            return
        }

        if (expectedType == null) {
            error(
                "Function '$functionName' " +
                    "does not return a value"
            )
        }

        val actualType =
            getType(
                statement.value
            )

        if (actualType != expectedType) {
            error(
                "Function '$functionName' " +
                    "expects return type " +
                    "$expectedType, got $actualType"
            )
        }

        generateTree(
            method,
            statement.value
        )

        when (expectedType) {
            Tree.Type.BYTE,
            Tree.Type.INT,
            Tree.Type.BOOLEAN -> {
                method.visitInsn(
                    Opcodes.IRETURN
                )
            }

            Tree.Type.LONG -> {
                method.visitInsn(
                    Opcodes.LRETURN
                )
            }

            Tree.Type.FLOAT -> {
                method.visitInsn(
                    Opcodes.FRETURN
                )
            }

            Tree.Type.DOUBLE -> {
                method.visitInsn(
                    Opcodes.DRETURN
                )
            }
        }
    }

    private fun generateCall(
        method: MethodVisitor,
        call: Tree.Call
    ) {
        val function =
            functions[call.name]
                ?: error(
                    "Function '${call.name}' " +
                        "is not declared"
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
                getType(
                    argument
                )

            val expectedType =
                function.parameters[index].type

            if (
                !isCompatibleAssignmentType(
                    expectedType,
                    actualType
                )
            ) {
                error(
                    "Argument ${index + 1} of " +
                        "function '${call.name}' " +
                        "expects $expectedType, " +
                        "got $actualType"
                )
            }

            generateTree(
                method,
                argument
            )
        }

        val descriptor =
            buildFunctionDescriptor(
                Tree.Function(
                    name = function.name,
                    parameters = function.parameters,
                    returnType = function.returnType,
                    body = emptyList()
                )
            )

        method.visitMethodInsn(
            Opcodes.INVOKESTATIC,
            className,
            function.name,
            descriptor,
            false
        )
    }

    internal fun getType(
        tree: Tree
    ): Tree.Type {
        return when (tree) {
            is Tree.ByteLiteral ->
                Tree.Type.BYTE

            is Tree.IntLiteral ->
                Tree.Type.INT

            is Tree.LongLiteral ->
                Tree.Type.LONG

            is Tree.FloatLiteral ->
                Tree.Type.FLOAT

            is Tree.DoubleLiteral ->
                Tree.Type.DOUBLE

            is Tree.BooleanLiteral ->
                Tree.Type.BOOLEAN

            is Tree.Identifier ->
                variables[tree.name]?.type
                    ?: error(
                        "Variable '${tree.name}' " +
                            "is not declared"
                    )

            is Tree.VariableDeclaration ->
                tree.type
                    ?: getType(tree.value)

            is Tree.Assignment ->
                variables[tree.name]?.type
                    ?: error(
                        "Variable '${tree.name}' " +
                            "is not declared"
                    )

            is Tree.CompoundAssignment ->
                variables[tree.name]?.type
                    ?: error(
                        "Variable '${tree.name}' " +
                            "is not declared"
                    )

            is Tree.Binary -> {
                when (tree.operator) {
                    Tree.Operator.AND,
                    Tree.Operator.OR,
                    Tree.Operator.EQ,
                    Tree.Operator.NEQ,
                    Tree.Operator.LT,
                    Tree.Operator.GT,
                    Tree.Operator.LTE,
                    Tree.Operator.GTE ->
                        Tree.Type.BOOLEAN

                    Tree.Operator.ADD,
                    Tree.Operator.SUB,
                    Tree.Operator.MUL,
                    Tree.Operator.DIV,
                    Tree.Operator.MOD ->
                        getBinaryType(
                            tree
                        )

                    else ->
                        error(
                            "Invalid binary operator"
                        )
                }
            }

            is Tree.Unary -> {
                when (tree.operator) {
                    Tree.Operator.NOT ->
                        Tree.Type.BOOLEAN

                    Tree.Operator.NEGATE ->
                        getType(tree.value)

                    else ->
                        error(
                            "Invalid unary operator"
                        )
                }
            }

            is Tree.Call -> {
                val function =
                    functions[tree.name]
                        ?: error(
                            "Function '${tree.name}' " +
                                "is not declared"
                        )

                function.returnType
                    ?: error(
                        "Function '${tree.name}' " +
                            "does not return a value"
                    )
            }

            is Tree.Print ->
                error(
                    "Print cannot be used as expression"
                )

            is Tree.If ->
                error(
                    "If cannot be used as expression"
                )

            is Tree.While ->
                error(
                    "While cannot be used as expression"
                )

            is Tree.For ->
                error(
                    "For cannot be used as expression"
                )

            is Tree.Break ->
                error(
                    "break cannot be used as expression"
                )

            is Tree.Continue ->
                error(
                    "continue cannot be used as expression"
                )

            is Tree.Function ->
                error(
                    "Function cannot be used as expression"
                )

            is Tree.Return ->
                error(
                    "return cannot be used as expression"
                )

            is Tree.Program ->
                error(
                    "Program cannot be used as expression"
                )
        }
    }

    private fun getBinaryType(
        expression: Tree.Binary
    ): Tree.Type {
        val leftType =
            getType(
                expression.left
            )

        val rightType =
            getType(
                expression.right
            )

        if (leftType != rightType) {
            error(
                "Binary operands must have the same type"
            )
        }

        return when (leftType) {
            Tree.Type.BYTE -> {
                Tree.Type.BYTE
            }

            Tree.Type.INT ->
                Tree.Type.INT

            Tree.Type.LONG ->
                Tree.Type.LONG

            Tree.Type.FLOAT ->
                Tree.Type.FLOAT

            Tree.Type.DOUBLE ->
                Tree.Type.DOUBLE

            Tree.Type.BOOLEAN ->
                error(
                    "BOOLEAN cannot be used in arithmetic"
                )
        }
    }

    private fun generateIf(
        method: MethodVisitor,
        statement: Tree.If
    ) {
        val elseLabel = Label()
        val endLabel = Label()

        generateTree(
            method,
            statement.condition
        )

        method.visitJumpInsn(
            Opcodes.IFEQ,
            elseLabel
        )

        statement.thenBranch.forEach {
            generateTree(
                method,
                it
            )
        }

        method.visitJumpInsn(
            Opcodes.GOTO,
            endLabel
        )

        method.visitLabel(
            elseLabel
        )

        statement.elseBranch?.let {
            generateTree(
                method,
                it
            )
        }

        method.visitLabel(
            endLabel
        )
    }

    private fun generateWhile(
        method: MethodVisitor,
        statement: Tree.While
    ) {
        val startLabel = Label()
        val endLabel = Label()

        method.visitLabel(
            startLabel
        )

        generateTree(
            method,
            statement.condition
        )

        method.visitJumpInsn(
            Opcodes.IFEQ,
            endLabel
        )

        loopContexts.addLast(
            LoopContext(
                breakLabel = endLabel,
                continueLabel = startLabel
            )
        )

        statement.body.forEach {
            generateTree(
                method,
                it
            )
        }

        loopContexts.removeLast()

        method.visitJumpInsn(
            Opcodes.GOTO,
            startLabel
        )

        method.visitLabel(
            endLabel
        )
    }

    private fun generateFor(
        method: MethodVisitor,
        statement: Tree.For
    ) {
        statement.initialization?.let {
            generateTree(
                method,
                it
            )
        }

        val startLabel = Label()
        val continueLabel = Label()
        val endLabel = Label()

        method.visitLabel(
            startLabel
        )

        generateTree(
            method,
            statement.condition
        )

        method.visitJumpInsn(
            Opcodes.IFEQ,
            endLabel
        )

        loopContexts.addLast(
            LoopContext(
                breakLabel = endLabel,
                continueLabel = continueLabel
            )
        )

        statement.body.forEach {
            generateTree(
                method,
                it
            )
        }

        loopContexts.removeLast()

        method.visitLabel(
            continueLabel
        )

        statement.update?.let {
            generateTree(
                method,
                it
            )
        }

        method.visitJumpInsn(
            Opcodes.GOTO,
            startLabel
        )

        method.visitLabel(
            endLabel
        )
    }

    private fun generateBreak(
        method: MethodVisitor
    ) {
        val context =
            loopContexts.lastOrNull()
                ?: error(
                    "break can only be used inside a loop"
                )

        method.visitJumpInsn(
            Opcodes.GOTO,
            context.breakLabel
        )
    }

    private fun generateContinue(
        method: MethodVisitor
    ) {
        val context =
            loopContexts.lastOrNull()
                ?: error(
                    "continue can only be used inside a loop"
                )

        method.visitJumpInsn(
            Opcodes.GOTO,
            context.continueLabel
        )
    }

    private fun generateVariableDeclaration(
        method: MethodVisitor,
        declaration: Tree.VariableDeclaration
    ) {
        if (variables.containsKey(declaration.name)) {
            error(
                "Variable '${declaration.name}' " +
                    "is already declared"
            )
        }

        val valueType =
            getType(
                declaration.value
            )

        val type =
            declaration.type ?: valueType

        if (
            !isCompatibleAssignmentType(
                type,
                valueType
            )
        ) {
            error(
                "Type mismatch for variable " +
                    "'${declaration.name}': " +
                    "expected $type, got $valueType"
            )
        }

        if (type == Tree.Type.BYTE) {
            validateByteValue(
                declaration.value
            )
        }

        val slot = nextSlot

        nextSlot += slotSize(
            type
        )

        variables[declaration.name] =
            Variable(
                slot = slot,
                type = type
            )

        generateTree(
            method,
            declaration.value
        )

        storeVariable(
            method,
            slot,
            type
        )
    }

    private fun isCompatibleAssignmentType(
        target: Tree.Type,
        value: Tree.Type
    ): Boolean {
        if (target == value) {
            return true
        }

        return target == Tree.Type.BYTE &&
            value == Tree.Type.INT
    }

    private fun validateByteValue(
        tree: Tree
    ) {
        if (tree is Tree.IntLiteral) {
            if (tree.value !in -128..127) {
                error(
                    "Byte value must be between -128 and 127, " +
                        "got ${tree.value}"
                )
            }
        }
    }

    private fun generateAssignment(
        method: MethodVisitor,
        assignment: Tree.Assignment
    ) {
        val variable =
            variables[assignment.name]
                ?: error(
                    "Variable '${assignment.name}' " +
                        "is not declared"
                )

        val valueType =
            getType(
                assignment.value
            )

        if (
            !isCompatibleAssignmentType(
                variable.type,
                valueType
            )
        ) {
            error(
                "Cannot assign $valueType to " +
                    "${variable.type} variable " +
                    "'${assignment.name}'"
            )
        }

        if (variable.type == Tree.Type.BYTE) {
            validateByteValue(
                assignment.value
            )
        }

        generateTree(
            method,
            assignment.value
        )

        storeVariable(
            method,
            variable.slot,
            variable.type
        )
    }

    private fun generateCompoundAssignment(
        method: MethodVisitor,
        assignment: Tree.CompoundAssignment
    ) {
        val variable =
            variables[assignment.name]
                ?: error(
                    "Variable '${assignment.name}' " +
                        "is not declared"
                )

        val valueType =
            getType(
                assignment.value
            )

        val variableType =
            variable.type

        val compatible =
            when (variableType) {
                Tree.Type.BYTE ->
                    valueType == Tree.Type.BYTE ||
                        valueType == Tree.Type.INT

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
                "Cannot apply ${assignment.operator} " +
                    "to $variableType and $valueType"
            )
        }

        if (variableType == Tree.Type.BYTE) {
            validateByteValue(
                assignment.value
            )
        }

        loadVariable(
            method,
            variable.slot,
            variableType
        )

        generateTree(
            method,
            assignment.value
        )

        when (variableType) {
            Tree.Type.BYTE,
            Tree.Type.INT -> {
                when (assignment.operator) {
                    Tree.Operator.ADD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.IADD
                        )

                    Tree.Operator.SUB_ASSIGN ->
                        method.visitInsn(
                            Opcodes.ISUB
                        )

                    Tree.Operator.MUL_ASSIGN ->
                        method.visitInsn(
                            Opcodes.IMUL
                        )

                    Tree.Operator.DIV_ASSIGN ->
                        method.visitInsn(
                            Opcodes.IDIV
                        )

                    Tree.Operator.MOD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.IREM
                        )

                    else ->
                        error(
                            "Invalid integer compound assignment"
                        )
                }

                if (variableType == Tree.Type.BYTE) {
                    method.visitInsn(
                        Opcodes.I2B
                    )
                }
            }

            Tree.Type.LONG -> {
                when (assignment.operator) {
                    Tree.Operator.ADD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.LADD
                        )

                    Tree.Operator.SUB_ASSIGN ->
                        method.visitInsn(
                            Opcodes.LSUB
                        )

                    Tree.Operator.MUL_ASSIGN ->
                        method.visitInsn(
                            Opcodes.LMUL
                        )

                    Tree.Operator.DIV_ASSIGN ->
                        method.visitInsn(
                            Opcodes.LDIV
                        )

                    Tree.Operator.MOD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.LREM
                        )

                    else ->
                        error(
                            "Invalid LONG compound assignment"
                        )
                }
            }

            Tree.Type.FLOAT -> {
                when (assignment.operator) {
                    Tree.Operator.ADD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.FADD
                        )

                    Tree.Operator.SUB_ASSIGN ->
                        method.visitInsn(
                            Opcodes.FSUB
                        )

                    Tree.Operator.MUL_ASSIGN ->
                        method.visitInsn(
                            Opcodes.FMUL
                        )

                    Tree.Operator.DIV_ASSIGN ->
                        method.visitInsn(
                            Opcodes.FDIV
                        )

                    Tree.Operator.MOD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.FREM
                        )

                    else ->
                        error(
                            "Invalid FLOAT compound assignment"
                        )
                }
            }

            Tree.Type.DOUBLE -> {
                when (assignment.operator) {
                    Tree.Operator.ADD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.DADD
                        )

                    Tree.Operator.SUB_ASSIGN ->
                        method.visitInsn(
                            Opcodes.DSUB
                        )

                    Tree.Operator.MUL_ASSIGN ->
                        method.visitInsn(
                            Opcodes.DMUL
                        )

                    Tree.Operator.DIV_ASSIGN ->
                        method.visitInsn(
                            Opcodes.DDIV
                        )

                    Tree.Operator.MOD_ASSIGN ->
                        method.visitInsn(
                            Opcodes.DREM
                        )

                    else ->
                        error(
                            "Invalid DOUBLE compound assignment"
                        )
                }
            }

            Tree.Type.BOOLEAN -> {
                error(
                    "BOOLEAN cannot use compound assignment"
                )
            }
        }

        storeVariable(
            method,
            variable.slot,
            variableType
        )
    }

    private fun generateIdentifier(
        method: MethodVisitor,
        identifier: Tree.Identifier
    ) {
        val variable =
            variables[identifier.name]
                ?: error(
                    "Variable '${identifier.name}' " +
                        "is not declared"
                )

        loadVariable(
            method,
            variable.slot,
            variable.type
        )
    }

    private fun loadVariable(
        method: MethodVisitor,
        slot: Int,
        type: Tree.Type
    ) {
        when (type) {
            Tree.Type.BYTE,
            Tree.Type.INT,
            Tree.Type.BOOLEAN -> {
                method.visitVarInsn(
                    Opcodes.ILOAD,
                    slot
                )
            }

            Tree.Type.FLOAT -> {
                method.visitVarInsn(
                    Opcodes.FLOAD,
                    slot
                )
            }

            Tree.Type.LONG -> {
                method.visitVarInsn(
                    Opcodes.LLOAD,
                    slot
                )
            }

            Tree.Type.DOUBLE -> {
                method.visitVarInsn(
                    Opcodes.DLOAD,
                    slot
                )
            }
        }
    }

    private fun storeVariable(
        method: MethodVisitor,
        slot: Int,
        type: Tree.Type
    ) {
        when (type) {
            Tree.Type.BYTE -> {
                method.visitInsn(
                    Opcodes.I2B
                )

                method.visitVarInsn(
                    Opcodes.ISTORE,
                    slot
                )
            }

            Tree.Type.INT,
            Tree.Type.BOOLEAN -> {
                method.visitVarInsn(
                    Opcodes.ISTORE,
                    slot
                )
            }

            Tree.Type.FLOAT -> {
                method.visitVarInsn(
                    Opcodes.FSTORE,
                    slot
                )
            }

            Tree.Type.LONG -> {
                method.visitVarInsn(
                    Opcodes.LSTORE,
                    slot
                )
            }

            Tree.Type.DOUBLE -> {
                method.visitVarInsn(
                    Opcodes.DSTORE,
                    slot
                )
            }
        }
    }

    private fun slotSize(
        type: Tree.Type
    ): Int {
        return when (type) {
            Tree.Type.LONG,
            Tree.Type.DOUBLE ->
                2

            Tree.Type.BYTE,
            Tree.Type.INT,
            Tree.Type.FLOAT,
            Tree.Type.BOOLEAN ->
                1
        }
    }

    private fun pushBoolean(
        method: MethodVisitor,
        value: Boolean
    ) {
        method.visitInsn(
            if (value) {
                Opcodes.ICONST_1
            } else {
                Opcodes.ICONST_0
            }
        )
    }

    private fun pushInt(
        method: MethodVisitor,
        value: Int
    ) {
        when (value) {
            -1 ->
                method.visitInsn(
                    Opcodes.ICONST_M1
                )

            0 ->
                method.visitInsn(
                    Opcodes.ICONST_0
                )

            1 ->
                method.visitInsn(
                    Opcodes.ICONST_1
                )

            2 ->
                method.visitInsn(
                    Opcodes.ICONST_2
                )

            3 ->
                method.visitInsn(
                    Opcodes.ICONST_3
                )

            4 ->
                method.visitInsn(
                    Opcodes.ICONST_4
                )

            5 ->
                method.visitInsn(
                    Opcodes.ICONST_5
                )

            in Byte.MIN_VALUE..Byte.MAX_VALUE -> {
                method.visitIntInsn(
                    Opcodes.BIPUSH,
                    value
                )
            }

            in Short.MIN_VALUE..Short.MAX_VALUE -> {
                method.visitIntInsn(
                    Opcodes.SIPUSH,
                    value
                )
            }

            else -> {
                method.visitLdcInsn(
                    value
                )
            }
        }
    }
}