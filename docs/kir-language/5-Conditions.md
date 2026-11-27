# Conditions

Conditions allow a program to make decisions based on whether an expression evaluates to `true` or `false`.

## The `if` Statement

The `if` statement executes a block of code when its condition is `true`.

```kir
imp "kir/io/println"

let age = 18

if age >= 18 {
    println("You are an adult")
}
```

The condition must have type `bool`. It cannot be nullable or an array.

## The `else` Statement

The `else` block executes when the preceding `if` condition is `false`.

```kir
imp "kir/io/println"

let age = 16

if age >= 18 {
    println("You are an adult")
} else {
    println("You are a minor")
}
```

## The `else if` Statement

Use `else if` to check additional conditions when previous conditions are `false`.

```kir
imp "kir/io/println"

let score = 85

if score >= 90 {
    println("Excellent")
} else if score >= 70 {
    println("Good")
} else if score >= 50 {
    println("Passed")
} else {
    println("Failed")
}
```

Conditions are evaluated in order. Once a condition is `true`, its block executes and the remaining branches are skipped.

## Comparison Operators

Comparison operators compare two values and return a `bool`.

| Operator | Description |
|---|---|
| `==` | Equal to |
| `!=` | Not equal to |
| `>` | Greater than |
| `<` | Less than |
| `>=` | Greater than or equal to |
| `<=` | Less than or equal to |

Example:

```kir
imp "kir/io/println"

let a = 10
let b = 20

println(a == b)
println(a != b)
println(a > b)
println(a < b)
println(a >= b)
println(a <= b)
```

Both operands must have compatible types. Integer literals can be compared with values of another integer type when the literal fits within that type's range.

Nullable values support only equality comparisons (`==` and `!=`). Relational comparisons (`<`, `>`, `<=`, `>=`) cannot be used with nullable values.

## Logical Operators

Logical operators combine boolean expressions.

| Operator | Description |
|---|---|
| `&&` | Logical AND |
| `\|\|` | Logical OR |
| `!` | Logical NOT |

Example:

```kir
imp "kir/io/println"

let age = 20
let hasLicense = true

if age >= 18 && hasLicense {
    println("You can drive")
}

if age < 18 || !hasLicense {
    println("You cannot drive")
}
```

Both operands of `&&` and `||` must be non-nullable boolean values. The `!` operator also requires a non-nullable boolean value.

## Checking Nullable Values

Nullable values can be compared with `null` using `==` and `!=`.

```kir
imp "kir/io/println"

let name: string? = null

if name == null {
    println("Name is not set")
} else {
    println("Name is set")
}
```

A nullable value cannot be used directly as an `if` condition. Check it against `null` first.

## Nested Conditions

Conditions can be placed inside other conditions.

```kir
imp "kir/io/println"

let age = 20
let hasTicket = true

if age >= 18 {
    if hasTicket {
        println("Entry allowed")
    } else {
        println("You need a ticket")
    }
} else {
    println("You are too young")
}
```