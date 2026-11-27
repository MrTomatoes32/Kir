# Operators

Operators are used to perform operations on values. In Kir, you can use them to perform calculations, compare values, manipulate individual bits, and build boolean expressions.

## Arithmetic Operators

Arithmetic operators are used for mathematical calculations.

| Operator | Description |
|---|---|
| `+` | Addition |
| `-` | Subtraction |
| `*` | Multiplication |
| `/` | Division |
| `%` | Remainder after division |

Example:

```kir
imp "kir/io/println"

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

Output:

```text
13
7
30
3
1
```

The `%` operator returns the remainder after division. For example, `10 % 3` gives `1`.

Arithmetic operands must have compatible types. Kir does not automatically convert between different numeric types. For example, an `int` and a `long` cannot be combined in the same arithmetic expression without making their types compatible.

The `%` operator does not support `float` operands.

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

Example:

```kir
imp "kir/io/println"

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

Output:

```text
false
true
true
false
true
false
```

Comparison expressions are useful when checking conditions or making decisions.

Comparison operands must have compatible types. Integer literals can also be compared with integer variables when their values fit the variable's type.

## Logical Operators

Logical operators work with boolean expressions.

| Operator | Description |
|---|---|
| `&&` | Logical AND |
| `\|\|` | Logical OR |
| `!` | Logical NOT |

Example:

```kir
imp "kir/io/println"

fun main() {
    let a: bool = true
    let b: bool = false

    println(a && b)
    println(a || b)
    println(!a)
}
```

Output:

```text
false
true
false
```

The operators work as follows:

- `&&` returns `true` when both operands are true.
- `||` returns `true` when at least one operand is true.
- `!` reverses a boolean value.

You can also combine logical operators to create more complex expressions.

For example, NOR and NAND can be expressed using existing logical operators:

```kir
let nor = !(true || false)
let nand = !(true && true)
```

Logical operators require non-nullable `bool` operands.

## Bitwise Operators

Bitwise operators perform operations on individual bits of integer values.

| Operator | Description |
|---|---|
| `&` | Bitwise AND |
| `\|` | Bitwise OR |
| `^` | Bitwise XOR |
| `~` | Bitwise NOT |
| `<<` | Left shift |
| `>>` | Right shift |

Example:

```kir
imp "kir/io/println"

fun main() {
    let a: int = 6
    let b: int = 3

    println(a & b)
    println(a | b)
    println(a ^ b)
    println(~a)
    println(a << 1)
    println(a >> 1)
}
```

Bitwise operators work with integer values.

Both operands of a binary bitwise operation must have compatible integer types.

The `~` operator is unary, meaning that it operates on a single integer value.

## Assignment Operators

The `=` operator assigns a value to a variable.

```kir
let number: int = 10
let name: string = "Kir"
let enabled: bool = true
```

You can also assign the result of an expression:

```kir
let a: int = 5
let b: int = 10

let result: int = a + b
```

Here, `result` receives the value of `a + b`.

### Compound Assignment Operators

Kir also supports compound assignment operators. They combine an operation with assignment.

| Operator | Equivalent operation |
|---|---|
| `+=` | `a = a + b` |
| `-=` | `a = a - b` |
| `*=` | `a = a * b` |
| `/=` | `a = a / b` |
| `%=` | `a = a % b` |
| `&=` | `a = a & b` |
| `\|=` | `a = a \| b` |
| `^=` | `a = a ^ b` |
| `<<=` | `a = a << b` |
| `>>=` | `a = a >> b` |

Example:

```kir
imp "kir/io/println"

fun main() {
    let number: int = 10

    number += 5
    println(number)

    number -= 3
    println(number)

    number *= 2
    println(number)

    number /= 4
    println(number)
}
```

Output:

```text
15
12
24
6
```

Compound assignment operators modify the existing variable. Their operands must satisfy the type requirements of the corresponding operation.

## String Concatenation

The `+` operator can also join strings together.

```kir
imp "kir/io/println"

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

Both operands must have compatible types. Kir does not automatically convert values between types during string concatenation.

For example, combining an `int` and a `string` directly is not supported.

## Type Compatibility

Kir performs static type checking when compiling expressions.

Two values being numeric does not automatically mean that they can be used together.

For example:

```kir
let a: int = 10
let b: int = 5

let result = a + b
```

This works because both operands have compatible types.

However, an expression combining an `int` and a `long` is not automatically accepted.

Bitwise operations also require compatible integer operands.

Make sure the operands have compatible types before using an operator.

## That's It!

Operators let you perform calculations, compare values, manipulate bits, and build complex expressions.

Kir checks operand types during compilation to help prevent invalid operations and type mismatches.
