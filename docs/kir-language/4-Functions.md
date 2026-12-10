# Functions

Functions group statements that can be called from other parts of a program. A function can receive parameters and, if it declares a return type, return a value.

## Declaring a function

Use `fun`, followed by the function name and its parameter list.

```kir
imp "kir/io/println"

fun greet(name: string) {
    println("Hello, " + name)
}

fun main() {
    greet("Kir")
}
```

Each parameter needs a name and a type. Separate parameters with commas.

## Return values

Write the return type after the parameter list, preceded by `:`. Use `return` to send a value back to the caller.

```kir
fun add(a: int, b: int): int {
    return a + b
}
```

The returned expression must be compatible with the declared return type. A function without a return type does not declare a result value.

## Calling functions

Call a function by writing its name and passing arguments in parentheses.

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

## The `main` function

For a normal executable program, `main()` is the entry point used by the VM.

```kir
imp "kir/io/println"

fun main() {
    println("Program started")
}
```

## Function overloading

Several functions can share a name if their parameter signatures are different.

```kir
imp "kir/io/println"

fun display(value: int) {
    println(value)
}

fun display(value: string) {
    println(value)
}

fun main() {
    display(42)
    display("Kir")
}
```

The compiler selects an overload using the argument types. A different return type alone does not make a separate overload.

## Generic functions

A generic function declares type parameters after its name.

```kir
fun identity<T>(value: T): T {
    return value
}

fun main() {
    let number = identity<int>(42)
    let text = identity<string>("Kir")
}
```

Calls to generic functions require explicit type arguments. The number and order of supplied type arguments must match the declaration.

See [Generics](10-Generics.md) for more examples and current restrictions.

## Synchronous functions

A function declared with `fun` runs synchronously. The caller continues after the function returns.

You can write `sync fun` to state this explicitly. It has the same synchronous behavior as an ordinary `fun`.

```kir
sync fun calculate(value: int): int {
    return value * 2
}
```

## Asynchronous functions

An `async fun` starts its work on a VM thread and returns a task value. If the function declares a return type, the task carries a result of that type.

Use `await` inside another asynchronous function to wait for the task. `await` is not valid inside an ordinary or `sync fun`.

```kir
imp "kir/io/println"

async fun double(value: int): int {
    return value * 2
}

async fun showResult() {
    let task = double(21)
    let result = await task
    println(result)
}

fun main() {
    showResult()
}
```

An asynchronous function without a declared return type can also be awaited as a statement:

```kir
async fun doWork() {
    # Work goes here.
}

async fun run() {
    await doWork()
}
```

Errors from an awaited task propagate to the function that awaits it. The VM joins outstanding tasks when the program exits. If multiple asynchronous functions access the same mutable object, coordinate that access yourself.

## Public functions

Declarations are private by default. Add `pub` to make a function accessible from other modules, subject to the module and package visibility rules.

```kir
pub fun version(): string {
    return "0.1.0"
}
```

See [Modules](11-Modules.md) for imports and visibility.

## Example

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
