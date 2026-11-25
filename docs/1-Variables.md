# Variables

Variables are used to store values so they can be used later in a program.

In Kir, variables are declared using `let` or `const`.

- `let` declares a mutable variable whose value can be reassigned.
- `const` declares an immutable variable that cannot be reassigned after initialization.

## Declaration

You can declare a variable with or without specifying its type.

```kir
let x = 2
```

```kir
let x: int = 2
```

When the type is omitted, Kir automatically infers it from the initializer.

For example:

```kir
let x = 2
let name = "hello"
let enabled = true
let temperature = 20.5
```

Kir infers the following types:

- `x` is `int`.
- `name` is `string`.
- `enabled` is `bool`.
- `temperature` is `float`.

If you want to specify the type explicitly, use `:`:

```kir
let x: int = 2
let name: string = "hello"
let enabled: bool = true
```

The basic syntax is:

```kir
let name: type = value
```

The type annotation can be omitted:

```kir
let name = value
```

Every variable declaration requires an initializer.

## Mutable Variables

Variables declared with `let` are mutable. You can assign a new value to them after declaration.

```kir
let score = 10

score = 20
score = 30
```

The assigned value must be compatible with the variable's declared or inferred type.

For example:

```kir
let age: int = 16

age = 17
```

## Constants

Use `const` when a variable must not be reassigned.

Constants can also use explicit type annotations or type inference.

```kir
const version = 1
const language: string = "Kir"
const enabled: bool = true
```

The basic syntax is:

```kir
const name: type = value
```

Or without an explicit type:

```kir
const name = value
```

Unlike `let`, assigning a new value to a constant is a compilation error.

```kir
const version = 1

version = 2 # Compilation error
```

Use `const` for values that should remain assigned to their original variable binding, and `let` for values that need reassignment.

## Type Inference

Kir supports automatic type inference for variable declarations.

The compiler determines the variable's type from its initializer.

```kir
let number = 42
let decimal = 3.14
let text = "Hello"
let active = true
let letter = 'K'
```

## Arrays

Kir supports array variables with explicit type annotations.

```kir
let numbers: int[] = [1, 2, 3]
let names: string[] = ["Kir", "KVM"]
```

The compiler can also infer an array's element type when its elements provide enough information.

```kir
let numbers = [1, 2, 3]
let names = ["Kir", "KVM"]
```

An empty array cannot provide enough information for type inference, so its element type must be specified explicitly.

```kir
let numbers: int[] = []
```

You can also initialize an array using `new`:

```kir
let numbers: int[] = new int[5]
```

## Nullable Variables

Variables can have nullable types using `?` after the type name.

```kir
let name: string? = null
```

A nullable variable can represent either a value of its underlying type or `null`.

Type inference cannot determine a variable's type from `null` alone.

```kir
let name = null # Compilation error
```

Instead, specify the nullable type explicitly:

```kir
let name: string? = null
```

## Class Variables

Variables can store instances of user-defined classes.

```kir
let player: Player = new Player()
```

The class must be declared and its constructor must be accessible.

Generic class types are also supported:

```kir
let box: Box<int> = new Box<int>()
```

Here, `Box<int>` represents a generic class instantiated with `int` as its type argument.

## Example

```kir
imp "kir/io/println"

fun main() {
    let message: string = "Hello, Kir!"
    let count = 10

    const version: string = "0.1.0"

    count = 20

    println(message)
    println(count)
    println(version)
}
```

This example demonstrates:

- Explicit type annotations.
- Automatic type inference.
- Mutable variables declared with `let`.
- Constants declared with `const`.
- Printing variable values.

## Summary

| Declaration | Mutable | Type inference | Requires initializer |
|---|---|---|---|
| `let` | Yes | Yes | Yes |
| `const` | No | Yes | Yes |

Both declarations support explicit type annotations.

Kir performs static type checking during compilation, ensuring that variable initializers and subsequent assignments use compatible types.