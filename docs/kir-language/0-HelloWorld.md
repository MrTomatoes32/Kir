# Hello World

Writing a Hello World program in Kir is pretty simple. You just need to define a `main()` function and use `print` or `println` to display some text.

## Using print

The `print()` function displays text without automatically adding a new line at the end.

```kir
imp "kir/io/print"

fun main() {
    print("Hello, World!")
}
```

When you run this program, it prints:

```text
Hello, World!
```

You can call `print()` multiple times. The output will continue on the same line.

```kir
imp "kir/io/print"

fun main() {
    print("Hello, ")
    print("World!")
}
```

Output:

```text
Hello, World!
```

## Using println

The `println()` function works like `print()`, but it also adds a new line after the output.

```kir
imp "kir/io/println"

fun main() {
    println("Hello, World!")
    println("Welcome to Kir!")
}
```

Output:

```text
Hello, World!
Welcome to Kir!
```

This makes `println()` useful when you want each message to appear on its own line.

## Imports

In earlier versions or examples, you might have seen `print` imported from `kir/io/print`:

```kir
imp "kir/io/print"

fun main() {
    print("Hello, World!")
}
```

You can also give the import an alias and use it to call the function:

```kir
imp "kir/io/print" as p

fun main() {
    p.print("Hello, World!")
}
```

However, importing `print` is no longer necessary, so you can call it directly. The same applies to `println`.

## That's It!

You've just written your first Kir program. Use `print()` when you want to continue output on the same line, and `println()` when you want to start a new line after printing.

Pretty simple, right?