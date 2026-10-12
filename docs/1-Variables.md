# Variables

Variables are used to store values so they can be used later in the program.

In Kir, a variable is declared with `let`.

## Declaration

You can declare a variable with or without specifying its type:

```kir
let x = 2
```

```kir
let x: int = 2
```

When the type is not written, Kir can infer it from the value.

For example:

```kir
let x = 2
let name = "hello"
let enabled = true
```

Here, Kir knows that `x` is an `int`, `name` is a `string`, and `enabled` is a `bool`.

If you want to specify the type yourself, use `:`:

```kir
let x: int = 2
let name: string = "hello"
```

The basic syntax is:

```kir
let name: type = value
```

The type can be omitted:

```kir
let name = value
```

## Example

```kir
imp "kir/io/println"

fun main() {
    let x: string = "hello"
    println(x)
}
```

This creates a variable named `x` containing the string `"hello"` and then prints it.

Type inference is not always enough to determine the type of more complex values. For example, arrays or class objects may need an explicit type.