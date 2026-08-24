package kir.compiler

import kir.compiler.analyzer.SemanticResolver
import kir.compiler.analyzer.TypeChecker
import kir.compiler.backend.Codegen
import kir.compiler.parser.Lexer
import kir.compiler.parser.Parser
import java.nio.file.Files
import java.nio.file.Path

fun main(args: Array<String>) {
    if (args.isEmpty()) {
        println("Usage: java -jar kir-compiler.jar -c <file.kir>")
        return
    }

    when (args[0]) {
        "-c" -> {
            if (args.size < 2) {
                println("Error: missing input file")
                println(
                    "Usage: java -jar kir-compiler.jar -c <file.kir>"
                )
                return
            }

            compile(Path.of(args[1]))
        }

        else -> {
            println("Unknown option: ${args[0]}")
            println(
                "Usage: java -jar kir-compiler.jar -c <file.kir>"
            )
        }
    }
}

private fun compile(input: Path) {
    if (!Files.exists(input)) {
        println("Error: file not found: $input")
        return
    }

    if (!input.toString().endsWith(".kir")) {
        println("Error: input file must have .kir extension")
        return
    }

    try {
        val source = Files.readString(input)

        val tokens = Lexer(source).tokenize()
        val ast = Parser(tokens).parse()

        SemanticResolver().resolve(ast)
        TypeChecker().check(ast)

        val className = input.fileName
            .toString()
            .removeSuffix(".kir")

        val bytecode = Codegen(className)
            .generate(ast)

        val output = input.resolveSibling(
            "$className.class"
        )

        Files.write(
            output,
            bytecode
        )

        println(
            "Compiled: $input -> $output"
        )
    } catch (e: Exception) {
        println(
            "Compilation failed: ${e.message}"
        )
    }
}