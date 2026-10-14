# Conditions

Conditions let a program choose which code to execute based on whether an expression is true or false.

In Kir, conditional statements use `if`, `else if`, and `else`. A condition must have the non-nullable type `bool`.

## The `if` Statement

Use `if` to execute a block of code only when its condition is true.

```kir
fun main() {
    let isReady: bool = true

    if isReady {
        println("Ready")
    }
}
```

Output:

```text
Ready
```

If the condition is false, the block is skipped.

```kir
fun main() {
    let isReady: bool = false

    if isReady {
        println("Ready")
    }

    println("Finished")
}
```

Output:

```text
Finished
```

You can use a comparison expression as the condition:

```kir
fun main() {
    let age: int = 18

    if age >= 18 {
        println("Adult")
    }
}
```

## The `else` Branch

Use `else` to execute a different block when the `if` condition is false.

```kir
fun main() {
    let age: int = 16

    if age >= 18 {
        println("Adult")
    } else {
        println("Minor")
    }
}
```

Output:

```text
Minor
```

Only one of these two branches is executed.

## The `else if` Branch

Use `else if` when you need to check more than one condition. Kir checks the branches in order and executes the first branch whose condition is true. The `else` branch is optional and runs when none of the preceding conditions is true.

```kir
fun main() {
    let score: int = 75

    if score >= 90 {
        println("Excellent")
    } else if score >= 60 {
        println("Passed")
    } else {
        println("Failed")
    }
}
```

Output:

```text
Passed
```

You can use multiple `else if` branches in the same statement.

## Boolean Conditions

A condition can be a boolean variable, a comparison, or a logical expression.

```kir
let isReady: bool = true
let isFinished: bool = false
```

The values `true` and `false` represent the two possible boolean states.

Kir requires an `if` condition to have type `bool`. A number or a string cannot be used directly as a condition.

## Comparison Operators

Comparison operators produce a boolean value, so they can be used directly in conditions.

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
    let temperature: int = 25

    if temperature > 30 {
        println("Hot")
    } else if temperature >= 20 {
        println("Warm")
    } else {
        println("Cold")
    }
}
```

Output:

```text
Warm
```

Comparison operands must have compatible types. In general, both operands must have the same type; an integer literal can also be compared with an integer variable when its value fits that variable's type. The operators `<`, `>`, `<=`, and `>=` cannot be used to compare a value with `null`.

## Logical Operators

Logical operators let you combine boolean expressions.

| Operator | Description |
|---|---|
| `&&` | Logical AND |
| `||` | Logical OR |
| `!` | Logical NOT |

- `&&` produces `true` when both operands are true.
- `||` produces `true` when at least one operand is true.
- `!` reverses a boolean value.

```kir
fun main() {
    let age: int = 20
    let hasTicket: bool = true

    if age >= 18 && hasTicket {
        println("Entry allowed")
    } else {
        println("Entry denied")
    }
}
```

Output:

```text
Entry allowed
```

You can also use `!` to check the opposite of a boolean expression:

```kir
fun main() {
    let isBlocked: bool = false

    if !isBlocked {
        println("Access allowed")
    }
}
```

Logical operators require non-nullable `bool` operands. Use comparisons and logical operators to build a condition that expresses the decision your program needs to make.

## Complete Example

This example combines comparisons, `else if`, and logical operators.

```kir
fun main() {
    let score: int = 82
    let isSubmitted: bool = true

    if !isSubmitted {
        println("Not submitted")
    } else if score >= 90 {
        println("Grade: A")
    } else if score >= 75 && score < 90 {
        println("Grade: B")
    } else if score >= 60 {
        println("Grade: C")
    } else {
        println("Failed")
    }
}
```

Output:

```text
Grade: B
```

## That's It!

Conditions let your program make decisions. Use `if` for a single check, `else` for an alternative branch, and `else if` to check additional cases. Comparison and logical operators help you build conditions, while Kir's type checker ensures that each condition is a boolean expression.
