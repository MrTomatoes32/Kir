# Loops

Loops allow you to execute a block of code multiple times.

Kir supports `while` and `for` loops. You can also use `break` to exit a loop and `continue` to skip to the next iteration.

## The `while` Loop

The `while` loop executes a block of code as long as its condition is `true`.

```kir
fun main() {
    let i: int = 0

    while i < 5 {
        println(i)
        i = i + 1
    }
}
```

Output:

```text
0
1
2
3
4
```

The condition is checked before each iteration. When it becomes `false`, the loop stops.

A `while` condition must have the non-nullable type `bool`.

## The `for` Loop

The `for` loop iterates over an integer range.

```kir
fun main() {
    for i in 1..5 {
        println(i)
    }
}
```

Output:

```text
1
2
3
4
5
```

The `..` operator creates a range from the starting value to the ending value. Both endpoints are included.

You can also use a variable as a range endpoint:

```kir
fun main() {
    let limit: int = 3

    for i in 1..limit {
        println(i)
    }
}
```

Output:

```text
1
2
3
```

The range endpoints must have compatible, non-nullable integer types.

## The `break` Statement

Use `break` to terminate the current loop immediately.

```kir
fun main() {
    let i: int = 0

    while i < 10 {
        if i == 5 {
            break
        }

        println(i)
        i = i + 1
    }
}
```

Output:

```text
0
1
2
3
4
```

When `i` reaches `5`, the loop ends without executing the remaining statements in that iteration.

## The `continue` Statement

Use `continue` to skip the remaining statements in the current iteration and proceed to the next iteration.

```kir
fun main() {
    let i: int = 0

    while i < 5 {
        i = i + 1

        if i == 3 {
            continue
        }

        println(i)
    }
}
```

Output:

```text
1
2
4
5
```

When `i` equals `3`, `println(i)` is skipped.

**Note:** Make sure the loop's condition can eventually become `false`. Otherwise, the loop may run indefinitely.

## Nested Loops

A loop can contain another loop. This is called a nested loop.

```kir
fun main() {
    for i in 1..3 {
        for j in 1..2 {
            println(j)
        }
    }
}
```

Output:

```text
1
2
1
2
1
2
```

The inner loop completes its iterations before the outer loop continues.

## Infinite Loops

A `while` loop can run indefinitely if its condition never becomes `false`.

```kir
fun main() {
    while true {
        println("Running")
    }
}
```

Be careful with infinite loops. Use a condition that can eventually become `false`, or use `break` when appropriate.

## That's It!

Loops let you repeat operations without writing the same code multiple times.

- Use `while` to repeat code while a condition is true.
- Use `for` to iterate over an integer range.
- Use `break` to exit a loop.
- Use `continue` to skip the current iteration.