# Operators

Operators are used to perform operations on values. In Kir, you can use them to perform calculations, compare values, manipulate individual bits, and build boolean expressions.

## Arithmetic Operators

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

Arithmetic operands must have compatible types. Kir does not automatically convert between different numeric types. The `%` operator does not support `float` operands.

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

Comparison expressions are useful when checking conditions or making decisions. Comparison operands must have compatible types.

## Logical Operators

Logical operators work with boolean expressions.

| Operator | Description |
|---|---|
| `&&` | Logical AND |
| `||` | Logical OR |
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

- `&&` returns `true` when both operands are true.
- `||` returns `true` when at least one operand is true.
- `!` reverses a boolean value.

NOR and NAND can be expressed using existing logical operators:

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
| `|` | Bitwise OR |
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

Bitwise operators work with integer values. Both operands of a binary bitwise operation must have compatible integer types. The `~` operator is unary.

## Increment and Decrement Operators

Kir supports increment and decrement operators.

| Operator | Description |
|---|---|
| `++` | Increments a value by one |
| `--` | Decrements a value by one |

Both operators support prefix and postfix forms.

### Prefix Form

Place the operator before the operand:

```kir
imp "kir/io/println"

fun main() {
    let number: int = 10

    ++number
    println(number)

    --number
    println(number)
}
```

Output:

```text
11
10
```

### Postfix Form

Place the operator after the operand:

```kir
imp "kir/io/println"

fun main() {
    let number: int = 10

    number++
    println(number)

    number--
    println(number)
}
```

Output:

```text
11
10
```

Increment and decrement require a non-nullable numeric operand. The operand must be a modifiable variable, class field, or array element. They cannot be applied to nullable values or non-numeric types.

The prefix and postfix forms are both supported as expressions. Their exact result-value behavior should be checked against the compiler's expression/code-generation implementation before documenting it as equivalent to C or C++.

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

### Compound Assignment Operators

Kir supports compound assignment operators.

| Operator | Equivalent operation |
|---|---|
| `+=` | `a = a + b` |
| `-=` | `a = a - b` |
| `*=` | `a = a * b` |
| `/=` | `a = a / b` |
| `%=` | `a = a % b` |
| `&=` | `a = a & b` |
| `|=` | `a = a | b` |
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

The `+` operator can join strings together.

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

Use string interpolation when you need to insert values into a string:

```kir
let language = "Kir"
let message = "Hello, %{language}"
```

## Type Compatibility

Kir performs static type checking when compiling expressions. Two values being numeric does not automatically mean they can be used together.

```kir
let a: int = 10
let b: int = 5
let result = a + b
```

This works because both operands have compatible types. An expression combining an `int` and a `long` is not automatically accepted.

## That's It!

Operators let you perform calculations, compare values, manipulate bits, modify variables, and build complex expressions. Kir checks operand types during compilation to help prevent invalid operations and type mismatches.
