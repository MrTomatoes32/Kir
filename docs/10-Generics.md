# Generics

Generics allow you to write functions and classes that work with different types without duplicating the same code.

In Kir, you can declare generic functions and generic classes by adding type parameters inside angle brackets (`<` and `>`).

## Generic Functions

A generic function declares one or more type parameters after its name.

```kir
fun identity<T>(value: T): T {
    return value
}

fun main() {
    let number = identity<int>(42)
    let text = identity<string>("Hello, Kir")

    println(number)
    println(text)
}
```

Output:

```text
42
Hello, Kir
```

In this example, `T` is a type parameter. When calling `identity`, the type argument determines the type used for `T`.

Write type arguments inside angle brackets before the function call's parentheses, as in `identity<int>(42)`.

## Multiple Type Parameters

A generic function can declare more than one type parameter. Separate the parameters with commas.

```kir
fun choose<T, U>(first: T, second: U): T {
    return first
}

fun main() {
    let number = choose<int, string>(10, "Kir")

    println(number)
}
```

Output:

```text
10
```

Here, `T` represents the type of `first`, while `U` represents the type of `second`.

Each type argument corresponds to a type parameter in the declaration. The number and order of the type arguments must match the generic parameter list.

## Generic Classes

Classes can also declare type parameters. Their fields and methods can use those parameters as types.

```kir
class Box<T> {
    let value: T

    Box(value: T) {
        this.value = value
    }

    fun getValue(): T {
        return this.value
    }
}

fun main() {
    let numberBox = new Box<int>(42)
    let textBox = new Box<string>("Kir")

    println(numberBox.getValue())
    println(textBox.getValue())
}
```

Output:

```text
42
Kir
```

`Box<T>` describes a class whose `value` field uses the type parameter `T`.

When creating an object, provide a type argument, such as `new Box<int>(42)`. The compiler uses that type argument to check the constructor argument and the types used by the class.

## Type Checking

Kir checks generic types during compilation. The supplied type arguments must match the declared generic parameters, and values passed to generic functions or constructors must be compatible with the corresponding parameter types.

For example, a generic function declared with one type parameter must receive one type argument when the type arguments are written explicitly.

```kir
fun identity<T>(value: T): T {
    return value
}

fun main() {
    let result = identity<int>(42)
    println(result)
}
```

Keep the type arguments consistent with the values and return types you intend to use.

## Complete Example

This example combines a generic function and a generic class.

```kir
class Box<T> {
    let value: T

    Box(value: T) {
        this.value = value
    }

    fun getValue(): T {
        return this.value
    }
}

fun identity<T>(value: T): T {
    return value
}

fun main() {
    let box = new Box<string>("Generics in Kir")
    let message = identity<string>(box.getValue())

    println(message)
}
```

Output:

```text
Generics in Kir
```

The class stores a value of type `T`, while the generic function accepts and returns a value of the same type.

## That's It!

Generics let you reuse functions and classes with different types while keeping type checking.

- Use `<T>` to declare a generic type parameter.
- Use multiple parameters, such as `<T, U>`, when a declaration needs more than one type.
- Use explicit type arguments, such as `identity<int>(42)`, when calling a generic function.
- Use `new Box<int>(42)` to create an instance of a generic class.
- Make sure the supplied type arguments and values match the declared types.
