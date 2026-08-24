package kir.compiler.backend

import kir.compiler.ast.Tree
import org.objectweb.asm.ClassWriter
import org.objectweb.asm.Label
import org.objectweb.asm.MethodVisitor
import org.objectweb.asm.Opcodes

class Codegen(
    private val className: String = "Generated"
) {
    private val variables = mutableMapOf<String, Variable>()

    private data class Variable(
        val slot: Int,
        val type: Tree.Type
    )

    private var nextSlot = 1

    fun generate(tree: Tree.Program): ByteArray {
        variables.clear()
        nextSlot = 1

        val classWriter = ClassWriter(
            ClassWriter.COMPUTE_FRAMES or ClassWriter.COMPUTE_MAXS
        )

        classWriter.visit(
            Opcodes.V17,
            Opcodes.ACC_PUBLIC or Opcodes.ACC_FINAL,
            className,
            null,
            "java/lang/Object",
            null
        )

        generateConstructor(classWriter)
        generateMain(classWriter, tree)

        classWriter.visitEnd()

        return classWriter.toByteArray()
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

        method.visitMaxs(0, 0)
        method.visitEnd()
    }

    private fun generateMain(
        classWriter: ClassWriter,
        program: Tree.Program
    ) {
        val method = classWriter.visitMethod(
            Opcodes.ACC_PUBLIC or Opcodes.ACC_STATIC,
            "main",
            "([Ljava/lang/String;)V",
            null,
            null
        )

        method.visitCode()

        program.statements.forEach {
            generateTree(method, it)
        }

        method.visitInsn(
            Opcodes.RETURN
        )

        method.visitMaxs(0, 0)
        method.visitEnd()
    }

    private fun generateTree(
        method: MethodVisitor,
        tree: Tree
    ) {
        when (tree) {
            is Tree.Program -> {
                tree.statements.forEach {
                    generateTree(method, it)
                }
            }

            is Tree.IntLiteral -> {
                pushInt(method, tree.value)
            }

            is Tree.FloatLiteral -> {
                method.visitLdcInsn(tree.value)
            }

            is Tree.BooleanLiteral -> {
                pushBoolean(method, tree.value)
            }

            is Tree.Identifier -> {
                generateIdentifier(method, tree)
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

            is Tree.Print -> {
                generatePrint(
                    method,
                    tree.values
                )
            }

            is Tree.Call -> {
                error(
                    "Call code generation is not implemented yet: ${tree.name}"
                )
            }
        }
    }

    private fun generateVariableDeclaration(
        method: MethodVisitor,
        declaration: Tree.VariableDeclaration
    ) {
        if (variables.containsKey(declaration.name)) {
            error(
                "Variable '${declaration.name}' is already declared"
            )
        }

        val valueType = getType(declaration.value)
        val type = declaration.type ?: valueType

        if (type != valueType) {
            error(
                "Type mismatch for variable '${declaration.name}': " +
                    "expected $type, got $valueType"
            )
        }

        val slot = nextSlot++

        variables[declaration.name] = Variable(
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

    private fun generateAssignment(
        method: MethodVisitor,
        assignment: Tree.Assignment
    ) {
        val variable = variables[assignment.name]
            ?: error(
                "Variable '${assignment.name}' is not declared"
            )

        val valueType = getType(
            assignment.value
        )

        if (variable.type != valueType) {
            error(
                "Cannot assign $valueType to " +
                    "${variable.type} variable '${assignment.name}'"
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
        val variable = variables[assignment.name]
            ?: error(
                "Variable '${assignment.name}' is not declared"
            )

        val valueType = getType(
            assignment.value
        )

        if (variable.type != valueType) {
            error(
                "Cannot apply ${assignment.operator} to " +
                    "${variable.type} and $valueType"
            )
        }

        if (
            variable.type != Tree.Type.INT &&
            variable.type != Tree.Type.FLOAT
        ) {
            error(
                "Operator ${assignment.operator} requires " +
                    "INT or FLOAT, got ${variable.type}"
            )
        }

        loadVariable(
            method,
            variable.slot,
            variable.type
        )

        generateTree(
            method,
            assignment.value
        )

        when (variable.type) {
            Tree.Type.INT -> {
                when (assignment.operator) {
                    Tree.Operator.ADD_ASSIGN ->
                        method.visitInsn(Opcodes.IADD)

                    Tree.Operator.SUB_ASSIGN ->
                        method.visitInsn(Opcodes.ISUB)

                    Tree.Operator.MUL_ASSIGN ->
                        method.visitInsn(Opcodes.IMUL)

                    Tree.Operator.DIV_ASSIGN ->
                        method.visitInsn(Opcodes.IDIV)

                    Tree.Operator.MOD_ASSIGN ->
                        method.visitInsn(Opcodes.IREM)

                    else -> {
                        error(
                            "Invalid INT compound assignment operator"
                        )
                    }
                }
            }

            Tree.Type.FLOAT -> {
                when (assignment.operator) {
                    Tree.Operator.ADD_ASSIGN ->
                        method.visitInsn(Opcodes.FADD)

                    Tree.Operator.SUB_ASSIGN ->
                        method.visitInsn(Opcodes.FSUB)

                    Tree.Operator.MUL_ASSIGN ->
                        method.visitInsn(Opcodes.FMUL)

                    Tree.Operator.DIV_ASSIGN ->
                        method.visitInsn(Opcodes.FDIV)

                    Tree.Operator.MOD_ASSIGN ->
                        method.visitInsn(Opcodes.FREM)

                    else -> {
                        error(
                            "Invalid FLOAT compound assignment operator"
                        )
                    }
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
            variable.type
        )
    }

    private fun generateIdentifier(
        method: MethodVisitor,
        identifier: Tree.Identifier
    ) {
        val variable = variables[identifier.name]
            ?: error(
                "Variable '${identifier.name}' is not declared"
            )

        loadVariable(
            method,
            variable.slot,
            variable.type
        )
    }

    private fun generateBinary(
        method: MethodVisitor,
        expression: Tree.Binary
    ) {
        when (expression.operator) {
            Tree.Operator.AND -> {
                generateLogicalAnd(
                    method,
                    expression
                )
            }

            Tree.Operator.OR -> {
                generateLogicalOr(
                    method,
                    expression
                )
            }

            Tree.Operator.ADD,
            Tree.Operator.SUB,
            Tree.Operator.MUL,
            Tree.Operator.DIV,
            Tree.Operator.MOD -> {
                val leftType = getType(expression.left)
                val rightType = getType(expression.right)

                if (leftType != rightType) {
                    error(
                        "Cannot apply ${expression.operator} to " +
                            "$leftType and $rightType"
                    )
                }

                generateArithmetic(
                    method,
                    expression,
                    leftType
                )
            }

            Tree.Operator.EQ,
            Tree.Operator.NEQ,
            Tree.Operator.LT,
            Tree.Operator.GT,
            Tree.Operator.LTE,
            Tree.Operator.GTE -> {
                val leftType = getType(expression.left)
                val rightType = getType(expression.right)

                if (leftType != rightType) {
                    error(
                        "Cannot compare $leftType and $rightType"
                    )
                }

                generateComparison(
                    method,
                    expression,
                    leftType
                )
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

    private fun generateArithmetic(
        method: MethodVisitor,
        expression: Tree.Binary,
        type: Tree.Type
    ) {
        if (
            type != Tree.Type.INT &&
            type != Tree.Type.FLOAT
        ) {
            error(
                "Arithmetic operator ${expression.operator} " +
                    "cannot be used with $type"
            )
        }

        generateTree(
            method,
            expression.left
        )

        generateTree(
            method,
            expression.right
        )

        when (type) {
            Tree.Type.INT -> {
                when (expression.operator) {
                    Tree.Operator.ADD ->
                        method.visitInsn(Opcodes.IADD)

                    Tree.Operator.SUB ->
                        method.visitInsn(Opcodes.ISUB)

                    Tree.Operator.MUL ->
                        method.visitInsn(Opcodes.IMUL)

                    Tree.Operator.DIV ->
                        method.visitInsn(Opcodes.IDIV)

                    Tree.Operator.MOD ->
                        method.visitInsn(Opcodes.IREM)

                    else -> {
                        error(
                            "Invalid INT arithmetic operator"
                        )
                    }
                }
            }

            Tree.Type.FLOAT -> {
                when (expression.operator) {
                    Tree.Operator.ADD ->
                        method.visitInsn(Opcodes.FADD)

                    Tree.Operator.SUB ->
                        method.visitInsn(Opcodes.FSUB)

                    Tree.Operator.MUL ->
                        method.visitInsn(Opcodes.FMUL)

                    Tree.Operator.DIV ->
                        method.visitInsn(Opcodes.FDIV)

                    Tree.Operator.MOD ->
                        method.visitInsn(Opcodes.FREM)

                    else -> {
                        error(
                            "Invalid FLOAT arithmetic operator"
                        )
                    }
                }
            }

            Tree.Type.BOOLEAN -> {
                error(
                    "BOOLEAN cannot be used in arithmetic expression"
                )
            }
        }
    }

    private fun generateLogicalAnd(
        method: MethodVisitor,
        expression: Tree.Binary
    ) {
        if (
            getType(expression.left) != Tree.Type.BOOLEAN ||
            getType(expression.right) != Tree.Type.BOOLEAN
        ) {
            error("Operator && requires BOOLEAN operands")
        }

        val falseLabel = Label()
        val endLabel = Label()

        generateTree(
            method,
            expression.left
        )

        method.visitJumpInsn(
            Opcodes.IFEQ,
            falseLabel
        )

        generateTree(
            method,
            expression.right
        )

        method.visitJumpInsn(
            Opcodes.IFEQ,
            falseLabel
        )

        method.visitInsn(
            Opcodes.ICONST_1
        )

        method.visitJumpInsn(
            Opcodes.GOTO,
            endLabel
        )

        method.visitLabel(
            falseLabel
        )

        method.visitInsn(
            Opcodes.ICONST_0
        )

        method.visitLabel(
            endLabel
        )
    }

    private fun generateLogicalOr(
        method: MethodVisitor,
        expression: Tree.Binary
    ) {
        if (
            getType(expression.left) != Tree.Type.BOOLEAN ||
            getType(expression.right) != Tree.Type.BOOLEAN
        ) {
            error("Operator || requires BOOLEAN operands")
        }

        val trueLabel = Label()
        val endLabel = Label()

        generateTree(
            method,
            expression.left
        )

        method.visitJumpInsn(
            Opcodes.IFNE,
            trueLabel
        )

        generateTree(
            method,
            expression.right
        )

        method.visitJumpInsn(
            Opcodes.IFNE,
            trueLabel
        )

        method.visitInsn(
            Opcodes.ICONST_0
        )

        method.visitJumpInsn(
            Opcodes.GOTO,
            endLabel
        )

        method.visitLabel(
            trueLabel
        )

        method.visitInsn(
            Opcodes.ICONST_1
        )

        method.visitLabel(
            endLabel
        )
    }

    private fun generateComparison(
        method: MethodVisitor,
        expression: Tree.Binary,
        type: Tree.Type
    ) {
        if (
            type == Tree.Type.BOOLEAN &&
            expression.operator != Tree.Operator.EQ &&
            expression.operator != Tree.Operator.NEQ
        ) {
            error(
                "Operator ${expression.operator} " +
                    "cannot be used with BOOLEAN"
            )
        }

        generateTree(
            method,
            expression.left
        )

        generateTree(
            method,
            expression.right
        )

        val trueLabel = Label()
        val endLabel = Label()

        when (type) {
            Tree.Type.INT,
            Tree.Type.BOOLEAN -> {
                val opcode = when (expression.operator) {
                    Tree.Operator.EQ ->
                        Opcodes.IF_ICMPEQ

                    Tree.Operator.NEQ ->
                        Opcodes.IF_ICMPNE

                    Tree.Operator.LT ->
                        Opcodes.IF_ICMPLT

                    Tree.Operator.GT ->
                        Opcodes.IF_ICMPGT

                    Tree.Operator.LTE ->
                        Opcodes.IF_ICMPLE

                    Tree.Operator.GTE ->
                        Opcodes.IF_ICMPGE

                    else -> {
                        error(
                            "Invalid INT/BOOLEAN comparison"
                        )
                    }
                }

                method.visitJumpInsn(
                    opcode,
                    trueLabel
                )
            }

            Tree.Type.FLOAT -> {
                when (expression.operator) {
                    Tree.Operator.EQ,
                    Tree.Operator.NEQ -> {
                        method.visitInsn(
                            Opcodes.FCMPL
                        )

                        val opcode = when (expression.operator) {
                            Tree.Operator.EQ ->
                                Opcodes.IFEQ

                            Tree.Operator.NEQ ->
                                Opcodes.IFNE

                            else -> {
                                error(
                                    "Invalid FLOAT comparison"
                                )
                            }
                        }

                        method.visitJumpInsn(
                            opcode,
                            trueLabel
                        )
                    }

                    Tree.Operator.LT,
                    Tree.Operator.LTE -> {
                        method.visitInsn(
                            Opcodes.FCMPG
                        )

                        val opcode = when (expression.operator) {
                            Tree.Operator.LT ->
                                Opcodes.IFLT

                            Tree.Operator.LTE ->
                                Opcodes.IFLE

                            else -> {
                                error(
                                    "Invalid FLOAT comparison"
                                )
                            }
                        }

                        method.visitJumpInsn(
                            opcode,
                            trueLabel
                        )
                    }

                    Tree.Operator.GT,
                    Tree.Operator.GTE -> {
                        method.visitInsn(
                            Opcodes.FCMPL
                        )

                        val opcode = when (expression.operator) {
                            Tree.Operator.GT ->
                                Opcodes.IFGT

                            Tree.Operator.GTE ->
                                Opcodes.IFGE

                            else -> {
                                error(
                                    "Invalid FLOAT comparison"
                                )
                            }
                        }

                        method.visitJumpInsn(
                            opcode,
                            trueLabel
                        )
                    }

                    else -> {
                        error(
                            "Invalid FLOAT comparison"
                        )
                    }
                }
            }
        }

        method.visitInsn(
            Opcodes.ICONST_0
        )

        method.visitJumpInsn(
            Opcodes.GOTO,
            endLabel
        )

        method.visitLabel(
            trueLabel
        )

        method.visitInsn(
            Opcodes.ICONST_1
        )

        method.visitLabel(
            endLabel
        )
    }

    private fun generateUnary(
        method: MethodVisitor,
        expression: Tree.Unary
    ) {
        val type = getType(
            expression.value
        )

        generateTree(
            method,
            expression.value
        )

        when (expression.operator) {
            Tree.Operator.NEGATE -> {
                when (type) {
                    Tree.Type.INT -> {
                        method.visitInsn(
                            Opcodes.INEG
                        )
                    }

                    Tree.Type.FLOAT -> {
                        method.visitInsn(
                            Opcodes.FNEG
                        )
                    }

                    Tree.Type.BOOLEAN -> {
                        error(
                            "Cannot negate BOOLEAN"
                        )
                    }
                }
            }

            Tree.Operator.NOT -> {
                if (type != Tree.Type.BOOLEAN) {
                    error(
                        "Operator ! requires BOOLEAN, got $type"
                    )
                }

                generateBooleanNot(
                    method
                )
            }

            else -> {
                error(
                    "${expression.operator} cannot be used " +
                        "as a unary operator"
                )
            }
        }
    }

    private fun generateBooleanNot(
        method: MethodVisitor
    ) {
        val trueLabel = Label()
        val endLabel = Label()

        method.visitJumpInsn(
            Opcodes.IFEQ,
            trueLabel
        )

        method.visitInsn(
            Opcodes.ICONST_0
        )

        method.visitJumpInsn(
            Opcodes.GOTO,
            endLabel
        )

        method.visitLabel(
            trueLabel
        )

        method.visitInsn(
            Opcodes.ICONST_1
        )

        method.visitLabel(
            endLabel
        )
    }

    private fun generatePrint(
        method: MethodVisitor,
        values: List<Tree>
    ) {
        for (value in values) {
            val type = getType(value)

            method.visitFieldInsn(
                Opcodes.GETSTATIC,
                "java/lang/System",
                "out",
                "Ljava/io/PrintStream;"
            )

            generateTree(
                method,
                value
            )

            when (type) {
                Tree.Type.INT -> {
                    method.visitMethodInsn(
                        Opcodes.INVOKEVIRTUAL,
                        "java/io/PrintStream",
                        "println",
                        "(I)V",
                        false
                    )
                }

                Tree.Type.FLOAT -> {
                    method.visitMethodInsn(
                        Opcodes.INVOKEVIRTUAL,
                        "java/io/PrintStream",
                        "println",
                        "(F)V",
                        false
                    )
                }

                Tree.Type.BOOLEAN -> {
                    method.visitMethodInsn(
                        Opcodes.INVOKEVIRTUAL,
                        "java/io/PrintStream",
                        "println",
                        "(Z)V",
                        false
                    )
                }
            }
        }
    }

    private fun getType(
        tree: Tree
    ): Tree.Type {
        return when (tree) {
            is Tree.IntLiteral ->
                Tree.Type.INT

            is Tree.FloatLiteral ->
                Tree.Type.FLOAT

            is Tree.BooleanLiteral ->
                Tree.Type.BOOLEAN

            is Tree.Identifier -> {
                variables[tree.name]?.type
                    ?: error(
                        "Variable '${tree.name}' is not declared"
                    )
            }

            is Tree.VariableDeclaration -> {
                val valueType = getType(
                    tree.value
                )

                if (
                    tree.type != null &&
                    tree.type != valueType
                ) {
                    error(
                        "Type mismatch for variable '${tree.name}': " +
                            "expected ${tree.type}, got $valueType"
                    )
                }

                tree.type ?: valueType
            }

            is Tree.Assignment -> {
                val variable = variables[tree.name]
                    ?: error(
                        "Variable '${tree.name}' is not declared"
                    )

                val valueType = getType(
                    tree.value
                )

                if (variable.type != valueType) {
                    error(
                        "Cannot assign $valueType to " +
                            "${variable.type} variable '${tree.name}'"
                    )
                }

                variable.type
            }

            is Tree.CompoundAssignment -> {
                val variable = variables[tree.name]
                    ?: error(
                        "Variable '${tree.name}' is not declared"
                    )

                val valueType = getType(
                    tree.value
                )

                if (variable.type != valueType) {
                    error(
                        "Cannot apply ${tree.operator} to " +
                            "${variable.type} and $valueType"
                    )
                }

                if (
                    variable.type != Tree.Type.INT &&
                    variable.type != Tree.Type.FLOAT
                ) {
                    error(
                        "Operator ${tree.operator} requires " +
                            "INT or FLOAT, got ${variable.type}"
                    )
                }

                variable.type
            }

            is Tree.Binary -> {
                when (tree.operator) {
                    Tree.Operator.AND,
                    Tree.Operator.OR -> {
                        if (
                            getType(tree.left) != Tree.Type.BOOLEAN ||
                            getType(tree.right) != Tree.Type.BOOLEAN
                        ) {
                            error(
                                "Operator ${tree.operator} " +
                                    "requires BOOLEAN operands"
                            )
                        }

                        Tree.Type.BOOLEAN
                    }

                    Tree.Operator.EQ,
                    Tree.Operator.NEQ,
                    Tree.Operator.LT,
                    Tree.Operator.GT,
                    Tree.Operator.LTE,
                    Tree.Operator.GTE,
                    Tree.Operator.ADD,
                    Tree.Operator.SUB,
                    Tree.Operator.MUL,
                    Tree.Operator.DIV,
                    Tree.Operator.MOD -> {
                        val leftType = getType(tree.left)
                        val rightType = getType(tree.right)

                        if (leftType != rightType) {
                            error(
                                "Cannot apply ${tree.operator} to " +
                                    "$leftType and $rightType"
                            )
                        }

                        when (tree.operator) {
                            Tree.Operator.ADD,
                            Tree.Operator.SUB,
                            Tree.Operator.MUL,
                            Tree.Operator.DIV,
                            Tree.Operator.MOD -> {
                                if (
                                    leftType != Tree.Type.INT &&
                                    leftType != Tree.Type.FLOAT
                                ) {
                                    error(
                                        "Arithmetic expression " +
                                            "cannot use $leftType"
                                    )
                                }

                                leftType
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
                                        "Operator ${tree.operator} " +
                                            "requires INT or FLOAT, " +
                                            "got $leftType"
                                    )
                                }

                                Tree.Type.BOOLEAN
                            }

                            else -> {
                                error(
                                    "Invalid binary operator"
                                )
                            }
                        }
                    }

                    Tree.Operator.ADD_ASSIGN,
                    Tree.Operator.SUB_ASSIGN,
                    Tree.Operator.MUL_ASSIGN,
                    Tree.Operator.DIV_ASSIGN,
                    Tree.Operator.MOD_ASSIGN,
                    Tree.Operator.NEGATE,
                    Tree.Operator.NOT -> {
                        error(
                            "${tree.operator} cannot be used " +
                                "as a binary operator"
                        )
                    }
                }
            }

            is Tree.Unary -> {
                val valueType = getType(
                    tree.value
                )

                when (tree.operator) {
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
                            "${tree.operator} cannot be used " +
                                "as a unary operator"
                        )
                    }
                }
            }

            is Tree.Program -> {
                error(
                    "Program cannot be used as an expression"
                )
            }

            is Tree.Print -> {
                error(
                    "Print cannot be used as an expression"
                )
            }

            is Tree.Call -> {
                error(
                    "Function calls are not implemented yet"
                )
            }
        }
    }

    private fun loadVariable(
        method: MethodVisitor,
        slot: Int,
        type: Tree.Type
    ) {
        when (type) {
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
        }
    }

    private fun storeVariable(
        method: MethodVisitor,
        slot: Int,
        type: Tree.Type
    ) {
        when (type) {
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
            -1 -> method.visitInsn(Opcodes.ICONST_M1)
            0 -> method.visitInsn(Opcodes.ICONST_0)
            1 -> method.visitInsn(Opcodes.ICONST_1)
            2 -> method.visitInsn(Opcodes.ICONST_2)
            3 -> method.visitInsn(Opcodes.ICONST_3)
            4 -> method.visitInsn(Opcodes.ICONST_4)
            5 -> method.visitInsn(Opcodes.ICONST_5)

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
                method.visitLdcInsn(value)
            }
        }
    }
}