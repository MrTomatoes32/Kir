# Types

Every value in Kir has a type. A type tells the compiler what kind of value it is dealing with, such as a number, a string, or a boolean.

You can declare a type explicitly or let Kir infer it from the value assigned to a variable.

```kir
let age: int = 16
let name: string = "Kir"

let score = 100
let message = "Hello!"
```

In the last two examples, the compiler infers the types automatically. You don't need to write `: int` or `: string` when the compiler can determine the type from the initializer.

## Basic Types

Kir provides built-in types for integers, floating-point numbers, text, and boolean values.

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
| `size` | Signed integer type for sizes |
| `usize` | Unsigned integer type for sizes |
| `float` | Floating-point number |
| `string` | Text |
| `bool` | Boolean value |
| `char` | Character |

Example:

```kir
let age: int = 16
let temperature: float = 20.5
let name: string = "Kir"
let isReady: bool = true
let letter: char = 'K'
```

## Integer Types

Integer types represent whole numbers, such as `42`, `-10`, or `1000`.

Signed integer types can represent negative and positive values. Unsigned integer types represent only non-negative values.

The integer types differ in their bit width and supported value range.

| Type | Minimum | Maximum |
|---|---:|---:|
| `byte` | -128 | 127 |
| `ubyte` | 0 | 255 |
| `short` | -32,768 | 32,767 |
| `ushort` | 0 | 65,535 |
| `int` | -2,147,483,648 | 2,147,483,647 |
| `uint` | 0 | 4,294,967,295 |
| `long` | -2⁶³ | 2⁶³ − 1 |
| `ulong` | 0 | 2⁶⁴ − 1 |

For most ordinary integer values, `int` is a suitable choice. Use another integer type when you need a different range or width.

```kir
let age: int = 16
let temperature: short = -5
let population: long = 5000000000
let flags: uint = 100u
```

### Integer Literal Suffixes

Kir supports suffixes that let you specify the type of an integer literal.

| Suffix | Type |
|---|---|
| `b` | `byte` |
| `ub` | `ubyte` |
| `s` | `short` |
| `us` | `ushort` |
| No suffix | `int` |
| `u` | `uint` |
| `l` | `long` |
| `ul` | `ulong` |
| `si` | `size` |
| `usi` | `usize` |

Examples:

```kir
let a = 10b
let b = 20ub
let c = 30s
let d = 40us

let e = 50
let f = 60u
let g = 70l
let h = 80ul

let i = 90si
let j = 100usi
```

The suffix determines the literal's integer type. Kir checks integer literals during compilation and rejects values outside the supported range.

## Size Types

Kir provides `size` and `usize` for values related to sizes, lengths, and capacities.

- `size` is signed.
- `usize` is unsigned.

```kir
let length: size = 100
let capacity: usize = 256

let bufferSize = 1024usi
```

Their supported ranges depend on the compiler's current implementation and pointer-width configuration.

## Floating-Point Numbers

Use `float` to represent numbers that can contain a fractional part.

```kir
let pi: float = 3.14159
let temperature: float = -5.5
let distance = 10.0f
```

Floating-point literals can contain a decimal point. Kir also supports the `f` suffix for explicitly typed floating-point literals.

## Boolean Values

The `bool` type has two possible values:

- `true`
- `false`

Boolean values are commonly used for conditions and logical expressions.

```kir
let isReady: bool = true
let isFinished = false
```

You can use a boolean expression in an `if` statement:

```kir
if isReady {
    println("Ready")
} else {
    println("Not ready")
}
```

## Strings and Characters

Use `string` for text and `char` for a single character.

```kir
let language: string = "Kir"
let letter: char = 'K'
```

String literals use double quotes, while character literals use single quotes.

Strings can be concatenated with the `+` operator:

```kir
let first: string = "Hello"
let second: string = " Kir"

let message = first + second
println(message)
```

The resulting string is `Hello Kir`.

## Type Inference

You don't always need to specify a variable's type. When a variable has an initializer, Kir can infer its type from the expression.

```kir
let number = 42
let decimal = 3.14
let text = "Hello"
let active = true
```

The compiler infers the types as `int`, `float`, `string`, and `bool`, respectively.

You can also specify the type explicitly:

```kir
let number: int = 42
```

Both approaches are supported. Type inference makes declarations shorter, while explicit types make the intended type visible in the source code.

The compiler checks types in both cases.

A type cannot always be inferred. For example, `null` alone does not provide enough information to determine a variable's type.

## Nullable Types

A nullable type can represent either a value of its underlying type or `null`.

Append `?` to a type to make it nullable.

```kir
let name: string? = null
```

Here, `string?` represents a nullable string.

Nullable types are distinct from their non-nullable counterparts. Not every operation accepts nullable operands. For example, binary expressions reject nullable operands where a non-nullable type is required.

## Arrays

An array stores multiple values of the same element type.

Declare an array type by adding `[]` after the element type.

```kir
let numbers: int[] = [1, 2, 3]
let names: string[] = ["Kir", "KVM"]
```

Kir can infer an array's element type when its elements provide enough information.

An empty array has no elements from which to infer a type, so you must specify its element type explicitly.

```kir
let numbers: int[] = []
```

You can also create an array using `new` and specify its dimension:

```kir
let numbers: int[] = new int[5]
```

Array dimensions must have type `int`. Negative integer literal dimensions are rejected by the compiler.

## Classes and Enums

Types are not limited to built-in types. You can also use types declared in your program, including classes and enums.

A declared class can be used as a variable's type:

```kir
let player: Player = new Player()
```

The `Player` class and its constructor must be declared in the program.

Enums can also be used as types:

```kir
let state: State = State.Running
```

The enum and its members must be declared before they can be used.

### Generic Types

Generic types accept type arguments. For example, `Box<int>` represents the generic type `Box` instantiated with `int` as its type argument.

```kir
let box: Box<int> = new Box<int>()
```

The generic class and its constructor must support the specified type arguments.

## Type Compatibility

Kir checks whether types are compatible before allowing operations.

Two values being numeric does not automatically mean they can be used together in every expression.

For example, arithmetic operands must have the same non-nullable type:

```kir
let a: int = 10
let b: int = 5

let result = a + b
```

Both operands are `int`, so the expression is valid.

An `int` and a `long` cannot be combined in the same arithmetic expression merely because both are integer types. Their types must be made compatible.

Bitwise operators also require integer operands of the same type.

The `%` operator does not support `float` operands.

## Putting It Together

The following example uses several built-in types in one program:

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

Each variable stores a different kind of value, but all of them can be used in the same program.

Choosing appropriate types helps the compiler detect incompatible operations and makes the code easier to understand.