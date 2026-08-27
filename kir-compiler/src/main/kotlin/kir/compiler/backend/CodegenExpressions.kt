package kir.compiler.backend

import kir.compiler.ast.Tree
import org.objectweb.asm.Label
import org.objectweb.asm.MethodVisitor
import org.objectweb.asm.Opcodes

internal fun Codegen.generateBinary(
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
            val type = getType(
                expression.left
            )

            if (type != getType(expression.right)) {
                error(
                    "Binary operands must have the same type"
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
                Tree.Type.BYTE -> {
                    method.visitInsn(
                        when (expression.operator) {
                            Tree.Operator.ADD -> Opcodes.IADD
                            Tree.Operator.SUB -> Opcodes.ISUB
                            Tree.Operator.MUL -> Opcodes.IMUL
                            Tree.Operator.DIV -> Opcodes.IDIV
                            Tree.Operator.MOD -> Opcodes.IREM
                            else -> error(
                                "Invalid BYTE operator"
                            )
                        }
                    )

                    method.visitInsn(
                        Opcodes.I2B
                    )
                }

                Tree.Type.INT -> {
                    method.visitInsn(
                        when (expression.operator) {
                            Tree.Operator.ADD -> Opcodes.IADD
                            Tree.Operator.SUB -> Opcodes.ISUB
                            Tree.Operator.MUL -> Opcodes.IMUL
                            Tree.Operator.DIV -> Opcodes.IDIV
                            Tree.Operator.MOD -> Opcodes.IREM
                            else -> error(
                                "Invalid INT operator"
                            )
                        }
                    )
                }

                Tree.Type.LONG -> {
                    method.visitInsn(
                        when (expression.operator) {
                            Tree.Operator.ADD -> Opcodes.LADD
                            Tree.Operator.SUB -> Opcodes.LSUB
                            Tree.Operator.MUL -> Opcodes.LMUL
                            Tree.Operator.DIV -> Opcodes.LDIV
                            Tree.Operator.MOD -> Opcodes.LREM
                            else -> error(
                                "Invalid LONG operator"
                            )
                        }
                    )
                }

                Tree.Type.FLOAT -> {
                    method.visitInsn(
                        when (expression.operator) {
                            Tree.Operator.ADD -> Opcodes.FADD
                            Tree.Operator.SUB -> Opcodes.FSUB
                            Tree.Operator.MUL -> Opcodes.FMUL
                            Tree.Operator.DIV -> Opcodes.FDIV
                            Tree.Operator.MOD -> Opcodes.FREM
                            else -> error(
                                "Invalid FLOAT operator"
                            )
                        }
                    )
                }

                Tree.Type.DOUBLE -> {
                    method.visitInsn(
                        when (expression.operator) {
                            Tree.Operator.ADD -> Opcodes.DADD
                            Tree.Operator.SUB -> Opcodes.DSUB
                            Tree.Operator.MUL -> Opcodes.DMUL
                            Tree.Operator.DIV -> Opcodes.DDIV
                            Tree.Operator.MOD -> Opcodes.DREM
                            else -> error(
                                "Invalid DOUBLE operator"
                            )
                        }
                    )
                }

                Tree.Type.BOOLEAN -> {
                    error(
                        "BOOLEAN cannot be used in arithmetic"
                    )
                }
            }
        }

        Tree.Operator.EQ,
        Tree.Operator.NEQ,
        Tree.Operator.LT,
        Tree.Operator.GT,
        Tree.Operator.LTE,
        Tree.Operator.GTE -> {
            generateComparison(
                method,
                expression
            )
        }

        else -> {
            error(
                "${expression.operator} cannot be used as binary operator"
            )
        }
    }
}

internal fun Codegen.generateUnary(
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
                Tree.Type.BYTE -> {
                    method.visitInsn(
                        Opcodes.INEG
                    )

                    method.visitInsn(
                        Opcodes.I2B
                    )
                }

                Tree.Type.INT ->
                    method.visitInsn(
                        Opcodes.INEG
                    )

                Tree.Type.LONG ->
                    method.visitInsn(
                        Opcodes.LNEG
                    )

                Tree.Type.FLOAT ->
                    method.visitInsn(
                        Opcodes.FNEG
                    )

                Tree.Type.DOUBLE ->
                    method.visitInsn(
                        Opcodes.DNEG
                    )

                Tree.Type.BOOLEAN ->
                    error(
                        "Cannot negate BOOLEAN"
                    )
            }
        }

        Tree.Operator.NOT -> {
            if (type != Tree.Type.BOOLEAN) {
                error(
                    "Operator ! requires BOOLEAN"
                )
            }

            generateBooleanNot(
                method
            )
        }

        else -> {
            error(
                "${expression.operator} cannot be unary operator"
            )
        }
    }
}

private fun Codegen.generateLogicalAnd(
    method: MethodVisitor,
    expression: Tree.Binary
) {
    if (
        getType(expression.left) != Tree.Type.BOOLEAN ||
        getType(expression.right) != Tree.Type.BOOLEAN
    ) {
        error(
            "Operator && requires BOOLEAN operands"
        )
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

private fun Codegen.generateLogicalOr(
    method: MethodVisitor,
    expression: Tree.Binary
) {
    if (
        getType(expression.left) != Tree.Type.BOOLEAN ||
        getType(expression.right) != Tree.Type.BOOLEAN
    ) {
        error(
            "Operator || requires BOOLEAN operands"
        )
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

private fun Codegen.generateComparison(
    method: MethodVisitor,
    expression: Tree.Binary
) {
    val type = getType(
        expression.left
    )

    if (type != getType(expression.right)) {
        error(
            "Cannot compare different types"
        )
    }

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
        Tree.Type.BYTE,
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

                else ->
                    error(
                        "Invalid comparison"
                    )
            }

            method.visitJumpInsn(
                opcode,
                trueLabel
            )
        }

        Tree.Type.LONG -> {
            method.visitInsn(
                Opcodes.LCMP
            )

            val opcode = when (expression.operator) {
                Tree.Operator.EQ ->
                    Opcodes.IFEQ

                Tree.Operator.NEQ ->
                    Opcodes.IFNE

                Tree.Operator.LT ->
                    Opcodes.IFLT

                Tree.Operator.GT ->
                    Opcodes.IFGT

                Tree.Operator.LTE ->
                    Opcodes.IFLE

                Tree.Operator.GTE ->
                    Opcodes.IFGE

                else ->
                    error(
                        "Invalid LONG comparison"
                    )
            }

            method.visitJumpInsn(
                opcode,
                trueLabel
            )
        }

        Tree.Type.FLOAT -> {
            method.visitInsn(
                Opcodes.FCMPL
            )

            val opcode = when (expression.operator) {
                Tree.Operator.EQ ->
                    Opcodes.IFEQ

                Tree.Operator.NEQ ->
                    Opcodes.IFNE

                Tree.Operator.LT ->
                    Opcodes.IFLT

                Tree.Operator.GT ->
                    Opcodes.IFGT

                Tree.Operator.LTE ->
                    Opcodes.IFLE

                Tree.Operator.GTE ->
                    Opcodes.IFGE

                else ->
                    error(
                        "Invalid FLOAT comparison"
                    )
            }

            method.visitJumpInsn(
                opcode,
                trueLabel
            )
        }

        Tree.Type.DOUBLE -> {
            method.visitInsn(
                Opcodes.DCMPL
            )

            val opcode = when (expression.operator) {
                Tree.Operator.EQ ->
                    Opcodes.IFEQ

                Tree.Operator.NEQ ->
                    Opcodes.IFNE

                Tree.Operator.LT ->
                    Opcodes.IFLT

                Tree.Operator.GT ->
                    Opcodes.IFGT

                Tree.Operator.LTE ->
                    Opcodes.IFLE

                Tree.Operator.GTE ->
                    Opcodes.IFGE

                else ->
                    error(
                        "Invalid DOUBLE comparison"
                    )
            }

            method.visitJumpInsn(
                opcode,
                trueLabel
            )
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

private fun Codegen.generateBooleanNot(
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

internal fun Codegen.generatePrint(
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

        val descriptor = when (type) {
            Tree.Type.BYTE ->
                "(I)V"

            Tree.Type.INT ->
                "(I)V"

            Tree.Type.LONG ->
                "(J)V"

            Tree.Type.FLOAT ->
                "(F)V"

            Tree.Type.DOUBLE ->
                "(D)V"

            Tree.Type.BOOLEAN ->
                "(Z)V"
        }

        method.visitMethodInsn(
            Opcodes.INVOKEVIRTUAL,
            "java/io/PrintStream",
            "println",
            descriptor,
            false
        )
    }
}

internal fun Codegen.getType(
    tree: Tree
): Tree.Type {
    return when (tree) {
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
            variables[tree.name]?.type
                ?: error(
                    "Variable '${tree.name}' " +
                        "is not declared"
                )

        is Tree.VariableDeclaration ->
            tree.type ?: getType(tree.value)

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
                    getType(tree.left)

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
            getTypeOfCall(
                tree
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

private fun Codegen.getTypeOfCall(
    call: Tree.Call
): Tree.Type {
    error(
        "Function '${call.name}' return type lookup " +
            "is not implemented"
    )
}