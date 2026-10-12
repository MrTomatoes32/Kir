# Operators

Operators are used to perform operations on values. In Kir, you can use them to do calculations, compare values, and work with boolean expressions.

## Arithmetic Operators

Arithmetic operators are used for mathematical calculations.

| Operator | Description |
|---|---|
| `+` | Addition |
| `-` | Subtraction |
| `*` | Multiplication |
| `/` | Division |
| `%` | Remainder after division |

Here's an example:

```kir
fun main() {
    let a: int = 10
    let b: int = 3

    let sum = a + b
    let difference = a - b
    let product = a * b
    let quotient = a / b
    let remainder = a % b

    println(sum)
    println(difference)
    println(product)
    println(quotient)
    println(remainder)
}
```

The `%` operator returns the remainder after division. For example, `10 % 3` gives `1`.

Arithmetic operands must have compatible types. In the current implementation, both operands must have the same non-nullable type. The `%` operator does not support `float`.

## Comparison Operators

Comparison operators compare two values and produce a boolean result.

| Operator | Description |
|---|---|
| `==` | Equal to |
| `!=` | Not equal to |
| `<` | Less than |
| `>` | Greater than |
| `<=` | Less than or equal to |
| `>=` | Greater than or equal to |

For example:

```kir
fun main() {
    let a: int = 10
    let b: int = 5

    println(a == b)
    println(a != b)
    println(a > b)
    println(a < b)
    println(a >= b)
    println(a <= b)
}
```

Comparison expressions are useful when you need to check whether a condition is true or false.

## Logical Operators

Logical operators work with boolean expressions.

| Operator | Description |
|---|---|
| `&&` | Logical AND |
| `||` | Logical OR |
| `!` | Logical NOT |

For example:

```kir
fun main() {
    let a: bool = true
    let b: bool = false

    println(a && b)
    println(a || b)
    println(!a)
}
```

The `&&` operator represents AND, while `||` represents OR. The `!` operator reverses a boolean value.


## Bitwise Operators

Bitwise operators perform operations on the individual bits of integer values.

| Operator | Description |
|---|---|
| `&` | Bitwise AND |
| `|` | Bitwise OR |
| `^` | Bitwise XOR |
| `~` | Bitwise NOT |
| `<<` | Left shift |
| `>>` | Right shift |

For example:

```kir
fun main() {
    let a: int = 6
    let b: int = 3

    println(a & b)
    println(a | b)
    println(a ^ b)
    println(a << 1)
    println(a >> 1)
}
```

Bitwise operators work with integer values. Both operands of a binary bitwise operation must have the same integer type.

## Assignment

The `=` operator assigns a value when declaring a variable.

```kir
let number: int = 10
let name: string = "Kir"
let enabled: bool = true
```

You can also use expressions when assigning values:

```kir
let a: int = 5
let b: int = 10
let result: int = a + b
```

Here, `result` receives the value of `a + b`.

## String Concatenation

The `+` operator can also join strings together.

```kir
fun main() {
    let first: string = "Hello"
    let second: string = " Kir"

    let message = first + second

    println(message)
}
```

Output:

```text
Hello Kir
```

Both operands must have compatible types. You cannot combine an `int` and a `string` in an arithmetic expression just because both values can be represented in text.

## Bitwise Operators

Kir also supports bitwise operations on integer values. These operations work with the individual bits of a number.

Bitwise operands must have the same integer type.

## Type Compatibility

Kir checks operand types when compiling an expression. Two values being numeric does not automatically mean that they can be used together.

For example:

```kir
let a: int = 10
let b: int = 5

let result = a + b
```

This works because both operands have the same type.

However, an expression combining an `int` and a `long` is not accepted simply because both types represent integers.

Make sure the operands have compatible types before using an operator.

## That's It!

Operators let you perform calculations, compare values, and build expressions in Kir. Choose the appropriate operator for the operation you want to perform, and make sure the operand types are compatible.