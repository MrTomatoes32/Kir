# Enums

Enums allow you to define a type that represents one of a fixed set of named constants.

In Kir, you can declare an enum using the `enum` keyword. You can access its constants through the enum name and use the enum as a variable type.

## Declaring an Enum

Use the `enum` keyword followed by a name and a block containing its constants. Separate constants with commas.

```kir
enum Direction {
    North,
    South,
    East,
    West
}
```

This declares an enum named `Direction` with four constants.

Each constant represents one of the named values defined by the enum.

## Accessing Enum Constants

Use the enum name followed by a dot and the constant name to access a constant.

```kir
fun main() {
    let direction = Direction.North

    if direction == Direction.North {
        println("Heading north")
    }
}
```

Output:

```text
Heading north
```

The expression `Direction.North` refers to the `North` constant declared in `Direction`.

Enum constants are read-only. You cannot assign a new value to a constant such as `Direction.North`.

## Declaring Variables of an Enum Type

You can explicitly declare a variable's enum type using the enum name as its type.

```kir
enum Status {
    Ready,
    Running,
    Finished
}

fun main() {
    let status: Status = Status.Running

    if status == Status.Running {
        println("The task is running")
    }
}
```

Output:

```text
The task is running
```

The type `Status` means that the variable is expected to contain a value of the `Status` enum.

You can also let Kir infer the type from an enum constant:

```kir
fun main() {
    let status = Status.Ready
}
```

## Comparing Enum Constants

You can compare enum values using `==` and `!=`.

```kir
enum State {
    Open,
    Closed
}

fun main() {
    let state: State = State.Open

    println(state == State.Open)
    println(state != State.Closed)
}
```

Output:

```text
true
true
```

Both operands of a comparison must have compatible types. Use constants from the same enum when comparing enum values.

## Current Limitations

The basic constant-only form shown in this document is the safe form to use with the current `kirc` implementation.

The parser also contains syntax for enum constructors, associated arguments, fields, and methods, but the current bytecode path resolves enum constants to internal numeric indexes. These extended forms should not be relied on until their runtime behavior has been tested and verified.

Explicit numeric assignments to enum constants are not part of the documented syntax.

## Complete Example

This example combines an enum declaration, a typed variable, and a conditional statement.

```kir
enum TrafficLight {
    Red,
    Yellow,
    Green
}

fun main() {
    let light: TrafficLight = TrafficLight.Green

    if light == TrafficLight.Green {
        println("Go")
    } else {
        println("Wait")
    }
}
```

Output:

```text
Go
```

## That's It!

Enums let you represent a fixed set of named constants.

- Use `enum` to declare an enum type.
- Separate constants with commas.
- Use `EnumName.ConstantName` to access a constant.
- Use the enum name as a variable type.
- Use `==` and `!=` to compare enum values.
