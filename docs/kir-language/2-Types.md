# Types

Every value in Kir has a type. A type tells the compiler what kind of value it is dealing with, such as a number, a string, or a boolean.

You can declare a type explicitly or let Kir infer it from the value assigned to a variable.

```kir
let age: int = 16
let name: string = "Kir"

let score = 100
let message = "Hello!"
```

In the last two examples, the compiler infers the types automatically.

## Basic Types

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

```kir
let age: int = 16
let temperature: float = 20.5
let name: string = "Kir"
let isReady: bool = true
let letter: char = 'K'
```

## Integer Types

Signed integer types can represent negative and positive values. Unsigned integer types represent only non-negative values.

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

### Integer Literal Suffixes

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

### Integer Literal Bases

Kir supports decimal, hexadecimal, binary, and octal integer literals.

Decimal:

```kir
let a = 100
let b = 1000
let c = 1000000
```

Hexadecimal uses the `0x` or `0X` prefix:

```kir
let a = 0xFF
let b = 0x1A2B
let c = 0XDEAD
```

Binary uses the `0b` or `0B` prefix:

```kir
let a = 0b1010
let b = 0b11110000
let c = 0B10101010
```

Octal uses the `0o` or `0O` prefix:

```kir
let a = 0o755
let b = 0o644
let c = 0O777
```

### Numeric Separators

Underscores (`_`) can be used as separators in numeric literals.

```kir
let decimal = 1_000_000
let hexadecimal = 0xFF_FF
let binary = 0b1010_0101
let octal = 0o7_55
```

Separators must appear between valid digits. They cannot appear at the beginning or end of a literal, immediately after a base prefix, or consecutively.

Invalid examples:

```kir
let a = _100
let b = 100_
let c = 1__000
let d = 0x_FF
let e = 0b_1010
```

The compiler rejects invalid numeric literals during lexical analysis.

### Combining Bases and Integer Suffixes

Integer suffixes can be used with hexadecimal, binary, and octal literals.

```kir
let a = 0xFFu
let b = 0b1010ub
let c = 0o755s
let d = 0x1234ul
let e = 0b11111111usi
```

The prefix determines the number system, while the suffix determines the integer type.

## Size Types

Kir provides `size` and `usize` for values related to sizes, lengths, and capacities.

- `size` is signed.
- `usize` is unsigned.

```kir
let length: size = 100
let capacity: usize = 256
let bufferSize = 1024usi
```

Their supported ranges depend on the compiler's pointer-width configuration.

## Floating-Point Numbers

Use `float` to represent numbers that can contain a fractional part.

```kir
let pi: float = 3.14159
let temperature: float = -5.5
let distance = 10.0f
```

Floating-point literals can contain a decimal point. Kir also supports the `f` suffix for explicitly typed floating-point literals.

## Boolean Values

The `bool` type has two possible values: `true` and `false`.

```kir
let isReady: bool = true
let isFinished = false
```

Boolean values are commonly used in conditions and logical expressions.

## Strings and Characters

Use `string` for text and `char` for a single character.

```kir
let language: string = "Kir"
let letter: char = 'K'
```

String literals use double quotes, while character literals use single quotes.

Strings can be concatenated with the `+` operator.

```kir
let first: string = "Hello"
let second: string = " Kir"
let message = first + second
```

The resulting string is `Hello Kir`.

### Multiline Strings

Kir supports triple-quoted string literals using `"""`.

```kir
let message = """
Hello,
Welcome to Kir!
This is a multiline string.
"""
```

Triple-quoted strings can contain line breaks and ordinary double quotes without terminating the string. The closing delimiter is another sequence of three double quotes.

### String Interpolation

Kir supports string interpolation using `%{}`. Place an expression inside `%{}` to insert its value into a string.

```kir
let name: string = "Kir"
let number: int = 42

let message = "Hello, %{name}"
let result = "Number: %{number + 8}"
```

Interpolation expressions are evaluated and their values are converted to text.

The parser recognizes `%{` as the interpolation opener. Ordinary `{}` characters do not start interpolation.

You can also use expressions inside interpolation:

```kir
let a = 10
let b = 20

let result = "Result: %{a + b}"
```

The resulting string is `Result: 30`.

**Implementation note:** the exact set of values supported by interpolation depends on the compiler's conversion implementation. Do not assume arbitrary objects, arrays, or functions can be interpolated.

## Type Inference

When a variable has an initializer, Kir can infer its type from the expression.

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

A type cannot always be inferred. For example, `null` alone does not provide enough information to determine a variable's type.

## Nullable Types

Append `?` to a type to make it nullable.

```kir
let name: string? = null
```

A nullable type can represent either a value of its underlying type or `null`. Nullable types are distinct from their non-nullable counterparts, and not every operation accepts nullable operands.

## Arrays

An array stores multiple values of the same element type. Declare an array type by adding `[]` after the element type.

```kir
let numbers: int[] = [1, 2, 3]
let names: string[] = ["Kir", "KVM"]
```

Kir can infer an array's element type when its elements provide enough information.

An empty array has no elements from which to infer a type, so specify its element type explicitly:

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

```kir
let player: Player = new Player()
let state: State = State.Running
```

The class, enum, and their members must be declared before they can be used.

## Generic Types

Generic types accept type arguments. For example, `Box<int>` represents the generic type `Box` instantiated with `int` as its type argument.

```kir
let box: Box<int> = new Box<int>()
```

The generic class and its constructor must support the specified type arguments.

## Type Compatibility

Kir checks whether types are compatible before allowing operations.

```kir
let a: int = 10
let b: int = 5
let result = a + b
```

Both operands are `int`, so the expression is valid. An `int` and a `long` cannot be combined in every arithmetic expression merely because both are integer types.

Bitwise operators also require compatible integer operands. The `%` operator does not support `float` operands.

## Putting It Together

```kir
imp "kir/io/println"

fun main() {
    let count: int = 10
    let ratio: float = 2.5
    let language: string = "Kir"
    let isReady: bool = true

    let message = "Language: %{language}"

    println(count)
    println(ratio)
    println(message)
    println(isReady)
}
```

Choosing appropriate types helps the compiler detect incompatible operations and makes code easier to understand.
