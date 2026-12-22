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

Kir provides the following built-in types:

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
| `char` | Unicode character |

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

Integer literals support suffixes that specify their types.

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

The suffix determines the literal's intended integer type.

The compiler checks integer literal values against the supported range of the target type.

### Integer Literal Bases

Kir supports four integer literal bases.

**Decimal**

Decimal is the default number system.

```kir
let a = 100
let b = 1000
let c = 1000000
```

**Hexadecimal**

Hexadecimal literals use the `0x` or `0X` prefix.

```kir
let a = 0xFF
let b = 0x1A2B
let c = 0XDEAD
```

**Binary**

Binary literals use the `0b` or `0B` prefix.

```kir
let a = 0b1010
let b = 0b11110000
let c = 0B10101010
```

**Octal**

Octal literals use the `0o` or `0O` prefix.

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

Separators must appear between valid digits.

They cannot appear:

- At the beginning or end of a literal.
- Immediately after a base prefix.
- Consecutively.
- Before an invalid digit.

Invalid examples:

```kir
let a = _100
let b = 100_
let c = 1__000
let d = 0x_FF
let e = 0b_1010
```

Invalid numeric separators are rejected during lexical analysis.

### Combining Bases and Integer Suffixes

Integer suffixes can be combined with hexadecimal, binary, and octal literals.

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

Their supported ranges depend on the compiler's pointer-width configuration.

```kir
let length: size = 100
let capacity: usize = 256

let bufferSize = 1024usi
```

Unlike `int`, `size` represents a separate type.

Kir does not automatically convert between `size` and `int`.

For example:

```kir
let length: size = 10si
let index: int = 5

# Invalid: different operand types
# let result = length + index
```

Use matching types when performing arithmetic and comparisons.

## Floating-Point Numbers

Use `float` to represent numbers that can contain a fractional part.

```kir
let pi: float = 3.14159
let temperature: float = -5.5

let distance = 10.0
let anotherDistance = 10.0f
```

Floating-point literals can contain a decimal point.

Kir also supports the `f` suffix for floating-point literals.

```kir
let a = 1.5f
let b = 10.0f
```

The `%` operator does not support floating-point operands.

## Boolean Values

The `bool` type has two possible values:

- `true`
- `false`

```kir
let isReady: bool = true
let isFinished = false
```

Boolean values are commonly used in conditions and logical expressions.

## Strings and Characters

Use `string` for text and `char` for a single Unicode character.

```kir
let language: string = "Kir"
let letter: char = 'K'
```

String literals use double quotes, while character literals use single quotes.

Strings can be concatenated with the `+` operator when both operands have compatible types.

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

Triple-quoted strings can contain line breaks and ordinary double quotes without terminating the string.

The closing delimiter is another sequence of three double quotes.

### String Interpolation

Kir supports string interpolation using `%{}`.

Place an expression inside `%{}` to insert its value into a string.

```kir
let name: string = "Kir"
let number: int = 42

let message = "Hello, %{name}"
let result = "Number: %{number + 8}"
```

Interpolation expressions are evaluated and their values are converted to text.

The parser recognizes `%{` as the interpolation opener.

Ordinary `{}` characters do not start interpolation.

You can also use expressions inside interpolation:

```kir
let a = 10
let b = 20

let result = "Result: %{a + b}"
```

The resulting string is `Result: 30`.

**Implementation note:** The exact set of supported interpolation values depends on the compiler's conversion implementation. Do not assume arbitrary objects, arrays, or functions can be interpolated.

## Type Inference

Kir can automatically determine a variable's type from its initializer.

```kir
let number = 42
let decimal = 3.14
let text = "Hello"
let active = true
```

The compiler infers the following types:

| Expression | Inferred type |
|---|---|
| `42` | `int` |
| `3.14` | `float` |
| `"Hello"` | `string` |
| `true` | `bool` |

You can also specify a type explicitly:

```kir
let number: int = 42
```

Type inference also works with expressions when their types can be determined.

An initializer is required when the compiler cannot determine a variable's type from an explicit declaration.

For example, `null` alone does not provide enough information to infer a type.

## Nullable Types

Append `?` to a type to make it nullable.

```kir
let name: string? = null
let anotherName: string? = "Kir"
```

A nullable type can represent either a value of its underlying type or `null`.

Nullable and non-nullable types are distinct.

A nullable value cannot be used everywhere a non-nullable value is expected.

### Null Checks and Smart Casts

Kir supports type narrowing for nullable variables after null checks.

```kir
fun printName(name: string?) {
    if name != null {
        println(name)
    }
}
```

Inside the `if` branch, the compiler can treat `name` as non-nullable.

This allows operations requiring the underlying non-nullable type without explicitly converting the value.

## Arrays

An array stores multiple values of the same element type.

Declare an array type by adding `[]` after the element type.

```kir
let numbers: int[] = [1, 2, 3]
let names: string[] = ["Kir", "KVM"]
```

Kir can infer an array's element type when its elements provide enough information.

An empty array has no elements from which to infer a type, so specify its element type explicitly.

```kir
let numbers: int[] = []
```

### Creating Arrays

You can create an array using `new` and specify its dimension.

```kir
let numbers: int[] = new int[5]
```

Array dimensions must have type `int`.

Negative integer literal dimensions are rejected by the compiler.

### Array Element Types

Array elements must be compatible with the declared element type.

```kir
let numbers: int[] = [10, 20, 30]
```

Arrays do not automatically convert their elements between different numeric types.

## Classes and Enums

Types are not limited to built-in types.

You can also use types declared in your program, including classes and enums.

### Classes

```kir
class Player {
    let name: string

    init(name: string) {
        this.name = name
    }
}

let player: Player = new Player("Kir")
```

A class type represents an object.

Classes can contain fields, constructors, and methods.

### Enums

Enums define named constants.

```kir
enum State {
    Running,
    Stopped
}

let state: State = State.Running
```

Enum values can be used wherever their declared enum type is expected.

## Generic Types

Generic types accept type arguments.

For example, `Box<int>` represents the generic type `Box` instantiated with `int` as its type argument.

```kir
let box: Box<int> = new Box<int>()
```

Generic classes can define parameters that are used throughout their fields and methods.

```kir
class Box<T> {
    let value: T

    init(value: T) {
        this.value = value
    }
}
```

The generic class and its constructor must support the specified type arguments.

Different generic arguments represent different instantiated types.

## Custom Primitive Types

Kir supports user-defined primitive types through the `type new` declaration.

A custom primitive introduces a new type with its own identity and an underlying primitive type.

```kir
type new c: int {
    pub fun toInt(): int {
        return this
    }
}
```

Here:

- `c` is the new custom primitive type.
- `int` is its underlying primitive type.
- `toInt()` is a public method belonging to the custom primitive.

### Using Custom Primitive Types

A custom primitive can be declared as a variable type.

```kir
type new c: int {
    pub fun toInt(): int {
        return this
    }
}

let value: c = 10
```

The compiler recognizes `c` as a distinct type.

The underlying primitive type can be used to initialize a compatible custom primitive.

However, custom primitives are not simply aliases for their underlying types.

### Custom Primitive Members

Custom primitives can contain members, including methods.

```kir
type new Score: int {
    pub fun getValue(): int {
        return this
    }
}

let score: Score = 100
```

Methods declared inside a custom primitive belong to that primitive type.

Custom primitives require a valid, non-nullable primitive base type.

## Type Compatibility

Kir performs static type checking before generating bytecode.

Types must be compatible with the operation being performed.

### Strict Numeric Typing

Kir does not automatically promote numeric types during arithmetic operations.

For example:

```kir
let a: int = 10
let b: long = 20l

# Invalid: int and long are different types
# let result = a + b
```

Use matching types:

```kir
let a: int = 10
let b: int = 20

let result = a + b
```

The same principle applies to other numeric types, including `size` and `usize`.

### Integer Literal Assignment

Integer literals can be checked against an explicitly declared integer type.

```kir
let a: byte = 100
let b: short = 1000
let c: long = 100000l
```

The compiler verifies that the literal fits the target type.

Values outside the supported range are rejected.

### Nullable Compatibility

A nullable type cannot be assigned directly to a non-nullable variable without first establishing that the value is non-null.

```kir
let name: string? = "Kir"

if name != null {
    let value: string = name
}
```

### Object Compatibility

Class types support inheritance-based compatibility.

A subclass instance can be assigned to a variable declared with its base class type, provided the generic type arguments satisfy the compiler's compatibility rules.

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

Kir's type system combines built-in primitive types, nullable types, arrays, classes, enums, generics, and custom primitive types.