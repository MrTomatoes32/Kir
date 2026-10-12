# Types

Every value in Kir has a type. A type tells the compiler what kind of value it is dealing with, such as a number, a string, or a boolean.

You can write the type yourself, or let Kir figure it out from the value you assign.

```kir
let age: int = 16
let name: string = "Kir"

let score = 100
let message = "Hello!"
```

In the last two examples, the types are inferred automatically. You don't have to write `: int` or `: string` when the compiler can figure out the type on its own.

## Basic Types

Kir has several built-in types for working with numbers, text, and boolean values.

| Type | Description |
|---|---|
| `byte` | 8-bit signed integer |
| `ubyte` | 8-bit unsigned integer |
| `short` | 16-bit signed integer |
| `ushort` | 16-bit unsigned integer |
| `int` | 32-bit signed integer |
| `uint` | 32-bit unsigned integer |
| `long` | 64-bit signed integer |
| `ulong` | 64-bit unsigned integer |
| `size` | Signed integer used for sizes |
| `usize` | Unsigned integer used for sizes |
| `float` | Floating-point number |
| `string` | Text |
| `bool` | Boolean value |
| `char` | Character |

Here's a small example using a few of these types:

```kir
let age: int = 16
let temperature: float = 20.5
let name: string = "Kir"
let isReady: bool = true
let letter: char = 'K'
```

Each variable has a type that matches the kind of value it stores.

## Integer Types

Integer types are used for whole numbers, such as `42`, `-10`, or `1000`.

Some integer types are signed, which means they can store both negative and positive numbers. Unsigned types only allow non-negative values.

The main difference between the integer types is how many bits they use and, as a result, the range of values they can represent.

| Type | Minimum | Maximum |
|---|---:|---:|
| `byte` | -128 | 127 |
| `ubyte` | 0 | 255 |
| `short` | -32,768 | 32,767 |
| `ushort` | 0 | 65,535 |
| `int` | -2,147,483,648 | 2,147,483,647 |
| `uint` | 0 | 4,294,967,295 |
| `long` | -2⁶³ | 2⁶³ − 1 |
| `ulong` | 0 | 2⁶³ − 1 |

For most everyday integer values, `int` is a good place to start. Use a different type when you need a different range.

```kir
let age: int = 16
let temperature: short = -5
let population: long = 5000000000
```

Kir checks integer literals during compilation. If a literal is outside the permitted range, compilation can fail.

## Size Types

Kir also provides `size` and `usize`. These types are intended for values such as lengths and capacities.

The difference is simple: `size` is signed, while `usize` is unsigned.

```kir
let length: size = 100
let capacity: usize = 256
```

Their supported ranges depend on the compiler's current implementation. In particular, literal range checking is tied to the compiler's own pointer width.

## Floating-Point Numbers

Use `float` when you need to represent a number with a fractional part.

```kir
let pi: float = 3.14159
let temperature: float = -5.5
let distance = 10.0f
```

Unlike integer literals, floating-point literals can contain a decimal point. Kir also supports the `f` suffix, as shown in the last example.

## Boolean Values

A `bool` can have one of two values: `true` or `false`.

Boolean values are useful when you need to keep track of a condition, for example, whether something is ready or whether a task has finished.

```kir
let isReady: bool = true
let isFinished = false
```

You can use them in an `if` statement:

```kir
if isReady {
    println("Ready")
} else {
    println("Not ready")
}
```

The message depends on the value of `isReady`.

## Strings and Characters

Use `string` for text and `char` for a character.

```kir
let language: string = "Kir"
let letter: char = 'K'
```

String literals use double quotes, while character literals use single quotes.

You can also join two strings with the `+` operator:

```kir
let first: string = "Hello"
let second: string = " Kir"

let message = first + second
println(message)
```

The result is `Hello Kir`.

## Type Inference

You don't always need to specify a variable's type. When you initialize a variable with a value, Kir can often infer the type automatically.

```kir
let number = 42
let decimal = 3.14
let text = "Hello"
let active = true
```

In this example, Kir infers `int`, `float`, `string`, and `bool`, respectively.

You can still write the type explicitly whenever you prefer:

```kir
let number: int = 42
```

Both styles are useful. Type inference keeps simple declarations short, while explicit types can make your intention easier to read.

The compiler still checks types regardless of which style you use.

## Nullable Types

Sometimes a variable may not have a value. Kir uses `?` after a type to mark it as nullable.

For example:

```kir
let name: string? = null
```

Here, `string?` is a nullable string, and `null` represents the absence of a value.

Keep in mind that a nullable type is not the same as its non-nullable version. Some operations, including binary expressions, reject nullable operands.

## Arrays

An array stores multiple values of the same element type. In Kir, you write an array type by adding `[]` after the element type.

```kir
let numbers: int[] = [1, 2, 3]
let names: string[] = ["Kir", "KVM"]
```

Kir can infer an array's element type when its elements provide enough information.

An empty array is different: since there are no elements to inspect, you need to specify its type explicitly.

```kir
let numbers: int[] = []
```

You can also create an array with `new` and specify its dimension:

```kir
let numbers: int[] = new int[5]
```

Array dimensions must have type `int`. Negative integer literal dimensions are rejected by the compiler.

## Classes and Enums

Types aren't limited to the built-in ones. You can also use types declared in your own code, such as classes and enums.

For example, a class named `Player` can be used as a variable's type:

```kir
let player: Player = new Player()
```

The class and its constructor must be declared appropriately for this example to work.

Generic types can take type arguments as well. For example, `Box<int>` represents a `Box` instantiated with `int` as its type argument:

```kir
let box: Box<int> = new Box<int>()
```

The generic class and constructor must support the specified type arguments.

## Type Compatibility

Kir checks whether the types used in an operation are compatible. Two values being numbers doesn't automatically mean you can use them together in every expression.

For example, arithmetic operands must have the same non-nullable type.

```kir
let a: int = 10
let b: int = 5

let result = a + b
```

This works because both operands are `int`.

By contrast, combining an `int` and a `long` in the same arithmetic expression is not accepted just because both are integer types. You'll need to make sure the expression uses compatible types.

Bitwise operators also require integer operands of the same type. The `%` operator is not supported for `float`.

## Putting It Together

Here's a small example that uses several types in one program:

```kir
imp "kir/io/println"

fun main() {
    let count: int = 10
    let ratio: float = 2.5
    let language: string = "Kir"
    let isReady: bool = true

    println(count)
    println(ratio)
    println(language)
    println(isReady)
}
```

Each variable stores a different kind of value, but they can all be used in the same program. Choosing the right type helps the compiler catch mistakes and makes your code easier to understand.