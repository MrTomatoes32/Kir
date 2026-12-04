# Functions

Functions are reusable blocks of code. They let you organize your program into smaller parts, pass values to them, and return results.

In Kir, functions are declared using the `fun` keyword.

## Declaring a Function

Use `fun` followed by the function name, parentheses, and a block of code.

```kir
imp "kir/io/println"

fun greet() {
    println("Hello, Kir!")
}
```

## Calling a Function

To execute a function, write its name followed by parentheses.

```kir
imp "kir/io/println"

fun greet() {
    println("Hello, Kir!")
}

fun main() {
    greet()
    greet()
}
```

Output:

```text
Hello, Kir!
Hello, Kir!
```

You can call a function multiple times without repeating its implementation.

## Function Parameters

Parameters allow a function to receive values. Each parameter has a name and a type.

```kir
imp "kir/io/println"

fun greet(name: string) {
    println("Hello, " + name)
}

fun main() {
    greet("Kir")
    greet("World")
}
```

Output:

```text
Hello, Kir
Hello, World
```

A function can have multiple parameters. Separate them with commas.

```kir
imp "kir/io/println"

fun add(a: int, b: int): int {
    return a + b
}

fun main() {
    let result = add(10, 20)
    println(result)
}
```

Output:

```text
30
```

## Return Types

A function can return a value to the code that called it. Specify the return type after the closing parenthesis of the parameter list, using `:`.

```kir
fun getNumber(): int {
    return 42
}
```

Here, `int` is the return type.

The returned value must be compatible with the declared return type.

## Synchronous and Asynchronous Functions

Functions declared with `fun` run synchronously: the caller waits for the function to return. You can write `sync fun` to make this explicit; it has the same behavior as `fun`.

Use `async fun` to run a function on a VM thread. Calling it starts the work and produces an inferred task value. Use `await` inside another async function to wait for that task and obtain its result.

```kir
imp "kir/io/println"

async fun double(value: int): int {
    return value * 2
}

sync fun identity(value: int): int {
    return value
}

async fun showResult() {
    let task = double(identity(21))
    println(await task)
}

fun main() {
    showResult()
}
```

Output:

```text
42
```

`await` is only valid inside an `async fun`. Async functions without a return type can also be awaited as statements. Errors from awaited tasks propagate to the awaiter; outstanding tasks are joined when the program exits. Avoid concurrently mutating the same object from multiple async functions unless you synchronize access.

```kir
imp "kir/io/println"

fun multiply(a: int, b: int): int {
    return a * b
}

fun main() {
    let result = multiply(4, 5)
    println(result)
}
```

Output:

```text
20
```

## The `return` Statement

The `return` statement ends the current function and returns a value to the caller.

```kir
imp "kir/io/println"

fun square(number: int): int {
    return number * number
}

fun main() {
    println(square(5))
}
```

Output:

```text
25
```

Use `return` when a function needs to produce a result. The returned value must match the function's return type.

## The `main()` Function

The `main()` function is the entry point of a Kir program. Program execution starts there.

```kir
imp "kir/io/println"

fun main() {
    println("Program started")
}
```

You can call other functions from `main()` to organize your program.

```kir
imp "kir/io/println"

fun greet() {
    println("Welcome to Kir!")
}

fun main() {
    greet()
    println("Program finished")
}
```

Output:

```text
Welcome to Kir!
Program finished
```

## Function Overloading

Function overloading allows multiple functions to use the same name with different parameter signatures.

```kir
imp "kir/io/println"

fun display(number: int) {
    println(number)
}

fun display(text: string) {
    println(text)
}

fun main() {
    display(42)
    display("Kir")
}
```

Output:

```text
42
Kir
```

The compiler selects the matching function based on the arguments supplied in the call.

Overloaded functions must have distinguishable parameter signatures. Changing only the return type does not create a distinct overload.

## Generic Functions

Generic functions use type parameters to work with different types without duplicating the same implementation.

```kir
fun identity<T>(value: T): T {
    return value
}
```

Here, `T` is a type parameter. It represents a type supplied when the generic function is used.

For example:

```kir
imp "kir/io/println"

fun identity<T>(value: T): T {
    return value
}

fun main() {
    let number = identity<int>(42)
    let text = identity<string>("Kir")

    println(number)
    println(text)
}
```

Output:

```text
42
Kir
```

Generic functions are useful when the same operation can be performed on values of different types.

## Public Functions

Functions are private by default. Use `pub` to make a function public.

```kir
imp "kir/io/println"

pub fun greet() {
    println("Hello from Kir!")
}
```

Public functions can be exposed for use by other modules, subject to Kir's module and import rules.

## Complete Example

The following program combines parameters, return values, function calls, and `main()`.

```kir
imp "kir/io/println"

fun add(a: int, b: int): int {
    return a + b
}

fun multiply(a: int, b: int): int {
    return a * b
}

fun main() {
    let sum = add(10, 5)
    let product = multiply(4, 3)

    println(sum)
    println(product)
}
```

Output:

```text
15
12
```

## That's It!

Functions help you reuse code, divide programs into smaller parts, and pass values between different parts of your application.

Kir supports typed parameters, return types, function overloading, and generic functions. Use these features to write code that is easier to organize and maintain.